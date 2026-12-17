# Comfort Kit V2.2 — Wireless room thermostat
**Detailed design · revised 2026-12-17 · Prototype, not heater-ready**

Use `karmapt-SPEC.md` for the current requirements and `karmapt-PLAN.md` for
implementation status and next actions. This document retains the wider design;
proposed settings and Shelly behavior are not evidence of verified operation.

### Current progress (17 December 2026)

- [x] SHT40 works, according to the user's report; detailed reset, calibration
  and failure/recovery tests remain open.
- [x] OLED single-line formatting, immediate PIR reporting, and persistent
  Wi-Fi reboot backoff are implemented in code. The four focused host tests pass.
- [x] Removed CO₂, BMP280, TSL2591 and external RGB LED support. MQTT, the
  dashboard and OTA remain in the prototype.
- [ ] Compile the latest firmware and verify display, PIR, Wi-Fi recovery and
  electrical behavior on the actual hardware.
- [x] Implement active 25.0/24.5 °C and idle 22.0/21.5 °C temperature
  decisions, a 30-minute motion hold and the Shelly client; host tests cover
  activity, hysteresis, scheduling and response parsing.
- [ ] Build and validate the integration, relay and fallback on the hardware.

## 1. Objective and scope

Build a standalone ESP32 room thermostat that measures indoor temperature and humidity,
detects room activity, measures outdoor temperature, displays local status and controls
an existing 12 V DC-powered Shelly over local Wi-Fi. Preserve the heater's original
control and safety systems. The system must not require a cloud service, Home Assistant,
MQTT broker or internet connection for ordinary temperature regulation.

This builds on the copied IndoorAQ firmware in `firmware/karmapt/`, adapting it for
thermostat use while preserving the original IndoorAQ project. A wired control variant
remains a fallback if Wi-Fi proves insufficiently reliable.

### Decisions

| Item | Status |
|---|---|
| ESP32 Mini with integrated OLED | Selected; exact board revision TBD |
| SHT40 indoor temperature/RH | Selected |
| HC-SR501 PIR | Selected |
| HLK-LD1030 radar | Selected; validate actual module |
| Shelly local Wi-Fi control | Existing Shelly 1 Gen3, model S3SW-001X16EU, firmware 2.2.0; script indooraq 2.1.0 |
| Outdoor DS18B20 probe | Proposed |
| Independent USB 5 V power | Proposed |
| EC11 rotary encoder with switch | Recommended, subject to pin availability |
| Arduino C++ with Arduino CLI | Selected; adapt the copied IndoorAQ scaffold and Makefile |
| Optional window detection, logging, predictive heating | Later phases |

## 2. Architecture

```mermaid
flowchart TD
    PSU[5 V USB supply] --> MCU[ESP32 Mini OLED]
    SHT[SHT40 indoor temp and RH] -->|I2C| MCU
    PIR[HC-SR501 PIR] -->|GPIO| MCU
    RADAR[HLK-LD1030 radar] -->|GPIO| MCU
    OUT[Outdoor DS18B20] -->|1-Wire cable| MCU
    ENC[Optional rotary encoder] -->|GPIO| MCU
    MCU <-->|Local Wi-Fi HTTP RPC| SH[Shelly relay]
    DC[Existing 12 V isolated DC supply] --> SH
    SH -->|Verified thermostat interface| H[Heater with original safety controls]
```

- ESP32 owns temperature regulation, occupancy state, configuration and display.
- Shelly owns the physical relay, AUTO watchdog and timed OFF inhibition. Relay ON restores the heater’s native thermostat regulation; it does not guarantee burner operation.
- Local network connection is necessary to deliver new heating requests, but not for
  measuring temperature, computing demand or operating the display.
- Only a power cable and optional outdoor-probe cable reach the room module.
- Avoid connecting the ESP32 directly to the gas appliance or mains.

## 3. Bill of materials

