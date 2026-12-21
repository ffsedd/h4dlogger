# Shared ESP32 build tools

[IndoorAQ](../indooraq/Makefile) and [KarmaPT](../karmapt/Makefile)
include `arduino.mk`. Run Make from the sketch directory. See the
[firmware setup instructions](../README.md) for first use.

The tools use GNU Make, Bash, flock (util-linux), curl and Python 3 on Linux.
Each sketch supplies its board, sketch name, libraries and `devices.conf`.
Device profiles use `IP_<id>=address`. Treat this file as trusted Make code.
Run `make` for the interactive menu. Router sync is specific to IndoorAQ.

Ignore build/, build_config.h, build_config.h.* and .arduino.lock in each project. Reserve those paths for generated files. The lock protects header generation and compilation across processes. Avoid simultaneous deployments or cleanup while uploading. The OTA recipe assumes the installed ESP32 core provides tools/espota.py and the firmware already supports OTA.

## Per-device Wi-Fi transmit power

Set an optional `TX_<id>` in the sketch's `devices.conf`, for example
`TX_playroom=8.5`. Use 5, 7, 8.5, 11, 13 or 15 dBm. The default is 8.5 dBm.
Keep the assignment shell-compatible for the IndoorAQ dashboard sync.

Run `make config ID=playroom` to inspect the generated `WIFI_TX_LIMITS` in
`build_config.h`. Building a device regenerates its header automatically.
The first limit is the boot preference. Playroom tries 8.5, 7, 11, 5, 13
and 15 dBm in sequence. Reconnects start with the last successful limit.
After a reboot the device starts with its configured preference again.

The five-minute MQTT batch includes `<device>/system/wifi_tx_power` alongside
`wifi_rssi`. It reports the driver's current maximum TX power in dBm, not
the power of an individual transmission. An unavailable limit is omitted
from MQTT and appears as `null` in the live JSON.

Run `bash test.sh` from `firmware/` to exercise both Makefiles with a fake
Arduino CLI and OTA script. The two invalid profile checks intentionally
print errors. The test uses temporary files and no devices or downloads.

Run `bash arduino-tools/test-wifi-power.sh` from `firmware/` to check profile
generation in a temporary directory without compiling or touching hardware.
