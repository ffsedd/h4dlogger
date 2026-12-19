#include <H4DJsonNumber.h>
#include "status.h"
#include "config.h"
#include "state.h"
#include "leds.h"
#include "motion.h"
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

  Serial.printf("BMP280  : %s / %s\n",
                bmpStat.present ? "present" : "missing",
                bmpStat.initialized ? "OK" : "FAIL");

  Serial.printf("TSL2591 : %s / %s\n",
                tslStat.present ? "present" : "missing",
                tslStat.initialized ? "OK" : "FAIL");

  Serial.printf("SCD4x : %s / %s\n",
                scdStat.present ? "present" : "missing",
                scdStat.initialized ? "OK" : "FAIL");

  Serial.println("============================\n");
}

String jsonData()
{
  char buf[1600];
  uint32_t am312Edges, am312Highs;
  am312InterruptCounts(am312Edges, am312Highs);
  int8_t txPowerQuarterDbm;
  char txPowerJson[16] = "null";
  if (esp_wifi_get_max_tx_power(&txPowerQuarterDbm) == ESP_OK)
    snprintf(txPowerJson, sizeof(txPowerJson), "%.2f", txPowerQuarterDbm / 4.0);

  snprintf(buf, sizeof(buf),
           "{"
           "\"device\":\"%s\","
           "\"ssid\":\"%s\","
           "\"temp\":%s,\"hum\":%s,\"pres\":%s,\"lux\":%s,"
           "\"temp_smooth\":%s,\"hum_smooth\":%s,"
           "\"temp_grad\":%s,\"hum_grad\":%s,"
           "\"co2\":%s,\"co2_smooth\":%s,\"co2_grad\":%s,"
           "\"co2_thresholds\":{\"good\":%.1f,\"elevated\":%.1f,\"high\":%.1f,\"ventilate\":%.1f},"
           "\"ld1020_motion\":%d,\"am312_motion\":%d,\"am312_gpio\":%d,"
           "\"am312_interrupts\":%lu,\"am312_interrupts_high\":%lu,"
           "\"gpio\":{\"am312_input\":%s,\"ld1020_input\":%s,"
           "\"led_red_pwm\":%lu,\"led_yellow_pwm\":%lu,\"led_green_pwm\":%lu,\"onboard_led_on\":%s},"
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
           JsonNumber(temp).text, JsonNumber(hum).text, JsonNumber(pres).text, JsonNumber(lux).text,
           JsonNumber(tempFilter.smooth).text, JsonNumber(humFilter.smooth).text,
           JsonNumber(isfinite(temp) ? tempFilter.gradient : NAN, 3).text,
           JsonNumber(isfinite(hum) ? humFilter.gradient : NAN, 3).text,
           JsonNumber(co2, 0).text, JsonNumber(co2Smooth, 0).text, JsonNumber(co2Grad, 3).text,
           CO2_GOOD, CO2_ELEVATED, CO2_HIGH, CO2_VENTILATE,
           ld1030.motion ? 1 : 0,
           am312.motion ? 1 : 0,
           digitalRead(PIN_AM312),
           (unsigned long)am312Edges, (unsigned long)am312Highs,
           am312.present ? (digitalRead(PIN_AM312) ? "1" : "0") : "null",
           ld1030.present ? (digitalRead(PIN_LD1030) ? "1" : "0") : "null",
           (unsigned long)ledcRead(PIN_LED_R),
           (unsigned long)ledcRead(PIN_LED_Y),
           (unsigned long)ledcRead(PIN_LED_G),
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
