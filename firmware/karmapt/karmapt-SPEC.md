# KarmaPT specification

Status: working specification, 17 December 2026. This describes the intended
thermostat and distinguishes it from the current prototype. Proposed values and
unverified hardware behaviors remain subject to confirmation before heater use.
See `karmapt-PLAN.md` for progress and `Comfort-Kit-V2-PLAN.md` for the detailed
design and source assumptions.

## Objective and boundary

The ESP32 room unit measures indoor temperature and humidity, displays local
status, and will send fresh heating demand over local Wi-Fi to an existing Shelly
script. The Shelly controls the existing heater thermostat interface; preserve the
heater's original controls and independent safety protections. Do not equate
relay state with burner state. Local sensing and thermostat calculations must not
depend on internet, NTP, MQTT, the diagnostic dashboard, or a cloud service.
Local Wi-Fi and the Shelly are required to deliver new remote demand.

The prototype code calculates a temperature demand and sends it to the Shelly
script. The user reports that the setup was tested and works (17 December 2026);
the specific test conditions were not provided. Fault and recovery cases remain
to be verified. Wi-Fi association alone does not establish Shelly reachability.

## Hardware and exclusions

- Selected: ESP32-C3-class OLED board, SHT40, HC-SR501 PIR and LD1030 radar.
  The actual board revision, usable pins, logic levels and sensor pinouts still
  need verification. The existing Arduino target is
  `esp32:esp32:nologo_esp32c3_super_mini`, not proof of board identity.
- Prototype I²C uses SDA GPIO5 and SCL GPIO6, with a reported working SHT40;
  verify actual bus devices, pull-ups, power and display geometry. The code uses
  an SSD1306 128 × 32 controller buffer, a 72 × 20 clipped region and 180°
  rotation. This is a tested-code configuration, not a fully mapped panel.
- GPIO3 is the user-connected HC-SR501 input and GPIO0 the inherited LD1030 input;
  the user reports GPIO3 works for PIR. Both inputs are currently configured
  present, but that does not verify physical connection. The radar assignment is
  provisional. Verify startup, reset and programming with the PIR connected;
  confirm the board and safe output levels before wiring.
- The rotary encoder and GPIO1 inhibit LED are implemented; an outdoor DS18B20
  is deferred. BMP280, TSL2591, external RGB status LEDs and CO₂ support are excluded.
- Preserve MQTT telemetry, the diagnostic web dashboard and OTA as optional
  services; their absence or failure must not stop local regulation.

## Indoor sensor and display

1. SHT40 readings must be non-blockingly scheduled at an appropriate cadence;
   the plan proposes 5 s, while the current code samples at 2 s. Code tracks explicit
   success, plausibility and monotonic last-success time; hardware testing remains. The proposed stale
   limit is 30 s; do not convert failure to a plausible zero or renew a heating
   demand using stale data.
2. The normal display presents temperature to one decimal place and humidity as
   a rounded percentage on a single centered line, e.g. `27.3 42%`. A smaller
   font may be used for long readings. Show waiting, failure or stale state
   clearly; allow recovery after a sensor returns without requiring a reboot.
3. Display and sensing must remain responsive when Wi-Fi or time synchronization
   is unavailable. Test reset, power-cycle, disconnection, recovery and thermal
   bias. Sensor detection at boot is not an ongoing health check.

## Wi-Fi recovery and link health

KarmaPT uses DHCP. The user reports the OpenWrt reservation now works, and the
local OTA target is configured as `10.11.12.115`; the OTA target does not assign
an address to the device.

- Retry Wi-Fi connections while offline, currently at 60-second intervals.
- After continuous offline periods of 1, 2, 4, then 8 hours, request a recovery
  reboot; cap subsequent delays at 8 hours. Persist the stage before restarting,
  and reset it only after five minutes of continuous Wi-Fi connection. Time
  spent restarting is additional to each offline interval.
- Defer recovery reboots during OTA. If recovery state cannot be loaded or
  persisted, keep reconnecting and suppress recovery reboot rather than risk a
  rapid reset loop. Recovery timing uses monotonic elapsed time and must work
  across timer wrap.
- Wi-Fi association and an IP address do not establish Shelly reachability or
  successful command delivery. Relay-state feedback is not required for control;
  any optional relay diagnostics must remain distinct from demand. Verify reconnect, persisted state, storage errors
  and recovery on hardware; the current backoff is host-tested only.

## Motion and occupancy

Use HC-SR501 and LD1030 raw levels and transitions. The PIR reports immediately
after initialization with no software warm-up delay, as requested; startup readings
can be transient. Configured presence does not detect an unplugged or floating
sensor, and raw motion is not a validated occupancy determination. KarmaPT reports
`pir_*` and `radar_*` JSON fields and publishes `pir/motion_fraction` and
`radar/motion_fraction` MQTT topics. They replace the previous `am312` and
`ld1020` identifiers; update subscribers and preserve historical interpretation.
The shared dashboard must also accept the legacy JSON keys from other devices.

Heating starts in active mode. A high level or captured motion pulse from either
configured sensor selects active and renews a 30-minute hold; after 30 minutes
without motion the state becomes idle. With neither sensor configured, the state
remains active. The `/data` field `heating_activity` reports the state. Sensor
configuration is not a health check: disconnected, floating or stuck inputs are
not detected. Verify continuous-high behavior, false triggers and radar coverage;
no activity is not proof of absence.

## Rotary encoder

