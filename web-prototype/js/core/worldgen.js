/* 方嶼 — 世界生成：群島地形、生態區、洞穴、礦脈、樹木與遺跡
 * 所有函式皆為「種子 + 座標」的純函數，因此各 Worker 可獨立產生互相吻合的區塊。 */
function defineWorldgen(C) {
  'use strict';
  const { B, H, SEA, hash2, hash3, rng, Noise } = C;
  const BIOMES = C.BIOMES = [
    ['ocean', '近海'], ['beach', '沙灘'], ['meadow', '海風草原'], ['camphor', '樟樹林'], ['bamboo', '竹林'], ['tea', '茶丘'], ['cypress', '檜木霧林'],
    ['cherry', '櫻花谷'], ['silver', '芒草坡'], ['alpine', '高山草坡'], ['snow', '雪峰'], ['basalt', '玄武岩岸'], ['gorge', '大理石峽谷'], ['river', '溪流']
  ].map(([key, name], id) => ({ id, key, name }));
  const BI = C.BI = {}; for (const b of BIOMES) BI[b.key] = b.id;

  const smooth = (a, b, t) => { t = (t - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); };
  const lerp = (a, b, t) => a + (b - a) * t;
  const PTS = [[-1.4, 12], [-.45, 24], [-.2, 35], [-.06, 44], [0, 48.4], [.05, 51], [.14, 54.5], [.35, 61], [.7, 70], [1.4, 80]];
  function baseHeight(c) {
    if (c <= PTS[0][0]) return PTS[0][1];
    for (let i = 1; i < PTS.length; i++) if (c < PTS[i][0]) {
      const a = PTS[i - 1], b = PTS[i]; return lerp(a[1], b[1], (c - a[0]) / (b[0] - a[0]));
    }
    return PTS[PTS.length - 1][1];
  }
  const pack565 = (r, g, b) => ((Math.min(1, r) * 31 + .5) | 0) | ((Math.min(1, g) * 63 + .5) | 0) << 5 | ((Math.min(1, b) * 31 + .5) | 0) << 11;

  /* ───────── 樹木形狀：put(x,y,z,id,isLeaf) ───────── */
  C.growTree = function (type, x, y, z, seed, put) {
    const r = rng(seed), leaf = B[(type === 'giant' ? 'cypress' : type) + '_leaves'], log = B[(type === 'giant' ? 'cypress' : type) + '_log'];
    const blob = (cx, cy, cz, rx, ry) => {
      const R = Math.ceil(rx), Y = Math.ceil(ry);
      for (let dy = -Y; dy <= Y; dy++) for (let dz = -R; dz <= R; dz++) for (let dx = -R; dx <= R; dx++) {
        const d = (dx * dx + dz * dz) / (rx * rx) + dy * dy / (ry * ry);
        if (d < 1 - (hash3(cx + dx, cy + dy, cz + dz, seed) & 255) / 255 * .32) put(Math.round(cx) + dx, Math.round(cy) + dy, Math.round(cz) + dz, leaf, true);
      }
    };
    const limb = (x0, y0, z0, x1, y1, z1) => {
      const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), Math.abs(z1 - z0), 1);
      const ax = Math.abs(x1 - x0) > Math.abs(z1 - z0) ? (Math.abs(x1 - x0) > Math.abs(y1 - y0) ? '_x' : '') : (Math.abs(z1 - z0) > Math.abs(y1 - y0) ? '_z' : '');
      const id = B[type + '_log' + ax];
      for (let i = 0; i <= n; i++) put(Math.round(lerp(x0, x1, i / n)), Math.round(lerp(y0, y1, i / n)), Math.round(lerp(z0, z1, i / n)), id, false);
    };
    if (type === 'camphor') {
      const ht = 4 + (r() * 4 | 0), n = 2 + (r() * 2 | 0), a0 = r() * 6.28;
      for (let i = 0; i < ht; i++) put(x, y + i, z, log, false);
      blob(x, y + ht + 1, z, 2.9 + r() * .9, 2.3);
      for (let i = 0; i < n; i++) {
        const a = a0 + i * 6.28 / n + r() * .6, d = 2 + r() * 1.6, by = y + ht - 1 + (r() * 2 | 0), bx = x + Math.cos(a) * d, bz = z + Math.sin(a) * d;
        limb(x, y + ht - 2, z, Math.round(bx), by, Math.round(bz));
        blob(Math.round(bx), by + 1, Math.round(bz), 2.2 + r() * .7, 1.8);
      }
      put(x, y + ht, z, log, false);
    } else if (type === 'cypress') {
      const ht = 11 + (r() * 8 | 0), w = 2.7 + r() * 1.1;
      for (let i = 0; i < ht; i++) put(x, y + i, z, log, false);
      for (let t = 0; t < ht - 3; t++) {
        const tier = t % 3, rad = Math.min(w, .7 + t * .3) * (tier === 2 ? 1.12 : tier === 1 ? .84 : .55), R = Math.ceil(rad), yy = y + ht - t;
        for (let dz = -R; dz <= R; dz++) for (let dx = -R; dx <= R; dx++)
          if (dx * dx + dz * dz <= rad * rad + .3 && (hash3(x + dx, yy, z + dz, seed) & 15) > 0) put(x + dx, yy, z + dz, leaf, true);
      }
      put(x, y + ht + 1, z, leaf, true);
    } else if (type === 'giant') {
      const ht = 23 + (r() * 9 | 0);
      for (let i = -2; i < ht; i++) for (let k = 0; k < 4; k++) put(x + (k & 1), y + i, z + (k >> 1), log, false);
      for (const [dx, dz] of [[-1, 0], [2, 1], [0, -1], [1, 2], [-1, 1], [2, 0]]) { const n = 1 + (r() * 3 | 0); for (let i = -2; i < n; i++) put(x + dx, y + i, z + dz, log, false); }
      for (let t = 0; t < ht - 8; t++) {
        const tier = t % 4, rad = Math.min(5.6, 1.4 + t * .32) * (tier === 3 ? 1.08 : tier === 2 ? .9 : tier === 1 ? .62 : .42), R = Math.ceil(rad), yy = y + ht - t;
        for (let dz = -R; dz <= R + 1; dz++) for (let dx = -R; dx <= R + 1; dx++) {
          const ex = dx - .5, ez = dz - .5;
          if (ex * ex + ez * ez <= rad * rad + .4 && (hash3(x + dx, yy, z + dz, seed) & 15) > 1) put(x + dx, yy, z + dz, leaf, true);
        }
      }
      blob(x, y + ht + 1, z, 1.6, 1.8);
    } else if (type === 'cherry') {
      const ht = 3 + (r() * 2 | 0), n = 3 + (r() * 2 | 0), a0 = r() * 6.28;
      for (let i = 0; i < ht; i++) put(x, y + i, z, log, false);
      for (let i = 0; i < n; i++) {
        const a = a0 + i * 6.28 / n + r() * .5, d = 2.2 + r() * 1.4, by = y + ht + 1 + (r() * 2 | 0), bx = Math.round(x + Math.cos(a) * d), bz = Math.round(z + Math.sin(a) * d);
        limb(x, y + ht - 1, z, bx, by, bz);
        blob(bx, by + 1, bz, 2.4 + r() * .8, 1.7);
      }
      blob(x, y + ht + 3, z, 2.5, 1.8);
    } else if (type === 'palm') {
      const ht = 6 + (r() * 4 | 0), a = r() * 6.28, lean = r() * 2.4;
      let px = x, pz = z;
      for (let i = 0; i < ht; i++) {
        const k = (i / ht) * (i / ht) * lean; px = Math.round(x + Math.cos(a) * k); pz = Math.round(z + Math.sin(a) * k);
        put(px, y + i, pz, log, false);
      }
      const ty = y + ht; put(px, ty, pz, leaf, true);
      for (let i = 0; i < 8; i++) {
        const dx = [1, 1, 0, -1, -1, -1, 0, 1][i], dz = [0, 1, 1, 1, 0, -1, -1, -1][i], L = i & 1 ? 2 : 4;
        for (let k = 1; k <= L; k++) put(px + dx * k, ty + (k < 3 ? (i & 1 ? 0 : k === 1 ? 0 : 0) : k === 3 ? -1 : -2), pz + dz * k, leaf, true);
      }
      put(px, ty + 1, pz, leaf, true);
    }
  };

  C.createGen = function (seed) {
    const nW = new Noise(seed ^ 0x1a2b), nC = new Noise(seed ^ 0x77e1), nM = new Noise(seed ^ 0x3c41), nR = new Noise(seed ^ 0x90ab), nH = new Noise(seed ^ 0x5d2f);
    const nV = new Noise(seed ^ 0x2e8d), nT = new Noise(seed ^ 0x6b13), nU = new Noise(seed ^ 0x4f77), nF = new Noise(seed ^ 0x8c05), nB = new Noise(seed ^ 0x19d3);
    const cA = new Noise(seed ^ 0xa001), cB = new Noise(seed ^ 0xb002), cC = new Noise(seed ^ 0xc003), nP = new Noise(seed ^ 0xd004);

    /* 單一座標的地形取樣 */
    function sample(x, z, o) {
      const wx = x + 46 * nW.n2(x / 190, z / 190), wz = z + 46 * nW.n2(x / 190 + 37.7, z / 190 - 11.3);
      const r2 = x * x + z * z;
      const c = nC.fbm2(wx / 640, wz / 640, 4) * 1.3 + .44 * Math.exp(-r2 / 62000);
      const mm = smooth(.12, .46, c) * smooth(-.2, .3, nM.fbm2(x / 430, z / 430, 2));
      let h = baseHeight(c);
      if (mm > 0) h += mm * Math.pow(nR.ridge2(wx / 250, wz / 250, 5), 1.25) * 104;
      const hill = nH.fbm2(x / 88, z / 88, 3);
      h += hill * (1.5 + 9.5 * smooth(0, .3, c));
      h += nH.n2(x / 19 + 50, z / 19) * 1.15 * smooth(-.05, .1, c);
      // 茶丘梯田
      const tea = smooth(.26, .4, nF.n2(x / 300 + 71, z / 300)) * (1 - smooth(.1, .4, mm)) * smooth(.07, .17, c);
      if (tea > 0) {
        const th = h + 5 + 9 * nH.n2(x / 64 - 9, z / 64), k = th / 4, f = Math.floor(k);
        h = lerp(h, (f + smooth(.74, 1, k - f)) * 4 + .3, tea);
      }
      // 玄武岩柱狀海岸
      const bas = smooth(.24, .42, nB.n2(x / 250, z / 250) + nP.n2(x / 31 + 3, z / 31) * .05) * smooth(-.09, -.02, c) * smooth(.2, .1, c);
      if (bas > .02) {
        const q = Math.floor(x / 3 + (Math.floor(z / 3) & 1) * .5), s = Math.floor(z / 3), n = hash2(q, s, seed) & 7;
        h = lerp(h, Math.floor(h + 3.5) + (n < 3 ? 0 : n < 5 ? 1 : n < 7 ? 2 : 4), bas);
      }
      // 溪谷與峽谷
      const rv = Math.abs(nV.fbm2(wx / 470, wz / 470, 2)), rw = .017 + .009 * nV.n2(x / 300, z / 300), land = smooth(.03, .12, c);
      const spread = lerp(.085, .036, mm), valley = (1 - smooth(rw, rw + spread, rv)) * land;
      if (valley > 0) {
        if (h > SEA) h = lerp(h, Math.min(h, SEA + 2 + (h - SEA) * .1), Math.pow(valley, .7));
        const ch = (1 - smooth(rw * .85, rw * 1.3, rv)) * land;
        if (ch > 0) h = lerp(h, Math.min(h, SEA - 3.4), ch);
      }
      if (h > H - 12) h = H - 12 + (h - H + 12) * .1;
      const ed = nP.n2(x / 37 - 8, z / 37) * .075 + nP.n2(x / 11, z / 11 + 6) * .03;   // 讓生態區交界呈自然鋸齒
      const temp = nT.fbm2(x / 560, z / 560, 2) - Math.max(0, h - 62) / 95, hum = nU.fbm2(x / 480, z / 480, 2) * 1.2 + ed, flv = nF.n2(x / 260, z / 260 + 40) + ed;
      const jit = nP.n2(x / 23, z / 23) * 5;
      const gorge = smooth(.2, .5, mm) * smooth(.05, .4, valley);
      o.h = h; o.c = c; o.mm = mm; o.temp = temp; o.hum = hum; o.flv = flv; o.tea = tea; o.bas = bas; o.valley = valley; o.gorge = gorge;
      let b;
      if (h < SEA + .5) b = c < .04 ? BI.ocean : BI.river;
      else if (bas > .45) b = BI.basalt;
      else if (h < SEA + 3.4 && c < .1) b = BI.beach;
      else if (gorge > .5) b = BI.gorge;
      else if (h > 126 + jit) b = BI.snow;
      else if (h > 104 + jit) b = BI.alpine;
      else if (h > 76 + jit) b = hum > -.16 ? BI.cypress : BI.silver;
      else if (tea > .5) b = BI.tea;
      else if (flv > .34) b = BI.cherry;
      else if (flv < -.36) b = BI.bamboo;
      else if (hum > .06) b = BI.camphor;
      else if (hum < -.36) b = BI.silver;
      else b = BI.meadow;
      o.biome = b;
      return o;
    }

    function tints(o, i, gt, ft) {
      const l = smooth(-.45, .4, o.hum), hi = smooth(82, 124, o.h), ch = smooth(.28, .4, o.flv) * (1 - hi), sv = smooth(-.22, -.42, o.hum), te = o.tea;
      let r = lerp(.60, .31, l), g = lerp(.62, .58, l), b = lerp(.22, .17, l);
      r = lerp(r, .46, hi); g = lerp(g, .55, hi); b = lerp(b, .29, hi);
      r = lerp(r, .50, ch); g = lerp(g, .68, ch); b = lerp(b, .27, ch);
      r = lerp(r, .72, sv * .8); g = lerp(g, .60, sv * .8); b = lerp(b, .24, sv * .8);
      r = lerp(r, .36, te * .7); g = lerp(g, .62, te * .7); b = lerp(b, .15, te * .7);
      gt[i] = pack565(r, g, b);
      ft[i] = pack565(lerp(.42, .22, l) + hi * .05, lerp(.55, .50, l), lerp(.17, .15, l) + hi * .08);
    }

    /* ───────── 洞穴 ───────── */
    const la = (n, X, Y, Z, k) => k === 2 ? n.n3(X / 86, Y / 44, Z / 86) : n.n3(X / 54, Y / 33, Z / 54);
    function isCave(y, h, minH, a, b, c, op) {
      if (y < 4 || y > h) return false;
      if (minH <= SEA + 1 && y > minH - 6) return false;
      if (y > h - 5 && op < .1) return false;
      if (a * a + b * b < .0115 - .0045 * smooth(44, 92, y)) return true;
      return c > .36 + .5 * smooth(30, 56, y);
    }
    const lat = (n, k, x, y, z) => {
      const gx = Math.floor(x / 4), gy = Math.floor(y / 4), gz = Math.floor(z / 4), fx = x / 4 - gx, fy = y / 4 - gy, fz = z / 4 - gz;
      const v = (i, j, m) => la(n, (gx + i) * 4, (gy + j) * 4, (gz + m) * 4, k);
      return lerp(lerp(lerp(v(0, 0, 0), v(1, 0, 0), fx), lerp(v(0, 0, 1), v(1, 0, 1), fx), fz), lerp(lerp(v(0, 1, 0), v(1, 1, 0), fx), lerp(v(0, 1, 1), v(1, 1, 1), fx), fz), fy);
    };
    const caveAt = (x, y, z, h) => isCave(y, h, h, lat(cA, 0, x, y, z), lat(cB, 1, x, y, z), lat(cC, 2, x, y, z), nF.n2(x / 90, z / 90));

    /* ───────── 樹木候選（每區塊決定一次，供鄰居共用） ───────── */
    const treeCache = new Map(), s1 = {}, s2 = {};
    function treesOf(cx, cz) {
      const key = cx + ',' + cz; let out = treeCache.get(key);
      if (out) return out;
      out = [];
      const r = rng(hash2(cx, cz, seed ^ 0x51ed));
      if (hash2(cx, cz, seed ^ 0x9e1) % 7 === 0) {
        const px = cx * 16 + 8, pz = cz * 16 + 8; sample(px, pz, s1);
        if (s1.biome === BI.cypress) {
          const h = Math.floor(s1.h); sample(px + 2, pz + 2, s2);
          if (Math.abs(s2.h - s1.h) < 3 && !caveAt(px, h, pz, h)) out.push({ x: px, y: h + 1, z: pz, type: 'giant', seed: (r() * 1e9) | 0 });
        }
      }
      for (let gz = 0; gz < 4; gz++) for (let gx = 0; gx < 4; gx++) {
        const px = cx * 16 + gx * 4 + (r() * 4 | 0), pz = cz * 16 + gz * 4 + (r() * 4 | 0), u = r(), sd = (r() * 1e9) | 0;
        sample(px, pz, s1); const h = Math.floor(s1.h);
        if (h <= SEA) continue;
        let t = null;
        switch (s1.biome) {
          case BI.meadow: if (u < .022) t = 'camphor'; break;
          case BI.camphor: if (u < .3) t = 'camphor'; break;
          case BI.cypress: if (u < .36) t = 'cypress'; break;
          case BI.cherry: if (u < .17) t = 'cherry'; break;
          case BI.beach: if (u < .07 && h > SEA) t = 'palm'; break;
          case BI.tea: if (u < .012) t = 'cherry'; break;
          case BI.silver: if (u < .012) t = 'camphor'; break;
          case BI.alpine: if (u < .035) t = 'cypress'; break;
          case BI.gorge: if (u < .05) t = 'camphor'; break;
          case BI.basalt: if (u < .012) t = 'palm'; break;
        }
        if (!t) continue;
        if (out.length && out[0].type === 'giant' && Math.abs(px - out[0].x) < 5 && Math.abs(pz - out[0].z) < 5) continue;
        sample(px + 2, pz + 1, s2);
        if (Math.abs(s2.h - s1.h) > (t === 'cypress' ? 4 : 2.2) || caveAt(px, h, pz, h) || caveAt(px, h - 1, pz, h)) continue;
        if (siteBlocks(px, pz)) continue;
        out.push({ x: px, y: h + 1, z: pz, type: t, seed: sd });
      }
      treeCache.set(key, out);
      if (treeCache.size > 900) treeCache.delete(treeCache.keys().next().value);
      return out;
    }

    /* ───────── 遺跡與景點 ───────── */
    const SITES = { lighthouse: 256, pavilion: 112, slatehouse: 176, weir: 208, spring: 104 };
    const siteCache = new Map(), sp = {}, sq = {};
    function siteOf(type, rx, rz) {
      const key = type + rx + ',' + rz; let v = siteCache.get(key);
      if (v !== undefined) return v;
      v = null;
      const R = SITES[type], r = rng(hash2(rx, rz, seed ^ (type.length * 7919 + type.charCodeAt(0)))), M = 12;
      const tries = type === 'lighthouse' ? 70 : type === 'weir' ? 12 : 7;
      if (type === 'lighthouse' || r() < (type === 'pavilion' ? .7 : .75)) for (let t = 0; t < tries && !v; t++) {
        const x = rx * R + M + Math.floor(r() * (R - 2 * M)), z = rz * R + M + Math.floor(r() * (R - 2 * M));
        sample(x, z, sp);
        const h = Math.floor(sp.h);
        const span = d => { let lo = 999, hi = -999; for (let a = 0; a < 8; a++) { sample(x + Math.round(Math.cos(a * .785) * d), z + Math.round(Math.sin(a * .785) * d), sq); lo = Math.min(lo, sq.h); hi = Math.max(hi, sq.h); } return [lo, hi]; };
        if (type === 'lighthouse') {
          if (h < SEA + 2 || h > SEA + 18 || sp.valley > .2) continue;
          const near = span(5), far = span(17);
          if (far[0] < SEA - 1 && near[0] > SEA && near[1] - near[0] < 8) v = { type, x, z, y: h, seed: hash2(x, z, seed) };
        } else if (type === 'pavilion') {
          if (h < SEA + 4 || h > 118 || sp.valley > .5) continue;
          const s = span(4); if (s[1] - s[0] < 2.6 && !caveAt(x, h, z, h)) v = { type, x, z, y: h, seed: hash2(x, z, seed) };
        } else if (type === 'slatehouse') {
          if (h < 66 || h > 112) continue;
          const s = span(5); if (s[1] - s[0] < 4 && !caveAt(x, h, z, h)) v = { type, x, z, y: Math.floor((s[0] + s[1]) / 2), seed: hash2(x, z, seed) };
        } else if (type === 'spring') {
          if (h < 60 || h > 122 || sp.valley > .3) continue;
          const s = span(4); if (s[1] - s[0] < 3 && !caveAt(x, h - 2, z, h)) v = { type, x, z, y: Math.floor(s[0]), seed: hash2(x, z, seed) };
        } else if (type === 'weir') {
          if (sp.biome !== BI.ocean || h < SEA - 6 || h > SEA - 2) continue;
          const s = span(9); if (s[0] > SEA - 9 && s[1] < SEA) v = { type, x, z, y: h, seed: hash2(x, z, seed) };
        }
      }
      siteCache.set(key, v);
      return v;
    }
    function sitesNear(x0, z0, x1, z1) {
      const out = [];
      for (const type in SITES) {
        const R = SITES[type];
        for (let rz = Math.floor(z0 / R); rz <= Math.floor(z1 / R); rz++) for (let rx = Math.floor(x0 / R); rx <= Math.floor(x1 / R); rx++) {
          const s = siteOf(type, rx, rz);
          if (s && s.x >= x0 && s.x <= x1 && s.z >= z0 && s.z <= z1) out.push(s);
        }
      }
      return out;
    }
    function siteBlocks(x, z) {
      for (const s of sitesNear(x - 9, z - 9, x + 9, z + 9)) if (s.type !== 'weir') return true;
      return false;
    }

    function buildSite(s, put, get) {
      const { x, y, z } = s, r = rng(s.seed);
      const found = (dx, dz, id, depth) => { for (let k = 0; k < depth; k++) { const g = get(x + dx, y - k, z + dz); if (k > 0 && g > 0 && C.data.opq[g]) break; put(x + dx, y - k, z + dz, id); } };
      const clear = (rad, y0, y1) => { for (let dz = -rad; dz <= rad; dz++) for (let dx = -rad; dx <= rad; dx++) if (dx * dx + dz * dz <= rad * rad + 1) for (let k = y0; k <= y1; k++) put(x + dx, y + k, z + dz, 0); };
      if (s.type === 'lighthouse') {
        const T = 18; clear(6, 1, T + 9);
        for (let dz = -6; dz <= 6; dz++) for (let dx = -6; dx <= 6; dx++) { const d = Math.sqrt(dx * dx + dz * dz); if (d < 6.2) found(dx, dz, d < 5.2 ? B.stone_bricks : B.mossrock, 12); }
        for (let k = 1; k <= T; k++) for (let dz = -4; dz <= 4; dz++) for (let dx = -4; dx <= 4; dx++) {
          const d = Math.sqrt(dx * dx + dz * dz), R = k < 6 ? 3.9 : 3.4;
          if (d >= 2.5 && d < R) {
            const win = k % 6 === 4 && ((dx === 0 && Math.abs(dz) >= 3 && dz > 0) || (dz === 0 && Math.abs(dx) >= 3));
            put(x + dx, y + k, z + dz, win ? B.glass : (Math.floor((k - 1) / 3) & 1) ? B.red_bricks : B.marble_bricks);
          }
        }
        for (let k = 1; k <= 2; k++) for (let dz = 3; dz <= 4; dz++) put(x, y + k, z + dz, 0);
        for (let dz = -5; dz <= 5; dz++) for (let dx = -5; dx <= 5; dx++) {
          const d = Math.sqrt(dx * dx + dz * dz);
          if (d < 4.7) put(x + dx, y + T, z + dz, B.stone_bricks);
          if (d >= 3.9 && d < 4.7) put(x + dx, y + T + 1, z + dz, B.fence);
          if (d >= 2.5 && d < 3.4) for (let k = 1; k <= 3; k++) put(x + dx, y + T + k, z + dz, (Math.abs(dx) === 2 && Math.abs(dz) === 2) ? B.copper_block : (dx === 0 && dz === 3 && k < 3) ? 0 : B.glass);
          for (let k = 0; k < 4; k++) if (d < 3.9 - k) put(x + dx, y + T + 4 + k, z + dz, k === 3 ? B.copper_block : B.red_tiles);
        }
        for (let k = 1; k <= T; k++) put(x, y + k, z - 2, B.ladder_s);
        put(x, y + T + 1, z, B.stone_bricks); put(x, y + T + 2, z, B.beacon);
        put(x + 2, y + 1, z, B.chest_w); put(x - 2, y + 1, z, B.workbench);
      } else if (s.type === 'pavilion') {
        clear(4, 1, 6);
        for (let dz = -2; dz <= 2; dz++) for (let dx = -2; dx <= 2; dx++) found(dx, dz, (dx + dz) & 1 ? B.stone_bricks : B.tile_wave, 5);
        for (const [dx, dz] of [[-2, -2], [2, -2], [-2, 2], [2, 2]]) for (let k = 1; k <= 3; k++) put(x + dx, y + k, z + dz, B.cypress_log);
        for (let dz = -3; dz <= 3; dz++) for (let dx = -3; dx <= 3; dx++) {
          const m = Math.max(Math.abs(dx), Math.abs(dz));
          const dir = Math.abs(dx) > Math.abs(dz) ? (dx > 0 ? 'w' : 'e') : (dz > 0 ? 'n' : 's');
          if (m === 3) put(x + dx, y + 4, z + dz, Math.abs(dx) === Math.abs(dz) ? B.slate_tiles_slab : B['slate_tiles_stairs_' + dir]);
          else if (m === 2) { put(x + dx, y + 4, z + dz, B.cypress_planks); put(x + dx, y + 5, z + dz, Math.abs(dx) === Math.abs(dz) ? B.slate_tiles_slab : B['slate_tiles_stairs_' + dir]); }
          else put(x + dx, y + 5, z + dz, m === 0 ? B.slate_tiles : B.slate_tiles);
        }
        put(x, y + 6, z, B.slate_tiles_slab); put(x, y + 4, z, B.lantern); put(x - 1, y + 1, z - 2, B.cypress_planks_slab); put(x, y + 1, z - 2, B.chest_s); put(x + 1, y + 1, z - 2, B.cypress_planks_slab);
      } else if (s.type === 'slatehouse') {
        for (let dz = -3; dz <= 3; dz++) for (let dx = -4; dx <= 4; dx++) {
          found(dx, dz, r() < .3 ? B.mossrock : B.slate, 6);
          for (let k = 1; k <= 5; k++) put(x + dx, y + k, z + dz, 0);
          const edge = Math.abs(dx) === 4 || Math.abs(dz) === 3;
          if (edge && !(dz === 3 && dx === 0)) { const hh = 3 - (r() < .35 ? 1 : 0) - (r() < .15 ? 1 : 0); for (let k = 1; k <= hh; k++) put(x + dx, y + k, z + dz, r() < .25 ? B.mossrock : B.slate); }
          if (dz < 0 && r() < .85) put(x + dx, y + 4, z + dz, B.slate_tiles_slab);
        }
        put(x - 3, y + 1, z - 2, B.chest_s); put(x + 2, y + 1, z - 2, B.kiln_s); put(x + 3, y + 1, z + 1, B.glowcap);
      } else if (s.type === 'spring') {
        for (let dz = -5; dz <= 5; dz++) for (let dx = -5; dx <= 5; dx++) {
          const d = Math.sqrt(dx * dx + dz * dz) + ((hash2(x + dx, z + dz, seed) & 7) / 7 - .5) * .9;
          if (d < 4.6) { for (let k = 1; k <= 5; k++) put(x + dx, y + k, z + dz, 0); }
          if (d < 3.3) { put(x + dx, y, z + dz, B.spring); if (d < 2.1) put(x + dx, y - 1, z + dz, B.spring); put(x + dx, y - (d < 2.1 ? 2 : 1), z + dz, B.mossrock); }
          else if (d < 4.6) found(dx, dz, r() < .6 ? B.mossrock : B.stone, 4);
        }
      } else if (s.type === 'weir') {
        const wall = (px, pz) => { for (let k = SEA; k > SEA - 10; k--) { const g = get(px, k, pz); if (g > 0 && C.data.opq[g] && g !== B.coralstone && g !== B.basalt) break; put(px, k, pz, (hash3(px, k, pz, 5) & 3) ? B.basalt : B.coralstone); } };
        for (let i = 0; i < 90; i++) {
          const t = i / 90 * 6.2832, hx = 16 * Math.pow(Math.sin(t), 3), hy = 13 * Math.cos(t) - 5 * Math.cos(2 * t) - 2 * Math.cos(3 * t) - Math.cos(4 * t);
          if (Math.abs(t - 3.1416) < .16) continue;
          wall(x + Math.round(hx * .58), z - Math.round(hy * .58));
        }
      }
    }

    /* ───────── 產生單一區塊 ───────── */
    const M = 4, W = 16 + 2 * M, hm = new Int16Array(W * W);
    const GX = 5, GY = H / 4 + 1, LN = GX * GX * GY, L0 = new Float32Array(LN), L1 = new Float32Array(LN), L2 = new Float32Array(LN);
    const smp = []; for (let i = 0; i < 256; i++) smp.push({});
    const tmp = {};
    const ORES = [['coal_ore', 13, 11, 18, 118], ['copper_ore', 9, 8, 12, 88], ['iron_ore', 9, 7, 6, 66], ['sulfur_ore', 4, 6, 5, 56], ['dawn_ore', 3, 4, 5, 34], ['jade_ore', 3, 4, 4, 28], ['gravel', 3, 26, 20, 90], ['clay', 1, 20, 34, 60]];

    function generate(cx, cz) {
      const bl = new Uint16Array(256 * H), gt = new Uint16Array(256), ft = new Uint16Array(256), bio = new Uint8Array(256);
      const X0 = cx * 16, Z0 = cz * 16;
      for (let z = -M; z < 16 + M; z++) for (let x = -M; x < 16 + M; x++) {
        const inner = x >= 0 && z >= 0 && x < 16 && z < 16, o = inner ? smp[z * 16 + x] : tmp;
        sample(X0 + x, Z0 + z, o); hm[(z + M) * W + x + M] = Math.floor(o.h);
        if (inner) { tints(o, z * 16 + x, gt, ft); bio[z * 16 + x] = o.biome; }
      }
      // 洞穴雜訊晶格
      for (let gy = 0; gy < GY; gy++) for (let gz = 0; gz < GX; gz++) for (let gx = 0; gx < GX; gx++) {
        const i = (gy * GX + gz) * GX + gx, X = X0 + gx * 4, Y = gy * 4, Z = Z0 + gz * 4;
        if (Y > 132) { L0[i] = L1[i] = 1; L2[i] = -1; continue; }
        L0[i] = la(cA, X, Y, Z, 0); L1[i] = la(cB, X, Y, Z, 1); L2[i] = la(cC, X, Y, Z, 2);
      }
      const tri = (L, gi, fx, fy, fz) => {
        const a = L[gi] + (L[gi + 1] - L[gi]) * fx, b = L[gi + GX] + (L[gi + GX + 1] - L[gi + GX]) * fx, g2 = gi + GX * GX;
        const c = L[g2] + (L[g2 + 1] - L[g2]) * fx, d = L[g2 + GX] + (L[g2 + GX + 1] - L[g2 + GX]) * fx;
        const e = a + (b - a) * fz, f = c + (d - c) * fz; return e + (f - e) * fy;
      };

      for (let z = 0; z < 16; z++) for (let x = 0; x < 16; x++) {
        const o = smp[z * 16 + x], mi = (z + M) * W + x + M, h = hm[mi], wx = X0 + x, wz = Z0 + z, k = z << 4 | x, b = o.biome;
        const sl = Math.max(Math.abs(hm[mi + 1] - hm[mi - 1]), Math.abs(hm[mi + W] - hm[mi - W]), Math.abs(hm[mi + 1] - h) * 1.5, Math.abs(hm[mi - 1] - h) * 1.5, Math.abs(hm[mi + W] - h) * 1.5, Math.abs(hm[mi - W] - h) * 1.5);
        const hs = hash2(wx, wz, seed ^ 0x3131) / 4294967296;
        const mb = nB.n2(wx / 210 + 90, wz / 210) + o.gorge * 1.2;
        const deep = 21 + 6 * nP.n2(wx / 40, wz / 40);
        const rock = o.bas > .4 ? B.basalt : mb > .3 ? B.marble : B.stone;
        let top = B.grass, fill = B.soil, dep = 3, sub = 0, subd = 0;
        switch (b) {
          case BI.ocean: top = fill = h > SEA - 10 ? B.sand : hs < .15 ? B.clay : B.gravel; if (nB.n2(wx / 130, wz / 130) > .3 && h > SEA - 10) top = fill = B.blacksand; sub = B.coralstone; subd = 3; break;
          case BI.river: top = fill = nP.n2(wx / 14, wz / 14) > .15 ? B.gravel : nP.n2(wx / 21 + 5, wz / 21) > .3 ? B.clay : B.sand; break;
          case BI.beach: top = fill = nB.n2(wx / 130, wz / 130) > .3 ? B.blacksand : B.sand; dep = 4; sub = B.coralstone; subd = 4; break;
          case BI.basalt: if (nP.n2(wx / 13, wz / 13) > .12 && h > SEA + 3) { dep = 1; fill = B.basalt; } else top = fill = B.basalt; break;
          case BI.gorge: if (sl >= 4) { top = fill = B.marble; } else if (h < SEA + 3 && hs < .4) top = fill = B.gravel; break;
          case BI.snow: if (sl >= 7) top = fill = rock; else { top = B.snow; fill = hs < .5 ? B.snow : rock; dep = 2; } break;
          case BI.alpine: if (sl >= 6) top = fill = rock; else if (h > 116 + hs * 8) top = B.snowgrass; break;
          case BI.cypress: if (sl >= 7) top = fill = hs < .5 ? B.mossrock : rock; else if (hs < .035) top = B.mossrock; break;
          default: if (sl >= 7) top = fill = rock;
        }
        if (h <= SEA && top === B.grass) top = B.soil;
        for (let y = 0; y <= h; y++) {
          let id;
          if (y === 0 || (y < 3 && (hash3(wx, y, wz, seed) & 3) < 3 - y)) id = B.core;
          else if (y === h) id = top;
          else if (y > h - dep) id = fill;
          else if (sub && y > h - dep - subd) id = sub;
          else id = y < deep ? B.slate : rock;
          bl[y << 8 | k] = id;
        }
        for (let y = h + 1; y <= SEA; y++) bl[y << 8 | k] = B.water;
        // 洞穴雕刻
        let mh = h;
        if (h < SEA + 14) for (let dz = -3; dz <= 3; dz++) for (let dx = -3; dx <= 3; dx++) { const q = hm[mi + dz * W + dx]; if (q < mh) mh = q; }
        const op = nF.n2(wx / 90, wz / 90), gx = x >> 2, gz = z >> 2, fx = (x & 3) / 4, fz = (z & 3) / 4, ymax = Math.min(h, 131);
        for (let y = 4; y <= ymax; y++) {
          const gi = ((y >> 2) * GX + gz) * GX + gx, fy = (y & 3) / 4;
          const a = tri(L0, gi, fx, fy, fz), bb = tri(L1, gi, fx, fy, fz);
          let c = -1; if (y < 60) c = tri(L2, gi, fx, fy, fz);
          if (isCave(y, h, mh, a, bb, c, op)) bl[y << 8 | k] = y < 8 ? B.lava : 0;
        }
      }

      // 礦脈
      const r = rng(hash2(cx, cz, seed ^ 0x0e5));
      const isRock = id => id === B.stone || id === B.slate || id === B.marble || id === B.basalt;
      for (const [key, tries, size, y0, y1] of ORES) for (let t = 0; t < tries; t++) {
        let x = 1 + r() * 14 | 0, y = y0 + (r() + r()) * .5 * (y1 - y0) | 0, z = 1 + r() * 14 | 0; const n = size * (.5 + r() * .8) | 0, id = B[key];
        for (let i = 0; i < n; i++) {
          if (x >= 0 && x < 16 && z >= 0 && z < 16 && y > 2) { const q = y << 8 | z << 4 | x; if (isRock(bl[q])) bl[q] = id; }
          const d = r() * 6 | 0; if (d === 0) x++; else if (d === 1) x--; else if (d === 2) z++; else if (d === 3) z--; else if (d === 4) y++; else y--;
        }
      }
      // 洞穴地面的發光植物與晶簇
      for (let z = 0; z < 16; z++) for (let x = 0; x < 16; x++) {
        const wx = X0 + x, wz = Z0 + z, k = z << 4 | x, lim = Math.min(hm[(z + M) * W + x + M] - 6, 74), g = nP.n2(wx / 26 + 70, wz / 26);
        for (let y = 8; y < lim; y++) {
          if (bl[y << 8 | k] !== 0 || !isRock(bl[(y - 1) << 8 | k])) continue;
          const u = hash3(wx, y, wz, seed ^ 0x777) / 4294967296;
          if (y < 46 && u < .007) bl[y << 8 | k] = B.crystal;
          else if (g > .2 && u > .93) bl[y << 8 | k] = B.glowcap;
          else if (u > .4 && u < .403) bl[y << 8 | k] = B.mushroom;
        }
      }

      const put = (x, y, z, id) => { x -= X0; z -= Z0; if (x < 0 || z < 0 || x > 15 || z > 15 || y < 1 || y >= H) return; bl[y << 8 | z << 4 | x] = id; };
      const get = (x, y, z) => { x -= X0; z -= Z0; if (x < 0 || z < 0 || x > 15 || z > 15 || y < 0 || y >= H) return -1; return bl[y << 8 | z << 4 | x]; };
      for (const s of sitesNear(X0 - 11, Z0 - 11, X0 + 26, Z0 + 26)) buildSite(s, put, get);

      // 樹木
      const D = C.data;
      const putT = (x, y, z, id, lf) => {
        x -= X0; z -= Z0; if (x < 0 || z < 0 || x > 15 || z > 15 || y < 1 || y >= H) return;
        const q = y << 8 | z << 4 | x, old = bl[q];
        if (lf ? (old === 0 || (D.repl[old] && !D.kind[old])) : (!D.opq[old] || D.leaf[old] || old === B.grass || old === B.soil)) { if (!lf && D.kind[old]) return; bl[q] = id; }
      };
      for (let dz = -1; dz <= 1; dz++) for (let dx = -1; dx <= 1; dx++) for (const t of treesOf(cx + dx, cz + dz)) {
        if (t.x < X0 - 9 || t.x > X0 + 24 || t.z < Z0 - 9 || t.z > Z0 + 24) continue;
        C.growTree(t.type, t.x, t.y, t.z, t.seed, putT);
        if (get(t.x, t.y - 1, t.z) === B.grass) put(t.x, t.y - 1, t.z, B.soil);
      }

      // 地表植被
      for (let z = 0; z < 16; z++) for (let x = 0; x < 16; x++) {
        const o = smp[z * 16 + x], h = hm[(z + M) * W + x + M], k = z << 4 | x, wx = X0 + x, wz = Z0 + z; if (h >= H - 18) continue;
        const g = bl[h << 8 | k], ai = (h + 1) << 8 | k, u = hash2(wx, wz, seed ^ 0x77) / 4294967296, v = hash2(wx, wz, seed ^ 0x99) / 4294967296, pt = nP.n2(wx / 17, wz / 17), rg = nP.n2(wx / 74 + 9, wz / 74);
        if (h < SEA) {
          if (bl[ai] !== B.water || h + 1 >= SEA || !D.opq[g]) continue;
          const dp = SEA - h;
          if (o.biome === BI.ocean && rg > .12 && dp < 13 && dp > 2 && u < .2 + pt * .25) bl[ai] = v < .4 ? B.coral_red : v < .74 ? B.coral_gold : B.coral_blue;
          else if (pt > -.05 && u < .3 && dp < 17) bl[ai] = B.seagrass;
          continue;
        }
        if (bl[ai] !== 0) continue;
        let p = 0;
        if (g === B.grass) switch (o.biome) {
          case BI.meadow: p = u < .13 + .22 * Math.max(0, pt) ? B.tallgrass : u > .994 ? B.wild_yam : (rg > .32 && v < .32) ? B.daylily : (pt > .42 && v < .2) ? (h < SEA + 10 ? B.lily : B.azalea) : 0; break;
          case BI.camphor: p = u < .15 ? B.tallgrass : u < .22 ? B.fern : u > .993 ? B.wild_yam : u > .984 ? B.mushroom : (pt > .45 && v < .16) ? B.hydrangea : 0; break;
          case BI.bamboo: if (u < .16) { const n = 7 + (v * 7 | 0); for (let i = 0; i < n; i++) if (h + 1 + i < H) bl[(h + 1 + i) << 8 | k] = i > n - 4 ? B.bamboo_top : B.bamboo; } else p = u < .26 ? B.fern : u > .985 ? B.mushroom : 0; break;
          case BI.tea: { const sl = Math.max(Math.abs(hm[(z + M) * W + x + M + 1] - h), Math.abs(hm[(z + M + 1) * W + x + M] - h)); const row = ((wx + Math.round(3 * nP.n2(wx / 30, wz / 30))) % 3 + 3) % 3, gap = ((wz % 17) + 17) % 17; p = sl === 0 && row === 0 && gap > 1 && o.tea > .8 ? B.teabush : u < .03 ? B.tallgrass : u > .985 ? B.hydrangea : 0; break; }
          case BI.cypress: p = u < .22 ? B.fern : u < .27 ? B.tallgrass : u > .985 ? B.mushroom : (pt > .35 && v < .18) ? B.hydrangea : 0; break;
          case BI.cherry: p = u < .12 ? B.tallgrass : u < .36 ? B.petals : (pt > .3 && v < .14) ? B.azalea : 0; break;
          case BI.silver: p = u < .42 + .3 * pt ? B.silvergrass : u < .55 ? B.tallgrass : (rg > .3 && v < .3) ? B.daylily : 0; break;
          case BI.alpine: p = u < .18 ? B.tallgrass : (rg > .1 && v < .4) ? B.daylily : (pt > .3 && v < .22) ? B.azalea : 0; break;
          case BI.gorge: p = u < .14 ? B.fern : u < .22 ? B.tallgrass : (pt > .35 && v < .14) ? B.lily : 0; break;
          case BI.basalt: p = u < .3 ? B.tallgrass : (v < .12) ? B.lily : 0; break;
          default: p = u < .1 ? B.tallgrass : 0;
        }
        if (p) bl[ai] = p;
      }
      return { bl, gt, ft, bio };
    }

    function findSpawn() {
      const o = {}, q = {}; let best = null, bs = -1e9;
      for (let R = 0; R < 420; R += 9) for (let a = 0; a < Math.max(1, R / 5); a++) {
        const an = a / Math.max(1, R / 5) * 6.2832, x = Math.round(Math.cos(an) * R), z = Math.round(Math.sin(an) * R);
        sample(x, z, o); const h = Math.floor(o.h);
        if (h < SEA + 3 || h > SEA + 22) continue;
        const good = o.biome === BI.meadow || o.biome === BI.camphor || o.biome === BI.cherry || o.biome === BI.tea;
        if (!good) continue;
        let flat = 0; for (const [dx, dz] of [[4, 0], [-4, 0], [0, 4], [0, -4]]) { sample(x + dx, z + dz, q); flat = Math.max(flat, Math.abs(q.h - o.h)); }
        if (flat > 2.5 || caveAt(x, h, z, h) || siteBlocks(x, z)) continue;
        let woods = 0; for (let i = 0; i < 6; i++) { sample(x + Math.round(Math.cos(i) * 26), z + Math.round(Math.sin(i) * 26), q); if (q.biome === BI.camphor || q.biome === BI.cherry || q.biome === BI.cypress) woods++; }
        const score = woods * 14 + (o.biome === BI.meadow ? 12 : 0) - R * .22 - flat * 4;
        if (score > bs) { bs = score; best = { x, y: h + 1, z }; }
        if (R > 200 && best) return best;
      }
      return best || { x: 0, y: Math.max(SEA + 1, Math.floor(sample(0, 0, o).h) + 1), z: 0 };
    }

    /* 供主執行緒查詢：附近的燈塔 */
    function lighthouses(x, z, n) {
      const R = SITES.lighthouse, rx = Math.floor(x / R), rz = Math.floor(z / R), out = [];
      for (let dz = -n; dz <= n; dz++) for (let dx = -n; dx <= n; dx++) { const s = siteOf('lighthouse', rx + dx, rz + dz); if (s) out.push({ x: s.x, y: s.y + 20, z: s.z, d: Math.hypot(s.x - x, s.z - z) }); }
      return out.sort((a, b) => a.d - b.d);
    }
    return { generate, sample, findSpawn, lighthouses, siteOf, sitesNear, caveAt, treesOf };
  };
}
