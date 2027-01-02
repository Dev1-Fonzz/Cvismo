/* SPDX-License-Identifier: MIT
   Dashboard signal maths: known synthetic answers, then real captured frames. */
'use strict';
const assert = require('assert');
const fs = require('fs');
const A = require('../components/web/www/analysis.js');

/* A 4 Hz ripple on one subcarrier at 50 frames/s must peak at 4 Hz. */
const tone = Array.from({length: 128}, (_, n) => ({ms: n * 20, norm: Array.from({length: 52}, (_, s) => s === 7 ? 1 + 0.2 * Math.sin(2 * Math.PI * 4 * n / 50) : 1)}));
const sp = A.spectrum(tone);
assert(Math.abs(sp.power.indexOf(Math.max(...sp.power)) * sp.step - 4) <= sp.step);

/* Gaps must not be interpolated over. */
assert.strictEqual(A.spectrum(tone.map((f, i) => ({...f, ms: f.ms + (i > 60 ? 2000 : 0)}))), null);
assert.strictEqual(A.spectrum(tone.slice(0, 100)), null);

/* A flat channel has all its power at delay zero; a pure delay is removed by phase cleaning. */
const flat = {re: A.SUB.map((k) => 50 * Math.cos(-0.3 * k)), im: A.SUB.map((k) => 50 * Math.sin(-0.3 * k)), amp: new Array(52).fill(50)};
assert(Math.max(...A.phase(flat).map(Math.abs)) < 1e-6);
const pdp = A.delayProfile(flat);
assert.strictEqual(pdp.indexOf(Math.max(...pdp)), 4);

const channels = A.wifiChannels(Array.from({length: 126}, (_, i) => i >= 27 && i <= 47 ? 100 : 0));
assert.strictEqual(channels.indexOf(Math.max(...channels)), 5);   /* channel 6 */

/* Real capture: the same record layout the dashboard receives. */
const raw = fs.readFileSync(__dirname + '/data/capture-node1.bin');
const frames = [];
for (let i = 0; i + 132 <= raw.length; i += 132) {
  const f = A.parse(raw.subarray(i + 4, i + 132).toString('hex'));
  f.ms = raw.readUInt32LE(i);
  frames.push(f);
}
assert.strictEqual(frames.length, 2133);
const st = A.statistics(frames.slice(0, 128));
assert(st.mean.every((v) => v > 0 && Number.isFinite(v)));
const real = A.spectrum(frames.slice(0, 128));
assert(real && real.fs > 10 && real.fs < 30 && real.power.every(Number.isFinite));
const corr = A.correlation(frames.slice(0, 128));
assert(Math.abs(corr[3][3] - 1) < 1e-6 && corr.every((r) => r.every((v) => Math.abs(v) <= 1.0001)));
console.log('dashboard maths ok');

/* ---- room model, geometry and recording formats ---- */
const M = require('../components/web/www/model.js');
const env = M.defaultEnv();
assert.deepStrictEqual(M.cleanEnv(JSON.parse(JSON.stringify(env))), env);
assert.strictEqual(M.cleanEnv({version: 2, room: {}, objects: []}), null);
const dirty = M.cleanEnv({version: 1, room: {w: 1e9, d: 'x', h: -4}, objects: [{type: '__proto__'}, {type: 'constructor'}, {type: 'wall', x: 'nan', w: 99}]});
assert.deepStrictEqual(dirty.room, {w: 30, d: 5, h: 1});
assert.strictEqual(dirty.objects.length, 1);
assert(dirty.objects[0].x === 0 && dirty.objects[0].w === 30);

/* A wall across the router to ESP32 line blocks it; one beside the line does not. */
const [router, gateway] = env.objects;
const wall = M.object(env, 'wall', {x: 2, z: 2.4});
env.objects.push(wall);
assert.deepStrictEqual(M.blockers(env, router, gateway), [wall]);
wall.x = 9;
assert.strictEqual(M.blockers(env, router, gateway).length, 0);
assert(Math.abs(M.distance(router, gateway) - Math.hypot(3.1, 0.21, 4)) < 0.02);

/* The camera target projects to the middle of the view. */
const cam = M.camera({yaw: 0.7, pitch: 0.6, dist: 8, target: [2, 1, 2]}, 1.5);
assert(M.project(cam, [2, 1, 2]).every((v) => Math.abs(v) < 1e-5));
assert(M.ray(cam, 0, 0).every((v, i) => Math.abs(v - cam.forward[i]) < 1e-9));

