/* 方嶼 — 世界：區塊載入、方塊讀寫、流體、植物生長、射線與碰撞 */
class World {
  constructor(o) {
    this.seed = o.seed; this.pool = o.pool; this.renderer = o.renderer; this.ev = o.events || {};
    this.gen = Core.createGen(o.seed);
    this.chunks = new Map(); this.edits = o.edits || new Map(); this.be = o.be || new Map();
    this.dirtyEdits = new Set(); this.beDirty = false;
    this.order = []; this.rd = 0; this.ccx = 1e9; this.ccz = 1e9;
    this.nine = []; this.ready = []; this.dirty = new Set(); this.buckets = new Map(); this.schedSet = new Set(); this.now = 0; this.updates = [];
    this.epoch = 0; this.lastC = null; this.lastK = -1;
    this.relight = Core.makeRelighter((x, z) => this.chunk(x, z), (x, y, z) => this.markCell(x, y, z, 0));
    this.mesher = Core.makeMesher();
    this.vol = { bl: new Uint16Array(18 * 18 * (Core.H + 2)), lt: new Uint8Array(18 * 18 * (Core.H + 2)), W: 18 };
    this.rnd = Core.rng((Date.now() ^ o.seed) >>> 0);
    this.pool.init(o.seed);
    this.pool.onReset = () => { for (const c of this.chunks.values()) { if (c.state === 1) c.state = 0; if (c.state === 3) c.state = 2; } };
  }
  static key(cx, cz) { return (cx + 32768) * 65536 + (cz + 32768); }
  chunk(cx, cz) {
    const k = (cx + 32768) * 65536 + (cz + 32768); if (k === this.lastK) return this.lastC;
    const c = this.chunks.get(k); if (c) { this.lastK = k; this.lastC = c; } return c;
  }
  loaded(x, z) { const c = this.chunk(Math.floor(x) >> 4, Math.floor(z) >> 4); return !!c && c.state >= 2; }
  lit(x, z) { const c = this.chunk(Math.floor(x) >> 4, Math.floor(z) >> 4); return !!c && !!c.light; }
  get(x, y, z) {
    if (y < 0) return Core.B.core; if (y >= Core.H) return 0;
    const c = this.chunk(x >> 4, z >> 4); return c && c.blocks ? c.blocks[y << 8 | (z & 15) << 4 | (x & 15)] : 0;
  }
  light(x, y, z) {
    if (y < 0) return 0; if (y >= Core.H) return 240;
    const c = this.chunk(x >> 4, z >> 4); return c && c.light ? c.light[y << 8 | (z & 15) << 4 | (x & 15)] : 240;
  }
  biome(x, z) { const c = this.chunk(x >> 4, z >> 4); return c && c.bio ? c.bio[(z & 15) << 4 | (x & 15)] : 0; }
  def(x, y, z) { return Core.blocks[this.get(x, y, z)]; }
  topY(x, z) { let y = Core.H - 1; while (y > 0 && !Core.data.solid[this.get(x, y, z)] && !Core.data.kind[this.get(x, y, z)]) y--; return y; }

