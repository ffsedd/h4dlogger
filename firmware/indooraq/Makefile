# ------------------------------------------------------------------
# Configuration
# ------------------------------------------------------------------

BIN_DIR      := $(HOME)/.local/bin
ARDUINO      ?= arduino-cli

export PATH := $(BIN_DIR):$(PATH)

BOARD        ?= esp32:esp32:nologo_esp32c3_super_mini
SKETCH       ?= indooraq.ino

PORT         ?= /dev/ttyACM0
BAUDRATE     ?= 115200
UPLOADSPEED  ?= 460800

CONFIG_FILE  := build_config.h
BUILD_ROOT   := $(CURDIR)/build

V            ?= 0
VERBOSE      := $(if $(filter 1,$(V)),--verbose)

# ------------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------------

INSTALL_URL := https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh
ESP32_URL   := https://espressif.github.io/arduino-esp32/package_esp32_index.json

CORE := esp32:esp32

# Optional version pinning:
# CORE := esp32:esp32@3.3.0
#
# Declare external libraries required by the sketch:
# LIBRARIES := "ArduinoJson" "Adafruit Unified Sensor"
LIBRARIES := \
	"ArduinoJson" \
	"PubSubClient" \
	"Adafruit SHT4x Library" \
	"Adafruit BMP280 Library" \
	"Adafruit TSL2591 Library" \
	"SparkFun SCD4x Arduino Library"
# ------------------------------------------------------------------
# Device profiles
# ------------------------------------------------------------------

DEVICES_FILE := devices.conf
include $(DEVICES_FILE)
ROUTER ?= root@10.11.12.1

DEVICES := $(sort $(patsubst IP_%,%,$(filter IP_%,$(.VARIABLES))))

ID ?=
override IP := $(IP_$(ID))

BUILD_DIR := $(BUILD_ROOT)/$(ID)

# ------------------------------------------------------------------
# Make settings
# ------------------------------------------------------------------

SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c

.DEFAULT_GOAL := interactive

.NOTPARALLEL:

.PHONY: interactive setup check-cli check-device config compile \
        upload flash monitor ota devices sync-devices ls info clean help FORCE

# ------------------------------------------------------------------
# Environment setup
# ------------------------------------------------------------------

