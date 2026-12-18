#pragma once

enum class SystemError { none, wifi, mqtt, other };

inline SystemError classify_system_error(bool wifi_connected, bool mqtt_connected, bool other_error) {
  if (!wifi_connected) return SystemError::wifi;
  if (!mqtt_connected) return SystemError::mqtt;
  if (other_error) return SystemError::other;
  return SystemError::none;
}

SystemError current_system_error();
