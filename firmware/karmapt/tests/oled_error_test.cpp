#include "../oled_error.h"
#include <assert.h>

int main() {
  assert(classify_system_error(true, true, false) == SystemError::none);
  assert(classify_system_error(false, false, true) == SystemError::wifi);
  assert(classify_system_error(true, false, true) == SystemError::mqtt);
  assert(classify_system_error(true, true, true) == SystemError::other);
  assert(oled_visible_error(SystemError::wifi, 2999) == SystemError::none);
  assert(oled_visible_error(SystemError::wifi, 3000) == SystemError::wifi);
  assert(oled_visible_error(SystemError::wifi, 3999) == SystemError::wifi);
  assert(oled_visible_error(SystemError::wifi, 4000) == SystemError::none);
  assert(oled_visible_error(SystemError::none, 3500) == SystemError::none);
}
