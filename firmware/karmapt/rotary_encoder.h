#pragma once
#include <Arduino.h>

struct RotaryEvents
{
  int steps;
  bool pressed;
};

void setup_rotary_encoder(gpio_num_t a, gpio_num_t b, gpio_num_t button);
RotaryEvents read_rotary_encoder();
