#pragma once
#include "temperature_settings.h"

// Accept decimal Celsius values in the supported half-degree increments.
inline bool parse_temperature_limit(const char *text, int &half_degrees) {
  if (!text || *text < '0' || *text > '9') return false;
  int whole = 0;
  do {
    whole = whole * 10 + (*text++ - '0');
    if (whole > 35) return false;
  } while (*text >= '0' && *text <= '9');
  int half = 0;
  if (*text == '.') {
    ++text;
    if (*text != '0' && *text != '5') return false;
    half = (*text++ == '5') ? 1 : 0;
  }
  if (*text != '\0') return false;
  const int value = whole * 2 + half;
  if (!TemperatureSettings::valid(value)) return false;
  half_degrees = value;
  return true;
}
