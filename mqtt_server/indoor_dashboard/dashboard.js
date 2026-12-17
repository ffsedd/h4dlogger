'use strict';

const ROOMS = [
  {id:'playroom', label:'Playroom', color:'#007a72'},
  {id:'bedroom', label:'Bedroom', color:'#465bb7'},
  {id:'kitchen', label:'Kitchen', color:'#bc532e'}
];
const METRICS = [
  {key:'co2', label:'Carbon dioxide', unit:'ppm', baselineMin:400, baselineMax:2500},
  {key:'temp', label:'Temperature', unit:'°C', baselineMin:10, baselineMax:30},
  {key:'hum', label:'Humidity', unit:'%', baselineMin:20, baselineMax:80},
  {key:'pres', label:'Pressure', unit:'hPa', baselineMin:900, baselineMax:1100},
  {key:'lux', label:'Light', unit:'lx', baselineMin:0, baselineMax:150},
  {key:'pir_motion', label:'PIR motion', unit:'0 / 1', min:0, max:1},
  {key:'radar_motion', label:'Radar motion', unit:'0 / 1', min:0, max:1},
  {key:'wifi_rssi', label:'Wi-Fi signal', unit:'dBm', baselineMin:-100, baselineMax:-20},
  {key:'cpu_temp', label:'CPU temperature', unit:'°C', baselineMin:20, baselineMax:60},
  {key:'heap', label:'Free heap', unit:'KiB', value:v=>v/1024}
];
const DEFAULT_HIDDEN_CHARTS = new Set(['pres','lux','radar_motion','wifi_rssi','cpu_temp','heap']);
const INTERVAL = 10000;
const MAX_HISTORY = 60 * 60 * 1000;
const state = Object.fromEntries(ROOMS.map(room => [room.id, {history:[], data:null, lastSeen:null, online:false, pending:false, visible:true, address:null}]));
const cards = {};
const plots = {};
const format = (value, digits=0) => typeof value === 'number' && Number.isFinite(value) ? value.toFixed(digits) : '—';
const clock = t => new Date(t).toLocaleTimeString([], {hour:'2-digit', minute:'2-digit'});
// The firmware uses zero when CO₂ or pressure is unavailable.
function metricValue(data, metric) {
  // Older IndoorAQ nodes still expose the legacy sensor-specific keys.
  const legacyKeys = {pir_motion:'am312_motion', radar_motion:'ld1020_motion'};
  const raw = data?.[metric.key] ?? data?.[legacyKeys[metric.key]];
  if (typeof raw !== 'number' || !Number.isFinite(raw)) return null;
  if ((metric.key === 'co2' || metric.key === 'pres') && raw <= 0) return null;
  return metric.value ? metric.value(raw) : raw;
}

function setup() {
  const roomRoot = document.getElementById('rooms');
  const legend = document.getElementById('legend');
  for (const room of ROOMS) {
    const card = document.createElement('article');
    card.className = 'room-card';
    card.style.setProperty('--room', room.color);
    card.innerHTML = `<div class="card-top"><div class="sensor-identity"><div class="room-name"><span class="dot"></span>${room.label}</div><a class="sensor-address" hidden></a></div><span class="status waiting">CHECKING</span></div><div class="card-readings"><span class="co2-reading" aria-label="Carbon dioxide">— ppm</span><span class="separator" aria-hidden="true">|</span><span class="temperature" aria-label="Temperature">— °C</span><span class="separator" aria-hidden="true">|</span><span class="humidity" aria-label="Humidity">— %</span></div>`;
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
    for (const room of ROOMS) {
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
    const tooltip = document.createElement('div'); tooltip.className='chart-tooltip'; tooltip.hidden=true;
    plot.append(canvas,tooltip); card.appendChild(plot);
    const thresholdNote = document.createElement('p'); thresholdNote.className='threshold-note'; card.appendChild(thresholdNote);
    const empty = document.createElement('p'); empty.className='empty'; empty.textContent='Waiting for data'; card.appendChild(empty);
    chartRoot.appendChild(card); plots[metric.key] = {canvas, empty, roomReadings, tooltip, thresholdNote, hoverX:null};
    canvas.addEventListener('pointermove', event => {
      const bounds = canvas.getBoundingClientRect();
      plots[metric.key].hoverX = (event.clientX - bounds.left) * canvas.clientWidth / bounds.width;
      drawChart(metric, Number(document.getElementById('range').value));
    });
    canvas.addEventListener('pointerleave', () => {
      plots[metric.key].hoverX = null; tooltip.hidden = true;
      drawChart(metric, Number(document.getElementById('range').value));
    });
  }
  document.getElementById('range').addEventListener('change', drawAll);
  window.addEventListener('resize', drawAll);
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
  const current = state[room.id], card = cards[room.id], data = current.data;
  const status = card.querySelector('.status');
  status.hidden = current.online;
  status.className = 'status offline';
  status.textContent = '● OFFLINE';
  card.querySelector('.co2-reading').textContent = `${format(metricValue(data, {key:'co2'}))} ppm`;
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
    current.data = data; current.lastSeen = now; current.online = true;
    current.history.push({time:now, data});
  } catch (_) {
    current.online = false;
    current.history.push({time:Date.now(), data:null});
  } finally {
    clearTimeout(timeout);
    const cutoff = Date.now() - MAX_HISTORY;
    current.history = current.history.filter(point => point.time >= cutoff);
    current.pending = false;
    updateCard(room); drawAll();
  }
}
function pollAll() { for (const room of ROOMS) poll(room); }

