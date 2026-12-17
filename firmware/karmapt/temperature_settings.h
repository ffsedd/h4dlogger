#pragma once
#include <stdint.h>
#include "heating_activity.h"

// Limits are represented as half degrees Celsius.
class TemperatureSettings
{
public:
  static bool valid(int value) { return value >= 10 && value <= 70; }
  bool set(int active, int idle)
  {
    if (!valid(active) || !valid(idle)) return false;
    active_ = active;
    idle_ = idle;
    return true;
  }
  bool adjust(HeatingActivity activity, int steps)
  {
    int &value = activity == HeatingActivity::active ? active_ : idle_;
    int next = value + steps;
    if (next < 10) next = 10;
    if (next > 70) next = 70;
    if (next == value) return false;
    value = next;
    return true;
  }
  int half_degrees(HeatingActivity activity) const
  {
    return activity == HeatingActivity::active ? active_ : idle_;
  }
  float inhibit(HeatingActivity activity) const { return half_degrees(activity) * 0.5f; }
private:
  int active_ = 50;
  int idle_ = 44;
};
