#include "H4DOta.h"

void setupOTA(const char *deviceId, volatile bool &inProgress,
              void (*onStart)(), void (*onEnd)())
{
  ArduinoOTA.setHostname(deviceId);
  ArduinoOTA.onStart([&inProgress, onStart]() {
    Serial.println("[OTA] Start");
    inProgress = true;
    if (onStart) onStart();
  });
  ArduinoOTA.onEnd([&inProgress, onEnd]() {
    Serial.println("\n[OTA] End");
    inProgress = false;
    if (onEnd) onEnd();
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("[OTA] %u%%\r", progress * 100 / total);
  });
  ArduinoOTA.onError([&inProgress](ota_error_t error) {
    inProgress = false;
    Serial.printf("[OTA] Error[%u]\n", error);
  });
  ArduinoOTA.begin();
  Serial.println("[OTA] Ready");
}
