#pragma once
#include <math.h>
#include <stdint.h>

struct MotionAggregator
{
  uint32_t motionMs = 0;
  uint32_t totalMs = 0;
  void addInterval(bool motion, uint32_t ms)
  {
    if (motion) motionMs += ms;
    totalMs += ms;
  }
  float fraction() const { return totalMs ? float(motionMs) / totalMs : 0.0f; }
  void reset() { motionMs = totalMs = 0; }
};

struct AggMinMax
{
  float sum = 0;
  float min = 1e6;
  float max = -1e6;
  uint32_t count = 0;
  void add(float v)
  {
    sum += v;
    count++;
    if (v < min) min = v;
    if (v > max) max = v;
  }
  float mean() const { return count ? sum / count : NAN; }
  void reset() { sum = 0; min = 1e6; max = -1e6; count = 0; }
};
