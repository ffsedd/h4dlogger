#include "H4DMqttPublisher.h"
#include <time.h>

void MqttPublisher::connect()
{
  if (mqtt.connected())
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

void MqttPublisher::sendCSV(unsigned long ts, const char *sensor, const char *metric,
                  float value, bool retained)
{
  if (!mqtt.connected())
    return;

  char topic[96];
  char payload[64];

  // topic: kitchen/sht40/temp
  snprintf(topic, sizeof(topic), "%s/%s/%s", deviceId, sensor, metric);

  // payload: 1774671828,22.341
  snprintf(payload, sizeof(payload), "%lu,%.3f", ts, value);

  mqtt.publish(topic, (uint8_t *)payload, strlen(payload), retained);
}
