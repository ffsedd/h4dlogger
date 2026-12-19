#pragma once
#include "shelly.h"

// One observation. Unknown decisions and relay states must never look like off.
struct HeatingTelemetry
{
  int preset_tenths;
  HeatingActivity activity;
  TemperatureDemand demand;
  bool available;
  int relay; // -1 when unknown

  bool operator==(const HeatingTelemetry &other) const
  {
    return preset_tenths == other.preset_tenths && activity == other.activity &&
           demand == other.demand && available == other.available && relay == other.relay;
  }
};

inline HeatingTelemetry heating_telemetry(const TemperatureSettings &settings,
                                         HeatingActivity activity, TemperatureDemand demand,
                                         const ShellyStatus &shelly)
{
  const bool healthy = demand != TemperatureDemand::unavailable && shelly.healthy;
  return {settings.tenths(activity), activity, demand,
          healthy && shelly.accepted == demand,
          healthy && shelly.relay_known ? int(shelly.relay_on) : -1};
}
