#include <Wire.h>
#include "sensors.h"
#include "config.h"
#include "state.h"
#include "oled_ui.h"

static void clear_sensor_readings()
{
  temp = hum = NAN;
  tempFilter = FilteredMeasurement{};
  humFilter = FilteredMeasurement{};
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

  shtStat.begin(i2cDevices[0x44]);
}

////////////////////////////////////////////////////////////
// SHT4x SENSOR
////////////////////////////////////////////////////////////

void read_fast_sensors()
{
  const bool success = shtStat.read(temp, hum);
  const uint32_t now = millis();
  temperatureValidity.record(success, temp, now);
  const bool valid = temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS);
  if (!valid) temp = hum = NAN;
  tempFilter.update(temp, now);
  humFilter.update(hum, now);
  update_oled_sht40(valid, tempFilter.smooth);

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
    update_oled_sht40(false, NAN);
    error_shown = true;
  }
}

void read_sensors()
{
  read_fast_sensors();

  cpuTemp = temperatureRead();
}
