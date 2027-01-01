/* Browser test of the dashboard against mock.py. Usage: python3 mock.py & node run.js [screenshot-dir] */
'use strict';
const {chromium} = require('playwright');
const fs = require('fs');
const URL_ = 'http://127.0.0.1:8765/';
const SHOTS = process.argv[2] || '';
const TABS = ['overview', 'live', 'sandbox', 'lab', 'radio', 'recordings', 'devices', 'diagnostics', 'system'];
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
    await page.click('[data-mode3d=room]');

    await page.click('nav [data-tab=recordings]');
    await page.fill('#recName', 'ujian');
    await page.click('#recBtn');
    await page.waitForTimeout(9000);
    await page.click('#recBtn');
    await page.waitForTimeout(800);
    const rows = await page.locator('#sessions tr').count();
    check(`${tag} recording stored`, rows >= 1, `${rows} rows`);
    if (tag === 'desktop') {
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
      await page.click('#lang');
      await page.waitForTimeout(2500);
      check('English switch', (await page.textContent('nav')).includes('Recordings'));
      if (SHOTS) for (const tab of ['overview', 'sandbox', 'diagnostics']) {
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
