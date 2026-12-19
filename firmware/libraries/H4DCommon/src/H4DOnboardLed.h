#pragma once
#include <stdint.h>
#include "H4DSystemError.h"

class H4DOnboardLed {
 public:
  void begin(uint8_t pin);
  void update(SystemError error, uint32_t now);
  bool isOn() const { return on; }

  // Advance one edge at a time so a delayed loop can't skip a flash.
  bool advance(SystemError error, uint32_t now) {
    const uint8_t count = error == SystemError::wifi ? 3 :
                          error == SystemError::mqtt ? 2 :
                          error == SystemError::other ? 4 : 1;
    if (count != flashes) {
      flashes = count;
      completed = 0;
      changed = now;
      on = false;  // Separate the first flash from boot or the previous code.
    }

    const uint32_t elapsed = now - changed;
    const uint32_t pulse = flashes == 1 ? 80 : 150;
    const uint32_t period = flashes == 1 ? 10000 : 2000;
    if (on) {
      if (elapsed >= pulse) {
        on = false;
        ++completed;
        changed = now;
      }
    } else if (elapsed >= 150 && (completed < flashes || now - started >= period)) {
      if (completed == flashes) completed = 0;
      if (completed == 0) started = now;
      on = true;
      changed = now;
    }
    return on;
  }

 private:
  uint8_t pin = 0;
  bool on = true;
  uint8_t flashes = 0;
  uint8_t completed = 0;
  uint32_t started = 0;
  uint32_t changed = 0;
};
