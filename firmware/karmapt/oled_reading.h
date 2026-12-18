#pragma once

#include <math.h>
#include <stdio.h>
#include "temperature_validity.h"

struct OledReadingText {
  char value[20];
  bool valid;
};

inline OledReadingText format_oled_sht40(bool success, float temperature) {
  OledReadingText text = {};
  if (!success || !plausible_temperature(temperature)) {
    return text;
  }
  snprintf(text.value, sizeof(text.value), "%ld", lroundf(temperature));
  text.valid = true;
  return text;
}