| Qty | Component | Notes |
|---:|---|---|
| 1 | ESP32 Mini OLED | Confirm MCU, flash, display controller, dimensions and exposed pins |
| 1 | SHT40 breakout | 3.3 V I2C, isolated from internal heat |
| 1 | HC-SR501 | Adjustable PIR module, normally powered from 5 V |
| 1 | HLK-LD1030 | X-band micro-motion radar, digital output |
| 1 | DS18B20 sealed probe | Outdoor measurement, three-wire powered mode |
| 1 | 4.7 kΩ resistor | Initial 1-Wire pull-up |
| 1 | EC11 encoder with push switch | Optional physical setpoint and mode control |
| 1 | 5 V USB supply, ≥1 A | Regulated, reputable isolated adapter; check peak load |
| 1 | 470 µF capacitor, ≥10 V | Optional bulk decoupling; verify USB inrush |
| 3–4 | 100 nF ceramic capacitors | Local decoupling as needed |
| 1 | Ventilated enclosure | Nonmetallic radar face, exposed PIR lens |
| 1 | Radiation shield | Outdoor probe, shaded and ventilated |
| 1 | Outdoor-rated copper cable + connector | Length determined by installation |
| 1 | Appropriate cable-entry and transient protection | Select after routing review |
| 1 | Existing Shelly | Shelly 1 Gen3; existing installation and supply |
| 1 | Existing 12 V DC supply | Heater-side device only |

Optional: window reed contact, I2C GPIO expander. Exclude BMP280, TSL2591 and RGB LEDs. Defer CO₂ sensor,
RTC, custom PCB and additional peripherals until the basic unit works.

## 4. Hardware and pin allocation

Do not assign numeric GPIOs until the exact board's schematic/pinout is known.

| Peripheral | Logical pin(s) | Supply | Notes |
|---|---|---|---|
| OLED | Board-specific SDA/SCL | Onboard | Determine controller, address and display resolution |
| SHT40 | Shared SDA/SCL if compatible | 3.3 V | Address 0x44; check pull-ups and scan bus |
| HC-SR501 | PIR_IN | 5 V | Verify module output voltage with meter/scope |
| LD1030 | RADAR_IN | 5 V | Verify pin naming and output polarity |
| DS18B20 | OUTDOOR_DATA | 3.3 V | Pull up data to 3.3 V |
| EC11 | ENC_A, ENC_B, ENC_SW | 3.3 V logic | Optional, debounced inputs |
| Window contact | WINDOW_IN | 3.3 V logic | Optional, preferably detectable cable fault |

Budget: two I2C pins, two motion inputs, one 1-Wire pin and three encoder pins = eight
GPIOs total, assuming the OLED shares I2C. Verify flash, USB, strapping and boot pin
restrictions. Prioritize sensors over the encoder; use fewer buttons or a suitable
I2C GPIO expander if necessary. Do not feed 5 V into an ESP32 GPIO.

### HC-SR501 setup

- Supply from 5 V, with common ground.
- Start with retrigger mode H and minimum hardware delay.
- Report motion immediately after initialization; test startup behavior on the actual clone.
- Set detection range in the installed room, away from moving curtains and hot airflow.
- Capture both level and transitions; do not extend occupancy solely on rising edges.
- Measure supply current and output voltage on the actual module.

### LD1030 setup

Manufacturer documentation describes a 10.525 GHz Doppler micro-motion module,
3.3–12 V supply, approximately 3.3 V output, and a 10–20 s stabilization interval.
The specified detection range is adjustable, nominally 2–6 m. Use continuous power
initially; the sheet gives up to 16 mA under continuous supply. Confirm revision and
pinout before connection. Start with a short hardware hold interval and tune in-room.

This is not a guarantee of breathing or static-person detection. Evaluate it as a
motion/micro-motion sensor, not as a certified presence detector. If coverage of
quiet occupants is poor, increase hold time, use explicit night/comfort modes,
or substitute a validated presence radar.

### Outdoor DS18B20

```text
ESP32 3V3  ───────────────────── VDD
      │
      4.7k
      │
GPIO  ┴───────────────────────── DQ
GND   ────────────────────────── GND
```

