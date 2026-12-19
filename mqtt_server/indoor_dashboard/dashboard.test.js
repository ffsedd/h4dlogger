// Run with node dashboard.test.js. No browser, network or test framework required.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(__dirname + '/dashboard.js', 'utf8');
const {chartBounds, nearestSample, metricValue, absoluteHumidity, METRICS, ROOMS, supports} =
  vm.runInNewContext(source.replace(/setup\(\);\s*$/, '({chartBounds, nearestSample, metricValue, absoluteHumidity, METRICS, ROOMS, supports})'));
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
  'temp,hum,abs_hum,pir_motion,radar_motion,wifi_rssi,cpu_temp,heap');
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
