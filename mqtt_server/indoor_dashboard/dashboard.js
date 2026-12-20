'use strict';

const ROOMS = [
  {id:'playroom', label:'Playroom', color:'#007a72'},
  {id:'bedroom', label:'Bedroom', color:'#465bb7'},
  {id:'kitchen', label:'Kitchen', color:'#bc532e'},
  {id:'ktemp', label:'Ktemp', color:'#913b92', excluded:['co2','pres','lux']}
];
const supports = (room, key) => key === 'heating' ? room.id === 'ktemp' : !room.excluded?.includes(key);
const METRICS = [
  {key:'co2', label:'Carbon dioxide', unit:'ppm', span:400},
  {key:'temp', label:'Temperature', unit:'°C', span:2},
  {key:'hum', label:'Relative humidity', unit:'%', span:6},
  {key:'abs_hum', label:'Absolute humidity', unit:'g/m³', span:2},
  {key:'pres', label:'Pressure', unit:'hPa', span:6},
  {key:'lux', label:'Light', unit:'lx', span:10},
  {key:'pir_motion', label:'PIR motion', unit:'Activity', min:0, max:1},
  {key:'radar_motion', label:'Radar motion', unit:'Activity', min:0, max:1},
  {key:'heating', label:'KarmaPT heating', unit:'°C', span:1},
  {key:'wifi_rssi', label:'Wi-Fi signal', unit:'dBm', span:10},
  {key:'cpu_temp', label:'CPU temperature', unit:'°C', span:4},
  {key:'heap', label:'Free heap', unit:'KiB', value:v=>v/1024}
];
const DEFAULT_HIDDEN_CHARTS = new Set(['pres','lux','wifi_rssi','cpu_temp','heap']);
const INTERVAL = 10000;
const MAX_HISTORY = 48 * 60 * 60 * 1000;
const state = Object.fromEntries(ROOMS.map(room => [room.id, {history:[], data:null, lastSeen:null, online:false, pending:false, visible:true, address:null}]));
const cards = {};
const plots = {};
const format = (value, digits=0) => typeof value === 'number' && Number.isFinite(value) ? value.toFixed(digits) : '—';
const clock = new Intl.DateTimeFormat([], {hour:'2-digit', minute:'2-digit', hourCycle:'h23'});
const dayClock = new Intl.DateTimeFormat([], {weekday:'short', hour:'2-digit', minute:'2-digit', hourCycle:'h23'});
const preciseClock = new Intl.DateTimeFormat([], {hour:'2-digit', minute:'2-digit', second:'2-digit', hourCycle:'h23'});
const LEFT = 54, RIGHT = 14;
let timeline, selectedTime = null, frame;
// Match the Python history calculation, using readings from the same poll.
function absoluteHumidity(data) {
  const temp = data?.temp, rh = data?.hum;
  if (data?.temp_valid === false || !Number.isFinite(temp) || temp < -40 || temp > 125 ||
      !Number.isFinite(rh) || rh < 0 || rh > 100) return null;
  return 6.112 * Math.exp(17.67 * temp / (temp + 243.5)) * rh * 2.1674 / (273.15 + temp);
}

function metricValue(data, metric) {
  // Older IndoorAQ nodes still expose the legacy sensor-specific keys.
  const legacyKeys = {pir_motion:'am312_motion', radar_motion:'ld1020_motion'};
  const raw = data?.[metric.key] ?? data?.[legacyKeys[metric.key]];
  if (typeof raw !== 'number' || !Number.isFinite(raw)) return null;
  if ((metric.key === 'co2' || metric.key === 'pres') && raw <= 0) return null;
  return metric.value ? metric.value(raw) : raw;
}

const HEATING = [
  {id:'actual', label:'Actual', color:'#913b92'},
  {id:'preset', label:'Preset', color:'#28485e'},
  {id:'slope', label:'°C/min', color:'#007a72'},
  {id:'demand', label:'Demand', color:'#924416'},
  {id:'relay', label:'Relay', color:'#345fa8'},
  {id:'mode', label:'Mode', color:'#217663'}
];

