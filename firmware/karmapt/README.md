# PINOUT


# ESP32-C3 SuperMini — Pin Overview

## LEFT (usb up)
| GPIO5 | GPIO, ADC1_CH5, PWM | Default SPI MISO / SPI SS |
| GPIO6 | GPIO, PWM | Default SPI MOSI |
| GPIO7 | GPIO, PWM | Default SPI SS |
| GPIO8 | GPIO, PWM | Onboard LED (active LOW), **Strapping pin**, I2C SDA |
| GPIO9 | GPIO, PWM | BOOT button, **Strapping pin**, I2C SCL |
| GPIO10 | GPIO, PWM | Default SPI SCK |
| GPIO20 | GPIO, PWM | Default UART RX |
| GPIO21 | GPIO, PWM | Default UART TX |

## RIGHT (usb up)
| 5V | 5V input/output | Connected to USB-C 5V rail |
| GND | Ground | Common ground |
| 3V3 | 3.3V input/output | From onboard regulator or external regulated 3.3V supply |
| GPIO4 | GPIO, ADC1_CH4, PWM | Default SPI SCK |
| GPIO3 | GPIO, ADC1_CH3, PWM | Analog capable |
| GPIO2 | GPIO, ADC1_CH2, PWM | **Strapping pin (boot mode)** — avoid |
| GPIO1 | GPIO, ADC1_CH1, PWM | Analog capable |
| GPIO0 | GPIO, ADC1_CH0, PWM | Analog capable |

---

## Strapping Pins

| Pin | Role | Recommendation |
|-----|------|---------------|
| GPIO2 | Boot mode selection | Avoid general use |
| GPIO8 | Onboard LED (active LOW) + boot strap | Use carefully |
| GPIO9 | BOOT button + boot strap | Avoid |

Strapping pins change state during reset and bootloader entry.

---

## PWM
All general-purpose GPIO pins support PWM output.

---

## Default Peripheral Mapping (Arduino Core)

### UART
| Signal | GPIO |
|--------|-----|
| RX | GPIO20 |
| TX | GPIO21 |

### SPI
| Signal | GPIO |
|--------|-----|
| MISO | GPIO6 |
| MOSI | GPIO7 |
| SCK | GPIO10 |
| SS | GPIO5 |

### I2C
| Signal | GPIO |
|--------|-----|
| SDA | GPIO8 |
| SCL | GPIO9 |

---

## Notes

- ESP32-C3 supports flexible pin multiplexing; interfaces can be remapped.
- Avoid strapping pins for critical peripherals when possible.
- Onboard LED is inverted logic (**LOW = ON**).
  It stays on through setup, then flashes once briefly every 10 seconds when healthy.
  Errors repeat every 2 seconds, with 150 ms on and 150 ms off per flash.
  In priority order, **3 flashes** mean Wi-Fi disconnected, **2** mean MQTT
  disconnected, and **4** mean a sensor initialization failure or other reported error.

## Radar motion sensor

The selected radar is the HLK-LD1030. The current firmware configures GPIO0 and
sets `RADAR_PRESENT` true for all profiles; this is configuration, not proof of
a connected or healthy sensor. Verify the board, module pinout, supply, output
voltage and polarity before wiring. With power off, connect its supply and common
ground as required by the verified module. Allow for stabilization and test the
installed unit's idle level and timing. Its output represents motion/micro-motion,
not guaranteed stationary presence.

For troubleshooting, `DEBUG` in `config.h` enables serial output at 115200 baud
once per second for each configured motion sensor. Each line shows the live GPIO
level (`0` or `1`) and the interrupt-captured `motion` state. Set `DEBUG` to
`0` and rebuild to disable these diagnostic lines. The two values are sampled at
slightly different times, so a transition can briefly make them differ.

