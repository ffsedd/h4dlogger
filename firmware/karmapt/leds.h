#pragma once
#include <Arduino.h>

////////////////////////////////////////////////////////////
// ONBOARD LED — 4-bit framed error code (GPIO8, single color, active LOW)
////////////////////////////////////////////////////////////

void setupOnboardLED();
bool onboardLedIsOn();

// Non-blocking, called every loop() iteration.
// Repeatedly blinks a 4-bit code: bit 0 and bit 3 are always 1
// (start/stop framing, so the pattern is recognizable even if you start
// watching mid-blink), the middle two bits encode system state, checked
// in this priority order:
//   1 0 0 1   OK
//   1 1 1 1   WiFi not connected
//   1 0 1 1   MQTT not connected
//   1 1 0 1   other error (see report_other_error() below)
void updateOnboardLED();

// Raises/clears the catch-all "other error" condition (shown as 1101
// when WiFi+MQTT are otherwise fine). Already auto-set when a detected
// I2C sensor fails to initialize; call this from anywhere else you want
// to flag a condition that doesn't have its own dedicated code.
void report_other_error(bool active);

