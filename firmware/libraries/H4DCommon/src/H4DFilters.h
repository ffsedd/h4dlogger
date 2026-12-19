#pragma once
#include <math.h>

struct EMA
{
  float tau, value;
  EMA(float tau_sec) : tau(tau_sec), value(NAN) {}
  float update(float v, float dt)
  {
    float a = dt / (tau + dt);
    if (isnan(value))
      value = v;
    else
      value += a * (v - value);
    return value;
  }
};

static inline void push3(float *h, float v)
{
  h[0] = h[1];
  h[1] = h[2];
  h[2] = v;
}
