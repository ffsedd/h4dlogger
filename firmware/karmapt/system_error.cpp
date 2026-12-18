#include "system_error.h"
#include "state.h"

SystemError current_system_error() {
  return classify_system_error(WiFi.status() == WL_CONNECTED, mqtt.connected(),
                               otherErrorFlag || (shtStat.present && !shtStat.initialized));
}
