/* SPDX-License-Identifier: MIT
   Signal maths on real CSI frames. No DOM: tested in Node (tests/test_web.js). */
'use strict';
const Analysis = (() => {
  /* Occupied subcarriers -26..-1, 1..26 and their place in the radio's buffer. */
  const SUB = Array.from({length: 52}, (_, i) => i < 26 ? i - 26 : i - 25);
  const SLOT = SUB.map((k) => (k + 64) % 64);

  /* hex: 64 subcarriers, imaginary then real, signed bytes. */
  function parse(hex) {
    const byte = (i) => { const v = parseInt(hex.substr(i * 2, 2), 16); return v > 127 ? v - 256 : v; };
    const re = new Float32Array(52), im = new Float32Array(52), amp = new Float32Array(52);
    SLOT.forEach((s, i) => { im[i] = byte(2 * s); re[i] = byte(2 * s + 1); amp[i] = Math.hypot(re[i], im[i]); });
    const mean = amp.reduce((a, b) => a + b, 0) / 52 || 1;
    return {re, im, amp, norm: amp.map((a) => a / mean)};
  }

  /* Unwrap, then remove the straight line caused by timing and frequency offset. */
  function phase(f) {
    const p = SUB.map((_, i) => Math.atan2(f.im[i], f.re[i]));
    for (let i = 1; i < 52; i++) {
      while (p[i] - p[i - 1] > Math.PI) p[i] -= 2 * Math.PI;
      while (p[i] - p[i - 1] < -Math.PI) p[i] += 2 * Math.PI;
    }
    const mx = SUB.reduce((a, b) => a + b, 0) / 52, my = p.reduce((a, b) => a + b, 0) / 52;
    let num = 0, den = 0;
    SUB.forEach((k, i) => { num += (k - mx) * (p[i] - my); den += (k - mx) * (k - mx); });
    return p.map((v, i) => v - my - num / den * (SUB[i] - mx));
  }

  /* In-place radix-2 FFT; length must be a power of two. */
  function fft(re, im) {
    const n = re.length;
    for (let i = 1, j = 0; i < n; i++) {
      let bit = n >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j |= bit;
      if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
    }
    for (let len = 2; len <= n; len <<= 1) {
      const a = -2 * Math.PI / len;
      for (let i = 0; i < n; i += len) for (let k = 0; k < len / 2; k++) {
        const c = Math.cos(a * k), s = Math.sin(a * k), u = i + k, v = u + len / 2;
        const tr = re[v] * c - im[v] * s, ti = re[v] * s + im[v] * c;
        re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti;
      }
    }
  }

  /* Fluctuation spectrum of the newest 128 frames ({ms, norm}). Frames are put on
     an even time grid first. Returns null when there is too little or gappy data. */
  function spectrum(frames) {
    const N = 128;
    if (frames.length < N) return null;
    const w = frames.slice(-N), span = (w[N - 1].ms - w[0].ms) / 1000;
    for (let i = 1; i < N; i++) if (w[i].ms - w[i - 1].ms > 500 || w[i].ms < w[i - 1].ms) return null;
    if (!(span > 0)) return null;
    const fs = (N - 1) / span, power = new Array(N / 2).fill(0);
    const at = [];
    for (let n = 0, j = 0; n < N; n++) {
      const t = w[0].ms + n * 1000 / fs;
      while (j < N - 2 && w[j + 1].ms < t) j++;
      at.push([j, Math.min(1, Math.max(0, (t - w[j].ms) / (w[j + 1].ms - w[j].ms || 1)))]);
    }
    for (let s = 0; s < 52; s++) {
      const re = at.map(([j, u]) => w[j].norm[s] * (1 - u) + w[j + 1].norm[s] * u), im = new Array(N).fill(0);
      const mean = re.reduce((a, b) => a + b, 0) / N;
      for (let n = 0; n < N; n++) re[n] = (re[n] - mean) * (0.5 - 0.5 * Math.cos(2 * Math.PI * n / (N - 1)));
      fft(re, im);
      for (let k = 0; k < N / 2; k++) power[k] += (re[k] * re[k] + im[k] * im[k]) / 52;
    }
    return {fs, step: fs / N, power};
  }

  /* Power delay profile in dB below the strongest tap, taps -4..12 of 50 ns.
     Delays are relative to the dominant path. */
  function delayProfile(f) {
    const re = new Array(64).fill(0), im = new Array(64).fill(0), p = phase(f);
    SLOT.forEach((s, i) => { re[s] = f.amp[i] * Math.cos(p[i]); im[s] = -f.amp[i] * Math.sin(p[i]); });
    fft(re, im);   /* conjugate in, so this is the inverse transform */
    const power = re.map((v, i) => v * v + im[i] * im[i]), top = Math.max(...power) || 1;
    return Array.from({length: 17}, (_, i) => 10 * Math.log10(power[(i - 4 + 64) % 64] / top + 1e-6));
  }

  /* Mean, standard deviation, minimum and maximum of normalised amplitude. */
  function statistics(frames) {
    const out = {mean: [], std: [], min: [], max: []};
    for (let s = 0; s < 52; s++) {
      const v = frames.map((f) => f.norm[s]), m = v.reduce((a, b) => a + b, 0) / v.length;
      out.mean.push(m);
      out.std.push(Math.sqrt(v.reduce((a, b) => a + (b - m) * (b - m), 0) / v.length));
      out.min.push(Math.min(...v));
      out.max.push(Math.max(...v));
    }
    return out;
  }

  function correlation(frames) {
    const st = statistics(frames), n = frames.length;
    const z = frames.map((f) => st.mean.map((m, s) => st.std[s] > 1e-6 ? (f.norm[s] - m) / st.std[s] : 0));
    return SUB.map((_, a) => SUB.map((__, b) => z.reduce((sum, row) => sum + row[a] * row[b], 0) / n));
  }

  /* Share of nRF24 sweeps with energy inside each 20 MHz Wi-Fi channel. */
  function wifiChannels(percent) {
    return Array.from({length: 13}, (_, i) => {
      const centre = 12 + 5 * i, part = percent.slice(centre - 10, centre + 11);
      return part.reduce((a, b) => a + b, 0) / part.length;
    });
  }

  return {SUB, parse, phase, fft, spectrum, delayProfile, statistics, correlation, wifiChannels};
})();
if (typeof module !== 'undefined') module.exports = Analysis;
