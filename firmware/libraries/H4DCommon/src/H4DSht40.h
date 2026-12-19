#pragma once
#include <Adafruit_SHT4x.h>
#include <Wire.h>

class Sht40Reader
{
public:
  bool present = false;
  bool initialized = false;

  void begin(bool detected)
  {
    present = detected;
    if (!present) return;
    initialized = sensor.begin(&Wire);
    Serial.printf("[SHT4x] init... %s\n", initialized ? "OK" : "FAIL");
  }

  bool read(float &temperature, float &humidity)
  {
    temperature = humidity = NAN;
    if (!initialized)
    {
      initialized = sensor.begin(&Wire);
      if (!initialized) return false;
      present = true;
    }

    sensors_event_t h, t;
    if (!sensor.getEvent(&h, &t))
    {
      initialized = false;  // Retry initialization on the next sample.
      return false;
    }

    if (!isfinite(t.temperature) || t.temperature < -40 || t.temperature > 125)
      return false;
    temperature = t.temperature;
    if (isfinite(h.relative_humidity) && h.relative_humidity >= 0 && h.relative_humidity <= 100)
      humidity = h.relative_humidity;
    return true;
  }

private:
  Adafruit_SHT4x sensor;
};
