#pragma once

#include <math.h>
#include <stdio.h>
#include "temperature_validity.h"

struct OledReadingText {
  char value[20];
  bool valid;
};

inline OledReadingText format_oled_sht40(bool success, float temperature, float humidity) {
  OledReadingText text = {};
  if (!success || !plausible_temperature(temperature) || !isfinite(humidity) ||
      humidity < 0.0f || humidity > 100.0f) {
    return text;
  }
  snprintf(text.value, sizeof(text.value), "%.1f %.0f%%",
           static_cast<double>(temperature), static_cast<double>(humidity));
  text.valid = true;
  return text;
}
