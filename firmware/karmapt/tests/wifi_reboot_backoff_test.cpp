#include "../wifi_reboot_backoff.h"
#include <cassert>
#include <cstdint>

int main() {
  const uint32_t minute = 60000;
  WifiRebootBackoff w(60 * minute, 3, 5 * minute);
  assert(w.delay_ms() == 60 * minute && w.next_streak() == 1);
  w.observe(false, 0);
  assert(!w.reboot_due(60 * minute - 1));
  assert(w.reboot_due(60 * minute));
  w.set_streak(w.next_streak());
  assert(w.delay_ms() == 120 * minute);
  w.set_streak(2); assert(w.delay_ms() == 240 * minute);
  w.set_streak(3); assert(w.delay_ms() == 480 * minute && w.next_streak() == 3);
  w.set_streak(999); assert(w.streak() == 3);
  w.observe(true, 1000);
  assert(!w.reboot_due(1000 + 500 * minute));
  assert(!w.stable_connection(1000 + 5 * minute - 1));
  w.observe(false, 1000 + 4 * minute); // a brief connection must not reset the streak
  w.observe(true, 1000 + 4 * minute + 1);
  assert(!w.stable_connection(1000 + 5 * minute));
  assert(w.stable_connection(1000 + 9 * minute + 1));
  w.set_streak(0); assert(!w.stable_connection(1000 + 10 * minute));
  w.observe(false, UINT32_MAX - 1000);
  assert(!w.reboot_due(100));
  assert(w.reboot_due(60 * minute - 1001));
}