  /* ───────── 區塊排程 ───────── */
  setCenter(px, pz, rd) {
    const cx = Math.floor(px) >> 4, cz = Math.floor(pz) >> 4;
    if (rd !== this.rd) {
      this.rd = rd; this.order = []; const R = rd + 1;
      for (let z = -R; z <= R; z++) for (let x = -R; x <= R; x++) { const d = Math.hypot(x, z); if (d <= R + .3) this.order.push([x, z, d]); }
      this.order.sort((a, b) => a[2] - b[2]); this.ccx = 1e9;
    }
    if (cx !== this.ccx || cz !== this.ccz) {
      this.ccx = cx; this.ccz = cz;
      for (const c of this.chunks.values()) if (Math.hypot(c.cx - cx, c.cz - cz) > rd + 2.6) this.unload(c);
    }
  }
  unload(c) {
    for (let i = 0; i < c.secs.length; i++) if (c.secs[i]) this.renderer.freeSection(c.secs[i]);
    this.chunks.delete(c.key); this.dirty.delete(c); c.dead = true; this.lastK = -1;
  }
  dispose() { for (const c of [...this.chunks.values()]) this.unload(c); this.epoch++; this.pool.cbs.clear(); }
  schedule() {
    let free = this.pool.free(); if (!free) return;
    const { ccx, ccz, rd } = this;
    for (let i = 0; i < this.order.length && free > 0; i++) {
      const o = this.order[i], cx = ccx + o[0], cz = ccz + o[1]; let c = this.chunk(cx, cz);
      if (!c) { c = { cx, cz, key: World.key(cx, cz), state: 0, ver: 0, blocks: null, light: null, secs: new Array(Core.NSEC).fill(null), dm: 0, um: 0, gt: null, ft: null, bio: null }; this.chunks.set(c.key, c); }
      if (c.state === 0) { this.requestGen(c); free--; }
      else if (c.state === 2 && o[2] <= rd + .3 && this.requestMesh(c)) free--;
    }
  }
  requestGen(c) {
    c.state = 1; const ep = this.epoch;
    this.pool.post({ t: 'gen', cx: c.cx, cz: c.cz }, [], r => {
      if (ep !== this.epoch || c.dead) return;
      c.blocks = r.bl; c.gt = r.gt; c.ft = r.ft; c.bio = r.bio; const e = this.edits.get(c.key);
      if (e) for (const [i, id] of e) c.blocks[i] = id;
      c.state = 2; if (this.ev.chunk) this.ev.chunk(c);
    });
  }
  requestMesh(c) {
    const S = 256 * Core.H, nb = []; let ver = 0;
    for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) { const n = this.chunk(c.cx + i, c.cz + j); if (!n || n.state < 2) return false; nb.push(n); ver += n.ver; }
    const nine = this.nine.pop() || new Uint16Array(9 * S); for (let k = 0; k < 9; k++) nine.set(nb[k].blocks, k * S);
    c.state = 3; const ep = this.epoch;
    this.pool.post({ t: 'mesh', cx: c.cx, cz: c.cz, nine, gt: c.gt, ft: c.ft }, [nine.buffer], r => {
      if (this.nine.length < 8) this.nine.push(r.nine);
      if (ep !== this.epoch || c.dead) return;
      let v = 0; for (const n of nb) v += n.ver;
      if (v !== ver) { c.state = 2; return; }
      this.ready.push([c, r]);
    });
    return true;
  }
  /* 每幀呼叫：上傳完成的網格、重建髒段 */
  process(budget) {
    const t0 = performance.now(); let first = true;
    while (this.ready.length && (first || performance.now() - t0 < budget)) {
      const [c, r] = this.ready.shift(); first = false; if (c.dead) continue;
      c.light = r.light; c.state = 4; c.dm = c.um = 0; c.born = performance.now();
      for (let s = 0; s < Core.NSEC; s++) this.renderer.setSection(c, s, r.secs[s]);
    }
    if (this.dirty.size) {
      for (const c of this.dirty) if (c.um) { this.rebuild(c, c.um); c.dm &= ~c.um; c.um = 0; if (!c.dm) this.dirty.delete(c); }
      const list = [...this.dirty].sort((a, b) => Math.hypot(a.cx - this.ccx, a.cz - this.ccz) - Math.hypot(b.cx - this.ccx, b.cz - this.ccz));
      for (const c of list) { if (performance.now() - t0 > budget) break; const m = c.dm; c.dm = 0; this.dirty.delete(c); this.rebuild(c, m); }
    }
  }
  rebuild(c, mask) {
    if (!c.light) return;
    const { bl, lt } = this.vol, A = 324, H = Core.H; let lo = 99, hi = -1;
    for (let s = 0; s < Core.NSEC; s++) if (mask >> s & 1) { if (s < lo) lo = s; hi = s; }
    const y0 = Math.max(0, lo * 16 - 26), y1 = Math.min(H - 1, hi * 16 + 16);
    if (y0 === 0) { bl.fill(Core.B.core, 0, A); lt.fill(0, 0, A); }
    if (y1 === H - 1) { bl.fill(0, A * (H + 1), A * (H + 2)); lt.fill(240, A * (H + 1), A * (H + 2)); }
    for (let j = -1; j <= 1; j++) for (let i = -1; i <= 1; i++) {
      const n = this.chunk(c.cx + i, c.cz + j), sx = i < 0 ? 15 : 0, nx = i === 0 ? 16 : 1, sz = j < 0 ? 15 : 0, nz = j === 0 ? 16 : 1, dx = i < 0 ? 0 : i === 0 ? 1 : 17, dz = j < 0 ? 0 : j === 0 ? 1 : 17;
      for (let y = y0; y <= y1; y++) for (let z = 0; z < nz; z++) {
        const s = y << 8 | (sz + z) << 4 | sx, d = (y + 1) * A + (dz + z) * 18 + dx;
        if (n && n.blocks) { if (nx === 16) bl.set(n.blocks.subarray(s, s + 16), d); else bl[d] = n.blocks[s]; } else bl.fill(0, d, d + nx);
        if (n && n.light) { if (nx === 16) lt.set(n.light.subarray(s, s + 16), d); else lt[d] = n.light[s]; } else lt.fill(240, d, d + nx);
      }
    }
    for (let s = lo; s <= hi; s++) if (mask >> s & 1) this.renderer.setSection(c, s, this.mesher(this.vol, 1, 1, s * 16, s * 16 + 16, 16, 16, c.gt, c.ft, c.cx * 16, c.cz * 16));
  }
  markCell(x, y, z, urgent) {
    for (let cz = (z - 1) >> 4; cz <= (z + 1) >> 4; cz++) for (let cx = (x - 1) >> 4; cx <= (x + 1) >> 4; cx++) {
      const c = this.chunk(cx, cz); if (!c || c.state !== 4) continue;
      let m = 0; for (let s = Math.max(0, y - 1) >> 4; s <= Math.min(Core.H - 1, y + 1) >> 4; s++) m |= 1 << s;
      c.dm |= m; if (urgent) c.um |= m; this.dirty.add(c);
    }
  }

  /* ───────── 寫入 ───────── */
  set(x, y, z, id, quiet) {
    if (y < 0 || y >= Core.H) return false;
    const c = this.chunk(x >> 4, z >> 4); if (!c || !c.blocks) return false;
    const i = y << 8 | (z & 15) << 4 | (x & 15), old = c.blocks[i]; if (old === id) return false;
    c.blocks[i] = id; c.ver++;
    let e = this.edits.get(c.key); if (!e) this.edits.set(c.key, e = new Map()); e.set(i, id); this.dirtyEdits.add(c.key);
    const D = Core.data;
    if (c.light && (D.lo[old] !== D.lo[id] || D.emit[old] !== D.emit[id])) this.relight(x, y, z);
    this.markCell(x, y, z, 1);
    if (this.be.size && Core.blocks[old].base !== Core.blocks[id].base) { const k = x + ',' + y + ',' + z; if (this.be.has(k)) { const b = this.be.get(k); this.be.delete(k); this.beDirty = true; if (this.ev.beGone) this.ev.beGone(x, y, z, b); } }
    if (!quiet) this.notify(x, y, z);
    if (D.leaf[id] === 0 && Core.blocks[old].wood && !Core.blocks[id].wood) this.checkLeaves(x, y, z);
    return true;
  }
  notify(x, y, z) { const u = this.updates; u.push(x, y, z, x + 1, y, z, x - 1, y, z, x, y + 1, z, x, y - 1, z, x, y, z + 1, x, y, z - 1); }
  flushUpdates() {
    let n = 0; const u = this.updates;
    for (let i = 0; i < u.length && n < 4000; i += 3, n++) this.onUpdate(u[i], u[i + 1], u[i + 2]);
    u.splice(0, n * 3);
  }
  supported(x, y, z, d) {
    if (d.wall) { const v = Core.DIRS[d.dir]; return !!Core.data.opq[this.get(x - v[0], y, z - v[1])]; }
    const below = this.get(x, y - 1, z), b = Core.blocks[below];
    switch (d.plant) {
      case 'soil': return below === Core.B.grass || below === Core.B.soil || below === Core.B.snowgrass || below === Core.B.mossrock || b.key.startsWith('farm') || (d.selfStack && b.base === 'bamboo') || (d.rt === Core.RT.MODEL && d.base === 'teabush' && b.opq);
      case 'farm': return b.key.startsWith('farm');
      case 'any': return b.opq || (b.shape && b.boxes[0][4] === 16) || b.full || b.key.startsWith('farm') || (b.rt === Core.RT.FENCE) || b.key.endsWith('_slab_t') || b.rt === Core.RT.GLASS;
    }
    return true;
  }
  onUpdate(x, y, z) {
    const id = this.get(x, y, z); if (!id) return; const d = Core.blocks[id];
    if (d.kind) { this.sched(x, y, z, d.kind === 2 ? 14 : 4); return; }
    if (d.wet) this.sched(x, y, z, 4);
    if (d.fall) { const b = this.get(x, y - 1, z); if (b === 0 || Core.data.repl[b]) { this.set(x, y, z, 0); if (this.ev.fall) this.ev.fall(x, y, z, id); } return; }
    if ((d.plant || d.wall) && !this.supported(x, y, z, d)) { this.breakNatural(x, y, z); return; }
    if (d.door) { const o = this.def(x, y + (d.door === 'lo' ? 1 : -1), z); if (!o.door || o.door === d.door) this.set(x, y, z, 0); return; }
    if (d.bed) { const s = d.bed === 'foot' ? 1 : -1, v = Core.DIRS[d.dir], o = this.def(x + v[0] * s, y, z + v[1] * s); if (!o.bed || o.bed === d.bed) this.set(x, y, z, 0); return; }
    if ((id === Core.B.farm || id === Core.B.farm_wet) && Core.data.opq[this.get(x, y + 1, z)]) this.set(x, y, z, Core.B.soil);
  }
  breakNatural(x, y, z) {
    const id = this.get(x, y, z), d = Core.blocks[id]; if (!id) return;
    this.set(x, y, z, d.wet ? Core.B.water : 0); if (this.ev.broke) this.ev.broke(x, y, z, id);
  }

  /* ───────── 時間推進（每秒 20 次） ───────── */
  sched(x, y, z, delay) {
    const k = x + ',' + y + ',' + z; if (this.schedSet.has(k)) return; this.schedSet.add(k);
    const t = this.now + delay; let b = this.buckets.get(t); if (!b) this.buckets.set(t, b = []); b.push(x, y, z);
  }
  tick(px, pz) {
    this.now++; this.flushUpdates();
    const b = this.buckets.get(this.now);
    if (b) {
      this.buckets.delete(this.now);
      const n = Math.min(b.length, 900); for (let i = 0; i < n; i += 3) { this.schedSet.delete(b[i] + ',' + b[i + 1] + ',' + b[i + 2]); this.fluidTick(b[i], b[i + 1], b[i + 2]); }
      for (let i = n; i < b.length; i += 3) { this.schedSet.delete(b[i] + ',' + b[i + 1] + ',' + b[i + 2]); this.sched(b[i], b[i + 1], b[i + 2], 1); }
    }
    if (this.decay && this.decay.length) for (let i = 0; i < 3 && this.decay.length; i++) { const p = this.decay.splice(this.rnd() * this.decay.length | 0, 1)[0]; if (Core.data.leaf[this.get(p[0], p[1], p[2])]) this.breakNatural(p[0], p[1], p[2]); }
    const cx = Math.floor(px) >> 4, cz = Math.floor(pz) >> 4;
    for (let j = -4; j <= 4; j++) for (let i = -4; i <= 4; i++) {
      const c = this.chunk(cx + i, cz + j); if (!c || c.state !== 4) continue;
      for (let k = 0; k < 14; k++) { const idx = this.rnd() * 40960 | 0, id = c.blocks[idx]; if (id) this.randomTick(c.cx * 16 + (idx & 15), idx >> 8, c.cz * 16 + (idx >> 4 & 15), id); }
    }
  }
  flowable(id, k) { const d = Core.blocks[id]; return id === 0 || (!d.solid && d.kind !== k && !d.climb && !(d.wet && k === 1) && d.kind !== 3); }
  flowInto(x, y, z, id, k) {
    const old = this.get(x, y, z), od = Core.blocks[old];
    if (od.kind && od.kind !== k) { this.set(x, y, z, k === 1 ? (od.level === 0 ? Core.B.basalt : Core.B.stone) : Core.B.stone); if (this.ev.fizz) this.ev.fizz(x, y, z); return; }
    if (old && !od.kind && this.ev.broke) this.ev.broke(x, y, z, old);
    this.set(x, y, z, id); this.sched(x, y, z, k === 2 ? 14 : 4);
  }
  fluidTick(x, y, z) {
    const id = this.get(x, y, z), D = Core.data, k = D.kind[id]; if (!k || k === 3 || !this.loaded(x, z)) return;
    const base = k === 1 ? 'water' : 'lava', maxL = k === 1 ? 7 : 3, idOf = l => Core.B[l === 0 ? base : l === 8 ? base + '_f' : base + '_' + l], DIR = Core.DIRS;
    let lvl = D.level[id];
    if (k === 2) for (const [dx, dy, dz] of [[1, 0, 0], [-1, 0, 0], [0, 0, 1], [0, 0, -1], [0, 1, 0]]) if (D.kind[this.get(x + dx, y + dy, z + dz)] === 1) { this.set(x, y, z, lvl === 0 ? Core.B.basalt : Core.B.stone); if (this.ev.fizz) this.ev.fizz(x, y, z); return; }
    if (lvl !== 0) {
      let nl;
      if (D.kind[this.get(x, y + 1, z)] === k) nl = 8;
      else {
        let best = 99, src = 0;
        for (const v of DIR) { const n = this.get(x + v[0], y, z + v[1]); if (D.kind[n] === k) { const l = D.level[n]; if (l === 0) src++; best = Math.min(best, l === 8 ? 0 : l); } }
        nl = best + 1; if (k === 1 && src >= 2) { const b = this.get(x, y - 1, z); if (D.solid[b] || (D.kind[b] === 1 && D.level[b] === 0)) nl = 0; }
        if (nl > maxL) nl = -1;
      }
      if (nl !== lvl) { if (nl < 0) { this.set(x, y, z, 0); return; } this.set(x, y, z, idOf(nl)); lvl = nl; }
    }
    const below = this.get(x, y - 1, z);
    if (y > 0 && this.flowable(below, k)) { this.flowInto(x, y - 1, z, idOf(8), k); if (lvl !== 0) return; }
    else if (D.kind[below] === k && lvl !== 0) return;
    const nl = (lvl === 8 ? 0 : lvl) + 1; if (nl > maxL) return;
    for (const v of DIR) {
      const nx = x + v[0], nz = z + v[1], n = this.get(nx, y, nz); if (!this.loaded(nx, nz)) continue;
      if (this.flowable(n, k)) this.flowInto(nx, y, nz, idOf(nl), k);
      else if (D.kind[n] === k && D.level[n] !== 8 && D.level[n] > nl) this.set(nx, y, nz, idOf(nl));
    }
  }
  randomTick(x, y, z, id) {
    const B = Core.B, D = Core.data, d = Core.blocks[id], up = () => this.light(x, y + 1, z), bright = l => Math.max((l >> 4) * this.day, l & 15) >= 8;
    if (id === B.grass) {
      if (D.opq[this.get(x, y + 1, z)]) { this.set(x, y, z, B.soil); return; }
      const nx = x + (this.rnd() * 3 | 0) - 1, ny = y + (this.rnd() * 4 | 0) - 2, nz = z + (this.rnd() * 3 | 0) - 1;
      if (this.get(nx, ny, nz) === B.soil && !D.opq[this.get(nx, ny + 1, nz)] && !D.kind[this.get(nx, ny + 1, nz)] && (this.light(nx, ny + 1, nz) >> 4) > 7) this.set(nx, ny, nz, B.grass);
    } else if (d.grow) { if (this.rnd() < .3 && bright(this.light(x, y, z))) this.growSapling(x, y, z, d.grow); }
    else if (d.crop) { if (d.stage < 3 && bright(this.light(x, y, z)) && this.rnd() < (this.get(x, y - 1, z) === B.farm_wet ? .8 : .35)) this.set(x, y, z, id + 1); }
    else if (id === B.farm || id === B.farm_wet) {
      let w = false; for (let dz = -4; dz <= 4 && !w; dz++) for (let dx = -4; dx <= 4; dx++) if (D.kind[this.get(x + dx, y, z + dz)] === 1 || D.kind[this.get(x + dx, y + 1, z + dz)] === 1) { w = true; break; }
      if (w && id === B.farm) this.set(x, y, z, B.farm_wet); else if (!w && id === B.farm_wet) this.set(x, y, z, B.farm);
      else if (!w && !Core.blocks[this.get(x, y + 1, z)].crop && this.rnd() < .3) this.set(x, y, z, B.soil);
    } else if (id === B.teabush_cut) { if (this.rnd() < .35) this.set(x, y, z, B.teabush); }
  }
  growSapling(x, y, z, type) {
    for (let i = 1; i < 6; i++) { const n = this.get(x, y + i, z); if (n && !Core.data.leaf[n] && !Core.data.repl[n]) return false; }
    this.set(x, y, z, 0, true); const D = Core.data;
    Core.growTree(type, x, y, z, this.rnd() * 1e9 | 0, (a, b, c, id, lf) => { const o = this.get(a, b, c); if (o === 0 || (D.repl[o] && !D.kind[o]) || (!lf && D.leaf[o])) this.set(a, b, c, id, true); });
    if (this.get(x, y - 1, z) === Core.B.grass) this.set(x, y - 1, z, Core.B.soil);
    return true;
  }
  /* 砍掉樹幹後，連不到樹幹的葉子會陸續飄落 */
  checkLeaves(x, y, z) {
    const R = 7, S = 2 * R + 1, dist = new Uint8Array(S * S * S), q = [], D = Core.data;
    const I = (a, b, c) => (b + R) * S * S + (c + R) * S + a + R;
    for (let b = -R; b <= R; b++) for (let c = -R; c <= R; c++) for (let a = -R; a <= R; a++) if (Core.blocks[this.get(x + a, y + b, z + c)].wood) { dist[I(a, b, c)] = 1; q.push(a, b, c); }
    for (let h = 0; h < q.length; h += 3) {
      const a = q[h], b = q[h + 1], c = q[h + 2], n = dist[I(a, b, c)]; if (n > 6) continue;
      for (const [i, j, k] of [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]]) {
        const p = a + i, r = b + j, s = c + k; if (p < -R || r < -R || s < -R || p > R || r > R || s > R || dist[I(p, r, s)]) continue;
        if (D.leaf[this.get(x + p, y + r, z + s)]) { dist[I(p, r, s)] = n + 1; q.push(p, r, s); }
      }
    }
    this.decay = this.decay || []; const seen = new Set(this.decay.map(p => p.join()));
    for (let b = -6; b <= 6; b++) for (let c = -5; c <= 5; c++) for (let a = -5; a <= 5; a++) if (!dist[I(a, b, c)] && D.leaf[this.get(x + a, y + b, z + c)]) { const p = [x + a, y + b, z + c]; if (!seen.has(p.join())) this.decay.push(p); }
  }
  explode(x, y, z, R) {
    const D = Core.data, bx = Math.floor(x), by = Math.floor(y), bz = Math.floor(z), r = Math.ceil(R); const chain = [];
    for (let b = -r; b <= r; b++) for (let c = -r; c <= r; c++) for (let a = -r; a <= r; a++) {
      const d = Math.sqrt(a * a + b * b + c * c); if (d > R - this.rnd() * 1.1) continue;
      const X = bx + a, Y = by + b, Z = bz + c, id = this.get(X, Y, Z); if (!id || Core.blocks[id].hard < 0 || D.kind[id]) continue;
      if (id === Core.B.cracker) { chain.push([X, Y, Z]); this.set(X, Y, Z, 0, true); continue; }
      this.set(X, Y, Z, D.kind[id] ? id : 0); if (this.rnd() < .35 && this.ev.broke) this.ev.broke(X, Y, Z, id, true);
    }
    return chain;
  }

  /* ───────── 射線：回傳第一個命中的方塊與命中面 ───────── */
  boxesOf(id, x, y, z) {
    const d = Core.blocks[id], RT = Core.RT;
    if (d.rt === RT.MODEL) return d.boxes;
    if (d.rt === RT.FENCE) { const o = [[6, 0, 6, 10, 16, 10]], c = Core.data.conn; if (c[this.get(x + 1, y, z)]) o.push([10, 4, 7, 16, 14, 9]); if (c[this.get(x - 1, y, z)]) o.push([0, 4, 7, 6, 14, 9]); if (c[this.get(x, y, z + 1)]) o.push([7, 4, 10, 9, 14, 16]); if (c[this.get(x, y, z - 1)]) o.push([7, 4, 0, 9, 14, 6]); return o; }
    if (d.rt === RT.CROSS) return [[3, 0, 3, 13, d.crop ? 4 + d.stage * 4 : 13, 13]];
    return World.FULL;
  }
  raycast(ox, oy, oz, dx, dy, dz, max, fluids) {
    let x = Math.floor(ox), y = Math.floor(oy), z = Math.floor(oz); const sx = Math.sign(dx), sy = Math.sign(dy), sz = Math.sign(dz);
    const ix = dx ? Math.abs(1 / dx) : 1e30, iy = dy ? Math.abs(1 / dy) : 1e30, iz = dz ? Math.abs(1 / dz) : 1e30;
    let tx = dx ? (sx > 0 ? x + 1 - ox : ox - x) * ix : 1e30, ty = dy ? (sy > 0 ? y + 1 - oy : oy - y) * iy : 1e30, tz = dz ? (sz > 0 ? z + 1 - oz : oz - z) * iz : 1e30, t = 0;
    for (let i = 0; i < 200 && t <= max; i++) {
      const id = this.get(x, y, z);
      if (id && (!Core.data.kind[id] || Core.blocks[id].wet || (fluids && Core.data.level[id] === 0))) {
        let best = null;
        for (const b of this.boxesOf(id, x, y, z)) {
          let t0 = -1e30, t1 = 1e30, f = -1;
          const ax = (lo, hi, o, d, fp, fn) => { if (Math.abs(d) < 1e-9) { if (o < lo || o > hi) t1 = -1; return; } let a = (lo - o) / d, c = (hi - o) / d, ff = fn; if (a > c) { const s = a; a = c; c = s; ff = fp; } if (a > t0) { t0 = a; f = ff; } if (c < t1) t1 = c; };
          ax(x + b[0] / 16, x + b[3] / 16, ox, dx, 0, 1); ax(y + b[1] / 16, y + b[4] / 16, oy, dy, 2, 3); ax(z + b[2] / 16, z + b[5] / 16, oz, dz, 4, 5);
          if (t1 >= t0 && t1 > 0 && t0 <= max && (!best || t0 < best.t)) best = { t: Math.max(0, t0), f };
        }
        if (best) { const n = Core.FACE_N[best.f] || [0, 1, 0]; return { x, y, z, id, face: best.f, t: best.t, px: ox + dx * best.t, py: oy + dy * best.t, pz: oz + dz * best.t, nx: x + n[0], ny: y + n[1], nz: z + n[2] }; }
      }
      if (tx < ty && tx < tz) { t = tx; tx += ix; x += sx; } else if (ty < tz) { t = ty; ty += iy; y += sy; } else { t = tz; tz += iz; z += sz; }
    }
    return null;
  }

  /* ───────── 碰撞 ───────── */
  collect(x0, y0, z0, x1, y1, z1) {
    const out = World.HITS; out.length = 0; const D = Core.data, RT = Core.RT;
    for (let y = Math.floor(y0) - 1; y <= Math.floor(y1); y++) for (let z = Math.floor(z0); z <= Math.floor(z1); z++) for (let x = Math.floor(x0); x <= Math.floor(x1); x++) {
      const id = this.get(x, y, z); if (!D.solid[id]) continue; const r = D.rt[id];
      if (r === RT.MODEL || r === RT.FENCE) { for (const b of this.boxesOf(id, x, y, z)) out.push(x + b[0] / 16, y + b[1] / 16, z + b[2] / 16, x + b[3] / 16, y + (r === RT.FENCE ? 1.45 : b[4] / 16), z + b[5] / 16); }
      else out.push(x, y, z, x + 1, y + 1, z + 1);
    }
    return out;
  }
  /* 移動 AABB（b: x,y,z 為腳底中心，hw 半寬，h 高），step 為可自動跨上的高度 */
  move(b, dx, dy, dz, step) {
    const w = b.hw, sweep = (mx, my, mz) => {
      const bx = this.collect(b.x - w + Math.min(0, mx), b.y + Math.min(0, my), b.z - w + Math.min(0, mz), b.x + w + Math.max(0, mx), b.y + b.h + Math.max(0, my), b.z + w + Math.max(0, mz)), E = 1e-5;
      let x0 = b.x - w, x1 = b.x + w, y0 = b.y, y1 = b.y + b.h, z0 = b.z - w, z1 = b.z + w;
      for (let i = 0; i < bx.length; i += 6) if (x1 > bx[i] + E && x0 < bx[i + 3] - E && z1 > bx[i + 2] + E && z0 < bx[i + 5] - E) { if (my < 0 && y0 >= bx[i + 4] - E) my = Math.max(my, bx[i + 4] - y0); if (my > 0 && y1 <= bx[i + 1] + E) my = Math.min(my, bx[i + 1] - y1); }
      y0 += my; y1 += my;
      for (let i = 0; i < bx.length; i += 6) if (y1 > bx[i + 1] + E && y0 < bx[i + 4] - E && z1 > bx[i + 2] + E && z0 < bx[i + 5] - E) { if (mx < 0 && x0 >= bx[i + 3] - E) mx = Math.max(mx, bx[i + 3] - x0); if (mx > 0 && x1 <= bx[i] + E) mx = Math.min(mx, bx[i] - x1); }
      x0 += mx; x1 += mx;
      for (let i = 0; i < bx.length; i += 6) if (y1 > bx[i + 1] + E && y0 < bx[i + 4] - E && x1 > bx[i] + E && x0 < bx[i + 3] - E) { if (mz < 0 && z0 >= bx[i + 5] - E) mz = Math.max(mz, bx[i + 5] - z0); if (mz > 0 && z1 <= bx[i + 2] + E) mz = Math.min(mz, bx[i + 2] - z1); }
      b.x += mx; b.y += my; b.z += mz; return [mx, my, mz];
    };
    const wasGround = b.onGround, ox = b.x, oy = b.y, oz = b.z, m = sweep(dx, dy, dz);
    const hx = Math.abs(m[0] - dx) > 1e-6, hz = Math.abs(m[2] - dz) > 1e-6; b.stepped = 0;
    b.hitY = Math.abs(m[1] - dy) > 1e-6; b.onGround = b.hitY && dy < 0; b.hitX = hx; b.hitZ = hz;
    if (step && (hx || hz) && (wasGround || b.onGround)) {
      const ax = b.x, ay = b.y, az = b.z; b.x = ox; b.y = oy; b.z = oz;
      sweep(0, step, 0); const u = b.y - oy; const s = sweep(dx, 0, dz); sweep(0, -u, 0);
      if (s[0] * s[0] + s[2] * s[2] > m[0] * m[0] + m[2] * m[2] + 1e-8) { b.onGround = true; b.stepped = b.y - ay; b.hitX = Math.abs(s[0] - dx) > 1e-6; b.hitZ = Math.abs(s[2] - dz) > 1e-6; }
      else { b.x = ax; b.y = ay; b.z = az; }
    }
  }
  overlaps(x0, y0, z0, x1, y1, z1) { const b = this.collect(x0, y0, z0, x1, y1, z1); for (let i = 0; i < b.length; i += 6) if (x1 > b[i] + 1e-4 && x0 < b[i + 3] - 1e-4 && y1 > b[i + 1] + 1e-4 && y0 < b[i + 4] - 1e-4 && z1 > b[i + 2] + 1e-4 && z0 < b[i + 5] - 1e-4) return true; return false; }
  fluidAt(x, y, z) { const X = Math.floor(x), Y = Math.floor(y), Z = Math.floor(z), id = this.get(X, Y, Z), k = Core.data.kind[id]; if (!k) return 0; if (Core.data.kind[this.get(X, Y + 1, Z)] === k) return k; const l = Core.data.level[id]; return y - Y < (l === 0 || l === 8 ? .88 : .8 - l * .1) ? k : 0; }
}
World.FULL = [[0, 0, 0, 16, 16, 16]];
World.HITS = [];
