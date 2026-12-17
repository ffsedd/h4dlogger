#include "leds.h"
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// ONBOARD LED — 4-BIT FRAMED ERROR CODE
////////////////////////////////////////////////////////////
//
// Single-color, active-LOW onboard LED (GPIO8, see config.h). Loops a
// 4-bit pattern: bit 0 and bit 3 are always 1 (start/stop framing bits),
// the middle two bits encode current system state:
//
//   1 0 0 1   OK
//   1 1 1 1   WiFi not connected
//   1 0 1 1   MQTT not connected
//   1 1 0 1   other error
//
// Checked in that priority order every time a new pass starts (WiFi loss
// is worth knowing about even if MQTT also happens to be down as a
// result of it). Non-blocking -- advanced a bit-slot at a time from
// updateOnboardLED().
////////////////////////////////////////////////////////////

enum class SysCode : uint8_t
{
  OK,
  WIFI_DOWN,
  MQTT_DOWN,
  OTHER
};

static const bool onboardCodeBits[4][4] = {
    {1, 0, 0, 0}, // OK
    {1, 1, 1, 1}, // WIFI_DOWN
    {1, 0, 1, 1}, // MQTT_DOWN
    {1, 0, 0, 1}, // OTHER
};

static constexpr uint32_t OB_BIT_SLOT_MS = 200;  // 4 bits × 200 ms = .8 s
static constexpr uint32_t OB_GAP_MS = 4000;       // then wait 4 s before repeating

static uint8_t obBitIndex = 0;
static bool obInGap = false;
static uint32_t obPhaseStart = 0;
static SysCode obActiveCode = SysCode::OK;

static bool onboardLedOn = false;

bool onboardLedIsOn()
{
  return onboardLedOn;
}

static inline void onboardWrite(bool on)
{
  onboardLedOn = on;
  digitalWrite(PIN_ONBOARD_LED, on ? LOW : HIGH); // active-LOW
}

void report_other_error(bool active)
{
  otherErrorFlag = active;
}

// Any I2C sensor that was detected on the bus but failed init counts as
// an "other" error automatically -- no extra wiring needed for that case.
static bool anySensorFailed()
{
  return shtStat.present && !shtStat.initialized;
}

static SysCode currentSysCode()
{
  if (WiFi.status() != WL_CONNECTED)
    return SysCode::WIFI_DOWN;
  if (!mqtt.connected())
    return SysCode::MQTT_DOWN;
  if (otherErrorFlag || anySensorFailed())
    return SysCode::OTHER;
  return SysCode::OK;
}

void setupOnboardLED()
{
  pinMode(PIN_ONBOARD_LED, OUTPUT);

  obActiveCode = SysCode::OK; // corrected at the end of the first pass below
  obBitIndex = 0;
  obInGap = false;
  obPhaseStart = millis();
  onboardWrite(onboardCodeBits[(uint8_t)obActiveCode][0]); // show bit 0 immediately
}

void updateOnboardLED()
{
  uint32_t now = millis();

  if (obInGap)
  {
    if (now - obPhaseStart >= OB_GAP_MS)
    {
      obInGap = false;
      obBitIndex = 0;
      obPhaseStart = now;
      obActiveCode = currentSysCode(); // re-evaluate once per pass, not mid-code
      onboardWrite(onboardCodeBits[(uint8_t)obActiveCode][0]);
    }
    return;
  }

  if (now - obPhaseStart >= OB_BIT_SLOT_MS)
  {
    obBitIndex++;
    obPhaseStart = now;

    if (obBitIndex >= 4)
    {
      onboardWrite(false);
      obInGap = true;
      return;
    }

    onboardWrite(onboardCodeBits[(uint8_t)obActiveCode][obBitIndex]);
  }
}
