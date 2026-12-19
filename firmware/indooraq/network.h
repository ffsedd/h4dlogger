#pragma once
#include <H4DWifiConnection.h>

const char *wifi_status_str(wl_status_t s);
bool connect_best_wifi(wifi_power_t power);

void wifi_watchdog();
void WiFiEvent(WiFiEvent_t event);

// Starts the background FreeRTOS task that owns WiFi.scanNetworks() /
// WiFi.begin() for every reconnect after boot (Phase 2). Call once from
// setup(), after the initial synchronous connect_best_wifi()/wait_for_wifi()
// sequence has run. wifi_watchdog() then just raises a request flag instead
// of calling connect_best_wifi() inline.
void start_wifi_task();
