#include "network.h"
#include "config.h"
#include "state.h"
#include "wifi_power_retry.h"
#include "wifi_reboot_backoff.h"
#include <nvs.h>
#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "wifi_secrets.h" // defines wifihotspots[] against the WifiHotspots
                           // struct declared in network.h — included here
                           // only, so sizeof(wifihotspots) works below.

////////////////////////////////////////////////////////////
// WIFI
////////////////////////////////////////////////////////////

struct WifiSelection
{
  int index = -1;
  int rssi = -1000;
  int32_t channel = 0;
  uint8_t bssid[6] = {};
};

static WifiSelection find_best_wifi(wifi_power_t power)
{
  WiFi.mode(WIFI_STA);

  WifiSelection best;

  int n = WiFi.scanNetworks();

  // The scan starts the WiFi station; apply power after the radio is ready.
  Serial.printf("[WiFi] trying TX power limit %.2f dBm\n", static_cast<int>(power) / 4.0);
  if (!WiFi.setTxPower(power))
    Serial.println("[WiFi] failed to set transmit power");

  for (int i = 0; i < n; i++)
  {
    String ssid = WiFi.SSID(i);
    int rssi = WiFi.RSSI(i);

    for (int j = 0; j < (int)(sizeof(wifihotspots) / sizeof(wifihotspots[0])); j++)
    {
      if (ssid == wifihotspots[j].ssid && rssi > best.rssi)
      {
        best.rssi = rssi;
        best.index = j;
        best.channel = WiFi.channel(i);
        WiFi.BSSID(i, best.bssid);
      }
    }
  }

  WiFi.scanDelete(); // critical
  delay(200);

  return best;
}

const char *wifi_status_str(wl_status_t s)
{
  switch (s)
  {
  case WL_IDLE_STATUS:
    return "IDLE";
  case WL_NO_SSID_AVAIL:
    return "NO_SSID";
  case WL_SCAN_COMPLETED:
    return "SCAN_DONE";
  case WL_CONNECTED:
    return "CONNECTED";
  case WL_CONNECT_FAILED:
    return "FAILED";
  case WL_CONNECTION_LOST:
    return "LOST";
  case WL_DISCONNECTED:
    return "DISCONNECTED";
  default:
    return "UNKNOWN";
  }
}

bool connect_best_wifi(wifi_power_t power)
{
  WifiSelection best = find_best_wifi(power);

  if (best.index == -1)
  {
    Serial.println("No known network found");
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_SLEEP);

  Serial.printf("Connecting to %s AP %02X:%02X:%02X:%02X:%02X:%02X (channel %ld, RSSI %d dBm)\n",
                wifihotspots[best.index].ssid,
                best.bssid[0], best.bssid[1], best.bssid[2],
                best.bssid[3], best.bssid[4], best.bssid[5],
                (long)best.channel, best.rssi);

  WiFi.begin(wifihotspots[best.index].ssid, wifihotspots[best.index].password,
             best.channel, best.bssid);

  return true;
}

bool wait_for_wifi(uint32_t timeout_ms)
{
  uint32_t start = millis();

  while (!WiFi.isConnected())
  {
    delay(100);

    if (millis() - start > timeout_ms)
    {
      Serial.println("[WiFi] timeout");
      return false;
    }
  }
  return true;
}

////////////////////////////////////////////////////////////
// PHASE 2 — BACKGROUND WIFI TASK
//
// WiFi.scanNetworks() (inside connect_best_wifi() -> find_best_wifi())
// blocks for several seconds. Calling it inline from wifi_watchdog() used
// to stall MQTT keepalive, OTA polling, sensor sampling and the LED
// update for that whole time, every WIFI_RETRY_MS while disconnected.
//
// It now runs on its own low-priority FreeRTOS task. loop() (via
// wifi_watchdog()) just raises a request flag and polls for the result;
// the ESP32-C3 is single-core, so this isn't parallel execution, but the
// scheduler still preempts this task's blocking scan to keep servicing
// the loop() task, so the stall no longer propagates to MQTT/OTA/LED.
//
// All WiFi.scanNetworks()/WiFi.begin() calls after boot go exclusively
// through this task -- no other code calls them concurrently, since the
// WiFi driver isn't designed to be driven from two contexts at once.
////////////////////////////////////////////////////////////

static TaskHandle_t wifiTaskHandle = nullptr;
static std::atomic<bool> wifiReconnectRequested{false};
static std::atomic<bool> wifiResultReady{false};
static std::atomic<bool> wifiConnectResult{false};
static std::atomic<size_t> wifiRequestedIndex{0};
static std::atomic<size_t> wifiAttemptedIndex{0};
static WifiPowerRetry wifiPowerRetry(sizeof(WIFI_POWER_LEVELS) / sizeof(WIFI_POWER_LEVELS[0]));
static WifiRebootBackoff wifiRebootBackoff(WIFI_REBOOT_BASE_MS, WIFI_REBOOT_MAX_STAGE, WIFI_STABLE_RESET_MS);
static std::atomic<uint32_t> wifiDisconnectEvents{0};
static uint32_t seenDisconnectEvents = 0;
static bool rebootStateLoaded = false;
static bool storageAttempted = false;
static uint32_t lastStorageAttempt = 0;

// Fail closed if NVS is unavailable: continue reconnecting, but do not reboot
// without saving the next delay and risk repeatedly restarting at the base delay.
static bool storageAttemptDue(uint32_t now)
{
  if (storageAttempted && now - lastStorageAttempt < WIFI_RETRY_MS)
    return false;
  storageAttempted = true;
  lastStorageAttempt = now;
  return true;
}

