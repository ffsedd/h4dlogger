BOARD ?= esp32:esp32:nologo_esp32c3_super_mini
SKETCH ?= indooraq.ino
ROUTER ?= root@10.11.12.1
LIB_DIR ?= $(CURDIR)/../libraries

LIBRARIES := "U8g2" \
	"ArduinoJson" \
	"PubSubClient" \
	"Adafruit SHT4x Library" \
	"Adafruit BMP280 Library" \
	"Adafruit TSL2591 Library" \
	"SparkFun SCD4x Arduino Library"

include ../arduino-tools/arduino.mk

.PHONY: sync-devices
sync-devices: check-profiles ## Sync dashboard IPs
	@../../mqtt_server/indoor_dashboard/sync-devices.sh "$(DEVICES_FILE)" "$(ROUTER)"
