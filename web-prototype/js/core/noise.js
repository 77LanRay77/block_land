/* 方嶼 — 雜湊、亂數與梯度雜訊（主執行緒與 Worker 共用） */
function defineNoise(C) {
  'use strict';
  C.hash2 = function (x, z, s) {
    let h = Math.imul(x | 0, 374761393) ^ Math.imul(z | 0, 668265263) ^ Math.imul(s | 0, 1442695041);
    h = Math.imul(h ^ (h >>> 13), 1274126177);
    h = Math.imul(h ^ (h >>> 16), 2246822519);
    return (h ^ (h >>> 13)) >>> 0;
  };
  C.hash3 = function (x, y, z, s) {
    let h = Math.imul(x | 0, 374761393) ^ Math.imul(y | 0, 1103515245) ^ Math.imul(z | 0, 668265263) ^ Math.imul(s | 0, 1442695041);
    h = Math.imul(h ^ (h >>> 13), 1274126177);
    h = Math.imul(h ^ (h >>> 16), 2246822519);
    return (h ^ (h >>> 13)) >>> 0;
  };
  C.rng = function (seed) {
    let a = seed >>> 0;
    return function () {
      a = (a + 0x6D2B79F5) | 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  };
  C.seedFrom = function (str) {
    str = String(str);
    if (/^-?\d{1,10}$/.test(str)) return (parseInt(str, 10) >>> 0);
    let h = 2166136261;
    for (let i = 0; i < str.length; i++) h = Math.imul(h ^ str.charCodeAt(i), 16777619);
    return h >>> 0;
  };

  const G2 = [1, 0, -1, 0, 0, 1, 0, -1, .7071, .7071, -.7071, .7071, .7071, -.7071, -.7071, -.7071];
  C.Noise = class {
    constructor(seed) {
      const r = C.rng(seed), p = new Uint8Array(256);
      for (let i = 0; i < 256; i++) p[i] = i;
      for (let i = 255; i > 0; i--) { const j = (r() * (i + 1)) | 0, t = p[i]; p[i] = p[j]; p[j] = t; }
      this.p = new Uint8Array(512);
      for (let i = 0; i < 512; i++) this.p[i] = p[i & 255];
    }
    n2(x, y) {
      const p = this.p, x0 = Math.floor(x), y0 = Math.floor(y), fx = x - x0, fy = y - y0;
      const X = x0 & 255, Y = y0 & 255, a = p[X] + Y, b = p[X + 1] + Y;
      const u = fx * fx * fx * (fx * (fx * 6 - 15) + 10), v = fy * fy * fy * (fy * (fy * 6 - 15) + 10);
      let g = (p[a] & 7) << 1; const n00 = G2[g] * fx + G2[g + 1] * fy;
      g = (p[b] & 7) << 1; const n10 = G2[g] * (fx - 1) + G2[g + 1] * fy;
      g = (p[a + 1] & 7) << 1; const n01 = G2[g] * fx + G2[g + 1] * (fy - 1);
      g = (p[b + 1] & 7) << 1; const n11 = G2[g] * (fx - 1) + G2[g + 1] * (fy - 1);
      const nx0 = n00 + u * (n10 - n00), nx1 = n01 + u * (n11 - n01);
      return (nx0 + v * (nx1 - nx0)) * 1.5;
    }
    n3(x, y, z) {
      const p = this.p, x0 = Math.floor(x), y0 = Math.floor(y), z0 = Math.floor(z);
      const fx = x - x0, fy = y - y0, fz = z - z0, X = x0 & 255, Y = y0 & 255, Z = z0 & 255;
      const u = fx * fx * fx * (fx * (fx * 6 - 15) + 10), v = fy * fy * fy * (fy * (fy * 6 - 15) + 10), w = fz * fz * fz * (fz * (fz * 6 - 15) + 10);
      const A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z, D = p[X + 1] + Y, DA = p[D] + Z, DB = p[D + 1] + Z;
      const a = g3(p[AA], fx, fy, fz), b = g3(p[DA], fx - 1, fy, fz), c = g3(p[AB], fx, fy - 1, fz), d = g3(p[DB], fx - 1, fy - 1, fz);
      const e = g3(p[AA + 1], fx, fy, fz - 1), f = g3(p[DA + 1], fx - 1, fy, fz - 1), g = g3(p[AB + 1], fx, fy - 1, fz - 1), h = g3(p[DB + 1], fx - 1, fy - 1, fz - 1);
      const k0 = a + u * (b - a), k1 = c + u * (d - c), k2 = e + u * (f - e), k3 = g + u * (h - g);
      const m0 = k0 + v * (k1 - k0), m1 = k2 + v * (k3 - k2);
      return m0 + w * (m1 - m0);
    }
    fbm2(x, y, oct) {
      let s = 0, a = 1, t = 0;
      for (let i = 0; i < oct; i++) { s += a * this.n2(x, y); t += a; a *= .5; x = x * 2.03 + 17.1; y = y * 2.03 - 9.7; }
      return s / t;
    }
    ridge2(x, y, oct) {
      let s = 0, a = 1, t = 0, prev = 1;
      for (let i = 0; i < oct; i++) {
        let n = 1 - Math.abs(this.n2(x, y)); n *= n;
        s += a * n * prev; t += a; prev = n; a *= .5; x = x * 2.07 + 31.3; y = y * 2.07 + 12.9;
      }
      return s / t;
    }
  };
  function g3(h, x, y, z) {
    switch (h & 15) {
      case 0: case 12: return x + y; case 1: case 14: return -x + y; case 2: return x - y; case 3: return -x - y;
      case 4: return x + z; case 5: return -x + z; case 6: return x - z; case 7: return -x - z;
      case 8: return y + z; case 9: case 13: return -y + z; case 10: return y - z; default: return -y - z;
    }
  }
}