The interrupt handler captures the latest edge, so multiple edges between
loop iterations may be lost; the motion fraction is an approximation. The
`radar_motion` and `gpio.radar_input` JSON fields and the MQTT topic
`<DEVICE_ID>/radar/motion_fraction` describe the radar channel. These replace
the old `ld1020` identifiers for KarmaPT; existing subscribers need updating.
Record the actual sensor model and installation date when interpreting historical readings.


## OLED and SHT40

The rotated OLED and SHT40 share I²C: SDA GPIO5, SCL GPIO6, with the
SHT40 connected to 3.3 V and GND. Verify the breakout's pin labels, voltage and
pull-ups with power disconnected. This changes the scaffold's old SDA GPIO7.
The OLED is expected at 0x3C and SHT40 at 0x44; check the boot scan.

The OLED displays rounded measured and preset temperatures side by side.
Invalid humidity is excluded from humidity readings and does not hide a valid
temperature on the OLED.
Heater decisions and the OLED use the same exponential moving average with a
10-second time constant. The first valid sample after startup or a fault
seeds the filter directly. Validity checks use the raw measurement.
The OLED displays `SHT40 / error` on a failed, invalid or stale reading and `waiting`
before the first sample. Temperature is valid only after a successful read in
the existing -40 to 125 °C range and for at most 30 seconds; a failed read
invalidates it immediately. Invalid or stale readings clear the stored sensor
values, smoothing history and pending temperature/humidity aggregates; sensor
MQTT aggregates are suppressed while invalid. Missing sensors are retried on
each sample. The `/data` JSON reports `temp_valid` and `temp_age_ms`, and temperature/humidity
fields become null when temperature is invalid. The OLED itself must be detected
at boot. Sampling starts after the existing network startup completes.
The rotated panel offsets are based on the display test and need bench verification.
The build uses the local `firmware/libraries/SuperMiniOled` library and U8g2.

## HC-SR501 PIR

The user reports that the HC-SR501 works on GPIO3. Verify normal startup, reset
and programming with the PIR attached, and check its logic levels on the board. With power off, connect its supply and common ground as
required by the module, and measure its output to confirm ESP32-compatible logic
before connecting the signal. Start with retrigger mode H and minimum hold time.
The firmware reports motion immediately after initialization without a software
warm-up delay. `pir_ready` indicates that the input is configured, not health;
`pir_*` JSON fields and the `pir/motion_fraction` MQTT topic describe the PIR.
These replace the old `am312` identifiers for KarmaPT. The sensor may report
transient motion at startup. `PIR_PRESENT` is configuration, not proof a sensor is
connected; a floating or disconnected input is not diagnosed. Test output polarity,
startup behavior and sustained high levels on the installed module. Motion from
either configured sensor selects active heating for the configured interval
(currently 20 minutes); after inactivity the firmware selects idle. Active inhibits at 25.0 °C and permits at 24.5 °C;
idle inhibits at 22.0 °C and permits at 21.5 °C. `/data` reports the selected
state as `heating_activity`. If neither sensor is configured, it remains active.

## Predictive heating

The controller projects the filtered temperature five minutes ahead using
the smoothed slope in °C/min. It limits the correction to ±0.15 °C.
Either the measured or projected temperature can trigger a switch. Missing
trend data leaves the normal 0.5 °C hysteresis in effect.

With a 25 °C preset, warming can trigger inhibition as early as 24.85 °C.
Cooling can restore permission as early as 24.65 °C. At 25 °C and above the
controller always inhibits, and at 24.5 °C and below it always permits.
The OLED continues to show measured temperature. The horizon and correction
limit are initial estimates pending comparison with recorded heating cycles.

## Heating history over MQTT

The logger publishes on demand changes, including between sensor samples.
At each sample (normally every two seconds), it also sends a snapshot if
any heating state changed or 60 seconds have elapsed since the last send.
Temperature and slope changes alone do not trigger extra messages. Topics use
`<device>/heating/<metric>` and the existing `timestamp,value` format.
The timestamp marks the observation. Sensor aggregates still use their
window midpoint.

