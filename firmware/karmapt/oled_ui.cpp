#include <U8g2lib.h>
#include <SuperMiniOled.h>
#include "config.h"
#include "oled_reading.h"
#include "oled_error.h"
#include "oled_ui.h"
#include "state.h"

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

static OledConfig large_config() {
  OledConfig config = display_config;
  config.big_font = u8g2_font_helvB18_tr;
  return config;
}

static const OledConfig large_display_config = large_config();
static SuperMiniOled oled(display, display_config);
static SuperMiniOled compact_oled(display, compact_config());
static bool oled_present = false;
static bool settings_shown = false, last_valid = false;
static float last_temperature = NAN;
static uint32_t settings_shown_at = 0;
static SystemError visible_error = SystemError::none;

void setup_oled(bool present) {
  oled_present = present;
  if (!oled_present) return;
  oled.begin();
  oled.clear();
  oled.print_tiny(0, 0, "SHT40");
  oled.print_tiny(1, 0, "waiting");
  oled.show();
}

static void draw_normal() {
  const OledReadingText reading = format_oled_sht40(last_valid, last_temperature);
  oled.clear();
  if (!reading.valid) {
    oled.print_tiny(0, 0, "SHT40");
    oled.print_tiny(1, 0, "error");
  } else if (visible_error != SystemError::none) {
    const char *message = visible_error == SystemError::wifi ? "WIFI" :
                          visible_error == SystemError::mqtt ? "MQTT" : "ERROR";
    oled.print_big(message);
  } else {
    char preset[16];
    snprintf(preset, sizeof(preset), "%ld",
             lroundf(temperatureSettings.inhibit(heatingActivity.activity())));
    display.setFont(u8g2_font_helvR12_tr);
    const int actual_width = display.getStrWidth(reading.value);
    const int actual_y = display_config.y +
        (display_config.height + display.getAscent() + display.getDescent()) / 2;

    const int gap = 10;
    const uint8_t *preset_font = large_display_config.big_font;
    display.setFont(preset_font);
    int preset_width = display.getStrWidth(preset);
    if (preset_width + gap + actual_width > display_config.width) {
      preset_font = display_config.big_font;
      display.setFont(preset_font);
      preset_width = display.getStrWidth(preset);
    }
    const int x = display_config.x +
        (display_config.width - preset_width - gap - actual_width) / 2;
    const int preset_y = display_config.y +
        (display_config.height + display.getAscent() + display.getDescent()) / 2 +
        (preset_font == large_display_config.big_font ? 1 : 0);
    display.drawStr(x, preset_y, preset);
    display.setFont(u8g2_font_helvR12_tr);
    display.drawStr(x + preset_width + gap, actual_y, reading.value);
  }
  oled.show();
}

void update_oled_sht40(bool success, float temperature) {
  if (!oled_present) return;
  last_valid = format_oled_sht40(success, temperature).valid;
  last_temperature = temperature;
  if (!last_valid) settings_shown = false;
  if (!settings_shown) draw_normal();
}

// Display changes briefly; a sensor error always takes priority.
void show_oled_setting(HeatingActivity activity, float temperature) {
  if (!oled_present || !last_valid) return;
  settings_shown = true;
  settings_shown_at = millis();
  char text[16];
  oled.clear();
  if (activity == HeatingActivity::active) {
    snprintf(text, sizeof(text), "%.1f", temperature);
    display.setFont(large_display_config.big_font);
    const int x = display_config.x + (display_config.width - display.getStrWidth(text)) / 2;
    const int y = display_config.y +
        (display_config.height + display.getAscent() + display.getDescent()) / 2 + 1;
    display.drawStr(x, y, text);
  } else {
    snprintf(text, sizeof(text), "I %.1f", temperature);
    display.setFont(display_config.big_font);
    if (display.getStrWidth(text) <= display_config.width) oled.print_big(text);
    else compact_oled.print_big(text);
  }
  oled.show();
}

void oled_ui_tick() {
  if (!oled_present) return;
  const uint32_t now = millis();
  bool redraw = false;
  if (settings_shown) {
    if (uint32_t(now - settings_shown_at) < 5000) return;
    settings_shown = false;
    redraw = true;
  }
  const SystemError next = oled_visible_error(current_system_error(), now);
  if (next != visible_error) {
    visible_error = next;
    redraw = true;
  }
  // Do not replace the initial waiting screen before the first sample.
  if (redraw && last_valid) draw_normal();
}