Use a genuine sensor where practical. Do not trust probe cable colors without checking.
Normal powered operation (not parasite power), preferably point-to-point.
Start with short cable, then test final length; 10–30 m is a design target rather
than guaranteed. Pair data with ground; for long runs review bus capacitance,
voltage drop and Analog Devices application guidance. Choose suitable outdoor-rated
cabling and entry protection; avoid exposed spans and proximity to mains/ignition
wiring. If surge exposure is significant, prefer a separately protected remote
sensor or professionally designed isolation/protection rather than an unprotected GPIO.

Mount in a shaded, ventilated radiation shield, away from heated walls, sun and flue
exhaust. Outdoor humidity is out of MVP scope.

### Enclosure

- Place the SHT40 on a separate breakout near lower ventilation openings, away from
  ESP32, regulators, OLED and radar. Use a short cable and thermal separation.
- Provide upper ventilation for internal electronics; keep the temperature sensor out
  of their warm airflow.
- PIR lens must face the room; radar antenna should face a tested RF-transparent cover.
- Avoid heater proximity, direct sun and drafts. Use representative indoor placement,
  not a closed corner or window sill.
- Provide strain relief, service access and a reset/programming port.
- Compare enclosed readings with a reference thermometer after thermal equilibrium,
  with Wi-Fi active and OLED both on and off.

## 5. Shelly integration

The existing device is a Shelly 1 Gen3 (S3SW-001X16EU), firmware 2.2.0, with
`indooraq` script version 2.1.0 enabled. The installed relay interface already works.
Its script treats relay ON as closed thermostat contacts, restoring native heater
thermostat regulation. Relay OFF temporarily inhibits heating. Preserve the existing
heater controls and safety circuits; relay state is not proof of burner operation.

Use the existing script endpoints rather than controlling the relay directly. With the
Shelly script endpoint prefix for the installed script ID, send JSON requests to:

- `POST /auto` with `{"demand": true}` to permit heating or `{"demand": false}` to
  inhibit it. Send fresh demand periodically, including when it has not changed.
- `GET /status` to read mode, demand, relay state, AUTO validity and age, and errors.
- `POST /boost` with `{"enabled": true}` or `false` only if boost control is needed.

Confirm the complete endpoint URL and authentication on the installed device. Use a
DHCP reservation or stable hostname, a trusted local network, and no public port
forwarding. Keep credentials outside source control and logs.

The existing script gives BOOST priority over NIGHT, AUTO and FALLBACK. BOOST lasts
one hour; a short physical button press starts or restarts it and a long press cancels
it. NIGHT inhibits heating from 01:00 to 06:00 when valid local time is available.
AUTO expires after 180 seconds without an update. Outside BOOST and NIGHT, expired
AUTO falls back to relay ON and native regulation. The script refreshes a 60-second
OFF timer every 30 seconds; its expiry restores relay ON if the script stops renewing
inhibition. The script polls once per second. The separate built-in schedules in the
backup are disabled. Preserve these existing behaviors unless separately agreed.

| Parameter | Initial value |
|---|---|
| ESP32 AUTO update | Every 40 s, with fresh valid demand |
| AUTO watchdog | Existing script: 180 s |
| OFF inhibition timer / refresh | Existing script: 60 s / 30 s |
| Request timeout | 2 s |
| Status read | Every 30 s; also after changes |
| Failure fallback | Relay ON, restoring native thermostat regulation |

On an invalid or stale indoor reading or an ESP32 fault, stop sending AUTO updates so
the existing watchdog returns to native regulation; do not renew an OFF demand. On
reconnection, discard stale commands and send demand only after a fresh valid reading.
Display UNKNOWN/OFFLINE when relay status is unknown. A network failure during an
active OFF request may take up to the AUTO watchdog period, plus timing tolerance, to
restore ON; loss of script execution relies on the Shelly's OFF timer. Verify these
behaviors and power-restoration state on the actual device. Power or relay hardware
failure cannot be assumed to leave contacts ON; independent freeze protection remains
necessary where required. Heater safety controls remain independent.

