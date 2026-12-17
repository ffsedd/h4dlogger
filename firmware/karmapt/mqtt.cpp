#include "mqtt.h"
#include "config.h"
#include "state.h"

////////////////////////////////////////////////////////////
// MQTT CONNECTION
////////////////////////////////////////////////////////////

void connect_MQTT()
{
  if (mqtt.connected())
    return;

  if (millis() - lastMqttTry < 5000)
    return;

  lastMqttTry = millis();

  Serial.print("MQTT connecting... ");

  // Build LWT topic
  char topicStatus[64];
  snprintf(topicStatus, sizeof(topicStatus), "%s/system/status", DEVICE_ID);

  // Last Will payload (offline)
  char willPayload[64];
  snprintf(willPayload, sizeof(willPayload), "%lu,0", (unsigned long)time(nullptr));

  if (mqtt.connect(
          DEVICE_ID,
          topicStatus, // LWT topic
          1,
          true, // retain
          willPayload))
  {
    Serial.println("OK");

    mqtt.setKeepAlive(30);
    mqtt.setSocketTimeout(10);

    // publish ONLINE retained
    mqttSendCSV(time(nullptr), "system", "status", 1, true);
  }
  else
  {
    Serial.print("FAIL rc=");
    Serial.println(mqtt.state());
  }
}

////////////////////////////////////////////////////////////
// MQTT CSV Sender
// topic   = device/sensor/metric
// payload = timestamp,value
////////////////////////////////////////////////////////////

void mqttSendCSV(unsigned long ts, const char *sensor, const char *metric,
                  float value, bool retained)
{
  if (!mqtt.connected())
    return;

  char topic[96];
  char payload[64];

  // topic: kitchen/sht40/temp
  snprintf(topic, sizeof(topic), "%s/%s/%s", DEVICE_ID, sensor, metric);

  // payload: 1774671828,22.341
  snprintf(payload, sizeof(payload), "%lu,%.3f", ts, value);

  mqtt.publish(topic, (uint8_t *)payload, strlen(payload), retained);
}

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
    mqttSendCSV(ts_center, "sht40", "temp_mean", tempAgg.mean());
    mqttSendCSV(ts_center, "sht40", "temp_min", tempAgg.min);
    mqttSendCSV(ts_center, "sht40", "temp_max", tempAgg.max);
  }

  // ---------- Humidity ----------
  if (tempValid && isfinite(hum) && humAgg.count)
  {
    mqttSendCSV(ts_center, "sht40", "rh_mean", humAgg.mean());
    mqttSendCSV(ts_center, "sht40", "rh_min", humAgg.min);
    mqttSendCSV(ts_center, "sht40", "rh_max", humAgg.max);
  }

  // ---------- Gradients (VALIDITY GUARDED) ----------
  const uint16_t MIN_GRAD_SAMPLES = 3;

  if (tempValid && tempAgg.count > MIN_GRAD_SAMPLES)
    mqttSendCSV(ts_center, "sht40", "temp_grad", tempGrad);

  if (tempValid && isfinite(hum) && humAgg.count > MIN_GRAD_SAMPLES)
    mqttSendCSV(ts_center, "sht40", "rh_grad", humGrad);

  // ---------- System ----------
  mqttSendCSV(ts_center, "system", "wifi_rssi", WiFi.RSSI());
  mqttSendCSV(ts_center, "system", "heap", ESP.getFreeHeap());
  mqttSendCSV(ts_center, "system", "heap_min", ESP.getMinFreeHeap());
  mqttSendCSV(ts_center, "system", "uptime", millis() / 1000.0f);

  // ---------- RADAR motion (time-weighted duty cycle, see state.h) ----------
  if (radarAgg.totalMs > 0)
    mqttSendCSV(ts_center, "radar", "motion_fraction", radarAgg.fraction());

  // ---------- PIR motion (time-weighted duty cycle, see state.h) ----------
  if (pirAgg.totalMs > 0)
    mqttSendCSV(ts_center, "pir", "motion_fraction", pirAgg.fraction());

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
