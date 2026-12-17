#pragma once
#include <stdint.h>
#include <cstring>
static const uint8_t u8g2_font_8x13_tr[] = {1};
static const uint8_t u8g2_font_helvB12_tr[] = {2};
class U8G2 {
 public:
  int x = 0, y = 0, calls = 0, x2 = 0, y2 = 0, contrast = 0;
  const uint8_t *font = nullptr;
  void begin() {}
  void setContrast(uint8_t c) { contrast = c; }
  void setFontPosBaseline() {}
  void setClipWindow(int a,int b,int c,int d) { x=a; y=b; x2=c; y2=d; }
  void clearBuffer() {}
  void sendBuffer() {}
  void setFont(const uint8_t *f) { font = f; }
  int getStrWidth(const char *s) { return std::strlen(s)*8; }
  int getAscent() { return 12; }
  int getDescent() { return -3; }
  void drawStr(int a, int b, const char *) { x=a; y=b; ++calls; }
};
