/* SPDX-License-Identifier: MIT
   Canvas plots with axes and units. Nothing is drawn without measurements. */
'use strict';
const Charts = (() => {
  const INK = '#8b98a8', GRID = '#222a34', L = 46, B = 30, T = 8, R = 10;
  /* Viridis, sampled. */
  const MAP = [[68, 1, 84], [59, 82, 139], [33, 145, 140], [94, 201, 98], [253, 231, 37]];
  const colour = (v) => {
    const x = Math.min(0.9999, Math.max(0, v)) * 4, i = Math.floor(x), t = x - i;
    return 'rgb(' + MAP[i].map((c, k) => Math.round(c + (MAP[i + 1][k] - c) * t)).join(',') + ')';
  };

  function prepare(c) {
    const ratio = Math.min(devicePixelRatio || 1, 2), w = c.clientWidth, h = c.clientHeight;
    if (!w) return null;
    if (c.width !== Math.round(w * ratio)) { c.width = Math.round(w * ratio); c.height = Math.round(h * ratio); }
    const g = c.getContext('2d');
    g.setTransform(ratio, 0, 0, ratio, 0, 0);
    g.clearRect(0, 0, w, h);
    g.font = '10px ui-monospace,Menlo,Consolas,monospace';
    return {g, w, h, pw: w - L - R, ph: h - T - B};
  }

  function empty(c, text) {
    const s = prepare(c);
    if (!s) return;
    s.g.fillStyle = INK; s.g.textAlign = 'center';
    s.g.fillText(text || 'Menunggu CSI', s.w / 2, s.h / 2);
  }

  const fmt = (v) => Math.abs(v) >= 100 || Number.isInteger(v) ? String(Math.round(v)) : v.toFixed(Math.abs(v) < 1 ? 2 : 1);

  function axes(s, o) {
    const {g, pw, ph} = s;
    g.strokeStyle = GRID; g.fillStyle = INK; g.lineWidth = 1;
    for (let i = 0; i <= 4; i++) {
      const y = T + ph * i / 4, x = L + pw * i / 4;
      g.beginPath(); g.moveTo(L, y); g.lineTo(L + pw, y); g.stroke();
      g.textAlign = 'right';
      g.fillText(fmt(o.ymax - (o.ymax - o.ymin) * i / 4), L - 5, y + 3);
      g.textAlign = i === 0 ? 'left' : i === 4 ? 'right' : 'center';
      g.fillText(fmt(o.xmin + (o.xmax - o.xmin) * i / 4), x, T + ph + 13);
    }
    g.textAlign = 'center';
    g.fillText(o.xlabel, L + pw / 2, s.h - 3);
    g.save(); g.translate(9, T + ph / 2); g.rotate(-Math.PI / 2); g.fillText(o.ylabel, 0, 0); g.restore();
  }

  /* o: xmin,xmax,ymin,ymax,xlabel,ylabel, series[{x,y,colour}], band{x,lo,hi},
     lines[{y,label,colour}], bars{x,y,width,colour} */
  function plot(c, o) {
    const s = prepare(c);
    if (!s) return;
    const {g, pw, ph} = s;
    const X = (v) => L + (v - o.xmin) / (o.xmax - o.xmin || 1) * pw;
    const Y = (v) => T + ph - (Math.min(o.ymax, Math.max(o.ymin, v)) - o.ymin) / (o.ymax - o.ymin || 1) * ph;
    axes(s, o);
    if (o.band) {
      g.fillStyle = 'rgba(74,163,255,.18)';
      g.beginPath();
      o.band.x.forEach((v, i) => i ? g.lineTo(X(v), Y(o.band.hi[i])) : g.moveTo(X(v), Y(o.band.hi[i])));
      for (let i = o.band.x.length - 1; i >= 0; i--) g.lineTo(X(o.band.x[i]), Y(o.band.lo[i]));
      g.fill();
    }
    if (o.bars) {
      g.fillStyle = o.bars.colour || '#4aa3ff';
      const w = Math.max(1, X(o.xmin + o.bars.width) - L - 1);
      o.bars.x.forEach((v, i) => g.fillRect(X(v) - w / 2, Y(o.bars.y[i]), w, T + ph - Y(o.bars.y[i])));
    }
    (o.series || []).forEach((line) => {
      g.strokeStyle = line.colour || '#4aa3ff'; g.lineWidth = 1.5;
      g.beginPath();
      line.x.forEach((v, i) => i ? g.lineTo(X(v), Y(line.y[i])) : g.moveTo(X(v), Y(line.y[i])));
      g.stroke();
    });
    (o.lines || []).forEach((l) => {
      g.strokeStyle = g.fillStyle = l.colour; g.setLineDash([4, 4]);
      g.beginPath(); g.moveTo(L, Y(l.y)); g.lineTo(L + pw, Y(l.y)); g.stroke(); g.setLineDash([]);
      g.textAlign = 'right'; g.fillText(l.label, L + pw, Y(l.y) - 3);
    });
  }

  /* rows[r][c] in 0..1; row 0 is drawn at the top. o gives the axis ends. */
  function heatmap(c, rows, o) {
    const s = prepare(c);
    if (!s) return;
    const {g, pw, ph} = s, n = o.rows || rows.length, m = rows[0].length;
    axes(s, o);
    rows.forEach((row, r) => row.forEach((v, k) => {
      g.fillStyle = colour(v);
      g.fillRect(L + pw * k / m, T + ph * r / n, pw / m + 0.6, ph / n + 0.6);
    }));
  }

  /* Same scale as colour(), as 0..1 components for WebGL. */
  const rgb = (v) => colour(v).slice(4, -1).split(',').map((c) => c / 255);

  return {plot, heatmap, empty, colour, rgb};
})();
