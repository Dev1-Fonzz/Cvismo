/* SPDX-License-Identifier: MIT
   Overview, live monitor, radio, devices, diagnostics, system and forms. */
'use strict';
const Views = (() => {
  const ACTIVITY = ['Kosong', 'Diam', 'Perlahan', 'Jalan'];
  const ENTITY = ['Tiada entiti', 'Manusia', 'Mesin berkala', 'Ruang berubah', 'Tidak dikenal pasti'];
  const QUALITY = ['Tiada data', 'Lemah', 'Sederhana', 'Baik'];
  let guard = false, audio = null, lastBeep = 0, touched = false, pairing = null;
  const linkName = (id) => id ? t('Nod') + ' ' + id : t('Utama');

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

  function cell(label, value, unit) {
    const d = el('div'), dd = el('dd', value);
    if (unit && value !== '--') dd.append(el('small', unit));
    d.append(el('dt', t(label)), dd);
    return d;
  }

  function render() {
    const st = S.status, links = st.links, q = st.quality, ph = st.physics;
    const self = links.find((l) => l.id === 0), live = q.level > 0;
    const present = links.filter((l) => l.presence), fall = links.some((l) => l.fall);
    const known = live && self && self.calibrated;
    const top = [1, 4, 2, 3, 0].find((e) => links.some((l) => l.entity === e));
    const headline = !live ? 'Tiada data CSI' : fall ? 'Mungkin jatuh' : st.calibrating ? 'Kalibrasi' : !known ? 'Sedang belajar' : ENTITY[top];
    const sub = !live ? t('Tiada bingkai daripada router') : st.calibrating ? st.calibrating + ' ' + t('s lagi, kosongkan kawasan') :
      !known ? st.learned + '/60 s, ' + t('perlukan suasana tenang') : present.length + '/' + links.length + ' ' + t('pautan mengesan');
    $('#headline').textContent = t(headline);
    $('#sub').textContent = sub;
    $('#hero').dataset.state = !known ? 'none' : fall ? 'alert' : present.length ? 'found' : 'idle';

    const h = S.history;
    h.motion.push(live && self ? self.motion : 0);
    h.rssi.push(live ? q.rssi : -100);
    [h.motion, h.rssi].forEach((a) => { if (a.length > 180) a.shift(); });

    if (S.tab === 'overview') {
      $('#kpi').replaceChildren(cell('Kualiti', t(QUALITY[q.level])), cell('Aktiviti', known ? t(ACTIVITY[self.activity]) : '--'),
        cell('Nafas', known && self.bpm ? self.bpm.toFixed(0) : '--', '/min'), cell('RSSI', live ? q.rssi : '--', 'dBm'),
        cell('Bingkai', live ? q.fps.toFixed(0) : '--', '/s'), cell('nRF24', st.radio ? t('Dikesan') : t('Tiada')));
      listTable($('#links'), links.map((l) => [linkName(l.id), t(l.calibrated ? ENTITY[l.entity] : 'Belajar'), live || l.id ? l.rssi.toFixed(0) + ' dBm' : '--']),
        ['Pautan', 'Keadaan', 'RSSI'], 'Tiada pautan aktif');
      const hours = st.hours.map((v) => Math.max(0, v));
      if (st.hours.every((v) => v < 0)) Charts.empty($('#cHours'), t('Belum ada data'));
      else Charts.plot($('#cHours'), {xmin: -23.5, xmax: 0.5, xlabel: t('jam lalu'), ymin: 0, ymax: 100, ylabel: '%',
        bars: {x: hours.map((_, i) => i - 23), y: hours, width: 1}});
    }
    if (S.tab === 'live') {
      $('#kpiLive').replaceChildren(cell('SNR', live ? ph[8] : '--', 'dB'), cell('Gerakan', live && self ? self.motion.toFixed(3) : '--'),
        cell('Hingar tenang', known && self.noise ? self.noise.toFixed(3) : '--'),
        cell('Yakin nafas', known && self.bpm ? (self.confidence * 100).toFixed(0) : '--', '%'),
        cell('Umur data', q.ageMs >= 0 ? q.ageMs : '--', 'ms'), cell('Dibuang', q.dropped + q.rejected));
      const x = h.motion.map((_, i) => i - h.motion.length + 1);
      const limit = known && self.noise ? self.noise * 1.35 : 0;
      Charts.plot($('#cMotion'), {xmin: -180, xmax: 0, xlabel: t('saat'), ymin: 0, ymax: Math.max(0.02, limit * 1.5, ...h.motion),
        ylabel: t('sisihan'), series: [{x, y: h.motion}], lines: limit ? [{y: limit, label: t('ambang'), colour: '#d29922'}] : []});
      Charts.plot($('#cRssi'), {xmin: -180, xmax: 0, xlabel: t('saat'), ymin: -100, ymax: -20, ylabel: 'dBm', series: [{x, y: h.rssi, colour: '#3fb950'}]});
      const na = (ok, v) => ok ? v : '--';
      table($('#physics'), [
        [t('Pelemahan berbanding tenang'), na(known, ph[0].toFixed(1) + ' dB')],
        [t('Perubahan multipath'), na(known, ph[1].toFixed(3))],
        [t('Beza corak saluran'), na(known, ph[3].toFixed(3))],
        [t('Kadar turun naik'), na(live, ph[2].toFixed(1) + ' Hz')],
        [t('Sebaran lengah (anggaran)'), na(live, ph[4] < 50 ? '< 50 ns' : ph[4].toFixed(0) + ' ns')],
        [t('Faktor K (anggaran)'), na(live, ph[5].toFixed(0) + ' dB')],
        [t('Kelajuan (anggaran)'), na(live && ph[6] > 0, ph[6].toFixed(1) + ' m/s')]]);
    }
    if (S.tab === 'live') {
      const sure = known && self.certainty !== undefined;
      table($('#intel'), [[t('Skor kualiti isyarat'), live ? q.score + ' / 100' : '--'],
        [t('Perubahan berbanding had'), sure ? (self.anomaly * 100).toFixed(0) + ' %' : '--'],
        [t('Keyakinan keputusan'), sure ? self.certainty + ' / 100' : '--'],
        [t('Lonjakan mustahil ditolak'), q.outliers]]);
      if (!touched) { $('#threshold').value = st.threshold; $('#thresholdText').textContent = st.threshold + '%'; }
    }
    if (S.tab === 'radio') {
      table($('#geometry'), links.map((l) => {
        const d = Model.rssiMetres(l.rssi);
        return [linkName(l.id), d.toFixed(0) + ' m', (d / 2).toFixed(0) + '-' + (d * 2).toFixed(0) + ' m', (100 * Model.fresnelRadius(d)).toFixed(0) + ' cm'];
      }), ['Pautan', 'Jarak', 'Julat', 'Jejari Fresnel']);
    }
    $('#calib').disabled = !!st.calibrating;
    alarm(live && (present.length > 0 || fall));
  }

  async function loadEvents() {
    if (S.tab !== 'live' && S.tab !== 'radio') return;
    const r = await api('/api/events');
    const names = ['Kosong semula', 'Kehadiran', 'Mungkin jatuh', 'Nod disambung', 'Nod terputus'];
    const rows = (list) => list.slice().reverse().map(([at, node, type]) => [t(names[type]), linkName(node),
      new Date(Date.now() - (r.now - at) * 1000).toLocaleTimeString()]);
    const head = ['Kejadian', 'Pautan', 'Masa'];
    if (S.tab === 'live') listTable($('#events'), rows(r.events.slice(-10)), head, 'Belum ada kejadian');
    else listTable($('#nodeHistory'), rows(r.events.filter((e) => e[2] > 2)), head, 'Belum ada kejadian');
  }

  function renderSystem() {
    const st = S.status, sy = S.system, q = st.quality;
    const kb = (v) => Math.round(v / 1024) + ' KB';
    if (S.tab === 'diagnostics') {
      table($('#health'), [
        [t('Beban CPU teras 0 / 1'), sy.cpu && sy.cpu.length ? sy.cpu.join(' % / ') + ' %' : '--'],
        [t('Memori bebas / terendah'), kb(st.heap) + ' / ' + kb(sy.minHeap)],
        [t('Baris gilir CSI (kini / puncak / saiz)'), sy.queue ? [sy.queue.waiting, sy.queue.peak, sy.queue.size].join(' / ') : '--'],
        [t('Bingkai CSI'), q.fps.toFixed(1) + ' /s'], [t('Bingkai diterima'), q.frames],
        [t('Dibuang (baris gilir)'), q.dropped], [t('Ditolak (format)'), q.rejected], [t('Lonjakan mustahil ditolak'), q.outliers],
        [t('Storan tetapan'), sy.store ? sy.store.used + ' / ' + sy.store.total : '--'],
        [t('But sebab: kuasa / perisian / ralat / watchdog / voltan'), sy.resets ? [sy.resets.power, sy.resets.software, sy.resets.panic, sy.resets.watchdog, sy.resets.brownout].join(' / ') : '--'],
        [t('RSSI WiFi'), q.level ? q.rssi + ' dBm' : '--'], ['nRF24L01', t(st.radio ? 'Dikesan' : 'Tiada')],
        [t('Masa hidup'), Math.floor(st.uptime / 3600) + ' h ' + Math.floor(st.uptime % 3600 / 60) + ' m'], [t('But terakhir'), t(sy.reset)]]);
      const warn = [];
      if (sy.minHeap < 40000) warn.push('Memori bebas pernah rendah');
      if ((sy.tasks || []).some((k) => k.stackFree < 512)) warn.push('Tindanan tugas hampir penuh');
      if (q.dropped > q.frames / 20) warn.push('Banyak bingkai dibuang');
      if (!q.level) warn.push('Tiada CSI daripada router');
      else if (q.rssi < -75) warn.push('Isyarat WiFi lemah');
      if (['Ralat perisian', 'Watchdog', 'Voltan jatuh'].includes(sy.reset)) warn.push('But terakhir tidak normal');
      $('#verdict').textContent = warn.length ? warn.map(t).join(' · ') : t('Tiada amaran');
      $('#verdict').dataset.ok = warn.length ? '' : '1';
      const net = sy.network || {};
      table($('#netdiag'), [[t('Get laluan'), net.gateway || '--'], [t('Topeng rangkaian'), net.netmask || '--'],
        [t('Terputus sejak but'), net.disconnects ?? '--'], [t('Kod sebab terakhir'), net.lastReason || '--'],
        [t('Saluran'), sy.channel || '--'], [t('Masa balas dashboard'), S.latency ? S.latency + ' ms' : '--']]);
      listTable($('#tasks'), (sy.tasks || []).map((k) => [k.name, k.stackFree + ' B']), ['Tugas', 'Tindanan bebas minimum'], 'Tiada data');
    }
    if (S.tab === 'system') {
      table($('#info'), [
        [t('Alamat'), 'http://' + st.host + '.local'], ['IP', st.wifi ? st.ip : '192.168.4.1'], [t('Rangkaian'), st.ssid],
        ['WiFi', t(st.wifi ? 'Bersambung' : st.recovery ? 'Hotspot pemulihan' : 'Terputus')],
        [t('Saluran / BSSID'), sy.channel ? sy.channel + ' / ' + sy.bssid : '--'],
        [t('Cip'), sy.chip + ' rev ' + sy.revision + ', ' + sy.cores + ' ' + t('teras') + ', ' + sy.cpuMhz + ' MHz'],
        ['Flash', sy.flash / 1048576 + ' MB'], [t('Versi firmware'), sy.version],
        [t('Slot / keadaan OTA'), (sy.slot || '--') + ' / ' + (sy.otaState || '--')]]);
    }
    if (S.tab !== 'radio') return;
    const rs = sy.radioStatus || {};
    table($('#radioTable'), [[t('Status'), t(rs.ready ? 'Dikesan' : 'Tiada')], [t('Saluran radio'), rs.ready ? rs.channel + ' (' + (2400 + rs.channel) + ' MHz)' : '--'],
      [t('Paket dihantar / gagal'), (rs.sent ?? '--') + ' / ' + (rs.failed ?? '--')], [t('Paket ditolak (main semula)'), rs.refused ?? '--']]);
    listTable($('#nodes'), sy.nodes.map((n) => [n.id, n.received, n.lost, n.fps + '/s', n.retries, n.failed, n.age + ' s']),
      ['Nod', 'Terima', 'Hilang', 'CSI', 'Ulang', 'Gagal', 'Umur'], 'Tiada laporan nod');
    if (!sy.spectrum) {
      Charts.empty($('#cRf'), t('nRF24L01 tidak dikesan pada peranti utama'));
      Charts.empty($('#cChan'), t('Perlu nRF24L01'));
      $('#rfNote').textContent = '';
      return;
    }
    Charts.plot($('#cRf'), {xmin: 2400, xmax: 2525, xlabel: 'MHz', ymin: 0, ymax: 100, ylabel: t('% imbasan'), bars: {x: sy.spectrum.map((_, i) => 2400 + i), y: sy.spectrum, width: 1}});
    const chan = Analysis.wifiChannels(sy.spectrum);
    Charts.plot($('#cChan'), {xmin: 0.5, xmax: 13.5, xlabel: t('saluran'), ymin: 0, ymax: Math.max(10, ...chan), ylabel: t('% purata'), bars: {x: chan.map((_, i) => i + 1), y: chan, width: 1}});
    const best = [1, 6, 11].reduce((a, b) => chan[b - 1] < chan[a - 1] ? b : a);
    $('#rfNote').textContent = sy.sweeps + ' ' + t('imbasan') + '. ' + t('Saluran paling lengang antara 1, 6 dan 11 di lokasi nRF24:') + ' ' + best;
  }

  /* ---- device credentials and pairing ---- */
  async function loadPairing() {
    pairing = await api('/api/pair');
    const gateway = pairing.role === 'gateway';
    $('#pairGateway').hidden = !gateway;
    $('#pairNode').hidden = gateway;
    if (gateway && document.activeElement !== $('#radioChannel')) $('#radioChannel').value = pairing.channel;
  }
  function tab(name) {
    if (name === 'radio') loadPairing().then(loadEvents).catch((e) => say(e.message));
    if (name === 'live') loadEvents().catch((e) => say(e.message));
    if (name === 'firmware') Firmware.load();
    if (name !== 'radio') $('#pairCode').hidden = true;
    if (name !== 'system') $('#apPass').textContent = '--';
  }
  function initSecurity() {
    $('#threshold').addEventListener('input', (e) => { touched = true; $('#thresholdText').textContent = e.target.value + '%'; });
    $('#thresholdSave').addEventListener('click', async () => {
      await run(() => api('/api/settings', 'POST', {threshold: +$('#threshold').value}), 'Disimpan');
      touched = false;
    });
    $('#apShow').addEventListener('click', () => run(async () => { await loadPairing(); $('#apPass').textContent = pairing.apPassword; }));
    $('#pairShow').addEventListener('click', () => run(async () => { await loadPairing(); $('#pairCode').textContent = pairing.code; $('#pairCode').hidden = false; }));
    $('#pairNew').addEventListener('click', () => {
      const channel = Number($('#radioChannel').value);
      if (!Number.isInteger(channel) || channel < 0 || channel > 83) return say('Nilai di luar julat');
      if (confirm(t('Semua nod perlu dipasangkan semula. Teruskan?'))) run(() => api('/api/pair', 'POST', {channel}), 'Disimpan. Cvismo dimulakan semula.');
    });
    $('#pairJoin').addEventListener('click', () => run(() => api('/api/pair', 'POST', {code: $('#joinCode').value.trim()}), 'Disimpan. Cvismo dimulakan semula.'));
  }

  /* ---- forms ---- */
  function pick(form, ssid) {
    form.elements.ssid.value = ssid;
    form.querySelector('.picked').textContent = ssid || t('tiada');
  }
  async function scanNetworks(form) {
    const box = form.querySelector('.nets'), again = form.querySelector('.rescan'), manual = form.querySelector('.manual');
    box.replaceChildren(el('p', t('Mengimbas...'), 'note'));
    again.disabled = true;
    try {
      const rows = (await api('/api/scan')).map((n) => {
        const b = el('button');
        b.type = 'button';
        b.disabled = !n.secure;
        b.append(el('span', n.ssid), el('span', 'ch ' + n.channel), el('span', n.secure ? n.rssi + ' dBm' : t('terbuka, tidak disokong')));
        b.addEventListener('click', () => {
          box.querySelectorAll('button').forEach((o) => o.classList.toggle('on', o === b));
          manual.hidden = true;
          pick(form, n.ssid);
          form.elements.wifiPassword.focus();
        });
        return b;
      });
      const other = button('Rangkaian tersembunyi', () => { manual.hidden = false; pick(form, ''); manual.querySelector('input').focus(); });
      box.replaceChildren(...rows, other);
    } catch (e) {
      box.replaceChildren(el('p', t('Imbasan gagal') + ': ' + e.message, 'note'));
    }
    again.disabled = false;
  }

  async function loadDevices(start) {
    if (start) await api('/api/devices', 'POST');
    const r = await api('/api/devices');
    $('#scan').textContent = r.scanning ? t('Mengimbas...') : r.devices.length + ' ' + t('peranti');
    listTable($('#devices2'), r.devices.map((d) => [d.ip, d.mac]), ['IP', 'MAC'], 'Tekan Imbas');
    if (r.scanning) setTimeout(() => loadDevices().catch((e) => say(e.message)), 1500);
  }

  function init() {
    initSecurity();
    document.querySelectorAll('.rescan').forEach((b) => b.addEventListener('click', () => scanNetworks(b.closest('form'))));
    document.querySelectorAll('.ssidText').forEach((i) => i.addEventListener('input', () => pick(i.closest('form'), i.value)));
    const role = $('#setup').elements.role, nodeField = $('#setup').elements.nodeId.parentElement;
    const syncRole = () => { nodeField.hidden = $('#pairField').hidden = role.value === '0'; };
    role.addEventListener('change', syncRole);
    syncRole();
    $('#setup').addEventListener('submit', (e) => {
      e.preventDefault();
      const f = Object.fromEntries(new FormData(e.target));
      if (!f.ssid) return say('Pilih rangkaian WiFi dahulu');
      f.role = Number(f.role);
      f.nodeId = f.role ? Number(f.nodeId) : 0;
      if (f.role && !f.pairCode.trim()) return say('Masukkan kod pasangan daripada peranti utama');
      if (!f.role) delete f.pairCode;
      const url = 'http://' + (f.nodeId ? 'cvismo-' + f.nodeId : 'cvismo') + '.local';
      run(() => api('/api/setup', 'POST', f), t('Disimpan. Sambung ke WiFi rumah, kemudian buka') + ' ' + url);
    });
    $('#login').addEventListener('submit', async (e) => {
      e.preventDefault();
      if (await run(() => api('/api/login', 'POST', {password: e.target.password.value}))) { e.target.reset(); poll(); }
    });
    $('#wifi').addEventListener('submit', (e) => {
      e.preventDefault();
      const f = Object.fromEntries(new FormData(e.target));
      if (!f.ssid) return say('Pilih rangkaian WiFi dahulu');
      if (confirm(t('Tukar WiFi dan mulakan semula?') + ' ' + f.ssid)) run(() => api('/api/wifi', 'POST', f), 'Disimpan. Cvismo dimulakan semula.');
    });
    /* Configuration backup: what the user made. Passwords never leave the device. */
    $('#backupBtn').addEventListener('click', () => download('cvismo-backup-' + stamp() + '.json',
      JSON.stringify({schema: 'cvismo.backup.v1', environment: Sandbox.getEnv(), references: Lab.getReferences()}), 'application/json'));
    $('#restore').addEventListener('change', async (e) => {
      const file = e.target.files[0];
      e.target.value = '';
      if (!file) return;
      let data = null;
      try { data = file.size < 500000 ? JSON.parse(await file.text()) : null; } catch (x) { data = null; }
      const env = data && data.schema === 'cvismo.backup.v1' ? Model.cleanEnv(data.environment) : null;
      if (!env) return say('Fail sandaran tidak sah');
      if (!confirm(t('Ganti persekitaran dan rujukan dalam pelayar ini?'))) return;
      Sandbox.setEnv(env);
      Lab.setReferences(Array.isArray(data.references) ? data.references : []);
      say('Dipulihkan. Tekan Simpan ke peranti di tab 3D jika mahu.');
    });
    $('#report').addEventListener('click', () => {
      if (!S.status || !S.system) return say('Tiada data');
      const {ssid, ...status} = S.status, {bssid, ...system} = S.system;    /* leave network names out */
      download('cvismo-diagnostik-' + stamp() + '.json', JSON.stringify({at: new Date().toISOString(), status, system}, null, 1), 'application/json');
    });
    $('#devScan').addEventListener('click', () => loadDevices(true).catch((e) => say(e.message)));
    $('#calib').addEventListener('click', () => {
      if (confirm(t('Kosongkan kawasan selama 60 saat. Mula kalibrasi?'))) run(() => api('/api/calibrate', 'POST'), 'Kalibrasi bermula');
    });
    $('#guardBtn').addEventListener('click', () => {
      guard = !guard;
      if (guard) { audio = audio || new AudioContext(); audio.resume(); }
      $('#guardBtn').classList.toggle('on', guard);
      say(guard ? 'Penggera aktif' : 'Penggera dimatikan');
    });
    $('#logout').addEventListener('click', () => run(() => api('/api/logout', 'POST')).then(poll));
  }

  return {init, render, renderSystem, loadEvents, scanNetworks, tab};
})();
