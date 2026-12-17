#include "../temperature_validity.h"
#include <cassert>
#include <cstdint>

int main() {
  constexpr uint32_t stale = 30000;
  TemperatureValidity t;
  assert(!t.has_sample() && !t.is_valid(0, stale));
  t.record(true, 20.0f, 100);
  assert(t.has_sample() && t.is_valid(100, stale) && t.age_ms(100) == 0);
  assert(t.is_valid(30100, stale) && !t.is_valid(30101, stale));
  t.expire(30101, stale);
  assert(!t.is_valid(100, stale)); // expired state stays invalid across wrap
  t.record(false, 20.0f, 200);
  assert(!t.is_valid(200, stale) && t.age_ms(200) == 100);
  t.record(true, NAN, 300);
  assert(!t.is_valid(300, stale) && t.age_ms(300) == 200);
  t.record(true, INFINITY, 400);
  assert(!t.is_valid(400, stale));
  t.record(true, -40.1f, 500); assert(!t.is_valid(500, stale));
  t.record(true, 125.1f, 600); assert(!t.is_valid(600, stale));
  t.record(true, -40.0f, 700); assert(t.is_valid(700, stale));
  t.record(true, 125.0f, 800); assert(t.is_valid(800, stale));
  t.record(true, 21.0f, UINT32_MAX - 1000);
  assert(t.is_valid(100, stale) && t.age_ms(100) == 1101);
  assert(!t.is_valid(30000, stale));
  t.record(false, 21.0f, 30001); assert(!t.is_valid(30001, stale));
  t.record(true, 21.0f, 30002); assert(t.is_valid(30002, stale));
}
