#include "H4DMqttPublisher.h"
#include <time.h>
#include <WiFi.h>

void MqttPublisher::connect()
{
  if (!WiFi.isConnected() || mqtt.connected())
    return;

  if (millis() - lastMqttTry < 5000)
    return;

  lastMqttTry = millis();

  Serial.print("MQTT connecting... ");

  // Build LWT topic
  char topicStatus[64];
  snprintf(topicStatus, sizeof(topicStatus), "%s/system/status", deviceId);

  // Last Will payload (offline)
  char willPayload[64];
  snprintf(willPayload, sizeof(willPayload), "%lu,0", (unsigned long)time(nullptr));

  if (mqtt.connect(
          deviceId,
          topicStatus, // LWT topic
          1,
          true, // retain
          willPayload))
  {
    Serial.println("OK");

    mqtt.setKeepAlive(30);
    mqtt.setSocketTimeout(10);

    // publish ONLINE retained
    sendCSV(time(nullptr), "system", "status", 1, true);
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

bool MqttPublisher::sendCSV(unsigned long ts, const char *sensor, const char *metric,
                            float value, bool retained)
{
  if (!isfinite(value)) return false;
  char topic[96];
  char payload[64];
  const int topicLen = snprintf(topic, sizeof(topic), "%s/%s/%s", deviceId, sensor, metric);
  const int len = snprintf(payload, sizeof(payload), "%lu,%.3f", ts, value);
  const bool fits = topicLen > 0 && size_t(topicLen) < sizeof(topic) &&
                    len > 0 && size_t(len) < sizeof(payload);
  if (fits && mqtt.connected() && mqtt.publish(topic, (const uint8_t *)payload, len, retained))
    return true;

  ++failedPublishes;
  Serial.printf("[MQTT] failed %s/%s (total %lu)\n", sensor, metric, (unsigned long)failedPublishes);
  return false;
}
