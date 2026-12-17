#pragma once

#include <U8g2lib.h>
#include <stdint.h>

// Coordinates are in the U8g2 controller buffer, not necessarily panel pixels.
struct OledConfig {
  uint8_t x = 28;
  uint8_t y = 12;
  uint8_t width = 72;
  uint8_t height = 20;
  uint8_t contrast = 255;
  uint8_t rows = 2;
  uint8_t columns = 4;
  uint8_t first_baseline = 9;
  uint8_t row_spacing = 11;
  const uint8_t *tiny_font = u8g2_font_8x13_tr;
  const uint8_t *big_font = u8g2_font_helvB12_tr;
};

class SuperMiniOled {
 public:
  explicit SuperMiniOled(U8G2 &display, const OledConfig &config = OledConfig());

  // Initializes the display and clipping. Call once after configuring any shared I2C bus.
  void begin();
  // Draw into the buffer; call show() once after all text for the frame is drawn.
  void clear();
  void print_tiny(uint8_t row, uint8_t column, const char *text);
  void print_big(const char *text);
  void show();

 private:
  U8G2 &display_;
  OledConfig config_;
};
