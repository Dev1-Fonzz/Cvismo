/* Every fixed text in the page and every t('...') literal must have an English entry. */
'use strict';
const fs = require('fs'), path = require('path');
const dir = path.join(__dirname, '../components/web/www');
const {EN} = require(path.join(dir, 'i18n.js'));
const read = (f) => fs.readFileSync(path.join(dir, f), 'utf8');
/* Same in both languages: names, units, symbols. */
const SAME = new Set(['X (m)', 'Y (m)', 'Z (m)', 'Cvismo', 'CSI', 'RSSI', 'EN', 'BM', 'i', '--', '0.5x', '1x', '2x', '4x', 'Grid', 'Editor', 'A', 'B', 'Main', 'dB', 'subcarrier', 'radian', 'nRF24', 'nRF24L01', 'WiFi', 'CSV', 'JSON', 'JSONL', 'Watchdog', 'Brownout']);
const missing = new Set();
const need = (s) => { const k = s.trim(); if (k && /[A-Za-z]/.test(k) && !(k in EN) && !SAME.has(k)) missing.add(k); };

const html = read('index.html').replace(/<(script|svg)[\s\S]*?<\/\1>/g, '').replace(/<head>[\s\S]*<\/head>/, '');
html.split(/<[^>]*>/).forEach(need);
for (const m of html.matchAll(/(?:placeholder|aria-label)="([^"]+)"/g)) need(m[1]);
for (const f of fs.readdirSync(dir).filter((f) => f.endsWith('.js') && f !== 'i18n.js'))
  for (const m of read(f).matchAll(/\b(?:t|say)\('((?:[^'\\]|\\.)+)'\)/g)) need(m[1].replace(/\\'/g, "'"));

if (missing.size) { console.error('FAIL untranslated:\n  ' + [...missing].join('\n  ')); process.exit(1); }
console.log('ok translation coverage (' + Object.keys(EN).length + ' entries)');
