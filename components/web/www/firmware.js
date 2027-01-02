/* SPDX-License-Identifier: MIT
   Firmware centre: identity, local upload, online release check and history. */
'use strict';
const Firmware = (() => {
  const RESULTS = {pending: 'Menunggu pengesahan', confirmed: 'Berjaya', rejected: 'Ditolak', rolledback: 'Dipulihkan (gagal but)'};
  let info = null, release = null, chosen = null, busy = false;

  function row(list) { table($('#fwInfo'), list); }
  async function load() {
    info = await api('/api/firmware');
    row([[t('Versi semasa'), info.version], ['ESP-IDF', info.idf], [t('Slot / keadaan OTA'), info.slot + ' / ' + info.otaState],
      [t('Tandatangan'), t(info.signatureRequired ? 'Wajib' : 'Tidak disemak')], [t('ID kunci'), info.keyId || '--'],
      [t('Saiz maksimum'), Math.round(info.maxSize / 1024) + ' KB'], [t('Versi gagal terakhir'), info.invalidVersion || '--']]);
    $('#fwWarn').hidden = info.signatureRequired;
    if (document.activeElement !== $('#manifestUrl')) $('#manifestUrl').value = info.manifestUrl;
    listTable($('#fwHistory'), info.history.slice().reverse().map((h) => [h.version, t(RESULTS[h.result] || '--'),
      h.time ? new Date(h.time * 1000).toLocaleString() : '--', h.reason ? t(h.reason) : '--']),
      ['Versi', 'Keputusan', 'Masa', 'Sebab'], 'Belum ada sejarah pemasangan');
    await loadNodes();
  }
  async function loadNodes() {
    const sy = await api('/api/system');
    const rows = (sy.nodes || []).map((n) => {
      const a = el('a', t('Buka dashboard nod'));
      a.href = 'http://cvismo-' + n.id + '.local/';
      a.target = '_blank';
      a.rel = 'noopener';
      return [t('Nod') + ' ' + n.id, n.age + ' s', a];
    });
    listTable($('#fwNodes'), rows, ['Nod', 'Umur', 'Tindakan'], 'Tiada nod dikesan');
  }

  /* What is known about a file before it is sent. Returns false when it cannot be installed. */
  function describe(bytes, note) {
    const image = Fw.parseImage(bytes);
    chosen = null;
    const problem = !image || !image.compatible ? 'Bukan firmware Cvismo untuk cip ini (guna fail cvismo-ota)' :
      bytes.length > info.maxSize ? 'Saiz fail tidak sah' :
      info.signatureRequired && !image.signed ? 'Tandatangan firmware tidak sah atau tiada' : null;
    $('#fwSend').disabled = !!problem;
    if (problem) { $(note).textContent = t(problem); return false; }
    const older = Fw.compareVersions(image.version, info.version) < 0;
    $(note).textContent = t('Versi') + ' ' + image.version + ' · ' + Math.round(bytes.length / 1024) + ' KB · ' +
      t(image.signed ? 'bertandatangan' : 'tanpa tandatangan') + (older ? ' · ' + t('lebih lama daripada versi semasa') : '');
    chosen = {bytes, image, older};
    return true;
  }

  function waitForDevice(started) {
    $('#fwStage').textContent = t('Peranti dimulakan semula. Menunggu...');
    const again = async () => {
      try {
        await api('/api/status');
        busy = false;
        $('#fwStage').textContent = t('Peranti kembali. Log masuk semula dan semak sejarah pemasangan.');
        return;
      } catch (e) { /* still restarting */ }
      if (Date.now() - started > 90000) {
        busy = false;
        $('#fwStage').textContent = t('Peranti tidak kembali dalam 90 saat. Lihat panduan pemulihan.');
        return;
      }
      setTimeout(again, 2000);
    };
    setTimeout(again, 4000);
  }

  function upload() {
    if (!chosen || busy) return;
    if (chosen.older && !$('#fwDowngrade').checked) return say('Versi lebih lama. Tandakan benarkan turun versi jika sengaja.');
    if (!confirm(t('Pasang dan mulakan semula?') + ' ' + info.version + ' -> ' + chosen.image.version)) return;
    const xhr = new XMLHttpRequest(), bar = $('#otaBar');
    xhr.open('POST', '/api/ota');
    xhr.setRequestHeader('X-Cvismo', '1');
    xhr.setRequestHeader('X-Time', String(Math.floor(Date.now() / 1000)));
    if ($('#fwDowngrade').checked) xhr.setRequestHeader('X-Allow-Downgrade', '1');
    xhr.upload.onprogress = (p) => {
      bar.value = 100 * p.loaded / p.total;
      $('#fwStage').textContent = p.loaded < p.total ? t('Menghantar') + ' ' + Math.round(bar.value) + '%' : t('Peranti menyemak dan menulis...');
    };
    xhr.onloadend = () => {
      bar.hidden = true;
      $('#fwSend').disabled = false;
      if (xhr.status === 200) return waitForDevice(Date.now());
      busy = false;
      let text = 'Muat naik gagal';
      try { text = JSON.parse(xhr.responseText).error || text; } catch (x) { /* no reply */ }
      $('#fwStage').textContent = t(text);
      load().catch(() => {});
    };
    busy = true;
    $('#fwSend').disabled = true;
    bar.value = 0;
    bar.hidden = false;
    xhr.send(chosen.bytes);
  }

  async function check() {
    release = null;
    $('#fwDownload').hidden = true;
    $('#fwNotes').textContent = '';
    if (!info.manifestUrl) { $('#fwRelease').textContent = t('Tetapkan alamat manifest keluaran dahulu.'); return; }
    $('#fwRelease').textContent = t('Menyemak...');
    try {
      const res = await fetch(info.manifestUrl, {cache: 'no-store', credentials: 'omit'});
      if (!res.ok) throw new Error(String(res.status));
      release = Fw.parseManifest(await res.json());
    } catch (e) {
      $('#fwRelease').textContent = t('Manifest tidak dapat dicapai. Telefon perlukan Internet.');
      return;
    }
    if (!release) { $('#fwRelease').textContent = t('Manifest tidak sah'); return; }
    const newer = Fw.compareVersions(release.version, info.version) > 0;
    $('#fwRelease').textContent = t('Semasa') + ' ' + info.version + ' · ' + t('Tersedia') + ' ' + release.version + ' · ' +
      t(newer ? 'kemas kini tersedia' : 'sudah terkini');
    $('#fwNotes').textContent = release.notes;
    $('#fwDownload').hidden = !newer;
  }
  async function fetchRelease() {
    $('#fwRelease').textContent = t('Memuat turun...');
    const res = await fetch(release.url, {cache: 'no-store', credentials: 'omit'});
    if (!res.ok) throw new Error(t('Muat turun gagal') + ' ' + res.status);
    const bytes = new Uint8Array(await res.arrayBuffer());
    if (bytes.length !== release.size || Fw.sha256(bytes) !== release.sha256) throw new Error(t('SHA-256 tidak sepadan. Fail dibuang.'));
    if (!describe(bytes, '#fwRelease')) return;
    if (chosen.image.version !== release.version) { chosen = null; throw new Error(t('Manifest tidak sah')); }
    $('#fwRelease').textContent += ' · ' + t('SHA-256 sepadan');
    upload();
  }

  function init() {
    $('#fwFile').addEventListener('change', async (e) => {
      const file = e.target.files[0];
      if (!file) return;
      if (!info) await load().catch((x) => say(x.message));
      if (!info || file.size > info.maxSize) { chosen = null; $('#fwSend').disabled = true; $('#fwPick').textContent = t('Saiz fail tidak sah'); return; }
      describe(new Uint8Array(await file.arrayBuffer()), '#fwPick');
    });
    $('#fwSend').addEventListener('click', upload);
    $('#fwCheck').addEventListener('click', () => check().catch((e) => say(e.message)));
    $('#fwDownload').addEventListener('click', () => fetchRelease().catch((e) => { $('#fwRelease').textContent = e.message; }));
    /* The page must be loaded again so the browser is allowed to reach the new address. */
    $('#manifestSave').addEventListener('click', async () => {
      if (await run(() => api('/api/firmware', 'POST', {manifestUrl: $('#manifestUrl').value.trim()}), 'Disimpan')) location.reload();
    });
  }
  return {init, load: () => load().catch((e) => say(e.message))};
})();
