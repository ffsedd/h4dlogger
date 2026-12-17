#!/usr/bin/env bash
set -euo pipefail
BIN_DIR="$HOME/.local/bin"
INSTALL_URL=https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh
ESP32_URL=https://espressif.github.io/arduino-esp32/package_esp32_index.json
echo "Setting up Arduino development environment..."
mkdir -p "$BIN_DIR"
if ! command -v "$ARDUINO" >/dev/null 2>&1; then
	echo "Installing Arduino CLI..."
	installer=$(mktemp)
	trap 'rm -f "$installer"' EXIT
	curl -fsSL --retry 3 "$INSTALL_URL" -o "$installer"
	BINDIR="$BIN_DIR" sh "$installer"
else
	echo "Arduino CLI already installed."
fi
"$ARDUINO" version
cfg="$("$ARDUINO" config dump)"
if [[ "$cfg" != *"$ESP32_URL"* ]]; then
	"$ARDUINO" config add board_manager.additional_urls "$ESP32_URL"
fi
"$ARDUINO" core update-index
"$ARDUINO" core install "$CORE"
"$ARDUINO" lib update-index
libs=( "$@" )
if (( ${#libs[@]} > 0 )); then
	echo "Installing project libraries..."
	"$ARDUINO" lib install "${libs[@]}"
else
	echo "No external libraries declared."
fi
"$ARDUINO" board details --fqbn "$BOARD" >/dev/null
"$ARDUINO" core list