## 6. Control requirements

### Initial settings (all proposed and configurable)

| Parameter | Initial value |
|---|---:|
| Comfort setpoint | 21 °C |
| Economy setpoint | 17 °C |
| Night setpoint | 18 °C |
| Frost-mode setpoint | 8 °C |
| Hysteresis, each side of setpoint | 0.3 °C |
| Occupancy hold | 30 min |
| Manual override | 60 min |
| Indoor sample period | 5 s |
| Outdoor sample period | 30 s |
| Indoor sample stale limit | 30 s |
| Outdoor sample stale limit | 180 s |
| Minimum normal ON/OFF interval | 120 s each; adapt to appliance specification |
| OLED blanking | 30 s |
| Telemetry interval | 60 s |

Frost mode is a software setpoint, not independent freeze protection. The heater
manufacturer's restrictions supersede these proposed switching intervals.

### 6.1 Occupancy

- Record raw PIR/radar signals and last active time separately.
- At startup mark occupancy UNKNOWN until initial evaluation; do not add a timed PIR warm-up gate.
- PIR or validated radar activity marks room occupied and renews the hold timer.
- While either sensor remains active, continue renewing the timer.
- Switch to vacancy only when both remain inactive for the full hold interval.
- Choose conservative comfort behavior when occupancy is unknown or indeterminate.
- Avoid excessive night cooling due to sleeping occupants; use a fixed night schedule
  or manual comfort hold. Do not use motion-only logic to infer that a room is empty.
- Detect stuck-high patterns diagnostically; do not assert sensor failure simply
  because a digital sensor has remained inactive. On uncertain occupancy, degrade to
  ordinary thermostat control.
- Optional radar power gating only after representative stationary-occupant tests.

### 6.2 ESP32 operating modes and priority

These priorities govern ESP32 AUTO requests only. The existing Shelly script independently
applies BOOST and NIGHT ahead of AUTO; an ESP32 OFF request cannot override BOOST.
Do not treat an ESP32 high-temperature limit as an independent safety protection.

| Priority | Condition | Action |
|---:|---|---|
| 1 | Indoor temperature invalid/stale, watchdog fault or critical fault | Stop AUTO updates; Shelly falls back to ON and native regulation after its watchdog, subject to existing BOOST/NIGHT priority |
| 2 | Explicit OFF or tested high-temperature limit | Request temporary OFF through AUTO while healthy; existing BOOST and NIGHT priorities still apply |
| 3 | Frost-only mode | Regulate to frost setpoint |
| 4 | Temporary manual override | Regulate to selected setpoint until expiry |
| 5 | Night/holiday schedule | Apply configured setpoint |
| 6 | Automatic, occupied or unknown | Comfort setpoint |
| 7 | Automatic, confirmed vacant | Eco setpoint |

Optional open-window inhibition belongs below safety/frost handling. Define its
interaction with manual overrides before implementation. Outdoor sensor failure
disables outdoor-dependent optimizations but does not stop regular regulation.
If wall-clock time is unavailable, skip schedule-dependent modes and operate in
the configured non-scheduled fallback; use monotonic elapsed time for leases,
sensor age, occupancy and overrides.

### 6.3 Thermostat state machine

```text
BOOT: send no AUTO demand; wait for fresh valid indoor sample + link validation
    when ready => IDLE

IDLE:
    if allowed and temperature <= target - hysteresis
       and minimum off time elapsed => HEATING

HEATING:
    if critical fault => FAULT immediately
    else if explicit OFF => IDLE immediately
    else if temperature >= target + hysteresis
       and minimum normal on time elapsed => IDLE
    else retain heating demand

Within hysteresis band: keep previous demand.
FAULT: stop AUTO updates so the Shelly returns to native regulation after its
    watchdog, subject to BOOST/NIGHT priority; recover only after validation.
```

