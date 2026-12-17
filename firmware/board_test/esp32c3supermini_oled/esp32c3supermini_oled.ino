#include <Arduino.h>
#include <U8g2lib.h>

// -----------------------------------------------------------------------------
// Hardware
// -----------------------------------------------------------------------------

// Hardware I2C: SCL=6, SDA=5.
U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C display(
    U8G2_R0, U8X8_PIN_NONE, 6, 5);

constexpr int DISPLAY_X = 28;
constexpr int DISPLAY_Y = 12;
constexpr int DISPLAY_WIDTH = 72;
constexpr int DISPLAY_HEIGHT = 20;
constexpr uint8_t CONTRAST = 255;

// -----------------------------------------------------------------------------
// Configuration
// -----------------------------------------------------------------------------

constexpr uint32_t TOGGLE_MS = 3000;
constexpr char TEST_TEXT[] = "27.8 45%";

// -----------------------------------------------------------------------------
// Fonts
// -----------------------------------------------------------------------------

using Font = const uint8_t *;

constexpr Font FONT13 = u8g2_font_8x13_tr;
constexpr Font FONT18 = u8g2_font_9x18B_tr;
constexpr Font HELV_R12 = u8g2_font_helvR12_tr;
constexpr Font HELV_B12 = u8g2_font_helvB12_tr; // best
constexpr Font HELV_R14 = u8g2_font_helvR14_tr; // best
constexpr Font HELV_B14 = u8g2_font_helvB14_tr;

constexpr Font DEFAULT_FONT = HELV_B12;
constexpr Font TINY_FONT = FONT13;

struct FontSpec
{
  const char *name;
  Font font;
};

constexpr FontSpec FONTS[] = {
    {"8x13", FONT13},
    {"9x18B", FONT18},
    {"helvR12", HELV_R12},
    {"helvB12", HELV_B12},
    {"helvR14", HELV_R14},
    {"helvB14", HELV_B14}
};

constexpr size_t FONT_COUNT = sizeof(FONTS) / sizeof(FONTS[0]);

// -----------------------------------------------------------------------------
// Layout
// -----------------------------------------------------------------------------

constexpr int ROWS = 2;
constexpr int COLUMNS = 4;
constexpr int COLUMN_WIDTH = DISPLAY_WIDTH / COLUMNS;
constexpr int ROW_SPACING = 11;
constexpr int FIRST_BASELINE = 9;

// -----------------------------------------------------------------------------
// Layout helpers
// -----------------------------------------------------------------------------

constexpr int centered_x(int width)
{
  return DISPLAY_X + (DISPLAY_WIDTH - width) / 2;
}

constexpr int centered_y(int ascent, int descent)
{
  return DISPLAY_Y + (DISPLAY_HEIGHT + ascent + descent) / 2;
}

constexpr int row_y(uint8_t row)
{
  return DISPLAY_Y + FIRST_BASELINE + row * ROW_SPACING;
}

constexpr int column_x(uint8_t column)
{
  return DISPLAY_X + column * COLUMN_WIDTH;
}

// -----------------------------------------------------------------------------
// Drawing
// -----------------------------------------------------------------------------

void print_centered(const char *text, Font font = DEFAULT_FONT)
{
  if (!text || !font) return;

  display.setFont(font);

  const int width = display.getStrWidth(text);
  const int ascent = display.getAscent();
  const int descent = display.getDescent();

  display.drawStr(centered_x(width), centered_y(ascent, descent), text);
}

void print_tiny(uint8_t row, uint8_t column, const char *text)
{
  if (!text || row >= ROWS || column >= COLUMNS) return;

  display.setFont(TINY_FONT);
  display.drawStr(column_x(column), row_y(row), text);
}

void print_tiny_centered(uint8_t row, const char *text)
{
  if (!text || row >= ROWS) return;

  display.setFont(TINY_FONT);

  const int width = display.getStrWidth(text);

  display.drawStr(centered_x(width), row_y(row), text);
}

// -----------------------------------------------------------------------------
// Diagnostics
// -----------------------------------------------------------------------------

void inspect_font(const char *name, Font font, const char *text)
{
  display.setFont(font);

  const int width = display.getStrWidth(text);
  const int ascent = display.getAscent();
  const int descent = display.getDescent();
  const int height = ascent - descent;

  const bool fits = width <= DISPLAY_WIDTH && height <= DISPLAY_HEIGHT;

  Serial.printf(
      "%-10s | %-10s | %2d x %2d px | ascent=%2d descent=%2d | %s\n",
      name, text, width, height, ascent, descent,
      fits ? "OK" : "CHECK CLIPPING");
}

// -----------------------------------------------------------------------------
// Font test
// -----------------------------------------------------------------------------

void draw_screen(size_t index)
{
  const FontSpec &spec = FONTS[index];

  display.clearBuffer();
  print_centered(TEST_TEXT, spec.font);
  display.sendBuffer();

  inspect_font(spec.name, spec.font, TEST_TEXT);
}

// -----------------------------------------------------------------------------
// Arduino
// -----------------------------------------------------------------------------

void setup()
{
  Serial.begin(115200);

  display.begin();
  display.setContrast(CONTRAST);
  display.setFontPosBaseline();

  display.setClipWindow(
      DISPLAY_X,
      DISPLAY_Y,
      DISPLAY_X + DISPLAY_WIDTH,
      DISPLAY_Y + DISPLAY_HEIGHT);

  Serial.println("\n--- ESP32-C3 SuperMini OLED font test ---");
}

void loop()
{
  static uint32_t lastDraw = millis() - TOGGLE_MS;
  static size_t index = 0;

  const uint32_t now = millis();

  if (now - lastDraw < TOGGLE_MS) return;

  lastDraw = now;

  draw_screen(index);
  index = (index + 1) % FONT_COUNT;
}