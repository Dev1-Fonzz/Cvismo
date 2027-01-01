/* SPDX-License-Identifier: MIT
   Shared state, server polling and navigation. */
'use strict';
const $ = (s) => document.querySelector(s);
const KEEP = 512, ROWS = 120;
const S = {status: null, system: null, tab: 'overview', source: 'live', frames: [], water: [], history: {motion: [], rssi: []}};
const csi = {next: 0, busy: false};

async function api(path, method = 'GET', body) {
  const res = await fetch(path, {method, headers: {'X-Cvismo': '1'}, body: body && JSON.stringify(body)});
  const data = await res.json().catch(() => ({}));
  if (!res.ok) throw new Error(data && data.error || t('Ralat') + ' ' + res.status);
  return data;
}
let sayTimer;
const say = (text) => {
  $('#msg').textContent = t(text);
  clearTimeout(sayTimer);
  sayTimer = setTimeout(() => { $('#msg').textContent = ''; }, 5000);
};
async function run(fn, done) {
  say('Memproses...');
  try { await fn(); say(done || ''); return true; } catch (e) { say(e.message); return false; }
}
function el(tag, text, cls) {
  const n = document.createElement(tag);
  if (text !== undefined) n.textContent = text;
  if (cls) n.className = cls;
  return n;
}
function button(label, action, cls) {
  const b = el('button', t(label), cls);
  b.type = 'button';
  b.addEventListener('click', action);
  return b;
}
function table(node, rows, head) {
  const line = (cells, tag) => { const tr = el('tr'); tr.append(...cells.map((c) => { const td = el(tag); if (c instanceof Node) td.append(c); else td.textContent = String(c); return td; })); return tr; };
  node.replaceChildren(...(head ? [line(head.map(t), 'th')] : []), ...rows.map((r) => line(r, 'td')));
}
function listTable(box, rows, head, none) {
  if (!rows.length) return box.replaceChildren(el('p', t(none), 'note'));
  const tb = el('table');
  table(tb, rows, head);
  box.replaceChildren(tb);
}
function download(name, text, type) {
  const a = el('a');
  a.href = URL.createObjectURL(new Blob([text], {type}));
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}
const stamp = () => new Date().toISOString().slice(0, 19).replace(/[:T]/g, '-');
/* Browser storage is a convenience only; it may be blocked. */
const keep = {
  get(k) { try { return JSON.parse(localStorage.getItem('cvismo.' + k)); } catch (e) { return null; } },
  set(k, v) { try { localStorage.setItem('cvismo.' + k, JSON.stringify(v)); return true; } catch (e) { return false; } }
};

/* ---- frames shown by the laboratory and the sandbox ---- */
function clearView() {
  S.frames = [];
  S.water = [];
  Lab.reset();
}
function showFrame(f) {
  const p = Analysis.parse(f.iq);
  p.ms = f.ms;
  p.rssi = f.rssi;
  S.frames.push(p);
  if (S.frames.length > KEEP) S.frames.shift();
  S.water.unshift(Array.from(p.norm, (v) => v / 2));
  if (S.water.length > ROWS) S.water.pop();
}
/* Label for the data currently drawn: live, recorded or unavailable. */
function sourceState() {
  if (S.source === 'recorded') return ['DIRAKAM', 'e'];
  return S.status && S.status.quality && S.status.quality.level > 0 ? ['LANGSUNG', 'm'] : ['TIADA DATA', 'x'];
}
function redraw(fresh) {
  const [text, cls] = sourceState();
  document.querySelectorAll('.source').forEach((n) => { n.textContent = t(text); n.className = 'source ' + cls; });
  if (S.tab === 'lab') Lab.draw(fresh);
  if (S.tab === 'sandbox') Sandbox.update(fresh);
}

/* ---- polling ---- */
let pollTimer, tick = 0, scanned = false;
async function poll() {
  clearTimeout(pollTimer);
  if (document.hidden && !Sessions.recording()) { pollTimer = setTimeout(poll, 2000); return; }
  try {
    const asked = performance.now();
    S.status = await api('/api/status');
    S.latency = Math.round(performance.now() - asked);
    const st = S.status;
    $('#conn').textContent = t('Bersambung');
    $('#conn').dataset.off = '';
    $('#wifiError').textContent = st.wifiError ? t(st.wifiError) : '';
    $('#setup').hidden = st.provisioned;
    $('#login').hidden = !st.provisioned || st.authed;
    $('#app').hidden = $('#guardBtn').hidden = !st.authed;
    if (st.authed) {
      Views.render();
      if (tick++ % 3 === 0) {
        S.system = await api('/api/system');
        $('#ver').textContent = 'v' + S.system.version;
        Views.renderSystem();
        await Views.loadEvents();
        await Sandbox.loadFromDevice();
      }
    }
    if (!st.provisioned && !scanned) { scanned = true; Views.scanNetworks($('#setup')); }
  } catch (e) {
    $('#conn').textContent = t('Terputus');
    $('#conn').dataset.off = '1';
    if (S.status && S.status.quality) S.status.quality.level = 0;    /* never show stale data as live */
  }
  pollTimer = setTimeout(poll, 1000);
}

async function pollCsi() {
  const authed = S.status && S.status.authed;
  if (authed && !csi.busy && (Sessions.recording() || !document.hidden)) {
    csi.busy = true;
    try {
      const r = await api('/api/csi?since=' + csi.next);
      if (r.next < csi.next) { csi.next = 0; if (S.source === 'live') clearView(); }   /* device restarted */
      else {
        r.frames.forEach(([seq, ms, rssi, noise, iq]) => {
          const f = {seq, ms, rssi, noise, iq};
          Sessions.feed(f);
          if (S.source === 'live') showFrame(f);
        });
        csi.next = r.next;
      }
      if (S.source === 'live') redraw(r.frames.length > 0);
    } catch (e) { /* the status poll reports the connection */ }
    csi.busy = false;
  }
  setTimeout(pollCsi, 400);
}

function openTab(name) {
  S.tab = name;
  document.querySelectorAll('nav button').forEach((b) => b.classList.toggle('on', b.dataset.tab === name));
  document.querySelectorAll('main > section').forEach((s) => { s.hidden = s.id !== name; });
  if (!S.status || !S.status.authed) return;
  Views.render();
  if (S.system) Views.renderSystem();
  redraw(true);
}
