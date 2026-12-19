#pragma once
#include <stdint.h>
#include <time.h>

class AggregationWindow
{
public:
  void start(uint32_t now) { startMs = now; }
  bool due(uint32_t now, uint32_t interval) const { return now - startMs >= interval; }

  // Use elapsed uptime so NTP can synchronize after sampling has started.
  time_t midpoint(uint32_t now, time_t end) const
  {
    return end - (now - startMs) / 2000;
  }

private:
  uint32_t startMs = 0;
};