Separate desired demand, last successful command, verified relay state and communication
health. Normal switching timers should account for observed relay changes and reset
conservatively after unknown state/reboot. A failed command is a fault, not success.
Fallback to relay ON restores the heater’s native thermostat, not an ESP32-managed
setpoint. Implement watchdog, threshold validation,
CRC checks and sample age tracking. A unique DS18B20 address is preferable; reject
invalid/uninitialized conversions (including startup default readings), CRC errors and
implausible values. Maintain independent heater safety mechanisms.

### Wi-Fi recovery decision

The prototype implements reconnect attempts every 60 s and recovery reboots after
1, 2, 4 and then 8 continuous offline hours, persisting the stage across reboots.
Five continuously connected minutes reset the stage. Reboots are deferred during
OTA and suppressed if recovery state cannot be safely loaded or saved. This code
has host timing tests but requires a build and bench validation. Wi-Fi association
is not proof that the Shelly is reachable or a heater demand was accepted.

## 7. Firmware architecture

Use the copied IndoorAQ Arduino sketch and Arduino CLI Makefile as the starting point.
Keep the existing project layout and dependencies where useful; do not migrate to
PlatformIO. The copied sketch is currently `indooraq.ino`; retain or rename it and
update the Makefile consistently as part of implementation. The current Makefile targets
an ESP32-C3 SuperMini; confirm the actual OLED board and set its FQBN and GPIO mapping
before building or wiring. The existing pin assignments are not approved for a different
board. Keep the original IndoorAQ project separate and preserve its behavior.

| Existing module | KarmaPT adaptation |
|---|---|
| `indooraq.ino` | Adapt setup and loop for thermostat scheduling, Shelly updates and display; keep loop responsive. |
| `config.h`, `build_config.h`, `devices.conf` | Review board pins, timing and device profiles; avoid carrying unrelated device settings into KarmaPT. The Makefile generates `build_config.h` for a selected ID. |
| `sensors.h/.cpp` | Reuse SHT4x initialization and sampling; add explicit validity, plausibility and last-success timestamps. Add DS18B20 support after hardware selection. |
| `motion.h/.cpp` | Use HC-SR501 and LD1030 inputs; validate voltage, polarity, startup and continuous active levels. Edge capture alone must not lose occupancy while an input stays active. |
| `network.h/.cpp` | Reuse Wi-Fi reconnect where appropriate; review boot waits, retries and reboot behavior so local control remains responsive. |
| `state.h/.cpp` | Adapt shared hardware state; keep thermostat policy and state transitions separate from hardware and network globals. |
| `status.h/.cpp`, `web.ino` | Adapt diagnostics to show sensor freshness, mode, desired demand, verified relay state and communication health. Unknown relay state must be explicit. |
| `ota.h/.cpp` | Existing OTA is present; gate AUTO updates during OTA and require fresh validation before resuming after restart or error. |
| `mqtt.h/.cpp` | Existing telemetry is optional; broker availability or connection attempts must not delay regulation or Shelly updates. |
| `leds.h/.cpp` | Keep onboard error indication only if supported by the board; use the OLED adapter for display. No external RGB LEDs. |
| `tests/`, `Makefile` | Follow the existing host-test and Arduino CLI conventions; add focused host tests and update device profiles without modifying unrelated configurations. |

Add small host-testable standard C++ modules for thermostat hysteresis, occupancy,
mode policy and timing, plus a bounded Shelly HTTP client. Use plain structs, scoped
enums, explicit units and timestamps. Domain functions take samples, state, time and
configuration and return new state and demand; hardware adapters own side effects.
Existing sensor values and motion aggregation are monitoring inputs, not yet validated
thermostat controls. Use the actual age of the last successful, valid SHT4x reading;
retaining an old value after a failed read must not make it fresh. Do not convert an
invalid reading into a valid zero.

The copied sketch currently waits for initial Wi-Fi and NTP and attempts MQTT
connections; inspect and bound or defer these paths so no network service is required
for local sensing, control calculations or display. Ordinary regulation does not require
NTP, MQTT, cloud access or internet. Ensure HTTP and all other network operations cannot
indefinitely block the control loop or watchdog. Review the current OTA callbacks, which
only set an OTA flag, before adding thermostat control. Stop AUTO refresh during OTA;
after an OTA error or reboot, resume only after fresh validation.

