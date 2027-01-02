/* SPDX-License-Identifier: MIT
   Pure data and geometry: room model, camera maths, recording formats.
   No DOM, so it is tested in Node. */
'use strict';
const Model = (() => {
  /* name (Malay), size w h d in metres, height of its base, colour, opacity */
  const TYPES = {
    router: ['Router', 0.26, 0.07, 0.18, 1.0, [0.86, 0.89, 0.93], 1],
    gateway: ['ESP32 utama', 0.11, 0.05, 0.06, 0.8, [0.29, 0.64, 1.0], 1],
    node: ['Nod ESP32', 0.11, 0.05, 0.06, 0.8, [0.25, 0.73, 0.31], 1],
    wall: ['Dinding', 2.0, 2.5, 0.15, 0, [0.55, 0.60, 0.67], 0.45],
    door: ['Pintu', 0.9, 2.1, 0.07, 0, [0.62, 0.45, 0.30], 0.75],
    window: ['Tingkap', 1.2, 1.0, 0.06, 1.0, [0.40, 0.70, 0.90], 0.3],
    furniture: ['Perabot', 1.2, 0.75, 0.6, 0, [0.45, 0.40, 0.55], 0.9],
    metal: ['Objek logam', 0.8, 1.6, 0.5, 0, [0.72, 0.74, 0.76], 0.95],
    block: ['Halangan', 0.5, 0.5, 0.5, 0, [0.50, 0.50, 0.50], 0.9]
  };
  const MAX_OBJECTS = 32;
  const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
  const num = (v, a, b, fallback) => Number.isFinite(+v) && v !== '' && v !== null ? clamp(+v, a, b) : fallback;

  function object(env, type, at) {
    const [name, w, h, d, y] = TYPES[type];
    const id = env.objects.reduce((m, o) => Math.max(m, o.id), 0) + 1;
    const used = env.objects.filter((o) => o.type === 'node').map((o) => o.node);
    const node = type === 'node' ? [1, 2, 3, 4, 5, 6].find((n) => !used.includes(n)) || 6 : 0;
    return {id, type, name: type === 'node' ? name + ' ' + node : name, node,
      x: at ? at.x : env.room.w / 2, y, z: at ? at.z : env.room.d / 2, w, h, d, ry: 0};
  }

  function defaultEnv() {
    const env = {version: 1, name: 'Bilik 1', room: {w: 4, d: 5, h: 2.7}, objects: []};
    env.objects.push(object(env, 'router', {x: 0.4, z: 0.4}));
    env.objects.push(object(env, 'gateway', {x: 3.5, z: 4.4}));
    return env;
  }

  /* Accept a saved or imported room; anything unknown or out of range is dropped. */
  function cleanEnv(raw) {
    if (!raw || raw.version !== 1 || !raw.room || !Array.isArray(raw.objects)) return null;
    return {version: 1, name: String(raw.name || 'Bilik').slice(0, 24),
      room: {w: num(raw.room.w, 1, 30, 4), d: num(raw.room.d, 1, 30, 5), h: num(raw.room.h, 1, 8, 2.7)},
      objects: raw.objects.filter((o) => o && Object.prototype.hasOwnProperty.call(TYPES, o.type)).slice(0, MAX_OBJECTS).map((o, i) => ({
        id: Math.round(num(o.id, 1, 100000, i + 1)), type: o.type, name: String(o.name || TYPES[o.type][0]).slice(0, 24),
        node: Math.round(num(o.node, 0, 6, 0)), x: num(o.x, -30, 30, 0), y: num(o.y, 0, 8, 0), z: num(o.z, -30, 30, 0),
        w: num(o.w, 0.02, 30, 0.5), h: num(o.h, 0.02, 8, 0.5), d: num(o.d, 0.02, 30, 0.5), ry: num(o.ry, -360, 360, 0)}))};
  }

  const centre = (o) => [o.x, o.y + o.h / 2, o.z];
  const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
  const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const norm = (a) => { const l = Math.hypot(...a) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };

  /* World point into the box's own frame (rotation ry degrees about Y). */
  function local(o, p, isVector) {
    const a = o.ry * Math.PI / 180, c = Math.cos(a), s = Math.sin(a);
    const q = isVector ? p : sub(p, centre(o));
    return [c * q[0] - s * q[2], q[1], s * q[0] + c * q[2]];
  }
  /* Slab test. Returns the distance along dir (not normalised: 1 = dir length) or null. */
  function hit(o, origin, dir) {
    const p = local(o, origin), v = local(o, dir, true), half = [o.w / 2, o.h / 2, o.d / 2];
    let near = 0, far = Infinity;
    for (let i = 0; i < 3; i++) {
      if (Math.abs(v[i]) < 1e-9) { if (Math.abs(p[i]) > half[i]) return null; continue; }
      let a = (-half[i] - p[i]) / v[i], b = (half[i] - p[i]) / v[i];
      if (a > b) [a, b] = [b, a];
      near = Math.max(near, a); far = Math.min(far, b);
      if (near > far) return null;
    }
    return near;
  }
  /* Objects the straight line between two devices passes through. */
  function blockers(env, a, b) {
    const from = centre(a), dir = sub(centre(b), from);
    return env.objects.filter((o) => o !== a && o !== b && !['router', 'gateway', 'node'].includes(o.type))
      .filter((o) => { const t = hit(o, from, dir); return t !== null && t <= 1; });
  }
  const distance = (a, b) => Math.hypot(...sub(centre(a), centre(b)));
  /* Log-distance path loss with typical indoor values; a rough estimate only. */
  const rssiMetres = (rssi) => clamp(10 ** ((-40 - rssi) / 25), 1, 30);
  const fresnelRadius = (metres) => Math.sqrt(0.123 * metres) / 2;

  /* ---- simulation: assumed losses, never measurements ---- */
  const WALL_DB = {wall: 6, door: 3, window: 2, metal: 15, furniture: 3, block: 4};
  /* Log-distance path loss (-40 dBm at 1 m, exponent 2.5) plus a fixed loss per
     object the straight line crosses. Reflections and diffraction are ignored. */
  function predictRssi(env, from, point) {
    const probe = {type: 'gateway', x: point[0], y: point[1], z: point[2], w: 0, h: 0, d: 0, ry: 0};
    const metres = Math.max(0.3, distance(from, probe));
    const loss = blockers(env, from, probe).reduce((sum, o) => sum + (WALL_DB[o.type] || 0), 0);
    return -40 - 25 * Math.log10(metres) - loss;
  }

  /* ---- camera ---- */
  function camera(view, aspect) {
    const {yaw, pitch, dist, target} = view;
    const eye = [target[0] + Math.sin(yaw) * Math.cos(pitch) * dist, target[1] + Math.sin(pitch) * dist, target[2] + Math.cos(yaw) * Math.cos(pitch) * dist];
    const f = norm(sub(target, eye)), r = norm(cross(f, [0, 1, 0])), u = cross(r, f), t = Math.tan(0.4);
    const n = 0.05, far = 400, A = 1 / (t * aspect), B = 1 / t, C = (far + n) / (n - far), D = 2 * far * n / (n - far);
    const z = [-f[0], -f[1], -f[2]], tx = -dot(r, eye), ty = -dot(u, eye), tz = -dot(z, eye);
    /* column-major projection * view */
    const vp = new Float32Array([
      A * r[0], B * u[0], C * z[0], -z[0], A * r[1], B * u[1], C * z[1], -z[1],
      A * r[2], B * u[2], C * z[2], -z[2], A * tx, B * ty, C * tz + D, -tz]);
    return {eye, forward: f, right: r, up: u, tan: t, aspect, vp};
  }
  /* sx, sy in -1..1 with +y up. */
  function ray(cam, sx, sy) {
    return norm(cam.forward.map((f, i) => f + cam.right[i] * sx * cam.tan * cam.aspect + cam.up[i] * sy * cam.tan));
  }
  function project(cam, p) {
    const m = cam.vp, w = m[3] * p[0] + m[7] * p[1] + m[11] * p[2] + m[15];
    if (w <= 0) return null;
    return [(m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12]) / w, (m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13]) / w];
  }

  /* ---- recordings ---- */
  const CRC = Array.from({length: 256}, (_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; return c >>> 0; });
  function crc32(text) {
    let c = 0xFFFFFFFF;
    for (let i = 0; i < text.length; i++) c = CRC[(c ^ text.charCodeAt(i)) & 255] ^ (c >>> 8);
    return (c ^ 0xFFFFFFFF) >>> 0;
  }
  const checksum = (frames) => crc32(frames.map((f) => f.iq).join('')).toString(16).padStart(8, '0');

  const validFrame = (f) => Number.isFinite(f.ms) && Number.isInteger(f.seq) && Number.isFinite(f.rssi) && typeof f.iq === 'string' && /^[0-9a-f]{256}$/.test(f.iq);

  /* The JSONL layout of earlier versions, with session fields added. */
  const toJsonl = (s) => s.frames.map((f) => JSON.stringify({timestamp: f.ms / 1000, node_id: 0, seq: f.seq, rssi: f.rssi,
    noise_floor: f.noise, label: s.label, session: s.name, environment: s.env, iq_hex: f.iq})).join('\n') + '\n';

  const toJson = (s) => JSON.stringify({schema: 'cvismo.session.v1', name: s.name, label: s.label, environment: s.env,
    started: s.started, lost: s.lost, expId: s.expId || 0, notes: s.notes || '', frameCount: s.frames.length, iqCrc32: checksum(s.frames), frames: s.frames});

  const csvText = (v) => { const s = String(v); const safe = /^[=+\-@]/.test(s) ? "'" + s : s; return '"' + safe.replace(/"/g, '""') + '"'; };
  function toCsv(s, parse, subcarriers) {
    const head = ['timestamp_s', 'seq', 'rssi_dbm', 'noise_floor_dbm', 'label', ...subcarriers.map((k) => 'amp_' + k)];
    const rows = s.frames.map((f) => [f.ms / 1000, f.seq, f.rssi, f.noise, csvText(s.label), ...Array.from(parse(f.iq).amp, (a) => a.toFixed(2))].join(','));
    return head.join(',') + '\n' + rows.join('\n') + '\n';
  }

  /* Read JSON or JSONL back. Returns the session and a list of problems found. */
  function fromFile(text, fileName) {
    const problems = [];
    let meta = {}, raw = [];
    let whole = null;
    try { whole = JSON.parse(text); } catch (e) { /* JSON lines */ }
    if (whole && whole.schema === 'cvismo.session.v1' && Array.isArray(whole.frames)) {
      meta = whole;
      raw = whole.frames;
    } else {
      text.split('\n').filter((l) => l.trim()).forEach((l) => {
        try {
          const r = JSON.parse(l);
          meta = {name: r.session, label: r.label, environment: r.environment};
          raw.push({seq: r.seq === undefined ? raw.length : r.seq, ms: Math.round(r.timestamp * 1000), rssi: r.rssi, noise: r.noise_floor || 0, iq: r.iq_hex});
        } catch (e) { raw.push(null); }
      });
    }
    const frames = raw.filter((f) => f && validFrame(f)).slice(0, 30000)
      .map((f) => ({seq: f.seq, ms: f.ms, rssi: f.rssi, noise: +f.noise || 0, iq: f.iq}));
    if (frames.length < raw.length) problems.push({kind: 'invalid', count: raw.length - frames.length});
    if (meta.iqCrc32 && meta.iqCrc32 !== checksum(frames)) problems.push({kind: 'checksum', count: 1});
    let lost = 0;
    for (let i = 1; i < frames.length; i++) if (frames[i].seq > frames[i - 1].seq + 1) lost += frames[i].seq - frames[i - 1].seq - 1;
    return {session: {name: String(meta.name || fileName).slice(0, 40), label: String(meta.label || '').slice(0, 40),
      env: String(meta.environment || '').slice(0, 24), started: String(meta.started || '').slice(0, 30),
      expId: Number.isFinite(meta.expId) ? meta.expId : 0, notes: String(meta.notes || '').slice(0, 500), lost, frames}, problems};
  }

  /* Amplitude fluctuation over the newest 2 s, computed in the browser. */
  function motion(frames) {
    if (!frames.length) return 0;
    const end = frames[frames.length - 1].ms, w = frames.filter((f) => end - f.ms <= 2000 && f.ms <= end);
    if (w.length < 8) return 0;
    let total = 0;
    for (let s = 0; s < 52; s++) {
      const m = w.reduce((a, f) => a + f.norm[s], 0) / w.length;
      total += Math.sqrt(w.reduce((a, f) => a + (f.norm[s] - m) * (f.norm[s] - m), 0) / w.length);
    }
    return total / 52;
  }

  return {TYPES, MAX_OBJECTS, object, defaultEnv, cleanEnv, centre, hit, blockers, distance, rssiMetres, fresnelRadius,
    predictRssi, WALL_DB, camera, ray, project, crc32, checksum, validFrame, toJsonl, toJson, toCsv, fromFile, motion, clamp};
})();
if (typeof module !== 'undefined') module.exports = Model;