The encoder uses GPIO4 (A), GPIO7 (B) and GPIO10 (push button), with internal
pull-ups; its contacts connect to ground. Turning adjusts the selected inhibit
limit from 5 to 35 °C. Each step changes it by 1 °C. Previously saved
fractional values are rounded to the nearest degree when loaded, with half
degrees rounded up. Web preset changes also use 1 °C increments. Pressing the button switches the
selected setting between active and idle. The OLED previews the selected limit
immediately, marking idle with `I`, and returns to the temperature display
after five seconds. Control and telemetry apply the edited limits together
one second after the last adjustment. A successful web save supersedes the
preview immediately. Sensor errors take display priority. Settings are stored together after
five seconds without a change; save failures are logged and retried. Missing or
invalid stored data falls back to the defaults. GPIO10 and the encoder behavior
still need verification on the installed board. The user reports that the encoder
works; the direction was subsequently reversed in code and awaits a hardware check.

## Thermostat and Shelly contract

GPIO1 drives an external active-low inhibit LED: it is on while the local
temperature policy requests inhibition and off for permit or unavailable. It
does not confirm that Shelly accepted the demand or that its relay is off.

By default, active mode inhibits at 25.0 °C and permits at 24.5 °C; idle mode
inhibits at 22.0 °C and permits at 21.5 °C. The encoder adjusts each inhibit
limit independently; its permit limit stays 0.5 °C below. The controller uses the 10-second filtered temperature and
projects its smoothed trend five minutes ahead, capped at ±0.15 °C. Inside
the band it switches early if that projection reaches a limit. Otherwise
it holds the previous decision. Missing trend data disables prediction.
Mode changes take effect immediately. On startup or after an invalid reading it defaults to permit in the dead band. An invalid
or stale reading, or OTA in progress, makes the decision unavailable. The
`/data` endpoint reports the desired decision, the last accepted AUTO command, and the
relay state returned by the Shelly separately. The client checks `/status` before
each AUTO update and refreshes the current decision every 40 seconds. On sensor,
Wi-Fi or communication failure or during OTA, it stops refreshing; after a fault
it waits for a new valid sample and checks status before trying again. Requests
use two-second connection and read timeouts; failures retry no sooner than five
seconds. An in-flight command can complete as a fault occurs.

The broader design proposes 21 °C comfort, 17 °C economy, 18 °C night, 8 °C
frost, ±0.3 °C hysteresis and 120 s minimum normal on/off intervals; these are
proposals, not calibrated or approved operational settings. Manufacturer limits
and independent safety protection take precedence. Require a fresh valid indoor
reading and validated link/status before sending a fresh demand; use monotonic
time for freshness, switching intervals and leases. Do not reuse stale commands.
Relay-state feedback is not required for KarmaPT control. The current client
checks status and command responses; its relay field is optional diagnostics and
must not be interpreted as burner state. Configuration must be validated and
safely persisted.

The supplied Shelly backup describes script endpoints `/auto` and `/status`, a
180-second AUTO watchdog, a separate timed OFF inhibition, and BOOST/NIGHT
priority. The user reports that Shelly integration works and the integration
phase is complete; the exact fault-test conditions were not recorded. The user
supplied the address and confirmed no authentication is required. Verify future
changes to relay priority, watchdog and restoration with an unloaded setup. No
direct relay control or unverified live commands are authorized by this specification. On stale/invalid input, OTA or fault, stop
refreshing AUTO demand; rely on the *verified* independent Shelly fallback and
heater safety protections, not an assumed ESP32 command. Device power and relay
hardware faults cannot be assumed to leave contacts ON.

## Current implementation limitations from review

- MQTT connection attempts and Wi-Fi/NTP startup run on the main path and may
  delay sampling and temperature updates. The Shelly worker stops refreshing
  once its last sample is stale; the actual relay then depends on the Shelly's
  existing priority and watchdog behavior.
- The onboard error LED checks sensor initialization, not the current reading's
  validity. A sensor that fails after initialization, or was never detected, can
  therefore leave the LED reporting OK even while the OLED shows an error.
- `/data` includes the last relay state returned by Shelly as optional diagnostic
  data, not a control input. It can be stale because relay changes are asynchronous
  and its age is not reported. `shelly_ok` reflects the last acknowledged
  transaction, not continuous verification.
- The user reported “SHT40 waiting” recurring. The code displays it during setup;
  determine whether the board is restarting by checking uptime and reset reason.

## Acceptance and evidence

- [x] The user reports that the setup was tested and works (17 December 2026).
  This report does not specify which operating modes or fault cases were tested.

- [x] The user reports that the SHT40 works (17 December 2026). This alone does
  does not establish calibration, stale-data handling or extended outage behavior.
- [x] Twelve host tests pass with the existing C++ compiler (17 December 2026),
  covering activity, temperature policy and validity, encoder input and storage,
  OLED formatting, Shelly scheduling and response parsing, and Wi-Fi retry and
  reboot backoff. Changed firmware files were compiled individually; a complete
  build after the latest encoder and LED changes has not been verified here.
- [ ] Build current firmware and verify board, GPIOs, electrical levels and bus.
- [x] User reports disconnecting the SHT40 shows an error and reconnecting it
  restores readings.
- [ ] Verify remaining freshness, restart and bias cases; keep local sensing and
  display responsive without network services.
- [ ] Verify both motion sensors, startup behavior, sustained levels and occupancy logic.
- [ ] Verify Wi-Fi outages, retry schedule, persistence, OTA interaction and
  recovery on hardware, including a failed NVS write.
- [x] Host-test the implemented active/idle temperature policy, startup, invalid
  readings, timer wrap and Shelly scheduling and response parsing.
- [ ] Verify remaining timing, network fault, sensor and Shelly priority cases
  on the integrated hardware.
- [ ] Verify Shelly communication and fallback with an unloaded relay, including
  power, script, Wi-Fi and authentication failures; then complete supervised
  commissioning and soak tests in the broader plan.
