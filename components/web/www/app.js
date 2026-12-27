'use strict';
const $ = (s) => document.querySelector(s);
const ACTIVITY = ['Kosong', 'Diam', 'Perlahan', 'Jalan'];
const ENTITY = ['Tiada entiti', 'Manusia', 'Mesin berkala', 'Ruang berubah', 'Tidak dikenal pasti'];
/* Schematic only: the link between the router and each Cvismo unit, not a floor plan. */
const ROUTER = {t: 'router', x: 4, y: 9};
const UNITS = [{x: 15, y: 10}, {x: 10, y: 3}, {x: 10, y: 16}, {x: 16, y: 4}, {x: 16, y: 16}, {x: 4, y: 3}, {x: 4, y: 16}];
const INFO = {
  setup: ['Persediaan', 'Masukkan WiFi 2.4 GHz rumah sekali sahaja. Kata laluan admin melindungi dashboard (minimum 8 aksara).'],
  map: ['Paparan 3D', 'Gambaran pautan antara router dan Cvismo, bukan pelan rumah. Figura muncul bila manusia dikesan; ia simbol, bukan kedudukan atau bentuk badan sebenar. Figura baring bermakna mungkin jatuh. Loceng membunyikan penggera selagi halaman dibuka.'],
  physics: ['Fizik isyarat', 'Pelemahan: kehilangan kuasa berbanding keadaan tenang. Multipath: perubahan tidak sekata antara jalur frekuensi. Ayunan: kelajuan turun naik. Perubahan: beza corak daripada keadaan tenang.'],
  motion: ['Gerakan', 'Turun naik isyarat dalam 60 saat terakhir.'],
  spectrum: ['Spektrum CSI', 'Kekuatan relatif lapan jalur subcarrier daripada router.'],
  events: ['Sejarah', '32 kejadian terakhir sejak peranti dihidupkan.'],
  links: ['Pautan', 'Setiap peranti Cvismo ialah satu sudut pandangan. Cvismo belajar sendiri apabila suasana tenang.'],
  devices: ['Peranti pada router', 'Diimbas sendiri. Telefon yang tidur mungkin tidak muncul. Kedudukan peranti tidak dapat diketahui.'],
  system: ['Sistem', 'Tahan butang BOOT 5 saat untuk reset kilang.']
};
const trend = [];
let status = null, timer = null, guard = false, audio = null, lastBeep = 0, tick = 0, sayTimer;

async function api(path, method = 'GET', body) {
  const res = await fetch(path, {method, headers: {'X-Cvismo': '1'}, body: body && JSON.stringify(body)});
  const data = await res.json().catch(() => ({}));
  if (!res.ok) throw new Error(data.error || 'Ralat ' + res.status);
  return data;
}
const say = (text) => {
  $('#msg').textContent = text;
  clearTimeout(sayTimer);
  sayTimer = setTimeout(() => { $('#msg').textContent = ''; }, 3000);
};
async function run(fn, done) {
  say('Memproses...');
  try { await fn(); say(done || ''); } catch (e) { say(e.message); }
}
function el(tag, text, cls) {
  const n = document.createElement(tag);
  if (text !== undefined) n.textContent = text;
  if (cls) n.className = cls;
  return n;
}

async function poll() {
  clearTimeout(timer);
  try {
    status = await api('/api/status');
    $('#conn').textContent = 'Bersambung';
    $('#setup').hidden = status.provisioned;
    $('#login').hidden = !status.provisioned || status.authed;
    $('#app').hidden = !status.authed;
    if (status.authed) render();
  } catch (e) {
    $('#conn').textContent = 'Terputus';
  }
  timer = setTimeout(poll, 1000);
}

function meter(label, value, max, unit, digits) {
  const d = el('div', undefined, 'm'), bar = el('div', undefined, 'meter'), fill = el('b');
  fill.style.width = Math.min(100, Math.abs(value) / max * 100) + '%';
  bar.append(fill);
  const top = el('div');
  top.append(el('span', label), el('strong', value.toFixed(digits) + unit));
  d.append(top, bar);
  return d;
}

