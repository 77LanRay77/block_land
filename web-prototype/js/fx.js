/* 方嶼 — 著色方塊批次（生物、道具）與粒子 */
const X34 = {
  /* 3×4 列優先矩陣：父 × 平移 × Ry × Rx × Rz */
  base(x, y, z, yaw, s = 1 / 16, pitch = 0, roll = 0) { return X34.mul([s, 0, 0, x, 0, s, 0, y, 0, 0, s, z], 0, 0, 0, pitch, yaw, roll); },
  mul(m, tx, ty, tz, rx, ry, rz) {
    const X = m[0] * tx + m[1] * ty + m[2] * tz + m[3], Y = m[4] * tx + m[5] * ty + m[6] * tz + m[7], Z = m[8] * tx + m[9] * ty + m[10] * tz + m[11];
    if (!rx && !ry && !rz) return [m[0], m[1], m[2], X, m[4], m[5], m[6], Y, m[8], m[9], m[10], Z];
    const cy = Math.cos(ry), sy = Math.sin(ry), cx = Math.cos(rx), sx = Math.sin(rx), cz = Math.cos(rz), sz = Math.sin(rz);
    const a = cy * cz + sy * sx * sz, b = -cy * sz + sy * sx * cz, c = sy * cx, d = cx * sz, e = cx * cz, f = -sx, g = -sy * cz + cy * sx * sz, h = sy * sz + cy * sx * cz, i = cy * cx;
    return [m[0] * a + m[1] * d + m[2] * g, m[0] * b + m[1] * e + m[2] * h, m[0] * c + m[1] * f + m[2] * i, X, m[4] * a + m[5] * d + m[6] * g, m[4] * b + m[5] * e + m[6] * h, m[4] * c + m[5] * f + m[6] * i, Y, m[8] * a + m[9] * d + m[10] * g, m[8] * b + m[9] * e + m[10] * h, m[8] * c + m[9] * f + m[10] * i, Z];
  }
};
const RGB = (() => { const c = new Map(); return h => { let v = c.get(h); if (!v) c.set(h, v = [parseInt(h.slice(1, 3), 16) / 255, parseInt(h.slice(3, 5), 16) / 255, parseInt(h.slice(5, 7), 16) / 255]); return v; }; })();

class BoxBatch {
  constructor(cap = 9000) { this.data = new Float32Array(cap * 20); this.cap = cap; this.reset(); }
  reset() { this.n = this.shadow = this.held = 0; this.mode = 'n'; }
  /* 順序必須是：一般 → 只投影 → 手持 */
  box(m, b, sky, blk, hurt = 0, emMul = 1) {
    const t = this.n + this.shadow + this.held; if (t >= this.cap) return; const o = b[7]; if (o && (o.rx || o.ry || o.rz)) m = X34.mul(m, b[0], b[1], b[2], o.rx || 0, o.ry || 0, o.rz || 0); else m = X34.mul(m, b[0], b[1], b[2], 0, 0, 0);
    const w = b[3], h = b[4], d = b[5], D = this.data, c = RGB(b[6]); let i = t * 20;
    for (let r = 0; r < 12; r += 4) { D[i++] = m[r] * w; D[i++] = m[r + 1] * h; D[i++] = m[r + 2] * d; D[i++] = m[r + 3] - (m[r] * w + m[r + 1] * h + m[r + 2] * d) * .5; }
    D[i++] = c[0]; D[i++] = c[1]; D[i++] = c[2]; D[i++] = (o && o.em || 0) * emMul; D[i++] = sky; D[i++] = blk; D[i++] = hurt; D[i] = 0; this[this.mode]++;
  }
  boxes(m, list, sky, blk, hurt, em) { for (const b of list) this.box(m, b, sky, blk, hurt, em); }
  model(parts, m, pose, sky, blk, hurt, em) {
    for (const p of parts) { const r = pose[p.n], q = p.p, k = r ? X34.mul(m, q[0] + (r[3] || 0), q[1] + (r[4] || 0), q[2] + (r[5] || 0), r[0], r[1], r[2]) : X34.mul(m, q[0], q[1], q[2], 0, 0, 0); this.boxes(k, p.b, sky, blk, hurt, em); if (p.c) this.model(p.c, k, pose, sky, blk, hurt, em); }
  }
}

