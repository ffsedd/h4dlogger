#pragma once
#include <stdint.h>
#include "temperature_control.h"

// Compare timestamps only over short intervals, including across millis() wrap.
inline bool shelly_sample_at_or_after(uint32_t sample, uint32_t boundary)
{
  return static_cast<int32_t>(sample - boundary) >= 0;
}

// The retry delay applies to both status and demand failures. A new demand
// is sent promptly unless a failed request is still in its retry interval.
class ShellySchedule
{
public:
  bool due(uint32_t now, TemperatureDemand demand) const
  {
    if (demand == TemperatureDemand::unavailable) return false;
    if (failed_ && static_cast<uint32_t>(now - attempted_) < 5000) return false;
    return !accepted_ || demand != last_demand_ ||
           static_cast<uint32_t>(now - accepted_at_) >= 40000;
  }
  void failure(uint32_t now) { failed_ = true; attempted_ = now; accepted_ = false; }
  void success(uint32_t now, TemperatureDemand demand)
  {
    failed_ = false; accepted_ = true; accepted_at_ = now; last_demand_ = demand;
  }
  void invalidate() { accepted_ = false; }
private:
  bool failed_ = false, accepted_ = false;
  uint32_t attempted_ = 0, accepted_at_ = 0;
  TemperatureDemand last_demand_ = TemperatureDemand::unavailable;
};
