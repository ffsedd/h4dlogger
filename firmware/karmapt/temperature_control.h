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
                           const TemperatureSettings &settings = TemperatureSettings(),
                           float slopePerMinute = NAN)
  {
    if (!valid || !isfinite(temperature))
      return demand_ = TemperatureDemand::unavailable;

    // On startup or recovery, default to the heater's own thermostat.
    if (demand_ == TemperatureDemand::unavailable)
      demand_ = TemperatureDemand::permit;
    const float inhibit = settings.inhibit(activity);
    const float permit = inhibit - 0.5f;
    // Anticipate crossings only inside the band. Even a trend reversal
    // leaves 0.2 °C between the earliest possible switching points.
    constexpr float lookaheadMinutes = 5.0f;
    constexpr float maxAdvance = 0.15f;
    const float correction = isfinite(slopePerMinute)
        ? fmaxf(-maxAdvance, fminf(maxAdvance, slopePerMinute * lookaheadMinutes))
        : 0.0f;
    const float predicted = temperature + correction;
    if (temperature >= inhibit || predicted >= inhibit)
      demand_ = TemperatureDemand::inhibit;
    else if (temperature <= permit || predicted <= permit)
      demand_ = TemperatureDemand::permit;
    return demand_;
  }

  TemperatureDemand demand() const { return demand_; }

private:
  TemperatureDemand demand_ = TemperatureDemand::unavailable;
};
