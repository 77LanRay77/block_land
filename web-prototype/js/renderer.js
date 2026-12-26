/* 方嶼 — WebGL2 渲染器 */
const M4 = {
  mul(a, b) { const o = new Float32Array(16); for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3]; return o; },
  persp(fy, asp, n, f) { const t = 1 / Math.tan(fy / 2), o = new Float32Array(16); o[0] = t / asp; o[5] = t; o[10] = (f + n) / (n - f); o[11] = -1; o[14] = 2 * f * n / (n - f); return o; },
  inv(m) {
    const o = new Float32Array(16), [a, b, c, d, e, f, g, h, i, j, k, l, n, p, q, r] = m;
    const A = a * f - b * e, B = a * g - c * e, C = a * h - d * e, D = b * g - c * f, E = b * h - d * f, F = c * h - d * g, G = i * p - j * n, H = i * q - k * n, I = i * r - l * n, J = j * q - k * p, K = j * r - l * p, L = k * r - l * q;
    const t = 1 / (A * L - B * K + C * J + D * I - E * H + F * G);
    o[0] = (f * L - g * K + h * J) * t; o[1] = (c * K - b * L - d * J) * t; o[2] = (p * F - q * E + r * D) * t; o[3] = (k * E - j * F - l * D) * t;
    o[4] = (g * I - e * L - h * H) * t; o[5] = (a * L - c * I + d * H) * t; o[6] = (q * C - n * F - r * B) * t; o[7] = (i * F - k * C + l * B) * t;
    o[8] = (e * K - f * I + h * G) * t; o[9] = (b * I - a * K - d * G) * t; o[10] = (n * E - p * C + r * A) * t; o[11] = (j * C - i * E - l * A) * t;
    o[12] = (f * H - e * J - g * G) * t; o[13] = (a * J - b * H + c * G) * t; o[14] = (p * B - n * D - q * A) * t; o[15] = (i * D - j * B + k * A) * t; return o;
  },
  id() { const o = new Float32Array(16); o[0] = o[5] = o[10] = o[15] = 1; return o; },
  /* 平移 × Ry × Rx × Rz × 縮放 */
  trs(x, y, z, ry = 0, rx = 0, rz = 0, s = 1) {
    const cy = Math.cos(ry), sy = Math.sin(ry), cx = Math.cos(rx), sx = Math.sin(rx), cz = Math.cos(rz), sz = Math.sin(rz), o = new Float32Array(16);
    o[0] = (cy * cz + sy * sx * sz) * s; o[1] = cx * sz * s; o[2] = (-sy * cz + cy * sx * sz) * s;
    o[4] = (-cy * sz + sy * sx * cz) * s; o[5] = cx * cz * s; o[6] = (sy * sz + cy * sx * cz) * s;
    o[8] = sy * cx * s; o[9] = -sx * s; o[10] = cy * cx * s; o[12] = x; o[13] = y; o[14] = z; o[15] = 1; return o;
  }
};

/* 依一天中的時刻決定天空、陽光與環境色（線性色彩） */
function computeEnv(t, o = {}) {
  const sm = (a, b, x) => { x = Math.max(0, Math.min(1, (x - a) / (b - a))); return x * x * (3 - 2 * x); }, L = (a, b, k) => a.map((v, i) => v + (b[i] - v) * k), X = (a, k) => a.map(v => v * k);
  const D = .65, th = t < D ? t / D * Math.PI : Math.PI + (t - D) / (1 - D) * Math.PI;
  const s = [Math.cos(th), Math.sin(th) * .88, Math.sin(th) * .475], e = s[1], rain = o.rain || 0;
  const day = sm(-.10, .24, e), night = 1 - sm(-.17, .03, e), tw = Math.exp(-Math.pow((e - .015) / .16, 2)) * (1 - rain * .7);
  let zen = L([.006, .011, .036], [.085, .25, .62], day), hor = L([.020, .038, .085], [.46, .67, .84], day);
  zen = L(zen, [.13, .13, .34], tw * .6); hor = L(hor, [.72, .40, .30], tw * .78);
  const grey = .30 * day + .012; zen = L(zen, [grey * .8, grey * .9, grey], rain * .85); hor = L(hor, [grey * 1.25, grey * 1.35, grey * 1.45], rain * .85);
  const isDay = e > -.015, sunC = isDay ? X(L([1, .42, .14], [1, .90, .72], sm(0, .34, e)), 2.45 * sm(-.015, .13, e) * (1 - rain * .85)) : X([.34, .47, .84], .46 * sm(.015, .17, -e) * (1 - rain * .8));
  let ambS = L([.050, .080, .165], [.36, .49, .70], day), ambG = L([.018, .026, .05], [.22, .20, .15], day); ambS = L(ambS, [.42, .33, .42], tw * .5); ambS = X(ambS, 1 - rain * .25);
  const morn = Math.max(0, 1 - Math.min(Math.abs(t - .015), Math.abs(t - 1.015)) / .085);
  return {
    t, e, day, night, tw, sun: s, light: isDay ? s : s.map(v => -v), sunC, ambS, ambG, zen, hor, glow: L([1, .80, .52], [1.35, .46, .13], tw), glowW: (.30 * day + .95 * tw) * (1 - rain * .9),
    mist: .0011 + .0085 * morn + rain * .004, mistTop: 64, haze: .0011 + rain * .004, cloud: .50 - rain * .26 - tw * .02, star: night * (1 - rain)
  };
}

