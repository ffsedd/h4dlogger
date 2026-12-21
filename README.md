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
├── docs/archive/        # Completed firmware plans
├── firmware/            # ESP32 firmware and configuration
├── mqtt_server/         # MQTT logging scripts for server
├── scripts/             # Helper shell scripts
├── src/h4dlogger/       # Python data analysis package
├── pyproject.toml       # Python project config
└── uv.lock              # Dependency lockfile
```

---

The standalone Geiger and BPW34 projects now live in the esptoys repository
under `firmware/geiger/` and `firmware/e32c3bpw34/`.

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

### ESP32 firmware ([IndoorAQ](firmware/indooraq/) and [KarmaPT](firmware/karmapt/))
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

The loader reads daily `.log` files and [monthly gzip archives](mqtt_server/README.md#monthly-archives)
together. Device and date filters apply to both formats. Gzip files stay
compressed in the local cache.

By default `dlogger` mounts the router logs over SSHFS. An explicit `--log-dir`
reads local files directly. Without filters all available devices and dates
are included. Each day is a rolling 24-hour period. The analysis keeps UTC
timestamps and separate columns for each device, sensor and metric. Plots
use local time and dashed lines for gradients.

Week-long plots keep five-minute resolution. Longer plots automatically
choose a bin size for roughly 2,000 points per series. The title shows the
interval. Lines show bin means except for heap (minimum) and uptime (last).
Shading shows the range of temperature, humidity and CO₂ readings in each
bin. Empty bins leave gaps. Zooming keeps the chosen interval, so use
`--days 7` for full detail on the past week. Stored logs remain unchanged.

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
