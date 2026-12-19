#include <H4DJsonNumber.h>
#include "status.h"
#include "config.h"
#include "state.h"
#include "leds.h"
#include "motion.h"
#include "shelly.h"
#include <esp_wifi.h>

void print_sysinfo()
{
  Serial.println("========== SYSTEM ==========");

  Serial.printf("CPU: %u MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("Heap: %u (min %u)\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());

  Serial.printf("WiFi RSSI: %d dBm\n", WiFi.RSSI());
  Serial.printf("IP: %s\n", WiFi.localIP().toString().c_str());

  Serial.println("\nSensors:");

  Serial.printf("SHT4x   : %s / %s\n",
                shtStat.present ? "present" : "missing",
                shtStat.initialized ? "OK" : "FAIL");

  Serial.println("============================\n");
}

String jsonData()
{
  char buf[1600];
  uint32_t pirEdges, pirHighs;
  pirInterruptCounts(pirEdges, pirHighs);
  const uint32_t now = millis();
  const bool tempValid = temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS);
  const TemperatureDemand demand = tempValid && !otaInProgress
      ? temperatureControl.demand() : TemperatureDemand::unavailable;
  const char *demandJson = demand == TemperatureDemand::permit ? "permit" :
                           demand == TemperatureDemand::inhibit ? "inhibit" : "unavailable";
  ShellyStatus shelly = shelly_status();
  if (!tempValid || otaInProgress || !WiFi.isConnected())
    shelly = {false, false, false, TemperatureDemand::unavailable};
  const char *acceptedJson = shelly.accepted == TemperatureDemand::permit ? "permit" :
                             shelly.accepted == TemperatureDemand::inhibit ? "inhibit" : "unavailable";
  const char *relayJson = !shelly.relay_known ? "null" : shelly.relay_on ? "true" : "false";
  char tempJson[24] = "null", humJson[24] = "null";
  char tempSmoothJson[24] = "null", humSmoothJson[24] = "null";
  char tempGradJson[24] = "null", humGradJson[24] = "null";
  char tempAgeJson[16] = "null";
  if (tempValid)
  {
    snprintf(tempJson, sizeof(tempJson), "%.2f", temp);
    if (isfinite(hum)) snprintf(humJson, sizeof(humJson), "%.2f", hum);
    if (isfinite(tempFilter.smooth)) snprintf(tempSmoothJson, sizeof(tempSmoothJson), "%.2f", tempFilter.smooth);
    if (isfinite(hum) && isfinite(humFilter.smooth)) snprintf(humSmoothJson, sizeof(humSmoothJson), "%.2f", humFilter.smooth);
    if (isfinite(tempFilter.gradient)) snprintf(tempGradJson, sizeof(tempGradJson), "%.3f", tempFilter.gradient);
    if (isfinite(hum) && isfinite(humFilter.gradient)) snprintf(humGradJson, sizeof(humGradJson), "%.3f", humFilter.gradient);
  }
  if (temperatureValidity.has_sample())
    snprintf(tempAgeJson, sizeof(tempAgeJson), "%lu", (unsigned long)temperatureValidity.age_ms(now));
  int8_t txPowerQuarterDbm;
  char txPowerJson[16] = "null";
  if (esp_wifi_get_max_tx_power(&txPowerQuarterDbm) == ESP_OK)
    snprintf(txPowerJson, sizeof(txPowerJson), "%.2f", txPowerQuarterDbm / 4.0);

  snprintf(buf, sizeof(buf),
           "{"
           "\"device\":\"%s\","
           "\"ssid\":\"%s\","
           "\"temp\":%s,\"hum\":%s,\"temp_valid\":%s,\"temp_age_ms\":%s,"
           "\"heating_activity\":\"%s\",\"active_limit\":%.1f,\"idle_limit\":%.1f,"
           "\"temperature_demand\":\"%s\",\"shelly_ok\":%s,"
           "\"shelly_accepted\":\"%s\",\"shelly_relay\":%s,"
           "\"temp_smooth\":%s,\"hum_smooth\":%s,"
           "\"temp_grad\":%s,\"hum_grad\":%s,"
           "\"radar_motion\":%d,\"pir_motion\":%d,\"pir_gpio\":%d,\"pir_ready\":%s,"
           "\"pir_interrupts\":%lu,\"pir_interrupts_high\":%lu,"
           "\"gpio\":{\"pir_input\":%s,\"radar_input\":%s,"
           "\"onboard_led_on\":%s},"
           "\"wifi_rssi\":%d,\"wifi_ch\":%d,\"wifi_bssid\":\"%s\",\"wifi_tx_power\":%s,"
           "\"cpu_temp\":%s,"
           "\"cpu_freq\":%d,"
           "\"heap\":%u,\"heap_min\":%u,"
           "\"uptime\":%lu,"
           "\"ip\":\"%s\","
           "\"mqtt\":%s"
           "}",
           DEVICE_ID,
           WiFi.SSID().c_str(),
           tempJson, humJson, tempValid ? "true" : "false", tempAgeJson,
           heatingActivity.activity() == HeatingActivity::active ? "active" : "idle",
           temperatureSettings.inhibit(HeatingActivity::active), temperatureSettings.inhibit(HeatingActivity::idle),
           demandJson, shelly.healthy ? "true" : "false", acceptedJson, relayJson,
           tempSmoothJson, humSmoothJson,
           tempGradJson, humGradJson,
           radar.motion ? 1 : 0,
           pir.motion ? 1 : 0,
           digitalRead(PIN_PIR),
           pir.present ? "true" : "false",
           (unsigned long)pirEdges, (unsigned long)pirHighs,
           pir.present ? (digitalRead(PIN_PIR) ? "1" : "0") : "null",
           radar.present ? (digitalRead(PIN_RADAR) ? "1" : "0") : "null",
           onboardLedIsOn() ? "true" : "false",
           WiFi.RSSI(),
           WiFi.channel(),
           WiFi.BSSIDstr().c_str(),
           txPowerJson,
           JsonNumber(cpuTemp).text,
           ESP.getCpuFreqMHz(),
           ESP.getFreeHeap(),
           ESP.getMinFreeHeap(),
           millis() / 1000,
           WiFi.localIP().toString().c_str(),
           mqtt.connected() ? "true" : "false");

  return String(buf);
}
