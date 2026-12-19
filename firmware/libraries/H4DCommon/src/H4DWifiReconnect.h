#pragma once
#include "H4DWifiConnection.h"
#include "WifiPowerRetry.h"
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// The task and the power table must live for the lifetime of the sketch.
class WifiReconnect
{
public:
  template <size_t N>
  WifiReconnect(const wifi_power_t (&levels)[N], bool (*connect)(wifi_power_t))
      : levels(levels), connect(connect), retry(N) {}

  bool start();
  bool pending() const { return requested.load(); }
  void connected() { retry.connected(attemptedIndex.load()); }
  void request();
  void reportResult();

private:
  static void run(void *context);
  const wifi_power_t *levels;
  bool (*connect)(wifi_power_t);
  WifiPowerRetry retry;
  TaskHandle_t task = nullptr;
  std::atomic<bool> requested{false}, ready{false}, result{false};
  std::atomic<size_t> requestedIndex{0}, attemptedIndex{0};
};
