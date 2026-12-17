// indooraq.ino
//
// Environmental sensor node (SHT40 + PIR motion),
// publishing aggregated readings over MQTT and serving a live status page.
//
// Module layout:
//   config.h    - pins, intervals, build-time constants
//   state.h/.cpp- shared runtime state (hardware handles, readings, aggregators)
//   leds.h/.cpp - onboard error LED
//   motion.h/.cpp - motion sensors (PIR / radar)
//   sensors.h/.cpp - I2C sensors, filtering, aggregation feed
//   network.h/.cpp - WiFi connect/watchdog + NTP sync
//   mqtt.h/.cpp - MQTT connect + CSV publish
//   ota.h/.cpp  - ArduinoOTA setup
//   status.h/.cpp - system info printout + /data JSON for the web UI
//   web.ino     - WebServer routes (dashboard HTML + /data)

// Kept from the original sketch even though nothing here uses them yet —
// harmless to include, and one less thing to rediscover if a future
// feature (config persistence / structured MQTT payloads) needs them.
#include <time.h>
#include <ArduinoJson.h>
#include <LittleFS.h>

#include "config.h"
#include "state.h"
#include "leds.h"
#include "motion.h"
#include "sensors.h"
#include "oled_ui.h"
#include "network.h"
#include "mqtt.h"
#include "ota.h"
#include "status.h"
#include "shelly.h"
#include "rotary_encoder.h"
#include "temperature_storage.h"

void startWeb(); // implemented in web.ino

////////////////////////////////////////////////////////////
// SETUP
////////////////////////////////////////////////////////////

// Prints "[BOOT] <label>" plus milliseconds elapsed since the previous
// checkpoint, so a slow/hanging boot (WiFi scan, NTP, sensor init) shows
// up clearly in the serial log instead of just going quiet.
static uint32_t bootCheckpointTs = 0;
static void bootLog(const char *label)
{
  uint32_t now = millis();
  uint32_t delta = (bootCheckpointTs == 0) ? 0 : (now - bootCheckpointTs);
  Serial.printf("[BOOT] %-28s t=%6lu ms  (+%lu ms)\n", label, (unsigned long)now, (unsigned long)delta);
  bootCheckpointTs = now;
}

