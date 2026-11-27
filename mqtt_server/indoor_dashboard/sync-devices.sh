#!/bin/sh
set -eu
config=${1:?device configuration path required}
router=${2:-root@10.11.12.1}
sh -n "$config"
# Upload to an atomically replaced file so the CGI never reads a partial copy.
ssh "$router" '
  set -eu
  umask 022
  tmp=$(mktemp /etc/h4dlogger-devices.XXXXXX)
  trap '\''rm -f "$tmp"'\'' EXIT
  cat > "$tmp"
  chmod 644 "$tmp"
  mv "$tmp" /etc/h4dlogger-devices.conf
' < "$config"
printf 'Synced %s to %s:/etc/h4dlogger-devices.conf\n' "$config" "$router"
