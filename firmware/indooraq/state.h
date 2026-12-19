#pragma once
#include <Arduino.h>
#include <H4DMotionInput.h>
#include <H4DAggregationWindow.h>
#include <WiFi.h>
#include <Wire.h>
#include <H4DMqttPublisher.h>
#include <WebServer.h>
#include <H4DSht40.h>
#include <H4DFilters.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_TSL2591.h>
#include <SparkFun_SCD4x_Arduino_Library.h>
#include "config.h"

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

extern Sht40Reader shtStat;
extern Adafruit_BMP280 bmp;
extern Adafruit_TSL2591 tsl;
extern SCD4x scd4;

// ---------------------------------------------------------
// Sensor presence / init status
// ---------------------------------------------------------
struct SensorStatus
{
  bool present = false;
  bool initialized = false;
};
extern SensorStatus bmpStat, tslStat, scdStat;

extern bool i2cDevices[128];

// ---------------------------------------------------------
// Motion sensors
// ---------------------------------------------------------
extern MotionInput am312;

// Duty-cycle aggregator: accumulates *time* spent with motion=true vs the
// total elapsed time, fed by read_motion_sensors() every loop() iteration
// (interrupt-driven since Phase 1 — see motion.cpp). This replaced a
// poll-fraction ("was motion true on N out of M samples taken every
// SAMPLE_INTERVAL") scheme, which could miss pulses shorter than the poll
// period entirely.
extern MotionAggregator am312Agg;

extern MotionInput ld1030;

extern MotionAggregator ld1030Agg;

// ---------------------------------------------------------
// Live + smoothed sensor readings
// ---------------------------------------------------------
extern float temp, hum, pres, lux;
extern float luxSmooth;
extern float tempPrev, humPrev, co2Prev;
extern float co2Grad;
extern float co2, co2Smooth;
extern float cpuTemp;

// ---------------------------------------------------------
// Aggregation helpers (5-minute publish window)
// ---------------------------------------------------------
struct AggMean
{
  float sum = 0;
  uint32_t count = 0;
  void add(float v) { sum += v; count++; }
  float mean() const { return count ? sum / count : NAN; }
  void reset() { sum = 0; count = 0; }
};

extern FilteredMeasurement tempFilter, humFilter;
extern AggMean presAgg, luxAgg, co2Agg;

// ---------------------------------------------------------
// Timing / scheduling state shared across loop() tasks
// ---------------------------------------------------------
extern AggregationWindow aggWindow;
extern uint32_t lastSample;

// ---------------------------------------------------------
// WiFi state
// ---------------------------------------------------------
extern uint32_t wifiLastAttempt;
extern uint32_t wifiOfflineSince;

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
