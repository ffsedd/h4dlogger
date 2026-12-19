#pragma once
#include "H4DAggregators.h"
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

// SHT4x smoothing and three-sample gradient. The first sample seeds the EMA.
class FilteredMeasurement
{
public:
  float smooth = NAN;
  float gradient = 0;
  AggMinMax aggregate;

  float slopePerMinute() const
  {
    return isfinite(history[0]) ? gradient * 60.0f : NAN;
  }

  void update(float reading, uint32_t now)
  {
    if (!isfinite(reading))
    {
      *this = FilteredMeasurement{};
      return;
    }
    const uint32_t elapsed = now - lastMs;
    const float dt = elapsed / 1000.0f;
    smooth = filter.update(reading, dt);
    push3(history, smooth);
    const float span = (float(previousMs) + elapsed) / 1000.0f;
    if (isfinite(history[0]) && span > 0)
      gradient = slope.update((history[2] - history[0]) / span, dt);
    aggregate.add(smooth);
    previousMs = elapsed;
    lastMs = now;
  }

private:
  EMA filter{10.0f}, slope{120.0f};
  float history[3] = {NAN, NAN, NAN};
  uint32_t lastMs = 0, previousMs = 0;
};
