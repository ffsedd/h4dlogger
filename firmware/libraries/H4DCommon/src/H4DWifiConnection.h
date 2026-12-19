#pragma once
#include <Arduino.h>
#include <WiFi.h>

struct WifiHotspots
{
  const char *ssid;
  const char *password;
};

bool connect_best_wifi(const WifiHotspots *hotspots, size_t count, wifi_power_t power, bool sleep);
bool wait_for_wifi(uint32_t timeout_ms = 15000);

// Configured maximum TX power reported by the radio, or NAN on read failure.
float wifi_tx_power_dbm();
