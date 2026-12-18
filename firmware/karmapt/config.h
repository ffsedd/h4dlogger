#pragma once
#include <Arduino.h>
#include <WiFi.h>

////////////////////////////////////////////////////////////
// CONFIG
////////////////////////////////////////////////////////////

#define MQTT_HOST "10.11.12.1"
#define MQTT_PORT 1883

// Shelly script 1 exposes /status and /auto below this prefix.
#define SHELLY_SCRIPT_URL "http://10.11.12.113/script/1"

// ======================= LOAD CONFIG ===============================
#include "build_config.h" // contains DEVICE_ID

// ======================
// Onboard status LED (single color, active LOW)
// ======================
// GPIO8 — free in this project (I2C uses GPIO5/6 below, not the
// default 8/9), used to blink out a 4-bit error code. See leds.cpp.
constexpr gpio_num_t PIN_ONBOARD_LED = GPIO_NUM_8;
// External active-low LED: LOW means inhibit requested.
constexpr gpio_num_t PIN_INHIBIT_LED = GPIO_NUM_1;

// Encoder contacts connect to ground; internal pull-ups are enabled.
constexpr gpio_num_t PIN_ENCODER_A = GPIO_NUM_4;
constexpr gpio_num_t PIN_ENCODER_B = GPIO_NUM_7;
constexpr gpio_num_t PIN_ENCODER_BUTTON = GPIO_NUM_10;

// ======================
// Motion sensors
// ======================

// constexpr bool deviceIdEquals(const char *a, const char *b)
// {
//   return *a == *b && (*a == '\0' || deviceIdEquals(a + 1, b + 1));
// }
constexpr bool RADAR_PRESENT = true;
constexpr gpio_num_t PIN_RADAR = GPIO_NUM_0;

// HC-SR501 signal is connected to GPIO3.
constexpr bool PIR_PRESENT = true;
constexpr gpio_num_t PIN_PIR = GPIO_NUM_3;

// ======================
// I2C
// ======================
constexpr gpio_num_t PIN_I2C_SDA = GPIO_NUM_5;
constexpr gpio_num_t PIN_I2C_SCL = GPIO_NUM_6;

#define CPU_FREQ_MHZ 80 // 40=too low, wifi fails, 80=power saving, 240 max

#define NTP_SERVER "tak.cesnet.cz"
#define TZ_INFO "CET-1CEST,M3.5.0,M10.5.0/3"

#define SAMPLE_INTERVAL 2000          // 2 s
constexpr uint32_t TEMPERATURE_STALE_MS = 30000;
#define AGG_INTERVAL 300000           // 5 min
#define FILTER_N 5


constexpr uint32_t ACTIVE_STATE_DELAY_MS = 20 * 60 * 1000;  // idle preset after 20 min





#define DEBUG 0 // Print motion input pin states to serial once per second.
#define LOG_VALUES 0
#define LOG_MOTION_EVENTS 0
#define LOG_MQTT_EVENTS 0

// ======================
// WiFi settings
// ======================
// Start with the known-working setting, then try these limits on failed retries.
constexpr wifi_power_t WIFI_POWER_LEVELS[] = {
    WIFI_POWER_8_5dBm, WIFI_POWER_11dBm, WIFI_POWER_13dBm,
    WIFI_POWER_15dBm, WIFI_POWER_17dBm, WIFI_POWER_18_5dBm,
    WIFI_POWER_19dBm, WIFI_POWER_19_5dBm, WIFI_POWER_20dBm,
    WIFI_POWER_20_5dBm, WIFI_POWER_21dBm, WIFI_POWER_7dBm,
    WIFI_POWER_5dBm, WIFI_POWER_2dBm, WIFI_POWER_MINUS_1dBm};
constexpr bool WIFI_SLEEP = true;

// ======================
// WiFi watchdog timing
// ======================
constexpr uint32_t WIFI_RETRY_MS = 60000;    // 60 s
// Recovery reboot waits: 1, 2, 4, then 8 hours, persisted across reboots.
constexpr uint32_t WIFI_REBOOT_BASE_MS = 3600000;
constexpr uint32_t WIFI_REBOOT_MAX_STAGE = 3;
constexpr uint32_t WIFI_STABLE_RESET_MS = 300000; // 5 minutes continuously connected
