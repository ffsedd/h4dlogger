# KarmaPT prototype implementation plan

Status: draft · 2026-12-16

## Goal and boundaries

Build the thermostat incrementally on the existing ESP32-C3 OLED board using Arduino
CLI and the copied IndoorAQ firmware in this directory. The first milestone exercises
only the board and display. Add the SHT40 only after the display milestone passes.
Keep the heater and Shelly out of these first two milestones. The broader design and
existing Shelly behavior are described in `Comfort-Kit-V2-PLAN.md`.

The board has an integrated 72 × 40 OLED and exposes GPIO0–10, RX, TX, 3V3, 5V and
GND, according to the supplied board details. OLED wiring is reported as SDA GPIO5,
SCL GPIO6, address 0x3C. Treat these as board-specific facts to verify on the actual
unit. Do not assign other pins until the exact board and peripheral restrictions are
checked. Preserve the copied scaffold and unrelated project files.

## Existing reference points

- `indooraq.ino` and its modules provide the Arduino sketch scaffold; the existing
  Makefile selects `esp32:esp32:nologo_esp32c3_super_mini` and `indooraq.ino`.
- The working Geiger project at `esptoys/firmware/geiger/` uses the same Arduino CLI board target.
  Its `oled_ui.cpp` uses U8g2's SSD1306 128 × 32 constructor with SCL GPIO6 and SDA
  GPIO5, and draws one reading at `(40, 30)`. It is a useful starting reference, not
  proof that every row of the 72 × 40 panel is addressed correctly.
- Geiger's `geiger.ino` also calls `Wire.begin(7, 6)` before OLED initialization;
  the U8g2 constructor supplies different pins. Resolve ownership and initialization
  of the shared bus in the prototype; do not assume both configurations coexist.
- IndoorAQ uses SDA GPIO7 / SCL GPIO6 and has SHT4x support. Adapt the bus and sensor
  code rather than assuming its existing pinout or monitoring values are suitable for
  thermostat control.

## 0. Prepare a repeatable bench setup

1. Review the current KarmaPT files, applicable instructions and Git status. Preserve
   the copied files and any user changes. Record the board label, USB connection and
   installed Arduino CLI, ESP32 core and library versions without installing anything.
2. Check for the installed U8g2 and SHT4x libraries and their dependencies. If a
   required dependency is missing, identify the exact installation command and obtain
   approval before installing. Do not run `make setup` implicitly.
3. Decide how to isolate the first two milestones within the copied project: prefer a
   small dedicated prototype sketch and build output so the existing sketch remains
   recoverable. Keep using Arduino CLI; do not introduce a new build system. Document
   the commands and actual board FQBN used.
4. Review the Makefile before invoking it: its compile target generates
   `build_config.h` for a selected device and writes build output. Avoid changing a
   profile or overwriting existing configuration unintentionally. Treat flash/upload
   and other hardware operations as separately approved actions.

**Gate:** Board, USB port, existing tools and libraries are identified; the build and
upload procedure is understood; no heater, relay or external sensor is connected.

## 1. Board and OLED only

1. Create a minimal Arduino CLI prototype that starts serial diagnostics and displays
   fixed test text. Use the Geiger OLED initialization and board target as the initial
   reference. No Wi-Fi, MQTT, OTA, sensors or Shelly calls are needed in this milestone.
2. Establish one explicit I²C initialization strategy for the OLED at GPIO5/6. Check
   how the installed U8g2 and Arduino core handle the hardware `Wire` instance; avoid
   a second initialization silently changing its pins. Record the working arrangement.
3. Display a boot label and a changing counter or uptime. Test text at several
   positions and map the actually visible area. The Geiger 128 × 32 configuration,
   its `(40, 30)` text coordinates and the supplied 128 × 64 / `(30, 12)` description
   are different starting points, not interchangeable verified offsets. Select the
   configuration that works on this physical board and document the result.
4. Run the relevant compile check in the existing environment. With explicit approval,
   upload to the identified board and inspect serial output and the display. Reset and
   power-cycle it; check that it starts normally and the display remains readable.
   If upload fails, inspect the port and boot procedure before making changes; do not
   replace the bootloader as a routine first step.

**Gate:** The actual board builds, uploads and restarts reliably; the screen shows
stable, readable output and its working library setup, pins and visible region are
recorded. If a hardware test cannot be performed, record it as pending.

## 2. Add SHT40

1. With power disconnected, connect the confirmed SHT40 breakout to 3.3 V, GND and
   the existing GPIO5/6 I²C bus. Verify breakout pin labels and voltage compatibility;
   check the breakout and board pull-ups rather than blindly adding more. Do not use
   5 V logic. Place the sensor away from board heat for meaningful readings.
2. Initialize the OLED and sensor on the same bus without reassigning it. Scan and
   record detected addresses; expect 0x3C for the OLED and 0x44 for SHT40, but verify
   the actual hardware. Confirm both still work together after startup and reset.
3. Adapt the existing SHT4x code to sample temperature and relative humidity about
   every 5 seconds. Track successful sample time and explicit validity; reject failed,
   non-finite or implausible readings. Do not present an old sample as fresh or replace
   an error with a plausible-looking zero. Keep sample age based on elapsed time.
4. Show temperature and humidity on the OLED and report them on serial. Fit text within
   the visible region established in step 1. Display a clear sensor error or stale
   indication if no recent valid reading exists.
5. Compile and run focused host checks for validation and sample-age behavior where
   practical. With approval, upload and test on the board: compare readings with a
   suitable reference after thermal settling, disconnect/reconnect the sensor, and
   verify failure, stale-data indication and recovery. Confirm the OLED keeps working.
   Record any persistent bias; do not compensate blindly.

**Gate:** Both devices work on one bus across restart; valid readings appear on screen
and serial; a disconnected or failing sensor is visibly reported and recovers without
representing stale data as fresh. Record measured results and any pending hardware tests.

## 3. Integrate and extend after the first two gates

1. Bring the proven board, display and sensor code into the KarmaPT scaffold. Keep
   sensing and display responsive without waiting for Wi-Fi, MQTT or internet time.
2. Add and test host-side thermostat hysteresis, sample freshness and fault handling.
   On invalid or stale indoor readings, stop refreshing Shelly AUTO demand so the
   existing script can return to native regulation under its BOOST/NIGHT priorities.
3. Add the existing Shelly Gen3 script client and verify its AUTO/status endpoints and
   watchdog behavior using an unloaded or otherwise safely isolated setup before any
   live integration. Preserve the existing script; do not send direct relay commands.
4. Add motion sensors, outdoor probe and manual controls in separate stages after
   confirming a suitable GPIO allocation and each device's electrical characteristics.
   Follow the wider plan for fault injection and supervised commissioning.

Each step has its own focused checks. No full build, dependency install, flashing,
network operation or live hardware test is implied by approval of this plan; follow the
user's stated approval rules for those actions. Record actual results and unresolved
issues as work proceeds.

Current scope: SHT40 and HC-SR501 are selected; BMP280, TSL2591 and external RGB
LEDs are excluded. Retain MQTT, the diagnostic dashboard and OTA as optional
services; they must not be required for local sensing or regulation.
