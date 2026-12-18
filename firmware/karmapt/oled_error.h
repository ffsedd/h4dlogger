#pragma once
#include <stdint.h>
#include "system_error.h"

// Leave temperatures visible for 3 seconds, then show the error for 1 second.
inline SystemError oled_visible_error(SystemError error, uint32_t now) {
  return now % 4000 >= 3000 ? error : SystemError::none;
}
