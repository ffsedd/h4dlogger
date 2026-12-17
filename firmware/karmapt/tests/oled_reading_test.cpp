#include "../oled_reading.h"
#include <assert.h>
#include <string.h>

int main() {
  OledReadingText text = format_oled_sht40(true, 27.3f, 42.0f);
  assert(text.valid && strcmp(text.value, "27.3 42%") == 0);
  text = format_oled_sht40(true, -40.0f, 100.0f);
  assert(text.valid && strcmp(text.value, "-40.0 100%") == 0);
  text = format_oled_sht40(true, 125.0f, 0.0f);
  assert(text.valid && strcmp(text.value, "125.0 0%") == 0);
  assert(!format_oled_sht40(false, 20.0f, 40.0f).valid);
  assert(!format_oled_sht40(true, NAN, 40.0f).valid);
  assert(!format_oled_sht40(true, 20.0f, 101.0f).valid);
}
