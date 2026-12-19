#include "H4DWifiConnection.h"
#include <esp_wifi.h>

float wifi_tx_power_dbm()
{
  int8_t quarterDbm;
  return esp_wifi_get_max_tx_power(&quarterDbm) == ESP_OK ? quarterDbm / 4.0f : NAN;
}

struct WifiSelection
{
  int index = -1;
  int rssi = -1000;
  int32_t channel = 0;
  uint8_t bssid[6] = {};
};

static WifiSelection find_best_wifi(const WifiHotspots *hotspots, size_t count, wifi_power_t power)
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

    for (int j = 0; j < (int)count; j++)
    {
      if (ssid == hotspots[j].ssid && rssi > best.rssi)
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

bool connect_best_wifi(const WifiHotspots *hotspots, size_t count, wifi_power_t power, bool sleep)
{
  WifiSelection best = find_best_wifi(hotspots, count, power);

  if (best.index == -1)
  {
    Serial.println("No known network found");
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(sleep);

  Serial.printf("Connecting to %s AP %02X:%02X:%02X:%02X:%02X:%02X (channel %ld, RSSI %d dBm)\n",
                hotspots[best.index].ssid,
                best.bssid[0], best.bssid[1], best.bssid[2],
                best.bssid[3], best.bssid[4], best.bssid[5],
                (long)best.channel, best.rssi);

  WiFi.begin(hotspots[best.index].ssid, hotspots[best.index].password,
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
