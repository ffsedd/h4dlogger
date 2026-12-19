#include "network.h"
#include "config.h"
#include "state.h"
#include <H4DWifiReconnect.h>
#include "wifi_reboot_backoff.h"
#include <nvs.h>
#include <atomic>

#include "wifi_secrets.h" // defines wifihotspots[] against the WifiHotspots
                           // struct declared in H4DWifiConnection.h — included here
                           // only, so sizeof(wifihotspots) works below.

////////////////////////////////////////////////////////////
// WIFI
////////////////////////////////////////////////////////////

bool connect_best_wifi(wifi_power_t power)
{
  return connect_best_wifi(wifihotspots, sizeof(wifihotspots) / sizeof(wifihotspots[0]),
                           power, WIFI_SLEEP);
}

static WifiReconnect reconnect(WIFI_POWER_LEVELS, connect_best_wifi);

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

void start_wifi_task()
{
  reconnect.start();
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
    reconnect.connected();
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

  if (now - wifiLastAttempt >= WIFI_RETRY_MS && !reconnect.pending())
  {
    wifiLastAttempt = now;
    if (reconnect.start())
      reconnect.request();
  }

  reconnect.reportResult();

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
