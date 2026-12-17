# SuperMiniOled

A small U8g2 text-layout module based on the ESP32-C3 SuperMini OLED font test.
It requires the U8g2 Arduino library. Copy this directory into an Arduino libraries
folder or pass its parent with Arduino CLI's `--libraries` option. See
`examples/Basic/Basic.ino` for a complete sketch.

Create the U8g2 display object in your sketch, then pass it to `SuperMiniOled`.
The example uses the test's SSD1306 128 × 32 controller, SCL GPIO6 and SDA GPIO5.
It rotates the display 180° using `U8G2_R2` and sets `config.y = 0` for the
rotated visible region. For the original orientation, use `U8G2_R0` and the
default `config.y = 12`. Verify the region on the physical panel.
`begin()` initializes the U8g2 display; check how the chosen U8g2 constructor
initializes `Wire` before sharing I²C with other devices.

```cpp
OledConfig config;
config.y = 0; // For the rotated U8G2_R2 example.
config.contrast = 180;
SuperMiniOled oled(display, config);

// In setup(): oled.begin();
// For each frame:
oled.clear();
oled.print_tiny(0, 0, "Temp");
oled.print_tiny(1, 0, "27.8");
oled.show();
// Or clear, oled.print_big("27.8"), then show for centered large text.
```

Defaults reproduce the test: a clipped 72 × 20 region at controller coordinates
(28, 12), two rows, four column starting positions, and the 8x13 and helvB12
U8g2 fonts. All geometry, row spacing, contrast and font pointers are fields in
`OledConfig` and must be set before construction. Text can extend beyond a grid
column; the display region clips it. Oversized centered text is also clipped.
Use `clear()` before drawing each new frame and `show()` to send it. Inputs are
NUL-terminated strings; null pointers and out-of-range grid positions are ignored.
These defaults reflect the prototype test, not a verified mapping of every pixel
of the physical panel. Hardware behavior and shared-bus wiring require bench testing.
