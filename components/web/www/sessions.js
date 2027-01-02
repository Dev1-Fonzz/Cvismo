/* SPDX-License-Identifier: MIT
   Recording, playback, import, export and comparison of CSI sessions. */
'use strict';
const Sessions = (() => {
  const LIMIT = 30000;                       /* frames held by all sessions together */
  const list = [];
  let active = null, playing = null, playTimer = null, nextId = 1;
  const total = () => list.reduce((n, s) => n + s.frames.length, 0);
  const seconds = (s) => s.frames.length > 1 ? (s.frames[s.frames.length - 1].ms - s.frames[0].ms) / 1000 : 0;

  function feed(f) {
    if (!active) return;
    const last = active.frames[active.frames.length - 1];
    if (last && f.seq > last.seq + 1) active.lost += f.seq - last.seq - 1;
    active.frames.push(f);
    if (total() >= LIMIT) { stopRecording(); say('Had 30000 bingkai dicapai. Eksport atau padam sesi.'); }
    showRecording();
  }
  function showRecording() {
    $('#recInfo').textContent = active ? active.frames.length + ' ' + t('bingkai') + ', ' + active.lost + ' ' + t('hilang') + ', ' + t('merakam') :
      total() + ' / ' + LIMIT + ' ' + t('bingkai dalam pelayar');
    const megabytes = list.reduce((n, s) => n + s.frames.length, 0) * 330 / 1048576;
    $('#usage').textContent = list.length + ' ' + t('sesi') + ' · ' + t('anggaran') + ' ' + megabytes.toFixed(1) + ' MB · ' + (100 * total() / LIMIT).toFixed(0) + '% ' + t('daripada had');
    $('#usageBar').value = 100 * total() / LIMIT;
    $('#recBtn').textContent = t(active ? 'Henti' : 'Mula rakam');
  }
  /* Sessions are kept in this browser (IndexedDB). Losing it is possible, so
     the panel says when saving is unavailable. */
  let db = null;
  function openStore() {
    return new Promise((done) => {
      try {
        const req = indexedDB.open('cvismo', 1);
        req.onupgradeneeded = () => req.result.createObjectStore('sessions', {keyPath: 'id'});
        req.onsuccess = () => done(req.result);
        req.onerror = () => done(null);
      } catch (e) { done(null); }
    });
  }
  function persist(session, remove) {
    if (!db) return;
    try {
      const tx = db.transaction('sessions', 'readwrite');
      if (remove) tx.objectStore('sessions').delete(session.id);
      else tx.objectStore('sessions').put(session);
      tx.onerror = tx.onabort = () => say('Sesi tidak dapat disimpan dalam pelayar. Eksport fail.');
    } catch (e) { say('Sesi tidak dapat disimpan dalam pelayar. Eksport fail.'); }
  }
  async function restore() {
    db = await openStore();
    if (!db) { $('#storeNote').textContent = t('Pelayar ini tidak menyimpan sesi. Eksport sebelum menutup.'); return; }
    const req = db.transaction('sessions').objectStore('sessions').getAll();
    req.onsuccess = () => {
      req.result.forEach((s) => { if (!list.some((x) => x.id === s.id)) list.push(s); nextId = Math.max(nextId, s.id + 1); });
      showRecording();
      refresh();
    };
  }
  function stopRecording() {
    if (active) persist(active);
    active = null;
    showRecording();
    refresh();
  }
  function startRecording() {
    if (total() >= LIMIT) return say('Had 30000 bingkai dicapai. Eksport atau padam sesi.');
    stopPlayback();
    nextId = Math.max(nextId + 1, Date.now());   /* unique across tabs */
    active = {id: nextId, name: $('#recName').value.trim() || 'sesi-' + stamp(), label: $('#recLabel').value.trim(),
      env: Sandbox.envName(), expId: Experiments.current(), notes: '', started: new Date().toISOString(), lost: 0, frames: []};
    list.push(active);
    showRecording();
    refresh();
  }

  /* ---- playback ---- */
  function step() {
    const p = playing;
    if (!p || p.paused) return;
    const frames = p.session.frames, speed = +$('#playSpeed').value;
    p.clock += 100 * speed;
    let fed = 0;
    while (p.index < frames.length && frames[p.index].ms - frames[0].ms <= p.clock) { showFrame(frames[p.index++]); fed++; }
    progress();
    redraw(fed > 0);
    if (p.index >= frames.length) { p.paused = true; progress(); }
  }
  function progress() {
    if (!playing) return;
    const n = playing.session.frames.length;
    $('#seek').value = Math.round(1000 * playing.index / n);
    $('#playInfo').textContent = playing.session.name + ' · ' + playing.index + ' / ' + n + ' ' + t('bingkai') +
      (playing.session.frames[playing.index - 1] ? ' · RSSI ' + playing.session.frames[playing.index - 1].rssi + ' dBm' : '');
    $('#playBtn').textContent = t(playing.paused ? 'Main' : 'Jeda');
  }
  function play(session) {
    if (!session.frames.length) return say('Sesi kosong');
    if (session === active) stopRecording();
    clearInterval(playTimer);
    S.source = 'recorded';
    clearView();
    playing = {session, index: 0, clock: 0, paused: false};
    playTimer = setInterval(step, 100);
    $('#player').hidden = false;
    progress();
    redraw(true);
  }
  function seek(fraction) {
    const frames = playing.session.frames, at = Math.floor(fraction * (frames.length - 1));
    clearView();
    for (let i = Math.max(0, at - KEEP); i <= at; i++) showFrame(frames[i]);
    playing.index = at + 1;
    playing.clock = frames[at].ms - frames[0].ms;
    progress();
    redraw(true);
  }
  function stopPlayback() {
    clearInterval(playTimer);
    playing = null;
    $('#player').hidden = true;
    if (S.source === 'recorded') { S.source = 'live'; clearView(); redraw(true); }
  }

  /* ---- list, export and comparison ---- */
  function summary(s) {
    const parsed = s.frames.map((f) => Object.assign(Analysis.parse(f.iq), {ms: f.ms}));
    const spectra = [], motion = [];
    for (let end = 128; end <= parsed.length; end += 64) {
      const sp = Analysis.spectrum(parsed.slice(end - 128, end));
      if (sp) spectra.push(sp);
      motion.push(Model.motion(parsed.slice(Math.max(0, end - 128), end)));
    }
    const power = spectra.length ? spectra[0].power.map((_, k) => spectra.reduce((a, sp) => a + sp.power[k], 0) / spectra.length) : null;
    const fs = spectra.length ? spectra.reduce((a, sp) => a + sp.fs, 0) / spectra.length : 0;
    const peak = power ? power.indexOf(Math.max(...power.slice(1))) * fs / 128 : 0;
    const avg = (a) => a.length ? a.reduce((x, y) => x + y, 0) / a.length : 0;
    return {frames: s.frames.length, seconds: seconds(s), rssi: avg(s.frames.map((f) => f.rssi)), motion: avg(motion), peak,
      power, fs, amp: parsed.length ? Analysis.statistics(parsed).mean : null};
  }
  function compare() {
    const a = list.find((s) => s.id === +$('#cmpA').value), b = list.find((s) => s.id === +$('#cmpB').value);
    if (!a || !b || !a.frames.length || !b.frames.length) return say('Pilih dua sesi yang mempunyai bingkai');
    const x = summary(a), y = summary(b);
    table($('#cmpTable'), [['bingkai', 'frames', 0], ['tempoh (s)', 'seconds', 1], ['RSSI purata (dBm)', 'rssi', 1], ['turun naik purata', 'motion', 3], ['frekuensi dominan (Hz)', 'peak', 2]]
      .map(([label, key, digits]) => [t(label), x[key].toFixed(digits), y[key].toFixed(digits)]), ['Metrik', 'A', 'B']);
    if (x.amp && y.amp) Charts.plot($('#cCmpAmp'), {xmin: -26, xmax: 26, xlabel: 'subcarrier', ymin: 0, ymax: Math.max(2, ...x.amp, ...y.amp), ylabel: t('amplitud relatif'),
      series: [{x: Analysis.SUB, y: x.amp}, {x: Analysis.SUB, y: y.amp, colour: '#d29922'}]});
    const db = (p) => p.map((v) => 10 * Math.log10(v + 1e-9));
    if (x.power && y.power) Charts.plot($('#cCmpSpec'), {xmin: 0, xmax: Math.max(x.fs, y.fs) / 2, xlabel: 'Hz', ymin: -40, ymax: 20, ylabel: 'dB',
      series: [{x: x.power.map((_, k) => k * x.fs / 128), y: db(x.power)}, {x: y.power.map((_, k) => k * y.fs / 128), y: db(y.power), colour: '#d29922'}]});
    else Charts.empty($('#cCmpSpec'), t('Perlu 128 bingkai setiap sesi'));
  }

  const fileName = (s, ext) => s.name.replace(/[^\w.-]+/g, '-') + '.' + ext;
  function refresh() {
    const only = $('#expFilter').value && Number($('#expFilter').value);
    listTable($('#sessions'), list.filter((s) => !only || s.expId === only).map((s) => {
      const actions = el('span', undefined, 'actions');
      actions.append(button('Main', () => play(s)), button('Butiran', () => Experiments.edit(s)),
        button('JSONL', () => download(fileName(s, 'jsonl'), Model.toJsonl(s), 'application/x-ndjson')),
        button('CSV', () => download(fileName(s, 'csv'), Model.toCsv(s, Analysis.parse, Analysis.SUB), 'text/csv')),
        button('JSON', () => download(fileName(s, 'json'), Model.toJson(s), 'application/json')),
        button('Padam', () => {
          if (!confirm(t('Padam sesi ini?') + ' ' + s.name)) return;
          if (s === active) active = null;
          if (playing && playing.session === s) stopPlayback();
          list.splice(list.indexOf(s), 1);
          persist(s, true);
          if ($('#detail').dataset.id === String(s.id)) $('#detail').hidden = true;
          showRecording();
          refresh();
        }));
      return [s.name, s.label || '--', Experiments.nameOf(s.expId) || '--', s.env || '--', s.frames.length, s.lost, actions];
    }), ['Nama', 'Label', 'Eksperimen', 'Persekitaran', 'Bingkai', 'Hilang', 'Tindakan'], 'Belum ada rakaman');
    ['#cmpA', '#cmpB'].forEach((id, i) => {
      const box = $(id), old = box.value;
      box.replaceChildren(...list.map((s) => { const o = el('option', s.name); o.value = s.id; return o; }));
      box.value = list.some((s) => String(s.id) === old) ? old : (list[Math.min(i, list.length - 1)] || {}).id || '';
    });
  }

  /* Used by the experiment panel. add() refuses a copy of a session already here. */
  function add(session) {
    if (total() + session.frames.length > LIMIT) { say('Had 30000 bingkai dicapai. Eksport atau padam sesi.'); return false; }
    if (list.some((s) => s.name === session.name && s.started === session.started && s.frames.length === session.frames.length)) return false;
    nextId = Math.max(nextId + 1, Date.now());
    list.push(Object.assign(session, {id: nextId}));
    persist(session);
    refresh();
    showRecording();
    return true;
  }
  function update(id, changes) {
    const s = list.find((x) => x.id === id);
    if (!s) return;
    Object.assign(s, changes);
    persist(s);
    refresh();
  }

  async function importFile(file) {
    if (file.size > 20e6) return say('Fail terlalu besar (maksimum 20 MB)');
    const {session, problems} = Model.fromFile(await file.text(), file.name);
    if (!session.frames.length) return say('Tiada bingkai sah dalam fail');
    if (total() + session.frames.length > LIMIT) return say('Had 30000 bingkai dicapai. Eksport atau padam sesi.');
    nextId = Math.max(nextId + 1, Date.now());
    list.push(Object.assign(session, {id: nextId}));
    persist(session);
    refresh();
    showRecording();
    const notes = problems.map((p) => p.kind === 'checksum' ? t('semakan integriti tidak sepadan') : p.count + ' ' + t('baris tidak sah diabaikan'));
    say(notes.length ? t('Diimport') + ': ' + notes.join(', ') : 'Diimport');
  }

  function init() {
    $('#recBtn').addEventListener('click', () => active ? stopRecording() : startRecording());
    $('#playBtn').addEventListener('click', () => {
      if (!playing) return;
      if (playing.index >= playing.session.frames.length) return play(playing.session);
      playing.paused = !playing.paused;
      progress();
    });
    $('#liveBtn').addEventListener('click', stopPlayback);
    $('#seek').addEventListener('input', (e) => { if (playing) seek(e.target.value / 1000); });
    $('#import').addEventListener('change', (e) => { const f = e.target.files[0]; if (f) importFile(f).catch((x) => say(x.message)); e.target.value = ''; });
    $('#cmpBtn').addEventListener('click', compare);
    window.addEventListener('beforeunload', (e) => { if (active || (!db && total())) { e.preventDefault(); e.returnValue = ''; } });
    /* keep a running recording safe against a closed tab */
    setInterval(() => { if (active) persist(active); }, 10000);
    restore();
    showRecording();
    refresh();
  }

  return {init, feed, refresh, add, update, all: () => list, recording: () => !!active};
})();
