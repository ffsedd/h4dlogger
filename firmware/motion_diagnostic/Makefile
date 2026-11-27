ARDUINO     ?= arduino-cli
BOARD       ?= esp32:esp32:nologo_esp32c3_super_mini
SKETCH      ?= motion_diagnostic.ino
BUILD_DIR   ?= build
PORT        ?= /dev/ttyACM0
BAUDRATE    ?= 115200
UPLOADSPEED ?= 460800

export PATH := $(HOME)/.local/bin:$(PATH)
SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c

.DEFAULT_GOAL := help
.PHONY: compile upload flash monitor monitor-table ls help

compile:
	$(ARDUINO) compile --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" "$(SKETCH)"

upload: compile
	$(ARDUINO) upload --fqbn "$(BOARD)" --input-dir "$(BUILD_DIR)" \
		--port "$(PORT)" --upload-property "upload.speed=$(UPLOADSPEED)" "$(SKETCH)"

flash: upload
	$(MAKE) --no-print-directory monitor

monitor:
	$(ARDUINO) monitor --port "$(PORT)" --config "baudrate=$(BAUDRATE)"

monitor-table:
	@command -v jq >/dev/null || { echo "Error: jq is required for monitor-table." >&2; exit 1; }
	@$(ARDUINO) monitor --port "$(PORT)" --config "baudrate=$(BAUDRATE)" | \
		jq -Rrn --unbuffered 'foreach inputs as $$line ({n: 0, output: []}; (try ($$line | fromjson) catch null) as $$d | if ($$d | type) == "object" and ($$d.pins | type) == "array" then .n += 1 | .output = ((if ((.n - 1) % 20) == 0 then [["up_ms"] + ($$d.pins | map("GPIO\(.pin)")) | @tsv] else [] end) + [[($$d.uptime_ms | tostring)] + ($$d.pins | map("\(.level)/\(.interrupts)/\(.sampled_high)\(if .paused then "!" else "" end)")) | @tsv]) else .output = [$$line] end; .output[])'

ls:
	$(ARDUINO) board list

help:
	@echo "make compile   Compile the diagnostic"
	@echo "make upload    Compile and upload over USB"
	@echo "make flash     Compile, upload, and start the serial monitor"
	@echo "make monitor   Start the serial monitor"
	@echo "make monitor-table  Show serial snapshots as a table (requires jq)"
	@echo "make ls        List connected boards"
	@echo "Override PORT, BOARD, BAUDRATE, UPLOADSPEED, or BUILD_DIR as needed."