static bool loadRebootState()
{
  nvs_handle_t handle;
  if (nvs_open("wifi_reboot", NVS_READWRITE, &handle) != ESP_OK) return false;
  uint32_t stage = 0;
  const esp_err_t result = nvs_get_u32(handle, "stage", &stage);
  nvs_close(handle);
  if (result != ESP_OK && result != ESP_ERR_NVS_NOT_FOUND) return false;
  wifiRebootBackoff.set_streak(stage);
  return true;
}

static bool saveRebootStage(uint32_t stage)
{
  nvs_handle_t handle;
  if (nvs_open("wifi_reboot", NVS_READWRITE, &handle) != ESP_OK) return false;
  esp_err_t result = nvs_set_u32(handle, "stage", stage);
  if (result == ESP_OK) result = nvs_commit(handle);
  nvs_close(handle);
  return result == ESP_OK;
}

static void wifiTask(void *)
{
  for (;;)
  {
    if (wifiReconnectRequested.exchange(false))
    {
      // An automatic reconnect may finish while the task is waiting.
      if (WiFi.isConnected())
        continue;
      const size_t powerIndex = wifiRequestedIndex.load();
      wifiAttemptedIndex.store(powerIndex);
      bool ok = connect_best_wifi(WIFI_POWER_LEVELS[powerIndex]);
      wifiConnectResult.store(ok);
      wifiResultReady.store(true);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void start_wifi_task()
{
  if (wifiTaskHandle)
    return; // already running

  if (xTaskCreate(wifiTask, "wifiTask", 4096, nullptr, 1, &wifiTaskHandle) != pdPASS)
  {
    wifiTaskHandle = nullptr;
    Serial.println("[WiFi] failed to start reconnect task");
    return;
  }
  Serial.println("[WiFi] background reconnect task started");
}

////////////////////////////////////////////////////////////
// WIFI WATCHDOG
////////////////////////////////////////////////////////////

void wifi_watchdog()
{
  const uint32_t now = millis();
  const bool connected = WiFi.status() == WL_CONNECTED;

  // A disconnect event between loop iterations must break the stability timer.
  const uint32_t disconnects = wifiDisconnectEvents.load();
  if (disconnects != seenDisconnectEvents)
  {
    seenDisconnectEvents = disconnects;
    wifiRebootBackoff.observe(false, now);
  }
  wifiRebootBackoff.observe(connected, now);

  if (!rebootStateLoaded && storageAttemptDue(now))
  {
    rebootStateLoaded = loadRebootState();
    if (!rebootStateLoaded)
      Serial.println("[WiFi] recovery state unavailable; continuing reconnects without reboot");
  }

  if (connected)
  {
    wifiPowerRetry.connected(wifiAttemptedIndex.load());
    if (rebootStateLoaded && wifiRebootBackoff.stable_connection(now) && storageAttemptDue(now))
    {
      if (saveRebootStage(0))
      {
        wifiRebootBackoff.set_streak(0);
        Serial.println("[WiFi] stable connection; recovery backoff reset");
      }
      else
        Serial.println("[WiFi] could not reset recovery state; will retry");
    }
    return;
  }

  if (now - wifiLastAttempt >= WIFI_RETRY_MS && !wifiReconnectRequested.load())
  {
    wifiLastAttempt = now;
    if (!wifiTaskHandle)
      start_wifi_task();
    if (wifiTaskHandle)
    {
      const size_t powerIndex = wifiPowerRetry.next();
      wifiRequestedIndex.store(powerIndex);
      Serial.printf("[WiFi] reconnect requested, TX power limit %.2f dBm (background task)\n",
                    static_cast<int>(WIFI_POWER_LEVELS[powerIndex]) / 4.0);
      wifiReconnectRequested.store(true);
    }
  }

  if (wifiResultReady.exchange(false))
  {
    Serial.printf("[WiFi] background reconnect %s\n",
                  wifiConnectResult.load() ? "issued WiFi.begin() to best known AP" : "found no known AP in range");
  }

  if (!rebootStateLoaded || otaInProgress || !wifiRebootBackoff.reboot_due(now))
    return;

  const uint32_t nextStage = wifiRebootBackoff.next_streak();
  // At the cap, the persistent value is already correct; avoid flash wear.
  if (nextStage != wifiRebootBackoff.streak())
  {
    if (!storageAttemptDue(now)) return;
    if (!saveRebootStage(nextStage))
    {
      Serial.println("[WiFi] could not save recovery state; continuing reconnects without reboot");
      return;
    }
    wifiRebootBackoff.set_streak(nextStage);
  }
  Serial.println("[WiFi] offline recovery timeout; rebooting");
  ESP.restart();
}

void WiFiEvent(WiFiEvent_t event)
{
  switch (event)
  {
  case ARDUINO_EVENT_WIFI_STA_GOT_IP:
    Serial.printf("[WiFi] IP %s\n", WiFi.localIP().toString().c_str());
    break;

  case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
    wifiDisconnectEvents.fetch_add(1);
    Serial.println("[WiFi] disconnected");
    break;

  default:
    break;
  }
}

////////////////////////////////////////////////////////////
// NTP
////////////////////////////////////////////////////////////

void sync_ntp_time()
{
  configTzTime(TZ_INFO, NTP_SERVER);

  Serial.println("[NTP] Waiting for time sync...");
  time_t now = 0;
  int retry = 0;
  const int max_retry = 30; // ~15s
  while ((now = time(nullptr)) < 24 * 3600 && retry < max_retry)
  {
    delay(500);
    Serial.print(".");
    retry++;
  }

  if (retry >= max_retry)
  {
    Serial.println("\n[NTP] Time sync failed!");
  }
  else
  {
    Serial.println("\n[NTP] Time synced!");
  }
}
