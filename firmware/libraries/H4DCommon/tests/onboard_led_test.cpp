#include "../src/H4DOnboardLed.h"
#include <assert.h>

static void check(SystemError error, unsigned flashes, unsigned period, unsigned pulse) {
  H4DOnboardLed led;
  assert(led.isOn());
  const uint32_t start = UINT32_MAX - 200;
  for (unsigned ms = 0; ms < 150 + 2 * period; ++ms) {
    const unsigned phase = (ms - 150) % period;
    const bool lit = ms >= 150 && phase / 300 < flashes && phase % 300 < pulse;
    assert(led.advance(error, start + ms) == lit);
  }
}

int main() {
  check(SystemError::wifi, 3, 2000, 150);
  check(SystemError::mqtt, 2, 2000, 150);
  check(SystemError::other, 4, 2000, 150);
  check(SystemError::none, 1, 10000, 80);

  H4DOnboardLed led;
  assert(!led.advance(SystemError::none, 0));
  assert(led.advance(SystemError::none, 150));
  assert(!led.advance(SystemError::wifi, 160));
  assert(led.advance(SystemError::wifi, 310));
  assert(!led.advance(SystemError::wifi, 900));
  assert(led.advance(SystemError::wifi, 1050));
}
