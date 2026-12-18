#pragma once
#include <Arduino.h>

////////////////////////////////////////////////////////////
// ONBOARD LED — 4-bit framed error code (GPIO8, single color, active LOW)
////////////////////////////////////////////////////////////

void setupOnboardLED();
bool onboardLedIsOn();

// Non-blocking; displays 1000 (OK), 1111 (Wi-Fi), 1011 (MQTT),
// or 1001 (other error), in that priority order.
void updateOnboardLED();

// Raises/clears the catch-all "other error" condition (shown as 1001
// when WiFi+MQTT are otherwise fine). Already auto-set when a detected
// I2C sensor fails to initialize; call this from anywhere else you want
// to flag a condition that doesn't have its own dedicated code.
void report_other_error(bool active);

