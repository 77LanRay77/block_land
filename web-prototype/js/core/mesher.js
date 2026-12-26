/* 方嶼 — 網格產生器：把方塊體積轉成頂點
 * 每頂點 3 個 uint32：
 *   w0  x:10(1/32 格, +64) z:10 y:12(1/16 格, +32)
 *   w1  u:5 v:5 layer:9 normal:3 ao:2 sway:2 glow:2 flags:4
 *   w2  sky:8 block:8 tint565:16（水面則為 depth:5 foam:5 kind:2）
 * 四個輸出流：0 實心 1 鏤空 2 近景細節（蓬鬆葉、草叢） 3 水 */
function defineMesher(C) {
  'use strict';
  const { RT, H, hash3 } = C;
  const FN = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]];
  const FR = [[0, 0, -1], [0, 0, 1], [1, 0, 0], [1, 0, 0], [1, 0, 0], [-1, 0, 0]];
  const FU = [[0, 1, 0], [0, 1, 0], [0, 0, -1], [0, 0, 1], [0, 1, 0], [0, 1, 0]];
  const SR = [-1, 1, 1, -1], SU = [-1, -1, 1, 1], CU = [0, 16, 16, 0], CV = [16, 16, 0, 0];
  const COR = new Int8Array(6 * 4 * 3);
  for (let f = 0; f < 6; f++) for (let k = 0; k < 4; k++) for (let a = 0; a < 3; a++) COR[(f * 4 + k) * 3 + a] = (FN[f][a] + SR[k] * FR[f][a] + SU[k] * FU[f][a] + 1) / 2;
  C.FACE_N = FN;

  C.makeMesher = function () {
    const D = C.data, { rt, opq, occ, solid, tex, tint, sway, glow, kind, level, leaf, cut, jit, fluff, cross, tall, boxes, crossScale, topOnly, conn, lo } = D;
    const GRASS = C.B.grass, TUFT = C.T('tuft'), LAVA = C.T('lava'), WHITE = 0xFFFF, LH = [14, 13, 11, 10, 8, 6, 4, 2, 16];
    const S = [0, 1, 2, 3].map(() => ({ a: new Uint32Array(12 * 4096), n: 0 }));
    let bl, lt, W = 0, A = 0, skyOr = 0;
    const DN = new Int32Array(6), DR = new Int32Array(6), DU = new Int32Array(6);
    const room = (s, w) => { if (s.n + w > s.a.length) { const b = new Uint32Array(s.a.length * 2); b.set(s.a); s.a = b; } };
    const px = new Float64Array(4), py = new Float64Array(4), pz = new Float64Array(4), pu = new Int32Array(4), pv = new Int32Array(4), pa = new Int32Array(4), ps = new Int32Array(4), pb = new Int32Array(4), pw = new Int32Array(4);

    function quad(s, layer, nrm, gl, flags, tn, flip) {
      room(s, 12); const a = s.a; let n = s.n;
      for (let j = 0; j < 4; j++) {
        const k = flip ? (j + 1) & 3 : j;
        a[n++] = ((Math.round(px[k] * 32) + 64) | (Math.round(pz[k] * 32) + 64) << 10 | (Math.round(py[k] * 16) + 32) << 20) >>> 0;
        a[n++] = (pu[k] | pv[k] << 5 | layer << 10 | nrm << 19 | pa[k] << 22 | pw[k] << 24 | gl << 26 | flags << 28) >>> 0;
        a[n++] = (ps[k] | pb[k] << 8 | tn << 16) >>> 0; skyOr |= ps[k];
      }
      s.n = n;
    }
    function cubeFace(s, i, x, y, z, f, layer, sw, gl, tn, rot) {
      const p = i + DN[f], R = DR[f], U = DU[f];
      const iL = p - R, iR = p + R, iD = p - U, iU = p + U;
      const bL = bl[iL], bR = bl[iR], bD = bl[iD], bU = bl[iU], b0 = bl[iL - U], b1 = bl[iR - U], b2 = bl[iR + U], b3 = bl[iL + U];
      const l0 = lt[p], s0 = l0 >> 4, k0 = l0 & 15;
      for (let k = 0; k < 4; k++) {
        const sr = k === 1 || k === 2, su = k > 1;
        const ba = sr ? bR : bL, bb = su ? bU : bD, bc = k === 0 ? b0 : k === 1 ? b1 : k === 2 ? b2 : b3;
        const oa = occ[ba], ob = occ[bb], oc = occ[bc];
        pa[k] = oa && ob ? 0 : 3 - oa - ob - oc;
        let sk = s0, bk = k0, n = 1;
        if (!opq[ba]) { const l = lt[sr ? iR : iL]; sk += l >> 4; bk += l & 15; n++; }
        if (!opq[bb]) { const l = lt[su ? iU : iD]; sk += l >> 4; bk += l & 15; n++; }
        if (!opq[bc] && !(opq[ba] && opq[bb])) { const l = lt[p + (sr ? R : -R) + (su ? U : -U)]; sk += l >> 4; bk += l & 15; n++; }
        ps[k] = sk * 17 / n | 0; pb[k] = bk * 17 / n | 0; pw[k] = sw;
        const c = (f * 4 + k) * 3; px[k] = x + COR[c]; py[k] = y + COR[c + 1]; pz[k] = z + COR[c + 2];
        const r = (k + rot) & 3; pu[k] = CU[r]; pv[k] = CV[r];
      }
      quad(s, layer, f, gl, kind[bl[p]] === 1 ? 1 : 0, tn, pa[0] * 40 + ps[0] + pb[0] + pa[2] * 40 + ps[2] + pb[2] < pa[1] * 40 + ps[1] + pb[1] + pa[3] * 40 + ps[3] + pb[3]);
    }
    /* 非完整方塊的光：自己不透光時取六鄰最大值 */
    function ownLight(i) {
      if (lo[bl[i]] < 15) return lt[i];
      let s = 0, b = 0; for (let f = 0; f < 6; f++) { const l = lt[i + DN[f]]; if ((l >> 4) > s) s = l >> 4; if ((l & 15) > b) b = l & 15; }
      return s << 4 | b;
    }
    function box(s, i, x, y, z, b, tx, gl, tn, sw, topF) {
      const own = ownLight(i), x0 = b[0], y0 = b[1], z0 = b[2], x1 = b[3], y1 = b[4], z1 = b[5];
      for (let f = 0; f < 6; f++) {
        if (topF && f !== 2) continue;
        const flush = f === 0 ? x1 === 16 : f === 1 ? x0 === 0 : f === 2 ? y1 === 16 : f === 3 ? y0 === 0 : f === 4 ? z1 === 16 : z0 === 0;
        const nb = i + DN[f]; let l = own;
        if (flush) { if (opq[bl[nb]]) continue; if (lo[bl[nb]] < 15) l = lt[nb]; }
        const sk = (l >> 4) * 17, bk = (l & 15) * 17;
        for (let k = 0; k < 4; k++) {
          const c = (f * 4 + k) * 3, cx = COR[c] ? x1 : x0, cy = COR[c + 1] ? y1 : y0, cz = COR[c + 2] ? z1 : z0;
          px[k] = x + cx / 16; py[k] = y + cy / 16; pz[k] = z + cz / 16;
          pu[k] = f === 0 ? 16 - cz : f === 1 ? cz : f === 5 ? 16 - cx : cx; pv[k] = f === 2 ? cz : f === 3 ? 16 - cz : 16 - cy;
          pa[k] = 3; ps[k] = sk; pb[k] = bk; pw[k] = sw && COR[c + 1] ? sw : 0;
        }
        quad(s, tx[f], f, gl, kind[bl[i]] === 1 ? 1 : 0, tn, false);
      }
    }
    function crossQuads(s, i, x, y, z, layer, sw, gl, tn, w, h, ox, oz, y0) {
      const l = ownLight(i), sk = (l >> 4) * 17, bk = (l & 15) * 17, fl = kind[bl[i]] === 1 ? 1 : 0, r = w * .5, cx = x + .5 + ox, cz = z + .5 + oz;
      for (let q = 0; q < 2; q++) {
        const ax = cx - r, az = q ? cz + r : cz - r, bx = cx + r, bz = q ? cz - r : cz + r;
        for (let k = 0; k < 4; k++) {
          const right = k === 1 || k === 2, up = k > 1;
          px[k] = right ? bx : ax; pz[k] = right ? bz : az; py[k] = y + y0 + (up ? h : 0);
          pu[k] = CU[k]; pv[k] = CV[k]; pa[k] = up ? 3 : 2; ps[k] = sk; pb[k] = bk; pw[k] = up ? sw : 0;
        }
        quad(s, layer, 6, gl, fl, tn, false);
      }
    }
    function fluidH(i, k, dx, dz) {
      let sum = 0, n = 0;
      for (let j = 0; j < 4; j++) {
        const c = i + (j & 1 ? dx : 0) + (j & 2 ? dz : 0), id = bl[c];
        if (kind[id] === k) {
          if (kind[bl[c + A]] === k) return 16;
          const lv = level[id], h = LH[lv]; if (lv === 0) { sum += h * 8; n += 8; } else { sum += h; n++; }
        } else if (!solid[id]) n++;
      }
      return n ? Math.max(1, Math.round(sum / n)) : 14;
    }
    const depthOf = (i, k) => { let d = 0; while (d < 24 && i > 0 && kind[bl[i]] === k) { d++; i -= A; } return d; };
    const hh = new Int32Array(4);
    function fluid(i, x, y, z, id) {
      const k = kind[id], up = kind[bl[i + A]] === k, lavaL = k === 2, s = lavaL ? S[0] : S[3], gl = lavaL ? 3 : 0;
      // hh: 0(x0,z0) 1(x1,z0) 2(x1,z1) 3(x0,z1)
      hh[0] = fluidH(i, k, -1, -W); hh[1] = fluidH(i, k, 1, -W); hh[2] = fluidH(i, k, 1, W); hh[3] = fluidH(i, k, -1, W);
      const l = lt[i], lu = lt[i + A];
      if (!up) {
        const ls = opq[bl[i + A]] ? l : lu;
        for (let j = 0; j < 4; j++) {
          const h = j === 0 ? 3 : j === 1 ? 2 : j === 2 ? 1 : 0, dx = h === 1 || h === 2 ? 1 : -1, dz = h > 1 ? W : -W;
          px[j] = x + (dx > 0 ? 1 : 0); pz[j] = z + (dz > 0 ? 1 : 0); py[j] = y + hh[h] / 16; pu[j] = CU[j]; pv[j] = CV[j]; pa[j] = 3; pw[j] = hh[h] >= 13 ? 3 : 0;
          if (lavaL) { ps[j] = (ls >> 4) * 17; pb[j] = 255; continue; }
          let dep = 0, foam = 0;
          for (let q = 0; q < 4; q++) { const c = i + (q & 1 ? dx : 0) + (q & 2 ? dz : 0); if (kind[bl[c]] === k) dep += depthOf(c, k); else if (solid[bl[c]]) foam = 31; }
          ps[j] = (ls >> 4) * 17; pb[j] = (ls & 15) * 17; pa[j] = 3; pd[j] = Math.min(31, Math.round(dep / 4 * 1.3)) | foam << 5 | (k === 3 ? 1 : 0) << 10;
        }
        if (lavaL) quad(s, LAVA, 2, gl, 0, WHITE, false); else waterQuad(s, 2, 0);
      }
      for (let f = 0; f < 6; f++) {
        if (f === 2) continue;
        const nb = bl[i + DN[f]]; if (kind[nb] === k || opq[nb]) continue;
        const ln = lt[i + DN[f]];
        for (let j = 0; j < 4; j++) {
          const c = (f * 4 + j) * 3, cx = COR[c], cy = COR[c + 1], cz = COR[c + 2], h = cz ? (cx ? 2 : 3) : (cx ? 1 : 0);
          px[j] = x + cx; pz[j] = z + cz; py[j] = y + (cy ? hh[h] / 16 : 0); pu[j] = CU[j]; pv[j] = cy ? 16 - hh[h] : 16; pa[j] = 3; pw[j] = 0; ps[j] = (ln >> 4) * 17; pb[j] = lavaL ? 255 : (ln & 15) * 17; pd[j] = 5 | (k === 3 ? 1 : 0) << 10;
        }
        if (lavaL) quad(s, LAVA, f, gl, 0, WHITE, false); else waterQuad(s, f, 2);
      }
    }
    const pd = new Int32Array(4);
    function waterQuad(s, nrm, flags) {
      room(s, 12); const a = s.a; let n = s.n;
      for (let k = 0; k < 4; k++) {
        a[n++] = ((Math.round(px[k] * 32) + 64) | (Math.round(pz[k] * 32) + 64) << 10 | (Math.round(py[k] * 16) + 32) << 20) >>> 0;
        a[n++] = (pu[k] | pv[k] << 5 | nrm << 19 | 3 << 22 | pw[k] << 24 | flags << 28) >>> 0;
        a[n++] = (ps[k] | pb[k] << 8 | pd[k] << 16) >>> 0; skyOr |= ps[k];
      }
      s.n = n;
    }
    const POST = [6, 0, 6, 10, 16, 10], RAIL = [[10, 11, 7, 16, 13, 9], [10, 5, 7, 16, 7, 9]];
    const rail = (r, d) => d === 0 ? r : d === 1 ? [0, r[1], 7, 6, r[4], 9] : d === 2 ? [7, r[1], 10, 9, r[4], 16] : [7, r[1], 0, 9, r[4], 6];
    const RAILS = [0, 1, 2, 3].map(d => RAIL.map(r => rail(r, d)));

    /* 對體積 vol 的 [y0,y1) × nx × nz 產生網格。ox/oz 為體積內起點，wx/wz 為世界座標 */
    return function (vol, ox, oz, y0, y1, nx, nz, gt, ft, wx, wz) {
      bl = vol.bl; lt = vol.lt; if (W !== vol.W) { W = vol.W; A = W * W; for (let f = 0; f < 6; f++) { const o = v => v[0] + v[2] * W + v[1] * A; DN[f] = o(FN[f]); DR[f] = o(FR[f]); DU[f] = o(FU[f]); } }
      S[0].n = S[1].n = S[2].n = S[3].n = 0; skyOr = 0;
      for (let y = y0; y < y1; y++) for (let z = 0; z < nz; z++) for (let x = 0; x < nx; x++) {
        const i = x + ox + (z + oz) * W + (y + 1) * A, id = bl[i]; if (id === 0) continue;
        const r = rt[id];
        if (r === RT.CUBE) {
          let hs = -1;
          for (let f = 0; f < 6; f++) {
            if (opq[bl[i + DN[f]]]) continue;
            let tn = WHITE, rot = 0;
            if (f === 2 || f === 3) { if (hs < 0) hs = hash3(wx + x, y, wz + z, 11); if (id < 25 && id !== 3 && id !== 4 && id !== 11 && id !== 12) rot = hs & 3; }
            if (tint[id] === 1 && f !== 3) tn = gt[z << 4 | x];
            cubeFace(S[0], i, x, y, z, f, tex[id * 6 + f], 0, glow[id], tn, rot);
          }
          if (id === GRASS && bl[i + A] === 0) {
            if (hs < 0) hs = hash3(wx + x, y, wz + z, 11);
            if ((hs >> 4 & 15) < 7) crossQuads(S[2], i + A, x, y + 1, z, TUFT, 1, 0, gt[z << 4 | x], .82, .3 + (hs >> 8 & 7) * .045, ((hs >> 12 & 7) - 3.5) * .06, ((hs >> 15 & 7) - 3.5) * .06, 0);
          }
        } else if (r === RT.LEAVES) {
          let open = false; const tn = tint[id] === 2 ? ft[z << 4 | x] : WHITE;
          for (let f = 0; f < 6; f++) {
            const n = bl[i + DN[f]]; if (opq[n] || leaf[n]) continue;
            open = true; cubeFace(S[1], i, x, y, z, f, tex[id * 6 + f], 2, 0, tn, 0);
          }
          if (open) { const h = hash3(wx + x, y, wz + z, 23); crossQuads(S[2], i, x, y, z, fluff[id], 2, 0, tn, 1.62, 1.86, ((h & 7) - 3.5) * .05, ((h >> 3 & 7) - 3.5) * .05, -.43 + ((h >> 6 & 7) - 3.5) * .03); }
        } else if (r === RT.CROSS) {
          let oxx = 0, ozz = 0, hv = 1; const tn = tint[id] === 1 ? gt[z << 4 | x] : tint[id] === 2 ? ft[z << 4 | x] : WHITE;
          if (jit[id]) { const h = hash3(wx + x, 7, wz + z, 31); oxx = ((h & 15) - 7.5) * .022; ozz = ((h >> 4 & 15) - 7.5) * .022; hv = .86 + (h >> 8 & 15) * .02; }
          crossQuads(S[1], i, x, y, z, tex[id * 6], sway[id], glow[id], tn, .94, hv * tall[id], oxx, ozz, 0);
          if (kind[id] === 1) fluid(i, x, y, z, id);
        } else if (r === RT.LIQUID) fluid(i, x, y, z, id);
        else if (r === RT.GLASS) {
          for (let f = 0; f < 6; f++) { const n = bl[i + DN[f]]; if (opq[n] || n === id) continue; cubeFace(S[1], i, x, y, z, f, tex[id * 6 + f], 0, glow[id], WHITE, 0); }
        } else if (r === RT.MODEL) {
          const s = cut[id] ? S[1] : S[0], bx = boxes[id];
          for (let b = 0; b < bx.length; b++) box(s, i, x, y, z, bx[b].b, bx[b].tex, bx[b].glow || glow[id], WHITE, 0, topOnly[id]);
          if (cross[id] >= 0) { const h = hash3(wx + x, y, wz + z, 41), cs = crossScale[id]; crossQuads(S[1], i, x, y, z, cross[id], sway[id], 0, WHITE, cs, cs > 1 ? 1.3 : 1, ((h & 7) - 3.5) * .03, ((h >> 3 & 7) - 3.5) * .03, cs > 1 ? -.1 : 0); }
        } else if (r === RT.FENCE) {
          const tx = boxes[id] || (boxes[id] = [tex[id * 6], tex[id * 6], tex[id * 6], tex[id * 6], tex[id * 6], tex[id * 6]]);
          box(S[0], i, x, y, z, POST, tx, 0, WHITE, 0, 0);
          for (let d = 0; d < 4; d++) if (conn[bl[i + (d === 0 ? 1 : d === 1 ? -1 : d === 2 ? W : -W)]]) { box(S[0], i, x, y, z, RAILS[d][0], tx, 0, WHITE, 0, 0); box(S[0], i, x, y, z, RAILS[d][1], tx, 0, WHITE, 0, 0); }
        }
      }
      const total = S[0].n + S[1].n + S[2].n + S[3].n; if (!total) return null;
      const out = new Uint32Array(total); let o = 0; const q = [0, 0, 0, 0];
      for (let k = 0; k < 4; k++) { out.set(S[k].a.subarray(0, S[k].n), o); o += S[k].n; q[k] = S[k].n / 12; }
      return { data: out, q, lit: skyOr > 0 };
    };
  };

  /* Worker 任務：3×3 區塊方塊 → 中央區塊光照與各段網格 */
  C.makeChunkBuilder = function () {
    const lighter = C.makeLighter(), mesher = C.makeMesher(), W = 48, A = W * W, HH = H + 2, bl = new Uint16Array(A * HH);
    return function (nine, gt, ft, cx, cz) {
      bl.fill(C.B.stone, 0, A); bl.fill(0, A * (HH - 1), A * HH);
      for (let j = 0; j < 3; j++) for (let i = 0; i < 3; i++) {
        const b = (j * 3 + i) * 256 * H;
        for (let y = 0; y < H; y++) for (let z = 0; z < 16; z++) { const s = b + (y << 8 | z << 4); bl.set(nine.subarray(s, s + 16), (y + 1) * A + (j * 16 + z) * W + i * 16); }
      }
      const lt = lighter(bl), light = new Uint8Array(256 * H);
      for (let y = 0; y < H; y++) for (let z = 0; z < 16; z++) { const s = (y + 1) * A + (16 + z) * W + 16; light.set(lt.subarray(s, s + 16), y << 8 | z << 4); }
      const vol = { bl, lt, W }, secs = [];
      for (let s = 0; s < C.NSEC; s++) {
        let any = false; for (let y = s * 16; y < s * 16 + 16 && !any; y++) for (let k = 0; k < 256; k++) if (nine[4 * 256 * H + (y << 8 | k)]) { any = true; break; }
        secs.push(any ? mesher(vol, 16, 16, s * 16, s * 16 + 16, 16, 16, gt, ft, cx * 16, cz * 16) : null);
      }
      return { light, secs };
    };
  };
}
