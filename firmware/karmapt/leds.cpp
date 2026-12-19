#include "leds.h"
#include <H4DOnboardLed.h>
#include "config.h"
#include "state.h"
#include "system_error.h"

static H4DOnboardLed onboard;

bool onboardLedIsOn()
{
  return onboard.isOn();
}

void report_other_error(bool active)
{
  otherErrorFlag = active;
}

void setupOnboardLED()
{
  onboard.begin(PIN_ONBOARD_LED);
}

void updateOnboardLED()
{
  onboard.update(current_system_error(), millis());
}
