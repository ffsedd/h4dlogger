#include <U8g2lib.h>
#include <SuperMiniOled.h>
#include "config.h"
#include "oled_reading.h"
#include "oled_ui.h"

// The OLED and SHT40 share the bus configured by setup(). U8g2's begin()
// calls Wire.begin() again with these same pins on ESP32.
static U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C display(
    U8G2_R2, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);

static OledConfig rotated_config() {
  OledConfig config;
  config.y = 0;
  return config;
}

static const OledConfig display_config = rotated_config();
static OledConfig compact_config() {
  OledConfig config = display_config;
  config.big_font = u8g2_font_6x10_tr;
  return config;
}

static SuperMiniOled oled(display, display_config);
static SuperMiniOled compact_oled(display, compact_config());
static bool oled_present = false;
static bool settings_shown = false, last_valid = false;
static float last_temperature = NAN, last_humidity = NAN;
static uint32_t settings_shown_at = 0;

void setup_oled(bool present) {
  oled_present = present;
  if (!oled_present) return;
  oled.begin();
  oled.clear();
  oled.print_tiny(0, 0, "SHT40");
  oled.print_tiny(1, 0, "waiting");
  oled.show();
}

void update_oled_sht40(bool success, float temperature, float humidity) {
  if (!oled_present) return;
  last_valid = success;
  last_temperature = temperature;
  last_humidity = humidity;
  if (!success) settings_shown = false;
  else if (settings_shown) return;
  const OledReadingText text = format_oled_sht40(success, temperature, humidity);
  oled.clear();
  if (!text.valid) {
    oled.print_tiny(0, 0, "SHT40");
    oled.print_tiny(1, 0, "error");
  } else {
    // Keep unusually long valid readings on screen without clipping.
    display.setFont(display_config.big_font);
    if (display.getStrWidth(text.value) <= display_config.width)
      oled.print_big(text.value);
    else
      compact_oled.print_big(text.value);
  }
  oled.show();
}

// Display changes briefly; a sensor error always takes priority.
void show_oled_setting(HeatingActivity activity, float temperature) {
  if (!oled_present || !last_valid) return;
  settings_shown = true;
  settings_shown_at = millis();
  char text[16];
  snprintf(text, sizeof(text), "%s %.1f", activity == HeatingActivity::active ? "A" : "I", temperature);
  oled.clear();
  display.setFont(display_config.big_font);
  if (display.getStrWidth(text) <= display_config.width) oled.print_big(text);
  else compact_oled.print_big(text);
  oled.show();
}

void oled_ui_tick() {
  if (settings_shown && uint32_t(millis() - settings_shown_at) >= 5000) {
    settings_shown = false;
    update_oled_sht40(last_valid, last_temperature, last_humidity);
  }
}
