// Run with node dashboard.test.js. No browser, network or test framework required.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(__dirname + '/dashboard.js', 'utf8');
const {chartBounds, nearestSample, metricValue, absoluteHumidity, heatingSample, heatingAt, drawLine, MAX_HISTORY, METRICS, ROOMS, supports} =
  vm.runInNewContext(source.replace(/setup\(\);\s*$/, '({chartBounds, nearestSample, metricValue, absoluteHumidity, heatingSample, heatingAt, drawLine, MAX_HISTORY, METRICS, ROOMS, supports})'));
const byKey = key => METRICS.find(metric => metric.key === key);
const temp = byKey('temp');
const bounds = chartBounds(temp, [21.1, 21.3]);
assert.ok(bounds.min < 21.1 && bounds.max > 21.3 && bounds.max - bounds.min <= 3);
for (const key of ['co2', 'temp', 'hum', 'pres', 'lux', 'wifi_rssi', 'heap']) {
  const {min, max, step} = chartBounds(byKey(key), [0, 0]);
  assert.ok(min <= 0 && max >= 0 && step > 0 && max > min);
}
assert.equal(metricValue({temp:0}, temp), 0);
assert.equal(metricValue({co2:0}, byKey('co2')), null);
assert.equal(metricValue({ld1020_motion:1}, byKey('radar_motion')), 1);
const points = [
  {time:0, data:{temp:21, am312_motion:0}},
  {time:10000, data:{temp:22, pir_motion:1}},
  {time:20000, data:null},
];
assert.equal(nearestSample(points, 9000, temp).value, 22);
assert.equal(nearestSample(points, 9000, byKey('pir_motion')).value, 0);
assert.equal(nearestSample(points, 10000, byKey('pir_motion')).value, 1);
assert.equal(nearestSample(points, 20000, temp), null);
assert.equal(nearestSample(points, 70000, temp), null);

const ktemp = ROOMS.find(room => room.id === 'ktemp');
assert.ok(ktemp);
assert.equal(METRICS.filter(m => supports(ktemp, m.key)).map(m => m.key).join(','),
  'temp,hum,abs_hum,pir_motion,radar_motion,heating,wifi_rssi,cpu_temp,heap');
assert.equal(metricValue({pir_motion:0}, byKey('pir_motion')), 0);
assert.equal(metricValue({radar_motion:1}, byKey('radar_motion')), 1);
assert.equal(metricValue({temp:null}, temp), null);

assert.ok(ROOMS.every(room => supports(room, 'abs_hum')));
assert.equal(byKey('abs_hum').unit, 'g/m³');
assert.ok(Math.abs(absoluteHumidity({temp:20, hum:50}) - 8.639) < 0.002);
assert.equal(absoluteHumidity({temp:0, hum:0}), 0);
for (const data of [null, {temp:null, hum:50}, {temp:20, hum:null},
                    {temp:20, hum:101}, {temp:20, hum:50, temp_valid:false}]) {
  assert.equal(absoluteHumidity(data), null);
}

assert.equal(ROOMS.filter(r => supports(r, 'heating')).length, 1);
const active = {temp:23.42, temp_valid:true, heating_slope:-0.025, heating_activity:'active',
  active_limit:25, idle_limit:22, temperature_demand:'permit', shelly_ok:true, shelly_relay:false};
const heat = heatingSample(active);
assert.equal(heat.preset, 25);
assert.equal(heat.actual, 23.42);
assert.equal(heat.slope, -0.025);
assert.equal(heat.relay, 'off');
assert.equal(heat.demand, 'permit');
const idle = heatingSample({...active, heating_activity:'idle', temperature_demand:'inhibit',
  heating_slope:0, shelly_relay:true});
assert.equal(idle.preset, 22);
assert.equal(idle.slope, 0);
assert.equal(idle.relay, 'on');
assert.equal(heatingSample({temp:23}).slope, null);
assert.equal(heatingSample({...active, shelly_relay:null}).relay, null);
const invalid = heatingSample({...active, temp_valid:false, shelly_ok:false});
for (const key of ['actual','slope','demand','relay']) assert.equal(invalid[key], null);

