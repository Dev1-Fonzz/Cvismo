/* Browser test of the dashboard against mock.py. Usage: python3 mock.py & node run.js [screenshot-dir] */
'use strict';
const {chromium} = require('playwright');
const fs = require('fs');
const URL_ = 'http://127.0.0.1:8765/';
const SHOTS = process.argv[2] || '';
const TABS = ['overview', 'live', 'sandbox', 'lab', 'radio', 'recordings', 'devices', 'diagnostics', 'firmware', 'system'];
let failed = 0;
const check = (name, ok, detail = '') => { console.log((ok ? 'PASS ' : 'FAIL ') + name + (detail ? ' (' + detail + ')' : '')); if (!ok) failed++; };

(async () => {
  const gl = ['--use-gl=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'];
  let browser = await chromium.launch({args: gl});
  for (const [tag, viewport] of [['desktop', {width: 1280, height: 900}], ['mobile', {width: 360, height: 780}]]) {
    const page = await browser.newPage({viewport, acceptDownloads: true, deviceScaleFactor: 1, hasTouch: tag === 'mobile'});
    const errors = [];
    page.on('pageerror', (e) => errors.push(e.message));
    page.on('console', (m) => m.type() === 'error' && errors.push(m.text()));
    page.on('dialog', (d) => d.accept());
    const outside = [];
    page.on('request', (r) => /^https?:/.test(r.url()) && !r.url().startsWith(URL_) && outside.push(r.url()));
    await page.goto(URL_);
    await page.waitForTimeout(2500);
    for (const tab of TABS) {
      await page.click(`nav [data-tab=${tab}]`);
      await page.waitForTimeout(tab === 'lab' ? (tag === 'desktop' ? 8000 : 2000) : 1200);
      const width = await page.evaluate(() => document.documentElement.scrollWidth);
      check(`${tag} ${tab} fits width`, width <= viewport.width, `${width}px`);
      if (SHOTS) await page.screenshot({path: `${SHOTS}/${tag}-${tab}.png`, fullPage: true});
    }

    await page.click('nav [data-tab=sandbox]');
    await page.waitForTimeout(800);
    const lit = await page.evaluate(() => new Promise((done) => requestAnimationFrame(() => {
      const c = document.querySelector('#view3d'), copy = document.createElement('canvas');
      document.querySelector('#camTop').click();
      requestAnimationFrame(async () => {
        /* decode without an <img>, which the page's security policy would block */
        const bytes = Uint8Array.from(atob(c.toDataURL().split(',')[1]), (ch) => ch.charCodeAt(0));
        const img = await createImageBitmap(new Blob([bytes], {type: 'image/png'}));
        copy.width = img.width; copy.height = img.height;
        const x = copy.getContext('2d'); x.drawImage(img, 0, 0);
        const d = x.getImageData(0, 0, copy.width, copy.height).data, seen = new Set();
        for (let i = 0; i < d.length; i += 64) seen.add((d[i] << 16) | (d[i + 1] << 8) | d[i + 2]);
        done(seen.size);
      });
    })));
    check(`${tag} 3D renders geometry`, lit > 3, `${lit} colours sampled`);
    const before = await page.locator('#objList option').count();
    await page.selectOption('#addType', 'wall');
    await page.click('#addBtn');
    check(`${tag} 3D add object`, await page.locator('#objList option').count() === before + 1);
    await page.fill('#props [data-prop=x]', '1.5');
    await page.dispatchEvent('#props [data-prop=x]', 'change');
    await page.click('#envSave');
    await page.waitForTimeout(600);
    const saved = await (await page.request.get(URL_ + 'api/env')).json();
    check(`${tag} environment saved to device`, !!saved && JSON.stringify(saved).includes('wall'));
    await page.click('#delBtn');
    check(`${tag} 3D delete object`, await page.locator('#objList option').count() === before);
    await page.click('[data-mode3d=surface]');
    await page.waitForTimeout(800);
    if (SHOTS) await page.screenshot({path: `${SHOTS}/${tag}-surface.png`});
    await page.click('[data-mode3d=sim]');
    await page.waitForTimeout(900);
    check(`${tag} simulation is labelled`, await page.isVisible('#simNote') && (await page.textContent('#labels3d')).includes('simulasi'));
    if (SHOTS) await page.screenshot({path: `${SHOTS}/${tag}-simulation.png`, fullPage: true});
    await page.click('[data-mode3d=room]');
    await page.selectOption('#addType', 'furniture');
    await page.click('#addBtn');
    const width0 = +await page.inputValue('#props [data-prop=w]');
    await page.click('#rotR');
    await page.click('#scaleUp');
    check(`${tag} rotate and scale`, await page.inputValue('#props [data-prop=ry]') === '15' && Math.abs(+await page.inputValue('#props [data-prop=w]') - width0 * 1.1) < 0.01);
    await page.click('#delBtn');

    await page.click('nav [data-tab=recordings]');
    await page.fill('#expName', 'eksperimen-' + tag);
    await page.fill('#expNotes', 'jarak 3 m');
    await page.click('#expNew');
    check(`${tag} experiment created`, (await page.textContent('#expSelect')).includes('eksperimen-' + tag));

    await page.click('nav [data-tab=recordings]');
    await page.fill('#recName', 'ujian');
    await page.click('#recBtn');
    await page.waitForTimeout(9000);
    await page.click('#recBtn');
    await page.waitForTimeout(800);
    const rows = await page.locator('#sessions tr').count();
    check(`${tag} recording stored`, rows >= 1, `${rows} rows`);
    check(`${tag} session joins active experiment`, (await page.textContent('#sessions')).includes('eksperimen-' + tag));
    check(`${tag} storage usage shown`, /MB/.test(await page.textContent('#usage')));
    await page.locator('#sessions button', {hasText: 'Butiran'}).first().click();
    await page.fill('#detailNotes', 'nota ujian');
    await page.fill('#detailLabel', 'kosong');
    await page.click('#detailSave');
    check(`${tag} session details saved`, (await page.textContent('#sessions')).includes('kosong'), (await page.textContent('#sessions')).slice(0, 300) + ' | ' + await page.textContent('#msg'));
    if (tag === 'desktop') {
      await page.waitForTimeout(700);                 /* let IndexedDB commit */
      await page.reload();
      await page.waitForTimeout(2000);
      await page.click('nav [data-tab=recordings]');
      check('recording survives reload', (await page.textContent('#sessions')).includes('ujian'));
      const play = page.locator('#sessions button', {hasText: 'Main'}).first();
      await play.click();
      await page.waitForTimeout(1500);
      await page.click('nav [data-tab=lab]');
      check('replay is labelled', (await page.textContent('#lab')).includes('DIRAKAM'));
      await page.click('nav [data-tab=recordings]');
      await page.click('#liveBtn');
      const [download] = await Promise.all([
        page.waitForEvent('download'),
        page.locator('#sessions button', {hasText: /^JSON$/}).first().click()]);
      const file = await download.path();
      const text = fs.readFileSync(file, 'utf8');
      check('JSON export', text.includes('cvismo.session.v1'), `${text.length} bytes`);
      const count = await page.locator('#sessions tr').count();
      await page.setInputFiles('#import', {name: 'ujian.json', mimeType: 'application/json', buffer: Buffer.from(text)});
      await page.waitForTimeout(1500);
      check('JSON import', await page.locator('#sessions tr').count() > count);
      const [backup] = await Promise.all([page.waitForEvent('download'), page.click('#dataBackup')]);
      const dataset = fs.readFileSync(await backup.path(), 'utf8');
      const parsed = JSON.parse(dataset);
      check('dataset backup', parsed.schema === 'cvismo.dataset.v1' && parsed.experiments.length >= 1 && parsed.sessions.some((s) => s.notes === 'nota ujian'), JSON.stringify({e: parsed.experiments.length, s: parsed.sessions.map((s) => [s.name, s.notes, s.expId, s.label])}));
      while (await page.locator('#sessions button', {hasText: 'Padam'}).count()) await page.locator('#sessions button', {hasText: 'Padam'}).first().click();
      await page.setInputFiles('#dataRestore', {name: 'set.json', mimeType: 'application/json', buffer: Buffer.from(dataset)});
      await page.waitForTimeout(2000);
      check('dataset restore', (await page.textContent('#sessions')).includes('ujian'), await page.textContent('#dataNote'));
      await page.setInputFiles('#dataRestore', {name: 'bad.json', mimeType: 'application/json', buffer: Buffer.from('{"schema":"lain"}')});
      await page.waitForTimeout(500);
      check('bad dataset refused', (await page.textContent('#msg')).includes('tidak sah'));

      /* firmware centre */
      const image = (version, signed) => {
        const b = Buffer.alloc(4096);
        b[0] = 0xE9; b.writeUInt32LE(0xABCD5432, 32); b.write(version, 48); b.write('cvismo', 80);
        if (signed) b.write('CVS1', 4092);
        return b;
      };
      const state = async () => (await page.request.get(URL_ + 'test/state')).json();
      await page.click('nav [data-tab=firmware]');
      await page.waitForTimeout(1000);
      check('firmware identity and history', (await page.textContent('#fwInfo')).includes('0123456789abcdef') && (await page.textContent('#fwHistory')).includes('Ditolak'));
      const pick = async (buffer) => { await page.setInputFiles('#fwFile', {name: 'f.bin', mimeType: 'application/octet-stream', buffer}); await page.waitForTimeout(400); };
      await pick(Buffer.alloc(4096));
      check('foreign file refused', await page.isDisabled('#fwSend'));
      await pick(image('2.1.0', false));
      check('unsigned file refused', await page.isDisabled('#fwSend'), await page.textContent('#fwPick'));
      await pick(image('1.0.0', true));
      await page.click('#fwSend');
      await page.waitForTimeout(500);
      check('downgrade needs the tick box', (await state()).uploads.length === 0);
      await pick(image('2.1.0', true));
      await page.click('#fwSend');
      await page.waitForTimeout(6000);
      const sent = (await state()).uploads;
      check('signed file uploaded with CSRF header', sent.length === 1 && sent[0].size === 4096 && sent[0].csrf === '1' && !sent[0].downgrade, await page.textContent('#fwStage'));

      const release = image('2.2.0', true), sha = require('crypto').createHash('sha256').update(release).digest('hex');
      let digest = '0'.repeat(64);
      const cors = {'Access-Control-Allow-Origin': '*'};
      await page.route('https://release.test/**', (route) => route.request().url().endsWith('.json') ?
        route.fulfill({headers: cors, json: {schema: 1, project: 'cvismo', chip: 'esp32', version: '2.2.0', url: 'https://release.test/f.bin', size: release.length, sha256: digest, notes: 'Nota keluaran ujian'}}) :
        route.fulfill({headers: cors, body: release, contentType: 'application/octet-stream'}));
      await page.fill('#manifestUrl', 'https://release.test/manifest.json');
      await Promise.all([page.waitForNavigation(), page.click('#manifestSave')]);
      await page.waitForTimeout(2000);
      await page.click('nav [data-tab=firmware]');
      await page.waitForTimeout(800);
      await page.click('#fwCheck');
      await page.waitForTimeout(800);
      check('online release found', (await page.textContent('#fwRelease')).includes('2.2.0') && (await page.textContent('#fwNotes')).includes('Nota'));
      await page.click('#fwDownload');
      await page.waitForTimeout(800);
      check('wrong SHA-256 never uploaded', (await state()).uploads.length === 1 && (await page.textContent('#fwRelease')).includes('SHA-256'));
      digest = sha;
      await page.click('#fwCheck');
      await page.waitForTimeout(800);
      await page.click('#fwDownload');
      await page.waitForTimeout(6000);
      check('verified release uploaded', (await state()).uploads.length === 2);
      outside.length = 0;

      await page.click('nav [data-tab=radio]');
      await page.waitForTimeout(1200);
      check('pairing code hidden until asked', await page.isHidden('#pairCode'));
      await page.click('#pairShow');
      await page.waitForTimeout(500);
      check('pairing code shown', (await page.textContent('#pairCode')).includes('AAAAAA'));
      await page.click('nav [data-tab=live]');
      await page.waitForTimeout(1500);
      check('intelligence panel', (await page.textContent('#intel')).includes('86 / 100'));
      await page.evaluate(() => { const s = document.querySelector('#threshold'); s.value = 150; s.dispatchEvent(new Event('input')); });
      await page.click('#thresholdSave');
      await page.waitForTimeout(800);
      check('threshold saved', (await state()).threshold === 150);
      await page.click('nav [data-tab=recordings]');
      await page.click('#lang');
      await page.waitForTimeout(2500);
      check('English switch', (await page.textContent('nav')).includes('Recordings'));
      if (SHOTS) for (const tab of ['overview', 'sandbox', 'recordings', 'firmware', 'diagnostics']) {
        await page.click(`nav [data-tab=${tab}]`);
        await page.waitForTimeout(1200);
        await page.screenshot({path: `${SHOTS}/english-${tab}.png`, fullPage: true});
      }
      await page.click('#lang');
      await page.waitForTimeout(1500);
      await page.request.post(URL_ + 'mode/bad');
      await page.click('nav [data-tab=live]');
      await page.waitForTimeout(3000);
      check('router loss reported', (await page.textContent('#wifiError')).length > 0);
      check('no-data state labelled', (await page.content()).includes('TIADA DATA'));
      await page.request.post(URL_ + 'mode/ok');
    }
    check(`${tag} works without internet (no outside requests)`, outside.length === 0, outside.slice(0, 3).join(' '));
    check(`${tag} no script errors`, errors.length === 0, errors.slice(0, 4).join(' | '));
    await page.close();
  }
  await browser.close();

  browser = await chromium.launch({args: ['--disable-webgl', '--disable-webgl2']});
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  await page.goto(URL_);
  await page.waitForTimeout(1500);
  await page.click('nav [data-tab=sandbox]');
  check('WebGL fallback message', await page.isVisible('#no3d'));
  check('WebGL fallback editor works', await page.isVisible('#editor') && errors.length === 0, errors.join(' | '));
  await browser.close();
  console.log(failed ? failed + ' FAILED' : 'all browser checks passed');
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