Use the existing project environment and targeted host tests. The Makefile's `compile`
target generates `build_config.h` for the selected device and writes build output;
inspect the selected profile before running it. `make setup` installs or updates tools
and libraries and requires separate approval. Confirm the installed Arduino core and
libraries rather than assuming or installing dependencies. Add libraries for new hardware
only after confirming the hardware and agreeing on dependencies.

### Configuration

Persist versioned settings with ESP32 NVS/Preferences. Validate finite temperature
values, allowable ranges, mode, hysteresis, switching/lease timers and sensor assignments.
Write on explicit changes, not each sample. Recover safely from corrupted settings.
Keep passwords private and support deliberate reset. NTP may be used for schedules;
internet time is not a prerequisite for thermostat hysteresis.

### OLED and manual control

Main screen (adapt to actual pixel dimensions):

```text
21.4 C   H*
RH 48%   AUTO
SET 21.0
```

Use additional screen for outdoor temperature, presence activity and Wi-Fi/Shelly health.
Indicate actual confirmed relay state independently of demand. If unavailable, display
a clear offline/unknown indication. Show temperature first; avoid too much tiny text.
Blank screen after timeout, wake on input or optionally PIR. Encoder rotation adjusts
setpoint; short press cycles screens; long press selects manual override or mode.
If encoder/pin availability is poor, use one button plus local web settings.

## 8. Telemetry and future heating optimization

Log timestamp, indoor/outdoor temperatures, RH, raw sensor signals, occupancy, mode,
target, requested/observed relay output, connectivity, fault flags and firmware version.
Reuse serial diagnostics and, if useful, existing MQTT telemetry; MQTT remains optional
and must not affect control. Do not continuously write flash. Further local network
export or periodic collection can follow. Relay runtime is an
estimate of heat demand, not measured gas consumption or burner activity.

Use outdoor data initially for display and logging. Later fit a simple room model:

```text
dTi/dt = a*u - b*(Ti - To)
a = effective heating rate (K/s)
b = effective loss rate (1/s)
u = verified relay state (proxy for heat input)
```

Estimate parameters from stable heating/cooling segments, validate on separate days,
filter sensor noise and account for sun, ventilation, thermal lag and internal heat.
Without known delivered thermal power, identify rates/time constant rather than
claiming absolute heat capacity or heat-loss coefficient. Compare predicted preheat
times to actual results before enabling adaptive control. Open-window detection from
a sustained fast temperature drop can be explored but should not falsely disable
heating for ordinary cooling; a physical contact is more definitive.

## 9. Implementation milestones

| Phase | Deliverable | Gate |
|---|---|---|
| 0 | Review copied scaffold and identify board and sensor revisions; document existing Shelly interface | Exact board/FQBN, GPIO map, sensor output polarity and existing integration documented |
| 1 | Breadboard power, OLED, SHT40 | Reliable readings, no boot/brownout issues |
| 2 | HC-SR501 and LD1030 drivers | Raw digital events logged immediately; startup behavior verified |
| 3 | Outdoor probe | CRC-valid readings at installed cable length |
| 4 | Occupancy and thermostat domain logic | Host unit tests pass |
| 5 | Shelly client and bounded lease | Unloaded relay returns ON after link loss, subject to script priority and watchdog |
| 6 | Integrate display, modes and persistent config | Restart and manual control tested |
| 7 | Enclosure and calibration | Thermal bias and radar coverage measured |
| 8 | Fault injection and soak test | Acceptance criteria below pass |
| 9 | Supervised heater commissioning | Verified manufacturer-compatible interface and safety behavior |
| 10 | Optional data export and adaptive heating | Baseline stable; improvements tested separately |

Recommended sequence: bench hardware → repeatable unit tests → unloaded Shelly
integration → enclosed sensor validation → supervised heater commissioning.

## 10. Acceptance tests

Proposed acceptance targets; adjust with actual heater constraints.

