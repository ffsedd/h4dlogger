# KarmaPT implementation plan

Status: working plan, 17 December 2026. The requirements and proposed limits are
in `karmapt-SPEC.md`; the detailed heater and Shelly design remains in
`Comfort-Kit-V2-PLAN.md`. A checked item is evidence of that specific activity,
not approval or completion of an entire phase. Unchecked work is pending.
Hardware actions, network operations, dependency installs, lengthy builds and
contact with the heater still require the user's stated approvals.

## Review findings and next actions (17 December 2026)

- [ ] **P1: Prevent optional network services from delaying control.** Wi-Fi/NTP
  startup and synchronous MQTT connection attempts can hold up the main loop,
  sensor sampling, display and demand updates. Verify behavior when the broker
  accepts TCP but does not answer and when NTP or Wi-Fi is unavailable; ensure
  stale samples are not renewed and the specified fallback is observed.
- [ ] **P2: Make onboard fault indication reflect current temperature validity.**
  The current LED code checks initialization only, so a failed read after
  initialization or a sensor absent at boot can still produce an OK code.
- [x] Relay-state feedback is not required for KarmaPT control (user decision).
  Existing relay diagnostics are snapshots and do not require a freshness feature.
- [ ] Investigate the intermittent “SHT40 waiting” screen by recording uptime,
  reset reason and serial boot messages; waiting is drawn during setup, not on
  an ordinary failed sensor read. Do not assume a cause without evidence.
- [ ] Verify the encoder direction and GPIO1 LED inversion after deploying the
  latest code; the user reported encoder operation before the direction fix.
- [ ] Check the actual radar connection and GPIO0 configuration: an unconnected
  or floating input configured as present cannot be diagnosed by this firmware.
- [ ] Later: add the outdoor temperature probe.

## Next milestone: rotary encoder and temperature adjustment

- [x] User selected GPIO4, GPIO7 and GPIO10 for encoder A, B and button;
  user reports the encoder works. Direction was reversed in code afterward.
- [ ] Verify GPIO10, wiring, boot behavior and encoder operation on the board.
- [x] Button selects active/idle; rotation adjusts the inhibit limit immediately.
  The OLED shows the selected limit briefly and returns to readings after 5 s.
- [x] Use 0.5 °C steps, limits of 5–35 °C, persistent settings and a permit
  threshold 0.5 °C below the chosen inhibit limit.
- [x] Implement encoder input, display interaction and persistent temperature
  settings. Host tests cover input, adjusted hysteresis and storage fault cases;
  changed ESP32 sources compiled individually.
- [ ] Verify display, input direction, settings persistence and sensor/Shelly
  fault behavior on hardware.
- [ ] Build and verify both settings and their effect on heating using the
  connected hardware.
- [ ] Later: add the outdoor probe.

## Previous verification notes

The user now reports phases 0, 1, 2, 4, 5 and 6 done. The earlier checklist
below is retained for details not individually recorded in that report; it is
not a list of prerequisites for beginning the encoder milestone.


The user reports that the setup was tested and works (17 December 2026). The
report did not specify test conditions, so individual build, sensor, priority
and fault-recovery checks below remain open until their results are known.

1. Confirm which motion sensors are actually fitted. Both `PIR_PRESENT` and
   `RADAR_PRESENT` are currently true; a floating or disconnected input is not
   detected and can affect the active/idle decision. Verify the installed
   sensor coverage and its sustained-high and short-pulse behavior.
2. With approval for a potentially lengthy build, run `make compile ID=karmapt`
   in `firmware/karmapt`. The host tests and individual compilation checks do not
   validate Arduino sketch generation or the final linked firmware.
3. With approval for hardware/network actions, verify the built firmware and
   Shelly integration on an unloaded relay. Check demand changes, BOOST/NIGHT
   priority, the 40-second refresh, sensor and Wi-Fi failures, the 180-second
   watchdog and fresh-reading recovery before heater commissioning.
4. Check that the dashboard, MQTT and OTA still work, and address the existing
   startup and MQTT blocking paths before relying on continuous local sensing.

## 0. Establish the baseline — done

- [x] User reports phase 0 done (17 December 2026).

- [x] Select SHT40, HC-SR501 and LD1030; exclude BMP280, TSL2591, external RGB
  LEDs and CO₂; retain MQTT, dashboard and OTA.
- [x] Configure Arduino CLI sketch and local OLED library; code targets the
  ESP32-C3 SuperMini FQBN. The exact physical board remains unconfirmed.
- [x] Run all nine current host tests with `g++ -std=c++11 -Wall -Wextra
  -Werror` on 17 December 2026: activity-to-demand, activity timing, OLED,
  Shelly response and scheduling, temperature control and validity, and Wi-Fi
  power retry and reboot backoff. Changed firmware files also compiled
  individually using the existing ESP32 compile database; full linking remains open.
- [ ] Compile the current firmware and record actual results. The earlier build
  exposed missing CO₂ constants and does not validate the current code.
- [ ] Record the board revision, actual FQBN, supply, safe GPIO map and actual
  sensor modules. Investigate the existing GPIO10/serial concerns in `PROBLEMS.md`.

## 1. SHT40 and OLED — done

- [x] User reports phase 1 done (17 December 2026): disconnecting the sensor
  displays an error, and readings recover after reconnecting it.

- [x] User reports SHT40 works (17 December 2026).
- [x] Implement OLED text formatting for a single centered temperature/humidity
  line, with a smaller-font fallback and error/waiting indication in code.
