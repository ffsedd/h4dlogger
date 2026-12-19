#pragma once
#include <math.h>
#include <stdio.h>

// A separate buffer for each argument in a single snprintf call.
struct JsonNumber
{
  char text[24] = "null";

  explicit JsonNumber(float value, int digits = 2)
  {
    if (isfinite(value))
      snprintf(text, sizeof(text), "%.*f", digits, value);
  }
};
