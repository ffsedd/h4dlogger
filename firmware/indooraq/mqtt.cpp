#include "mqtt.h"
#include <H4DWifiConnection.h>
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// PUBLISH AGGREGATED DATA
////////////////////////////////////////////////////////////

void publish_Agg_values()
{
  if (!WiFi.isConnected() || !mqtt.connected())
    return;

  const uint32_t now = millis();
  const time_t end = time(nullptr);
  if (end < 24 * 3600) return;  // Wait for the same clock check as NTP setup.
  const time_t ts_center = aggWindow.midpoint(now, end);

  // ---------- Temperature ----------
  if (tempFilter.aggregate.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_mean", tempFilter.aggregate.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_min", tempFilter.aggregate.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_max", tempFilter.aggregate.max);
  }

  // ---------- Humidity ----------
  if (humFilter.aggregate.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_mean", humFilter.aggregate.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_min", humFilter.aggregate.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_max", humFilter.aggregate.max);
  }

  // ---------- Pressure ----------
  if (presAgg.count)
    mqttPublisher.sendCSV(ts_center, "bmp280", "pressure_mean", presAgg.mean());

  // ---------- Light ----------
  if (luxAgg.count)
    mqttPublisher.sendCSV(ts_center, "tsl2591", "lux_mean", luxAgg.mean());

  // ---------- Gradients (VALIDITY GUARDED) ----------
  const uint16_t MIN_GRAD_SAMPLES = 3;

  if (tempFilter.aggregate.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_grad", tempFilter.gradient);

  if (humFilter.aggregate.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_grad", humFilter.gradient);

  if (isfinite(co2Grad) && co2Agg.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "scd40", "co2_grad", co2Grad);

  // ---------- System ----------
  mqttPublisher.sendCSV(ts_center, "system", "wifi_rssi", WiFi.RSSI());
  mqttPublisher.sendCSV(ts_center, "system", "wifi_tx_power", wifi_tx_power_dbm());
  mqttPublisher.sendCSV(ts_center, "system", "heap", ESP.getFreeHeap());
  mqttPublisher.sendCSV(ts_center, "system", "heap_min", ESP.getMinFreeHeap());
  mqttPublisher.sendCSV(ts_center, "system", "uptime", millis() / 1000.0f);

  // ---------- CO2 ----------
  if (isfinite(co2Smooth))
    mqttPublisher.sendCSV(ts_center, "scd40", "co2_smooth", co2Smooth);

  // ---------- LD1030 motion (time-weighted duty cycle, see state.h) ----------
  if (ld1030Agg.totalMs > 0)
    mqttPublisher.sendCSV(ts_center, "ld1020", "motion_fraction", ld1030Agg.fraction());

  // ---------- AM312 motion (time-weighted duty cycle, see state.h) ----------
  if (am312Agg.totalMs > 0)
    mqttPublisher.sendCSV(ts_center, "am312", "motion_fraction", am312Agg.fraction());

  // ---------- RESET AGGREGATORS ----------
  tempFilter.aggregate.reset();
  humFilter.aggregate.reset();
  presAgg.reset();
  luxAgg.reset();
  ld1030Agg.reset();
  am312Agg.reset();
  co2Agg.reset(); // IMPORTANT for gradient validity

  // ---------- START NEW AGGREGATION WINDOW ----------
  aggWindow.start(now);

  // ---------- SERIAL PRINT ALL ----------
  if (LOG_MQTT_EVENTS)
  {
    Serial.printf("[MQTT] sht40 temp=%.2f temp_smooth=%.2f temp_grad=%.3f\n",
                  temp, tempFilter.smooth, tempFilter.gradient);

    Serial.printf("[MQTT] sht40 hum=%.2f hum_smooth=%.2f hum_grad=%.3f\n",
                  hum, humFilter.smooth, humFilter.gradient);

    Serial.printf("[MQTT] scd40 co2=%.0f co2_smooth=%.0f co2_grad=%.3f\n",
                  co2, co2Smooth, co2Grad);

    Serial.printf("[MQTT] bmp280 pressure=%.2f\n", pres);
    Serial.printf("[MQTT] tsl2591 lux=%.2f\n", lux);
    Serial.printf("[MQTT] ld1030 motion=%d\n", ld1030.motion ? 1 : 0);
  }
}
