# Indoor live dashboard for OpenWrt

A browser-only dashboard for the three IndoorAQ loggers and the Ktemp thermostat. Ktemp contributes temperature, relative humidity, PIR and radar motion, Wi-Fi signal, CPU temperature and free heap. OpenWrt serves the page and proxies each `/data` request through a small CGI script. No database, background service, external chart library or package installation is required when `uhttpd` and `uclient-fetch` are present. The default chart range is 24 hours.

The browser stores up to 48 hours of chart samples in IndexedDB for this
dashboard address. Reloading or reopening restores the samples, including
failed polls as gaps. Collection stops when the page is closed and may slow
in background tabs. The history span includes gaps. Expired samples are
removed on reopening and during collection. **Clear history** removes the
local chart samples after confirmation. It leaves router logs untouched.
Other browsers, profiles and dashboard addresses have separate histories.
When storage is unavailable, live charts continue in memory only.

The KarmaPT heating chart uses the same ten-second live polls and cursor as
the room charts. The solid line shows measured temperature and the dashed
step line shows the selected inhibit limit. Background shading shows local
demand. The trend uses `heating_slope` in °C/min from updated firmware.
Separate strips show the last healthy Shelly relay report and active/idle
mode. Relay feedback can lag and cannot establish burner activity.
Missing polls leave gaps. For exact decision timestamps use the MQTT heating
snapshots, since the browser can miss changes between polls.

The absolute humidity chart shows grams of water vapor per cubic meter (g/m³).
The browser calculates it for all four devices from temperature and relative
humidity in the same response, using the formula in `src/h4dlogger/metrics.py`.
Missing or invalid inputs leave gaps.

## Configure

IndoorAQ addresses come from `firmware/indooraq/devices.conf`. The sync script also reads only `IP_ktemp` from `firmware/karmapt/devices.conf`. The firmware Makefile reads that file directly. After editing an IP, run `make sync-devices` from `firmware/indooraq` to copy the list to `/etc/h4dlogger-devices.conf` on OpenWrt. The dashboard's proxy reads that installed copy on every request. Set `ROUTER=root@hostname` when needed. The expected dashboard device IDs and display colors are in `dashboard.js`; adding a room requires updating the dashboard as well. The endpoint accepts only the four known IDs, never an arbitrary URL. It times out when a logger is unreachable, so other rooms can continue updating. The page rejects a response if its `device` does not match the requested room.

## Install

Install `index.html`, `dashboard.css` and `dashboard.js` together under `/www/indoor/`, install `indoor-data` as executable `/www/cgi-bin/indoor-data`, and sync `devices.conf` as described above. This does not replace the router's existing index or LuCI configuration. On the router:

```sh
mkdir -p /www/indoor
cp index.html dashboard.css dashboard.js /www/indoor/
cp indoor-data /www/cgi-bin/indoor-data
chmod 755 /www/cgi-bin/indoor-data
```

Then open `http://10.11.12.1/indoor/` on the LAN. The page uses HTTP, matching the local ESP32 endpoints. Browser HTTPS-only settings may require allowing local HTTP. It has no authentication of its own; access follows the router web server and network/firewall settings. If the router serves its web UI on WAN, restrict access appropriately before installation.

## Remove

Remove `/www/indoor/` and `/www/cgi-bin/indoor-data` to remove this dashboard. No logger firmware or MQTT data is changed.
