# Shared ESP32 build tools

Extract into a staging directory. Run `bash test.sh` there to exercise both sample projects with a temporary fake CLI. Two validation failures are expected before PASS.

## Install

1. Place arduino-tools beside the existing indooraq sketch folder. Back up the existing Makefile and replace it with indooraq/Makefile. Keep the existing sketch, devices.conf, sibling libraries and dashboard sync script. Adjust the include path if needed.
2. Use GNU Make, Bash, flock (util-linux), curl and Python 3 on Linux. Run make setup inside the sketch folder if needed. This downloads and runs the Arduino CLI installer if absent and installs the ESP32 core and libraries.
3. Run make devices and make compile ID=bedroom with an actual profile name. The example uses documentation addresses. Use IP_<id> := address with letters, digits, underscore or hyphen in each ID. Treat devices.conf as trusted Make code.
4. Run make for the confirmation menu. Direct make upload, flash and ota commands deploy immediately with ID supplied. Run make help for all targets. Router sync remains specific to IndoorAQ.

## Other projects

Copy KarmaPT/Makefile.example to the project as Makefile and adjust board, sketch, dependencies and devices.conf. The example assumes a C3 Super Mini and U8g2 only. Firmware is not bundled. Include build_config.h to consume DEVICE_ID.

Ignore build/, build_config.h, build_config.h.* and .arduino.lock in each project. Reserve those paths for generated files. The lock protects header generation and compilation across processes. Avoid simultaneous deployments or cleanup while uploading. The OTA recipe assumes the installed ESP32 core provides tools/espota.py and the firmware already supports OTA.
