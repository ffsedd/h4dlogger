# MQTT telemetry

Each topic has three components, `device/sensor/metric`. Use ASCII letters,
digits, underscores and hyphens in each component. Device IDs identify the
source even when two rooms use identical sensors.

The payload contains Unix seconds and a finite numeric value separated by
a comma. Five-minute aggregates use their window midpoint. The logger appends
one headerless CSV row per message to `/mnt/data/logs/device_YYYY-MM-DD.log`
using the router's local date for the message timestamp.

```csv
kitchen/sht40/temp_mean,1700000000,21.500
kitchen/sht40/rh_mean,1700000000,55.000
bedroom/system/status,1700000000,1
```

Subscribe to `kitchen/+/+` for one device or `+/+/temp_mean` for temperatures.
An absent reading is omitted from MQTT. Live JSON uses `null` for unavailable
sensor values. Zero is a valid measurement.

| Example metric | Unit |
|---|---|
| sht40/temp_mean | °C |
| sht40/rh_mean | % RH |
| bmp280/pressure_mean | hPa |
| tsl2591/lux_mean | lx |
| scd40/co2_smooth | ppm |
| am312/motion_fraction | fraction from 0 to 1 |
| system/status | 1 online, 0 offline |

The OpenWrt service runs `log_mqtt.sh` with BusyBox awk. View recent values
at `/cgi-bin/mqtt_web.sh`. The [live dashboard](indoor_dashboard/README.md)
polls devices directly.
