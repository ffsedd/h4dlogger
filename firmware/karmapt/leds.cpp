#include "leds.h"
#include "config.h"
#include "state.h"
#include "system_error.h"

////////////////////////////////////////////////////////////
// ONBOARD LED — 4-BIT ERROR CODE
// The bit sequences below are sent in order, followed by a four-second gap.
// Errors are prioritized as Wi-Fi, MQTT, then other.
////////////////////////////////////////////////////////////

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
static SystemError obActiveCode = SystemError::none;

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

void setupOnboardLED()
{
  pinMode(PIN_ONBOARD_LED, OUTPUT);

  obActiveCode = SystemError::none; // corrected at the end of the first pass below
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
      obActiveCode = current_system_error(); // re-evaluate once per pass, not mid-code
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
