#include "temperature_storage.h"
#include "temperature_web.h"

static void send_presets()
{
    char json[64];
    snprintf(json, sizeof(json), "{\"active\":%.1f,\"idle\":%.1f}",
             temperatureSettings.inhibit(HeatingActivity::active),
             temperatureSettings.inhibit(HeatingActivity::idle));
    server.send(200, "application/json", json);
}

void startWeb()
{
    server.on("/", HTTP_GET, []()
    {
        static const char page[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<script src="https://cdn.jsdelivr.net/npm/chart.js"></script>

<style>
body { font-family:system-ui; background:#0e0e0e; color:#eee; margin:16px; }
h1 { margin-bottom:6px; font-size:20px; }
a { color:#8cc8ff; }
.grid { display:grid; grid-template-columns:repeat(auto-fit,minmax(200px,1fr)); gap:8px; }
.card { background:#1a1a1a; padding:8px; border-radius:8px; }
canvas { width:100%; }
.stat { font-size:16px; margin-bottom:4px; }
.sys { margin-top:8px; font-size:13px; line-height:1.4; }
#banner { display:none; background:#5a1a1a; color:#ffb3b3; padding:8px 12px; border-radius:8px; margin-bottom:10px; font-size:14px; }
#banner.show { display:block; }
.stat .v { font-weight:600; }
</style>
</head>

<body>

<h1>ESP32 dlogger</h1>

<div id="banner"></div>

<div class="card">
  <b>Temperature presets</b>
  <form id="presets-form">
    <label>Active <input name="active" type="number" min="5" max="35" step="0.5" required> °C</label>
    <label>Idle <input name="idle" type="number" min="5" max="35" step="0.5" required> °C</label>
    <button type="submit">Save presets</button>
  </form>
  <div id="presets-status" role="status"></div>
  <p>Endpoints: <a href="/data">GET /data</a> · <a href="/presets">GET /presets</a> · POST /presets (active, idle)</p>
</div>

<script>
const presetForm = document.getElementById("presets-form");
const presetStatus = document.getElementById("presets-status");
fetch("/presets", {cache: "no-store"}).then(r => {
    if (!r.ok) throw new Error("HTTP " + r.status);
    return r.json();
}).then(j => {
    presetForm.elements.active.value = j.active;
    presetForm.elements.idle.value = j.idle;
}).catch(err => { presetStatus.textContent = "Could not load presets: " + err.message; });
presetForm.addEventListener("submit", async event => {
    event.preventDefault();
    const button = presetForm.querySelector("button");
    button.disabled = true;
    presetStatus.textContent = "Saving…";
    try {
        const body = new URLSearchParams(new FormData(presetForm));
        const response = await fetch("/presets", {method: "POST", body});
        if (!response.ok) throw new Error(await response.text());
        const result = await response.json();
        presetForm.elements.active.value = result.active;
        presetForm.elements.idle.value = result.idle;
        presetStatus.textContent = "Presets saved.";
    } catch (err) {
        presetStatus.textContent = "Could not save presets: " + err.message;
    } finally { button.disabled = false; }
});
</script>

<div class="grid">
  <div class="card"><div class="stat">Temp: <span id="temp_val">--</span> °C</div><canvas id="tempChart" height="180"></canvas></div>
  <div class="card"><div class="stat">Humidity: <span id="hum_val">--</span> %</div><canvas id="humChart" height="180"></canvas></div>
  <div class="card"><div class="stat">Radar motion: <span id="radar_val">--</span></div><canvas id="radarChart" height="180"></canvas></div>
  <div class="card"><div class="stat">PIR motion: <span id="pir_val">--</span></div><canvas id="pirChart" height="180"></canvas></div>
  <div class="card"><div class="stat">WiFi RSSI: <span id="rssi_val">--</span> dBm</div><canvas id="rssiChart" height="180"></canvas></div>
  <div class="card"><div class="stat">CPU temp: <span id="cpu_temp_chart_val">--</span> °C</div><canvas id="cpuTempChart" height="180"></canvas></div>
  <div class="card"><div class="stat">Free heap: <span id="heap_val">--</span> KiB</div><canvas id="heapChart" height="180"></canvas></div>
</div>

<div class="card sys">
<b>System info</b><br>
Device: <span id="device_id">--</span><br>
SSID: <span id="wifi_ssid">--</span><br>
Access point BSSID: <span id="wifi_bssid">--</span><br>
WiFi channel: <span id="wifi_channel">--</span><br>
WiFi TX power limit: <span id="wifi_tx_power">--</span> dBm<br>
CPU freq: <span id="cpu_freq">--</span> MHz<br>
CPU temp: <span id="cpu_temp">--</span> °C<br>
<div id="sys"></div>
</div>

<script>

const tempEl = document.getElementById("temp_val");
const humEl = document.getElementById("hum_val");
const radarEl = document.getElementById("radar_val");
const pirEl = document.getElementById("pir_val");

const deviceEl = document.getElementById("device_id");
const ssidEl = document.getElementById("wifi_ssid");
const bssidEl = document.getElementById("wifi_bssid");
const channelEl = document.getElementById("wifi_channel");
const txPowerEl = document.getElementById("wifi_tx_power");
const sysEl = document.getElementById("sys");

const cpuFreqEl = document.getElementById("cpu_freq");
const cpuTempEl = document.getElementById("cpu_temp");
const rssiEl = document.getElementById("rssi_val");
const cpuTempChartEl = document.getElementById("cpu_temp_chart_val");
const heapEl = document.getElementById("heap_val");

const bannerEl = document.getElementById("banner");

const UPDATE_INTERVAL = 5000;
const HISTORY_DURATION = 60*60*1000;
const MAX_POINTS = HISTORY_DURATION / UPDATE_INTERVAL;
const PER_MINUTE = 60;

// How many consecutive failed fetches before we call it "disconnected"
const STALE_AFTER_MISSES = 2;
let consecutiveMisses = 0;

function showBanner(msg){
    bannerEl.textContent = msg;
    bannerEl.classList.add("show");
}
function hideBanner(){
    bannerEl.classList.remove("show");
}

function subplot(id,color,vmin,vmax,vbase,gmin,gmax,gbase){
    const c = new Chart(document.getElementById(id),{
        type:"line",
        data:{
            labels:[],
            datasets:[
                { data:[], borderColor:color, borderWidth:1.6, pointRadius:0, tension:0.15, yAxisID:"y" },
                { data:[], borderColor:"#666", borderDash:[5,5], pointRadius:0, borderWidth:1, yAxisID:"y" },
                { data:[], borderColor:"#333", borderWidth:1.4, pointRadius:0, tension:0.15, yAxisID:"y2" },
                { data:[], borderColor:"#444", borderDash:[5,5], pointRadius:0, borderWidth:1, yAxisID:"y2" }
            ]
        },
        options:{
            responsive:false,
            animation:false,
            plugins:{legend:{display:false}},
            scales:{
                x:{display:false},
                y:{position:"left",min:vmin,max:vmax,weight:2},
                y2:{position:"right",min:gmin,max:gmax,grid:{drawOnChartArea:false},offset:true,weight:1}
            }
        }
    });
    c.vbase=vbase;
    c.gbase=gbase;
    return c;
}

function pushSub(chart,value,grad){
    const l=chart.data.labels;
    const v=chart.data.datasets[0].data;
    const vb=chart.data.datasets[1].data;
    const g=chart.data.datasets[2].data;
    const gb=chart.data.datasets[3].data;

    v.push(value);
    vb.push(chart.vbase);
    g.push(grad);
    gb.push(chart.gbase);
    l.push("");

    if(v.length>MAX_POINTS){
        v.shift(); vb.shift(); g.shift(); gb.shift(); l.shift();
    }
    chart.update("none");
}

// System metrics use a single auto-scaled axis.
function systemPlot(id, color){
    return new Chart(document.getElementById(id), {
        type:"line",
        data:{labels:[], datasets:[{data:[], borderColor:color, borderWidth:1.6, pointRadius:0, tension:0.15}]},
        options:{responsive:false, animation:false, plugins:{legend:{display:false}}, scales:{x:{display:false}}}
    });
}

function pushSystem(chart, value){
    chart.data.labels.push("");
    chart.data.datasets[0].data.push(value);
    if (chart.data.labels.length > MAX_POINTS){
        chart.data.labels.shift();
        chart.data.datasets[0].data.shift();
    }
    chart.update("none");
}

// charts
const tempChart = subplot("tempChart","#f00",10,30,20,-1,1,0);
const humChart = subplot("humChart","#09f",20,80,50,-2,2,0);
const radarChart = subplot("radarChart","#fa0",0,1,0,0,0,0);
const pirChart = subplot("pirChart","#f0f",0,1,0,0,0,0);
const rssiChart = systemPlot("rssiChart", "#6cf");
const cpuTempChart = systemPlot("cpuTempChart", "#f85");
const heapChart = systemPlot("heapChart", "#a9f");

async function update(){
    let j;
    try {
        const r = await fetch("/data", { cache: "no-store" });
        if (!r.ok) throw new Error("HTTP " + r.status);
        j = await r.json();
    } catch (err) {
        consecutiveMisses++;
        if (consecutiveMisses >= STALE_AFTER_MISSES) {
            showBanner("Lost contact with device — retrying… (last error: " + err.message + ")");
        }
        return; // keep whatever was last on screen rather than blanking it
    }

    consecutiveMisses = 0;
    hideBanner();

    deviceEl.innerText = j.device;
    ssidEl.innerText = j.ssid;
    bssidEl.innerText = j.wifi_bssid;
    channelEl.innerText = j.wifi_ch;
    txPowerEl.innerText = Number.isFinite(j.wifi_tx_power) ? j.wifi_tx_power.toFixed(1) : "--";

    cpuFreqEl.innerText = j.cpu_freq;
    cpuTempEl.innerText = j.cpu_temp.toFixed(1);
    rssiEl.innerText = j.wifi_rssi;
    cpuTempChartEl.innerText = j.cpu_temp.toFixed(1);
    heapEl.innerText = (j.heap / 1024).toFixed(1);

    tempEl.innerText = Number.isFinite(j.temp) ? j.temp.toFixed(2) : "--";
    humEl.innerText = Number.isFinite(j.hum) ? j.hum.toFixed(2) : "--";

    radarEl.innerText = j.radar_motion ? "Yes" : "No";
    pirEl.innerText = !j.pir_ready ? "Unavailable" : (j.pir_motion ? "Yes" : "No");

    pushSub(tempChart,j.temp,Number.isFinite(j.temp_grad) ? j.temp_grad*PER_MINUTE : null);
    pushSub(humChart,j.hum,Number.isFinite(j.hum_grad) ? j.hum_grad*PER_MINUTE : null);
    pushSub(radarChart,j.radar_motion?1:0,0);
    pushSub(pirChart,j.pir_ready ? (j.pir_motion ? 1 : 0) : null,0);
    pushSystem(rssiChart,j.wifi_rssi);
    pushSystem(cpuTempChart,j.cpu_temp);
    pushSystem(heapChart,j.heap / 1024);

    sysEl.innerHTML =
        "WiFi RSSI: "+j.wifi_rssi+" dBm<br>"+
        "Heap: "+j.heap+" B<br>"+
        "Min heap: "+j.heap_min+" B<br>"+
        "Uptime: "+j.uptime+" s<br>"+
        "MQTT: "+j.mqtt;
}

setInterval(update,UPDATE_INTERVAL);
update();

</script>
</body>
</html>
)rawliteral";

        server.send_P(200, "text/html", page);
    });

    server.on("/data", HTTP_GET, []()
    {
        server.send(200, "application/json", jsonData());
    });

    server.on("/presets", HTTP_GET, []() {
        send_presets();
    });

    server.on("/presets", HTTP_POST, []() {
        int active, idle;
        if (server.args() != 2 || !server.hasArg("active") || !server.hasArg("idle") ||
            !parse_temperature_limit(server.arg("active").c_str(), active) ||
            !parse_temperature_limit(server.arg("idle").c_str(), idle)) {
            server.send(400, "text/plain", "Provide active and idle in 0.5 C steps from 5 to 35.");
            return;
        }
        TemperatureSettings updated = temperatureSettings;
        if (!updated.set(active, idle)) {
            server.send(400, "text/plain", "Invalid presets.");
            return;
        }
        if (active != temperatureSettings.half_degrees(HeatingActivity::active) ||
            idle != temperatureSettings.half_degrees(HeatingActivity::idle)) {
            if (!save_temperature_settings(updated)) {
                server.send(500, "text/plain", "Could not save presets.");
                return;
            }
            temperatureSettings = updated;
        }
        send_presets();
    });

    server.begin();
    Serial.println("[WEB] started");
}
