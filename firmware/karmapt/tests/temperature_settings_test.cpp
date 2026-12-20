#include "temperature_settings.h"
#include <assert.h>
int main()
{
  TemperatureSettings s;
  using A = HeatingActivity;
  assert(s.inhibit(A::active)==25.0f && s.inhibit(A::idle)==22.0f);
  assert(s.adjust(A::active,10) && s.inhibit(A::active)==26.0f);
  assert(s.adjust(A::idle,-10) && s.inhibit(A::idle)==21.0f);
  assert(!s.adjust(A::active,1));
  assert(!s.set(241,220) && !s.set(49,220) && s.inhibit(A::active)==26.0f);
  assert(s.set(50,350));
  assert(!s.adjust(A::active,-10));
  assert(!s.adjust(A::idle,10));
}
