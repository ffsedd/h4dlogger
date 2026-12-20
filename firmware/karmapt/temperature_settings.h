#pragma once
#include <stdint.h>
#include "heating_activity.h"

// Limits are represented as tenths of a degree Celsius.
class TemperatureSettings
{
public:
  static bool valid(int value) { return value >= 50 && value <= 350 && value % 10 == 0; }
  bool set(int active, int idle)
  {
    if (!valid(active) || !valid(idle)) return false;
    active_ = active;
    idle_ = idle;
    return true;
  }
  bool adjust(HeatingActivity activity, int steps)
  {
    if (steps % 10 != 0) return false;
    int &value = activity == HeatingActivity::active ? active_ : idle_;
    int next = value + steps;
    if (next < 50) next = 50;
    if (next > 350) next = 350;
    if (next == value) return false;
    value = next;
    return true;
  }
  int tenths(HeatingActivity activity) const
  {
    return activity == HeatingActivity::active ? active_ : idle_;
  }
  float inhibit(HeatingActivity activity) const { return tenths(activity) / 10.0f; }
private:
  int active_ = 250;
  int idle_ = 220;
};