function drawAll() {
  const range = Number(document.getElementById('range').value);
  for (const metric of METRICS) drawChart(metric, range);
}
// Baseline bounds are always visible; expand them to include outlying readings.
function chartBounds(metric, values) {
  if (metric.min !== undefined) return [metric.min, metric.max];
  let min = Math.min(...values), max = Math.max(...values);
  if (metric.baselineMin !== undefined) {
    min = Math.min(metric.baselineMin, min);
    max = Math.max(metric.baselineMax, max);
  } else {
    const pad = Math.max((max-min)*0.12, Math.abs(max)*0.01, 0.5);
    min -= pad; max += pad;
  }
  if (max === min) max = min + 1;
  return [min, max];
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
// The closest recorded sample is shown only within one polling interval. Failed
// polls remain gaps, rather than borrowing a reading from an earlier time.
function nearestSample(points, time, metric) {
  let nearest = null, distance = Infinity;
  for (const point of points) {
    const d = Math.abs(point.time-time);
    if (d < distance) { nearest = point; distance = d; }
  }
  if (!nearest || distance > INTERVAL) return null;
  const value = metricValue(nearest.data, metric);
  return value === null ? null : {time:nearest.time, value};
}
const preciseClock = t => new Date(t).toLocaleTimeString([], {hour:'2-digit', minute:'2-digit', second:'2-digit'});
function hoverText(series, time, metric) {
  const lines = [`Near ${preciseClock(time)}`];
  for (const entry of series) {
    const sample = nearestSample(entry.points, time, metric);
    const digits = ['temp','hum','pres','lux','cpu_temp','heap'].includes(metric.key) ? 1 : 0;
    const value = sample ? (metric.max === 1 ? (sample.value ? 'Yes' : 'No') : `${format(sample.value,digits)} ${metric.unit}`) : '—';
    lines.push(`${entry.room.label}: ${value}${sample ? ` (${preciseClock(sample.time)})` : ''}`);
  }
  return lines.join('\n');
}
function drawChart(metric, range) {
  const {canvas, empty, roomReadings, tooltip, thresholdNote} = plots[metric.key];
  for (const room of ROOMS) {
    const current = state[room.id], cell = roomReadings[room.id];
    cell.reading.hidden = !current.visible;
    const value = current.online ? metricValue(current.data, metric) : null;
    if (value === null) {
      cell.value.textContent = '—';
    } else if (metric.max === 1) {
      cell.value.textContent = value ? 'Yes' : 'No';
    } else {
      const digits = ['temp','hum','pres','lux','cpu_temp','heap'].includes(metric.key) ? 1 : 0;
      cell.value.textContent = format(value, digits);
    }
  }
  const width = canvas.clientWidth, height = canvas.clientHeight;
  if (!width || !height) return;
  const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.round(width * ratio); canvas.height = Math.round(height * ratio);
  const ctx = canvas.getContext('2d'); if (!ctx) return;
  ctx.scale(ratio,ratio); ctx.clearRect(0,0,width,height);
  const now = Date.now(), cutoff = now - range;
  const series = ROOMS.filter(room => state[room.id].visible).map(room => ({room, points:state[room.id].history.filter(point => point.time >= cutoff)}));
  const values = [];
  for (const entry of series) for (const point of entry.points) {
    const value = metricValue(point.data, metric);
    if (value !== null) values.push(value);
  }
  const groups = metric.key === 'co2' ? thresholdGroups(series) : [];
  const allThresholds = groups.flatMap(group => group.values);
  thresholdNote.textContent = groups.length ? 'LED thresholds (green→yellow / yellow / yellow→red / red, ppm): ' + groups.map(group =>
    `${groups.length > 1 ? group.rooms.map(room => room.label).join(', ') + ': ' : ''}${group.values.join(' / ')}`).join(' · ') : '';
  const left=55, right=12, top=10, bottom=24;
  const plotWidth = Math.max(1,width-left-right), plotHeight = Math.max(1,height-top-bottom);
  ctx.font='13px system-ui, sans-serif'; ctx.fillStyle='#42566a'; ctx.strokeStyle='#dbe3ea'; ctx.lineWidth=1;
  if (!values.length) {
    tooltip.hidden = true;
    empty.textContent = series.length ? 'Waiting for data' : 'Select a room to see its data';
    ctx.beginPath(); ctx.moveTo(left,top+plotHeight); ctx.lineTo(width-right,top+plotHeight); ctx.stroke();
    return;
  }
  empty.textContent='';
  const [min, max] = chartBounds(metric, values.concat(allThresholds));
  const points = series.flatMap(entry => entry.points.filter(point => point.data));
  const earliest = points.length ? Math.min(...points.map(point => point.time)) : now;
  const from = Math.max(cutoff, Math.min(earliest, now-60000));
  const xFor = t => left + Math.max(0,Math.min(1,(t-from)/(now-from)))*plotWidth;
  const yFor = v => top+(1-(v-min)/(max-min))*plotHeight;
  const decimals = max-min < 10 && metric.max === undefined ? 1 : 0;
  ctx.textAlign='right'; ctx.textBaseline='middle';
  const steps = metric.max === 1 ? 1 : 3;
  for (let i=0;i<=steps;i++) {
    const value = min+(max-min)*i/steps, y=yFor(value);
    ctx.beginPath(); ctx.moveTo(left,y); ctx.lineTo(width-right,y); ctx.stroke();
    ctx.fillText(value.toFixed(decimals),left-6,y);
  }
  // Shared thresholds use amber lines. If rooms differ, room-colored lines
  // and the note below the chart identify which configuration each line uses.
  ctx.save(); ctx.setLineDash([4,4]); ctx.lineWidth=1;
  for (const group of groups) {
    ctx.strokeStyle = groups.length === 1 ? '#b88842' : group.rooms[0].color;
    for (const threshold of group.values) {
      const y = yFor(threshold);
      ctx.beginPath(); ctx.moveTo(left,y); ctx.lineTo(width-right,y); ctx.stroke();
    }
  }
  ctx.restore();
  ctx.textBaseline='alphabetic'; ctx.textAlign='left'; ctx.fillText(clock(from),left,height-3);
  ctx.textAlign='right'; ctx.fillText(clock(now),width-right,height-3);
  for (const entry of series) {
    ctx.strokeStyle=entry.room.color; ctx.lineWidth=2.1; ctx.beginPath(); let active=false, last=null;
    for (const point of entry.points) {
      const value = metricValue(point.data, metric);
      if (value === null) { active=false; continue; }
      const x=xFor(point.time), y=yFor(value);
      if (!active) {ctx.moveTo(x,y);active=true;} else if (metric.max === 1) {ctx.lineTo(x,yFor(last));ctx.lineTo(x,y);} else ctx.lineTo(x,y);
      last=value;
    }
    ctx.stroke();
    const latest = entry.points[entry.points.length-1];
    const value = metricValue(latest?.data, metric);
    if (value !== null) {
      ctx.fillStyle=entry.room.color;
      ctx.beginPath(); ctx.arc(xFor(latest.time),yFor(value),2.5,0,2*Math.PI); ctx.fill();
    }
  }
  const hoverX = plots[metric.key].hoverX;
  if (hoverX !== null && hoverX >= left && hoverX <= width-right) {
    const time = from + (hoverX-left)/plotWidth*(now-from);
    tooltip.textContent = hoverText(series,time,metric); tooltip.hidden = false;
    ctx.save(); ctx.strokeStyle='#506677'; ctx.lineWidth=1; ctx.setLineDash([3,3]);
    ctx.beginPath(); ctx.moveTo(hoverX,top); ctx.lineTo(hoverX,top+plotHeight); ctx.stroke(); ctx.restore();
  } else tooltip.hidden = true;
}
setup();
