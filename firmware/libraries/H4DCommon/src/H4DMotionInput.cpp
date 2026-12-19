#include "H4DMotionInput.h"

void MotionInput::begin(uint8_t inputPin, bool enabled, const char *name)
{
  present = enabled;
  if (!present)
  {
    motion = false;
    Serial.printf("[%s] not present\n", name);
    return;
  }

  pin = inputPin;
  pinMode(pin, INPUT);
  motion = digitalRead(pin);
  level = motion;
  attachInterruptArg(digitalPinToInterrupt(pin), onChange, this, CHANGE);
  Serial.printf("[%s] initialized on GPIO%d (interrupt-driven)\n", name, pin);
}

void IRAM_ATTR MotionInput::onChange(void *context)
{
  auto &input = *static_cast<MotionInput *>(context);
  portENTER_CRITICAL_ISR(&input.mux);
  input.level = digitalRead(input.pin);
  input.edgeCount++;
  if (input.level)
  {
    input.highCount++;
    input.pendingHigh = true;
  }
  input.lastEdgeTs = millis();
  portEXIT_CRITICAL_ISR(&input.mux);
}

void MotionInput::interruptCounts(uint32_t &edges, uint32_t &highs)
{
  portENTER_CRITICAL(&mux);
  edges = edgeCount;
  highs = highCount;
  portEXIT_CRITICAL(&mux);
}

bool MotionInput::update(uint32_t elapsed, MotionAggregator &aggregate, const char *risingMessage)
{
  if (!present) return false;

  portENTER_CRITICAL(&mux);
  const bool current = level;
  const bool pulse = pendingHigh;
  pendingHigh = false;
  const uint32_t edgeTs = lastEdgeTs;
  portEXIT_CRITICAL(&mux);

  // Only the previous sampled level contributes to duty cycle. A short
  // pulse still counts as activity for callers that consume the result.
  if (elapsed) aggregate.addInterval(motion, elapsed);
  if (current) lastMotionTs = edgeTs;
  if (risingMessage && current && !motion) Serial.println(risingMessage);
  motion = current;
  return current || pulse;
}
