#pragma once
#include <PubSubClient.h>

class MqttPublisher
{
public:
  MqttPublisher(PubSubClient &client, const char *deviceId)
      : mqtt(client), deviceId(deviceId) {}

  void connect();
  void sendCSV(unsigned long ts, const char *sensor, const char *metric,
               float value, bool retained = false);

private:
  PubSubClient &mqtt;
  const char *deviceId;
  uint32_t lastMqttTry = 0;
};
