// karmapt.ino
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
//   network.h/.cpp - WiFi configuration and watchdog
//   H4DTimeSync.h - NTP sync
//   mqtt.h/.cpp - device-specific MQTT aggregates
//   H4DOta.h    - ArduinoOTA setup
//   status.h/.cpp - system info printout + /data JSON for the web UI
//   web.ino     - WebServer routes (dashboard HTML + /data)

#include <time.h>

#include "config.h"
#include "state.h"
#include "leds.h"
#include "motion.h"
#include "sensors.h"
#include "oled_ui.h"
#include "network.h"
#include <H4DTimeSync.h>
#include "mqtt.h"
#include <H4DOta.h>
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
  if (!shtStat.initialized) update_oled_sht40(false, NAN);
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
  // Wi-Fi task -- this initial connect stays synchronous on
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
  sync_ntp_time(TZ_INFO, NTP_SERVER);
  bootLog("ntp sync done");

  // ---------- NETWORK SERVICES ----------
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  bootLog("mqtt server configured");

  startWeb(); // needs IP
  bootLog("web server started");

  setupOTA(DEVICE_ID, otaInProgress); // safest last
  bootLog("ota ready");

  start_shelly_task();

  setCpuFrequencyMhz(CPU_FREQ_MHZ);
  bootLog("cpu freq set");

  aggWindow.start(millis());
  Serial.println("===== BOOT COMPLETE =====\n");
}

////////////////////////////////////////////////////////////
// LOOP
////////////////////////////////////////////////////////////
static void update_heater_control()
{
  const uint32_t now = millis();
  const bool valid = !otaInProgress && temperatureValidity.is_valid(now, TEMPERATURE_STALE_MS);
  const TemperatureDemand demand = temperatureControl.update(
      valid, tempFilter.smooth, heatingActivity.activity(), temperatureSettings,
      tempFilter.slopePerMinute());
  digitalWrite(PIN_INHIBIT_LED, demand == TemperatureDemand::inhibit ? LOW : HIGH);
  const uint32_t sample_ms = valid ? now - temperatureValidity.age_ms(now) : now;
  update_shelly_demand(demand, sample_ms);
}

static HeatingActivity selectedSetting = HeatingActivity::active;

static void update_encoder()
{
  const RotaryEvents event = read_rotary_encoder();
  if (event.pressed)
    selectedSetting = selectedSetting == HeatingActivity::active ? HeatingActivity::idle : HeatingActivity::active;
  if (event.steps) temperatureSettingsService.adjust(selectedSetting, event.steps, millis());
  if (event.pressed || event.steps)
    show_oled_setting(selectedSetting, temperatureSettingsService.preview().inhibit(selectedSetting));
  if (!temperatureSettingsService.tick(millis()))
    Serial.println("[Temperature] Settings save failed; retrying");
  oled_ui_tick();
}

void loop()
{
  ArduinoOTA.handle();
  expire_temperature();

  const auto previousDemand = temperatureControl.demand();
  // Drain latched motion before computing and sending the current demand.
  const bool motion = read_motion_sensors();
  update_encoder();
  heatingActivity.update(millis(), pir.present || radar.present, motion);
  update_heater_control();
  server.handleClient();

  uint32_t now = millis();

  // ---------- WIFI WATCHDOG (background task) ----------
  wifi_watchdog();

  // ---------- MQTT ----------
  mqttPublisher.connect();
  mqtt.loop();

  // ---------- SENSORS ----------
  const bool sampleDue = !otaInProgress && now - lastSample >= SAMPLE_INTERVAL;
  if (sampleDue)
  {
    lastSample = now;
    read_sensors();
    update_heater_control();
  }
  if (sampleDue || temperatureControl.demand() != previousDemand)
    publish_heating_state();

  if (!otaInProgress && aggWindow.due(millis(), AGG_INTERVAL))
    publish_Agg_values();

  updateOnboardLED();

  delay(5);
}