#!/bin/sh
#
# mqtt_logger_openwrt.sh - MQTT → daily room logs for BusyBox/OpenWrt
#

BROKER="localhost"
TOPIC="+/+/+"
LOGDIR="/mnt/data/logs"

# Keep the working directory on the log volume and fail if it is unavailable.
mkdir -p "$LOGDIR" && cd "$LOGDIR" && test -w . || exit 1

mosquitto_sub -h "$BROKER" -t "$TOPIC" -v | awk '
BEGIN { OFS="," }
NF != 2 || split($1, t, "/") != 3 || split($2, a, ",") != 2 { next }
t[1] !~ /^[A-Za-z0-9_-]+$/ || t[2] !~ /^[A-Za-z0-9_-]+$/ || t[3] !~ /^[A-Za-z0-9_-]+$/ { next }
a[1] !~ /^[0-9]+$/ || a[1] + 0 > 4294967295 { next }
a[2] !~ /^[+-]?[0-9]+([.][0-9]+)?([eE][+-]?[0-9]+)?$/ { next }
tolower(sprintf("%g", a[2] + 0)) ~ /inf|nan/ { next }
{
    day = strftime("%Y-%m-%d", a[1] + 0)
    if (day == "") next
    file = "./" t[1] "_" day ".log"
    print $1, a[1], a[2] >> file
    if (close(file) != 0) {
        print "Failed to write " file > "/dev/stderr"
        exit 1
    }
}'
