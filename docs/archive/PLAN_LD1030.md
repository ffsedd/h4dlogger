# Plan: replace LD1020 with LD1030 in indooraq

Status: firmware implementation complete; remaining verification skipped at user request. On 2026-12-03 the user approved deferring idle state and timing characterization to step 4. Baseline: `h4dlogger` commit `bad73cc`, clean working tree at review time. Paths below are relative to the repository root.

## Goal and scope

Replace the `firmware/indooraq` LD1020 channel with an HLK-LD1030 connected through its digital motion output, preserving the AM312 and the existing motion-gated CO₂ LED, MQTT, and dashboard behavior. This is a motion/micro-motion sensor, not a guarantee of detecting a completely stationary occupant. Do not add a UART protocol or infer range, occupancy counts, or light readings from the digital output.

The recommended compatibility choice is to rename firmware internals and the local web label to LD1030 but retain the existing external JSON keys and MQTT topic for now. This avoids breaking the shared dashboard and deployed consumers; document that the historical `ld1020` channel denotes the physical radar input and that readings before and after the sensor change are not necessarily comparable. A new topic/key or a cutover by device is a separate interface migration requiring an explicit decision; do not silently publish duplicate series.

## Findings

- `config.h` currently sets `PIN_LD1020 = GPIO_NUM_0` and `LD1020_PRESENT = false`; this is a build-time declaration, not hardware detection. All devices currently share this setting.
- `motion.cpp` registers a CHANGE interrupt and stores only the latest sampled level and edge time. `read_motion_sensors()` runs once per `loop()` and attributes elapsed time to the previously observed state. Multiple edges between loop passes can be lost, and attribution is approximate. An input already high at setup has an initial `lastMotionTs` of zero until an edge. These are existing limitations, not evidence that the LD1030 needs a new protocol.
- `state.h/.cpp` define radar status and time-weighted aggregates; `leds.cpp` uses the latest radar or AM312 motion timestamp to gate the CO₂ LED for `MOTION_HOLD_MS` (30 min). A continuous high does not continually refresh that timestamp. Preserve these semantics during the replacement and record observations if they prove unsuitable.
- `mqtt.cpp` publishes `<DEVICE_ID>/ld1020/motion_fraction` as `timestamp,value` when the aggregate has time, nominally every five minutes. `status.cpp` emits `ld1020_motion` as 0/1 even when absent and `gpio.ld1020_input` as null when absent. `web.ino` displays `ld1020_motion`; `mqtt_server/indoor_dashboard/dashboard.js` also consumes that exact JSON key. Historical logs and external subscribers may rely on the MQTT name. Absence is configuration, not a diagnosed unplugged sensor.
- The Makefile builds an ESP32-C3 SuperMini with `make compile ID=<device>` and rewrites `build_config.h`; `tests/` currently contains only a standalone Wi-Fi retry test, with no established motion test runner. `firmware/motion_diagnostic` is a separate GPIO diagnostic, not a production motion test.

## Hardware assumptions and gates

1. Confirm the installed part is **HLK-LD1030**, its board revision, markings, supply, and physical pad order against the actual module. The manufacturer's [LD1030 datasheet](https://uploadcdn.oneyac.com/attachments/files/brand_pdf/hi-link/05/CF/HLKLD1030.pdf) describes P1 `O` as TTL high/low output, `G` as ground and `V` as 3.3–12 V input; P2 `IIEN`, `DAT`, `TXD` are download/debug ports. The [manufacturer catalogue](https://uploadcdn.oneyac.com/attachments/files/brand_pdf/hi-link/A0/09/URB4803LD30WR3.pdf#page=52) describes active-high IO. Verify polarity and levels on the exact hardware before connecting to the ESP32; do not infer a UART interface from `TXD`.
2. With power off, connect `V` to a verified suitable supply, `G` to common ground and `O` to the chosen ESP32 input. Reuse GPIO0 only after checking the actual board wiring and pin conflicts. Verify output voltage under the chosen supply is safe for the ESP32-C3 input, and that power capacity is adequate. The datasheet lists 3.2–3.4 V output and up to 16 mA at full supply; it does not prove that every module variant or board is electrically identical.
3. The datasheet specifies 10–20 s power-on stabilization, typical 5 s output hold and 2 s lockout, and 2–6 m adjustable frontal range. These are module characteristics, not firmware settings or guaranteed pulse timings. Wait at least the specified maximum after sensor power-up during testing; ESP reset is not necessarily sensor power-up. Confirm orientation, enclosure and actual sensitivity in place. Record the observed configuration and avoid adding blocking delays.
4. Identify which device(s) will physically receive the replacement. `LD1020_PRESENT=false` currently applies to all builds: do not globally set the replacement present merely to make a test work. Select and document a per-device configuration only if installations differ; absent hardware must not be interpreted as a verified low input.

## Implementation sequence

### 1. Baseline and hardware characterization

**Done:** Baseline compiled in an isolated copy with `make compile ID=lab` (Arduino CLI 1.6.0; ESP32 core 4.0.0). User confirmed bedroom, HLK-LD1030, GPIO0, common ground, 3.3 V supply and output, and HIGH on motion. User approved deferring idle LOW, initial state and output timing checks to step 4. Commit: `a7d9b1a`.

