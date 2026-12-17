#include "SuperMiniOled.h"

SuperMiniOled::SuperMiniOled(U8G2 &display, const OledConfig &config)
    : display_(display), config_(config) {}

void SuperMiniOled::begin() {
  display_.begin();
  display_.setContrast(config_.contrast);
  display_.setFontPosBaseline();
  display_.setClipWindow(config_.x, config_.y,
                         config_.x + config_.width, config_.y + config_.height);
}

void SuperMiniOled::clear() { display_.clearBuffer(); }

void SuperMiniOled::print_tiny(uint8_t row, uint8_t column, const char *text) {
  if (!text || !config_.tiny_font || !config_.columns || row >= config_.rows ||
      column >= config_.columns) return;
  display_.setFont(config_.tiny_font);
  display_.drawStr(config_.x + column * (config_.width / config_.columns),
                   config_.y + config_.first_baseline + row * config_.row_spacing, text);
}

void SuperMiniOled::print_big(const char *text) {
  if (!text || !config_.big_font) return;
  display_.setFont(config_.big_font);
  const int width = display_.getStrWidth(text);
  const int x = config_.x + (static_cast<int>(config_.width) - width) / 2;
  const int y = config_.y + (config_.height + display_.getAscent() + display_.getDescent()) / 2;
  display_.drawStr(x, y, text);
}

void SuperMiniOled::show() { display_.sendBuffer(); }
