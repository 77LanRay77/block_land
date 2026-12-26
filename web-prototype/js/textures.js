/* 方嶼 — 程序化貼圖
 * 每張 128×128，全部以程式即時繪製：先用可無縫拼接的雜訊鋪出膠彩般的色塊，再疊上筆觸。
 * mask 畫布：R = 染色權重（草、葉隨環境變色），G = 自發光。 */
const Textures = (() => {
  const S = 128;
  const hex = h => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
  const css = (c, a = 1) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${a})`;
  const mix = (a, b, t) => { a = typeof a === 'string' ? hex(a) : a; b = typeof b === 'string' ? hex(b) : b; return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t]; };

  class Pen {
    constructor(name) {
      this.name = name; this.r = Core.rng(Core.seedFrom(name) ^ 0x5eed);
      this.cv = document.createElement('canvas'); this.cv.width = this.cv.height = S; this.c = this.cv.getContext('2d', { willReadFrequently: true });
      this.cut = false; this.mask = null;
    }
    get m() { if (!this.mask) { this.mask = document.createElement('canvas'); this.mask.width = this.mask.height = S; this.mc = this.mask.getContext('2d', { willReadFrequently: true }); this.mc.fillStyle = '#000'; this.mc.fillRect(0, 0, S, S); } return this.mc; }
    rr(a, b) { return a + (b - a) * this.r(); }
    pick(a) { return a[this.r() * a.length | 0]; }
    /* 可無縫拼接的 value noise fbm，回傳 0..1 */
    noise(px, py, oct = 3) {
      const layers = []; let a = 1, t = 0;
      for (let o = 0; o < oct; o++) { const X = px << o, Y = py << o, g = new Float32Array(X * Y); for (let i = 0; i < g.length; i++) g[i] = this.r(); layers.push([X, Y, g, a]); t += a; a *= .5; }
      return (x, y) => {
        let s = 0;
        for (const [X, Y, g, w] of layers) {
          const fx = x / S * X, fy = y / S * Y, x0 = Math.floor(fx), y0 = Math.floor(fy); let u = fx - x0, v = fy - y0; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
          const i0 = ((x0 % X) + X) % X, i1 = (i0 + 1) % X, j0 = (((y0 % Y) + Y) % Y) * X, j1 = ((((y0 + 1) % Y) + Y) % Y) * X;
          s += w * ((g[j0 + i0] * (1 - u) + g[j0 + i1] * u) * (1 - v) + (g[j1 + i0] * (1 - u) + g[j1 + i1] * u) * v);
        }
        return s / t;
      };
    }
    /* 以雜訊鋪出分層色塊 */
    base(ramp, px = 4, py = 4, oct = 3, o = {}) {
      const n = o.fn || this.noise(px, py, oct), R = ramp.map(hex), K = R.length, d = this.c.getImageData(0, 0, S, S), hard = o.hard ?? .72, g = this.noise(32, 32, 1), grain = o.grain ?? 5, ct = o.contrast || 1.7;
      for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) {
        let v = (n(x, y) - .5) * ct + .5; v = Math.max(0, Math.min(.9999, v)) * (K - 1);
        const i = Math.floor(v); let f = v - i; f = Math.max(0, Math.min(1, (f - .5) / (1 - hard + .001) + .5));
        const a = R[i], b = R[Math.min(K - 1, i + 1)], q = (y * S + x) * 4, e = (g(x, y) - .5) * grain;
        d.data[q] = a[0] + (b[0] - a[0]) * f + e; d.data[q + 1] = a[1] + (b[1] - a[1]) * f + e; d.data[q + 2] = a[2] + (b[2] - a[2]) * f + e; d.data[q + 3] = 255;
      }
      this.c.putImageData(d, 0, 0); return this;
    }
    /* 讓跨越邊界的圖形在對側重複 */
    wrap(x, y, rad, fn, ctx = this.c) {
      for (const ox of [-S, 0, S]) for (const oy of [-S, 0, S]) if (x + ox + rad > 0 && x + ox - rad < S && y + oy + rad > 0 && y + oy - rad < S) { ctx.save(); ctx.translate(x + ox, y + oy); fn(ctx); ctx.restore(); }
    }
    poly(ctx, pts, col) { ctx.fillStyle = col; ctx.beginPath(); pts.forEach((p, i) => i ? ctx.lineTo(p[0], p[1]) : ctx.moveTo(p[0], p[1])); ctx.closePath(); ctx.fill(); }
    rock(x, y, r, col, sq = .75) {
      const n = 7 + (this.r() * 3 | 0), a0 = this.r() * 6.28, p = []; for (let i = 0; i < n; i++) { const a = a0 + i / n * 6.283, k = r * this.rr(.78, 1.08); p.push([Math.cos(a) * k, Math.sin(a) * k * sq]); }
      const lit = css(mix(col, '#ffffff', .22)), dk = css(mix(col, '#1a1a22', .42));
      this.wrap(x, y, r + 3, c => { this.poly(c, p.map(q => [q[0] + 1, q[1] + 2]), dk); this.poly(c, p, css(hex(col))); this.poly(c, p.map(q => [q[0] * .62 - r * .12, q[1] * .55 - r * .16]), lit); });
    }
    dash(n, cols, len, w, ang, jit, alpha = 1) {
      for (let i = 0; i < n; i++) {
        const x = this.r() * S, y = this.r() * S, l = len * this.rr(.5, 1.3), a = ang + (this.r() - .5) * jit, col = this.pick(cols), ww = w * this.rr(.6, 1.3);
        this.wrap(x, y, l, c => { c.strokeStyle = col; c.globalAlpha = alpha; c.lineWidth = ww; c.lineCap = 'round'; c.beginPath(); c.moveTo(-Math.cos(a) * l / 2, -Math.sin(a) * l / 2); c.quadraticCurveTo(this.rr(-2, 2), this.rr(-2, 2), Math.cos(a) * l / 2, Math.sin(a) * l / 2); c.stroke(); });
      }
    }
    vein(cols, n, w, amp) {
      for (let i = 0; i < n; i++) {
        let x = this.r() * S, y = this.r() * S, a = this.r() * 6.28; const col = this.pick(cols), steps = 26;
        for (let k = 0; k < steps; k++) { const nx = Math.cos(a) * 6, ny = Math.sin(a) * 6, ww = w * (1 - Math.abs(k / steps - .5) * 1.5) + .4; this.wrap(x, y, 9, c => { c.strokeStyle = col; c.lineWidth = ww; c.lineCap = 'round'; c.beginPath(); c.moveTo(0, 0); c.lineTo(nx, ny); c.stroke(); }); x = (x + nx + S) % S; y = (y + ny + S) % S; a += (this.r() - .5) * amp; }
      }
    }
    /* 由基部長出的葉片 */
    blade(x0, y0, x1, y1, w, col, bend = 0) {
      const c = this.c, mx = (x0 + x1) / 2 + bend, my = (y0 + y1) / 2, dx = x1 - x0, dy = y1 - y0, L = Math.hypot(dx, dy) || 1, nx = -dy / L * w, ny = dx / L * w;
      c.fillStyle = col; c.beginPath(); c.moveTo(x0 - nx, y0 - ny); c.quadraticCurveTo(mx - nx * .9, my - ny * .9, x1, y1); c.quadraticCurveTo(mx + nx * .9, my + ny * .9, x0 + nx, y0 + ny); c.closePath(); c.fill();
    }
    leafShape(c, L, W, col, rib) { c.fillStyle = col; c.beginPath(); c.moveTo(-L / 2, 0); c.quadraticCurveTo(0, -W, L / 2, 0); c.quadraticCurveTo(0, W, -L / 2, 0); c.fill(); if (rib) { c.strokeStyle = rib; c.lineWidth = 1; c.beginPath(); c.moveTo(-L / 2, 0); c.lineTo(L / 2, 0); c.stroke(); } }
    flower(c, n, r, w, col, core) { for (let i = 0; i < n; i++) { c.save(); c.rotate(i / n * 6.283); c.fillStyle = col; c.beginPath(); c.ellipse(r * .55, 0, r * .55, w, 0, 0, 7); c.fill(); c.restore(); } if (core) { c.fillStyle = core; c.beginPath(); c.arc(0, 0, r * .26, 0, 7); c.fill(); } }
    line(x0, y0, x1, y1, w, col) { const c = this.c; c.strokeStyle = col; c.lineWidth = w; c.lineCap = 'round'; c.beginPath(); c.moveTo(x0, y0); c.lineTo(x1, y1); c.stroke(); }
    rect(x, y, w, h, col) { this.c.fillStyle = col; this.c.fillRect(x, y, w, h); }
  }

  const P = {};
  /* ───────── 地表 ───────── */
  P.grass_top = p => {
    p.base(['#a9b48e', '#bcc79f', '#cdd8ae', '#dbe5bd'], 5, 5, 3, { grain: 8 });
    p.dash(210, ['#8f9c76', '#9fac84'], 9, 2.2, -1.2, 1.6, .8); p.dash(230, ['#e6efc9', '#f1f8d8', '#d3dfb4'], 8, 1.9, -1.3, 1.5, .85);
    p.m.fillStyle = '#f00'; p.mc.fillRect(0, 0, S, S);
  };
  P.soil = p => {
    p.base(['#5b3d2d', '#6b4835', '#79543d', '#876148'], 4, 5, 3, { grain: 9 });
    p.dash(34, ['#4b3225', '#53382a'], 13, 2.4, .1, 1.1, .7);
    for (let i = 0; i < 11; i++) p.rock(p.r() * S, p.r() * S, p.rr(2.4, 5.4), p.pick(['#a08468', '#8d7560', '#b39a7c']));
    p.dash(40, ['#9b7657', '#a98464'], 4, 1.6, 0, 3, .7);
  };
  const fringe = (p, cols, y0, amp, tintM, body) => {
    const n = p.noise(6, 1, 2), c = p.c, edge = []; for (let x = 0; x <= S; x += 2) edge.push([x, y0 + (n(x % S, 0) - .5) * amp]);
    const area = ctx => { ctx.beginPath(); ctx.moveTo(0, 0); for (const e of edge) ctx.lineTo(e[0], e[1]); ctx.lineTo(S, 0); ctx.closePath(); ctx.fill(); };
    c.fillStyle = 'rgba(40,24,18,.35)'; c.save(); c.translate(0, 5); area(c); c.restore(); c.fillStyle = body; area(c); if (tintM) { p.m.fillStyle = '#f00'; area(p.mc); }
    for (let i = 0; i < 120; i++) {
      const x = p.r() * S, yb = y0 + (n(x, 0) - .5) * amp, L = p.rr(8, 24), top = Math.max(-6, yb - p.rr(4, y0)), col = p.pick(cols), w = p.rr(1.6, 3.2), dx = p.rr(-4, 4);
      for (const ox of [-S, 0, S]) if (x + ox > -8 && x + ox < S + 8) { p.blade(x + ox, top, x + ox + dx, Math.min(yb + 8, top + L), w, col); if (tintM) { const s = p.c; p.c = p.mc; p.blade(x + ox, top, x + ox + dx, Math.min(yb + 8, top + L), w, '#f00'); p.c = s; } }
    }
  };
  P.grass_side = p => { P.soil(p); fringe(p, ['#93a07a', '#b3be97', '#ccd7ad', '#e2ebc5', '#a5b189'], 34, 26, true, '#b0bb93'); };
  P.snow_side = p => { P.soil(p); fringe(p, ['#dfe9f4', '#eef4fa', '#ffffff', '#cddcec'], 36, 24, false, '#e6eef7'); };
  P.farm_dry = p => { P.soil(p); for (let i = 0; i < 4; i++) { const y = i * 32 + 16; p.rect(0, y - 7, S, 14, 'rgba(58,36,26,.62)'); p.rect(0, y - 16, S, 4, 'rgba(170,128,92,.42)'); p.dash(0, ['#000'], 1, 1, 0, 0); } p.dash(60, ['#a47c5a', '#5b3d2d'], 9, 2, 0, .4, .6); };
  P.farm_wet = p => { P.farm_dry(p); p.rect(0, 0, S, S, 'rgba(34,20,18,.48)'); for (let i = 0; i < 4; i++) p.rect(0, i * 32 + 13, S, 3, 'rgba(130,160,180,.22)'); };
  P.stone = p => {
    p.base(['#6a727e', '#77808b', '#858e98', '#939ba4', '#a0a8af'], 3, 6, 4, { grain: 6 });
    p.dash(26, ['#5b636f', '#646c78'], 26, 2, .06, .5, .75); p.dash(22, ['#aeb6bc', '#b9c0c5'], 18, 1.7, .06, .5, .7);
    for (let i = 0; i < 5; i++) p.rock(p.r() * S, p.r() * S, p.rr(5, 10), p.pick(['#7f8893', '#8b949d', '#747d88']), .6);
  };
  P.mossrock = p => { P.stone(p); const n = p.noise(4, 4, 3), d = p.c.getImageData(0, 0, S, S); for (let i = 0; i < S * S; i++) { const v = n(i % S, i / S | 0); if (v > .52) { const c = v > .62 ? [118, 148, 78] : v > .57 ? [96, 128, 66] : [76, 104, 58], t = .92; for (let k = 0; k < 3; k++) d.data[i * 4 + k] = d.data[i * 4 + k] * (1 - t) + c[k] * t; } } p.c.putImageData(d, 0, 0); p.dash(60, ['#a3bf6c', '#5c7c42'], 4, 1.8, 0, 6, .6); };
  P.slate = p => { p.base(['#434c5a', '#4d5766', '#586272', '#64707f'], 2, 12, 3, { grain: 5 }); p.dash(48, ['#39414e', '#3f4855'], 44, 1.8, 0, .12, .8); p.dash(34, ['#77838f', '#828f9c'], 30, 1.3, 0, .12, .7); };
  P.slate_top = p => { p.base(['#4a5361', '#545e6d', '#5f6a79', '#697584'], 3, 3, 3, { grain: 5 }); p.dash(26, ['#3d4552'], 30, 1.7, .5, 1.2, .7); p.dash(20, ['#7d8996'], 20, 1.3, .5, 1.4, .6); };
  P.marble = p => { p.base(['#cfd2cf', '#dcdedb', '#e8e9e5', '#f2f2ee'], 3, 3, 3, { grain: 4 }); p.vein(['rgba(120,138,134,.5)', 'rgba(146,158,154,.45)', 'rgba(104,122,126,.4)'], 6, 3.6, .7); p.vein(['rgba(90,110,112,.55)'], 4, 1.5, .9); p.vein(['rgba(255,255,255,.8)'], 4, 2.6, .7); };
  P.basalt = p => {
    p.base(['#33363e', '#3d4049', '#474b54', '#52565f'], 8, 2, 3, { grain: 5 });
    let x = 0; const w = [22, 18, 25, 20, 24, 19]; for (const k of w) { p.rect(x, 0, 3.2, S, 'rgba(18,19,25,.85)'); p.rect(x + 3.2, 0, 3, S, 'rgba(126,132,146,.42)'); p.rect(x + k - 4, 0, 4, S, 'rgba(22,24,30,.35)'); const y = p.r() * S; p.rect(x, y, k, 2.4, 'rgba(18,19,25,.7)'); p.rect(x + 3, y + 2.4, k - 4, 1.6, 'rgba(126,132,146,.35)'); x += k; }
  };
  P.basalt_top = p => {
    p.base(['#3a3d46', '#464a53', '#51555f', '#5b606a'], 5, 5, 3, { grain: 6 }); const R = 18.5, hx = 32, hy = S / 4;
    for (let j = -1; j <= 4; j++) for (let i = -1; i <= 4; i++) { const cx = i * hx + (j & 1 ? hx / 2 : 0), cy = j * hy, pts = []; for (let k = 0; k < 6; k++) { const a = k * Math.PI / 3 + Math.PI / 6; pts.push([cx + Math.cos(a) * R, cy + Math.sin(a) * R * 1.08]); } const c = p.c; c.strokeStyle = 'rgba(17,18,24,.9)'; c.lineWidth = 3.4; c.beginPath(); pts.forEach((q, k) => k ? c.lineTo(...q) : c.moveTo(...q)); c.closePath(); c.stroke(); c.strokeStyle = 'rgba(132,138,152,.35)'; c.lineWidth = 1.5; c.beginPath(); c.moveTo(pts[3][0] + 3, pts[3][1] + 3); c.lineTo(pts[4][0], pts[4][1] + 4); c.lineTo(pts[5][0] - 3, pts[5][1] + 3); c.stroke(); }
  };
  P.coralstone = p => { p.base(['#b8a98e', '#c6b89c', '#d3c6ab', '#dfd4bb'], 4, 4, 3, { grain: 7 }); for (let i = 0; i < 42; i++) { const r = p.rr(1.6, 6), x = p.r() * S, y = p.r() * S; p.wrap(x, y, r + 3, c => { c.fillStyle = 'rgba(245,236,214,.8)'; c.beginPath(); c.arc(0, 1.4, r + 1.4, 0, 7); c.fill(); c.fillStyle = r > 3.6 ? '#8d7d64' : '#a08f74'; c.beginPath(); c.arc(0, 0, r, 0, 7); c.fill(); if (r > 3.8) { c.strokeStyle = 'rgba(214,200,172,.8)'; c.lineWidth = 1; for (let k = 0; k < 6; k++) { c.beginPath(); c.moveTo(0, 0); c.lineTo(Math.cos(k * 1.047) * r * .8, Math.sin(k * 1.047) * r * .8); c.stroke(); } } }); } };
  P.sand = p => { p.base(['#dcc490', '#e5d09f', '#ecdaad', '#f2e4bd'], 3, 5, 3, { grain: 8, contrast: 1.4 }); for (let i = 0; i < 5; i++) { const y = i * S / 5 + p.rr(4, 10), c = p.c, ph = p.r() * 6.28; for (const [o, col, w] of [[0, 'rgba(190,160,108,.5)', 3], [3, 'rgba(255,246,216,.6)', 2]]) { c.strokeStyle = col; c.lineWidth = w; c.beginPath(); for (let x = -4; x <= S + 4; x += 4) c.lineTo(x, y + o + Math.sin(x / S * 6.283 * 2 + ph) * 4); c.stroke(); } } p.dash(36, ['#c9ab74', '#fff4d4'], 2, 1.6, 0, 6, .7); };
  P.blacksand = p => { p.base(['#3a3b43', '#454750', '#50525c', '#5b5d67'], 3, 5, 3, { grain: 10, contrast: 1.4 }); p.dash(70, ['#7f828e', '#2b2c33', '#9a9caa'], 2, 1.6, 0, 6, .8); };
  P.gravel = p => { p.base(['#565250', '#625e5b'], 4, 4, 2); for (let i = 0; i < 74; i++) p.rock(p.r() * S, p.r() * S, p.rr(5, 11), p.pick(['#8b8782', '#a19a90', '#77787c', '#b3a898', '#90857a', '#6f7177'])); };
  P.clay = p => { p.base(['#9c8f86', '#a89b91', '#b4a79c', '#bfb3a8'], 2, 6, 3, { grain: 4 }); p.dash(18, ['#8d8078', '#cbbfb3'], 34, 2.4, .05, .25, .5); };
  P.snow = p => { p.base(['#d9e5f1', '#e6eef7', '#f1f6fb', '#fbfdff'], 3, 3, 3, { grain: 3, contrast: 1.5 }); p.dash(26, ['#c9d9ea', '#ffffff'], 12, 2.6, .3, 1.2, .5); };
  P.ice = p => { p.base(['#8dbfdc', '#a0cde6', '#b5dbef', '#c9e8f6'], 3, 3, 2, { grain: 3 }); p.vein(['rgba(255,255,255,.75)', 'rgba(238,250,255,.6)'], 7, 2, 1.1); p.dash(18, ['#e8f7fd'], 22, 2, -.8, .3, .6); };
  P.core = p => { p.base(['#1c1a26', '#282536', '#353047', '#453d5a'], 4, 4, 3, { grain: 5, contrast: 2 }); p.vein(['rgba(120,96,170,.5)'], 5, 2.2, 1); };

  /* ───────── 礦石 ───────── */
  const ore = (cols, o = {}) => p => {
    p.base(['#5e6672', '#6a727d', '#767e89', '#828a94'], 3, 6, 4, { grain: 6 }); p.dash(18, ['#535b66', '#98a0a8'], 22, 1.7, .06, .5, .6);
    const n = o.n || 8; for (let i = 0; i < n; i++) {
      const a = i / n * 6.283 + p.rr(-.3, .3), d = i % 2 ? p.rr(38, 50) : p.rr(8, 24), x = S / 2 + Math.cos(a) * d, y = S / 2 + Math.sin(a) * d, r = p.rr(8, 14) * (o.s || 1), rot = p.r() * 6.28, k = 5 + (p.r() * 2 | 0), pts = []; for (let j = 0; j < k; j++) { const b = rot + j / k * 6.283, q = r * p.rr(.75, 1.1); pts.push([Math.cos(b) * q, Math.sin(b) * q * .85]); }
      p.wrap(x, y, r + 3, c => { p.poly(c, pts.map(q => [q[0] * 1.18, q[1] * 1.18 + 1.6]), 'rgba(34,38,48,.75)'); p.poly(c, pts, cols[0]); p.poly(c, [pts[0], pts[1], pts[2], [0, 0]], cols[1]); p.poly(c, [pts[1], pts[2], [0, 0]], cols[2]); p.poly(c, [[pts[1][0] * .5, pts[1][1] * .5], [pts[2][0] * .7, pts[2][1] * .7], [1, 1]], cols[3]); });
      if (o.glow) p.wrap(x, y, r + 3, c => p.poly(c, pts, '#0f0'), p.m);
    }
  };
  P.coal_ore = ore(['#22222a', '#33333d', '#454550', '#6c6c7a'], { s: 1.1 });
  P.copper_ore = ore(['#a4552f', '#c9713f', '#e39257', '#7fc4a4']);
  P.iron_ore = ore(['#8d6a5a', '#b28d77', '#d2b29b', '#efd9c6']);
  P.sulfur_ore = ore(['#b39a1e', '#d8bf2f', '#f0dc55', '#fff5a0']);
  P.jade_ore = ore(['#1f7a58', '#36a378', '#66c99c', '#c4f2da'], { s: .95 });
  P.dawn_ore = ore(['#e2734f', '#ff9d62', '#ffc987', '#fff1c9'], { s: .9, glow: true });

  /* ───────── 樹皮、年輪、葉 ───────── */
  const rings = (light, mid, dark, bark) => p => {
    p.rect(0, 0, S, S, bark); const c = p.c; c.save(); c.beginPath(); c.roundRect(8, 8, S - 16, S - 16, 30); c.clip(); p.rect(0, 0, S, S, mid);
    for (let r = 62; r > 3; r -= 5.4) { c.beginPath(); for (let a = 0; a <= 6.3; a += .22) { const k = r + Math.sin(a * 3 + r) * 1.3 + Math.sin(a * 5) * .9; c.lineTo(64 + Math.cos(a) * k * 1.02, 64 + Math.sin(a) * k); } c.closePath(); c.fillStyle = ((r / 5.4) | 0) & 1 ? light : mid; c.fill(); c.strokeStyle = dark; c.globalAlpha = .5; c.lineWidth = 1.5; c.stroke(); c.globalAlpha = 1; }
    c.fillStyle = dark; c.beginPath(); c.arc(64, 64, 3, 0, 7); c.fill(); for (let i = 0; i < 5; i++) { const a = p.r() * 6.28; p.line(64 + Math.cos(a) * 8, 64 + Math.sin(a) * 8, 64 + Math.cos(a) * p.rr(26, 50), 64 + Math.sin(a) * p.rr(26, 50), 1.6, dark); } c.restore();
  };
  P.cypress_rings = rings('#e3b98d', '#d4a274', '#a66c48', '#6b3a28'); P.camphor_rings = rings('#e6cf9f', '#d8bb86', '#a98455', '#6e5a43');
  P.cherry_rings = rings('#eec0a6', '#dfa68b', '#a9624f', '#6a3d40'); P.palm_rings = rings('#e8d8ae', '#dcc794', '#b1935e', '#8d7552');
  P.cypress_bark = p => { p.base(['#5d2f22', '#74402d', '#8a5039', '#9d6248'], 14, 2, 3, { grain: 6, contrast: 2 }); p.dash(42, ['#4a231a', '#532a1f'], 58, 2.6, 1.571, .08, .85); p.dash(36, ['#b67857', '#c48766'], 40, 1.8, 1.571, .08, .75); };
  P.camphor_bark = p => { p.base(['#57483a', '#685746', '#796753', '#8a7761'], 9, 3, 3, { grain: 7, contrast: 1.8 }); for (let i = 0; i < 26; i++) { const x = p.r() * S, y = p.r() * S; p.wrap(x, y, 30, c => { c.strokeStyle = '#40342a'; c.lineWidth = 3; c.lineCap = 'round'; c.beginPath(); c.moveTo(0, -20); c.lineTo(p.rr(4, 8), -4); c.lineTo(p.rr(-4, 1), 10); c.lineTo(5, 24); c.stroke(); }); } p.dash(34, ['#a08c74', '#94806a'], 18, 2, 1.571, .4, .7); };
  P.cherry_bark = p => { p.base(['#5a3236', '#6b3e42', '#7c4b4e', '#8b595b'], 3, 6, 3, { grain: 5 }); p.dash(26, ['#b08a80', '#c29c8f'], 20, 3, 0, .06, .75); p.dash(26, ['#45242a'], 26, 2, 0, .08, .8); };
  P.palm_bark = p => { p.base(['#8f7a59', '#a08a67', '#b09b76', '#bfab86'], 6, 4, 3, { grain: 6 }); for (let i = 0; i < 6; i++) { const y = i * S / 6 + 6, c = p.c; c.strokeStyle = 'rgba(88,70,46,.8)'; c.lineWidth = 3.4; c.beginPath(); for (let x = 0; x <= S; x += 8) c.lineTo(x, y + Math.sin(x / S * 12.566) * 2.6); c.stroke(); c.strokeStyle = 'rgba(224,206,166,.65)'; c.lineWidth = 2; c.beginPath(); for (let x = 0; x <= S; x += 8) c.lineTo(x, y + 3.4 + Math.sin(x / S * 12.566) * 2.6); c.stroke(); } };

  const LEAF = {
    cypress: { cols: ['#173c30', '#1f4d3a', '#2a6147', '#397655', '#4f8c64', '#6da278'], draw: (p, c, col) => { c.strokeStyle = col; c.lineCap = 'round'; c.lineWidth = 3; c.beginPath(); c.moveTo(-11, 0); c.lineTo(11, 0); c.stroke(); c.lineWidth = 2.6; for (let k = -8; k < 10; k += 4.5) { const l = 6.5 - Math.abs(k) * .3; c.beginPath(); c.moveTo(k, 0); c.lineTo(k + 4, -l); c.moveTo(k, 0); c.lineTo(k + 4, l); c.stroke(); } }, r: 13, n: 190 },
    camphor: { cols: ['#7a8a66', '#93a47c', '#acbd92', '#c3d3a7', '#d8e6ba', '#eaf5cd'], draw: (p, c, col) => p.leafShape(c, 21, 8, col, 'rgba(70,88,52,.45)'), r: 13, n: 190 },
    cherry: { cols: ['#b9587f', '#d0769a', '#e294b1', '#f0b0c6', '#f9cbd9', '#ffe3ea'], draw: (p, c, col) => p.flower(c, 5, 9.5, 4.1, col, p.r() < .6 ? '#b8406c' : '#f4d06f'), r: 11, n: 210 },
    palm: { cols: ['#3f6a2c', '#4f7f35', '#639540', '#7aaa4d', '#94bd60', '#b2cf7c'], draw: (p, c, col) => p.leafShape(c, 40, 5, col, 'rgba(48,78,30,.4)'), r: 22, n: 130 }
  };
  for (const k in LEAF) {
    const L = LEAF[k];
    P[k + '_leaves'] = p => { p.cut = true; for (let i = 0; i < L.n; i++) { const t = i / L.n, col = L.cols[Math.min(5, Math.max(0, Math.floor(t * 5 + p.rr(-.6, 1))))], a = p.r() * 6.28; p.wrap(p.r() * S, p.r() * S, L.r, c => { c.rotate(a); L.draw(p, c, col); }); } };
    P[k + '_fluff'] = p => { p.cut = true; for (let i = 0; i < L.n * .62; i++) { const t = i / (L.n * .62), col = L.cols[Math.min(5, Math.max(1, Math.floor(t * 5 + p.rr(-.4, 1))))], a = p.r() * 6.28, d = Math.sqrt(p.r()) * (52 - L.r * .4), b = p.r() * 6.28; p.c.save(); p.c.translate(64 + Math.cos(b) * d, 64 + Math.sin(b) * d); p.c.rotate(k === 'palm' ? b : a); L.draw(p, p.c, col); p.c.restore(); } };
  }

  /* ───────── 花草 ───────── */
  const G = ['#3f6f35', '#52883f', '#6ba04c', '#88b65e'];
  const grassy = (n, h0, h1, cols, w = 3.4, spread = 34) => p => { p.cut = true; for (let i = 0; i < n; i++) { const x = 64 + p.rr(-spread, spread) * .75, h = p.rr(h0, h1), dx = (x - 64) * .5 + p.rr(-14, 14); p.blade(x, S + 2, x + dx, S - h, w * p.rr(.75, 1.2), cols[Math.min(cols.length - 1, Math.floor(i / n * cols.length))], dx * -.25); } };
  P.tallgrass = grassy(24, 46, 108, ['#8d9b74', '#a8b68b', '#c1cfa1', '#dce8bb', '#eef7d1']);
  P.tuft = grassy(20, 40, 118, ['#93a17a', '#abb98e', '#c5d2a5', '#dfeabf', '#eff8d4'], 4.4, 50);
  P.fern = p => { p.cut = true; for (let i = 0; i < 7; i++) { const a = -1.571 + (i - 3) * .36 + p.rr(-.08, .08), L = p.rr(74, 100), col = p.pick(['#9db183', '#b6c99a', '#cfe0b2']), c = p.c; let x = 64, y = S; for (let k = 0; k < 16; k++) { const t = k / 16, b = a + (i - 3) * .05 * k * .5, nx = x + Math.cos(b) * L / 16, ny = y + Math.sin(b) * L / 16; p.line(x, y, nx, ny, 2.2, '#8a9a6c'); const w = 15 * Math.sin((t * .86 + .14) * 3.1416); for (const s of [-1, 1]) p.blade(nx, ny, nx + Math.cos(b + s * 1.15) * w, ny + Math.sin(b + s * 1.15) * w, 2.5, col); x = nx; y = ny; } } };
  P.silvergrass = p => { p.cut = true; grassy(20, 40, 92, ['#8c8a45', '#a5a055', '#bdb56a', '#d2ca83'], 2.8, 30)(p); for (let i = 0; i < 6; i++) { const x = 64 + (i - 2.5) * 9, tx = x + (i - 2.5) * 7 + p.rr(-3, 3), ty = p.rr(26, 48), c = p.c; c.strokeStyle = '#b5a86a'; c.lineWidth = 2; c.beginPath(); c.moveTo(x, S); c.quadraticCurveTo(x, 80, tx, ty); c.stroke(); for (let k = 0; k < 22; k++) { const t = k / 22, a = -1.571 + p.rr(-.7, .7) + (tx - 64) * .008; p.blade(tx - (tx - x) * t * .3, ty + t * 24, tx - (tx - x) * t * .3 + Math.cos(a) * 15, ty + t * 24 + Math.sin(a) * 15, 1.5, p.pick(['#f2e7d6', '#e6d5c2', '#d6bfae', '#fbf4e8'])); } } };
  const stemLeaves = (p, n, h, cols = G) => { for (let i = 0; i < n; i++) { const s = i & 1 ? 1 : -1; p.blade(64, S, 64 + s * p.rr(18, 40), S - p.rr(h * .5, h), 4.4, p.pick(cols), s * 6); } };
  P.lily = p => { p.cut = true; stemLeaves(p, 8, 62); for (const [x, y, r] of [[46, 34, -.5], [82, 26, .5], [66, 52, .1]]) { p.line(64, S, x, y + 14, 3, '#5f8f45'); const c = p.c; c.save(); c.translate(x, y); c.rotate(r); for (let k = 0; k < 5; k++) { c.save(); c.rotate((k - 2) * .5 - 1.571); p.leafShape((c.translate(13, 0), c), 32, 9, k & 1 ? '#fdfcf6' : '#ebe9df', 'rgba(170,180,140,.6)'); c.restore(); } for (let k = -1; k < 2; k++) { c.strokeStyle = '#e2a93a'; c.lineWidth = 2; c.beginPath(); c.moveTo(0, 2); c.lineTo(k * 5, -17); c.stroke(); } c.restore(); } };
  P.daylily = p => { p.cut = true; stemLeaves(p, 12, 66); for (const [x, y, r] of [[38, 32, -.4], [70, 20, 0], [92, 40, .5]]) { p.line(64, S, x, y, 3, '#6c9447'); const c = p.c; c.save(); c.translate(x, y); c.rotate(r); p.flower(c, 6, 17, 5.4, '#f08a24'); c.rotate(.5); p.flower(c, 6, 11, 3.4, '#ffc04d', '#c4501c'); c.restore(); } };
  const bush = (leafC, fn) => p => { p.cut = true; for (let i = 0; i < 46; i++) { const a = p.r() * 6.28, d = Math.sqrt(p.r()) * 40; p.c.save(); p.c.translate(64 + Math.cos(a) * d, 82 + Math.sin(a) * d * .86); p.c.rotate(p.r() * 6.28); p.leafShape(p.c, 24, 8, p.pick(leafC), 'rgba(30,50,26,.4)'); p.c.restore(); } p.rect(60, 104, 7, 24, '#6b5138'); fn(p); };
  P.azalea = bush(['#2f5a33', '#3f6f3c', '#548648'], p => { for (let i = 0; i < 13; i++) { const a = i * 2.4, d = 8 + i * 2.7; p.c.save(); p.c.translate(64 + Math.cos(a) * d, 72 + Math.sin(a) * d * .8); p.c.rotate(p.r() * 6); p.flower(p.c, 5, 12, 5.2, p.pick(['#e0478d', '#ee6aa6', '#c93a7c', '#f79ac2']), '#8f1f55'); p.c.restore(); } });
  P.hydrangea = bush(['#2f6238', '#417844', '#5a9152'], p => { for (const [x, y, r, cs] of [[42, 58, 20, ['#6d8fe0', '#8fadf0', '#5674c9']], [84, 50, 22, ['#8a7fdc', '#aaa0ef', '#6f63c4']], [64, 86, 19, ['#79a6ea', '#a5c8f7', '#5d86d2']]]) { p.c.fillStyle = cs[2]; p.c.beginPath(); p.c.arc(x, y, r * .9, 0, 7); p.c.fill(); for (let i = 0; i < 26; i++) { const a = i * 2.4, d = Math.sqrt(i / 26) * r; p.c.save(); p.c.translate(x + Math.cos(a) * d, y + Math.sin(a) * d); p.c.rotate(i); p.flower(p.c, 4, 6.4, 3, p.pick(cs), '#f2f0ff'); p.c.restore(); } } });
  const shroom = (cap, spot, stem, list) => p => { p.cut = true; const c = p.c; for (const [x, h, r] of list) { c.fillStyle = stem; c.beginPath(); c.moveTo(x - r * .22, S); c.quadraticCurveTo(x - r * .1, S - h * .5, x - r * .16, S - h); c.lineTo(x + r * .16, S - h); c.quadraticCurveTo(x + r * .14, S - h * .5, x + r * .24, S); c.fill(); c.fillStyle = cap[0]; c.beginPath(); c.ellipse(x, S - h, r, r * .8, 0, 3.1416, 0); c.quadraticCurveTo(x, S - h + r * .34, x - r, S - h); c.fill(); c.fillStyle = cap[1]; c.beginPath(); c.ellipse(x - r * .14, S - h - r * .2, r * .66, r * .46, -.2, 3.1416, 0); c.fill(); c.fillStyle = spot; for (let i = 0; i < 4; i++) { c.beginPath(); c.arc(x + (i - 1.5) * r * .4, S - h - r * (.34 + (i % 2) * .2), r * .1, 0, 7); c.fill(); } } };
  P.mushroom = shroom(['#a8653c', '#c98a58'], '#f1dfc2', '#e6d6bb', [[44, 44, 22], [82, 62, 28], [104, 30, 15]]);
  P.glowcap = shroom(['#1fae9b', '#6ff0cf'], '#e6fff5', '#bff5e4', [[36, 40, 18], [66, 74, 25], [94, 50, 20], [112, 26, 11]]);
  P.crystal = p => { p.cut = true; const c = p.c; for (const [x, w, h, lean] of [[40, 15, 62, -20], [88, 16, 70, 22], [64, 20, 108, 2], [26, 10, 34, -16], [106, 11, 40, 18]]) { const tx = x + lean, ty = S - h, g = c.createLinearGradient(0, S, 0, ty); g.addColorStop(0, '#f0637a'); g.addColorStop(.5, '#ff9f68'); g.addColorStop(1, '#ffe9b0'); p.poly(c, [[x - w, S], [tx - w * .8, ty + w], [tx, ty], [tx + w * .8, ty + w], [x + w, S]], g); p.poly(c, [[x - w, S], [tx - w * .8, ty + w], [tx, ty], [tx - w * .1, ty + w * 1.3], [x - w * .1, S]], 'rgba(255,246,214,.5)'); p.poly(c, [[x + w * .5, S], [tx + w * .4, ty + w * 1.2], [tx + w * .8, ty + w], [x + w, S]], 'rgba(190,52,92,.35)'); } };
  P.wild_yam = p => { p.cut = true; const c = p.c; for (let i = 0; i < 22; i++) { const a = p.r() * 6.28, d = Math.sqrt(p.r()) * 44; c.save(); c.translate(64 + Math.cos(a) * d, 94 + Math.sin(a) * d * .55); c.rotate(p.rr(-.8, .8)); c.fillStyle = p.pick(['#4c7a3e', '#639350', '#7eab62']); c.beginPath(); c.moveTo(0, 12); c.bezierCurveTo(-18, 0, -10, -14, 0, -6); c.bezierCurveTo(10, -14, 18, 0, 0, 12); c.fill(); c.strokeStyle = 'rgba(120,48,84,.6)'; c.lineWidth = 1.4; c.beginPath(); c.moveTo(0, 11); c.lineTo(0, -4); c.stroke(); c.restore(); } for (const [x, y] of [[44, 74], [82, 68]]) { c.save(); c.translate(x, y); p.flower(c, 5, 12, 6.4, '#d9a4d8', '#8d3f8a'); c.restore(); } };
  const sapling = (cols, n, trunk) => p => { p.cut = true; p.line(64, S, 64, 46, 5, trunk); for (let i = 0; i < n; i++) { const a = p.r() * 6.28, d = Math.sqrt(p.r()) * 34; p.c.save(); p.c.translate(64 + Math.cos(a) * d, 50 + Math.sin(a) * d); p.c.rotate(p.r() * 6.28); p.leafShape(p.c, 20, 8, p.pick(cols), 'rgba(20,40,20,.35)'); p.c.restore(); } };
  P.cypress_sapling = p => { p.cut = true; p.line(64, S, 64, 14, 5, '#7a4531'); for (let k = 0; k < 9; k++) { const y = 20 + k * 10, w = 8 + k * 4.2; for (const s of [-1, 1]) p.blade(64, y, 64 + s * w, y + 12, 5, p.pick(['#23533e', '#357050', '#4c8a63'])); } };
  P.camphor_sapling = sapling(['#4b7a34', '#639447', '#82b05c'], 34, '#75614a'); P.cherry_sapling = sapling(['#e794b2', '#f4b7ca', '#fdd9e3', '#cf6f95'], 34, '#6b3e42');
  P.petals = p => { p.cut = true; for (let i = 0; i < 74; i++) { const c = p.pick(['#f7c3d3', '#ffdfe8', '#ec9db8', '#fdd0dd']), a = p.r() * 6.28; p.wrap(p.r() * S, p.r() * S, 8, x => { x.rotate(a); p.leafShape(x, 11, 4.6, c); }); } };
  P.tea_leaves = p => { p.cut = true; p.rect(0, 0, S, S, '#23482a'); for (let i = 0; i < 190; i++) { const t = i / 190, a = p.r() * 6.28; p.wrap(p.r() * S, p.r() * S, 11, c => { c.rotate(a); p.leafShape(c, 17, 6.4, ['#2c5a31', '#39703a', '#4a8545', '#639c51', '#8dbb62'][Math.min(4, t * 5 + p.rr(-.4, .4) | 0)], 'rgba(20,44,22,.4)'); }); } };
  P.tea_sprig = p => { p.cut = true; for (let i = 0; i < 26; i++) { const x = p.rr(12, 116), y = p.rr(16, 40); for (const s of [-1, 0, 1]) p.blade(x, y + 12, x + s * 8, y - (s ? 2 : 10), 3.2, p.pick(['#a8cf6a', '#8fbd58', '#c5e286'])); } };
  for (let i = 0; i < 4; i++) {
    P['yam_' + i] = p => { p.cut = true; const n = 5 + i * 7, h = 22 + i * 14, c = p.c; for (let k = 0; k < n; k++) { const x = p.rr(14, 114), y = S - p.rr(4, h); p.line(x, S, x, y, 2, '#8a5a78'); c.save(); c.translate(x, y); c.rotate(p.rr(-.7, .7)); const s = .7 + i * .18; c.scale(s, s); c.fillStyle = p.pick(['#4f7f3e', '#679850', '#86b265']); c.beginPath(); c.moveTo(0, 12); c.bezierCurveTo(-18, 0, -10, -14, 0, -6); c.bezierCurveTo(10, -14, 18, 0, 0, 12); c.fill(); c.restore(); } if (i === 3) for (const x of [34, 66, 98]) { c.fillStyle = '#b4506a'; c.beginPath(); c.ellipse(x, 120, 12, 9, .2, 0, 7); c.fill(); c.fillStyle = '#cf7286'; c.beginPath(); c.ellipse(x - 3, 117, 6, 3, .2, 0, 7); c.fill(); } };
    P['rice_' + i] = p => { p.cut = true; const cols = i === 3 ? ['#b99a3a', '#d2b34d', '#e6cc6a'] : ['#5c9440', '#78ac4f', '#9ac566']; for (let k = 0; k < 14 + i * 5; k++) { const x = p.rr(8, 120), h = (26 + i * 25) * p.rr(.75, 1.1); p.blade(x, S + 2, x + p.rr(-10, 10), S - h, 2.8, p.pick(cols)); } if (i > 1) for (let k = 0; k < 8; k++) { const x = 14 + k * 14, y = S - 62 - i * 10 + p.rr(-6, 6), c = p.c; c.strokeStyle = i === 3 ? '#d9bd5a' : '#a6c86e'; c.lineWidth = 2; c.beginPath(); c.moveTo(x, S); c.quadraticCurveTo(x, y, x + 12, y + 8); c.stroke(); for (let q = 0; q < 6; q++) { c.fillStyle = i === 3 ? p.pick(['#f1d878', '#e3bf50']) : '#c3dc8a'; c.beginPath(); c.ellipse(x + 4 + q * 1.9, y + 2 + q * 3.2, 2.4, 3.8, .5, 0, 7); c.fill(); } } };
  }
  P.bamboo_stalk = p => { const c = p.c, g = c.createLinearGradient(0, 0, S, 0); g.addColorStop(0, '#5f8b35'); g.addColorStop(.35, '#a8c75f'); g.addColorStop(.55, '#bcd674'); g.addColorStop(1, '#557e30'); c.fillStyle = g; c.fillRect(0, 0, S, S); p.dash(40, ['rgba(80,116,44,.5)', 'rgba(222,238,160,.45)'], 40, 1.6, 1.571, .04, .8); for (const y of [10, 74]) { p.rect(0, y, S, 5, '#47692a'); p.rect(0, y + 5, S, 4, '#dbe6a4'); p.rect(0, y - 3, S, 3, 'rgba(240,244,214,.55)'); } };
  P.bamboo_leaf = p => { p.cut = true; for (let i = 0; i < 40; i++) { const a = p.rr(-.4, 3.5), x = 64 + p.rr(-34, 34), y = 60 + p.rr(-46, 40); p.blade(x, y, x + Math.cos(a) * p.rr(20, 36), y + Math.abs(Math.sin(a)) * p.rr(10, 30), 3.6, p.pick(['#5c9140', '#78ac4e', '#97c462', '#4a7a35'])); } };
  P.seagrass = p => { p.cut = true; for (let i = 0; i < 13; i++) { const x = 20 + i * 7.4, h = p.rr(56, 120), col = p.pick(['#2f7f5c', '#46996d', '#6ab582']), c = p.c; c.strokeStyle = col; c.lineWidth = p.rr(4, 7); c.lineCap = 'round'; c.beginPath(); c.moveTo(x, S); c.bezierCurveTo(x + 9, S - h * .4, x - 11, S - h * .7, x + 5, S - h); c.stroke(); } };
  const coral = (cols) => p => { p.cut = true; const go = (x, y, a, l, w, d) => { const nx = x + Math.cos(a) * l, ny = y + Math.sin(a) * l; p.line(x, y, nx, ny, w, cols[d % 3]); p.line(x - 1, y, nx - 1, ny, w * .3, cols[3]); if (d < 4) { go(nx, ny, a - p.rr(.25, .6), l * p.rr(.7, .9), w * .76, d + 1); go(nx, ny, a + p.rr(.25, .6), l * p.rr(.7, .9), w * .76, d + 1); } else { p.c.fillStyle = cols[3]; p.c.beginPath(); p.c.arc(nx, ny, w * .7, 0, 7); p.c.fill(); } }; go(64, S, -1.571, 30, 12, 0); go(44, S, -1.9, 20, 8, 1); go(86, S, -1.2, 20, 8, 1); };
  P.coral_red = coral(['#c2334a', '#d9485a', '#e8646f', '#ffa9a6']); P.coral_gold = coral(['#d4862a', '#e9a03c', '#f6ba58', '#ffe2a0']); P.coral_blue = coral(['#2f62c8', '#477fe0', '#69a2f2', '#b9e0ff']);
  P.water = p => { p.base(['#1f7f98', '#2a92a8', '#3aa6b6'], 3, 3, 2); }; P.spring = p => { p.base(['#7fcfc4', '#97ddd0', '#b4ebdd'], 3, 3, 2); };
  P.lava = p => { p.base(['#5a1410', '#a82a12', '#e2541a', '#ff8d2a', '#ffc956'], 3, 3, 4, { grain: 4, contrast: 2.2 }); p.m.fillStyle = '#0f0'; p.mc.fillRect(0, 0, S, S); };

  /* ───────── 建材 ───────── */
  const planks = (cols, dark, lite) => p => { p.base(cols, 2, 10, 3, { grain: 5, contrast: 1.6 }); for (let i = 0; i < 4; i++) { const y = i * 32, off = [18, 78, 44, 104][i]; p.dash(0, [dark], 1, 1, 0, 0); for (let k = 0; k < 7; k++) { const yy = y + p.rr(6, 28), c = p.c; c.strokeStyle = p.r() < .5 ? dark : lite; c.globalAlpha = .34; c.lineWidth = p.rr(1, 2); c.beginPath(); c.moveTo(0, yy); c.bezierCurveTo(40, yy + p.rr(-3, 3), 88, yy + p.rr(-3, 3), S, yy); c.stroke(); c.globalAlpha = 1; } p.rect(0, y, S, 3, dark); p.rect(0, y + 3, S, 2.4, lite); p.rect(off, y, 2.6, 32, dark); p.rect(off + 2.6, y + 4, 1.8, 28, lite); for (const nx of [off - 7, off + 9]) for (const ny of [9, 25]) { p.c.fillStyle = dark; p.c.beginPath(); p.c.arc(nx, y + ny, 1.9, 0, 7); p.c.fill(); } } };
  P.cypress_planks = planks(['#bb7f55', '#c98e62', '#d59c70'], '#7d482f', '#ecbb90'); P.camphor_planks = planks(['#b8955d', '#c7a56c', '#d4b47d'], '#7a5c36', '#edd6a2');
  P.cherry_planks = planks(['#c37a68', '#d08a77', '#dc9b88'], '#85453c', '#f3bfae'); P.palm_planks = planks(['#c9b17c', '#d5bf8d', '#e0cc9e'], '#8f7646', '#f5e7c0');
  P.bamboo_weave = p => { p.rect(0, 0, S, S, '#6d5a30'); const n = 8, w = S / n; for (let j = 0; j < n; j++) for (let i = 0; i < n; i++) { const h = ((i + j) >> 1) & 1, x = i * w, y = j * w, col = p.pick(['#c9b368', '#d6c27a', '#bba558']); if (h) { p.rect(x - 1, y + 1.5, w + 2, w - 3, col); p.rect(x - 1, y + 2, w + 2, 2.4, '#ece0a4'); p.rect(x - 1, y + w - 4, w + 2, 2, '#96803f'); } else { p.rect(x + 1.5, y - 1, w - 3, w + 2, col); p.rect(x + 2, y - 1, 2.4, w + 2, '#ece0a4'); p.rect(x + w - 4, y - 1, 2, w + 2, '#96803f'); } } };
  const bricks = (cols, mortar, rows, per, lite, dark, r = 3) => p => { p.rect(0, 0, S, S, mortar); const h = S / rows, w = S / per; for (let j = 0; j < rows; j++) for (let i = -1; i <= per; i++) { const x = i * w + (j & 1 ? w / 2 : 0), y = j * h, k = (((i + (j & 1 ? 0 : 0)) % per) + per) % per, col = cols[Core.hash2(k, j, p.name.length * 7) % cols.length], c = p.c; c.fillStyle = dark; c.beginPath(); c.roundRect(x + 2, y + 2.6, w - 3.4, h - 3.4, r); c.fill(); c.fillStyle = col; c.beginPath(); c.roundRect(x + 2, y + 2, w - 4, h - 5, r); c.fill(); c.fillStyle = lite; c.globalAlpha = .45; c.fillRect(x + 4, y + 3.4, w - 8, 2); c.globalAlpha = 1; } p.dash(60, [dark, lite], 6, 1.6, 0, 1, .3); };
  P.stone_bricks = bricks(['#848d97', '#8f98a1', '#79828d', '#99a1a9'], '#4d545f', 4, 2, '#c3cace', '#5f6772'); P.marble_bricks = bricks(['#e6e7e3', '#dcdedb', '#efefeb', '#d3d7d4'], '#a5aba8', 4, 2, '#ffffff', '#b9bfbc');
  P.red_bricks = bricks(['#a8452f', '#b85238', '#9b3d2b', '#c26045'], '#cbb79f', 8, 4, '#e08e70', '#7a2d20', 1.6);
  P.slate_tiles = p => { p.rect(0, 0, S, S, '#2f3743'); for (let j = 4; j >= 0; j--) for (let i = -1; i < 5; i++) { const x = i * 32 + (j & 1 ? 16 : 0), y = j * 32, k = ((i % 4) + 4) % 4, col = ['#566274', '#4b5667', '#616e80', '#525d6f'][Core.hash2(k, j % 4, 3) % 4]; p.poly(p.c, [[x, y - 34], [x + 32, y - 34], [x + 31, y - 4], [x + 24, y + 1], [x + 8, y + 1], [x + 1, y - 4]], '#262d38'); p.poly(p.c, [[x + 1, y - 35], [x + 31, y - 35], [x + 29.6, y - 6], [x + 23, y - 2], [x + 9, y - 2], [x + 2.4, y - 6]], col); p.line(x + 6, y - 30, x + 6, y - 10, 1.6, 'rgba(154,168,186,.5)'); p.line(x + 18, y - 28, x + 24, y - 12, 1.2, 'rgba(38,46,58,.5)'); } };
  P.red_tiles = p => { p.rect(0, 0, S, S, '#7c2d1e'); for (let i = 0; i < 4; i++) { const g = p.c.createLinearGradient(i * 32, 0, i * 32 + 32, 0); g.addColorStop(0, '#7f3020'); g.addColorStop(.35, '#d0704a'); g.addColorStop(.55, '#c65f3c'); g.addColorStop(1, '#74291b'); p.c.fillStyle = g; p.c.fillRect(i * 32 + 2, 0, 28, S); } for (let j = 0; j < 4; j++) for (let i = 0; i < 4; i++) { const c = p.c; c.strokeStyle = 'rgba(80,24,16,.85)'; c.lineWidth = 3; c.beginPath(); c.arc(i * 32 + 16, j * 32 + 4, 15, .15, 3); c.stroke(); c.strokeStyle = 'rgba(244,176,140,.45)'; c.lineWidth = 1.6; c.beginPath(); c.arc(i * 32 + 16, j * 32 + 7.4, 15, .4, 2.7); c.stroke(); } };
  P.glass = p => { p.cut = true; const c = p.c; c.strokeStyle = '#d9efe9'; c.lineWidth = 7; c.strokeRect(3, 3, S - 6, S - 6); c.strokeStyle = '#8fb9b4'; c.lineWidth = 2.4; c.strokeRect(7.5, 7.5, S - 15, S - 15); p.line(26, 58, 58, 26, 6, '#f2fffb'); p.line(30, 74, 48, 56, 4, '#e3f7f2'); p.line(86, 100, 100, 86, 4, '#e3f7f2'); };
  const sym = (p, fn) => { const c = p.c; for (let q = 0; q < 4; q++) { c.save(); c.translate(64, 64); c.rotate(q * Math.PI / 2); fn(c); c.restore(); } };
  P.tile_peony = p => { p.rect(0, 0, S, S, '#f0e4c9'); sym(p, c => { c.fillStyle = '#1f6b58'; c.beginPath(); c.moveTo(-64, -64); c.arc(-64, -64, 34, 0, 1.571); c.fill(); c.fillStyle = '#e8b83f'; c.beginPath(); c.moveTo(-64, -64); c.arc(-64, -64, 24, 0, 1.571); c.fill(); c.fillStyle = '#b52f3a'; c.beginPath(); c.moveTo(-64, -64); c.arc(-64, -64, 13, 0, 1.571); c.fill(); c.save(); c.rotate(.785); c.translate(0, -44); c.rotate(1.571); p.leafShape(c, 34, 13, '#2b8468', '#174f42'); c.restore(); }); const c = p.c; c.save(); c.translate(64, 64); p.flower(c, 8, 37, 12, '#a92836'); c.rotate(.39); p.flower(c, 8, 29, 9, '#d44a52'); c.rotate(.39); p.flower(c, 8, 20, 6.4, '#f08a86', '#f2c94c'); c.restore(); p.c.strokeStyle = '#1f6b58'; p.c.lineWidth = 4; p.c.strokeRect(2, 2, S - 4, S - 4); };
  P.tile_wave = p => { p.rect(0, 0, S, S, '#efe9d8'); for (let j = 4; j >= -1; j--) for (let i = -1; i <= 4; i++) { const x = i * 32 + (j & 1 ? 16 : 0), y = 128 - j * 16 - 0; for (const [r, col] of [[17, '#f3eee0'], [15.4, '#1d4f8c'], [11.6, '#f3eee0'], [9.4, '#2f7ab8'], [5.8, '#f3eee0'], [3.8, '#1d4f8c']]) { for (const oy of [0, -80]) { p.c.fillStyle = col; p.c.beginPath(); p.c.arc(x, y + oy + 16, r, 3.1416, 0); p.c.fill(); } } } p.c.strokeStyle = '#1d4f8c'; p.c.lineWidth = 3; p.c.strokeRect(1.5, 1.5, S - 3, S - 3); };
  P.tile_star = p => { p.rect(0, 0, S, S, '#23636b'); sym(p, c => { p.poly(c, [[0, 0], [-15, -26], [0, -60], [15, -26]], '#e6b34a'); p.poly(c, [[0, 0], [0, -60], [15, -26]], '#c98d2b'); c.save(); c.rotate(.785); p.poly(c, [[0, 0], [-12, -24], [0, -50], [12, -24]], '#f0e4c9'); p.poly(c, [[0, 0], [0, -50], [12, -24]], '#d8c8a4'); c.restore(); p.poly(c, [[-64, -64], [-36, -64], [-64, -36]], '#b8432f'); }); p.c.fillStyle = '#b8432f'; p.c.beginPath(); p.c.arc(64, 64, 11, 0, 7); p.c.fill(); p.c.strokeStyle = '#f0e4c9'; p.c.lineWidth = 3; p.c.strokeRect(1.5, 1.5, S - 3, S - 3); };
  P.tile_leaf = p => { p.rect(0, 0, S, S, '#f2ead2'); sym(p, c => { c.save(); c.rotate(.785); c.translate(0, -42); c.rotate(1.571); p.leafShape(c, 76, 26, '#3f8f4f', '#1f5a35'); for (let k = -3; k < 4; k++) { c.strokeStyle = '#cfe39a'; c.lineWidth = 2; c.beginPath(); c.moveTo(k * 9, 0); c.lineTo(k * 9 + 7, -9 + Math.abs(k) * 2); c.moveTo(k * 9, 0); c.lineTo(k * 9 + 7, 9 - Math.abs(k) * 2); c.stroke(); } c.restore(); c.fillStyle = '#e2a33b'; c.beginPath(); c.arc(0, -52, 8, 0, 7); c.fill(); }); p.c.fillStyle = '#c4472f'; p.c.beginPath(); p.c.arc(64, 64, 9, 0, 7); p.c.fill(); p.c.strokeStyle = '#1f5a35'; p.c.lineWidth = 3.4; p.c.strokeRect(1.7, 1.7, S - 3.4, S - 3.4); };
  const cloth = cols => p => { p.base(cols, 4, 4, 2, { grain: 3, contrast: 1.2 }); for (let i = 0; i < S; i += 4) { p.rect(i, 0, 1.4, S, 'rgba(0,0,0,.07)'); p.rect(0, i, S, 1.4, 'rgba(255,255,255,.08)'); } };
  P.white_cloth = cloth(['#ddd6c6', '#e7e1d3', '#f0ebdf']); P.red_cloth = cloth(['#a92a2c', '#bb3634', '#c94440']);
  P.indigo_cloth = p => { cloth(['#1f3d78', '#284a8b', '#31589c'])(p); for (const [x, y, r] of [[32, 32, 22], [96, 96, 22], [96, 32, 13], [32, 96, 13]]) for (let k = 0; k < 14; k++) { const a = k / 14 * 6.283; p.c.save(); p.c.translate(x, y); p.c.rotate(a); p.c.fillStyle = 'rgba(232,240,250,.86)'; p.c.beginPath(); p.c.ellipse(r * .7, 0, r * .3, 1.7, 0, 0, 7); p.c.fill(); p.c.restore(); } };
  P.copper_block = p => { p.base(['#b2633a', '#c17348', '#cf8558'], 3, 3, 3, { grain: 4 }); for (let i = 0; i < 2; i++) for (let j = 0; j < 2; j++) { const c = p.c; c.strokeStyle = '#74391f'; c.lineWidth = 3; c.strokeRect(i * 64 + 2, j * 64 + 2, 60, 60); c.strokeStyle = 'rgba(255,206,160,.7)'; c.lineWidth = 2; c.beginPath(); c.moveTo(i * 64 + 6, j * 64 + 58); c.lineTo(i * 64 + 6, j * 64 + 6); c.lineTo(i * 64 + 58, j * 64 + 6); c.stroke(); } p.vein(['rgba(96,176,150,.5)'], 3, 3, 1.4); };
  P.jade_block = p => { p.base(['#2f8d69', '#43a47c', '#5dba91', '#7dcfa9'], 2, 3, 3, { grain: 3 }); p.vein(['rgba(214,248,230,.6)', 'rgba(26,96,70,.5)'], 6, 2.8, .8); const c = p.c; c.strokeStyle = 'rgba(18,80,58,.8)'; c.lineWidth = 4; c.strokeRect(2, 2, S - 4, S - 4); c.strokeStyle = 'rgba(222,252,236,.55)'; c.lineWidth = 2; c.strokeRect(6, 6, S - 12, S - 12); };

  /* ───────── 設施 ───────── */
  P.bench_top = p => { P.camphor_planks(p); p.c.strokeStyle = '#6a4c2b'; p.c.lineWidth = 6; p.c.strokeRect(3, 3, S - 6, S - 6); for (let i = 0; i < 9; i++) p.rect(14 + i * 12, 100, 1.8, i % 4 ? 8 : 14, '#5b4024'); p.c.strokeStyle = 'rgba(90,60,30,.6)'; p.c.lineWidth = 2; p.c.beginPath(); p.c.arc(50, 54, 25, 0, 7); p.c.stroke(); p.line(25, 54, 75, 54, 1.6, 'rgba(90,60,30,.6)'); };
  P.bench_side = p => { P.camphor_planks(p); p.rect(0, 0, S, 8, '#6a4c2b'); };
  P.kiln_side = p => { P.red_bricks(p); p.rect(0, 0, S, S, 'rgba(40,20,14,.2)'); const n = p.noise(4, 4, 3), d = p.c.getImageData(0, 0, S, S); for (let i = 0; i < S * S; i++) { const v = n(i % S, i / S | 0) * .8 + .2 * (1 - (i / S | 0) / S); if (v > .5) for (let k = 0; k < 3; k++) d.data[i * 4 + k] = d.data[i * 4 + k] * (1 - (v - .5) * 1.4) + [46, 36, 34][k] * (v - .5) * 1.4; } p.c.putImageData(d, 0, 0); };
  P.kiln_top = p => { p.base(['#8c5a43', '#9a674e', '#a8755a'], 4, 4, 3); p.vein(['rgba(60,34,26,.6)'], 5, 2, 1.1); };
  const kilnF = lit => p => { P.kiln_side(p); const c = p.c, arch = ctx => { ctx.beginPath(); ctx.moveTo(34, 116); ctx.lineTo(34, 78); ctx.arc(64, 78, 30, 3.1416, 0); ctx.lineTo(94, 116); ctx.closePath(); }; c.lineWidth = 9; c.strokeStyle = '#d8b594'; arch(c); c.stroke(); const g = c.createRadialGradient(64, 104, 4, 64, 96, 46); if (lit) { g.addColorStop(0, '#fff3b8'); g.addColorStop(.35, '#ffb545'); g.addColorStop(.75, '#e2551c'); g.addColorStop(1, '#7c1d0e'); } else { g.addColorStop(0, '#2b211f'); g.addColorStop(1, '#120e10'); } c.fillStyle = g; arch(c); c.fill(); if (lit) { p.m.fillStyle = '#0f0'; arch(p.mc); p.mc.fill(); } };
  P.kiln_front = kilnF(false); P.kiln_front_lit = kilnF(true);
  P.chest_side = p => { P.camphor_planks(p); p.rect(0, 0, 10, S, '#8a5a34'); p.rect(S - 10, 0, 10, S, '#8a5a34'); p.rect(0, 24, S, 8, '#5b3b21'); p.rect(0, 26, S, 2, '#d4a76c'); };
  P.chest_top = p => { P.camphor_planks(p); const c = p.c; c.strokeStyle = '#8a5a34'; c.lineWidth = 12; c.strokeRect(6, 6, S - 12, S - 12); };
  P.chest_front = p => { P.chest_side(p); p.c.save(); p.c.translate(64, 82); p.flower(p.c, 6, 20, 6, '#a34a34', '#e6b34a'); p.c.restore(); };
  P.straw_mat = p => { p.base(['#c9ba7c', '#d5c78b', '#dfd39b'], 2, 16, 2, { grain: 4 }); for (let y = 0; y < S; y += 6) p.rect(0, y, S, 1.6, 'rgba(120,104,54,.4)'); for (let x = 16; x < S; x += 32) p.rect(x, 0, 2.4, S, 'rgba(120,104,54,.5)'); p.rect(0, 0, 9, S, '#2c5a54'); p.rect(S - 9, 0, 9, S, '#2c5a54'); };
  const door = hi => p => { P.cypress_planks(p); p.c.strokeStyle = '#6b3b26'; p.c.lineWidth = 12; p.c.strokeRect(6, hi ? 6 : -10, S - 12, S + 6); if (hi) { p.rect(24, 24, 80, 74, '#f4ead0'); for (let i = 0; i < 4; i++) { p.rect(24 + i * 26, 22, 4, 78, '#6b3b26'); p.rect(22, 22 + i * 25, 84, 4, '#6b3b26'); } } else { p.rect(22, 22, 84, 80, '#b0714a'); p.c.strokeStyle = '#6b3b26'; p.c.lineWidth = 4; p.c.strokeRect(24, 24, 80, 76); p.c.save(); p.c.translate(64, 62); p.flower(p.c, 4, 25, 9, '#8a4b30', '#d99a62'); p.c.restore(); } };
  P.door_lo = door(false); P.door_hi = door(true);
  P.lantern = p => { const c = p.c, g = c.createLinearGradient(0, 0, 0, S); g.addColorStop(0, '#c3261f'); g.addColorStop(.5, '#ff6a3a'); g.addColorStop(1, '#c3261f'); c.fillStyle = g; c.fillRect(0, 0, S, S); for (let x = 6; x < S; x += 14) { p.rect(x, 0, 2.2, S, 'rgba(120,14,14,.55)'); p.rect(x + 3, 0, 2, S, 'rgba(255,196,130,.35)'); } p.rect(0, 16, S, 7, '#f3c14f'); p.rect(0, S - 26, S, 7, '#f3c14f'); };
  P.dawn_glow = p => { p.base(['#ff8f5e', '#ffb072', '#ffd08f', '#fff0c4'], 3, 3, 3, { grain: 3, contrast: 1.8 }); p.vein(['rgba(255,255,240,.8)'], 6, 2.4, 1); };
  P.dawn_dim = p => { p.base(['#6b6370', '#7b727e', '#8c838d', '#9f969d'], 3, 3, 3, { grain: 3, contrast: 1.8 }); p.vein(['rgba(200,190,196,.5)'], 6, 2, 1); };
  P.cracker = p => { cloth(['#b0201f', '#c42a26', '#d53a30'])(p); for (const y of [8, 104]) { p.rect(0, y, S, 14, '#e9b949'); p.rect(0, y + 3, S, 2, '#fff0b0'); p.rect(0, y + 11, S, 2, '#a3741c'); } for (const x of [32, 96]) { p.c.save(); p.c.translate(x, 64); p.flower(p.c, 8, 20, 5, '#f3cf6a', '#b0201f'); p.c.restore(); } };
  P.cracker_top = p => { p.rect(0, 0, S, S, '#c42a26'); for (let j = 0; j < 4; j++) for (let i = 0; i < 4; i++) { const c = p.c; c.fillStyle = '#e8d6b0'; c.beginPath(); c.arc(16 + i * 32, 16 + j * 32, 12, 0, 7); c.fill(); c.fillStyle = '#4a3630'; c.beginPath(); c.arc(16 + i * 32, 16 + j * 32, 5, 0, 7); c.fill(); } };
  P.flame = p => { const g = p.c.createLinearGradient(0, S, 0, 0); g.addColorStop(0, '#ff6a1f'); g.addColorStop(.45, '#ffb13d'); g.addColorStop(1, '#fff2b5'); p.c.fillStyle = g; p.c.fillRect(0, 0, S, S); };
  for (let i = 0; i < 8; i++) P['crack_' + i] = p => {
    p.cut = true; p.r = Core.rng(4242); const c = p.c, n = 7, reach = 14 + i * 8.4;
    for (let k = 0; k < n; k++) { let x = 64, y = 64, a = k / n * 6.283 + p.rr(-.3, .3), d = 0; const turns = []; for (let q = 0; q < 12; q++) turns.push([p.rr(-.75, .75), p.rr(6, 10), p.r()]); for (const [t, l, br] of turns) { if (d > reach) break; a += t; const nx = x + Math.cos(a) * l, ny = y + Math.sin(a) * l; p.line(x + 1.4, y + 1.6, nx + 1.4, ny + 1.6, 2, 'rgba(255,250,235,.5)'); p.line(x, y, nx, ny, 3.4 - d / 42, 'rgba(22,16,22,.92)'); if (br < .3 && i > 2) p.line(nx, ny, nx + Math.cos(a + 1.3) * l * 1.4, ny + Math.sin(a + 1.3) * l * 1.4, 1.8, 'rgba(22,16,22,.8)'); x = nx; y = ny; d += l; } }
  };

  /* 產生所有圖層：回傳 { size, data(RGBA), canvases } */
  function build(progress) {
    const names = Core.texNames, L = names.length, out = new Uint8Array(S * S * 4 * L), cvs = {}, cuts = {};
    names.forEach((n, li) => {
      const p = new Pen(n); if (P[n]) P[n](p); else { console.warn('缺少貼圖', n); p.rect(0, 0, S, S, '#ff00ff'); }
      const d = p.c.getImageData(0, 0, S, S).data, m = p.mask ? p.mc.getImageData(0, 0, S, S).data : null, o = li * S * S * 4;
      if (p.cut) {
        // 讓透明像素帶有鄰近顏色，避免 mipmap 出現黑邊
        const col = new Float32Array(S * S * 3), w = new Float32Array(S * S); let ar = 0, ag = 0, ab = 0, an = 0;
        for (let i = 0; i < S * S; i++) if (d[i * 4 + 3] > 100) { col[i * 3] = d[i * 4]; col[i * 3 + 1] = d[i * 4 + 1]; col[i * 3 + 2] = d[i * 4 + 2]; w[i] = 1; ar += d[i * 4]; ag += d[i * 4 + 1]; ab += d[i * 4 + 2]; an++; }
        for (let it = 0; it < 6; it++) { const add = []; for (let y = 0; y < S; y++) for (let x = 0; x < S; x++) { const i = y * S + x; if (w[i]) continue; let r = 0, g = 0, b = 0, k = 0; for (const j of [y * S + (x + 1) % S, y * S + (x + S - 1) % S, ((y + 1) % S) * S + x, ((y + S - 1) % S) * S + x]) if (w[j]) { r += col[j * 3]; g += col[j * 3 + 1]; b += col[j * 3 + 2]; k++; } if (k) add.push([i, r / k, g / k, b / k]); } for (const a of add) { col[a[0] * 3] = a[1]; col[a[0] * 3 + 1] = a[2]; col[a[0] * 3 + 2] = a[3]; w[a[0]] = 1; } }
        for (let i = 0; i < S * S; i++) { out[o + i * 4] = w[i] ? col[i * 3] : ar / an; out[o + i * 4 + 1] = w[i] ? col[i * 3 + 1] : ag / an; out[o + i * 4 + 2] = w[i] ? col[i * 3 + 2] : ab / an; out[o + i * 4 + 3] = d[i * 4 + 3]; }
      } else for (let i = 0; i < S * S; i++) { out[o + i * 4] = d[i * 4]; out[o + i * 4 + 1] = d[i * 4 + 1]; out[o + i * 4 + 2] = d[i * 4 + 2]; out[o + i * 4 + 3] = m ? 255 - (m[i * 4 + 1] ? 128 + m[i * 4 + 1] / 2 - .5 : m[i * 4] / 2) : 255; }
      cvs[n] = p.cv; cuts[n] = p.cut; p.maskOnly = p.mask; if (p.mask) cvs[n + '#mask'] = p.mask;
    });
    return { size: S, layers: L, data: out, canvases: cvs, cuts };
  }
  return { build, S, hex, css, mix };
})();
