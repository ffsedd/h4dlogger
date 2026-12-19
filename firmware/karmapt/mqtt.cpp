#include "mqtt.h"
#include <H4DWifiConnection.h>
#include "heating_telemetry.h"
#include "config.h"
#include "state.h"

void publish_heating_state()
{
  static HeatingTelemetry previous{};
  static uint32_t lastSent = 0;
  static bool sent = false;
  const time_t timestamp = time(nullptr);
  // Reject unsynchronized wall time (before 2025-01-01 UTC).
  if (!WiFi.isConnected() || !mqtt.connected() || otaInProgress || timestamp < 1735689600) {
    sent = false;
    return;
  }

  const uint32_t now = millis();
  const TemperatureDemand demand = temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS)
      ? temperatureControl.demand() : TemperatureDemand::unavailable;
  const auto current = heating_telemetry(temperatureSettings, heatingActivity.activity(),
                                         demand, shelly_status());
  constexpr uint32_t HEATING_INTERVAL_MS = 60000;
  if (sent && current == previous && now - lastSent < HEATING_INTERVAL_MS) return;

  // Timestamp the observation, independent of the sensor aggregation window.
  bool ok = mqttPublisher.sendCSV(timestamp, "heating", "preset", current.preset_tenths / 10.0f);
  ok &= mqttPublisher.sendCSV(timestamp, "heating", "active", current.activity == HeatingActivity::active);
  ok &= mqttPublisher.sendCSV(timestamp, "heating", "available", current.available);
  if (current.demand != TemperatureDemand::unavailable)
  {
    ok &= mqttPublisher.sendCSV(timestamp, "heating", "inhibit", current.demand == TemperatureDemand::inhibit);
    ok &= mqttPublisher.sendCSV(timestamp, "heating", "temp", temp);
    ok &= mqttPublisher.sendCSV(timestamp, "heating", "temp_smooth", tempFilter.smooth);
    const float slope = tempFilter.slopePerMinute();
    if (isfinite(slope))
      ok &= mqttPublisher.sendCSV(timestamp, "heating", "slope", slope);
  }
  if (current.relay >= 0)
    ok &= mqttPublisher.sendCSV(timestamp, "heating", "relay", current.relay);

  // A partial send triggers a fresh snapshot on the next sample.
  sent = ok;
  previous = current;
  lastSent = now;
}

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

  // Do not publish buffered sensor aggregates while the current reading is invalid.
  const bool tempValid = temperatureValidity.is_valid(millis(), TEMPERATURE_STALE_MS);

  // ---------- Temperature ----------
  if (tempValid && tempFilter.aggregate.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_mean", tempFilter.aggregate.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_min", tempFilter.aggregate.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_max", tempFilter.aggregate.max);
  }

  // ---------- Humidity ----------
  if (tempValid && isfinite(hum) && humFilter.aggregate.count)
  {
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_mean", humFilter.aggregate.mean());
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_min", humFilter.aggregate.min);
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_max", humFilter.aggregate.max);
  }

  // ---------- Gradients (VALIDITY GUARDED) ----------
  const uint16_t MIN_GRAD_SAMPLES = 3;

  if (tempValid && tempFilter.aggregate.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "temp_grad", tempFilter.gradient);

  if (tempValid && isfinite(hum) && humFilter.aggregate.count > MIN_GRAD_SAMPLES)
    mqttPublisher.sendCSV(ts_center, "sht40", "rh_grad", humFilter.gradient);

  // ---------- System ----------
  mqttPublisher.sendCSV(ts_center, "system", "wifi_rssi", WiFi.RSSI());
  mqttPublisher.sendCSV(ts_center, "system", "wifi_tx_power", wifi_tx_power_dbm());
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
  tempFilter.aggregate.reset();
  humFilter.aggregate.reset();
  radarAgg.reset();
  pirAgg.reset();

  // ---------- START NEW AGGREGATION WINDOW ----------
  aggWindow.start(now);

  // ---------- SERIAL PRINT ALL ----------
  if (LOG_MQTT_EVENTS)
  {
    if (tempValid)
    {
      Serial.printf("[MQTT] sht40 temp=%.2f temp_smooth=%.2f temp_grad=%.3f\n",
                    temp, tempFilter.smooth, tempFilter.gradient);
      if (isfinite(hum))
        Serial.printf("[MQTT] sht40 hum=%.2f hum_smooth=%.2f hum_grad=%.3f\n",
                      hum, humFilter.smooth, humFilter.gradient);
    }
    else
      Serial.println("[MQTT] SHT4x data invalid; no sensor metrics published");

    Serial.printf("[MQTT] radar motion=%d\n", radar.motion ? 1 : 0);
  }
}