class Particles {
  constructor(world) { this.world = world; this.list = []; this.data = new Float32Array(2600 * 16); this.n = 0; this.max = 2400; }
  add(o) {
    if (this.list.length >= this.max) return null; const l = o.light === undefined ? this.world.light(Math.floor(o.x), Math.floor(o.y), Math.floor(o.z)) : o.light;
    const p = Object.assign({ vx: 0, vy: 0, vz: 0, life: 1, size: .1, color: [1, 1, 1], a: 1, layer: -1, u: 0, v: 0, us: 0, grav: 0, drag: 0, em: 0, fade: true, grow: 0, rot: 0, vr: 0, hit: false }, o); p.t = 0; p.sky = (l >> 4) / 15; p.blk = (l & 15) / 15; this.list.push(p); return p;
  }
  tint(id, x, z) { const t = Core.data.tint[id]; if (!t) return [1, 1, 1]; const c = this.world.chunk(x >> 4, z >> 4); if (!c || !c.gt) return [.5, .7, .3]; const v = (t === 1 ? c.gt : c.ft)[(z & 15) << 4 | (x & 15)]; return [(v & 31) / 31, (v >> 5 & 63) / 63, (v >> 11) / 31]; }
  /* 方塊碎屑 */
  bits(x, y, z, id, n = 16, spread = 1, at) {
    const d = Core.blocks[id], f = d.faces, tn = this.tint(id, x, z), L = this.world.light(x, y, z), up = this.world.light(x, y + 1, z), light = Math.max(L >> 4, up >> 4) << 4 | Math.max(L & 15, up & 15);
    for (let i = 0; i < n; i++) { const px = at ? at[0] + (Math.random() - .5) * .3 : x + Math.random(), py = at ? at[1] + (Math.random() - .5) * .3 : y + Math.random(), pz = at ? at[2] + (Math.random() - .5) * .3 : z + Math.random(), s = .05 + Math.random() * .06, us = .16; this.add({ x: px, y: py, z: pz, vx: (px - x - .5) * 3 * spread + (Math.random() - .5), vy: 1.4 * spread + Math.random() * 1.8, vz: (pz - z - .5) * 3 * spread + (Math.random() - .5), life: .5 + Math.random() * .5, size: s, color: d.cut || d.rt === Core.RT.LEAVES || id === Core.B.grass ? tn : [1, 1, 1], layer: f[id === Core.B.grass ? 0 : 2], u: Math.random() * (1 - us), v: Math.random() * (1 - us), us, grav: 15, hit: true, fade: false, light }); }
  }
  puff(x, y, z, color, n = 8, o = {}) { for (let i = 0; i < n; i++) { const a = Math.random() * 6.28, s = (o.speed || .8) * Math.random(); this.add(Object.assign({ x: x + (Math.random() - .5) * (o.r || .4), y: y + (Math.random() - .5) * (o.r || .4), z: z + (Math.random() - .5) * (o.r || .4), vx: Math.cos(a) * s, vz: Math.sin(a) * s, vy: (o.up ?? .6) * Math.random(), life: (o.life || .9) * (.6 + Math.random() * .6), size: (o.size || .14) * (.7 + Math.random() * .6), color, a: o.a ?? .6, grow: o.grow ?? .5, drag: 1.5, em: o.em || 0 }, o.x)); } }
  splash(x, y, z, n = 14) { for (let i = 0; i < n; i++) this.add({ x: x + (Math.random() - .5) * .6, y, z: z + (Math.random() - .5) * .6, vx: (Math.random() - .5) * 3, vy: 1.5 + Math.random() * 3, vz: (Math.random() - .5) * 3, life: .5 + Math.random() * .3, size: .05 + Math.random() * .04, color: [.75, .92, 1], a: .8, grav: 12 }); }
  update(dt) {
    const L = this.list; let k = 0;
    for (let i = 0; i < L.length; i++) {
      const p = L[i]; p.t += dt; if (p.t >= p.life) continue; if (p.grav) p.vy -= p.grav * dt; if (p.drag) { const f = Math.max(0, 1 - p.drag * dt); p.vx *= f; p.vy *= f; p.vz *= f; }
      let nx = p.x + p.vx * dt, ny = p.y + p.vy * dt, nz = p.z + p.vz * dt;
      if (p.hit) { const s = Core.data.solid; if (s[this.world.get(Math.floor(nx), Math.floor(p.y), Math.floor(nz))]) { p.vx *= -.2; p.vz *= -.2; nx = p.x; nz = p.z; } if (s[this.world.get(Math.floor(nx), Math.floor(ny), Math.floor(nz))]) { p.vy = 0; p.vx *= .6; p.vz *= .6; ny = p.y; } }
      p.x = nx; p.y = ny; p.z = nz; p.rot += p.vr * dt; if (p.on) p.on(p, dt); L[k++] = p;
    }
    L.length = k;
  }
  write(cam) {
    const D = this.data; let i = 0, n = 0; for (const p of this.list) { if (n >= 2600) break; const f = p.t / p.life, a = p.fade ? p.a * Math.min(1, (1 - f) * 2.2) * Math.min(1, f * 12 + .2) : p.a; D[i++] = p.x - cam.x; D[i++] = p.y - cam.y; D[i++] = p.z - cam.z; D[i++] = p.size * (1 + p.grow * f) * (p.fade ? 1 : Math.min(1, (1 - f) * 3)); D[i++] = p.color[0]; D[i++] = p.color[1]; D[i++] = p.color[2]; D[i++] = a; D[i++] = p.layer; D[i++] = p.u; D[i++] = p.v; D[i++] = p.us; D[i++] = p.sky; D[i++] = p.blk; D[i++] = p.em; D[i++] = p.rot; n++; }
    this.n = n; return this;
  }
}
