#include "../oled_error.h"
#include <assert.h>

int main() {
  assert(oled_error(true, true, false) == OledError::none);
  assert(oled_error(false, false, true) == OledError::wifi);
  assert(oled_error(true, false, true) == OledError::mqtt);
  assert(oled_error(true, true, true) == OledError::other);
  assert(oled_visible_error(OledError::wifi, 2999) == OledError::none);
  assert(oled_visible_error(OledError::wifi, 3000) == OledError::wifi);
  assert(oled_visible_error(OledError::wifi, 3999) == OledError::wifi);
  assert(oled_visible_error(OledError::wifi, 4000) == OledError::none);
  assert(oled_visible_error(OledError::none, 3500) == OledError::none);
}