function heatingSample(data) {
  const valid = data.temp_valid !== false && Number.isFinite(data.temp);
  const mode = ['active','idle'].includes(data.heating_activity) ? data.heating_activity : null;
  const limit = mode && data[mode + '_limit'];
  return {
    actual: valid ? data.temp : null,
    preset: Number.isFinite(limit) ? limit : null,
    slope: valid && Number.isFinite(data.heating_slope) ? data.heating_slope : null,
    demand: valid && ['permit','inhibit'].includes(data.temperature_demand) ? data.temperature_demand : null,
    relay: data.shelly_ok && typeof data.shelly_relay === 'boolean' ? (data.shelly_relay ? 'on' : 'off') : null,
    mode
  };
}

// Keep chart fields only. Device addresses and network details stay out of storage.
function chartData(data) {
  const sample = {};
  for (const {key} of METRICS) if (key in data) sample[key] = data[key];
  sample.pir_motion ??= data.am312_motion;
  sample.radar_motion ??= data.ld1020_motion;
  return sample;
}

let historyDB, historyLoading = true;
function showHistory() {
  const oldest = Math.min(...ROOMS.map(r => state[r.id].history[0]?.time ?? Infinity));
  const minutes = Math.max(0, Math.floor((Date.now() - oldest) / 60000));
  const span = oldest === Infinity ? 'No history' : `History span: ${Math.floor(minutes/60)} h ${minutes%60} min`;
  const status = historyLoading ? 'Loading…' : historyDB ? 'Saved in this browser' : 'Memory only · Storage unavailable';
  document.getElementById('history-status').textContent = span + ' · ' + status;
  document.getElementById('clear-history').disabled = historyLoading || oldest === Infinity;
}

function storageFailed() {
  historyDB?.close();
  historyDB = null;
  historyLoading = false;
  showHistory();
}

function saveHistory(rows) {
  if (!historyDB) return;
  try {
    const tx = historyDB.transaction('samples', 'readwrite');
    const store = tx.objectStore('samples');
    tx.onabort = storageFailed;
    if (rows === null) store.clear();
    else {
      store.delete(IDBKeyRange.upperBound([Date.now() - MAX_HISTORY], true));
      for (const row of rows) store.put(row);
    }
  } catch { storageFailed(); }
}

function restoreHistory() {
  const started = Date.now();
  try {
    const request = indexedDB.open('h4d-indoor', 1);
    request.onupgradeneeded = () => request.result.createObjectStore('samples', {keyPath:['time','room']});
    request.onerror = request.onblocked = storageFailed;
    request.onsuccess = () => {
      const db = request.result;
      if (!historyLoading) { db.close(); return; }
      historyDB = db;
      db.onversionchange = storageFailed;
      const tx = db.transaction('samples', 'readonly');
      tx.onabort = storageFailed;
      const range = IDBKeyRange.bound([started - MAX_HISTORY], [started], false, true);
      const read = tx.objectStore('samples').getAll(range);
      read.onsuccess = () => {
        if (!historyLoading) return;
        // Live polling starts immediately. Merge and save polls received during the read.
        const pending = [];
        for (const {id} of ROOMS) {
          const current = state[id];
          for (const point of current.history) pending.push({room:id, ...point});
          current.history = read.result.filter(row => row.room === id).concat(current.history);
        }
        historyLoading = false;
        saveHistory(pending);
        showHistory();
        drawAll();
      };
    };
  } catch { storageFailed(); }
}

function clearHistory() {
  const message = historyDB ? 'Clear chart history in this browser? Router logs will be kept.'
    : 'Clear in-memory charts? Browser storage is unavailable, so saved history cannot be removed.';
  if (!window.confirm(message)) return;
  for (const {id} of ROOMS) state[id].history = [];
  saveHistory(null);
  selectedTime = null;
  showHistory();
  drawAll();
}

