#include "state.h"
#include "temperature_storage.h"

// ---------------------------------------------------------
// Hardware handles
// ---------------------------------------------------------
WebServer server(80);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
MqttPublisher mqttPublisher(mqtt, DEVICE_ID);

Adafruit_SHT4x sht4;

// ---------------------------------------------------------
// Sensor presence / init status
// ---------------------------------------------------------
SensorStatus shtStat;
bool i2cDevices[128] = {false};

// ---------------------------------------------------------
// Motion sensors
// ---------------------------------------------------------
MotionInput pir(true);
MotionAggregator pirAgg;
MotionInput radar;
MotionAggregator radarAgg;

// ---------------------------------------------------------
// Live + smoothed sensor readings
// ---------------------------------------------------------
TemperatureValidity temperatureValidity;
TemperatureControl temperatureControl;
TemperatureSettings temperatureSettings;
TemperatureSettingsService temperatureSettingsService(temperatureSettings, save_temperature_settings);
HeatingActivityControl heatingActivity(ACTIVE_STATE_DELAY_MS);
float temp = NAN, hum = NAN;
float tempSmooth = NAN, humSmooth = NAN;
float tempGrad = 0, humGrad = 0;
float cpuTemp = NAN;

// ---------------------------------------------------------
// Aggregation helpers
// ---------------------------------------------------------
AggMinMax tempAgg, humAgg;

// ---------------------------------------------------------
// Timing / scheduling state
// ---------------------------------------------------------
time_t aggStartTs = 0;
uint32_t lastSample = 0;
uint32_t lastAgg = 0;

// ---------------------------------------------------------
// WiFi state
// ---------------------------------------------------------
uint32_t wifiLastAttempt = 0;

// ---------------------------------------------------------
// OTA state
// ---------------------------------------------------------
volatile bool otaInProgress = false;

// ---------------------------------------------------------
// Onboard-LED error signalling
// ---------------------------------------------------------
volatile bool otherErrorFlag = false;
