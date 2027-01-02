/* SPDX-License-Identifier: MIT
   3D sandbox. The room is what the user draws; measurements colour the links and
   build the CSI surface. Nothing is animated and no people are ever drawn.
   Plain WebGL 1, rendered only when something changes. */
'use strict';
const Sandbox = (() => {
  const STRIDE = 10, MAX_VERTS = 90000;          /* position, normal, rgba */
  const data = new Float32Array(MAX_VERTS * STRIDE);
  let count = 0;
  let env = Model.cleanEnv(keep.get('env')) || Model.defaultEnv();
  let selected = null, mode = 'room', moving = false, loaded = false, stored = !!keep.get('env');
  let light = keep.get('light');
  if (light === null) light = (navigator.hardwareConcurrency || 8) <= 4;
  const show = {grid: true, axes: true, floor: true, ceiling: false, walls: true, objects: true, links: true, fresnel: true, labels: true};
  const view = {yaw: 0.7, pitch: 0.75, dist: 9, target: [2, 0.8, 2.5]};
  let gl = null, buffer, uniforms, canvas, cam, queued = false, lastDraw = 0, lastData = 0, labels = [];

  /* ---- geometry ---- */
  function vertex(p, n, c, a) {
    if (count >= MAX_VERTS) return;
    let i = count++ * STRIDE;
    data[i++] = p[0]; data[i++] = p[1]; data[i++] = p[2];
    data[i++] = n[0]; data[i++] = n[1]; data[i++] = n[2];
    data[i++] = c[0]; data[i++] = c[1]; data[i++] = c[2]; data[i] = a;
  }
  const UP = [0, 0, 0];                            /* zero normal: unlit */
  const line = (a, b, c, alpha = 1) => { vertex(a, UP, c, alpha); vertex(b, UP, c, alpha); };
  const CORNERS = [[-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1], [-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]];
  const FACES = [[[0, 3, 2, 1], [0, 0, -1]], [[4, 5, 6, 7], [0, 0, 1]], [[0, 4, 7, 3], [-1, 0, 0]], [[1, 2, 6, 5], [1, 0, 0]], [[3, 7, 6, 2], [0, 1, 0]], [[0, 1, 5, 4], [0, -1, 0]]];
  const EDGES = [[0, 1], [1, 2], [2, 3], [3, 0], [4, 5], [5, 6], [6, 7], [7, 4], [0, 4], [1, 5], [2, 6], [3, 7]];
  function corners(o) {
    const a = o.ry * Math.PI / 180, c = Math.cos(a), s = Math.sin(a), m = Model.centre(o);
    return CORNERS.map(([x, y, z]) => {
      const lx = x * o.w / 2, lz = z * o.d / 2;
      return [m[0] + c * lx + s * lz, m[1] + y * o.h / 2, m[2] - s * lx + c * lz];
    });
  }
  function solid(o, colour, alpha) {
    const p = corners(o), a = o.ry * Math.PI / 180, c = Math.cos(a), s = Math.sin(a);
    FACES.forEach(([f, n]) => {
      const world = [c * n[0] + s * n[2], n[1], -s * n[0] + c * n[2]];
      [0, 1, 2, 0, 2, 3].forEach((k) => vertex(p[f[k]], world, colour, alpha));
    });
  }
  const outline = (o, colour, alpha) => { const p = corners(o); EDGES.forEach(([a, b]) => line(p[a], p[b], colour, alpha)); };

  const shown = (o) => ['router', 'gateway', 'node'].includes(o.type) || (['wall', 'door', 'window'].includes(o.type) ? show.walls : show.objects);

  /* ---- measurements ---- */
  function linkData(o) {
    const st = S.status;
    if (S.source === 'recorded') {
      const last = S.frames[S.frames.length - 1];
      if (o.type !== 'gateway' || !last) return null;
      return {rssi: last.rssi, motion: Model.motion(S.frames), colour: [0.73, 0.55, 1.0], state: 'DIRAKAM'};
    }
    if (!st || !st.links) return null;
    const id = o.type === 'gateway' ? 0 : o.node;
    const l = st.links.find((x) => x.id === id);
    if (!l || (id === 0 && !st.quality.level)) return null;
    const colour = l.presence || l.fall ? [0.97, 0.32, 0.29] : !l.calibrated ? [0.55, 0.60, 0.66] :
      l.noise && l.motion > l.noise * 1.35 ? [0.82, 0.60, 0.13] : [0.25, 0.73, 0.31];
    return {rssi: l.rssi, motion: l.motion, colour, state: l.presence ? 'kehadiran dikesan' : !l.calibrated ? 'belajar' : 'tenang'};
  }

  /* First Fresnel zone of a link: a physics model from the drawn positions. */
  function fresnel(a, b, colour) {
    const p = Model.centre(a), q = Model.centre(b), len = Model.distance(a, b);
    if (len < 0.1) return;
    const dir = q.map((v, i) => (v - p[i]) / len);
    let side = [dir[2], 0, -dir[0]];
    const sl = Math.hypot(...side) || 1;
    side = sl < 1e-6 ? [1, 0, 0] : side.map((v) => v / sl);
    const up = [dir[1] * side[2] - dir[2] * side[1], dir[2] * side[0] - dir[0] * side[2], dir[0] * side[1] - dir[1] * side[0]];
    const radius = Model.fresnelRadius(len);
    const at = (u, angle) => {
      const r = radius * Math.sqrt(Math.max(0, 1 - (2 * u - 1) ** 2));
      return p.map((v, i) => v + dir[i] * len * u + (side[i] * Math.cos(angle) + up[i] * Math.sin(angle)) * r);
    };
    for (let k = 0; k < 8; k++) for (let i = 0; i < 24; i++) line(at(i / 24, k * Math.PI / 4), at((i + 1) / 24, k * Math.PI / 4), colour, 0.35);
    [0.25, 0.5, 0.75].forEach((u) => { for (let i = 0; i < 24; i++) line(at(u, i * Math.PI / 12), at(u, (i + 1) * Math.PI / 12), colour, 0.35); });
  }

  /* ---- scenes: each returns where the triangles, glass and lines start ---- */
  function buildRoom() {
    const {w, d, h} = env.room;
    count = 0;
    labels = [];
    const solids = env.objects.filter((o) => shown(o));
    if (mode === 'sim') paintFloor(w, d);
    else if (show.floor) solid({x: w / 2, y: -0.04, z: d / 2, w, h: 0.04, d, ry: 0}, [0.11, 0.13, 0.17], 1);
    solids.filter((o) => Model.TYPES[o.type][6] >= 0.7).forEach((o) => solid(o, Model.TYPES[o.type][5], 1));
    const glassStart = count;
    solids.filter((o) => Model.TYPES[o.type][6] < 0.7).forEach((o) => solid(o, Model.TYPES[o.type][5], Model.TYPES[o.type][6]));
    if (show.ceiling) solid({x: w / 2, y: h, z: d / 2, w, h: 0.03, d, ry: 0}, [0.45, 0.52, 0.62], 0.16);
    const lineStart = count;
    const grid = [0.17, 0.21, 0.27], frame = [0.34, 0.40, 0.49];
    if (show.grid) {
      const step = Math.max(w, d) > 12 ? 1 : 0.5;
      for (let x = 0; x <= w + 1e-6; x += step) line([x, 0, 0], [x, 0, d], grid);
      for (let z = 0; z <= d + 1e-6; z += step) line([0, 0, z], [w, 0, z], grid);
    }
    outline({x: w / 2, y: 0, z: d / 2, w, h, d, ry: 0}, frame, 0.55);
    if (show.axes) {
      line([0, 0.005, 0], [w + 0.4, 0.005, 0], [0.97, 0.32, 0.29]);
      line([0, 0, 0], [0, h + 0.4, 0], [0.25, 0.73, 0.31]);
      line([0, 0.005, 0], [0, 0.005, d + 0.4], [0.29, 0.64, 1]);
      labels.push([[w + 0.55, 0, 0], 'X ' + w + ' m', 'axis'], [[0, h + 0.55, 0], 'Y ' + h + ' m', 'axis'], [[0, 0, d + 0.55], 'Z ' + d + ' m', 'axis']);
    }
    solids.forEach((o) => outline(o, o.id === selected ? [1, 0.82, 0.2] : [0.05, 0.07, 0.09], 1));
    const router = env.objects.find((o) => o.type === 'router');
    if (router) env.objects.filter((o) => o.type === 'gateway' || o.type === 'node').forEach((o) => {
      const m = linkData(o), a = Model.centre(router), b = Model.centre(o);
      const colour = m ? m.colour : [0.38, 0.42, 0.48];
      if (show.links && mode === 'room') {
        /* dashed when there is no measurement for this link */
        const parts = m ? 1 : 16;
        for (let i = 0; i < parts; i += m ? 1 : 2)
          line(a.map((v, k) => v + (b[k] - v) * i / parts), a.map((v, k) => v + (b[k] - v) * (i + 1) / parts), colour);
        const mid = a.map((v, k) => (v + b[k]) / 2);
        labels.push([mid, m ? m.rssi.toFixed(0) + ' dBm · ' + m.motion.toFixed(3) : t('tiada data'), 'link']);
      }
      if (show.fresnel && !light) fresnel(router, o, colour);
    });
    env.objects.filter((o) => shown(o) && ['router', 'gateway', 'node'].includes(o.type)).forEach((o) => labels.push([[o.x, o.y + o.h + 0.12, o.z], o.name, 'dev']));
    if (mode === 'sim') env.objects.filter((o) => o.type === 'gateway' || o.type === 'node').forEach((o) => {
      if (!router) return;
      const a = Model.centre(router), b = Model.centre(o), m = linkData(o);
      line(a, b, [0.9, 0.92, 0.95], 0.8);
      labels.push([a.map((v, k) => (v + b[k]) / 2), t('simulasi') + ' ' + Model.predictRssi(env, router, b).toFixed(0) + ' dBm' +
        (m ? ' · ' + t('diukur') + ' ' + m.rssi.toFixed(0) + ' dBm' : ''), 'link']);
    });
    return [glassStart, lineStart];
  }

  /* Predicted RSSI at device height, cell by cell. A simulation, not a survey. */
  function paintFloor(w, d) {
    const router = env.objects.find((o) => o.type === 'router');
    const step = Math.max(light ? 0.4 : 0.2, Math.max(w, d) / (light ? 24 : 48));
    for (let x = 0; x < w - 1e-6; x += step) for (let z = 0; z < d - 1e-6; z += step) {
      const x1 = Math.min(w, x + step), z1 = Math.min(d, z + step);
      const rssi = router ? Model.predictRssi(env, router, [(x + x1) / 2, 0.8, (z + z1) / 2]) : -90;
      const colour = Charts.rgb(Model.clamp((rssi + 90) / 55, 0, 1));
      [[x, z], [x, z1], [x1, z1], [x, z], [x1, z1], [x1, z]].forEach(([px, pz]) => vertex([px, -0.01, pz], UP, colour, 1));
    }
  }

  /* Measured amplitude: subcarrier across, time towards the viewer, height and colour = amplitude. */
  function buildSurface() {
    count = 0;
    labels = [];
    const rows = light ? 30 : 60, skip = light ? 2 : 1;
    const frames = S.source === 'recorded' || (S.status && S.status.quality && S.status.quality.level) ? S.frames.slice(-rows) : [];
    const cols = [];
    for (let s = 0; s < 52; s += skip) cols.push(s);
    if (cols[cols.length - 1] !== 51) cols.push(51);
    const point = (r, s) => [(s / 51) * 6, Math.min(2.5, frames[r].norm[s]) * 1.1, (r + rows - frames.length) / (rows - 1) * 5];
    const shade = (v) => Charts.rgb(v / 2);
    for (let r = 0; r + 1 < frames.length; r++) for (let i = 0; i + 1 < cols.length; i++) {
      const q = [[r, cols[i]], [r, cols[i + 1]], [r + 1, cols[i + 1]], [r + 1, cols[i]]].map(([a, b]) => [point(a, b), shade(frames[a].norm[b])]);
      [0, 1, 2, 0, 2, 3].forEach((k) => vertex(q[k][0], UP, q[k][1], 1));
    }
    const glassStart = count, lineStart = count;
    const axis = [0.45, 0.52, 0.62];
    for (let i = 0; i <= 10; i++) line([i * 0.6, 0, 0], [i * 0.6, 0, 5], [0.17, 0.21, 0.27]);
    for (let j = 0; j <= 5; j++) line([0, 0, j], [6, 0, j], [0.17, 0.21, 0.27]);
    line([0, 0, 5], [6, 0, 5], axis); line([0, 0, 0], [0, 0, 5], axis); line([0, 0, 0], [0, 2.75, 0], axis);
    [1, 2].forEach((v) => { line([0, v * 1.1, 0], [0.12, v * 1.1, 0], axis); labels.push([[-0.25, v * 1.1, 0], v.toFixed(0), 'axis']); });
    labels.push([[0, -0.1, 5.35], '-26', 'axis'], [[3, -0.1, 5.45], 'subcarrier', 'axis'], [[6, -0.1, 5.35], '26', 'axis'],
      [[-0.45, 0, 0], '-' + rows + ' ' + t('bingkai'), 'axis'], [[-0.3, 0, 5], '0', 'axis'], [[0, 2.95, 0], t('amplitud relatif'), 'axis']);
    if (!frames.length) labels.push([[3, 1.2, 2.5], t('Tiada data CSI'), 'none']);
    return [glassStart, lineStart];
  }

  /* ---- rendering ---- */
  function init3d() {
    canvas = $('#view3d');
    gl = canvas.getContext('webgl', {antialias: true, alpha: false});
    if (!gl) return false;
    const shader = (type, source) => {
      const s = gl.createShader(type);
      gl.shaderSource(s, source);
      gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
      return s;
    };
    const program = gl.createProgram();
    gl.attachShader(program, shader(gl.VERTEX_SHADER, `attribute vec3 p, n; attribute vec4 c; uniform mat4 vp; varying vec4 col;
      void main(){ float light = dot(n, n) > 0.0 ? 0.55 + 0.45 * max(dot(normalize(n), normalize(vec3(0.4, 0.85, 0.3))), 0.0) : 1.0;
      col = vec4(c.rgb * light, c.a); gl_Position = vp * vec4(p, 1.0); }`));
    gl.attachShader(program, shader(gl.FRAGMENT_SHADER, 'precision mediump float; varying vec4 col; void main(){ gl_FragColor = col; }'));
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    buffer = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(gl.ARRAY_BUFFER, data.byteLength, gl.DYNAMIC_DRAW);
    [['p', 3, 0], ['n', 3, 12], ['c', 4, 24]].forEach(([name, size, offset]) => {
      const loc = gl.getAttribLocation(program, name);
      gl.enableVertexAttribArray(loc);
      gl.vertexAttribPointer(loc, size, gl.FLOAT, false, STRIDE * 4, offset);
    });
    uniforms = {vp: gl.getUniformLocation(program, 'vp')};
    canvas.addEventListener('webglcontextlost', (e) => { e.preventDefault(); gl = null; fail(); });
    return true;
  }
  function fail() {
    $('#view3d').hidden = true;
    $('#no3d').hidden = false;
  }

  function render() {
    queued = false;
    if (!gl || S.tab !== 'sandbox' || document.hidden) return;
    const wait = 33 - (performance.now() - lastDraw);       /* at most 30 frames a second */
    if (wait > 1) return request(wait);
    lastDraw = performance.now();
    const ratio = light ? 1 : Math.min(devicePixelRatio || 1, 2);
    const w = Math.round(canvas.clientWidth * ratio), h = Math.round(canvas.clientHeight * ratio);
    if (!w || !h) return;
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    const [glass, lines] = mode === 'surface' ? buildSurface() : buildRoom();
    cam = Model.camera(view, w / h);
    gl.viewport(0, 0, w, h);
    gl.clearColor(0.043, 0.055, 0.067, 1);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.uniformMatrix4fv(uniforms.vp, false, cam.vp);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, data.subarray(0, count * STRIDE));
    gl.enable(gl.DEPTH_TEST);
    gl.disable(gl.BLEND);
    gl.depthMask(true);
    gl.drawArrays(gl.TRIANGLES, 0, glass);
    gl.drawArrays(gl.LINES, lines, count - lines);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.depthMask(false);
    gl.drawArrays(gl.TRIANGLES, glass, lines - glass);
    gl.depthMask(true);
    placeLabels();
  }
  function request(delay) {
    if (queued) return;
    queued = true;
    if (delay) setTimeout(() => requestAnimationFrame(render), delay);
    else requestAnimationFrame(render);
  }

  const pool = [];
  function placeLabels() {
    const box = $('#labels3d'), list = show.labels ? labels : [];
    while (pool.length < list.length) { const n = el('span'); pool.push(n); box.append(n); }
    pool.forEach((n, i) => {
      const item = list[i], at = item && Model.project(cam, item[0]);
      n.hidden = !at || Math.abs(at[0]) > 1 || Math.abs(at[1]) > 1;
      if (n.hidden) return;
      n.textContent = item[1];
      n.className = item[2];
      n.style.left = (at[0] + 1) * 50 + '%';
      n.style.top = (1 - at[1]) * 50 + '%';
    });
  }

  /* ---- camera and pointer ---- */
  function frameView(kind) {
    const {w, d} = env.room;
    if (mode === 'surface') Object.assign(view, {yaw: 0.55, pitch: 0.6, dist: 11, target: [3, 0.6, 2.5]});
    else Object.assign(view, {yaw: kind === 'top' ? 0 : 0.7, pitch: kind === 'top' ? 1.55 : 0.75, dist: Math.max(w, d) * 1.7 + 1, target: [w / 2, 0.6, d / 2]});
    request();
  }
  function screen(e) {
    const r = canvas.getBoundingClientRect();
    return [(e.clientX - r.left) / r.width * 2 - 1, 1 - (e.clientY - r.top) / r.height * 2];
  }
  function pickObject(e) {
    const dir = Model.ray(cam, ...screen(e));
    let best = null, near = Infinity;
    env.objects.filter(shown).forEach((o) => {
      /* small devices get a larger touch target */
      const target = o.w < 0.4 && o.h < 0.2 ? {...o, y: o.y - 0.1, w: 0.4, h: 0.3, d: 0.4} : o;
      const hit = Model.hit(target, cam.eye, dir);
      if (hit !== null && hit < near) { near = hit; best = o; }
    });
    return best;
  }
  /* Where the pointer meets the horizontal plane at height y. */
  function ground(e, y) {
    const dir = Model.ray(cam, ...screen(e));
    const k = (y - cam.eye[1]) / dir[1];
    return dir[1] && k > 0 ? [cam.eye[0] + dir[0] * k, cam.eye[2] + dir[2] * k] : null;
  }
  function pan(dx, dy) {
    const k = view.dist / canvas.clientHeight * 0.85;
    view.target = view.target.map((v, i) => v - cam.right[i] * dx * k + cam.up[i] * dy * k);
  }
  function pointer() {
    const touches = new Map();
    let start = null, moved = 0, pinch = null, drag = null;
    canvas.addEventListener('pointerdown', (e) => {
      canvas.setPointerCapture(e.pointerId);
      touches.set(e.pointerId, e);
      start = e; moved = 0; pinch = null; drag = null;
      if (moving && mode !== 'surface' && touches.size === 1 && cam) {
        const o = pickObject(e), at = o && ground(e, o.y + o.h / 2);
        if (o && at) { drag = {o, dx: o.x - at[0], dz: o.z - at[1]}; select(o.id); }
      }
    });
    canvas.addEventListener('pointermove', (e) => {
      const last = touches.get(e.pointerId);
      if (!last || !cam) return;
      touches.set(e.pointerId, e);
      const dx = e.clientX - last.clientX, dy = e.clientY - last.clientY;
      moved += Math.abs(dx) + Math.abs(dy);
      if (touches.size === 2) {
        const [a, b] = [...touches.values()], gap = Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY);
        if (pinch) view.dist = Model.clamp(view.dist * pinch / gap, 1, 80);
        pinch = gap;
        pan(dx / 2, dy / 2);
      } else if (drag) {
        const at = ground(e, drag.o.y + drag.o.h / 2);
        if (at) {
          const snap = (v, max) => Math.round(Model.clamp(v, 0, max) * 20) / 20;
          drag.o.x = snap(at[0] + drag.dx, env.room.w);
          drag.o.z = snap(at[1] + drag.dz, env.room.d);
          changed();
        }
      } else if (e.shiftKey || (e.buttons & 2)) pan(dx, dy);
      else {
        view.yaw -= dx * 0.008;
        view.pitch = Model.clamp(view.pitch + dy * 0.006, 0.05, 1.55);
      }
      request();
    });
    const end = (e) => {
      if (!touches.delete(e.pointerId)) return;
      if (!drag && moved < 8 && e.type === 'pointerup' && mode !== 'surface' && cam && start) { const o = pickObject(e); select(o ? o.id : null); }
      drag = null; pinch = null;
    };
    canvas.addEventListener('pointerup', end);
    canvas.addEventListener('pointercancel', end);
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
    canvas.addEventListener('wheel', (e) => { e.preventDefault(); view.dist = Model.clamp(view.dist * Math.exp(e.deltaY * 0.001), 1, 80); request(); }, {passive: false});
    canvas.addEventListener('keydown', (e) => {
      const turn = {ArrowLeft: [0.1, 0], ArrowRight: [-0.1, 0], ArrowUp: [0, 0.08], ArrowDown: [0, -0.08]}[e.key];
      if (turn) { view.yaw += turn[0]; view.pitch = Model.clamp(view.pitch + turn[1], 0.05, 1.55); }
      else if (e.key === '+' || e.key === '=') view.dist = Model.clamp(view.dist * 0.9, 1, 80);
      else if (e.key === '-') view.dist = Model.clamp(view.dist * 1.1, 1, 80);
      else return;
      e.preventDefault();
      request();
    });
  }

  /* ---- editor panel ---- */
  function changed() {
    stored = true;
    keep.set('env', env);
    properties();
    facts();
    request();
  }
  function select(id) {
    selected = id;
    $('#objList').value = id === null ? '' : id;
    properties();
    request();
  }
  function properties() {
    const o = env.objects.find((x) => x.id === selected);
    $('#props').hidden = !o;
    if (!o) return;
    document.querySelectorAll('#props [data-prop]').forEach((i) => { if (document.activeElement !== i) i.value = o[i.dataset.prop]; });
    $('#props [data-prop=node]').parentElement.hidden = o.type !== 'node';
  }
  function lists() {
    $('#objList').replaceChildren(...[null, ...env.objects].map((o) => {
      const n = el('option', o ? o.name : '-- ' + t('pilih objek') + ' --');
      n.value = o ? o.id : '';
      return n;
    }));
    $('#objList').value = selected === null ? '' : selected;
    ['w', 'd', 'h'].forEach((k) => { $('#room_' + k).value = env.room[k]; });
    $('#envName').value = env.name;
  }
  /* Geometry from the drawing next to what the radio suggests. */
  function facts() {
    const router = env.objects.find((o) => o.type === 'router');
    const rows = !router ? [] : env.objects.filter((o) => o.type === 'gateway' || o.type === 'node').map((o) => {
      const m = linkData(o), crossing = Model.blockers(env, router, o);
      return [o.name, Model.distance(router, o).toFixed(1) + ' m', m ? Model.rssiMetres(m.rssi).toFixed(0) + ' m' : '--',
        crossing.length ? crossing.map((b) => b.name).join(', ') : t('tiada'), t(m ? m.state : 'tiada data')];
    });
    listTable($('#facts'), rows, ['Pautan', 'Jarak (lukisan)', 'Jarak (anggaran RSSI)', 'Memotong laluan', 'Keadaan'], 'Letakkan router dan ESP32');
    const placed = env.objects.filter((o) => o.type === 'node').map((o) => o.node);
    const missing = ((S.status && S.status.links) || []).filter((l) => l.id && !placed.includes(l.id)).map((l) => l.id);
    $('#nodeNote').textContent = missing.length ? t('Nod aktif belum diletakkan:') + ' ' + missing.join(', ') : '';
  }
  function load(next) {
    env = next;
    selected = null;
    keep.set('env', env);
    stored = true;
    lists(); properties(); facts();
    frameView();
  }
  /* First visit in this browser: take the room saved on the device, if any. */
  async function loadFromDevice() {
    if (loaded) return;
    loaded = true;
    if (stored) return;
    const saved = Model.cleanEnv(await api('/api/env').catch(() => null));
    if (saved) load(saved);
  }

  function update(fresh) {
    const now = performance.now();
    if (now - lastData < 200) return;              /* measurements redraw at 5 Hz */
    lastData = now;
    if (fresh || mode !== 'surface') { facts(); request(); }
  }

  function init() {
    let ok = false;
    try { ok = init3d(); } catch (e) { ok = false; }
    if (!ok) fail(); else pointer();
    $('#addType').replaceChildren(...Object.entries(Model.TYPES).map(([k, v]) => { const o = el('option', t(v[0])); o.value = k; return o; }));
    $('#addType').value = 'wall';
    $('#addBtn').addEventListener('click', () => {
      if (env.objects.length >= Model.MAX_OBJECTS) return say('Had 32 objek dicapai');
      const o = Model.object(env, $('#addType').value);
      o.name = t(Model.TYPES[o.type][0]) + (o.node ? ' ' + o.node : ' ' + o.id);
      env.objects.push(o);
      selected = o.id;
      lists(); changed();
    });
    $('#objList').addEventListener('change', (e) => select(e.target.value ? +e.target.value : null));
    document.querySelectorAll('#props [data-prop]').forEach((input) => input.addEventListener('change', () => {
      const i = env.objects.findIndex((x) => x.id === selected);
      if (i < 0) return;
      const next = {...env.objects[i], [input.dataset.prop]: input.value};
      env.objects[i] = Model.cleanEnv({version: 1, room: env.room, objects: [next]}).objects[0];
      lists(); changed();
    }));
    $('#delBtn').addEventListener('click', () => {
      env.objects = env.objects.filter((o) => o.id !== selected);
      selected = null;
      lists(); changed();
    });
    ['w', 'd', 'h'].forEach((k) => $('#room_' + k).addEventListener('change', (e) => {
      env.room = Model.cleanEnv({version: 1, room: {...env.room, [k]: e.target.value}, objects: []}).room;
      lists(); changed(); frameView();
    }));
    $('#envName').addEventListener('change', (e) => { env.name = e.target.value.trim() || 'Bilik'; changed(); });
    document.querySelectorAll('[data-show]').forEach((c) => c.addEventListener('change', () => { show[c.dataset.show] = c.checked; request(); }));
    document.querySelectorAll('[data-mode3d]').forEach((b) => b.addEventListener('click', () => {
      mode = b.dataset.mode3d;
      document.querySelectorAll('[data-mode3d]').forEach((o) => o.classList.toggle('on', o === b));
      $('#editor').hidden = mode === 'surface';
      $('#surfaceNote').hidden = mode !== 'surface';
      $('#simNote').hidden = $('#simScale').hidden = mode !== 'sim';
      frameView();
    }));
    $('#camTop').addEventListener('click', () => frameView('top'));
    $('#camReset').addEventListener('click', () => frameView());
    $('#camPersp').addEventListener('click', () => { Object.assign(view, {yaw: 0.7, pitch: 0.45}); request(); });
    [['#rotL', 'ry', -15], ['#rotR', 'ry', 15], ['#scaleDown', 'size', 1 / 1.1], ['#scaleUp', 'size', 1.1]].forEach(([id, what, by]) => $(id).addEventListener('click', () => {
      const i = env.objects.findIndex((x) => x.id === selected);
      if (i < 0) return;
      const o = {...env.objects[i]};
      if (what === 'ry') o.ry = (o.ry + by) % 360;
      else ['w', 'h', 'd'].forEach((k) => { o[k] = Math.round(o[k] * by * 1000) / 1000; });
      env.objects[i] = Model.cleanEnv({version: 1, room: env.room, objects: [o]}).objects[0];
      changed();
    }));
    $('#moveBtn').addEventListener('click', () => { moving = !moving; $('#moveBtn').classList.toggle('on', moving); });
    $('#lightMode').checked = light;
    $('#lightMode').addEventListener('change', (e) => { light = e.target.checked; keep.set('light', light); request(); });
    $('#envReset').addEventListener('click', () => { if (confirm(t('Set semula persekitaran kepada asal?'))) load(Model.defaultEnv()); });
    $('#envSave').addEventListener('click', () => run(() => api('/api/env', 'POST', env), 'Disimpan pada peranti'));
    $('#envLoad').addEventListener('click', () => run(async () => {
      const saved = Model.cleanEnv(await api('/api/env'));
      if (!saved) throw new Error(t('Tiada persekitaran tersimpan pada peranti'));
      load(saved);
    }, 'Dimuatkan daripada peranti'));
    $('#envExport').addEventListener('click', () => download('cvismo-env-' + stamp() + '.json', JSON.stringify(env, null, 1), 'application/json'));
    $('#envImport').addEventListener('change', async (e) => {
      const file = e.target.files[0];
      e.target.value = '';
      if (!file) return;
      let next = null;
      try { next = file.size < 100000 ? Model.cleanEnv(JSON.parse(await file.text())) : null; } catch (x) { next = null; }
      if (!next) return say('Fail persekitaran tidak sah');
      load(next);
    });
    window.addEventListener('resize', () => request());
    lists(); properties(); facts(); frameView();
  }

  return {init, update, loadFromDevice, getEnv: () => env, setEnv: load, envName: () => env.name, relist: () => { lists(); facts(); request(); }};
})();
