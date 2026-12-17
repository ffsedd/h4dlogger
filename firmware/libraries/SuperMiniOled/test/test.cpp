#include "SuperMiniOled.h"
#include <cassert>
int main() {
  U8G2 d;
  SuperMiniOled oled(d);
  oled.begin();
  assert(d.x == 28 && d.y == 12 && d.x2 == 100 && d.y2 == 32 && d.contrast == 255);
  oled.print_tiny(1, 3, "x");
  assert(d.x == 82 && d.y == 32 && d.calls == 1);
  oled.print_tiny(2, 0, "x");
  oled.print_tiny(0, 4, "x");
  oled.print_tiny(0, 0, nullptr);
  assert(d.calls == 1);
  oled.print_big("AB");
  assert(d.x == 56 && d.y == 26 && d.calls == 2);
  OledConfig c; c.x = 2; c.y = 3; c.width = 40; c.height = 10; c.columns = 0;
  SuperMiniOled custom(d, c); custom.begin();
  assert(d.x == 2 && d.y == 3 && d.x2 == 42 && d.y2 == 13);
  custom.print_tiny(0, 0, "x"); assert(d.calls == 2);
}
