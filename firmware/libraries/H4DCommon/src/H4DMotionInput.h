#pragma once
#include <Arduino.h>
#include "H4DAggregators.h"

// One static instance per pin. Only the loop updates the public status.
class MotionInput
{
public:
  explicit MotionInput(bool initiallyPresent = false) : present(initiallyPresent) {}

  bool present;
  bool motion = false;
  uint32_t lastMotionTs = 0;

  void begin(uint8_t pin, bool enabled, const char *name);
  void interruptCounts(uint32_t &edges, uint32_t &highs);
  // Returns true for a high level or a high pulse between loop iterations.
  bool update(uint32_t elapsed, MotionAggregator &aggregate, const char *risingMessage);

private:
  static void onChange(void *context);
  uint8_t pin = 0;
  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  volatile bool level = false;
  volatile bool pendingHigh = false;
  volatile uint32_t lastEdgeTs = 0;
  volatile uint32_t edgeCount = 0;
  volatile uint32_t highCount = 0;
};
