/* 方嶼 — 光照（天光 + 方塊光，各 0–15）
 * makeLighter：Worker 用，對 3×3 區塊體積一次算完，中央區塊的結果是精確的。
 * makeRelighter：主執行緒用，挖放方塊時只更新受影響的格子，結果與前者一致。 */
function defineLight(C) {
  'use strict';
  const { H } = C;

  C.makeLighter = function () {
    const D = C.data, lo = D.lo, emit = D.emit, W = 48, A = W * W, HH = H + 2, N = A * HH;
    const sky = new Uint8Array(N), blk = new Uint8Array(N), top = new Int16Array(A), QM = (1 << 20) - 1, q = new Int32Array(QM + 1);
    const OPAQUE = C.B.stone;
    /* bl：48×48×(H+2)，y 索引 0 為底墊、H+1 為頂墊；會就地把最外圈改成不透光 */
    return function (bl) {
      sky.fill(0); blk.fill(0);
      for (let y = 0; y < HH; y++) {
        const b = y * A;
        for (let i = 0; i < W; i++) { bl[b + i] = OPAQUE; bl[b + (W - 1) * W + i] = OPAQUE; bl[b + i * W] = OPAQUE; bl[b + i * W + W - 1] = OPAQUE; }
      }
      top.fill(0);
      for (let z = 1; z < W - 1; z++) for (let x = 1; x < W - 1; x++) {
        const c = z * W + x; let y = HH - 1, i = c + y * A;
        while (y > 0 && lo[bl[i]] === 0) { sky[i] = 15; i -= A; y--; }
        top[c] = y;
      }
      let hd = 0, tl = 0;
      for (let z = 1; z < W - 1; z++) for (let x = 1; x < W - 1; x++) {
        const c = z * W + x, t = top[c];
        const m = Math.max(top[c - 1], top[c + 1], top[c - W], top[c + W], t + 1);
        for (let y = t + 1; y <= m && y < HH; y++) { q[tl] = c + y * A; tl = (tl + 1) & QM; }
      }
      while (hd !== tl) {
        const i = q[hd]; hd = (hd + 1) & QM; const l = sky[i]; if (l < 2) continue;
        for (let d = 0; d < 6; d++) {
          const n = d === 0 ? i + 1 : d === 1 ? i - 1 : d === 2 ? i + W : d === 3 ? i - W : d === 4 ? i - A : i + A;
          if (n < 0 || n >= N) continue;
          const o = lo[bl[n]]; if (o >= 15) continue;
          const v = d === 4 && l === 15 && o === 0 ? 15 : l - (o || 1);
          if (v > sky[n]) { sky[n] = v; q[tl] = n; tl = (tl + 1) & QM; }
        }
      }
      hd = tl = 0;
      for (let i = A; i < N - A; i++) { const e = emit[bl[i]]; if (e) { blk[i] = e; q[tl] = i; tl = (tl + 1) & QM; } }
      while (hd !== tl) {
        const i = q[hd]; hd = (hd + 1) & QM; const l = blk[i]; if (l < 2) continue;
        for (let d = 0; d < 6; d++) {
          const n = d === 0 ? i + 1 : d === 1 ? i - 1 : d === 2 ? i + W : d === 3 ? i - W : d === 4 ? i - A : i + A;
          if (n < 0 || n >= N) continue;
          const o = lo[bl[n]]; if (o >= 15) continue;
          const v = l - (o || 1);
          if (v > blk[n]) { blk[n] = v; q[tl] = n; tl = (tl + 1) & QM; }
        }
      }
      for (let i = 0; i < N; i++) sky[i] = sky[i] << 4 | blk[i];
      return sky;
    };
  };

  C.makeRelighter = function (getChunk, mark) {
    const D = C.data, lo = D.lo, emit = D.emit, cg = new Array(25);
    let qa = new Int32Array(1 << 18), ra = new Int32Array(1 << 18), rl = new Uint8Array(1 << 18);
    const DX = [1, -1, 0, 0, 0, 0], DZ = [0, 0, 1, -1, 0, 0], DY = [0, 0, 0, 0, -1, 1];
    let wx0 = 0, wz0 = 0;

    function channel(sh, sx, sy, sz) {
      const keep = sh ? 15 : 240, sky = sh === 4;
      let at = 0, rt = 0;
      const pushA = p => { if (at >= qa.length) { const n = new Int32Array(qa.length * 2); n.set(qa); qa = n; } qa[at++] = p; };
      const pushR = (p, l) => { if (rt >= ra.length) { const n = new Int32Array(ra.length * 2), m = new Uint8Array(ra.length * 2); n.set(ra); m.set(rl); ra = n; rl = m; } ra[rt] = p; rl[rt++] = l; };
      const p0 = sx | sz << 7 | sy << 14, c0 = cg[(sz >> 4) * 5 + (sx >> 4)], i0 = sy << 8 | (sz & 15) << 4 | (sx & 15);
      const old = c0.light[i0] >> sh & 15;
      if (old) { c0.light[i0] &= keep; mark(wx0 + sx, sy, wz0 + sz); pushR(p0, old); }
      for (let h = 0; h < rt; h++) {
        const p = ra[h], l = rl[h], x = p & 127, z = p >> 7 & 127, y = p >> 14;
        for (let d = 0; d < 6; d++) {
          const nx = x + DX[d], nz = z + DZ[d], ny = y + DY[d];
          if (ny < 0 || ny >= H || nx < 0 || nz < 0 || nx > 79 || nz > 79) continue;
          const c = cg[(nz >> 4) * 5 + (nx >> 4)]; if (!c) continue;
          const i = ny << 8 | (nz & 15) << 4 | (nx & 15), L = c.light[i] >> sh & 15; if (!L) continue;
          const np = nx | nz << 7 | ny << 14;
          if (L < l || (sky && d === 4 && l === 15 && L === 15)) {
            c.light[i] &= keep; mark(wx0 + nx, ny, wz0 + nz); pushR(np, L);
            if (!sky) { const e = emit[c.blocks[i]]; if (e) { c.light[i] |= e; pushA(np); } }
          } else pushA(np);
        }
      }
      const id = c0.blocks[i0];
      if (!sky && emit[id]) { c0.light[i0] = c0.light[i0] & keep | emit[id]; mark(wx0 + sx, sy, wz0 + sz); pushA(p0); }
      if (sky && sy === H - 1 && lo[id] === 0) { c0.light[i0] = c0.light[i0] & keep | 15 << 4; pushA(p0); }
      for (let d = 0; d < 6; d++) {
        const nx = sx + DX[d], nz = sz + DZ[d], ny = sy + DY[d]; if (ny < 0 || ny >= H) continue;
        const c = cg[(nz >> 4) * 5 + (nx >> 4)]; if (c && (c.light[ny << 8 | (nz & 15) << 4 | (nx & 15)] >> sh & 15)) pushA(nx | nz << 7 | ny << 14);
      }
      for (let h = 0; h < at; h++) {
        const p = qa[h], x = p & 127, z = p >> 7 & 127, y = p >> 14, cc = cg[(z >> 4) * 5 + (x >> 4)];
        const l = cc.light[y << 8 | (z & 15) << 4 | (x & 15)] >> sh & 15; if (l < 2) continue;
        for (let d = 0; d < 6; d++) {
          const nx = x + DX[d], nz = z + DZ[d], ny = y + DY[d];
          if (ny < 0 || ny >= H || nx < 0 || nz < 0 || nx > 79 || nz > 79) continue;
          const c = cg[(nz >> 4) * 5 + (nx >> 4)]; if (!c) continue;
          const i = ny << 8 | (nz & 15) << 4 | (nx & 15), o = lo[c.blocks[i]]; if (o >= 15) continue;
          const v = sky && d === 4 && l === 15 && o === 0 ? 15 : l - (o || 1);
          if (v > (c.light[i] >> sh & 15)) { c.light[i] = c.light[i] & keep | v << sh; mark(wx0 + nx, ny, wz0 + nz); pushA(nx | nz << 7 | ny << 14); }
        }
      }
    }
    /* 方塊已寫入後呼叫 */
    return function (x, y, z) {
      const cx = x >> 4, cz = z >> 4; wx0 = (cx - 2) * 16; wz0 = (cz - 2) * 16;
      for (let j = 0; j < 5; j++) for (let i = 0; i < 5; i++) { const c = getChunk(cx - 2 + i, cz - 2 + j); cg[j * 5 + i] = c && c.light ? c : null; }
      if (!cg[12]) return;
      channel(0, x - wx0, y, z - wz0); channel(4, x - wx0, y, z - wz0);
    };
  };
}
