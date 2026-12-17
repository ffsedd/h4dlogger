#pragma once

#include <math.h>
#include "heating_activity.h"
#include "temperature_settings.h"

// A permit leaves the heater under Shelly and its own thermostat's control.
enum class TemperatureDemand { unavailable, permit, inhibit };

class TemperatureControl
{
public:
  TemperatureDemand update(bool valid, float temperature, HeatingActivity activity,
                           const TemperatureSettings &settings = TemperatureSettings())
  {
    if (!valid || !isfinite(temperature))
      return demand_ = TemperatureDemand::unavailable;

    // On startup or recovery, default to the heater's own thermostat.
    if (demand_ == TemperatureDemand::unavailable)
      demand_ = TemperatureDemand::permit;
    const float inhibit = settings.inhibit(activity);
    const float permit = inhibit - 0.5f;
    if (temperature >= inhibit)
      demand_ = TemperatureDemand::inhibit;
    else if (temperature <= permit)
      demand_ = TemperatureDemand::permit;
    return demand_;
  }

  TemperatureDemand demand() const { return demand_; }

private:
  TemperatureDemand demand_ = TemperatureDemand::unavailable;
};