const history = [{time:0,data:{heating:heat}}, {time:10000,data:{heating:idle}},
  {time:20000,data:null}, {time:30000,data:{heating:heat}}];
assert.equal(heatingAt(history, 9999).mode, 'active');
assert.equal(heatingAt(history, 10000).demand, 'inhibit');
assert.equal(heatingAt(history, 20000), null);
assert.equal(heatingAt(history, 47000), null);

// Draw the change vertically at the observation and break the line on a missed poll.
const path = [];
const ctx = {setLineDash(){}, beginPath(){}, arc(){}, fill(){}, stroke(){},
  moveTo(x,y){ path.push(['move',x,y]); }, lineTo(x,y){ path.push(['line',x,y]); }};
drawLine(ctx, history, t=>t, v=>v, 'black', d=>d?.heating.preset, true);
assert.deepEqual(path.slice(2,5), [['line',10000,25],['line',10000,22],['move',30000,25]]);

const html = fs.readFileSync(__dirname + '/index.html', 'utf8');
assert.equal(MAX_HISTORY, 48 * 3600000);
for (const hours of [2,4,6,12,24,48])
  assert.ok(html.includes(`<option value="${hours * 3600000}"${hours === 24 ? ' selected' : ''}>${hours} hours</option>`));
const longHistory = Array.from({length:MAX_HISTORY / 10000 + 1},
  (_,i) => ({time:i*10000, data:{temp:i, pir_motion:1}}));
assert.equal(nearestSample(longHistory, MAX_HISTORY, temp).time, MAX_HISTORY);
assert.equal(nearestSample(longHistory, 5000, temp).time, 0);
assert.equal(nearestSample(longHistory, -1, byKey('pir_motion')), null);
assert.equal(heatingAt([], 0), null);

// Simulate an asynchronous storage read while a fresh poll arrives.
const now = 3 * MAX_HISTORY;
const ui = {'history-status':{}, 'clear-history':{}};
const open = {}, read = {};
let confirmed = false;
let rows = [
  {room:'ktemp', time:now - MAX_HISTORY - 1, data:{temp:19}},
  {room:'ktemp', time:now - MAX_HISTORY, data:{temp:20}},
  {room:'ktemp', time:now - 10000, data:null},
  {room:'kitchen', time:now - 5000, data:{temp:21}}
];
const store = {
  getAll([from,to]) {
    read.result = rows.filter(r => r.time >= from && r.time < to);
    return read;
  },
  delete(cutoff) { rows = rows.filter(r => r.time >= cutoff); },
  put(row) { rows.push(row); },
  clear() { rows = []; }
};
const browser = {
  Date:{now:()=>now}, document:{getElementById:id=>ui[id]}, window:{confirm:()=>confirmed},
  requestAnimationFrame:()=>1, indexedDB:{open:()=>open},
  IDBKeyRange:{bound:([a],[b])=>[a,b], upperBound:([end])=>end}
};
const cache = vm.runInNewContext(source.replace(/setup\(\);\s*$/,
  '({state, chartData, restoreHistory, clearHistory, saveHistory})'), browser);
cache.restoreHistory();
open.result = {transaction:()=>({objectStore:()=>store}), close(){}};
open.onsuccess();
const data = cache.chartData({temp:23, heating:heat, ld1020_motion:1, ssid:'private'});
assert.equal(data.ssid, undefined);
assert.equal(data.heating, heat);
assert.equal(data.radar_motion, 1);
cache.state.ktemp.history.push({time:now, data});
read.onsuccess();
assert.deepEqual(Array.from(cache.state.ktemp.history, p=>p.data?.temp), [20,undefined,23]);
assert.equal(cache.state.kitchen.history.length, 1);
assert.equal(rows.length, 4);
assert.equal(rows[0].time, now - MAX_HISTORY);
assert.equal(rows[3].data.temp, 23);
assert.match(ui['history-status'].textContent, /48 h/);
cache.clearHistory();
assert.equal(rows.length, 4);
confirmed = true;
cache.clearHistory();
assert.equal(rows.length, 0);
assert.equal(cache.state.ktemp.history.length, 0);
assert.equal(cache.state.kitchen.history.length, 0);
delete browser.indexedDB;
cache.restoreHistory();
assert.match(ui['history-status'].textContent, /Memory only/);