function drawArea(c, v, max) {
  const g = c.getContext('2d'), step = c.width / Math.max(1, v.length - 1);
  const y = (x) => c.height - 4 - x / max * (c.height - 12);
  g.clearRect(0, 0, c.width, c.height);
  g.beginPath();
  v.forEach((x, i) => i ? g.lineTo(i * step, y(x)) : g.moveTo(0, y(x)));
  g.strokeStyle = '#38e1ff'; g.lineWidth = 3; g.lineJoin = 'round'; g.stroke();
  g.lineTo((v.length - 1) * step, c.height); g.lineTo(0, c.height);
  const fill = g.createLinearGradient(0, 0, 0, c.height);
  fill.addColorStop(0, 'rgba(56,225,255,.35)'); fill.addColorStop(1, 'rgba(56,225,255,0)');
  g.fillStyle = fill; g.fill();
}

function drawScene() {
  if (!has3d) return;
  const units = status.links.map((l) => ({t: 'node', ...UNITS[l.id]}));
  const people = status.links.filter((l) => l.presence && (l.entity === 1 || l.fall)).map((l) => ({
    x: (ROUTER.x + UNITS[l.id].x) / 2 + 0.5 - 10, z: (ROUTER.y + UNITS[l.id].y) / 2 + 0.5 - 10,
    level: 0, pose: l.fall ? 3 : 0}));
  Scene.update([ROUTER, ...units], people);
}

/* Short beep while guard mode sees somebody. The page must stay open. */
function alarm(active) {
  if (!guard || !active || !audio || Date.now() - lastBeep < 3000) return;
  lastBeep = Date.now();
  const tone = audio.createOscillator(), gain = audio.createGain();
  tone.frequency.value = 880;
  gain.gain.setValueAtTime(0.2, audio.currentTime);
  gain.gain.exponentialRampToValueAtTime(0.001, audio.currentTime + 0.5);
  tone.connect(gain).connect(audio.destination);
  tone.start();
  tone.stop(audio.currentTime + 0.5);
}

async function loadEvents() {
  const r = await api('/api/events');
  const names = ['Kosong semula', 'Kehadiran', 'Mungkin jatuh'];
  $('#events').replaceChildren(...r.events.slice(-8).reverse().map(([t, node, type]) => {
    const row = el('div', undefined, 'entry t' + type);
    const when = new Date(Date.now() - (r.now - t) * 1000).toLocaleTimeString('ms-MY', {hour: '2-digit', minute: '2-digit'});
    row.append(el('i'), el('strong', names[type]), el('span', node ? 'Nod ' + node : 'Utama'), el('span', when));
    return row;
  }));
  if (!r.events.length) $('#events').append(el('p', 'Belum ada kejadian', 'note'));
}

async function loadDevices(start) {
  if (start) await api('/api/devices', 'POST');
  const r = await api('/api/devices');
  $('#scan').textContent = r.scanning ? 'Mengimbas...' : r.devices.length + ' peranti';
  $('#devices').replaceChildren(...r.devices.map((d) => {
    const row = el('div', undefined, 'entry');
    row.append(el('i'), el('strong', d.ip), el('span'), el('span', d.mac));
    return row;
  }));
  if (r.scanning) setTimeout(() => loadDevices().catch((e) => say(e.message)), 1500);
}

