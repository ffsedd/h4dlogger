ARDUINO     ?= arduino-cli
BOARD       ?= esp32:esp32:nologo_esp32c3_super_mini
SKETCH      ?= esp32c3supermini_oled.ino
PORT        ?= /dev/ttyACM0
BAUDRATE    ?= 115200
UPLOADSPEED ?= 460800
BUILD_DIR   ?= $(CURDIR)/build
V           ?= 0
VERBOSE     := $(if $(filter 1,$(V)),--verbose)

export PATH := $(HOME)/.local/bin:$(PATH)
.DEFAULT_GOAL := help

.PHONY: compile upload flash monitor ls help

compile:
	$(ARDUINO) compile $(VERBOSE) --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" "$(SKETCH)"

upload: compile
	$(ARDUINO) upload $(VERBOSE) --fqbn "$(BOARD)" --port "$(PORT)" \
		--input-dir "$(BUILD_DIR)" --upload-property "upload.speed=$(UPLOADSPEED)" "$(SKETCH)"

flash: upload
	$(MAKE) monitor

monitor:
	$(ARDUINO) monitor --port "$(PORT)" --config "baudrate=$(BAUDRATE)"

ls:
	$(ARDUINO) board list

help:
	@echo 'make compile            Compile the display test'
	@echo 'make upload             Compile and upload over USB'
	@echo 'make flash              Upload and open the serial monitor'
	@echo 'make monitor            Open the serial monitor'
	@echo 'make ls                 List connected boards'
	@echo 'Overrides: PORT=/dev/ttyACM1 BAUDRATE=115200 UPLOADSPEED=460800 V=1'
