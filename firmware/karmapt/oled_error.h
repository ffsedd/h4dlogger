#pragma once
#include <stdint.h>

enum class OledError { none, wifi, mqtt, other };

// Match the onboard LED's priority when multiple conditions are present.
inline OledError oled_error(bool wifi_connected, bool mqtt_connected, bool other_error) {
  if (!wifi_connected) return OledError::wifi;
  if (!mqtt_connected) return OledError::mqtt;
  if (other_error) return OledError::other;
  return OledError::none;
}

// Leave temperatures visible for 3 seconds, then show the error for 1 second.
inline OledError oled_visible_error(OledError error, uint32_t now) {
  return now % 4000 >= 3000 ? error : OledError::none;
}
