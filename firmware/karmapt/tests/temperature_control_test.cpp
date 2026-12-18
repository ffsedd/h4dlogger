#include "temperature_control.h"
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
  TemperatureSettings settings;
  assert(settings.set(240, 200)); // 24 and 20 °C
  assert(control.update(true, 24.0f, H::active, settings) == D::inhibit);
  assert(control.update(true, 23.5f, H::active, settings) == D::permit);
  assert(control.update(true, 20.0f, H::idle, settings) == D::inhibit);
  assert(control.update(true, 19.5f, H::idle, settings) == D::permit);
}
