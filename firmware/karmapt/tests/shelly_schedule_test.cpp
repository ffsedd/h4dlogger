#include "shelly_schedule.h"
#include <assert.h>
int main()
{
  assert(shelly_sample_at_or_after(3, 0xfffffff0u));
  assert(!shelly_sample_at_or_after(0xfffffff0u, 3));
  ShellySchedule s;
  using D = TemperatureDemand;
  assert(!s.due(0, D::unavailable));
  assert(s.due(0, D::permit));
  s.success(10, D::permit);
  assert(!s.due(40009, D::permit));
  assert(s.due(40010, D::permit));
  assert(s.due(11, D::inhibit));
  s.failure(100);
  assert(!s.due(5099, D::inhibit));
  assert(s.due(5100, D::inhibit));
  s.success(0xfffffff0u, D::inhibit);
  assert(!s.due(39983, D::inhibit));
  assert(s.due(39984, D::inhibit));
  s.invalidate();
  assert(s.due(39985, D::inhibit));
}