function setup() {
  const roomRoot = document.getElementById('rooms');
  const legend = document.getElementById('legend');
  for (const room of ROOMS) {
    const card = document.createElement('article');
    card.className = 'room-card';
    card.style.setProperty('--room', room.color);
    card.innerHTML = `<div class="card-top"><div class="sensor-identity"><div class="room-name"><span class="dot"></span>${room.label}</div><a class="sensor-address" hidden></a></div><span class="status waiting">CHECKING</span></div><div class="card-readings"><span class="co2-reading" aria-label="Carbon dioxide">— ppm</span><span class="separator" aria-hidden="true">|</span><span class="temperature" aria-label="Temperature">— °C</span><span class="separator" aria-hidden="true">|</span><span class="humidity" aria-label="Humidity">— %</span></div>`;
    if (!supports(room, 'co2')) {
      card.querySelector('.co2-reading').remove();
      card.querySelector('.separator').remove();
    }
    roomRoot.appendChild(card);
    cards[room.id] = card;
    const label = document.createElement('label');
    label.style.setProperty('--room', room.color);
    const checkbox = document.createElement('input');
    checkbox.type = 'checkbox'; checkbox.checked = true;
    checkbox.setAttribute('aria-label', `Show ${room.label} on charts`);
    checkbox.addEventListener('change', () => { state[room.id].visible = checkbox.checked; drawAll(); });
    label.appendChild(checkbox);
    const dot = document.createElement('span'); dot.className='dot'; label.appendChild(dot);
    label.appendChild(document.createTextNode(room.label)); legend.appendChild(label);
  }
  const chartRoot = document.getElementById('charts');
  const chartOptions = document.getElementById('chart-options');
  for (const metric of METRICS) {
    const card = document.createElement('article'); card.className='chart-card';
    card.hidden = DEFAULT_HIDDEN_CHARTS.has(metric.key);
    const option = document.createElement('label');
    const checkbox = document.createElement('input');
    checkbox.type = 'checkbox'; checkbox.checked = !card.hidden;
    checkbox.addEventListener('change', () => { card.hidden = !checkbox.checked; drawAll(); });
    option.append(checkbox, document.createTextNode(metric.label)); chartOptions.appendChild(option);
    const heading = document.createElement('div'); heading.className='chart-head';
    const title = document.createElement('h3'); title.textContent=metric.label;
    const unit = document.createElement('span'); unit.textContent=metric.unit;
    heading.append(title,unit); card.appendChild(heading);
    const readings = document.createElement('div'); readings.className='chart-readings';
    const roomReadings = {};
    const heating = metric.key === 'heating';
    if (heating) card.classList.add('heating');
    for (const room of heating ? HEATING : ROOMS.filter(r => supports(r, metric.key))) {
      const reading = document.createElement('div'); reading.className='chart-reading';
      reading.style.setProperty('--room', room.color);
      const name = document.createElement('span'); name.className='chart-reading-name'; name.textContent=room.label;
      const value = document.createElement('strong'); value.className='chart-reading-value'; value.textContent='—';
      reading.append(name,value); readings.appendChild(reading);
      roomReadings[room.id] = {reading,value};
    }
    card.appendChild(readings);
    const canvas = document.createElement('canvas');
    canvas.setAttribute('role','img'); canvas.setAttribute('aria-label',`${metric.label} history by room`);
    const plot = document.createElement('div'); plot.className='chart-plot';
    const cursor = document.createElement('div'); cursor.className='chart-cursor'; cursor.hidden=true;
    const timeLabel = document.createElement('span'); cursor.appendChild(timeLabel);
    plot.append(canvas,cursor); card.appendChild(plot);
    const thresholdNote = document.createElement('p'); thresholdNote.className='threshold-note'; card.appendChild(thresholdNote);
    const empty = document.createElement('p'); empty.className='empty'; card.appendChild(empty);
    chartRoot.appendChild(card);
    plots[metric.key] = {card, canvas, empty, roomReadings, cursor, timeLabel, thresholdNote};
    canvas.tabIndex = 0;
    canvas.setAttribute('aria-describedby', 'chart-help');
    function inspect(event) {
      if (!timeline) return;
      const bounds = canvas.getBoundingClientRect();
      const fraction = (event.clientX - bounds.left - LEFT) / (bounds.width - LEFT - RIGHT);
      selectTime(timeline.from + Math.max(0, Math.min(1, fraction)) * (timeline.now - timeline.from));
    }
    canvas.addEventListener('pointermove', inspect);
    canvas.addEventListener('pointerdown', inspect);
    canvas.addEventListener('pointerleave', event => {
      if (event.pointerType === 'mouse') selectTime(null);
    });
    canvas.addEventListener('blur', event => {
      if (event.relatedTarget?.id !== 'live') selectTime(null);
    });
    canvas.addEventListener('keydown', event => {
      if (event.key === 'Escape') selectTime(null);
      if (!timeline || !['ArrowLeft','ArrowRight'].includes(event.key)) return;
      event.preventDefault();
      const step = event.key === 'ArrowLeft' ? -INTERVAL : INTERVAL;
      selectTime(Math.max(timeline.from, Math.min(timeline.now, (selectedTime ?? timeline.now) + step)));
    });
  }
  document.getElementById('range').addEventListener('change', () => { selectedTime = null; drawAll(); });
  document.getElementById('live').addEventListener('click', () => selectTime(null));
  window.addEventListener('resize', drawAll);
  document.getElementById('clear-history').addEventListener('click', clearHistory);
  restoreHistory();
  drawAll();
  pollAll();
  setInterval(pollAll, INTERVAL);
}

