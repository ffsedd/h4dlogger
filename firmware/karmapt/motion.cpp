#include "motion.h"
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// PHASE 1 — INTERRUPT-DRIVEN MOTION HANDLING
//
// The PIR and radar outputs are asynchronous digital edges, not
// something that belongs on a fixed poll timer. Each pin gets a CHANGE
// interrupt; the ISR does the absolute minimum (read the pin, stamp
// millis()) and nothing else -- no Serial, no float math, no aggregator
// work inside ISR context. read_motion_sensors() (called every loop()
// iteration) drains that captured state under a critical section and
// does the real bookkeeping.
////////////////////////////////////////////////////////////

static portMUX_TYPE pirMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool pir_isrMotion = false;
static volatile bool pir_motionPending = false;
static volatile uint32_t pir_lastEdgeTs = 0;
static volatile uint32_t pirEdgeCount = 0;
static volatile uint32_t pirHighCount = 0;

static portMUX_TYPE radarMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool radar_isrMotion = false;
static volatile bool radar_motionPending = false;
static volatile uint32_t radar_lastEdgeTs = 0;

static void IRAM_ATTR isr_pir()
{
  portENTER_CRITICAL_ISR(&pirMux);
  pir_isrMotion = digitalRead(PIN_PIR);
  pirEdgeCount++;
  if (pir_isrMotion) { pirHighCount++; pir_motionPending = true; }
  pir_lastEdgeTs = millis();
  portEXIT_CRITICAL_ISR(&pirMux);
}

static void IRAM_ATTR isr_radar()
{
  portENTER_CRITICAL_ISR(&radarMux);
  radar_isrMotion = digitalRead(PIN_RADAR);
  if (radar_isrMotion) radar_motionPending = true;
  radar_lastEdgeTs = millis();
  portEXIT_CRITICAL_ISR(&radarMux);
}

void pirInterruptCounts(uint32_t &edges, uint32_t &highs)
{
  portENTER_CRITICAL(&pirMux);
  edges = pirEdgeCount;
  highs = pirHighCount;
  portEXIT_CRITICAL(&pirMux);
}

void setup_RADAR()
{
  if (RADAR_PRESENT)
  {
    pinMode(PIN_RADAR, INPUT);
    radar.present = true;
    radar.motion = digitalRead(PIN_RADAR);
    radar.lastMotion = radar.motion;
    radar_isrMotion = radar.motion;
    attachInterrupt(digitalPinToInterrupt(PIN_RADAR), isr_radar, CHANGE);
    Serial.printf("[RADAR] initialized on GPIO%d (interrupt-driven)\n", PIN_RADAR);
  }
  else
  {
    radar.present = false;
    radar.motion = false;
    Serial.println("[RADAR] not present");
  }
}

void setup_PIR()
{
  if (PIR_PRESENT)
  {
    pinMode(PIN_PIR, INPUT);
    pir.present = true;
    pir.motion = digitalRead(PIN_PIR);
    pir.lastMotion = pir.motion;
    pir_isrMotion = pir.motion;
    attachInterrupt(digitalPinToInterrupt(PIN_PIR), isr_pir, CHANGE);
    Serial.printf("[PIR] initialized on GPIO%d (interrupt-driven)\n", PIN_PIR);
  }
  else
  {
    pir.present = false;
    pir.motion = false;
    Serial.println("[PIR] not present");
  }
}

bool read_motion_sensors()
{
  bool anyMotion = false;
  static uint32_t lastCallTs = 0;
  uint32_t now = millis();
  // Elapsed time since the previous call -- this is the interval we
  // attribute to whatever state each sensor was in *before* this update
  // (skip on the very first call, there's nothing to attribute yet).
  uint32_t dt = (lastCallTs == 0) ? 0 : (now - lastCallTs);
  lastCallTs = now;

  if (radar.present)
  {
    portENTER_CRITICAL(&radarMux);
    bool motion = radar_isrMotion;
    bool pending = radar_motionPending;
    radar_motionPending = false;
    uint32_t edgeTs = radar_lastEdgeTs;
    portEXIT_CRITICAL(&radarMux);

    if (dt)
      radarAgg.addInterval(radar.lastMotion, dt);

    anyMotion = anyMotion || motion || pending;
    radar.motion = motion;
    if (motion)
      radar.lastMotionTs = edgeTs;
    if (LOG_MOTION_EVENTS && motion && !radar.lastMotion)
      Serial.println("[RADAR] motion detected! =====================");
    radar.lastMotion = motion;
  }

  if (pir.present)
  {
    portENTER_CRITICAL(&pirMux);
    bool motion = pir_isrMotion;
    bool pending = pir_motionPending;
    pir_motionPending = false;
    uint32_t edgeTs = pir_lastEdgeTs;
    portEXIT_CRITICAL(&pirMux);

    if (dt)
      pirAgg.addInterval(pir.lastMotion, dt);

    anyMotion = anyMotion || motion || pending;
    pir.motion = motion;
    if (motion)
      pir.lastMotionTs = edgeTs;
    if (LOG_MOTION_EVENTS && motion && !pir.lastMotion)
      Serial.println("[PIR] motion detected! --------------------");
    pir.lastMotion = motion;
  }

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
  return anyMotion;
}
