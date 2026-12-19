#include "mqtt.h"
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// PUBLISH AGGREGATED DATA
////////////////////////////////////////////////////////////

void publish_Agg_values()
{
  if (!mqtt.connected())
    return;

  // Initialize aggregation window start
  if (aggStartTs == 0)
    aggStartTs = time(nullptr);

  // Correct CENTER timestamp of aggregation interval
  const time_t ts_center = aggStartTs + (AGG_INTERVAL / 2000); // ms -> s /2

  // Do not publish buffered sensor aggregates while the current reading is invalid.
  const bool tempValid = temperatureValidity.is_valid(millis(), TEMPERATURE_STALE_MS);

  // ---------- Temperature ----------
  if (tempValid && tempAgg.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_mean", tempAgg.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_min", tempAgg.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_max", tempAgg.max);
  }

  // ---------- Humidity ----------
  if (tempValid && isfinite(hum) && humAgg.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_mean", humAgg.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_min", humAgg.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_max", humAgg.max);
  }

  // ---------- Gradients (VALIDITY GUARDED) ----------
  const uint16_t MIN_GRAD_SAMPLES = 3;

  if (tempValid && tempAgg.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_grad", tempGrad);

  if (tempValid && isfinite(hum) && humAgg.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_grad", humGrad);

  // ---------- System ----------
  mqttPublisher.sendCSV(ts_center, "system", "wifi_rssi", WiFi.RSSI());
  mqttPublisher.sendCSV(ts_center, "system", "heap", ESP.getFreeHeap());
  mqttPublisher.sendCSV(ts_center, "system", "heap_min", ESP.getMinFreeHeap());
  mqttPublisher.sendCSV(ts_center, "system", "uptime", millis() / 1000.0f);

  // ---------- RADAR motion (time-weighted duty cycle, see state.h) ----------
  if (radarAgg.totalMs > 0)
    mqttPublisher.sendCSV(ts_center, "radar", "motion_fraction", radarAgg.fraction());

  // ---------- PIR motion (time-weighted duty cycle, see state.h) ----------
  if (pirAgg.totalMs > 0)
    mqttPublisher.sendCSV(ts_center, "pir", "motion_fraction", pirAgg.fraction());

  // ---------- RESET AGGREGATORS ----------
  tempAgg.reset();
  humAgg.reset();
  radarAgg.reset();
  pirAgg.reset();

  // ---------- START NEW AGGREGATION WINDOW ----------
  aggStartTs = time(nullptr);
  lastAgg = millis();

  // ---------- SERIAL PRINT ALL ----------
  if (LOG_MQTT_EVENTS)
  {
    if (tempValid)
    {
      Serial.printf("[MQTT] sht40 temp=%.2f temp_smooth=%.2f temp_grad=%.3f\n",
                    temp, tempSmooth, tempGrad);
      if (isfinite(hum))
        Serial.printf("[MQTT] sht40 hum=%.2f hum_smooth=%.2f hum_grad=%.3f\n",
                      hum, humSmooth, humGrad);
    }
    else
      Serial.println("[MQTT] SHT4x data invalid; no sensor metrics published");

    Serial.printf("[MQTT] radar motion=%d\n", radar.motion ? 1 : 0);
  }
}