// Use the same CO₂ transition thresholds as the firmware LED, with pale colors
// so dark text stays readable. Offline or unavailable readings remain neutral.
function co2Background(co2, thresholds) {
  if (!(co2 > 0) || !thresholds ||
      !['good','elevated','high','ventilate'].every(key => Number.isFinite(thresholds[key])) ||
      !(thresholds.good < thresholds.elevated && thresholds.elevated <= thresholds.high && thresholds.high < thresholds.ventilate)) return '';
  const green = [212, 239, 218], yellow = [255, 239, 174], red = [255, 210, 204];
  const mix = (a,b,t) => `rgb(${a.map((v,i) => Math.round(v + (b[i]-v)*t)).join(', ')})`;
  if (co2 < thresholds.good) return mix(green,green,0);
  if (co2 < thresholds.elevated) return mix(green,yellow,(co2-thresholds.good)/(thresholds.elevated-thresholds.good));
  if (co2 < thresholds.high) return mix(yellow,yellow,0);
  if (co2 < thresholds.ventilate) return mix(yellow,red,(co2-thresholds.high)/(thresholds.ventilate-thresholds.high));
  return mix(red,red,0);
}

function updateCard(room) {
  const current = state[room.id], card = cards[room.id], data = current.online ? current.data : null;
  const status = card.querySelector('.status');
  status.hidden = current.online;
  status.className = 'status offline';
  status.textContent = '● OFFLINE';
  if (supports(room, 'co2')) card.querySelector('.co2-reading').textContent = `${format(metricValue(data, {key:'co2'}))} ppm`;
  card.querySelector('.temperature').textContent = `${format(data?.temp,1)} °C`;
  card.querySelector('.humidity').textContent = `${format(data?.hum,0)} %`;
  card.style.setProperty('--sensor-background', current.online ? co2Background(metricValue(data, {key:'co2_smooth'}), data?.co2_thresholds) : '');
}

