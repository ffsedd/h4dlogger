#include <heating_activity.h>
#include <temperature_control.h>
#include "shelly_schedule.h"
#include <assert.h>

int main()
{
  const uint32_t hold = 20UL * 60UL * 1000UL;
  HeatingActivityControl activity(hold);
  TemperatureControl temperature;
  ShellySchedule schedule;
  using A = HeatingActivity;
  using D = TemperatureDemand;
  assert(activity.update(0, true, false) == A::active);
  D demand = temperature.update(true, 23.0f, activity.activity());
  assert(demand == D::permit && schedule.due(0, demand));
  schedule.success(0, demand);
  assert(activity.update(hold, true, false) == A::idle);
  demand = temperature.update(true, 23.0f, activity.activity());
  assert(demand == D::inhibit && schedule.due(hold, demand));
  schedule.success(hold, demand);
  assert(activity.update(hold + 1, true, true) == A::active);
  demand = temperature.update(true, 23.0f, activity.activity());
  assert(demand == D::permit && schedule.due(hold + 1, demand));
  assert(temperature.update(false, 23.0f, activity.activity()) == D::unavailable);
  assert(!schedule.due(hold + 1, D::unavailable));
}
