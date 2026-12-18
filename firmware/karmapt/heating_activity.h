#pragma once
#include <stdint.h>

enum class HeatingActivity { active, idle };

// Keep the room active for the configured delay after the last motion, including a
// continuously high sensor output. With no configured sensors, stay active.
class HeatingActivityControl
{
public:
  explicit HeatingActivityControl(uint32_t active_delay_ms) : active_delay_ms_(active_delay_ms) {}
  HeatingActivity update(uint32_t now, bool sensors_available, bool motion)
  {
    if (!started_ || !sensors_available || motion) {
      last_activity_ = now;
      started_ = true;
      activity_ = HeatingActivity::active;
    } else if (static_cast<uint32_t>(now - last_activity_) >= active_delay_ms_) {
      activity_ = HeatingActivity::idle;
    }
    return activity_;
  }
  HeatingActivity activity() const { return activity_; }
private:
  const uint32_t active_delay_ms_;
  bool started_ = false;
  uint32_t last_activity_ = 0;
  HeatingActivity activity_ = HeatingActivity::active;
};
