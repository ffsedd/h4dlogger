#pragma once
#include <stdint.h>

#ifdef IRAM_ATTR
#define ENCODER_ISR_ATTR IRAM_ATTR
#else
#define ENCODER_ISR_ATTR
#endif

// A full four-transition quadrature cycle produces one adjustment step.
class EncoderInput
{
public:
  void begin(bool a, bool b, bool button_pressed, uint32_t now)
  {
    previous_ = (a ? 2 : 0) | (b ? 1 : 0);
    steps_ = 0;
    raw_button_ = stable_button_ = button_pressed;
    button_changed_ = now;
  }
  int ENCODER_ISR_ATTR update_rotation(bool a, bool b)
  {
    const uint8_t current = (a ? 2 : 0) | (b ? 1 : 0);
    const uint8_t transition = (previous_ << 2) | current;
    if ((previous_ ^ current) == 3) steps_ = 0;
    else if (transition == 1 || transition == 7 || transition == 14 || transition == 8) ++steps_;
    else if (transition == 2 || transition == 11 || transition == 13 || transition == 4) --steps_;
    previous_ = current;
    if (steps_ >= 4) { steps_ = 0; return -1; }
    if (steps_ <= -4) { steps_ = 0; return 1; }
    return 0;
  }
  bool update_button(bool pressed, uint32_t now)
  {
    if (pressed != raw_button_) { raw_button_ = pressed; button_changed_ = now; }
    if (raw_button_ != stable_button_ && uint32_t(now - button_changed_) >= 30) {
      stable_button_ = raw_button_;
      return stable_button_;
    }
    return false;
  }
private:
  uint8_t previous_ = 0;
  int8_t steps_ = 0;
  bool raw_button_ = false, stable_button_ = false;
  uint32_t button_changed_ = 0;
};

#undef ENCODER_ISR_ATTR
