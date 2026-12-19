#include "H4DWifiReconnect.h"

bool WifiReconnect::start()
{
  if (task) return true;
  if (xTaskCreate(run, "wifiTask", 4096, this, 1, &task) != pdPASS)
  {
    task = nullptr;
    Serial.println("[WiFi] failed to start reconnect task");
    return false;
  }
  Serial.println("[WiFi] background reconnect task started");
  return true;
}

// Keep blocking scans off the loop that services MQTT, OTA and sensors.
void WifiReconnect::run(void *context)
{
  auto &self = *static_cast<WifiReconnect *>(context);
  for (;;)
  {
    if (self.requested.exchange(false))
    {
      // An automatic reconnect may finish while the task is waiting.
      if (WiFi.isConnected()) continue;
      const size_t index = self.requestedIndex.load();
      self.attemptedIndex.store(index);
      self.result.store(self.connect(self.levels[index]));
      self.ready.store(true);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void WifiReconnect::request()
{
  if (!start()) return;
  const size_t index = retry.next();
  requestedIndex.store(index);
  Serial.printf("[WiFi] reconnect requested, TX power limit %.2f dBm (background task)\n",
                static_cast<int>(levels[index]) / 4.0);
  requested.store(true);
}

void WifiReconnect::reportResult()
{
  if (ready.exchange(false))
    Serial.printf("[WiFi] background reconnect %s\n",
                  result.load() ? "issued WiFi.begin() to best known AP" : "found no known AP in range");
}
