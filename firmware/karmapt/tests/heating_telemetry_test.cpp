#include "../heating_telemetry.h"
#include <cassert>

int main()
{
  using A = HeatingActivity;
  using D = TemperatureDemand;
  TemperatureSettings settings;
  assert(settings.set(235, 190));
  ShellyStatus shelly{true, true, false, D::permit};
  const auto active = heating_telemetry(settings, A::active, D::permit, shelly);
  assert(active.preset_tenths == 235 && active.available && active.relay == 0);
  assert(active == heating_telemetry(settings, A::active, D::permit, shelly));

  // A changed request may not yet have been accepted by the Shelly.
  const auto idle = heating_telemetry(settings, A::idle, D::inhibit, shelly);
  assert(idle.preset_tenths == 190 && !idle.available && idle.relay == 0);
  assert(!(idle == active));
  shelly = {true, true, true, D::inhibit};
  const auto manual = heating_telemetry(settings, A::idle, D::inhibit, shelly);
  assert(manual.available && manual.relay == 1 && manual.demand == D::inhibit);

  const auto invalid = heating_telemetry(settings, A::idle, D::unavailable, shelly);
  assert(!invalid.available && invalid.relay == -1);
  shelly.relay_known = false;
  const auto unknown = heating_telemetry(settings, A::idle, D::inhibit, shelly);
  assert(unknown.available && unknown.relay == -1);
  shelly.healthy = false;
  const auto offline = heating_telemetry(settings, A::idle, D::inhibit, shelly);
  assert(!offline.available && offline.relay == -1 && offline.demand == D::inhibit);
}
