#include "temperature_control.h"
#include "../../libraries/H4DCommon/src/H4DFilters.h"
#include <assert.h>
#include <math.h>

int main()
{
  TemperatureControl control;
  using H = HeatingActivity;
  using D = TemperatureDemand;
  assert(control.demand() == D::unavailable);
  assert(control.update(true, 24.7f, H::active) == D::permit);
  assert(control.update(true, 25.0f, H::active) == D::inhibit);
  assert(control.update(true, 24.7f, H::active) == D::inhibit);
  assert(control.update(true, 24.5f, H::active) == D::permit);
  assert(control.update(true, 24.7f, H::active) == D::permit);
  assert(control.update(true, 26.0f, H::active) == D::inhibit);
  assert(control.update(false, 26.0f, H::active) == D::unavailable);
  assert(control.update(true, 24.7f, H::active) == D::permit);
  assert(control.update(true, NAN, H::active) == D::unavailable);
  assert(control.update(true, INFINITY, H::active) == D::unavailable);
  assert(control.update(true, 22.0f, H::idle) == D::inhibit);
  assert(control.update(true, 21.7f, H::idle) == D::inhibit);
  assert(control.update(true, 21.5f, H::idle) == D::permit);
  assert(control.update(true, 21.7f, H::idle) == D::permit);
  assert(control.update(true, 23.0f, H::idle) == D::inhibit);
  assert(control.update(true, 23.0f, H::active) == D::permit);
  assert(control.update(true, 23.0f, H::idle) == D::inhibit);
  assert(control.update(false, 23.0f, H::idle) == D::unavailable);
  assert(control.update(true, 21.7f, H::idle) == D::permit);
  // A brief spike stays below the inhibit threshold after filtering.
  FilteredMeasurement sensor;
  sensor.update(24.4f, 2000);
  assert(control.update(true, sensor.smooth, H::active) == D::permit);
  sensor.update(25.6f, 4000);
  assert(control.update(true, sensor.smooth, H::active) == D::permit);
  for (uint32_t t = 6000; t <= 16000; t += 2000)
    sensor.update(25.6f, t);
  assert(control.update(true, sensor.smooth, H::active) == D::inhibit);
  sensor.update(NAN, 18000);
  assert(control.update(false, sensor.smooth, H::active) == D::unavailable);
  sensor.update(24.2f, 20000);
  assert(sensor.smooth == 24.2f);
  assert(control.update(true, sensor.smooth, H::active) == D::permit);

  // Predict early switches but never delay an actual threshold crossing.
  TemperatureSettings defaults;
  assert(control.update(true, 24.90f, H::active, defaults, NAN) == D::permit);
  assert(control.update(true, 24.90f, H::active, defaults, 0.01f) == D::permit);
  assert(control.update(true, 24.90f, H::active, defaults, 0.025f) == D::inhibit);
  assert(control.update(true, 24.70f, H::active, defaults, -5.0f) == D::inhibit);
  assert(control.update(true, 24.60f, H::active, defaults, -0.025f) == D::permit);
  assert(control.update(true, 24.80f, H::active, defaults, 5.0f) == D::permit);
  assert(control.update(true, 25.0f, H::active, defaults, -1.0f) == D::inhibit);
  assert(control.update(true, 24.5f, H::active, defaults, 1.0f) == D::permit);
  assert(control.update(true, 21.90f, H::idle, defaults, 0.03f) == D::inhibit);
  assert(control.update(false, 21.90f, H::idle, defaults, 0.03f) == D::unavailable);
  assert(control.update(true, 21.90f, H::idle, defaults, INFINITY) == D::permit);

  TemperatureSettings settings;
  assert(settings.set(240, 200)); // 24 and 20 °C
  assert(control.update(true, 24.0f, H::active, settings) == D::inhibit);
  assert(control.update(true, 23.5f, H::active, settings) == D::permit);
  assert(control.update(true, 20.0f, H::idle, settings) == D::inhibit);
  assert(control.update(true, 19.5f, H::idle, settings) == D::permit);
}
