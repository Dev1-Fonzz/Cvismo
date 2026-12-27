'use strict';
/* Small WebGL2 renderer: rounded solids, sun light, soft shadows. No libraries. */
const Scene = (() => {
  const VS = `#version 300 es
in vec3 p; in vec3 n; uniform mat4 vp, m, lvp; uniform vec3 half_, rad_;
out vec3 wn, wp; out vec4 lp;
void main(){
  /* p is a unit cube: its outer band is bent into a rounded edge of radius rad_.x */
  float r = min(rad_.x, min(half_.x, min(half_.y, half_.z)));
  vec3 q = p * half_, c = clamp(q, -(half_ - r), half_ - r), d = q - c;
  vec3 nn = length(d) > 0.0 ? normalize(d) : n;
  vec3 pos = c + nn * r;
  wp = (m * vec4(pos, 1.)).xyz; wn = mat3(m) * nn; lp = lvp * vec4(wp, 1.);
  gl_Position = vp * vec4(wp, 1.);
}`;
  const FS = `#version 300 es
precision highp float; precision highp sampler2DShadow;
in vec3 wn, wp; in vec4 lp; uniform vec4 color; uniform vec3 eye; uniform int mode;
uniform sampler2DShadow sm;  uniform vec3 zone[8]; uniform int zones; uniform float time;
out vec4 o;
float hash(vec2 v){ return fract(sin(dot(v, vec2(12.9898, 78.233))) * 43758.5453); }
void main(){
  vec3 N = normalize(wn), L = normalize(vec3(.45, .85, .3)), V = normalize(eye - wp);
  vec3 base = color.rgb;
  if (mode == 1) {
    float plank = floor(wp.x * 1.6), row = floor((wp.z + hash(vec2(plank, 0.)) * 3.) * .45);
    float grain = sin(wp.z * 9. + sin(wp.x * 23.) * 1.5) * .018;
    base = vec3(.52, .37, .24) * (.82 + .28 * hash(vec2(plank, row))) + grain;
    base *= .86 + .14 * smoothstep(0., .04, abs(fract(wp.x * 1.6) - .5) * -1. + .5);
  }
  if (mode == 2) {
    float f = pow(1. - abs(dot(N, V)), 1.6);
    float scan = .82 + .18 * sin(wp.y * 38. - time * 5.);
    o = vec4(color.rgb * scan, (.5 + .5 * f) * color.a); return;
  }
  vec3 s = lp.xyz / lp.w * .5 + .5; float lit = 0.;
  for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++)
    lit += texture(sm, vec3(s.xy + vec2(x, y) / 1400., s.z - .0025));
  lit /= 25.;
  float diff = max(dot(N, L), 0.) * lit;
  vec3 amb = mix(vec3(.20, .18, .20), vec3(.46, .52, .64), N.y * .5 + .5);
  float spec = pow(max(dot(N, normalize(L + V)), 0.), color.a < 1. ? 90. : 30.) * lit;
  vec3 c = base * (amb + diff * vec3(1.05, .98, .88)) + spec * (color.a < 1. ? .7 : .12);
  c *= mix(.72, 1., smoothstep(0., .5, wp.y + (mode == 1 ? .5 : 0.)));
  for (int i = 0; i < zones; i++) {
    float d = distance(wp.xz, zone[i].xz);
    c += vec3(.95, .12, .2) * exp(-d * d * .45) * (.42 + .12 * sin(time * 3. - d * 3.)) * (mode == 1 ? 1. : .25);
  }
  o = vec4(pow(c, vec3(.95)), color.a);
}`;
  const size = 20;
  let gl, prog, canvas, mesh, shadowTex, fbo, objects = [], people = [], yaw = 0.65, pitch = 0.72, dist = 22, running = false;
  const U = {};

  function cube() {
    const P = [], N = [], I = [], S = 8;
    /* More vertices near the edges, where the rounding happens. */
    const t = (i) => { const u = i / S * 2 - 1; return Math.sin(u * Math.PI / 2); };
    for (let axis = 0; axis < 3; axis++) for (const side of [-1, 1]) {
      const start = P.length / 3, u = (axis + 1) % 3, v = (axis + 2) % 3;
      for (let j = 0; j <= S; j++) for (let i = 0; i <= S; i++) {
        const p = [0, 0, 0], n = [0, 0, 0];
        p[axis] = side; p[u] = t(i); p[v] = t(j); n[axis] = side;
        P.push(...p); N.push(...n);
      }
      for (let j = 0; j < S; j++) for (let i = 0; i < S; i++) {
        const a = start + j * (S + 1) + i, b = a + 1, c = a + S + 1, d = c + 1;
        I.push(a, b, d, a, d, c);
      }
    }
    return {P, N, I};
  }

  const mul = (a, b) => {
    const r = new Float32Array(16);
    for (let c = 0; c < 4; c++) for (let w = 0; w < 4; w++)
      for (let k = 0; k < 4; k++) r[c * 4 + w] += a[k * 4 + w] * b[c * 4 + k];
    return r;
  };
  const sub = (a, b) => a.map((v, i) => v - b[i]);
  const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
  const norm = (a) => { const l = Math.hypot(...a) || 1; return a.map((v) => v / l); };
  const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  function lookAt(e, c) {
    const z = norm(sub(e, c)), x = norm(cross([0, 1, 0], z)), y = cross(z, x);
    return new Float32Array([x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0, -dot(x, e), -dot(y, e), -dot(z, e), 1]);
  }
  const persp = (f, a, n, far) => new Float32Array([f / a, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + n) / (n - far), -1, 0, 0, 2 * far * n / (n - far), 0]);
  const ortho = (s, k) => new Float32Array([1 / s, 0, 0, 0, 0, 1 / s, 0, 0, 0, 0, -1 / (22 * k), 0, 0, 0, -1.05, 1]);

  /* A part: centre, half size, colour, corner radius, mode, tilt. */
  const part = (x, y, z, hx, hy, hz, col, r = 0.05, mode = 0, tilt = 0, turn = 0) => ({x, y, z, h: [hx, hy, hz], col, r, mode, tilt, turn});
  const rgb = (hex, a = 1) => [1, 3, 5].map((i) => parseInt(hex.substr(i, 2), 16) / 255).concat(a);

  /* Only what Cvismo really knows about: the router and its own units. */
  function furniture(o) {
    const cx = o.x + 0.5 - size / 2, cz = o.y + 0.5 - size / 2, out = [];
    const add = (x, y, z, a, b, c, col, r) => out.push(part(cx + x, y, cz + z, a, b, c, col, r));
    if (o.t === 'router') {
      add(0, 0.37, 0, 0.62, 0.37, 0.5, rgb('#8b6b4c'), 0.06);
      add(0, 0.86, 0, 0.52, 0.12, 0.36, rgb('#20242c'), 0.1);
      [-0.36, 0.36].forEach((s) => add(s, 1.38, -0.24, 0.035, 0.42, 0.035, rgb('#20242c'), 0.03));
      add(0, 0.99, 0.14, 0.07, 0.025, 0.07, rgb('#38e1ff'), 0.02);
    } else {
      add(0, 0.16, 0, 0.42, 0.16, 0.3, rgb('#12a150'), 0.09);
      add(0.24, 0.6, 0, 0.035, 0.32, 0.035, rgb('#1d2129'), 0.03);
    }
    return out;
  }

  /* Holographic figure. pose follows the trained posture index, standing by default. */
  function figure(x, z, pose) {
    const out = [], col = [1, 0.3, 0.42, 1];
    const K = 1.45; /* drawn slightly larger than life so it reads on a phone */
    const limb = (cx, cy, cz, hx, hy, hz, tilt) => out.push(part(x + cx * K, cy * K, z + cz * K, hx * K, hy * K, hz * K, col, 0.3, 2, tilt || 0));
    if ([3, 4, 5].includes(pose)) {
      limb(-0.85, 0.2, 0, 0.19, 0.19, 0.19); limb(-0.25, 0.18, 0, 0.42, 0.14, 0.24); limb(0.6, 0.14, -0.12, 0.5, 0.1, 0.1); limb(0.6, 0.14, 0.12, 0.5, 0.1, 0.1);
      return out;
    }
    const low = {1: 0.38, 2: 0.66, 6: 0.14, 7: 0.55, 8: 0.42}[pose] || 0;
    const bend = pose === 6 ? 0.9 : 0;
    const lean = Math.sin(bend) * 0.34;
    limb(0, 1.66 - low, lean * 2, 0.17, 0.19, 0.17);
    limb(0, 1.19 - low, lean, 0.25, 0.34, 0.15, bend);
    [-1, 1].forEach((s) => {
      if (pose === 9) limb(s * 0.34, 1.72, 0, 0.075, 0.34, 0.075);
      else limb(s * 0.36, 1.13 - low, lean, 0.075, 0.34, 0.075, bend * 0.6);
      if ([1, 7, 8].includes(pose)) {
        const hip = 0.82 - low;
        limb(s * 0.14, hip, 0.24, 0.11, 0.11, 0.34);
        limb(s * 0.14, Math.max(hip / 2, 0.14), 0.52, 0.095, Math.max(hip / 2, 0.14), 0.095);
      } else limb(s * 0.14, (0.84 - low) / 2, 0, 0.105, (0.84 - low) / 2, 0.11);
    });
    return out;
  }

  function init(el) {
    canvas = el;
    gl = el.getContext('webgl2', {antialias: true});
    if (!gl) return false;
    const sh = (type, src) => {
      const s = gl.createShader(type);
      gl.shaderSource(s, src); gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
      return s;
    };
    prog = gl.createProgram();
    gl.attachShader(prog, sh(gl.VERTEX_SHADER, VS)); gl.attachShader(prog, sh(gl.FRAGMENT_SHADER, FS));
    gl.linkProgram(prog); gl.useProgram(prog);
    ['vp', 'm', 'lvp', 'half_', 'rad_', 'color', 'eye', 'mode', 'sm', 'zone', 'zones', 'time'].forEach((n) => { U[n] = gl.getUniformLocation(prog, n); });
    mesh = cube();
    const attr = (name, data) => {
      const b = gl.createBuffer(), loc = gl.getAttribLocation(prog, name);
      gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(data), gl.STATIC_DRAW);
      gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, 3, gl.FLOAT, false, 0, 0);
    };
    attr('p', mesh.P); attr('n', mesh.N);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(mesh.I), gl.STATIC_DRAW);
    shadowTex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, shadowTex);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, 1536, 1536);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    fbo = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, shadowTex, 0);
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);

    let last = null, pinch = 0;
    const touches = new Map();
    el.addEventListener('pointerdown', (e) => { el.setPointerCapture(e.pointerId); touches.set(e.pointerId, e); last = e; pinch = 0; });
    const end = (e) => { touches.delete(e.pointerId); last = null; pinch = 0; };
    el.addEventListener('pointerup', end); el.addEventListener('pointercancel', end);
    el.addEventListener('pointermove', (e) => {
      if (!touches.has(e.pointerId)) return;
      touches.set(e.pointerId, e);
      if (touches.size === 2) {
        const [a, b] = [...touches.values()], d = Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY);
        if (pinch) dist = Math.min(size * 2.4, Math.max(size * 0.5, dist * pinch / d));
        pinch = d;
      } else if (last) {
        yaw -= (e.clientX - last.clientX) * 0.008;
        pitch = Math.min(1.45, Math.max(0.25, pitch + (e.clientY - last.clientY) * 0.005));
        last = e;
      }
      draw();
    });
    return true;
  }

  function paint(list, vp, time, shadow) {
    for (const p of list) {
      if (shadow && (p.mode === 2 || p.col[3] < 1)) continue;
      const c = Math.cos(p.tilt), s = Math.sin(p.tilt);
      const a = Math.cos(p.turn), b = Math.sin(p.turn);
      gl.uniformMatrix4fv(U.m, false, [a, 0, -b, 0, b * s, c, a * s, 0, b * c, -s, a * c, 0, p.x, p.y, p.z, 1]);
      gl.uniform3fv(U.half_, p.h); gl.uniform3f(U.rad_, p.r, 0, 0);
      gl.uniform4fv(U.color, p.col); gl.uniform1i(U.mode, p.mode);
      gl.drawElements(gl.TRIANGLES, mesh.I.length, gl.UNSIGNED_SHORT, 0);
    }
  }

  function draw(now = performance.now()) {
    if (!gl || !canvas.clientWidth) return;
    const w = Math.round(canvas.clientWidth * Math.min(devicePixelRatio, 2)), h = Math.round(w * 0.82);
    if (canvas.width !== w) { canvas.width = w; canvas.height = h; }
    const time = now / 1000;
    const floor = [part(0, -0.25, 0, size / 2 + 0.2, 0.25, size / 2 + 0.2, [1, 1, 1, 1], 0.08, 1)];
    const figures = people.flatMap((p) => figure(p.x, p.z, p.pose).map((q) => ({...q, y: q.y + p.level})));
    const k = size / 20, lvp = mul(ortho(15 * k, k), lookAt([9 * k, 17 * k, 6 * k], [0, 0, 0]));
    const eye = [Math.sin(yaw) * Math.cos(pitch) * dist, Math.sin(pitch) * dist, Math.cos(yaw) * Math.cos(pitch) * dist];
    const vp = mul(persp(2.9, w / h, 1, 250), lookAt(eye, [0, 0, 0]));
    const zones = people.slice(0, 8).flatMap((p) => [p.x, 0, p.z]);
    gl.enable(gl.DEPTH_TEST);
    gl.uniform1i(U.sm, 0); gl.uniform1f(U.time, time);
    gl.uniform1i(U.zones, zones.length / 3);
    if (zones.length) gl.uniform3fv(U.zone, zones);
    gl.uniformMatrix4fv(U.lvp, false, lvp);
    /* shadow pass */
    gl.bindTexture(gl.TEXTURE_2D, null);
    gl.bindFramebuffer(gl.FRAMEBUFFER, fbo); gl.viewport(0, 0, 1536, 1536); gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.uniformMatrix4fv(U.vp, false, lvp);
    paint(objects, lvp, time, true);
    /* colour pass */
    gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, w, h);
    gl.bindTexture(gl.TEXTURE_2D, shadowTex);
    gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.uniformMatrix4fv(U.vp, false, vp); gl.uniform3fv(U.eye, eye);
    paint(floor, vp, time);
    paint(objects.filter((p) => p.col[3] === 1), vp, time);
    gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false);
    paint(objects.filter((p) => p.col[3] < 1), vp, time);
    paint(figures, vp, time);
    gl.depthMask(true); gl.disable(gl.BLEND);
  }

  /* Animate only while somebody is shown and the page is visible. */
  function loop(now) {
    if (!people.length) { running = false; draw(); return; }
    if (!document.hidden) draw(now);
    setTimeout(() => requestAnimationFrame(loop), 50);
  }

  function update(items, persons) {
    objects = items.flatMap(furniture);
    people = persons;
    if (people.length && !running) { running = true; requestAnimationFrame(loop); } else if (!running) draw();
  }

  return {init, update, draw};
})();
