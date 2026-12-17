#pragma once
#include <math.h>
#include <stdint.h>

// Limits match the existing OLED check; these are not an accuracy guarantee.
inline bool plausible_temperature(float temperature) {
  return isfinite(temperature) && temperature >= -40.0f && temperature <= 125.0f;
}

class TemperatureValidity {
 public:
  void record(bool read_ok, float temperature, uint32_t now) {
    valid_ = read_ok && plausible_temperature(temperature);
    if (valid_) {
      has_sample_ = true;
      last_success_ms_ = now;
    }
  }
  bool is_valid(uint32_t now, uint32_t stale_ms) const {
    return valid_ && static_cast<uint32_t>(now - last_success_ms_) <= stale_ms;
  }
  void expire(uint32_t now, uint32_t stale_ms) {
    if (valid_ && static_cast<uint32_t>(now - last_success_ms_) > stale_ms)
      valid_ = false;
  }
  bool has_sample() const { return has_sample_; }
  uint32_t age_ms(uint32_t now) const { return now - last_success_ms_; }

 private:
  bool valid_ = false;
  bool has_sample_ = false;
  uint32_t last_success_ms_ = 0;
};
