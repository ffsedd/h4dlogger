#include "network.h"
#include "config.h"
#include "state.h"
#include "leds.h" // led_start_ntp_success_sequence()
#include "wifi_power_retry.h"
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

  xTaskCreate(wifiTask, "wifiTask", 4096, nullptr, 1, &wifiTaskHandle);
  Serial.println("[WiFi] background reconnect task started");
}

////////////////////////////////////////////////////////////
// WIFI WATCHDOG
////////////////////////////////////////////////////////////

void wifi_watchdog()
{
  wl_status_t st = WiFi.status();

  if (st == WL_CONNECTED)
  {
    wifiPowerRetry.connected(wifiAttemptedIndex.load());
    wifiOfflineSince = 0;
    return;
  }

  if (wifiOfflineSince == 0)
    wifiOfflineSince = millis();

  if (millis() - wifiLastAttempt > WIFI_RETRY_MS && !wifiReconnectRequested.load())
  {
    wifiLastAttempt = millis();
    const size_t powerIndex = wifiPowerRetry.next();
    wifiRequestedIndex.store(powerIndex);
    Serial.printf("[WiFi] reconnect requested, TX power limit %.2f dBm (background task)\n",
                  static_cast<int>(WIFI_POWER_LEVELS[powerIndex]) / 4.0);
    wifiReconnectRequested.store(true);
  }

  if (wifiResultReady.exchange(false))
  {
    Serial.printf("[WiFi] background reconnect %s\n",
                   wifiConnectResult.load() ? "issued WiFi.begin() to best known AP" : "found no known AP in range");
  }

  if (millis() - wifiOfflineSince > WIFI_REBOOT_MS)
  {
    Serial.println("[WiFi] offline too long -> reboot");
    ESP.restart();
  }
}

void WiFiEvent(WiFiEvent_t event)
{
  switch (event)
  {
  case ARDUINO_EVENT_WIFI_STA_GOT_IP:
    Serial.printf("[WiFi] IP %s\n", WiFi.localIP().toString().c_str());
    break;

  case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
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
    led_start_ntp_success_sequence();
  }
}
