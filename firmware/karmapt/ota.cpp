#include <ArduinoOTA.h>
#include "ota.h"
#include "config.h"
#include "state.h"

void setupOTA()
{
  ArduinoOTA.setHostname(DEVICE_ID);

  ArduinoOTA
      .onStart([]()
               {
        Serial.println("[OTA] Start");
        otaInProgress = true;
      })
      .onEnd([]()
             {
        Serial.println("\n[OTA] End");
        otaInProgress = false;
      })
      .onProgress([](unsigned int progress, unsigned int total)
                  { Serial.printf("[OTA] %u%%\r", progress * 100 / total); })
      .onError([](ota_error_t error)
               {
        otaInProgress = false;
        Serial.printf("[OTA] Error[%u]\n", error);
      });

  ArduinoOTA.begin();
  Serial.println("[OTA] Ready");
}
