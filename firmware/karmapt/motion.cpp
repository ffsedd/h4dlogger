#include "motion.h"
#include "config.h"
#include "state.h"

void pirInterruptCounts(uint32_t &edges, uint32_t &highs)
{
  pir.interruptCounts(edges, highs);
}

void setup_RADAR()
{
  radar.begin(PIN_RADAR, RADAR_PRESENT, "RADAR");
}

void setup_PIR()
{
  pir.begin(PIN_PIR, PIR_PRESENT, "PIR");
}

bool read_motion_sensors()
{
  static uint32_t lastCallTs = 0;
  uint32_t now = millis();
  // Elapsed time since the previous call -- this is the interval we
  // attribute to whatever state each sensor was in *before* this update
  // (skip on the very first call, there's nothing to attribute yet).
  uint32_t dt = (lastCallTs == 0) ? 0 : (now - lastCallTs);
  lastCallTs = now;

  const bool radarActive = radar.update(dt, radarAgg,
      LOG_MOTION_EVENTS ? "[RADAR] motion detected! =====================" : nullptr);
  const bool pirActive = pir.update(dt, pirAgg,
      LOG_MOTION_EVENTS ? "[PIR] motion detected! --------------------" : nullptr);

#if DEBUG
  static uint32_t lastDebugTs = 0;
  if (now - lastDebugTs >= 1000)
  {
    lastDebugTs = now;
    if (radar.present)
      Serial.printf("[DEBUG] RADAR GPIO%d=%d motion=%d\n", PIN_RADAR,
                    digitalRead(PIN_RADAR), radar.motion ? 1 : 0);
    if (pir.present)
      Serial.printf("[DEBUG] PIR GPIO%d=%d motion=%d\n", PIN_PIR,
                    digitalRead(PIN_PIR), pir.motion ? 1 : 0);
  }
#endif
  return radarActive || pirActive;
}
