#pragma once
#include <ArduinoOTA.h>

void setupOTA(const char *deviceId, volatile bool &inProgress,
              void (*onStart)() = nullptr, void (*onEnd)() = nullptr);
