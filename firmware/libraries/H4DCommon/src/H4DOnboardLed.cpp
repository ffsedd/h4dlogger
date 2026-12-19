#include "H4DOnboardLed.h"
#include <Arduino.h>

void H4DOnboardLed::begin(uint8_t gpio) {
  pin = gpio;
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);  // Active low, solid during setup.
}

void H4DOnboardLed::update(SystemError error, uint32_t now) {
  const bool previous = on;
  if (advance(error, now) != previous) digitalWrite(pin, on ? LOW : HIGH);
}