setup:
	@echo "Setting up Arduino development environment..."
	@mkdir -p "$(BIN_DIR)"
	@if ! command -v "$(ARDUINO)" >/dev/null 2>&1; then \
		echo "Installing Arduino CLI..."; \
		installer=$$(mktemp); \
		trap 'rm -f "$$installer"' EXIT; \
		curl -fsSL --retry 3 "$(INSTALL_URL)" -o "$$installer"; \
		BINDIR="$(BIN_DIR)" sh "$$installer"; \
	else \
		echo "Arduino CLI already installed."; \
	fi
	@$(ARDUINO) version
	@echo
	@echo "Configuring ESP32 package repository..."
	@cfg="$$($(ARDUINO) config dump)"; \
	if [[ "$$cfg" != *"$(ESP32_URL)"* ]]; then \
		$(ARDUINO) config add board_manager.additional_urls "$(ESP32_URL)"; \
	fi
	@echo
	@echo "Updating board package index..."
	@$(ARDUINO) core update-index
	@echo
	@echo "Installing ESP32 core..."
	@$(ARDUINO) core install "$(CORE)"
	@echo
	@echo "Updating library index..."
	@$(ARDUINO) lib update-index
	@libs=( $(LIBRARIES) ); \
	if (( $${#libs[@]} > 0 )); then \
		echo "Installing project libraries..."; \
		$(ARDUINO) lib install "$${libs[@]}"; \
	else \
		echo "No external libraries declared."; \
	fi
	@echo
	@echo "Verifying board configuration..."
	@$(ARDUINO) board details --fqbn "$(BOARD)" >/dev/null
	@echo
	@echo "Setup completed successfully."
	@$(ARDUINO) core list

# ------------------------------------------------------------------
# Environment validation
# ------------------------------------------------------------------

check-cli:
	@if ! command -v "$(ARDUINO)" >/dev/null 2>&1; then \
		echo "ERROR: Arduino CLI not installed."; \
		echo "Run: make setup"; \
		exit 1; \
	fi

check-device:
	@if [[ -z "$(ID)" ]]; then \
		echo "ERROR: Device ID required."; \
		echo "Available devices: $(DEVICES)"; \
		exit 1; \
	fi
	@if [[ -z "$(filter $(ID),$(DEVICES))" || -z "$(IP)" ]]; then \
		echo "ERROR: Unknown device: $(ID)"; \
		echo "Available devices: $(DEVICES)"; \
		exit 1; \
	fi

# ------------------------------------------------------------------
# Interactive deployment
# ------------------------------------------------------------------

interactive: check-cli
	@echo; \
	echo "Arduino firmware management"; \
	echo; \
	echo "Select device:"; \
	PS3="Device: "; \
	options=( $(foreach dev,$(DEVICES),"$(dev) [$(IP_$(dev))]") Cancel ); \
	select option in "$${options[@]}"; do \
		case "$$option" in \
			Cancel) exit 0 ;; \
			"") echo "Invalid selection." ;; \
			*) id="$${option%% *}"; break ;; \
		esac; \
	done; \
	[[ -n "$${id:-}" ]] || exit 0; \
	\
	echo; \
	echo "Select operation:"; \
	PS3="Operation: "; \
	select method in ota flash upload compile Cancel; do \
		case "$$method" in \
			Cancel) exit 0 ;; \
			"") echo "Invalid selection." ;; \
			*) break ;; \
		esac; \
	done; \
	[[ -n "$${method:-}" ]] || exit 0; \
	\
	ip=""; \
	$(foreach dev,$(DEVICES), \
		if [[ "$$id" == "$(dev)" ]]; then ip="$(IP_$(dev))"; fi;) \
	\
	echo; \
	echo "Deployment configuration:"; \
	printf '  %-10s %s\n' "Device:" "$$id"; \
	printf '  %-10s %s\n' "IP:" "$$ip"; \
	printf '  %-10s %s\n' "Operation:" "$$method"; \
	printf '  %-10s %s\n' "Board:" "$(BOARD)"; \
	if [[ "$$method" == upload || "$$method" == flash ]]; then \
		printf '  %-10s %s\n' "Port:" "$(PORT)"; \
	fi; \
	echo; \
	if ! read -r -p "Proceed? [y/N]: " answer; then \
		exit 0; \
	fi; \
	if [[ "$$answer" != [yY] ]]; then \
		echo "Cancelled."; \
		exit 0; \
	fi; \
	echo; \
	$(MAKE) --no-print-directory "$$method" ID="$$id"

# ------------------------------------------------------------------
# Device profiles
# ------------------------------------------------------------------

devices:
	@printf '%-16s %s\n' "DEVICE" "IP ADDRESS"
	@printf '%-16s %s\n' "----------------" "---------------"
	@$(foreach dev,$(DEVICES), \
		printf '%-16s %s\n' "$(dev)" "$(IP_$(dev))";)

# Update the router dashboard's runtime copy of the shared device list.
sync-devices:
	@../../mqtt_server/indoor_dashboard/sync-devices.sh "$(DEVICES_FILE)" "$(ROUTER)"

# ------------------------------------------------------------------
# Configuration header
# ------------------------------------------------------------------

config: $(CONFIG_FILE)

$(CONFIG_FILE): FORCE | check-device
	@printf '#pragma once\n#define DEVICE_ID "%s"\n' "$(ID)" > "$@.tmp"
	@if cmp -s "$@.tmp" "$@"; then \
		rm -f "$@.tmp"; \
		echo "Configuration unchanged: ID=$(ID)"; \
	else \
		mv "$@.tmp" "$@"; \
		echo "Configuration updated: ID=$(ID)"; \
	fi

FORCE:

# ------------------------------------------------------------------
# Compilation
# ------------------------------------------------------------------

compile: check-cli config
	@mkdir -p "$(BUILD_DIR)"
	@echo
	@echo "Compiling firmware: ID=$(ID)"
	@$(ARDUINO) compile $(VERBOSE) \
		--fqbn "$(BOARD)" \
		--build-path "$(BUILD_DIR)" \
		"$(SKETCH)"
	@echo "Compilation completed."

# ------------------------------------------------------------------
# Serial upload
# ------------------------------------------------------------------