// Sort numerically by IPv4 octets; unconfigured rooms stay after known addresses.
function sortSensorCards() {
  const root = document.getElementById('rooms');
  const ordered = [...ROOMS].sort((a,b) => {
    const left = state[a.id].address, right = state[b.id].address;
    if (!left || !right) return left ? -1 : right ? 1 : 0;
    const l = left.split('.').map(Number), r = right.split('.').map(Number);
    for (let i=0; i<4; i++) if (l[i] !== r[i]) return l[i]-r[i];
    return 0;
  });
  if (ordered.some((room,i) => root.children[i] !== cards[room.id]))
    for (const room of ordered) root.appendChild(cards[room.id]);
}

async function poll(room) {
  const current = state[room.id];
  if (current.pending) return;
  current.pending = true;
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 6000);
  try {
    const response = await fetch(`/cgi-bin/indoor-data?room=${encodeURIComponent(room.id)}`, {cache:'no-store', signal:controller.signal});
    const address = response.headers.get('X-Logger-IP');
    if (address && /^(?:\d{1,3}\.){3}\d{1,3}$/.test(address) && address.split('.').every(part => Number(part) <= 255)) {
      const link = cards[room.id].querySelector('.sensor-address');
      link.textContent = address; link.href = `http://${address}/`; link.hidden = false;
      if (current.address !== address) { current.address = address; sortSensorCards(); }
    }
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    const data = await response.json();
    if (!data || data.device !== room.id) throw new Error('Unexpected logger identity');
    const now = Date.now();
    data.abs_hum = absoluteHumidity(data);
    if (room.id === 'ktemp') data.heating = heatingSample(data);
    current.data = data; current.lastSeen = now; current.online = true;
    current.history.push({time:now, data:chartData(data)});
  } catch (_) {
    current.online = false;
    current.history.push({time:Date.now(), data:null});
  } finally {
    clearTimeout(timeout);
    const cutoff = Date.now() - MAX_HISTORY;
    current.history = current.history.filter(point => point.time >= cutoff);
    if (!historyLoading) saveHistory([{room:room.id, ...current.history.at(-1)}]);
    showHistory();
    current.pending = false;
    updateCard(room); drawAll();
  }
}
function pollAll() { for (const room of ROOMS) poll(room); }

// Use one time axis for every visible chart, including rooms with gaps.
function drawAll() {
  if (frame) return;
  frame = requestAnimationFrame(() => {
    frame = null;
    const now = Date.now(), cutoff = now - Number(document.getElementById('range').value);
    const series = ROOMS.filter(room => state[room.id].visible).map(room => ({
      room, points: state[room.id].history.filter(point => point.time >= cutoff)
    }));
    const from = Math.max(cutoff, Math.min(now - 60000, ...series.map(s => s.points[0]?.time ?? now)));
    timeline = {now, from};
    for (const metric of METRICS) {
      const plot = plots[metric.key];
      plot.series = series.filter(({room}) => supports(room, metric.key));
      if (!plot.card.hidden) drawChart(metric);
    }
    selectTime(selectedTime < from ? null : selectedTime);
  });
}

// Rounded ticks with a minimum span keep nearly constant sensors readable.
function chartBounds(metric, values) {
  const low = Math.min(...values), high = Math.max(...values);
  const mid = (low + high) / 2;
  const span = Math.max(metric.span ?? 4, (high - low) * 1.16);
  const base = 10 ** Math.floor(Math.log10(span / 4));
  const step = [1, 2, 2.5, 5, 10].find(n => n * base >= span / 4) * base;
  let min = Math.floor((mid - span / 2) / step) * step;
  let max = Math.ceil((mid + span / 2) / step) * step;
  if (['co2','hum','abs_hum','lux','heap'].includes(metric.key) && low >= 0) min = Math.max(0, min);
  if (metric.key === 'hum' && high <= 100) max = Math.min(100, max);
  return {min, max, step};
}