- Inspect current status and any newer changes before editing. Record selected device IDs, sensor part/revision, supply, chosen input pin, power-on behavior, active level, and the expected external contract. Capture idle/motion output with a meter or logic analyzer after stabilization; record whether the initial signal is high and observe hold/lockout under representative movement.
- Build the unmodified firmware in an isolated copy using an existing ID, e.g. `make compile ID=lab`. The Makefile rewrites `build_config.h` and creates build output, so protect the original working tree and do not run `make setup` or change dependencies automatically. Record CLI/core/library versions and any baseline failure.
- Acceptance: baseline build recorded and user-confirmed part, bedroom wiring, supply, output voltage and HIGH-on-motion recorded. Physical observation of idle state, initial state and timing is deferred to step 4 by user approval; do not claim instrument verification.

### 2. Replace the internal radar channel

**Done:** Commit `2182f6d`. `make compile ID=bedroom` and `make compile ID=lab` passed in an isolated copy; C++11 compile-time assertions confirmed bedroom enabled and lab, kitchen, playroom disabled. Existing AM312 logic and legacy MQTT/JSON names were preserved by inspection. Hardware checks remain in step 4.

- In `firmware/indooraq/config.h`, rename the pin/presence constants for LD1030, retaining GPIO0 as the proposed default only if step 1 validates it. Leave disabled by default unless the relevant build profile explicitly selects an installed sensor; preserve AM312 settings.
- Rename the radar state, aggregate, setup function, ISR variables, and logging consistently in `state.h`, `state.cpp`, `motion.h`, `motion.cpp`, `indooraq.ino` and `leds.cpp`. Keep `INPUT`, active-high interpretation, CHANGE interrupt, current aggregation, 30-minute LED gate, and AM312 logic unchanged, conditional on the verified module output. Correct comments that call the radar a PIR sensor. Avoid a UART dependency, ISR float arithmetic or serial output, unnecessary abstractions, and unrelated timing rewrites.
- Keep the disabled path free of interrupt setup and aggregate samples. Update documentation with wiring, per-device enablement, stabilization, behavior and the limitations identified above. Do not claim physical presence can be autodetected by GPIO.
- Acceptance: both present and absent configurations compile; AM312 and non-motion paths remain unchanged; code references consistently identify LD1030 internally and preserve the existing time and LED semantics.

### 3. Preserve external interfaces and update the local display

**Done:** Commit `dbcfe9c`. `node --check` passed for embedded dashboard JavaScript; static checks confirmed the legacy JSON keys, dashboard reference and MQTT topic/metric. Full runtime verification was not performed.

- In `mqtt.cpp`, use renamed internal state but retain `ld1020/motion_fraction`, payload format, interval and reset behavior. In `status.cpp`, preserve `ld1020_motion` and `gpio.ld1020_input`, including current absent behavior and JSON types. Update `web.ino` visible label to LD1030 and leave its JSON reads compatible. The central dashboard continues using `ld1020_motion` and needs no functional change for this compatibility choice.
- Document the intentional legacy names and sensor replacement date/device in the operational notes so users can interpret historical data. If a distinct LD1030 series is required, agree on versioned keys/topics, mixed-firmware dashboard support, historical continuity and rollout order before changing this plan.
- Acceptance: `/data` remains valid JSON with the old keys/types, embedded and central dashboards still consume it, and subscribers receive the same topic and CSV shape. Disabled behavior matches baseline. No LD1030 result is mislabeled as an independently measured LD1020 channel in documentation.

### 4. Verification and handover

**Skipped:** On 2026-12-03 the user requested firmware changes only and will perform the remaining verification personally. Host motion tests, runtime/API checks and hardware testing were not performed. No commit for this skipped step.

- Add focused host-side tests for any extracted pure motion logic, or a small hardware-independent harness with Arduino stubs if needed. Test disabled input, initial low/high, high and low transitions, multiple transitions between loop drains (document existing loss), aggregation/reset, `millis()` rollover and radar/AM312 LED interaction. Assert existing behavior rather than claiming precise edge integration. Check JSON keys/types and MQTT topic/payload with a representative stub or integration test; test central and embedded dashboard rendering with both 0 and 1.
- Build with the documented Arduino CLI/core/libraries in isolated copies for LD1030 enabled and disabled, including a real configured device ID. Run the existing host test with an available C++ compiler, e.g. `c++ -std=c++11 tests/wifi_power_retry_test.cpp -o /tmp/wifi_power_retry_test && /tmp/wifi_power_retry_test`, and run the new focused tests. Record exact commands and results; do not install or modify dependencies silently.
- Bench-test the actual ESP32 and module after stabilization: idle, deliberate motion, sensor-held output, deassertion and retrigger; compare the pin with `/data`, the on-device page, central dashboard, serial log and MQTT fraction over a complete aggregation window. Verify AM312 alone still gates the LED, LD1030 alone gates it, and expiry after the last recorded edge matches the existing 30-minute policy. Check disabled configuration without assuming a disconnected input is electrically low. Test reboot/power-up behavior and ensure normal Wi-Fi, OTA servicing and I²C measurements continue. Record output waveform and timing rather than asserting exact equality to nominal datasheet delays.
- Hardware acceptance: verified wiring and safe levels, both motion transitions reflected correctly during observed test cases, bounded fraction consistent with measured high time at loop-cadence accuracy, unchanged AM312 behavior, usable dashboards and compatible MQTT. List any untested device or hardware limitation explicitly. A successful build alone is not hardware acceptance. No flash, OTA upload, router synchronization or deployment without explicit authorization.

If this plan is approved as a refactor, work one step at a time, run that step's applicable checks, make a focused local commit, and annotate the plan after the commit with its hash and exact check results. Do not include unrelated changes; stop and record a blocker if a required check cannot pass. Record the hash after committing without amending that commit.
