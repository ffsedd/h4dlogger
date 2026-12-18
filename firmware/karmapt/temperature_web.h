#pragma once
#include "temperature_settings.h"

// Accept decimal Celsius values in the supported tenth-degree increments.
inline bool parse_temperature_limit(const char *text, int &tenths) {
  if (!text || *text < '0' || *text > '9') return false;
  int whole = 0;
  do {
    whole = whole * 10 + (*text++ - '0');
    if (whole > 35) return false;
  } while (*text >= '0' && *text <= '9');
  int fraction = 0;
  if (*text == '.') {
    ++text;
    if (*text < '0' || *text > '9') return false;
    fraction = *text++ - '0';
  }
  if (*text != '\0') return false;
  const int value = whole * 10 + fraction;
  if (!TemperatureSettings::valid(value)) return false;
  tenths = value;
  return true;
}
