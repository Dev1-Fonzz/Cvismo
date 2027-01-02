/* SPDX-License-Identifier: MIT
   Experiments: named groups of sessions with notes, session details, and
   backup or restore of the whole dataset. Kept in this browser. */
'use strict';
const Experiments = (() => {
  const MAX = 100;
  let list = (keep.get('experiments') || []).filter(valid);
  function valid(x) { return x && Number.isFinite(x.id) && typeof x.name === 'string'; }
  const clean = (x) => ({id: x.id, name: String(x.name).slice(0, 40), notes: String(x.notes || '').slice(0, 500), created: String(x.created || '').slice(0, 30)});
  const save = () => { if (!keep.set('experiments', list)) say('Eksperimen tidak dapat disimpan dalam pelayar. Muat turun sandaran.'); };
  const current = () => Number($('#expSelect').value) || 0;
  const nameOf = (id) => (list.find((x) => x.id === id) || {}).name || '';

  function options(select, first) {
    const old = select.value;
    const make = (id, name) => { const o = el('option', name); o.value = id; return o; };
    select.replaceChildren(make(0, t(first)), ...list.map((x) => make(x.id, x.name)));
    select.value = list.some((x) => String(x.id) === old) ? old : '0';
  }
  function render() {
    options($('#expSelect'), 'Tiada eksperimen');
    options($('#expFilter'), 'Semua sesi');
    options($('#detailExp'), 'Tiada eksperimen');
    show();
  }
  function show() {
    const x = list.find((e) => e.id === current());
    $('#expName').value = x ? x.name : '';
    $('#expNotes').value = x ? x.notes : '';
    $('#expInfo').textContent = x ? Sessions.all().filter((s) => s.expId === x.id).length + ' ' + t('sesi') + ' · ' + x.created.slice(0, 10) : '';
  }
  function store(asNew) {
    const name = $('#expName').value.trim();
    if (!name) return say('Beri nama eksperimen');
    let x = !asNew && list.find((e) => e.id === current());
    if (!x) {
      if (list.length >= MAX) return say('Had eksperimen dicapai');
      x = {id: Date.now(), created: new Date().toISOString()};
      list.push(x);
    }
    x.name = name.slice(0, 40);
    x.notes = $('#expNotes').value.slice(0, 500);
    save();
    render();
    $('#expSelect').value = x.id;
    show();
    Sessions.refresh();
    say('Disimpan');
  }
  function remove() {
    const id = current();
    if (!id || !confirm(t('Padam eksperimen? Sesi dikekalkan.'))) return;
    list = list.filter((x) => x.id !== id);
    Sessions.all().filter((s) => s.expId === id).forEach((s) => Sessions.update(s.id, {expId: 0}));
    save();
    render();
    Sessions.refresh();
  }

  /* ---- session details ---- */
  function edit(session) {
    $('#detail').hidden = false;
    $('#detail').dataset.id = session.id;
    $('#detailName').value = session.name;
    $('#detailLabel').value = session.label || '';
    $('#detailNotes').value = session.notes || '';
    $('#detailExp').value = list.some((x) => x.id === session.expId) ? session.expId : 0;
    $('#detail').scrollIntoView({block: 'nearest'});
  }
  function saveDetail() {
    const name = $('#detailName').value.trim();
    if (!name) return say('Beri nama sesi');
    Sessions.update(Number($('#detail').dataset.id), {name: name.slice(0, 40), label: $('#detailLabel').value.trim().slice(0, 40),
      notes: $('#detailNotes').value.slice(0, 500), expId: Number($('#detailExp').value) || 0});
    $('#detail').hidden = true;
    say('Disimpan');
  }

  /* ---- whole dataset ---- */
  function backup() {
    const sessions = Sessions.all();
    if (!sessions.length && !list.length) return say('Tiada data');
    const body = sessions.map((s) => Model.toJson(s)).join(',');
    download('cvismo-dataset-' + stamp() + '.json', '{"schema":"cvismo.dataset.v1","experiments":' + JSON.stringify(list) + ',"sessions":[' + body + ']}', 'application/json');
  }
  async function restore(file) {
    if (file.size > 40e6) return say('Fail terlalu besar (maksimum 40 MB)');
    let data = null;
    try { data = JSON.parse(await file.text()); } catch (e) { data = null; }
    if (!data || data.schema !== 'cvismo.dataset.v1' || !Array.isArray(data.experiments) || !Array.isArray(data.sessions)) return say('Fail sandaran tidak sah');
    data.experiments.filter(valid).map(clean).forEach((x) => { if (list.length < MAX && !list.some((y) => y.id === x.id)) list.push(x); });
    save();
    let added = 0, skipped = 0, damaged = 0;
    for (const item of data.sessions) {
      const {session, problems} = Model.fromFile(JSON.stringify(item), 'sesi');
      if (problems.some((p) => p.kind === 'checksum')) damaged++;
      if (!session.frames.length || !Sessions.add(session)) skipped++;
      else added++;
      $('#dataNote').textContent = t('Memulihkan') + ' ' + (added + skipped) + ' / ' + data.sessions.length;
      await new Promise((next) => setTimeout(next, 0));          /* keep the page responsive */
    }
    render();
    $('#dataNote').textContent = added + ' ' + t('sesi dipulihkan') + ', ' + skipped + ' ' + t('dilangkau') +
      (damaged ? ', ' + damaged + ' ' + t('semakan integriti tidak sepadan') : '');
  }

  function init() {
    list = list.map(clean);
    render();
    $('#expSelect').addEventListener('change', show);
    $('#expSave').addEventListener('click', () => store(false));
    $('#expNew').addEventListener('click', () => store(true));
    $('#expDelete').addEventListener('click', remove);
    $('#expFilter').addEventListener('change', () => Sessions.refresh());
    $('#detailSave').addEventListener('click', saveDetail);
    $('#detailClose').addEventListener('click', () => { $('#detail').hidden = true; });
    $('#dataBackup').addEventListener('click', backup);
    $('#dataRestore').addEventListener('change', (e) => { const f = e.target.files[0]; e.target.value = ''; if (f) restore(f).catch((x) => say(x.message)); });
  }
  return {init, current, nameOf, edit, filter: () => Number($('#expFilter').value) || 0};
})();