const THRESHOLD_KEYS = ['good','elevated','high','ventilate'];
function thresholdGroups(series) {
  const groups = [];
  for (const entry of series) {
    const t = state[entry.room.id].data?.co2_thresholds;
    if (!t || !THRESHOLD_KEYS.every(key => Number.isFinite(t[key]) && t[key] > 0) ||
        !(t.good < t.elevated && t.elevated <= t.high && t.high < t.ventilate)) continue;
    const values = THRESHOLD_KEYS.map(key => t[key]);
    let group = groups.find(item => item.values.every((value,i) => value === values[i]));
    if (!group) { group = {values, rooms:[]}; groups.push(group); }
    group.rooms.push(entry.room);
  }
  return groups;
}
// Find the first poll after the cursor without scanning two days of samples.
function afterTime(points, time) {
  let lo = 0, hi = points.length;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    if (points[mid].time <= time) lo = mid + 1;
    else hi = mid;
  }
  return lo;
}

// The closest recorded sample is shown only within one polling interval. Failed
// polls remain gaps, rather than borrowing a reading from an earlier time.
function nearestSample(points, time, metric) {
  const i = afterTime(points, time);
  const next = points[i];
  let nearest = points[i-1];
  // Motion lanes only use observations at or before the cursor.
  if (metric.max !== 1 && next && (!nearest || next.time - time < time - nearest.time))
    nearest = next;
  if (!nearest || Math.abs(nearest.time - time) > INTERVAL * (metric.max === 1 ? 1.6 : 1)) return null;
  const value = metricValue(nearest.data, metric);
  return value === null ? null : {time:nearest.time, value};
}

// Move the cursor and update the numbers without repainting the canvases.
function selectTime(time) {
  if (!timeline) return;
  selectedTime = time;
  const {now, from} = timeline;
  const fraction = (time - from) / (now - from);
  document.getElementById('live').disabled = time === null;
  for (const metric of METRICS) {
    const plot = plots[metric.key];
    if (plot.card.hidden) continue;
    const {cursor, canvas, roomReadings, series} = plot;
    cursor.hidden = time === null || !series.length;
    if (!cursor.hidden) {
      cursor.style.left = (LEFT + fraction * (canvas.clientWidth - LEFT - RIGHT)) + 'px';
      cursor.classList.toggle('flip', fraction > 0.65);
      plot.timeLabel.textContent = (now - from >= 86400000 ? dayClock : preciseClock).format(time);
    }
    if (metric.key === 'heating') {
      const sample = time === null
        ? (state.ktemp.online ? state.ktemp.data.heating : null)
        : heatingAt(series[0]?.points ?? [], time);
      for (const {id} of HEATING) {
        const cell = roomReadings[id], value = sample?.[id];
        cell.reading.hidden = !series.length;
        cell.value.textContent = typeof value === 'number' ? format(value, id === 'slope' ? 3 : 1) : value ?? '—';
      }
      continue;
    }
    for (const [id, cell] of Object.entries(roomReadings)) cell.reading.hidden = !state[id].visible;
    for (const {room, points} of series) {
      const current = state[room.id];
      const value = time === null
        ? metricValue(current.online ? current.data : null, metric)
        : nearestSample(points, time, metric)?.value;
      const digits = ['co2','wifi_rssi'].includes(metric.key) ? 0 : 1;
      roomReadings[room.id].value.textContent = value == null ? '—' :
        metric.max === 1 ? (value ? 'Yes' : 'No') : format(value, digits);
    }
  }
}

// Discrete states hold from their observation until the next poll or a gap.
function heatingAt(points, time) {
  const point = points[afterTime(points, time) - 1];
  return point && time - point.time <= INTERVAL * 1.6 ? point.data?.heating ?? null : null;
}

