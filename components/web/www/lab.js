/* SPDX-License-Identifier: MIT
   Signal laboratory: CSI, frequency and environment workspaces. */
'use strict';
const Lab = (() => {
  const subAxis = {xmin: -26, xmax: 26, xlabel: 'subcarrier'};
  let workspace = 'csi', doppler = [], slow = 0;
  let references = keep.get('references') || [];

  function reset() { doppler = []; slow = 0; }

  function drawCsi(last, window) {
    const st = Analysis.statistics(window);
    Charts.plot($('#cAmp'), {...subAxis, ymin: 0, ymax: Math.max(2, ...st.max), ylabel: t('amplitud relatif'),
      band: {x: Analysis.SUB, lo: st.min, hi: st.max}, series: [{x: Analysis.SUB, y: st.mean}]});
    Charts.plot($('#cPhase'), {...subAxis, ymin: -Math.PI, ymax: Math.PI, ylabel: 'radian', series: [{x: Analysis.SUB, y: Analysis.phase(last)}]});
    Charts.heatmap($('#cWater'), S.water, {...subAxis, rows: ROWS, ymin: -ROWS, ymax: 0, ylabel: t('bingkai')});
    Charts.plot($('#cStd'), {...subAxis, ymin: 0, ymax: Math.max(0.1, ...st.std), ylabel: t('sisihan'), bars: {x: Analysis.SUB, y: st.std, width: 1}});
    const pdp = Analysis.delayProfile(last);
    Charts.plot($('#cPdp'), {xmin: -200, xmax: 600, xlabel: t('kelewatan (ns)'), ymin: -40, ymax: 0, ylabel: 'dB', series: [{x: pdp.map((_, i) => (i - 4) * 50), y: pdp}]});
    if (performance.now() - slow < 900) return;
    slow = performance.now();
    Charts.heatmap($('#cCorr'), Analysis.correlation(window).map((r) => r.map((v) => (v + 1) / 2)), {xmin: -26, xmax: 26, xlabel: 'subcarrier', ymin: 26, ymax: -26, ylabel: 'subcarrier'});
  }

  function drawFrequency() {
    const s = Analysis.spectrum(S.frames);
    if (!s) {
      ['#cSpec', '#cDoppler'].forEach((id) => Charts.empty($(id), t('Perlu 128 bingkai tanpa jurang')));
      $('#dopplerNote').textContent = '';
      $('#peaks').replaceChildren();
      return;
    }
    const db = s.power.map((p) => 10 * Math.log10(p + 1e-9));
    Charts.plot($('#cSpec'), {xmin: 0, xmax: s.fs / 2, xlabel: 'Hz', ymin: -40, ymax: 20, ylabel: 'dB', series: [{x: db.map((_, k) => k * s.step), y: db}]});
    const peaks = db.map((v, k) => [v, k]).filter(([v, k]) => k > 0 && k < db.length - 1 && v >= db[k - 1] && v > db[k + 1]).sort((a, b) => b[0] - a[0]).slice(0, 4);
    table($('#peaks'), peaks.map(([v, k]) => [(k * s.step).toFixed(2) + ' Hz', v.toFixed(1) + ' dB']), ['Puncak', 'Kuasa']);
    if (performance.now() - slow < 900) return;
    slow = performance.now();
    /* -25 to +15 dB, fixed, so a quiet room looks quiet. */
    doppler.push(db.map((v) => (v + 25) / 40));
    if (doppler.length > 90) doppler.shift();
    Charts.heatmap($('#cDoppler'), s.power.map((_, k) => doppler.map((col) => col[s.power.length - 1 - k])),
      {xmin: -doppler.length, xmax: 0, xlabel: t('saat (lebih kurang)'), ymin: 0, ymax: s.fs / 2, ylabel: 'Hz'});
    $('#dopplerNote').textContent = t('Kadar sampel sebenar') + ' ' + s.fs.toFixed(1) + ' Hz, ' + t('resolusi') + ' ' + s.step.toFixed(2) + ' Hz. ' + t('Skala warna tetap -25 hingga 15 dB.');
  }

  function drawEnvironment(window) {
    const ref = references[+$('#refSelect').value];
    if (!ref) {
      Charts.empty($('#cRef'), t('Simpan rujukan dahulu'));
      Charts.empty($('#cDiff'), t('Simpan rujukan dahulu'));
      $('#diffNote').textContent = '';
      return;
    }
    const now = Analysis.statistics(window).mean, diff = now.map((v, i) => v - ref.mean[i]);
    Charts.plot($('#cRef'), {...subAxis, ymin: 0, ymax: Math.max(2, ...now, ...ref.mean), ylabel: t('amplitud relatif'),
      series: [{x: Analysis.SUB, y: ref.mean, colour: '#d29922'}, {x: Analysis.SUB, y: now}]});
    Charts.plot($('#cDiff'), {...subAxis, ymin: -1, ymax: 1, ylabel: t('beza'), series: [{x: Analysis.SUB, y: diff}], lines: [{y: 0, label: '0', colour: '#8b98a8'}]});
    $('#diffNote').textContent = t('Purata beza mutlak') + ' ' + (diff.reduce((a, v) => a + Math.abs(v), 0) / 52).toFixed(3) + '. ' +
      t('Perubahan boleh datang daripada objek, orang, kedudukan peranti atau saluran radio.');
  }

  function draw(fresh) {
    const last = S.frames[S.frames.length - 1];
    const usable = last && (S.source === 'recorded' || S.status.quality.level > 0);
    if (!usable) {
      document.querySelectorAll('#lab canvas').forEach((c) => Charts.empty(c, t('Tiada data CSI')));
      return;
    }
    if (!fresh) return;
    const window = S.frames.slice(-128);
    if (workspace === 'csi') drawCsi(last, window);
    else if (workspace === 'frequency') drawFrequency();
    else drawEnvironment(window);
  }

  function listReferences(select) {
    $('#refSelect').replaceChildren(...references.map((r, i) => { const o = el('option', r.name + ' · ' + r.env + ' · ' + r.at); o.value = i; return o; }));
    if (references.length) $('#refSelect').value = select === undefined ? references.length - 1 : select;
  }

  function init() {
    document.querySelectorAll('[data-lab]').forEach((b) => b.addEventListener('click', () => {
      workspace = b.dataset.lab;
      slow = 0;
      document.querySelectorAll('[data-lab]').forEach((o) => o.classList.toggle('on', o === b));
      document.querySelectorAll('[data-workspace]').forEach((w) => { w.hidden = w.dataset.workspace !== workspace; });
      redraw(true);
    }));
    $('#refSave').addEventListener('click', () => {
      if (S.frames.length < 128) return say('Perlu 128 bingkai');
      references.push({name: $('#refName').value.trim() || t('Rujukan') + ' ' + (references.length + 1), env: Sandbox.envName(),
        at: new Date().toLocaleString(), mean: Analysis.statistics(S.frames.slice(-128)).mean});
      references = references.slice(-12);
      say(keep.set('references', references) ? 'Disimpan' : 'Disimpan untuk sesi ini sahaja');
      listReferences();
      redraw(true);
    });
    $('#refDelete').addEventListener('click', () => {
      references.splice(+$('#refSelect').value, 1);
      keep.set('references', references);
      listReferences();
      redraw(true);
    });
    $('#refSelect').addEventListener('change', () => redraw(true));
    listReferences();
  }

  const getReferences = () => references;
  function setReferences(next) {
    references = next.filter((r) => r && Array.isArray(r.mean) && r.mean.length === 52 && r.mean.every(Number.isFinite))
      .slice(-12).map((r) => ({name: String(r.name).slice(0, 40), env: String(r.env).slice(0, 24), at: String(r.at).slice(0, 40), mean: r.mean}));
    keep.set('references', references);
    listReferences();
  }

  return {init, draw, reset, getReferences, setReferences};
})();
