#!/bin/sh
set -eu
config=${1:?device configuration path required}
router=${2:-root@10.11.12.1}
# Keep the thermostat out of the IndoorAQ firmware upload targets.
karmapt=$(dirname "$0")/../../firmware/karmapt/devices.conf
ktemp=$(grep '^IP_ktemp=[0-9.]*$' "$karmapt")
merged=$(mktemp)
trap 'rm -f "$merged"' EXIT
cat "$config" > "$merged"
printf '\n%s\n' "$ktemp" >> "$merged"
sh -n "$merged"
# Upload to an atomically replaced file so the CGI never reads a partial copy.
ssh "$router" '
  set -eu
  umask 022
  tmp=$(mktemp /etc/h4dlogger-devices.XXXXXX)
  trap '\''rm -f "$tmp"'\'' EXIT
  cat > "$tmp"
  chmod 644 "$tmp"
  mv "$tmp" /etc/h4dlogger-devices.conf
' < "$merged"
printf 'Synced %s to %s:/etc/h4dlogger-devices.conf\n' "$config" "$router"
