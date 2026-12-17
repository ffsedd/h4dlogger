#include <Wire.h>
#include "sensors.h"
#include "config.h"
#include "state.h"
#include "motion.h"
#include "oled_ui.h"

////////////////////////////////////////////////////////////
// FILTERS (local to this module — nothing else needs the
// EMA instances directly, only the smoothed values in state.h)
////////////////////////////////////////////////////////////

struct EMA
{
  float tau, value;
  EMA(float tau_sec) : tau(tau_sec), value(NAN) {}
  float update(float v, float dt)
  {
    float a = dt / (tau + dt);
    if (isnan(value))
      value = v;
    else
      value += a * (v - value);
    return value;
  }
};

static EMA tempLPF(10.0f), humLPF(10.0f);
static EMA tempGradLPF(120.0f), humGradLPF(120.0f);

static float tempHist[3] = {NAN, NAN, NAN};
static float humHist[3] = {NAN, NAN, NAN};

// Do not carry pre-fault samples into a fresh reading or a later MQTT window.
static void clear_sensor_readings()
{
  temp = hum = tempSmooth = humSmooth = NAN;
  tempGrad = humGrad = 0;
  tempLPF.value = humLPF.value = NAN;
  tempGradLPF.value = humGradLPF.value = NAN;
  for (size_t i = 0; i < 3; ++i) tempHist[i] = humHist[i] = NAN;
  tempAgg.reset();
  humAgg.reset();
}

static inline void push3(float *h, float v)
{
  h[0] = h[1];
  h[1] = h[2];
  h[2] = v;
}

////////////////////////////////////////////////////////////
// I2C DISCOVERY
////////////////////////////////////////////////////////////

bool is_known_i2c_addr(uint8_t addr)
{
  return addr == 0x3C || addr == 0x44;
}

void scan_i2c_devices()
{
  Serial.println("\n========== I2C SCAN ==========");
  uint8_t found = 0;
  for (uint8_t addr = 1; addr < 127; addr++)
  {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0)
    {
      i2cDevices[addr] = true;
      Serial.printf("[I2C] 0x%02X  %s\n", addr, is_known_i2c_addr(addr) ? "KNOWN" : "UNKNOWN \u26A0");
      found++;
    }
    else if (err == 4)
    {
      Serial.printf("[I2C] 0x%02X ERROR\n", addr);
    }
  }
  Serial.printf("[I2C] Total: %u\n", found);
  Serial.println("===============================\n");
}

void init_i2c_sensors()
{
  Serial.println("[BOOT] Detecting sensors...");

  shtStat.present = i2cDevices[0x44];
  if (shtStat.present)
  {
    shtStat.initialized = sht4.begin(&Wire);
    Serial.printf("[SHT4x] init... %s\n", shtStat.initialized ? "OK" : "FAIL");
  }


}

////////////////////////////////////////////////////////////
// SHT4x SENSOR
////////////////////////////////////////////////////////////

void read_fast_sensors()
{
  const float dt = SAMPLE_INTERVAL / 1000.0f;

  // Motion is no longer read here -- it's interrupt-driven (Phase 1) and
  // drained once per loop() iteration by read_motion_sensors(), called
  // directly from indooraq.ino so its timing isn't tied to SAMPLE_INTERVAL.

  // Retry initialization if the sensor was absent or failed at boot.
  if (!shtStat.initialized)
  {
    shtStat.initialized = sht4.begin(&Wire);
    if (shtStat.initialized) shtStat.present = true;
  }

  if (shtStat.initialized)
  {
    sensors_event_t h, t;
    const bool success = sht4.getEvent(&h, &t);
    const float reading = success ? t.temperature : NAN;
    temperatureValidity.record(success, reading, millis());
    const bool valid = temperatureValidity.is_valid(millis(), TEMPERATURE_STALE_MS);
    update_oled_sht40(valid, reading, success ? h.relative_humidity : NAN);
    if (valid)
    {
      temp = t.temperature;
      tempSmooth = tempLPF.update(temp, dt);
      push3(tempHist, tempSmooth);
      if (!isnan(tempHist[0]))
        tempGrad = tempGradLPF.update((tempHist[2] - tempHist[0]) / (2.0f * dt), dt);
      tempAgg.add(tempSmooth);

      hum = h.relative_humidity;
      if (isfinite(hum) && hum >= 0.0f && hum <= 100.0f)
      {
        humSmooth = humLPF.update(hum, dt);
        push3(humHist, humSmooth);
        if (!isnan(humHist[0]))
          humGrad = humGradLPF.update((humHist[2] - humHist[0]) / (2.0f * dt), dt);
        humAgg.add(humSmooth);
      }
      else
        hum = NAN;
    }
    else
      clear_sensor_readings();
  }

  if (LOG_VALUES)
  {
    if (temperatureValidity.is_valid(millis(), TEMPERATURE_STALE_MS))
      Serial.printf("[FastSensors] %.2f C | %.2f %%\n", temp, hum);
    else
      Serial.println("[FastSensors] temperature invalid");
  }
}

void expire_temperature()
{
  const uint32_t now = millis();
  const bool was_valid = temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS);
  temperatureValidity.expire(now, TEMPERATURE_STALE_MS);
  if (!was_valid && isfinite(temp)) clear_sensor_readings();

  // A stale or failed reading must not remain on screen as a fresh value.
  static bool error_shown = false;
  if (was_valid) error_shown = false;
  else if (temperatureValidity.has_sample() && !error_shown)
  {
    update_oled_sht40(false, NAN, NAN);
    error_shown = true;
  }
}

void read_sensors()
{
  read_fast_sensors();

  cpuTemp = temperatureRead();
}