/* JSON and JSONL round trips keep every frame; tampering and bad rows are reported. */
const session = {name: 'a', label: '=HYPERLINK("x")', env: 'Bilik 1', started: 'now', lost: 0,
  frames: Array.from({length: 40}, (_, i) => ({seq: i, ms: i * 50, rssi: -55, noise: -96, iq: raw.subarray(i * 132 + 4, i * 132 + 132).toString('hex')}))};
for (const text of [M.toJson(session), M.toJsonl(session)]) {
  const back = M.fromFile(text, 'f');
  assert.deepStrictEqual(back.session.frames, session.frames);
  assert.strictEqual(back.problems.length, 0);
}
const broken = JSON.parse(M.toJson(session));
broken.frames[3].iq = 'f'.repeat(256);
assert(M.fromFile(JSON.stringify(broken), 'f').problems.some((p) => p.kind === 'checksum'));
assert(M.fromFile(M.toJsonl(session) + 'junk\n', 'f').problems.some((p) => p.kind === 'invalid'));
assert(M.toCsv(session, A.parse, A.SUB).split('\n')[1].includes('"\'=HYPERLINK(""x"")"'));
/* firmware file checks and the propagation simulation */
{
  const Fw = require('../components/web/www/fw.js'), crypto = require('crypto');
  for (const n of [0, 1, 55, 56, 63, 64, 65, 1000, 70001]) {
    const data = new Uint8Array(crypto.randomBytes(n));
    assert.strictEqual(Fw.sha256(data), crypto.createHash('sha256').update(data).digest('hex'), 'sha256 ' + n);
  }
  const image = new Uint8Array(512);
  const view = new DataView(image.buffer);
  image[0] = 0xE9;
  view.setUint32(32, 0xABCD5432, true);
  image.set(Buffer.from('2.0.0'), 48);
  image.set(Buffer.from('cvismo'), 80);
  assert.deepStrictEqual([Fw.parseImage(image).version, Fw.parseImage(image).compatible, Fw.parseImage(image).signed], ['2.0.0', true, false]);
  image.set(Buffer.from('CVS1'), 508);
  assert.ok(Fw.parseImage(image).signed);
  view.setUint16(12, 9, true);                          /* another chip */
  assert.ok(!Fw.parseImage(image).compatible);
  assert.strictEqual(Fw.parseImage(new Uint8Array(512)), null);
  assert.strictEqual(Fw.parseImage(new Uint8Array(10)), null);
  for (const [a, b, want] of [['2.0.0', '2.0.0', 0], ['1.9.9', '2.0.0', -1], ['2.10.0', '2.9.0', 1], ['2.0.0-rc1', '2.0.0', -1], ['2.0.0-rc2', '2.0.0-rc1', 1]])
    assert.strictEqual(Fw.compareVersions(a, b), want, a + ' ' + b);
  const manifest = {schema: 1, project: 'cvismo', chip: 'esp32', version: '2.1.0', url: 'https://example.org/f.bin', size: 1000, sha256: 'a'.repeat(64), notes: 'x'};
  assert.ok(Fw.parseManifest(manifest));
  for (const bad of [{url: 'http://example.org/f.bin'}, {chip: 'esp32s3'}, {size: 0x200000}, {sha256: 'zz'}, {version: 'latest'}, {schema: 2}])
    assert.strictEqual(Fw.parseManifest({...manifest, ...bad}), null, JSON.stringify(bad));

  const env = M.defaultEnv(), router = env.objects[0];
  const clear = M.predictRssi(env, router, [3, 0.8, 0.4]);
  assert.ok(M.predictRssi(env, router, [2, 0.8, 0.4]) > clear, 'closer is stronger');
  env.objects.push({id: 9, type: 'metal', name: 'm', node: 0, x: 1.5, y: 0, z: 0.4, w: 0.1, h: 2, d: 1, ry: 0});
  assert.ok(Math.abs(clear - M.predictRssi(env, router, [3, 0.8, 0.4]) - M.WALL_DB.metal) < 1e-9, 'one metal object');
  console.log('firmware file checks and simulation model ok');
}
console.log('room geometry and recording formats ok');
