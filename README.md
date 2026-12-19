# h4dlogger Repository

**Environmental data logging system** with ESP32 sensors, MQTT telemetry, and Python analysis tools for flexible monitoring and visualization.

---

## Architecture

```
ESP32 Sensors (SHT40, BMP280, TSL2591)
       │
       │ MQTT (device/sensor/metric)
       ▼
   MQTT Broker
       │
       ▼
   log_mqtt.sh (raw logs)
       │
       ▼
Python Analysis Tools (h4dlogger)
       │
       ▼
   Plots & Metrics
```

---

## Repository Structure

```
.
├── bin/                 # Local tools (arduino-cli)
├── firmware/            # ESP32 firmware and configuration
├── mqtt_server/         # MQTT logging scripts for server
├── scripts/             # Helper shell scripts
├── src/h4dlogger/       # Python data analysis package
├── pyproject.toml       # Python project config
└── uv.lock              # Dependency lockfile
```

---

## Telemetry

The MQTT topic is `device/sensor/metric`. The payload is `timestamp,value`.
For example, publishing `1700000000,21.500` on `kitchen/sht40/temp_mean`
produces this row in the daily log.

```csv
kitchen/sht40/temp_mean,1700000000,21.500
```

See the [telemetry format](mqtt_server/README.md) for units and storage details.

---

## Components

### ESP32 Firmware (`firmware/indooraq and firmware/karmapt`)
- Auto-detects supported sensors
- Publishes data via MQTT
- Async web dashboard (fast and responsive)
- OTA firmware updates
- WiFi watchdog recovery
- Configuration: `wifi_secrets.h`
- Documentation: `firmware/README.md`

### MQTT Server Logging (`mqtt_server/`)
- `log_mqtt.sh`: capture MQTT messages into logs
- `mqtt_log_service`: service startup script
- Documentation: `mqtt_server/README.md`

### Python Analysis (`src/h4dlogger/`)
Modules:
| Module | Purpose |
|--------|---------|
| loader.py | Load raw MQTT logs |
| parser.py | Parse topics and values |
| metrics.py | Compute derived metrics (dew point, etc.) |
| plot.py | Plot graphs and charts |
| main.py | CLI entry point |

With the project environment installed, use the following commands.

```sh
uv run dlogger --days 7
uv run dlogger --device kitchen bedroom --days 30
uv run dlogger --log-dir ./logs --device kitchen
```

By default `dlogger` mounts the router logs over SSHFS. An explicit `--log-dir`
reads local files directly. Without filters all available devices and dates
are included. Each day is a rolling 24-hour period. The analysis keeps UTC
timestamps and separate columns for each device, sensor and metric. Plots
use local time and dashed lines for gradients.

For the default router log directory, the loader keeps local copies under
`~/.cache/h4dlogger/logs` (or `$XDG_CACHE_HOME/h4dlogger/logs`). It checks
file size and modification time on each run and copies only new or changed
files. The router directory listing determines which files are included.
You can remove the cache to reclaim space or refresh files edited without
changing their size or timestamp. Other log directories are read directly.

### Installation
```
uv sync      # Install Python dependencies
uv run dlogger  # Run CLI
```

---

## Design Goals
- Minimal overhead MQTT schema
- Append-only raw logs for reproducibility
- Efficient Python analysis and plotting
- Scalable to multiple devices and sensors
- Robust ESP32 firmware with recovery mechanisms

---

## License
MIT