- [ ] Board revision, GPIO voltage compatibility and supply peak current documented.
- [ ] No unexpected ESP32 resets during normal Wi-Fi reconnect/display activity in a 24 h bench run; verify the deliberate recovery reboot schedule separately.
- [ ] Indoor temperature within 0.3 °C of suitable reference under stable conditions;
      investigate systematic self-heating rather than blindly adding an offset.
- [ ] Outdoor probe passes one-hour logging at final cable length without invalid
      readings under normal conditions; unplug probe and verify graceful degradation.
- [ ] PIR entry detection and radar micro-motion coverage measured; test reading,
      sitting still, sleeping, vacant room, fans and adjacent-room motion.
- [ ] Both inactivity timeout and sensor retriggering behave as configured.
- [ ] Host tests cover hysteresis boundaries, hold expiry, mode priority, invalid or
      stale samples, timestamp rollover, minimum times and immediate safety OFF.
- [ ] Unloaded relay responds to explicit ON and OFF, with state readback.
- [ ] Repeated OFF inhibition renews its timer without unnecessary relay switching.
- [ ] AUTO updates expire as configured; reboot and power restoration do not restore stale ESP32 demand.
- [ ] Disconnect Wi-Fi, reboot router, power off ESP32, stall firmware, reject RPC
      authentication, unplug temperature sensor, test stuck sensor output.
- [ ] Lost AUTO updates return the relay ON after the 180 s watchdog plus measured
      tolerance, outside BOOST/NIGHT; no manual intervention required. Test independently
      of ESP32 execution. Verify script failure restores ON via the 60 s OFF timer.
- [ ] Shelly restart and script failure (if used) verified; no conflicting schedules.
- [ ] Recovery requires fresh valid indoor reading and fresh demand calculation.
- [ ] Display does not claim confirmed OFF/ON when relay state unknown.
- [ ] Config survives restart; malformed config rejected; credentials never logged.
- [ ] Seven-day integrated soak test before relying on occupancy optimization.
- [ ] Independent manufacturer safety controls and necessary freeze protection verified.

## 11. Open decisions

1. Exact ESP32 Mini OLED model, display resolution/controller and usable GPIOs.
2. Shelly endpoint URL, authentication and verified power-restoration behavior.
3. Confirm existing relay ON/native-regulation behavior under each relevant failure.
4. Desired outdoor probe mounting location, cable length and transient protection.
5. Whether the EC11 is necessary or web configuration alone is sufficient.
6. Final comfort/eco/night settings and switching limits.
7. Actual LD1030 coverage for stationary people; possible radar substitution.
8. Exact board compatibility, required libraries and KarmaPT device profile for the existing Arduino CLI scaffold.

## 12. Technical references

- Sensirion, [SHT40 product and datasheet](https://sensirion.com/products/catalog/SHT40).
- Hi-Link, [HLK-LD1030 manufacturer specification, mirrored by Oneyac](https://uploadcdn.oneyac.com/attachments/files/brand_pdf/hi-link/05/CF/HLKLD1030.pdf).
- Analog Devices, [DS18B20 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/DS18B20.pdf).
- Analog Devices, [Guidelines for Reliable Long Line 1-Wire Networks](https://www.analog.com/en/resources/technical-articles/2022/07/16/06/39/guidelines-for-reliable-long-line-1wire-networks.html).
- Shelly, [Switch RPC API](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/).
- Shelly, [Script HTTPServer API](https://shelly-api-docs.shelly.cloud/gen2/Scripts/APIs/HTTPServer/).

Documentation was checked for the originally proposed SHT45, LD1030, DS18B20 and generic Shelly RPC; SHT40 specifics remain to be verified;
exact board pinout, actual HC-SR501 variant and heater manual remain unverified.
Shelly model and script behavior above were read from the supplied backup; actual
operation, endpoint access and failure timing still require device verification. The copied IndoorAQ scaffold has been adapted; the user reports a working SHT40,
and the focused host tests pass. A successful current firmware build and the
remaining bench and heater-integration tests have not been established.