function drawHeating(ctx, points, xFor, now, top, bottom, right) {
  const tempBottom = bottom - 110, zero = tempBottom + 36;
  const peak = Math.max(0.01, ...points.map(p => Math.abs(p.data?.heating?.slope ?? 0)));
  const slopeY = v => zero - 26 * v / peak;
  ctx.save();
  ctx.fillStyle = '#506677';
  for (const [text,y] of [[format(peak,3),zero-26],['°C/min',zero],[format(-peak,3),zero+26],['Relay',bottom-30],['Mode',bottom-10]])
    ctx.fillText(text, LEFT-6, y, LEFT-8);
  ctx.beginPath(); ctx.moveTo(LEFT,zero); ctx.lineTo(right,zero); ctx.stroke();
  points.forEach(({time,data}, i) => {
    const h = data?.heating;
    if (!h) return;
    const end = Math.min(points[i+1]?.time ?? now, time + INTERVAL * 1.6);
    const x = xFor(time), width = xFor(end)-x;
    if (h.demand) {
      ctx.fillStyle = h.demand === 'permit' ? '#f5ae453d' : '#80b4dc38';
      ctx.fillRect(x, top, width, tempBottom-top);
    }
    if (h.relay) {
      ctx.fillStyle = h.relay === 'on' ? '#345fa8' : '#dde5ec';
      ctx.fillRect(x, bottom-36, width, 12);
    }
    if (h.mode) {
      ctx.fillStyle = h.mode === 'active' ? '#217663' : '#dde5ec';
      ctx.fillRect(x, bottom-16, width, 12);
    }
  });
  drawLine(ctx, points, xFor, slopeY, HEATING[2].color, d => d?.heating?.slope);
  ctx.restore();
  return tempBottom;
}

