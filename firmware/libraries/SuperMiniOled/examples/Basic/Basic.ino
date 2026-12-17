#include <U8g2lib.h>
#include <SuperMiniOled.h>

// This board's display uses SCL GPIO6 and SDA GPIO5.
U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C display(U8G2_R2, U8X8_PIN_NONE, 6, 5);

OledConfig rotated_config() {
  OledConfig config;
  config.y = 0; // Rotated position of the original y=12, height=20 region.
  return config;
}

SuperMiniOled oled(display, rotated_config());

void setup() {
  oled.begin();
  oled.clear();
  oled.print_big("27.8 45%");
  oled.show();
}

void loop() {}