void setup()
{
  digitalWrite(PIN_INHIBIT_LED, HIGH);
  pinMode(PIN_INHIBIT_LED, OUTPUT);
  setupOnboardLED(); // GPIO8 error-code blinker — see leds.cpp
  setup_rotary_encoder(PIN_ENCODER_A, PIN_ENCODER_B, PIN_ENCODER_BUTTON);

  // ---------- SERIAL ----------
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  delay(100); // let the USB/serial monitor catch up before we start printing

  if (!load_temperature_settings(temperatureSettings))
    Serial.println("[Temperature] No valid stored settings; using defaults");

  Serial.println("\n===== BOOT =====");
  Serial.printf("Reset reason: %d\n", esp_reset_reason());
  bootLog("start");

  // ---------- I2C / HARDWARE FIRST ----------
  Wire.setTimeout(50);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(100000);
  bootLog("i2c bus up");

  scan_i2c_devices();
  bootLog("i2c scan done");

  init_i2c_sensors();
  bootLog("sensors init done");
  setup_oled(i2cDevices[0x3C]);
  if (!shtStat.initialized) update_oled_sht40(false, NAN, NAN);
  Serial.printf("[BOOT]   SHT4x=%s\n",
                shtStat.initialized ? "OK" : (shtStat.present ? "FAIL" : "absent"));

  setup_RADAR();
  setup_PIR();
  bootLog("motion sensors init done");

  // ---------- WIFI STACK ----------
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setSleep(WIFI_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent(WiFiEvent);
  WiFi.disconnect(true, true);

  delay(200);
  bootLog("wifi stack ready");

  Serial.println("[BOOT] scanning + connecting to best known AP...");
  connect_best_wifi(WIFI_POWER_LEVELS[0]);
  bootLog("wifi connect requested");

  // ---------- WAIT FOR CONNECTION ----------
  bool wifiOk = wait_for_wifi(); // IMPORTANT
  bootLog(wifiOk ? "wifi connected" : "wifi connect FAILED/timeout");

  // From here on, all reconnect scans/connects run on the background
  // wifi task (Phase 2) -- this initial connect stays synchronous on
  // purpose, since boot needs WiFi up before NTP/MQTT/web setup below.
  start_wifi_task();
  bootLog("wifi background task started");

  // ---------- STATUS ----------
  if (WiFi.isConnected())
  {
    Serial.printf("[WiFi] IP=%s RSSI=%d\n",
                  WiFi.localIP().toString().c_str(),
                  WiFi.RSSI());
  }
  else
  {
    Serial.println("[WiFi] not connected — continuing boot anyway, watchdog will retry in loop()");
  }

  print_sysinfo();
  bootLog("sysinfo printed");

  // ---------- TIME ----------
  Serial.println("[BOOT] syncing NTP time...");
  sync_ntp_time();
  bootLog("ntp sync done");

  // ---------- NETWORK SERVICES ----------
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  bootLog("mqtt server configured");

  startWeb(); // needs IP
  bootLog("web server started");

  setupOTA(); // safest last
  bootLog("ota ready");

  start_shelly_task();

  setCpuFrequencyMhz(CPU_FREQ_MHZ);
  bootLog("cpu freq set");

  Serial.println("===== BOOT COMPLETE =====\n");
}

////////////////////////////////////////////////////////////
// LOOP
////////////////////////////////////////////////////////////
static void update_heater_control()
{
  const uint32_t now = millis();
  const bool valid = !otaInProgress && temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS);
  const TemperatureDemand demand = temperatureControl.update(valid, temp, heatingActivity.activity(), temperatureSettings);
  digitalWrite(PIN_INHIBIT_LED, demand == TemperatureDemand::inhibit ? LOW : HIGH);
  const uint32_t sample_ms = valid ? now - temperatureValidity.age_ms(now) : now;
  update_shelly_demand(demand, sample_ms);
}

static HeatingActivity selectedSetting = HeatingActivity::active;
static bool settingsDirty = false;
static uint32_t lastSettingsChange = 0;

static void update_encoder()
{
  const RotaryEvents event = read_rotary_encoder();
  if (event.pressed)
    selectedSetting = selectedSetting == HeatingActivity::active ? HeatingActivity::idle : HeatingActivity::active;
  if (event.steps && temperatureSettings.adjust(selectedSetting, event.steps)) {
    settingsDirty = true;
    lastSettingsChange = millis();
  }
  if (event.pressed || event.steps)
    show_oled_setting(selectedSetting, temperatureSettings.inhibit(selectedSetting));
  if (settingsDirty && uint32_t(millis() - lastSettingsChange) >= 5000) {
    if (save_temperature_settings(temperatureSettings)) settingsDirty = false;
    else {
      Serial.println("[Temperature] Settings save failed; retrying");
      lastSettingsChange = millis();
    }
  }
  oled_ui_tick();
}

void loop()
{
  ArduinoOTA.handle();
  expire_temperature();

  // Drain latched motion before computing and sending the current demand.
  const bool motion = read_motion_sensors();
  update_encoder();
  heatingActivity.update(millis(), pir.present || radar.present, motion);
  update_heater_control();
  server.handleClient();

  uint32_t now = millis();

  // ---------- WIFI WATCHDOG (Phase 2: background task) ----------
  wifi_watchdog();

  // ---------- MQTT ----------
  connect_MQTT();
  mqtt.loop();

  // ---------- SENSORS ----------
  if (!otaInProgress && (now - lastSample >= SAMPLE_INTERVAL))
  {
    lastSample = now;
    read_sensors();
    update_heater_control();
  }

  if (!otaInProgress && (now - lastAgg >= AGG_INTERVAL))
  {
    lastAgg = now;
    publish_Agg_values();
  }

  updateOnboardLED();

  delay(5);
}