upload: compile
	@echo
	@echo "Uploading via serial: ID=$(ID), PORT=$(PORT)"
	@$(ARDUINO) upload $(VERBOSE) \
		--fqbn "$(BOARD)" \
		--port "$(PORT)" \
		--input-dir "$(BUILD_DIR)" \
		--upload-property "upload.speed=$(UPLOADSPEED)" \
		"$(SKETCH)"
	@echo "Serial upload completed."

flash: upload
	@$(MAKE) --no-print-directory monitor

# ------------------------------------------------------------------
# OTA upload
# ------------------------------------------------------------------

ota: compile
	@echo
	@echo "Uploading via OTA: ID=$(ID), IP=$(IP)"
	@platform_path="$$($(ARDUINO) compile --fqbn "$(BOARD)" --show-properties=expanded "$(SKETCH)" | sed -n 's/^runtime\.platform\.path=//p')"; \
	ota_tool="$$platform_path/tools/espota.py"; \
	if [[ -z "$$platform_path" || ! -f "$$ota_tool" ]]; then \
		echo "ERROR: ESP32 OTA uploader not found for $(BOARD)." >&2; \
		exit 1; \
	fi; \
	python3 "$$ota_tool" -r -i "$(IP)" -f "$(BUILD_DIR)/$(notdir $(SKETCH)).bin"
	@echo "OTA upload completed."

# ------------------------------------------------------------------
# Serial monitor
# ------------------------------------------------------------------

monitor: check-cli
	@echo
	@echo "Monitoring $(PORT) at $(BAUDRATE) baud..."
	@echo "Press Ctrl+C to exit."
	@$(ARDUINO) monitor \
		--port "$(PORT)" \
		--config "baudrate=$(BAUDRATE)"

# ------------------------------------------------------------------
# Utilities
# ------------------------------------------------------------------

ls: check-cli
	@$(ARDUINO) board list

info: check-cli
	@echo "Arduino CLI:"
	@$(ARDUINO) version
	@echo
	@echo "Installed cores:"
	@$(ARDUINO) core list
	@echo
	@echo "Installed libraries:"
	@$(ARDUINO) lib list
	@echo
	@echo "Connected boards:"
	@$(ARDUINO) board list
	@echo
	@echo "Project configuration:"
	@printf '  %-16s %s\n' "Board:" "$(BOARD)"
	@printf '  %-16s %s\n' "Sketch:" "$(SKETCH)"
	@printf '  %-16s %s\n' "Serial port:" "$(PORT)"
	@printf '  %-16s %s\n' "Baudrate:" "$(BAUDRATE)"
	@printf '  %-16s %s\n' "Upload speed:" "$(UPLOADSPEED)"
	@printf '  %-16s %s\n' "Build root:" "$(BUILD_ROOT)"
	@echo
	@$(MAKE) --no-print-directory devices

clean:
	@echo "Removing generated files..."
	@rm -rf -- "$(BUILD_ROOT)"
	@rm -f -- "$(CONFIG_FILE)" "$(CONFIG_FILE).tmp"
	@echo "Clean completed."

# ------------------------------------------------------------------
# Help
# ------------------------------------------------------------------

help:
	@echo "Arduino firmware management"
	@echo
	@echo "Setup:"
	@echo "  make setup               Install development dependencies"
	@echo
	@echo "Interactive:"
	@echo "  make                     Interactive deployment"
	@echo "  make interactive         Interactive deployment"
	@echo
	@echo "Deployment:"
	@echo "  make compile ID=<id>     Compile firmware"
	@echo "  make upload  ID=<id>     Compile and upload via USB"
	@echo "  make flash   ID=<id>     Upload and monitor"
	@echo "  make ota     ID=<id>     Compile and upload via OTA"
	@echo
	@echo "Utilities:"
	@echo "  make monitor             Open serial monitor"
	@echo "  make devices             List device profiles"
	@echo "  make sync-devices        Sync device IPs to the router dashboard"
	@echo "  make ls                  List connected boards"
	@echo "  make info                Show Arduino environment"
	@echo "  make clean               Remove generated files"
	@echo "  make help                Show this help"
	@echo
	@echo "Available devices: $(DEVICES)"
	@echo
	@echo "Options:"
	@echo "  V=1                      Enable verbose output"
	@echo "  PORT=/dev/ttyACM1         Override serial port"
	@echo "  BAUDRATE=115200           Override monitor baudrate"
	@echo "  UPLOADSPEED=460800        Override upload speed"