function render() {
  const links = status.links;
  const present = links.filter((l) => l.presence), fall = links.some((l) => l.fall);
  const self = links.find((l) => l.id === 0) || links[0];
  const top = [1, 4, 2, 3, 0].find((e) => links.some((l) => l.entity === e));
  $('#headline').textContent = fall ? 'Mungkin jatuh' : !links.length ? 'Menunggu data' : ENTITY[top];
  $('#hero').dataset.state = fall ? 'alert' : present.length ? 'found' : 'idle';
  $('#sub').textContent = !self ? '' : self.calibrated ? present.length + '/' + links.length + ' pautan' : 'Sedang belajar sendiri';
  $('#tBpm').textContent = self && self.bpm ? self.bpm.toFixed(0) : '--';
  $('#tAct').textContent = self ? ACTIVITY[self.activity] : '--';
  $('#tRssi').textContent = self ? self.rssi.toFixed(0) : '--';
  if (self) { trend.push(self.motion); if (trend.length > 60) trend.shift(); drawArea($('#trend'), trend, Math.max(0.01, ...trend)); }
  drawArea($('#spec'), status.spectrum, Math.max(2, ...status.spectrum));

  const ph = status.physics;
  $('#physics').replaceChildren(meter('Pelemahan', ph[0], 12, ' dB', 1), meter('Multipath', ph[1], 0.3, '', 2),
    meter('Ayunan', ph[2], 5, ' Hz', 1), meter('Perubahan', ph[3], 0.3, '', 2));
  $('#links').replaceChildren(...links.map((l) => {
    const d = el('div', undefined, 'link' + (l.presence ? ' on' : ''));
    d.append(el('i'), el('strong', l.id ? 'Nod ' + l.id : 'Utama'), el('span', ENTITY[l.entity]), el('span', l.rssi.toFixed(0) + ' dBm'));
    return d;
  }));
  const info = $('#info');
  info.replaceChildren();
  [['Alamat IP', status.ip], ['WiFi', status.wifi ? 'Bersambung' : 'Terputus'],
   ['nRF24L01', status.radio ? 'Dikesan' : 'Tiada'], ['Masa hidup', status.uptime + ' s'],
   ['Memori bebas', Math.round(status.heap / 1024) + ' KB']].forEach(([k, v]) => info.append(el('dt', k), el('dd', String(v))));
  drawScene();
  alarm(present.length > 0 || fall);
  if (++tick % 5 === 1) loadEvents().catch(() => {});
}

const has3d = (() => { try { return Scene.init($('#view')); } catch (e) { return false; } })();
if (!has3d) say('Pelayar ini tidak menyokong 3D (WebGL2)');
document.querySelectorAll('nav button').forEach((b) => b.addEventListener('click', () => {
  document.querySelectorAll('nav button').forEach((o) => o.classList.toggle('on', o === b));
  document.querySelectorAll('main section').forEach((s) => { s.hidden = s.id !== b.dataset.tab; });
  window.scrollTo(0, 0);
  if (b.dataset.tab === 'live' && status) drawScene();
  if (b.dataset.tab === 'system') loadDevices(true).catch((e) => say(e.message));
}));
document.addEventListener('click', (e) => {
  const b = e.target.closest('[data-info]');
  if (!b) return;
  const [title, text] = INFO[b.dataset.info];
  $('#sheetTitle').textContent = title;
  $('#sheetText').textContent = text;
  $('#sheet').hidden = false;
});
$('#sheet').addEventListener('click', (e) => { if (e.target.id === 'sheet' || e.target.id === 'sheetClose') $('#sheet').hidden = true; });

const role = $('#setup').elements.role;
const nodeField = $('#setup').elements.nodeId.parentElement;
const syncRole = () => { nodeField.hidden = role.value === '0'; };
role.addEventListener('change', syncRole);
syncRole();
$('#setup').addEventListener('submit', (e) => {
  e.preventDefault();
  const f = Object.fromEntries(new FormData(e.target));
  f.role = Number(f.role);
  f.nodeId = f.role ? Number(f.nodeId) : 0;
  run(() => api('/api/setup', 'POST', f), 'Disimpan. Sambung semula ke WiFi rumah, kemudian buka alamat IP peranti.');
});
$('#login').addEventListener('submit', (e) => {
  e.preventDefault();
  run(() => api('/api/login', 'POST', {password: e.target.password.value})).then(() => { e.target.reset(); poll(); });
});
$('#guardBtn').addEventListener('click', () => {
  guard = !guard;
  if (guard) { audio = audio || new AudioContext(); audio.resume(); }
  $('#guardBtn').classList.toggle('on', guard);
  say(guard ? 'Penggera aktif' : 'Penggera dimatikan');
});
$('#logout').addEventListener('click', () => run(() => api('/api/logout', 'POST')).then(poll));
poll();