| Metric | Meaning |
|---|---|
| `temp` | Latest valid raw SHT40 temperature in °C |
| `temp_smooth` | Filtered temperature in °C used for heater demand and the OLED |
| `slope` | Smoothed temperature trend in °C/min, available after three valid samples. Also exposed as `heating_slope` on `/data` |
| `preset` | Inhibit threshold in °C for the current activity mode |
| `active` | 1 for active, 0 for idle |
| `inhibit` | Local decision, 1 for inhibit and 0 for permit. Omitted if unavailable |
| `relay` | Last reported Shelly output, 1 on or 0 off. Omitted when unknown |
| `available` | 1 when the temperature decision is valid and the last healthy Shelly reply acknowledged that demand, otherwise 0 |

An acknowledged request does not guarantee relay position or actual burner
operation. Relay data comes from the existing Shelly task and can lag a
change. Treat missing fields as unknown. Disconnected periods are not
backfilled. A partial publish triggers another snapshot on the next sample.

## Rotary encoder

Connect encoder A to GPIO4, B to GPIO7 and its push button to GPIO10, with the
other contacts to ground. The firmware enables internal pull-ups. Press the
button to select active or idle. The OLED marks idle with `I`. Each encoder
step changes the selected preset by 1 °C at any speed, within the 5–35 °C limits. The
nominal permit threshold remains 0.5 °C lower. The OLED previews each change
immediately. Heating control and telemetry use the previous presets until one
second after the last adjustment. Web edits still apply immediately after a
successful save. The OLED returns to the reading after
five seconds; sensor errors take priority. Changes are saved after five seconds
without an adjustment, and save failures are logged and retried. GPIO10 and the
encoder still need hardware verification on this board.

## Inhibit indicator

GPIO1 is low when KarmaPT requests heating inhibition and high when it permits
heating or the temperature decision is unavailable. For an external LED, connect
it and a suitable series resistor between 3.3 V and GPIO1. The LED indicates
the local request; it does not confirm the Shelly relay state.

## Wi-Fi recovery

While disconnected, the firmware continues trying to reconnect once per minute.
If it remains offline, recovery reboots occur after 1, 2, 4 and then 8 hours
offline per boot. The stage is stored in ESP32 nonvolatile storage before
each reboot and resets after five minutes continuously connected; transient
connections do not reset it. Reboots are deferred during OTA. If the recovery
state cannot be stored, reconnect attempts continue but recovery reboots are
suppressed to avoid a fast restart loop.

A Wi-Fi connection and IP address do not verify that the Shelly is reachable
or that a heater command succeeded. The firmware checks the script status and
acknowledgement; `/data` reports desired and accepted demands separately from
the reported relay state. The independent watchdog/fallback and full outage
and recovery behavior still require end-to-end testing.

## Wi-Fi temperature presets

The device dashboard includes controls for the active and idle temperature limits.
Both accept 5–35 °C in 1 °C steps. Changes are saved before they take effect.
Previously saved fractional presets are rounded to the nearest whole degree on
load, with half degrees rounded up. The stored format is unchanged.
The existing `/data` endpoint reports the current limits. `GET /presets` returns
`{"active":25.0,"idle":22.0}` (values reflect the device settings);
`POST /presets` accepts form-encoded `active` and `idle` values together, for
example `active=24&idle=20`. Invalid input returns HTTP 400, and a storage
failure returns HTTP 500 without changing the running settings. The endpoint
has no authentication.

## OLED errors

The normal screen shows temperatures. During a Wi-Fi, MQTT, or other reported
error it alternates three seconds of temperatures with one second of `WIFI`,
`MQTT`, or `ERROR` respectively. Wi-Fi takes priority over MQTT, then other
errors. An invalid or unavailable SHT40 temperature instead shows `SHT40 error`
continuously; the temporary encoder settings screen also takes priority over
the network error messages.
