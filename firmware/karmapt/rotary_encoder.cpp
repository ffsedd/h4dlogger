#include "rotary_encoder.h"
#include "encoder_input.h"

namespace {
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
EncoderInput input;
gpio_num_t pin_a, pin_b, pin_button;
volatile int pending_steps = 0;

void IRAM_ATTR on_change()
{
  portENTER_CRITICAL_ISR(&mux);
  int step = input.update_rotation(digitalRead(pin_a), digitalRead(pin_b));
  int next = pending_steps + input.accelerated_step(step, millis());
  if (next >= -500 && next <= 500) pending_steps = next;
  portEXIT_CRITICAL_ISR(&mux);
}
}

void setup_rotary_encoder(gpio_num_t a, gpio_num_t b, gpio_num_t button)
{
  pin_a = a; pin_b = b; pin_button = button;
  pinMode(pin_a, INPUT_PULLUP);
  pinMode(pin_b, INPUT_PULLUP);
  pinMode(pin_button, INPUT_PULLUP);
  input.begin(digitalRead(pin_a), digitalRead(pin_b), !digitalRead(pin_button), millis());
  attachInterrupt(digitalPinToInterrupt(pin_a), on_change, CHANGE);
  attachInterrupt(digitalPinToInterrupt(pin_b), on_change, CHANGE);
}

RotaryEvents read_rotary_encoder()
{
  portENTER_CRITICAL(&mux);
  int steps = pending_steps;
  pending_steps = 0;
  portEXIT_CRITICAL(&mux);
  return {steps, input.update_button(!digitalRead(pin_button), millis())};
}
