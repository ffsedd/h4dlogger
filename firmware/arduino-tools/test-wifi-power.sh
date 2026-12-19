#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

generate() {
    make --no-print-directory -C "$tmp" -f "$PWD/arduino.mk" config "$@"
}

cat > "$tmp/devices.conf" <<'PROFILES'
IP_playroom=192.0.2.10
IP_bedroom=192.0.2.11
IP_ktemp=192.0.2.12
TX_playroom=11
PROFILES
generate ID=playroom
grep -Fxq '#define WIFI_TX_LIMITS WIFI_POWER_11dBm, WIFI_POWER_8_5dBm, WIFI_POWER_13dBm, WIFI_POWER_7dBm, WIFI_POWER_15dBm, WIFI_POWER_5dBm,' "$tmp/build_config.h"
generate ID=bedroom
grep -Fxq '#define WIFI_TX_LIMITS WIFI_POWER_8_5dBm, WIFI_POWER_7dBm, WIFI_POWER_11dBm, WIFI_POWER_5dBm, WIFI_POWER_13dBm, WIFI_POWER_15dBm,' "$tmp/build_config.h"

for dbm in 5 7 8.5 11 13 15; do
    generate ID=ktemp TX_ktemp="$dbm"
    grep -Fq "#define WIFI_TX_LIMITS WIFI_POWER_${dbm/./_}dBm," "$tmp/build_config.h"
    test "$(grep -o 'WIFI_POWER_[0-9_]*dBm' "$tmp/build_config.h" | sort -u | wc -l)" -eq 6
done
cp "$tmp/build_config.h" "$tmp/before"
if generate ID=ktemp TX_ktemp=21 2>"$tmp/error"; then exit 1; fi
grep -q 'TX_ktemp must be' "$tmp/error"
cmp "$tmp/before" "$tmp/build_config.h"
echo 'Wi-Fi TX profile tests passed'
