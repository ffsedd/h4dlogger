#include "network.h"
#include "config.h"
#include "state.h"
#include <H4DWifiReconnect.h>

#include "wifi_secrets.h" // defines wifihotspots[] against the WifiHotspots
                           // struct declared in H4DWifiConnection.h — included here
                           // only, so sizeof(wifihotspots) works below.

////////////////////////////////////////////////////////////
// WIFI
////////////////////////////////////////////////////////////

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
  return connect_best_wifi(wifihotspots, sizeof(wifihotspots) / sizeof(wifihotspots[0]),
                           power, WIFI_SLEEP);
}

static WifiReconnect reconnect(WIFI_POWER_LEVELS, connect_best_wifi);

void start_wifi_task()
{
  reconnect.start();
}

////////////////////////////////////////////////////////////
// WIFI WATCHDOG
////////////////////////////////////////////////////////////

void wifi_watchdog()
{
  wl_status_t st = WiFi.status();

  if (st == WL_CONNECTED)
  {
    reconnect.connected();
    wifiOfflineSince = 0;
    return;
  }

  if (wifiOfflineSince == 0)
    wifiOfflineSince = millis();

  if (millis() - wifiLastAttempt > WIFI_RETRY_MS && !reconnect.pending())
  {
    wifiLastAttempt = millis();
    reconnect.request();
  }

  reconnect.reportResult();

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
