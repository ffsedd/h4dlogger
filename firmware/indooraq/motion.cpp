#include "motion.h"
#include "config.h"
#include "state.h"

void am312InterruptCounts(uint32_t &edges, uint32_t &highs)
{
  am312.interruptCounts(edges, highs);
}

void setup_LD1030()
{
  ld1030.begin(PIN_LD1030, LD1030_PRESENT, "LD1030");
}

void setup_AM312()
{
  am312.begin(PIN_AM312, AM312_PRESENT, "AM312");
}

void read_motion_sensors()
{
  static uint32_t lastCallTs = 0;
  uint32_t now = millis();
  // Elapsed time since the previous call -- this is the interval we
  // attribute to whatever state each sensor was in *before* this update
  // (skip on the very first call, there's nothing to attribute yet).
  uint32_t dt = (lastCallTs == 0) ? 0 : (now - lastCallTs);
  lastCallTs = now;

  ld1030.update(dt, ld1030Agg,
      LOG_MOTION_EVENTS ? "[LD1030] motion detected! =====================" : nullptr);
  am312.update(dt, am312Agg,
      LOG_MOTION_EVENTS ? "[AM312] motion detected! --------------------" : nullptr);

#if DEBUG
  static uint32_t lastDebugTs = 0;
  if (now - lastDebugTs >= 1000)
  {
    lastDebugTs = now;
    if (ld1030.present)
      Serial.printf("[DEBUG] LD1030 GPIO%d=%d motion=%d\n", PIN_LD1030,
                    digitalRead(PIN_LD1030), ld1030.motion ? 1 : 0);
    if (am312.present)
      Serial.printf("[DEBUG] AM312 GPIO%d=%d motion=%d\n", PIN_AM312,
                    digitalRead(PIN_AM312), am312.motion ? 1 : 0);
  }
#endif
}
