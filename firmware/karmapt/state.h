#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <Adafruit_SHT4x.h>
#include "config.h"
#include "temperature_validity.h"
#include "temperature_control.h"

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
struct pirStatus
{
  bool present = true;
  bool motion = false;
  bool lastMotion = false;
  uint32_t lastMotionTs = 0;
};
extern pirStatus pir;

// Duty-cycle aggregator: accumulates *time* spent with motion=true vs the
// total elapsed time, fed by read_motion_sensors() every loop() iteration
// (interrupt-driven since Phase 1 — see motion.cpp). This replaced a
// poll-fraction ("was motion true on N out of M samples taken every
// SAMPLE_INTERVAL") scheme, which could miss pulses shorter than the poll
// period entirely.
struct PIRAgg
{
  uint32_t motionMs = 0;
  uint32_t totalMs = 0;
  void addInterval(bool motion, uint32_t ms)
  {
    if (motion) motionMs += ms;
    totalMs += ms;
  }
  float fraction() const { return totalMs ? float(motionMs) / totalMs : 0.0f; }
  void reset() { motionMs = totalMs = 0; }
};
extern PIRAgg pirAgg;

struct RadarStatus
{
  bool present = false;
  bool motion = false;
  bool lastMotion = false;
  uint32_t lastMotionTs = 0;
};
extern RadarStatus radar;

// See PIRAgg above — same duty-cycle scheme for the RADAR channel.
struct RadarAgg
{
  uint32_t motionMs = 0;
  uint32_t totalMs = 0;
  void addInterval(bool motion, uint32_t ms)
  {
    if (motion) motionMs += ms;
    totalMs += ms;
  }
  float fraction() const { return totalMs ? float(motionMs) / totalMs : 0.0f; }
  void reset() { motionMs = totalMs = 0; }
};
extern RadarAgg radarAgg;

// ---------------------------------------------------------
// Live + smoothed sensor readings
// ---------------------------------------------------------
// Validity applies to the most recent raw temperature, not smoothed values.
extern TemperatureValidity temperatureValidity;
extern TemperatureControl temperatureControl;
extern TemperatureSettings temperatureSettings;
extern HeatingActivityControl heatingActivity;
extern float temp, hum;
extern float tempSmooth, humSmooth;
extern float tempPrev, humPrev;
extern float tempGrad, humGrad;
extern float cpuTemp;

// ---------------------------------------------------------
// Aggregation helpers (5-minute publish window)
// ---------------------------------------------------------
struct AggMinMax
{
  float sum = 0;
  float min = 1e6;
  float max = -1e6;
  uint32_t count = 0;
  void add(float v)
  {
    sum += v;
    count++;
    if (v < min) min = v;
    if (v > max) max = v;
  }
  float mean() const { return count ? sum / count : NAN; }
  void reset() { sum = 0; min = 1e6; max = -1e6; count = 0; }
};

extern AggMinMax tempAgg, humAgg;

// ---------------------------------------------------------
// Timing / scheduling state shared across loop() tasks
// ---------------------------------------------------------
extern time_t aggStartTs;
extern uint32_t lastSample;
extern uint32_t lastAgg;
extern uint32_t lastMqttTry;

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
