#include "heating_activity.h"
#include <assert.h>

int main()
{
  const uint32_t hold = 20UL * 60UL * 1000UL;
  HeatingActivityControl a(hold);
  using H = HeatingActivity;
  assert(a.activity() == H::active);
  assert(a.update(100, true, false) == H::active);
  assert(a.update(100 + hold - 1, true, false) == H::active);
  assert(a.update(100 + hold, true, false) == H::idle);
  assert(a.update(101 + hold, true, true) == H::active);
  assert(a.update(102 + hold, true, true) == H::active);
  assert(a.update(102 + 2 * hold - 1, true, false) == H::active);
  assert(a.update(102 + 2 * hold, true, false) == H::idle);
  assert(a.update(103 + 2 * hold, false, false) == H::active);
  assert(a.update(104 + 3 * hold, false, false) == H::active);
  assert(a.update(105 + 3 * hold, true, false) == H::active);
  HeatingActivityControl wrapped(hold);
  assert(wrapped.update(0xfffffff0u, true, true) == H::active);
  assert(wrapped.update(hold - 17, true, false) == H::active);
  assert(wrapped.update(hold - 16, true, false) == H::idle);
}
