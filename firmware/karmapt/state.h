#pragma once
#include <Arduino.h>
#include <H4DMotionInput.h>
#include <WiFi.h>
#include <Wire.h>
#include <H4DMqttPublisher.h>
#include <WebServer.h>
#include <Adafruit_SHT4x.h>
#include "config.h"
#include "temperature_validity.h"
#include "temperature_control.h"
#include "temperature_settings_service.h"

////////////////////////////////////////////////////////////
// This header is the one place every module may pull shared
// runtime state from. Each global is *defined* exactly once,
// in state.cpp.
////////////////////////////////////////////////////////////

// ---------------------------------------------------------
// Hardware handles
// ---------------------------------------------------------
extern WebServer server;
extern WiFiClient wifiClient;
extern PubSubClient mqtt;
extern MqttPublisher mqttPublisher;

extern Adafruit_SHT4x sht4;

// ---------------------------------------------------------
// Sensor presence / init status
// ---------------------------------------------------------
struct SensorStatus
{
  bool present = false;
  bool initialized = false;
};
extern SensorStatus shtStat;

extern bool i2cDevices[128];

// ---------------------------------------------------------
// Motion sensors
// ---------------------------------------------------------
extern MotionInput pir;

// Accumulate the elapsed time in each sensor state between motion updates.
extern MotionAggregator pirAgg;

extern MotionInput radar;

extern MotionAggregator radarAgg;

// ---------------------------------------------------------
// Live + smoothed sensor readings
// ---------------------------------------------------------
// Validity applies to the most recent raw temperature, not smoothed values.
extern TemperatureValidity temperatureValidity;
extern TemperatureControl temperatureControl;
extern TemperatureSettings temperatureSettings;
extern TemperatureSettingsService temperatureSettingsService;
extern HeatingActivityControl heatingActivity;
extern float temp, hum;
extern float tempSmooth, humSmooth;
extern float tempGrad, humGrad;
extern float cpuTemp;

// ---------------------------------------------------------
// Aggregation helpers (5-minute publish window)
// ---------------------------------------------------------
extern AggMinMax tempAgg, humAgg;

// ---------------------------------------------------------
// Timing / scheduling state shared across loop() tasks
// ---------------------------------------------------------
extern time_t aggStartTs;
extern uint32_t lastSample;
extern uint32_t lastAgg;

// ---------------------------------------------------------
// WiFi state
// ---------------------------------------------------------
extern uint32_t wifiLastAttempt;

// ---------------------------------------------------------
// OTA state
// ---------------------------------------------------------
extern volatile bool otaInProgress;

// ---------------------------------------------------------
// Onboard-LED error signalling (see leds.cpp)
// ---------------------------------------------------------
// Catch-all "other error" flag any module can raise via
// report_other_error(true/false) (leds.h) for a condition that doesn't
// have its own dedicated onboard-LED code yet. No auto-timeout — whoever
// raises it is responsible for clearing it.
extern volatile bool otherErrorFlag;

// ---------------------------------------------------------
// Small shared utility
// ---------------------------------------------------------
inline float safe(float v) { return (isnan(v) || isinf(v)) ? 0.0f : v; }
