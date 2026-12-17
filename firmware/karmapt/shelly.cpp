#include "shelly.h"
#include "shelly_schedule.h"
#include "shelly_response.h"
#include "config.h"
#include "state.h"
#include <HTTPClient.h>
#include <WiFi.h>

namespace {
struct Snapshot {
  TemperatureDemand demand = TemperatureDemand::unavailable;
  uint32_t sample_ms = 0;
  uint32_t generation = 0;
};
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
Snapshot current;
ShellyStatus reported = {false, false, false, TemperatureDemand::unavailable};

Snapshot snapshot()
{
  portENTER_CRITICAL(&mux);
  Snapshot copy = current;
  portEXIT_CRITICAL(&mux);
  return copy;
}

void report(ShellyStatus value)
{
  portENTER_CRITICAL(&mux);
  reported = value;
  portEXIT_CRITICAL(&mux);
}

bool usable(const Snapshot &s)
{
  return s.demand != TemperatureDemand::unavailable && !otaInProgress &&
         WiFi.isConnected() &&
         static_cast<uint32_t>(millis() - s.sample_ms) <= TEMPERATURE_STALE_MS;
}

// Both endpoints return getStatus() from the installed script. A valid reply
// reports the AUTO request separately from the actual relay and active mode.
bool request(bool post, TemperatureDemand demand, ShellyStatus &result)
{
  WiFiClient client;
  HTTPClient http;
  const String url = String(SHELLY_SCRIPT_URL) + (post ? "/auto" : "/status");
  http.setConnectTimeout(2000);
  http.setTimeout(2000);
  if (!http.begin(client, url)) return false;
  int code;
  if (post) {
    http.addHeader("Content-Type", "application/json");
    code = http.POST(demand == TemperatureDemand::permit
                         ? "{\"demand\":true}" : "{\"demand\":false}");
  } else {
    code = http.GET();
  }
  if (code != 200) { http.end(); return false; }
  String body = http.getString();
  http.end();
  return parse_shelly_response(body.c_str(), post, demand, result);
}

void task(void *)
{
  ShellySchedule schedule;
  bool needs_fresh_sample = false;
  uint32_t fault_at = 0;
  for (;;) {
    Snapshot s = snapshot();
    if (!usable(s)) {
      schedule.invalidate();
      needs_fresh_sample = true;
      fault_at = millis();
      report({false, false, false, TemperatureDemand::unavailable});
    } else if (needs_fresh_sample && !shelly_sample_at_or_after(s.sample_ms, fault_at)) {
      // Wait for a new successful sensor sample after an outage or OTA.
    } else if (schedule.due(millis(), s.demand)) {
      needs_fresh_sample = false;
      ShellyStatus result = {false, false, false, TemperatureDemand::unavailable};
      // Validate the link and status before sending any new AUTO command.
      if (!request(false, s.demand, result)) {
        fault_at = millis();
        needs_fresh_sample = true;
        schedule.failure(fault_at);
        report({false, false, false, TemperatureDemand::unavailable});
      } else {
        Snapshot latest = snapshot();
        // Drop a pending command if the decision or its validity changed while
        // the status request was in flight. Always check actual sample age.
        if (!usable(latest) || latest.generation != s.generation) {
          schedule.invalidate();
          report({false, false, false, TemperatureDemand::unavailable});
        } else if (request(true, latest.demand, result)) {
          schedule.success(millis(), latest.demand);
          report(result);
        } else {
          fault_at = millis();
          needs_fresh_sample = true;
          schedule.failure(fault_at);
          report({false, false, false, TemperatureDemand::unavailable});
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
}
} // namespace

void start_shelly_task()
{
  if (xTaskCreate(task, "shelly", 6144, nullptr, 1, nullptr) != pdPASS)
    Serial.println("[Shelly] Failed to start task; heater control disabled");
}

void update_shelly_demand(TemperatureDemand demand, uint32_t sample_ms)
{
  portENTER_CRITICAL(&mux);
  if (current.demand != demand) ++current.generation;
  current.demand = demand;
  current.sample_ms = sample_ms;
  portEXIT_CRITICAL(&mux);
}

ShellyStatus shelly_status()
{
  portENTER_CRITICAL(&mux);
  ShellyStatus copy = reported;
  portEXIT_CRITICAL(&mux);
  return copy;
}
