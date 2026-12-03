#include "motion.h"
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// PHASE 1 — INTERRUPT-DRIVEN MOTION HANDLING
//
// The AM312 / LD1030 outputs are asynchronous digital edges, not
// something that belongs on a fixed poll timer. Each pin gets a CHANGE
// interrupt; the ISR does the absolute minimum (read the pin, stamp
// millis()) and nothing else -- no Serial, no float math, no aggregator
// work inside ISR context. read_motion_sensors() (called every loop()
// iteration) drains that captured state under a critical section and
// does the real bookkeeping.
////////////////////////////////////////////////////////////

static portMUX_TYPE am312Mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool am312_isrMotion = false;
static volatile uint32_t am312_lastEdgeTs = 0;
static volatile uint32_t am312EdgeCount = 0;
static volatile uint32_t am312HighCount = 0;

static portMUX_TYPE ld1030Mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool ld1030_isrMotion = false;
static volatile uint32_t ld1030_lastEdgeTs = 0;

static void IRAM_ATTR isr_am312()
{
  portENTER_CRITICAL_ISR(&am312Mux);
  am312_isrMotion = digitalRead(PIN_AM312);
  am312EdgeCount++;
  if (am312_isrMotion) am312HighCount++;
  am312_lastEdgeTs = millis();
  portEXIT_CRITICAL_ISR(&am312Mux);
}

static void IRAM_ATTR isr_ld1030()
{
  portENTER_CRITICAL_ISR(&ld1030Mux);
  ld1030_isrMotion = digitalRead(PIN_LD1030);
  ld1030_lastEdgeTs = millis();
  portEXIT_CRITICAL_ISR(&ld1030Mux);
}

void am312InterruptCounts(uint32_t &edges, uint32_t &highs)
{
  portENTER_CRITICAL(&am312Mux);
  edges = am312EdgeCount;
  highs = am312HighCount;
  portEXIT_CRITICAL(&am312Mux);
}

void setup_LD1030()
{
  if (LD1030_PRESENT)
  {
    pinMode(PIN_LD1030, INPUT);
    ld1030.present = true;
    ld1030.motion = digitalRead(PIN_LD1030);
    ld1030.lastMotion = ld1030.motion;
    ld1030_isrMotion = ld1030.motion;
    attachInterrupt(digitalPinToInterrupt(PIN_LD1030), isr_ld1030, CHANGE);
    Serial.printf("[LD1030] initialized on GPIO%d (interrupt-driven)\n", PIN_LD1030);
  }
  else
  {
    ld1030.present = false;
    ld1030.motion = false;
    Serial.println("[LD1030] not present");
  }
}

void setup_AM312()
{
  if (AM312_PRESENT)
  {
    pinMode(PIN_AM312, INPUT);
    am312.present = true;
    am312.motion = digitalRead(PIN_AM312);
    am312.lastMotion = am312.motion;
    am312_isrMotion = am312.motion;
    attachInterrupt(digitalPinToInterrupt(PIN_AM312), isr_am312, CHANGE);
    Serial.printf("[AM312] initialized on GPIO%d (interrupt-driven)\n", PIN_AM312);
  }
  else
  {
    am312.present = false;
    am312.motion = false;
    Serial.println("[AM312] not present");
  }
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

  if (ld1030.present)
  {
    portENTER_CRITICAL(&ld1030Mux);
    bool motion = ld1030_isrMotion;
    uint32_t edgeTs = ld1030_lastEdgeTs;
    portEXIT_CRITICAL(&ld1030Mux);

    if (dt)
      ld1030Agg.addInterval(ld1030.lastMotion, dt);

    ld1030.motion = motion;
    if (motion)
      ld1030.lastMotionTs = edgeTs;
    if (LOG_MOTION_EVENTS && motion && !ld1030.lastMotion)
      Serial.println("[LD1030] motion detected! =====================");
    ld1030.lastMotion = motion;
  }

  if (am312.present)
  {
    portENTER_CRITICAL(&am312Mux);
    bool motion = am312_isrMotion;
    uint32_t edgeTs = am312_lastEdgeTs;
    portEXIT_CRITICAL(&am312Mux);

    if (dt)
      am312Agg.addInterval(am312.lastMotion, dt);

    am312.motion = motion;
    if (motion)
      am312.lastMotionTs = edgeTs;
    if (LOG_MOTION_EVENTS && motion && !am312.lastMotion)
      Serial.println("[AM312] motion detected! --------------------");
    am312.lastMotion = motion;
  }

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
