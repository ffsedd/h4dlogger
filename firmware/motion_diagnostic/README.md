# ESP32-C3 motion and GPIO diagnostic

A standalone, serial-only sketch for the ESP32-C3 Super Mini. It **replaces the running logger firmware** until the logger is flashed again. This sketch has no Wi-Fi or OTA: restoring the logger requires a working USB connection. Resolve any USB enumeration issue before flashing it.

## Wiring and scope

Power off before changing wires. Disconnect other peripherals from GPIO 0–10, except the motion sensor under test. This sketch configures GPIO 0–10 as inputs: GPIO 5 (the default motion pin) has no internal pull; the other pins use internal pulldowns. Edit `MOTION_PIN` at the top of the sketch if required. GPIO 2, 8, and 9 are boot strapping pins, so attached hardware can affect boot. GPIO 11–21 are deliberately not reconfigured because they may be used by flash, USB, UART, or unavailable on the board.

Connect the AM312 output to GPIO 5 and share ground. Confirm the sensor output is within the ESP32's 3.3 V GPIO range. Do not connect a 5 V signal directly to a GPIO.

## Build, upload and monitor

```bash
make ls
make compile
make upload PORT=/dev/ttyACM0
make monitor-table PORT=/dev/ttyACM0
```

Replace `/dev/ttyACM0` with the port reported by `make ls`. `make flash PORT=/dev/ttyACM0` compiles, uploads, and opens the monitor in one command. `make monitor-table` requires `jq` and prints one row per snapshot, with a header every 20 rows. Each GPIO column is `level/interrupts/sampled_high`; `!` means its interrupt is paused. Use `make monitor` for the raw JSON snapshots. To restore the logger, use its USB upload command, for example `make upload ID=bedroom` from `firmware/indooraq`.

## Reading the data

Each pin object has:

- `level`: instantaneous digital input, 0 or 1.
- `interrupts`: CHANGE interrupt callbacks since boot, up to 10,000.
- `sampled_high`: callbacks where the ISR read a high level. Rapid noise can make it differ from the number of actual rising edges.
- `paused`: true when the interrupt reached 10,000 callbacks and was detached to limit a storm. Reset the board to re-enable it. Levels are still sampled.

Snapshots are not a waveform and can miss short pulses; use the interrupt counts to detect activity between snapshots. Floating or noisy wires can generate many interrupts. The counter totals reset on reboot and when the firmware is replaced.
