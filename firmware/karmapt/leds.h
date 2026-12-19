#pragma once
#include <Arduino.h>

// Active-low GPIO8. Call updateOnboardLED() every loop.
void setupOnboardLED();
bool onboardLedIsOn();
void updateOnboardLED();
void report_other_error(bool active);
