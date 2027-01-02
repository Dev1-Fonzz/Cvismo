/* SPDX-License-Identifier: MIT
   Firmware file and release manifest checks. No DOM, so it is tested in Node.
   SHA-256 is written out because crypto.subtle does not exist on plain HTTP. */
'use strict';
const Fw = (() => {
  const K = new Uint32Array([
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2]);
  const rot = (x, n) => (x >>> n) | (x << (32 - n));

  function sha256(bytes) {
    const total = ((bytes.length + 8 >> 6) + 1) << 6, data = new Uint8Array(total);
    data.set(bytes);
    data[bytes.length] = 0x80;
    const view = new DataView(data.buffer);
    view.setUint32(total - 8, Math.floor(bytes.length / 0x20000000));
    view.setUint32(total - 4, (bytes.length * 8) >>> 0);
    const h = new Uint32Array([0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19]);
    const w = new Uint32Array(64);
    for (let at = 0; at < total; at += 64) {
      for (let i = 0; i < 16; i++) w[i] = view.getUint32(at + 4 * i);
      for (let i = 16; i < 64; i++) {
        const s0 = rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ (w[i - 15] >>> 3);
        const s1 = rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ (w[i - 2] >>> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
      }
      let [a, b, c, d, e, f, g, k] = h;
      for (let i = 0; i < 64; i++) {
        const t1 = (k + (rot(e, 6) ^ rot(e, 11) ^ rot(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i]) >>> 0;
        const t2 = ((rot(a, 2) ^ rot(a, 13) ^ rot(a, 22)) + ((a & b) ^ (a & c) ^ (b & c))) >>> 0;
        k = g; g = f; f = e; e = (d + t1) >>> 0;
        d = c; c = b; b = a; a = (t1 + t2) >>> 0;
      }
      [a, b, c, d, e, f, g, k].forEach((v, i) => { h[i] += v; });
    }
    return Array.from(h, (v) => v.toString(16).padStart(8, '0')).join('');
  }

  /* Identity of a .bin as the ESP-IDF writes it: image header, segment header, app description. */
  function parseImage(bytes) {
    if (bytes.length < 288) return null;
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
    if (bytes[0] !== 0xE9 || view.getUint32(32, true) !== 0xABCD5432) return null;
    const text = (at, n) => {
      let s = '';
      for (let i = at; i < at + n && bytes[i]; i++) s += String.fromCharCode(bytes[i]);
      return s;
    };
    const chip = view.getUint16(12, true);
    const signed = String.fromCharCode(...bytes.slice(-4)) === 'CVS1';
    return {project: text(80, 32), version: text(48, 32), chip, signed, size: bytes.length,
      compatible: chip === 0 && text(80, 32) === 'cvismo'};
  }

  /* Same rule as the firmware: numbers first, then a suffix sorts before the release. */
  function compareVersions(a, b) {
    const parts = (v) => {
      const m = /^(\d*)\.?(\d*)\.?(\d*)\.?(.*)$/s.exec(String(v));
      return [Number(m[1]), Number(m[2]), Number(m[3]), m[4]];
    };
    const x = parts(a), y = parts(b);
    for (let i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] < y[i] ? -1 : 1;
    if (x[3] === y[3]) return 0;
    if (!x[3] || !y[3]) return !x[3] ? 1 : -1;
    return x[3] < y[3] ? -1 : 1;
  }

  /* A release manifest as tools/manifest.py writes it, or null. */
  function parseManifest(m) {
    const ok = m && m.schema === 1 && m.project === 'cvismo' && m.chip === 'esp32' &&
      typeof m.version === 'string' && /^\d+\.\d+\.\d+[\w.-]*$/.test(m.version) && m.version.length < 32 &&
      typeof m.url === 'string' && m.url.startsWith('https://') &&
      Number.isInteger(m.size) && m.size > 0 && m.size <= 0x1E0000 && /^[0-9a-f]{64}$/.test(m.sha256);
    return ok ? {version: m.version, url: m.url, size: m.size, sha256: m.sha256, notes: String(m.notes || '').slice(0, 2000)} : null;
  }

  return {sha256, parseImage, compareVersions, parseManifest};
})();
if (typeof module !== 'undefined') module.exports = Fw;
