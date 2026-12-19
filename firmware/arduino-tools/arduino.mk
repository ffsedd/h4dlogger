SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
.DEFAULT_GOAL := interactive
.NOTPARALLEL:
TOOLS := $(dir $(lastword $(MAKEFILE_LIST)))scripts
export PATH := $(HOME)/.local/bin:$(PATH)
ARDUINO ?= arduino-cli
CORE ?= esp32:esp32
PORT ?= /dev/ttyACM0
BAUDRATE ?= 115200
UPLOADSPEED ?= 460800
VERBOSE := $(if $(filter 1,$(V)),--verbose)
DEVICES_FILE ?= devices.conf
-include $(DEVICES_FILE)
DEVICES := $(sort $(patsubst IP_%,%,$(filter IP_%,$(.VARIABLES))))
export ID BOARD PORT ARDUINO CORE
override IP := $(IP_$(ID))

# Start at the device preference, then alternate nearby lower and higher limits.
tx_order_5   := 5 7 8.5 11 13 15
tx_order_7   := 7 5 8.5 11 13 15
tx_order_8.5 := 8.5 7 11 5 13 15
tx_order_11  := 11 8.5 13 7 15 5
tx_order_13  := 13 11 15 8.5 7 5
tx_order_15  := 15 13 11 8.5 7 5
tx_preference := $(or $(strip $(TX_$(ID))),8.5)
tx_order := $(tx_order_$(tx_preference))

BUILD_DIR := $(CURDIR)/build/$(ID)
FLAGS = --fqbn "$(BOARD)" $(if $(LIB_DIR),--libraries "$(LIB_DIR)") --build-path "$(BUILD_DIR)"

.PHONY: setup interactive check-cli check-profiles check-device devices config compile \
        upload flash ota monitor ls info clean help

setup: ## Install CLI, ESP32 core and libraries
	@bash "$(TOOLS)/setup.sh" $(LIBRARIES)

check-cli:
	@command -v "$(ARDUINO)" >/dev/null || { echo "Run make setup" >&2; exit 1; }

check-profiles:
	@[[ -f "$(DEVICES_FILE)" && -n "$(DEVICES)" ]] || { echo "Define IP_<id> in $(DEVICES_FILE)" >&2; exit 1; }

check-device: check-profiles
	@[[ $${ID:-} =~ ^[a-zA-Z0-9_-]+$$ && -n "$(strip $(IP))" ]] || \
	    { echo "Choose ID from $(DEVICES)" >&2; exit 1; }

interactive: check-cli check-profiles ## Select and confirm deployment
	@bash "$(TOOLS)/deploy.sh" "$(MAKE)" $(foreach d,$(DEVICES),"$(d) [$(IP_$(d))]")

devices: check-profiles ## List device addresses
	@$(foreach d,$(DEVICES),printf '%-16s %s\n' "$(d)" "$(IP_$(d))";)

# Serialize header selection and compilation across separate make processes.
config compile: check-device ## Generate build_config.h or compile firmware
	$(if $(tx_order),,$(error TX_$(ID) must be 5, 7, 8.5, 11, 13 or 15 dBm))
	@exec 9>.arduino.lock; flock 9; \
	tmp=$$(mktemp build_config.h.XXXXXX); trap 'rm -f "$$tmp"' EXIT; \
	printf '#pragma once\n#define DEVICE_ID "%s"\n' "$$ID" > "$$tmp"; \
	printf '#define WIFI_TX_LIMITS %s\n' '$(foreach dbm,$(tx_order),WIFI_POWER_$(subst .,_,$(dbm))dBm,)' >> "$$tmp"; \
	if ! cmp -s "$$tmp" build_config.h; then mv "$$tmp" build_config.h; fi; \
	if [[ "$@" == compile ]]; then \
	    mkdir -p "$(BUILD_DIR)"; \
	    "$(ARDUINO)" compile $(VERBOSE) $(FLAGS) "$(SKETCH)"; \
	fi
compile: check-cli

upload: compile ## Upload via USB
	@"$(ARDUINO)" upload $(VERBOSE) --fqbn "$(BOARD)" --port "$(PORT)" \
	    --input-dir "$(BUILD_DIR)" --upload-property "upload.speed=$(UPLOADSPEED)" "$(SKETCH)"

flash: upload ## Upload via USB and monitor
	@$(MAKE) --no-print-directory monitor

ota: compile ## Upload via Wi-Fi
	@platform=$$("$(ARDUINO)" compile $(FLAGS) --show-properties=expanded "$(SKETCH)" | \
	    sed -n 's/^runtime\.platform\.path=//p'); \
	tool="$$platform/tools/espota.py"; \
	[[ -n "$$platform" && -f "$$tool" ]] || { echo "Missing espota.py" >&2; exit 1; }; \
	python3 "$$tool" -r -i "$(IP)" -f "$(BUILD_DIR)/$(notdir $(SKETCH)).bin"

monitor: check-cli ## Open serial monitor
	@"$(ARDUINO)" monitor --port "$(PORT)" --config "baudrate=$(BAUDRATE)"

ls: check-cli ## List boards
	@"$(ARDUINO)" board list

info: check-cli ## Show environment and project settings
	@"$(ARDUINO)" version
	@"$(ARDUINO)" core list
	@"$(ARDUINO)" lib list
	@"$(ARDUINO)" board list
	@printf '%s\n' "$(BOARD)" "$(SKETCH)" "$(PORT) @ $(BAUDRATE)" "Upload $(UPLOADSPEED)" "$(CURDIR)/build"
	@if [[ -n "$(DEVICES)" ]]; then $(MAKE) --no-print-directory devices; fi

clean: ## Remove generated files
	@flock .arduino.lock rm -rf -- ./build ./build_config.h

help: ## Show targets
	@awk -F ':.*## ' '/^[a-z -]+:.*## / {printf "  %-18s %s\n", $$1, $$2}' $(filter-out $(DEVICES_FILE),$(MAKEFILE_LIST))
	@echo "Options: ID=bedroom PORT=/dev/ttyACM1 BAUDRATE=115200 UPLOADSPEED=460800 V=1"