function drawChart(metric) {
  const {canvas, empty, thresholdNote, series} = plots[metric.key];
  const {now, from} = timeline;
  const width = canvas.clientWidth, height = canvas.clientHeight;
  if (!width || !height) return;
  const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.round(width * ratio);
  canvas.height = Math.round(height * ratio);
  const ctx = canvas.getContext('2d');
  if (!ctx) return;
  ctx.scale(ratio, ratio);
  const top = 14, right = width - RIGHT, heating = metric.key === 'heating';
  let bottom = height - 29;
  const xFor = t => LEFT + (t - from) / (now - from) * (right - LEFT);
  const values = [];
  for (const {points} of series) for (const point of points) {
    if (heating) {
      const h = point.data?.heating;
      if (h?.actual != null) values.push(h.actual);
      if (h?.preset != null) values.push(h.preset);
    } else {
      const value = metricValue(point.data, metric);
      if (value !== null) values.push(value);
    }
  }
  empty.textContent = values.length ? '' : series.length ? 'Waiting for data' :
    ROOMS.some(room => state[room.id].visible) ? 'Unavailable on selected devices' : 'Select a room to see its data';
  thresholdNote.textContent = '';
  if (!values.length) return;

  ctx.font = '12px system-ui, sans-serif';
  ctx.textBaseline = 'middle';
  ctx.fillStyle = '#506677';
  ctx.strokeStyle = '#e0e8ee';
  const ticks = Math.max(2, Math.floor((right - LEFT) / 95));
  const formatter = now - from >= 86400000 ? dayClock :
    now - from < ticks * 60000 ? preciseClock : clock;
  for (let i = 0; i <= ticks; i++) {
    const t = from + (now - from) * i / ticks, x = xFor(t);
    ctx.textAlign = i === 0 ? 'left' : i === ticks ? 'right' : 'center';
    ctx.fillText(formatter.format(t), x, height - 10);
    ctx.beginPath(); ctx.moveTo(x, top); ctx.lineTo(x, bottom); ctx.stroke();
  }
  ctx.textAlign = 'right';
  if (metric.max === 1) {
    // Each colored interval starts at an observed high. Missing polls stay blank.
    const rowHeight = (bottom - top) / series.length;
    series.forEach(({room, points}, row) => {
      const y = top + rowHeight * (row + 0.5);
      const h = Math.min(rowHeight * 0.55, 34);
      ctx.fillStyle = room.color;
      ctx.fillText(room.label, LEFT - 6, y, LEFT - 6);
      points.forEach((point, i) => {
        const value = metricValue(point.data, metric);
        if (value === null) return;
        const end = Math.min(points[i+1]?.time ?? now, point.time + INTERVAL * 1.6);
        const x = xFor(point.time);
        ctx.fillStyle = value ? room.color : '#e5edf2';
        ctx.fillRect(Math.floor(x), y - h/2, Math.max(1, Math.ceil(xFor(end)) - Math.floor(x)), h);
      });
    });
    thresholdNote.textContent = 'Color indicates motion · Gray indicates no motion · Gaps indicate missing data';
    return;
  }

  if (heating) {
    bottom = drawHeating(ctx, series[0].points, xFor, now, top, bottom, right);
    thresholdNote.textContent = 'Amber = permit · Pale blue = inhibit · Blue = relay on · Green = active · Gray = off or idle · Gaps = unknown. Relay feedback can lag and does not indicate burner operation.';
  }
  const {min, max, step} = chartBounds(metric, values);
  const yFor = v => bottom - (v - min) / (max - min) * (bottom - top);
  for (let tick = min; tick <= max; tick += step) {
    const y = yFor(tick);
    ctx.beginPath(); ctx.moveTo(LEFT, y); ctx.lineTo(right, y); ctx.stroke();
    ctx.fillText(String(+tick.toFixed(3)), LEFT - 7, y);
  }
  if (metric.key === 'co2') {
    const groups = thresholdGroups(series);
    thresholdNote.textContent = groups.length ? 'LED thresholds (ppm) · ' + groups.map(group =>
      (groups.length > 1 ? group.rooms.map(room => room.label).join(', ') + ': ' : '') +
      group.values.join(' / ')).join(' · ') : '';
    ctx.save();
    ctx.setLineDash([5,4]);
    for (const group of groups) {
      ctx.strokeStyle = groups.length === 1 ? '#af7929' : group.rooms[0].color;
      for (const threshold of group.values) {
        if (threshold < min || threshold > max) continue;
        const y = yFor(threshold);
        ctx.beginPath(); ctx.moveTo(LEFT,y); ctx.lineTo(right,y); ctx.stroke();
      }
    }
    ctx.restore();
  }

  if (heating) {
    const points = series[0].points;
    drawLine(ctx, points, xFor, yFor, HEATING[1].color, d => d?.heating?.preset, true);
    drawLine(ctx, points, xFor, yFor, HEATING[0].color, d => d?.heating?.actual);
  } else {
    for (const {room, points} of series)
      drawLine(ctx, points, xFor, yFor, room.color, d => metricValue(d, metric));
  }
}

function drawLine(ctx, points, xFor, yFor, color, read, stepped = false) {
  const gap = INTERVAL * (stepped ? 1.6 : 2);
  ctx.setLineDash(stepped ? [6,4] : []);
  ctx.strokeStyle = ctx.fillStyle = color;
  ctx.lineWidth = 2;
  ctx.lineJoin = ctx.lineCap = 'round';
  ctx.beginPath();
  let last = null;
  for (const point of points) {
    const value = read(point.data);
    if (value == null) { last = null; continue; }
    const x = xFor(point.time), y = yFor(value);
    if (!last || point.time - last.time > gap) {
      ctx.moveTo(x, y);
      ctx.lineTo(x, y);
    } else {
      if (stepped) ctx.lineTo(x, last.y);
      ctx.lineTo(x, y);
    }
    last = {x, y, time:point.time};
  }
  ctx.stroke();
  if (last) {
    ctx.beginPath(); ctx.arc(last.x, last.y, 3.5, 0, 2*Math.PI); ctx.fill();
    ctx.strokeStyle = '#fff'; ctx.lineWidth = 1; ctx.stroke();
  }
}
setup();