- [ ] Confirm the current image was compiled and uploaded; verify rotation,
  visible text/offset, power-cycle and restart on the physical board.
- [x] Track valid temperature and last-success time; invalidate failed or stale
  data, show failure and stale states, and retry a sensor absent at startup in code.
- [x] User verified sensor disconnect and recovery.
- [ ] Record separate stale-data test details if available; current sampling is
  2 s, compared with a previously proposed 5 s cadence.
- [ ] Verify I²C sharing and thermal bias against a suitable reference. The user
  has confirmed sensor disconnect/recovery; that is not calibration.
- [ ] Make sampling and display responsive during Wi-Fi/NTP outages. Current
  startup waits for Wi-Fi and NTP before the sampling loop.

## 2. Wi-Fi and local diagnostics — done

- [x] User reports phase 2 done (17 December 2026) and confirms the new DHCP
  reservation works. The local OTA target is now `10.11.12.115`. The synchronous
  startup and MQTT paths described below remain present in the current code.

- [x] Implement 60 s background reconnect attempts and persisted reboot delays
  of 1, 2, 4 and 8 hours; cap at 8 hours and reset after five stable minutes.
  Defer recovery reboots during OTA and suppress them if recovery state cannot
  be safely loaded or saved. The timing policy has host-test coverage.
- [ ] Build and bench-test actual connection, DHCP, reconnects, NVS failure,
  power cycles, stable-connection reset, timer wrap and OTA behavior. Use
  accelerated test timings only in a clearly isolated test build; do not change
  operational settings without agreement.
- [ ] Bound startup/reconnect/MQTT work so network services cannot delay local
  sensing or future control. Wi-Fi connectivity is not Shelly health.
- [ ] Verify MQTT, dashboard and OTA still work after recent sensor/LED removal;
  validate the generic motion keys against the shared dashboard and subscribers.

## 3. HC-SR501 and LD1030 — GPIO3 verified

- [x] User reports PIR on GPIO3 verified and working (17 December 2026).

- [x] Configure the PIR on GPIO3 (user reports it works) and report raw level/edge handling and motion
  aggregation immediately after initialization, with no software warm-up delay.
- [x] Rename KarmaPT motion channels to `pir` and `radar`; update the shared
  dashboard to accept both the generic keys and older devices' legacy keys.
- [ ] Update MQTT subscribers for the new topics and verify the rollout; existing
  historical data is not renamed or merged.
- [ ] Record any further GPIO3 reset/programming details if needed;
  verify GPIO0, logic levels, supply, polarity, startup behavior and actual
  board pin restrictions with power disconnected before wiring. Test actual
  PIR/radar startup, continuous active levels, false triggers and coverage.
- [x] Implement active/idle heating states with a 30-minute motion hold,
  held-high renewal, short-pulse capture, and active fallback when neither
  sensor is configured. Host tests cover the activity logic; interrupt capture
  still requires hardware verification.
- [ ] Verify actual sensor coverage, false triggers and unplugged/stuck behavior;
  configuration alone does not establish sensor health.

## 4. Safe thermostat domain — done

- [x] User reports phase 4 done (17 December 2026); the outdoor probe is deferred.

- [x] Implement and host-test active (25.0/24.5 °C) and idle (22.0/21.5 °C)
  inhibit/permit hysteresis. Invalid readings produce an unavailable decision; recovery in the
  dead band defaults to permit. The desired decision is shown in `/data`.
  The Shelly client sends this decision; the user reports the setup works,
  without specifying which integration cases were tested.

- [x] Host-test sample validity, age, hysteresis, active/idle timing and the
  current conservative startup and invalid-reading behavior.
- [ ] Decide whether additional switching intervals or thermostat mode priorities
  are needed and verify the actual sensor, timeout and restart behavior.
- [ ] Validate the selected active/idle setpoints and 30-minute hold in use;
  decide separately whether frost behavior, manual controls or persistence are needed.
- [ ] Later: add outdoor DS18B20 only after selecting the probe, pin and cable protection;
  verify CRC, fault handling and installed cable behavior independently.

## 5. Shelly integration — done

- [x] User reports phase 5 done and all OK (17 December 2026).

- [x] Record Shelly address and no-authentication access from the user; the
  backup identifies script 1 and documents AUTO/BOOST/NIGHT priority.
- [ ] Verify installed relay polarity, OFF inhibition and watchdog behavior.
- [x] Implement the local client with separate desired, acknowledged and
  reported relay states, HTTP timeouts, 40-second refresh, fault retries and
  fresh-sample recovery. Host tests cover scheduling and response parsing.
  The user reports the setup works; specific network fault cases remain open.
- [ ] Test actual network timeout and fault cases. With explicit
  approval, test the unloaded physical relay, watchdog expiry, power restoration
  and fallback. Never assume Wi-Fi association proves command success.

## 6. Display, configuration and commissioning — done

- [x] User reports phase 6 done (17 December 2026). Manual temperature
  adjustment using an encoder remains the next requested feature.

- [ ] Add any further target/mode or connectivity indication as selected.
  Relay-state verification is not required for control.
- [ ] Complete enclosure, thermal and coverage checks; run fault injection and
  the specified soak tests.
- [ ] With explicit approval and appropriate supervision, verify the manufacturer's
  heater interface and independent safety/freeze protection, then commission.
  Keep relay ON/native-regulation fallback distinct from burner operation.