class Renderer {
  constructor(canvas) {
    const gl = this.gl = canvas.getContext('webgl2', { antialias: false, alpha: false, depth: false, stencil: false, powerPreference: 'high-performance' });
    if (!gl) throw new Error('NO_WEBGL2');
    this.canvas = canvas; this.hdr = !!gl.getExtension('EXT_color_buffer_float'); this.aniso = gl.getExtension('EXT_texture_filter_anisotropic');
    this.q = { shadows: true, msaa: 4, bloom: true, detail: 5, scale: 1, bright: .5 };
    this.progs = {}; this.meshes = new Map(); this.stat = { draws: 0, quads: 0, secs: 0 }; this.w = this.h = 0; this.frame = 0;
    this.ubo = gl.createBuffer(); this.ud = new Float32Array(112); gl.bindBuffer(gl.UNIFORM_BUFFER, this.ubo); gl.bufferData(gl.UNIFORM_BUFFER, 448, gl.DYNAMIC_DRAW); gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, this.ubo);
    // 共用索引緩衝
    this.maxQuads = 40000; const ix = new Uint32Array(this.maxQuads * 6); for (let i = 0, v = 0, k = 0; i < this.maxQuads; i++, v += 4) { ix[k++] = v; ix[k++] = v + 1; ix[k++] = v + 2; ix[k++] = v; ix[k++] = v + 2; ix[k++] = v + 3; }
    this.ibo = gl.createBuffer(); gl.bindVertexArray(null); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.ibo); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, ix, gl.STATIC_DRAW);
    this.emptyVAO = gl.createVertexArray(); this.vis = [];
    this._noise(); this._shadowMap(2048); this._boxes(); this._parts(); this._lines(); this._beam();
  }
  /* ───────── 著色器 ───────── */
  prog(name, ...defs) {
    if (!this.hdr) defs.push('LDR');
    const key = name + defs.join(); if (this.progs[key]) return this.progs[key];
    const gl = this.gl, mk = (type, src) => { const s = gl.createShader(type); gl.shaderSource(s, src.replace('#version 300 es\n', '#version 300 es\n' + defs.map(d => '#define ' + d + '\n').join(''))); gl.compileShader(s); return s; };
    const p = gl.createProgram(), v = mk(gl.VERTEX_SHADER, Shaders[name].v), f = mk(gl.FRAGMENT_SHADER, Shaders[name].f); gl.attachShader(p, v); gl.attachShader(p, f); gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error('著色器 ' + key + '：' + (gl.getShaderInfoLog(v) || '') + (gl.getShaderInfoLog(f) || '') + gl.getProgramInfoLog(p));
    const o = { p, u: {} }, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS), bi = gl.getUniformBlockIndex(p, 'Frame');
    if (bi !== gl.INVALID_INDEX) gl.uniformBlockBinding(p, bi, 0);
    gl.useProgram(p);
    for (let i = 0; i < n; i++) { const nm = gl.getActiveUniform(p, i).name, l = gl.getUniformLocation(p, nm); if (l) o.u[nm] = l; }
    for (const [nm, un] of [['uTex', 0], ['uNoise', 1], ['uShadow', 2], ['uA', 3], ['uB', 4]]) if (o.u[nm]) gl.uniform1i(o.u[nm], un);
    return this.progs[key] = o;
  }
  setTextures(t) {
    const gl = this.gl, S = t.size, lv = Math.log2(S) + 1; this.tex = gl.createTexture(); gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D_ARRAY, this.tex);
    gl.texStorage3D(gl.TEXTURE_2D_ARRAY, lv, gl.SRGB8_ALPHA8, S, S, t.layers); gl.texSubImage3D(gl.TEXTURE_2D_ARRAY, 0, 0, 0, 0, S, S, t.layers, gl.RGBA, gl.UNSIGNED_BYTE, t.data); gl.generateMipmap(gl.TEXTURE_2D_ARRAY);
    gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR); gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D_ARRAY, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    if (this.aniso) gl.texParameterf(gl.TEXTURE_2D_ARRAY, this.aniso.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(8, gl.getParameter(this.aniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
  }
  _noise() {
    const gl = this.gl, S = 256, d = new Uint8Array(S * S * 4), r = Core.rng(20260);
    const mk = (p0, oct) => { const Ls = []; let a = 1, t = 0; for (let o = 0; o < oct; o++) { const P = p0 << o, g = new Float32Array(P * P); for (let i = 0; i < g.length; i++) g[i] = r(); Ls.push([P, g, a]); t += a; a *= .5; } return (x, y) => { let s = 0; for (const [P, g, w] of Ls) { const fx = x / S * P, fy = y / S * P, x0 = fx | 0, y0 = fy | 0; let u = fx - x0, v = fy - y0; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); const x1 = (x0 + 1) % P, y1 = (y0 + 1) % P; s += w * ((g[y0 * P + x0] * (1 - u) + g[y0 * P + x1] * u) * (1 - v) + (g[y1 * P + x0] * (1 - u) + g[y1 * P + x1] * u) * v); } return s / t; }; };
    const a = mk(8, 5), b = mk(8, 5), c = mk(64, 2), norm = f => { let lo = 1, hi = 0; const o = new Float32Array(S * S); for (let i = 0; i < S * S; i++) { const v = o[i] = f(i % S, i / S | 0); if (v < lo) lo = v; if (v > hi) hi = v; } return o.map(v => (v - lo) / (hi - lo)); }, A = norm(a), B = norm(b), C2 = norm(c);
    for (let i = 0; i < S * S; i++) { d[i * 4] = A[i] * 255; d[i * 4 + 1] = B[i] * 255; d[i * 4 + 2] = C2[i] * 255; d[i * 4 + 3] = r() * 255; }
    this.noise = gl.createTexture(); gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, this.noise); gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, S, S, 0, gl.RGBA, gl.UNSIGNED_BYTE, d); gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);
  }
  _shadowMap(size) {
    const gl = this.gl; this.shadowSize = size; this.shadowTex = gl.createTexture(); gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, this.shadowTex); gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, size, size);
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE], [gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE], [gl.TEXTURE_COMPARE_FUNC, gl.LEQUAL]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    this.shadowFB = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowFB); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.shadowTex, 0); gl.drawBuffers([gl.NONE]); gl.readBuffer(gl.NONE); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }
  _boxes() {
    const gl = this.gl, v = []; const F = [[[1, 0, 0], [[1, 0, 1], [1, 0, 0], [1, 1, 0], [1, 1, 1]]], [[-1, 0, 0], [[0, 0, 0], [0, 0, 1], [0, 1, 1], [0, 1, 0]]], [[0, 1, 0], [[0, 1, 1], [1, 1, 1], [1, 1, 0], [0, 1, 0]]], [[0, -1, 0], [[0, 0, 0], [1, 0, 0], [1, 0, 1], [0, 0, 1]]], [[0, 0, 1], [[0, 0, 1], [1, 0, 1], [1, 1, 1], [0, 1, 1]]], [[0, 0, -1], [[1, 0, 0], [0, 0, 0], [0, 1, 0], [1, 1, 0]]]];
    for (const [n, q] of F) for (const i of [0, 1, 2, 0, 2, 3]) v.push(...q[i], ...n);
    this.boxVAO = gl.createVertexArray(); gl.bindVertexArray(this.boxVAO); const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(v), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 24, 0); gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 3, gl.FLOAT, false, 24, 12);
    this.boxBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, this.boxBuf); for (let i = 0; i < 5; i++) { gl.enableVertexAttribArray(2 + i); gl.vertexAttribPointer(2 + i, 4, gl.FLOAT, false, 80, i * 16); gl.vertexAttribDivisor(2 + i, 1); } gl.bindVertexArray(null);
  }
  _parts() {
    const gl = this.gl; this.partVAO = gl.createVertexArray(); gl.bindVertexArray(this.partVAO); const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, 1, 1, 1, -1, -1, 1, -1]), gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    this.partBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, this.partBuf); for (let i = 0; i < 4; i++) { gl.enableVertexAttribArray(1 + i); gl.vertexAttribPointer(1 + i, 4, gl.FLOAT, false, 64, i * 16); gl.vertexAttribDivisor(1 + i, 1); } gl.bindVertexArray(null);
  }
  _lines() { const gl = this.gl; this.lineVAO = gl.createVertexArray(); gl.bindVertexArray(this.lineVAO); this.lineBuf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, this.lineBuf); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0); gl.bindVertexArray(null); }
  _beam() {
    const gl = this.gl, v = [], c = [[-1, -1], [1, -1], [1, 1], [-1, 1]], N = 10; for (let s = 0; s < N; s++) for (let k = 0; k < 4; k++) { const a = c[k], b = c[(k + 1) & 3], x0 = s / N, x1 = (s + 1) / N; v.push(x0, ...a, x1, ...a, x1, ...b, x0, ...a, x1, ...b, x0, ...b); }
    this.beamVAO = gl.createVertexArray(); gl.bindVertexArray(this.beamVAO); const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(v), gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0); gl.bindVertexArray(null); this.beamN = v.length / 3;
  }

  /* ───────── 網格管理 ───────── */
  upload(sec, m) {
    const gl = this.gl;
    if (!sec) { sec = { vao: gl.createVertexArray(), vbo: gl.createBuffer() }; gl.bindVertexArray(sec.vao); gl.bindBuffer(gl.ARRAY_BUFFER, sec.vbo); gl.enableVertexAttribArray(0); gl.vertexAttribIPointer(0, 3, gl.UNSIGNED_INT, 12, 0); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.ibo); gl.bindVertexArray(null); }
    gl.bindBuffer(gl.ARRAY_BUFFER, sec.vbo); gl.bufferData(gl.ARRAY_BUFFER, m.data, gl.STATIC_DRAW); sec.q = m.q; sec.o = [0, m.q[0], m.q[0] + m.q[1], m.q[0] + m.q[1] + m.q[2]]; sec.lit = m.lit; return sec;
  }
  setSection(c, s, m) { if (!m) { if (c.secs[s]) { this.freeSection(c.secs[s]); c.secs[s] = null; } return; } c.secs[s] = this.upload(c.secs[s], m); }
  freeSection(s) { this.gl.deleteBuffer(s.vbo); this.gl.deleteVertexArray(s.vao); }
  /* 單一方塊的獨立網格：掉落物、手持、裂痕 */
  blockMesh(id) {
    let m = this.meshes.get(id); if (m) return m;
    this.mini = this.mini || Core.makeMesher(); const bl = new Uint16Array(27), lt = new Uint8Array(27).fill(240); bl[13] = id;
    const g = new Uint16Array([13 | 38 << 5 | 7 << 11]); const r = this.mini({ bl, lt, W: 3 }, 1, 1, 0, 1, 1, 1, g, g, 0, 0); m = r ? this.upload(null, r) : null; this.meshes.set(id, m); return m;
  }

  /* ───────── 畫布大小與後製緩衝 ───────── */
  resize(w, h) {
    const gl = this.gl, s = this.q.scale, W = Math.max(2, Math.round(w * s)), H = Math.max(2, Math.round(h * s)), ms = this.q.msaa; if (this.canvas.width !== w || this.canvas.height !== h) { this.canvas.width = w; this.canvas.height = h; }
    if (this.w === W && this.h === H && this.ms === ms) return; this.w = W; this.h = H; this.ms = ms;
    for (const k of ['fbM', 'fbR']) if (this[k]) gl.deleteFramebuffer(this[k]); for (const k of ['rbC', 'rbD', 'rbD2']) if (this[k]) gl.deleteRenderbuffer(this[k]); if (this.colT) gl.deleteTexture(this.colT); if (this.bl) for (const b of this.bl) { gl.deleteTexture(b.t); gl.deleteFramebuffer(b.f); }
    this.fbM = this.rbC = this.rbD = this.rbD2 = null; const fmt = this.hdr ? gl.R11F_G11F_B10F : gl.RGBA8;
    const tex = (w2, h2) => { const t = gl.createTexture(); gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, 1, fmt, w2, h2); for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v); return t; };
    this.colT = tex(W, H); this.fbR = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbR); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, this.colT, 0);
    let n = 0; if (ms) { const sup = gl.getInternalformatParameter(gl.RENDERBUFFER, fmt, gl.SAMPLES); for (const v of sup || []) if (v <= ms && v > n) n = v; }
    this.samples = n;
    if (n) {
      this.fbM = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbM); this.rbC = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, this.rbC); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, fmt, W, H); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.RENDERBUFFER, this.rbC);
      this.rbD = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, this.rbD); gl.renderbufferStorageMultisample(gl.RENDERBUFFER, n, gl.DEPTH_COMPONENT24, W, H); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, this.rbD);
      if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) { gl.deleteFramebuffer(this.fbM); this.fbM = null; this.samples = n = 0; }
    }
    if (!n) { gl.bindFramebuffer(gl.FRAMEBUFFER, this.fbR); this.rbD2 = gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, this.rbD2); gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT24, W, H); gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, this.rbD2); }
    this.bl = []; let bw = W, bh = H; for (let i = 0; i < 6; i++) { bw = Math.max(2, bw >> 1); bh = Math.max(2, bh >> 1); const t = tex(bw, bh), f = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, f); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0); this.bl.push({ t, f, w: bw, h: bh }); }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  /* ───────── 主繪製 ─────────
   * f: { cam:{x,y,z,yaw,pitch,roll,fov}, env, world, time, eyeSky, fluid, fogEnd, boxes:{data,n,shadow,held}, parts:{data,n}, models, held, crack, outline, beams, hurt, fade } */
  render(f) {
    const gl = this.gl, { cam, env, world } = f, u = this.ud; this.frame++; const st = this.stat; st.draws = st.quads = st.secs = 0;
    const cy = Math.cos(cam.yaw), sy = Math.sin(cam.yaw), cp = Math.cos(cam.pitch), sp = Math.sin(cam.pitch), cr = Math.cos(cam.roll || 0), sr = Math.sin(cam.roll || 0);
    let R = [cy, 0, -sy], U = [sy * sp, cp, cy * sp]; const F = [-sy * cp, sp, -cy * cp]; if (cam.roll) { const a = R.map((v, i) => v * cr + U[i] * sr), b = U.map((v, i) => v * cr - R[i] * sr); R = a; U = b; }
    this.R = R; this.U = U; this.F = F;
    const V = new Float32Array([R[0], U[0], -F[0], 0, R[1], U[1], -F[1], 0, R[2], U[2], -F[2], 0, 0, 0, 0, 1]), far = Math.max(260, f.fogEnd * 1.6), P = M4.persp(cam.fov, this.w / this.h, .05, far), VP = M4.mul(P, V);
    u.set(VP, 0); u.set(M4.inv(VP), 16);
    // 陰影矩陣（以貼圖像素對齊，避免移動時閃爍）
    const L = env.light, SR = Math.min(72, f.fogEnd * .8), tx = 2 * SR / this.shadowSize; let lr = [L[2], 0, -L[0]]; const ll = Math.hypot(lr[0], lr[2]) || 1; lr = lr.map(v => v / ll); const lu = [L[1] * lr[2], L[2] * lr[0] - L[0] * lr[2], -L[1] * lr[0]];
    const dot = (a, x, y, z) => a[0] * x + a[1] * y + a[2] * z, ca = dot(lr, cam.x, cam.y, cam.z), cb = dot(lu, cam.x, cam.y, cam.z), ox = ca - Math.round(ca / tx) * tx, oy = cb - Math.round(cb / tx) * tx, RZ = 190;
    const SV = [lr[0] / SR, lu[0] / SR, -L[0] / RZ, 0, lr[1] / SR, lu[1] / SR, -L[1] / RZ, 0, lr[2] / SR, lu[2] / SR, -L[2] / RZ, 0, ox / SR, oy / SR, 0, 1]; u.set(SV, 32);
    const shOn = this.q.shadows && (env.sunC[0] + env.sunC[1] + env.sunC[2]) > .04 && !f.noShadow, m = v => ((v % 1024) + 1024) % 1024;
    u.set([m(cam.x), cam.y, m(cam.z), f.time % 3600, ...L, shOn ? 1 : 0, ...env.sunC, env.night, ...env.ambS, .008 + this.q.bright * .05, ...env.ambG, f.flicker || 1, ...env.zen, env.star, ...env.hor, env.cloud, ...env.glow, env.glowW,
      f.fogEnd, env.mist, env.mistTop, env.haze, f.fluid || 0, SR, f.exposure || 1, f.wind ?? 1, ...env.sun, f.eyeSky ?? 1, ...(f.fluidC || [0, 0, 0]), f.fluidD || 0], 48);
    u.fill(0, 96); (f.lights || []).slice(0, 4).forEach((l, i) => u.set([l[0] - cam.x, l[1] - cam.y, l[2] - cam.z, l[3]], 96 + i * 4));
    gl.bindBuffer(gl.UNIFORM_BUFFER, this.ubo); gl.bufferSubData(gl.UNIFORM_BUFFER, 0, u); gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, this.ubo);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D_ARRAY, this.tex); gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, this.noise);
    if (f.boxes && f.boxes.n + f.boxes.shadow + f.boxes.held) { gl.bindBuffer(gl.ARRAY_BUFFER, this.boxBuf); gl.bufferData(gl.ARRAY_BUFFER, f.boxes.data.subarray(0, (f.boxes.n + f.boxes.shadow + f.boxes.held) * 20), gl.STREAM_DRAW); }

    gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LEQUAL); gl.depthMask(true); gl.disable(gl.BLEND); gl.enable(gl.CULL_FACE); gl.cullFace(gl.BACK);
    if (shOn) this._shadowPass(f, lr, lu, SR, ox, oy); gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, this.shadowTex);

    // 可見段
    const pl = []; for (const [i, s] of [[0, 1], [0, -1], [1, 1], [1, -1]]) pl.push([VP[3] + s * VP[i], VP[7] + s * VP[4 + i], VP[11] + s * VP[8 + i], VP[15] + s * VP[12 + i]]);
    const vis = this.vis; vis.length = 0; const above = (f.eyeSky ?? 1) > .35;
    if (world) for (const o of world.order) {
      const c = world.chunk(world.ccx + o[0], world.ccz + o[1]); if (!c || !c.light) continue; const x0 = c.cx * 16 - cam.x, z0 = c.cz * 16 - cam.z;
      for (let s = 0; s < 10; s++) {
        const sec = c.secs[s]; if (!sec) continue; if (above && !sec.lit && o[2] > 4.5) continue; const y0 = s * 16 - cam.y; let ok = true;
        for (let k = 0; k < 4; k++) { const p = pl[k]; if (p[0] * (p[0] > 0 ? x0 + 16.6 : x0 - .6) + p[1] * (p[1] > 0 ? y0 + 16.6 : y0 - .6) + p[2] * (p[2] > 0 ? z0 + 16.6 : z0 - .6) + p[3] < 0) { ok = false; break; } }
        if (ok) vis.push(sec, x0, z0, c.cx, c.cz, o[2]);
      }
    }
    st.secs = vis.length / 6;
    const fb = this.fbM || this.fbR; gl.bindFramebuffer(gl.FRAMEBUFFER, fb); gl.viewport(0, 0, this.w, this.h); gl.clearColor(0, 0, 0, 1); gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    const draw = (p, first, last, detail) => {
      for (let i = 0; i < vis.length; i += 6) {
        const s = vis[i]; let n = 0; for (let k = first; k <= last; k++) if (k !== 2 || vis[i + 5] <= detail) n += s.q[k]; if (!n) continue;
        gl.uniform3f(p.u.uOff, vis[i + 1], -cam.y, vis[i + 2]); if (p.u.uWOff) gl.uniform2f(p.u.uWOff, m(vis[i + 3] * 16), m(vis[i + 4] * 16)); gl.bindVertexArray(s.vao); gl.drawElements(gl.TRIANGLES, n * 6, gl.UNSIGNED_INT, s.o[first] * 24); st.draws++; st.quads += n;
      }
    };
    let p = this.prog('chunk'); gl.useProgram(p.p); draw(p, 0, 0, 0);
    const a2c = this.samples > 0; p = a2c ? this.prog('chunk', 'CUT', 'A2C') : this.prog('chunk', 'CUT'); gl.useProgram(p.p); gl.disable(gl.CULL_FACE); if (a2c) gl.enable(gl.SAMPLE_ALPHA_TO_COVERAGE); draw(p, 1, 2, this.q.detail); if (a2c) gl.disable(gl.SAMPLE_ALPHA_TO_COVERAGE);
    if (f.models && f.models.length) this._models(f.models);
    if (f.boxes && f.boxes.n) { p = this.prog('box'); gl.useProgram(p.p); gl.enable(gl.CULL_FACE); gl.bindVertexArray(this.boxVAO); gl.drawArraysInstanced(gl.TRIANGLES, 0, 36, f.boxes.n); st.draws++; }
    // 天空
    gl.disable(gl.CULL_FACE); p = this.prog('sky'); gl.useProgram(p.p); gl.bindVertexArray(this.emptyVAO); gl.depthMask(false); gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    if (f.crack) { const me = this.blockMesh(f.crack.id); if (me) { p = this.prog('chunk', 'ITEM', 'CRACK'); gl.useProgram(p.p); gl.uniformMatrix4fv(p.u.uModel, false, M4.trs(f.crack.x + .5 - cam.x, f.crack.y + .5 - cam.y, f.crack.z + .5 - cam.z, 0, 0, 0, 1.002)); gl.uniform2f(p.u.uL, f.crack.sky, f.crack.blk); gl.uniform1f(p.u.uCrack, Core.T('crack_' + f.crack.stage)); gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(-1.5, -2); gl.bindVertexArray(me.vao); gl.drawElements(gl.TRIANGLES, (me.q[0] + me.q[1]) * 6, gl.UNSIGNED_INT, 0); gl.disable(gl.POLYGON_OFFSET_FILL); } }
    if (f.outline && f.outline.length) this._outline(f.outline);
    // 水（由遠到近）
    p = this.prog('water'); gl.useProgram(p.p); gl.depthMask(true);
    for (let i = vis.length - 6; i >= 0; i -= 6) { const s = vis[i]; if (!s.q[3]) continue; gl.uniform3f(p.u.uOff, vis[i + 1], -cam.y, vis[i + 2]); gl.uniform2f(p.u.uWOff, m(vis[i + 3] * 16), m(vis[i + 4] * 16)); gl.bindVertexArray(s.vao); gl.drawElements(gl.TRIANGLES, s.q[3] * 6, gl.UNSIGNED_INT, s.o[3] * 24); st.draws++; st.quads += s.q[3]; }
    gl.depthMask(false);
    if (f.beams && f.beams.length) { p = this.prog('beam'); gl.useProgram(p.p); gl.blendFunc(gl.ONE, gl.ONE); gl.bindVertexArray(this.beamVAO); for (const b of f.beams) { gl.uniform3f(p.u.uO, b.x - cam.x, b.y - cam.y, b.z - cam.z); gl.uniform3f(p.u.uD, ...b.d); gl.uniform3f(p.u.uS, b.w0, b.w1, b.len); gl.uniform4f(p.u.uC, ...b.c, b.a); gl.drawArrays(gl.TRIANGLES, 0, this.beamN); st.draws++; } gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA); }
    if (f.parts && f.parts.n) { p = this.prog('part'); gl.useProgram(p.p); gl.uniform3f(p.u.uR, ...R); gl.uniform3f(p.u.uU, ...U); gl.bindBuffer(gl.ARRAY_BUFFER, this.partBuf); gl.bufferData(gl.ARRAY_BUFFER, f.parts.data.subarray(0, f.parts.n * 16), gl.STREAM_DRAW); gl.bindVertexArray(this.partVAO); gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, f.parts.n); st.draws++; }
    gl.disable(gl.BLEND); gl.depthMask(true);
    // 手持物：清掉深度，永遠畫在最前面
    if ((f.held && f.held.length) || (f.boxes && f.boxes.held)) { gl.clear(gl.DEPTH_BUFFER_BIT); if (f.held && f.held.length) this._models(f.held); if (f.boxes.held) { p = this.prog('box'); gl.useProgram(p.p); gl.enable(gl.CULL_FACE); gl.bindVertexArray(this.boxVAO); gl.bindBuffer(gl.ARRAY_BUFFER, this.boxBuf); const off = (f.boxes.n + f.boxes.shadow) * 80; for (let i = 0; i < 5; i++) gl.vertexAttribPointer(2 + i, 4, gl.FLOAT, false, 80, off + i * 16); gl.drawArraysInstanced(gl.TRIANGLES, 0, 36, f.boxes.held); for (let i = 0; i < 5; i++) gl.vertexAttribPointer(2 + i, 4, gl.FLOAT, false, 80, i * 16); } }
    this._post(f);
  }
  _models(list) {
    const gl = this.gl; for (const pass of [0, 1]) { const p = pass ? this.prog('chunk', 'ITEM', 'CUT') : this.prog('chunk', 'ITEM'); gl.useProgram(p.p); if (pass) gl.disable(gl.CULL_FACE); else gl.enable(gl.CULL_FACE); for (const o of list) { const me = this.blockMesh(o.id); if (!me) continue; const n = pass ? me.q[1] + me.q[2] : me.q[0]; if (!n) continue; gl.uniformMatrix4fv(p.u.uModel, false, o.m); gl.uniform2f(p.u.uL, o.sky, o.blk); gl.bindVertexArray(me.vao); gl.drawElements(gl.TRIANGLES, n * 6, gl.UNSIGNED_INT, pass ? me.o[1] * 24 : 0); this.stat.draws++; } }
  }
  _shadowPass(f, lr, lu, SR, ox, oy) {
    const gl = this.gl, { cam, world } = f; if (!world) return; const m = v => ((v % 1024) + 1024) % 1024;
    gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, null); gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowFB); gl.viewport(0, 0, this.shadowSize, this.shadowSize); gl.clear(gl.DEPTH_BUFFER_BIT); gl.enable(gl.POLYGON_OFFSET_FILL); gl.polygonOffset(1.6, 3);
    const list = [], maxD = SR * 1.5 / 16 + 1;
    for (const o of world.order) { if (o[2] > maxD) break; const c = world.chunk(world.ccx + o[0], world.ccz + o[1]); if (!c || !c.light) continue; for (let s = 0; s < 10; s++) { const sec = c.secs[s]; if (!sec || !sec.lit) continue; const x = c.cx * 16 + 8 - cam.x, y = s * 16 + 8 - cam.y, z = c.cz * 16 + 8 - cam.z; if (Math.abs(lr[0] * x + lr[2] * z + ox) > SR + 13 || Math.abs(lu[0] * x + lu[1] * y + lu[2] * z + oy) > SR + 13) continue; list.push(sec, c); } }
    let p = this.prog('shadow'); const go = k => { gl.useProgram(p.p); for (let i = 0; i < list.length; i += 2) { const s = list[i], c = list[i + 1]; if (!s.q[k]) continue; gl.uniform3f(p.u.uOff, c.cx * 16 - cam.x, -cam.y, c.cz * 16 - cam.z); gl.uniform2f(p.u.uWOff, m(c.cx * 16), m(c.cz * 16)); gl.bindVertexArray(s.vao); gl.drawElements(gl.TRIANGLES, s.q[k] * 6, gl.UNSIGNED_INT, s.o[k] * 24); this.stat.draws++; } };
    go(0); gl.disable(gl.CULL_FACE); p = this.prog('shadow', 'CUT'); go(1);
    if (f.boxes && f.boxes.n + f.boxes.shadow) { p = this.prog('box', 'SHADOW'); gl.useProgram(p.p); gl.bindVertexArray(this.boxVAO); gl.drawArraysInstanced(gl.TRIANGLES, 0, 36, f.boxes.n + f.boxes.shadow); }
    gl.enable(gl.CULL_FACE); gl.disable(gl.POLYGON_OFFSET_FILL);
  }
  _outline(b) {
    const gl = this.gl, v = []; for (const [x0, y0, z0, x1, y1, z1] of b) { const c = [[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1], [x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]]; for (const [i, j] of [[0, 1], [1, 2], [2, 3], [3, 0], [4, 5], [5, 6], [6, 7], [7, 4], [0, 4], [1, 5], [2, 6], [3, 7]]) v.push(...c[i], ...c[j]); }
    const p = this.prog('line'); gl.useProgram(p.p); gl.uniform4f(p.u.uC, .012, .016, .02, .62); gl.bindVertexArray(this.lineVAO); gl.bindBuffer(gl.ARRAY_BUFFER, this.lineBuf); gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(v), gl.STREAM_DRAW); gl.drawArrays(gl.LINES, 0, v.length / 3);
  }
  _post(f) {
    const gl = this.gl; gl.disable(gl.DEPTH_TEST); gl.disable(gl.CULL_FACE); gl.bindVertexArray(this.emptyVAO);
    if (this.fbM) { gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.fbM); gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.fbR); gl.blitFramebuffer(0, 0, this.w, this.h, 0, 0, this.w, this.h, gl.COLOR_BUFFER_BIT, gl.NEAREST); gl.invalidateFramebuffer(gl.READ_FRAMEBUFFER, [gl.COLOR_ATTACHMENT0, gl.DEPTH_ATTACHMENT]); }
    const bind = (unit, t) => { gl.activeTexture(unit); gl.bindTexture(gl.TEXTURE_2D, t); }, bloom = this.hdr && this.q.bloom; let p;
    if (bloom) {
      p = this.prog('down'); gl.useProgram(p.p); let src = this.colT, sw = this.w, sh = this.h;
      this.bl.forEach((b, i) => { gl.bindFramebuffer(gl.FRAMEBUFFER, b.f); gl.viewport(0, 0, b.w, b.h); bind(gl.TEXTURE3, src); gl.uniform2f(p.u.uT, 1 / sw, 1 / sh); gl.uniform4f(p.u.uP, i ? 0 : .95, 0, 0, 0); gl.drawArrays(gl.TRIANGLES, 0, 3); src = b.t; sw = b.w; sh = b.h; });
      p = this.prog('up'); gl.useProgram(p.p); gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE); for (let i = this.bl.length - 1; i > 0; i--) { const s = this.bl[i], d = this.bl[i - 1]; gl.bindFramebuffer(gl.FRAMEBUFFER, d.f); gl.viewport(0, 0, d.w, d.h); bind(gl.TEXTURE3, s.t); gl.uniform2f(p.u.uT, .5 / s.w, .5 / s.h); gl.uniform4f(p.u.uP, .85, 0, 0, 0); gl.drawArrays(gl.TRIANGLES, 0, 3); } gl.disable(gl.BLEND);
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, this.canvas.width, this.canvas.height); p = this.prog('final'); gl.useProgram(p.p); bind(gl.TEXTURE3, this.colT); bind(gl.TEXTURE4, bloom ? this.bl[0].t : this.noise);
    gl.uniform4f(p.u.uP, f.exposure || 1, bloom ? .16 : 0, f.time % 100, f.fluid || 0); gl.uniform4f(p.u.uQ, f.hurt || 0, f.fade || 0, this.w, this.h); gl.uniform4f(p.u.uK, this.hdr ? 0 : 1, 0, 0, 0); gl.drawArrays(gl.TRIANGLES, 0, 3); bind(gl.TEXTURE4, null); bind(gl.TEXTURE3, null);
  }
}
