/* 方嶼 — 生物、掉落物、投射物與載具
 * 全域物件 G（見 main.js）提供：G.W 世界、G.P 玩家、G.FX 粒子、G.A 音效、G.env 天色。 */
const MOBS = {
  deer: { name: '梅花鹿', hw: .42, h: 1.35, hp: 12, walk: 1.4, run: 5.8, ai: 'land', shy: 6.5, like: ['yam', 'rice', 'tealeaf', 'aiyu'], drop: [['raw_meat', 1, 2], ['hide', 1, 2]], gait: 2.3, voice: 'deer', group: [2, 4], graze: 1 },
  boar: { name: '山豬', hw: .45, h: .98, hp: 18, walk: 1.2, run: 5.2, ai: 'land', dmg: 3, like: ['yam', 'mushroom', 'coconut', 'aiyu'], drop: [['raw_meat', 2, 3], ['hide', 0, 1]], gait: 3.4, voice: 'boar', group: [1, 3], graze: 1 },
  bear: { name: '台灣黑熊', hw: .68, h: 1.6, hp: 46, walk: 1, run: 5.6, ai: 'land', dmg: 7, like: ['raw_fish', 'roast_fish', 'yam', 'roast_yam', 'aiyu'], drop: [['hide', 1, 2]], gait: 1.9, voice: 'bear', group: [1, 1] },
  magpie: { name: '台灣藍鵲', hw: .2, h: .5, hp: 5, walk: 1.1, run: 6.8, ai: 'bird', shy: 5.5, like: ['rice', 'rice_seed', 'aiyu'], drop: [['feather', 1, 3]], gait: 6, voice: 'bird', group: [2, 4] },
  turtle: { name: '綠蠵龜', hw: .45, h: .42, hp: 22, walk: .42, run: .7, ai: 'turtle', like: ['seagrass'], drop: [], gait: 5, group: [1, 2] },
  fish: { name: '魚', hw: .16, h: .3, hp: 3, walk: 1.1, run: 4, ai: 'fish', drop: [['raw_fish', 1, 1]], gait: 5, group: [3, 5] },
  wraith: { name: '霧魅', foe: 1, hw: .32, h: 1.85, hp: 20, walk: 1.2, run: 3.7, ai: 'wraith', dmg: 4, drop: [['mist', 0, 2]], gait: 1.4, voice: 'wraith', eye: 1.6 },
  crab: { name: '岩蟹', foe: 1, hw: .46, h: .72, hp: 24, walk: .9, run: 3.4, ai: 'crab', dmg: 5, drop: [['crab', 1, 2]], gait: 5, voice: 'crab', eye: .6 },
  wisp: { name: '燐火', foe: 1, hw: .24, h: .6, hp: 12, walk: 1, run: 3, ai: 'wisp', dmg: 4, drop: [['glow', 1, 2]], gait: 1, voice: 'wisp', eye: .3 }
};
const FAUNA = {
  meadow: ['deer', 'deer', 'boar', 'magpie'], camphor: ['boar', 'magpie', 'deer', 'boar', 'bear'], bamboo: ['boar', 'magpie'], tea: ['deer', 'magpie'], cypress: ['bear', 'deer', 'deer', 'magpie'], cherry: ['deer', 'deer', 'magpie'],
  silver: ['deer', 'boar'], alpine: ['deer', 'deer', 'bear'], snow: ['bear'], gorge: ['magpie'], river: ['magpie', 'deer'], beach: ['turtle'], basalt: ['magpie'], ocean: []
};
const TAU = Math.PI * 2, wrapA = a => a - TAU * Math.round(a / TAU), rnd = (a, b) => a + Math.random() * (b - a), pick = a => a[Math.random() * a.length | 0];

class Entities {
  constructor() { this.list = []; this.batch = new BoxBatch(); this.models = []; this.lights = []; this.flash = []; this.nextId = 1; this.spawnT = 0; this.ambT = 0; this.counts = {}; }
  clear() { this.list.length = 0; this.flash.length = 0; }
  add(o) { const e = Object.assign({ id: this.nextId++, vx: 0, vy: 0, vz: 0, yaw: 0, t: 0, dead: false, onGround: false, sky: 1, blk: 0, hurtT: 0, hw: .12, h: .24 }, o); this.list.push(e); return e; }
  mob(kind, x, y, z, o) {
    const k = MOBS[kind], e = this.add(Object.assign({ type: 'mob', kind, x, y, z, hw: k.hw, h: k.h, hp: k.hp, yaw: rnd(0, TAU), walk: rnd(0, 6), amp: 0, st: 'idle', stT: rnd(0, 4), head: 0, headY: 0, cd: 1, atk: 0, mad: 0, flee: 0, fedT: 0, stuck: 0, side: 0, sideT: 0, seeT: rnd(0, .4), sees: false, voiceT: rnd(3, 14), dir: rnd(0, TAU), swim: 1.4, vr: Math.random() * 3 | 0, age: 1 }, o));
    e.k = k; if (e.age < 1) this.resize(e); return e;
  }
  resize(e) { const s = .5 + .5 * e.age; e.hw = e.k.hw * s; e.h = e.k.h * s; }

  /* ───────── 掉落物 ───────── */
  item(x, y, z, key, n, o = {}) {
    if (!Items.I[key] || n <= 0) return null;
    for (const e of this.list) if (e.type === 'item' && !e.dead && e.key === key && Items.I[key].stack > 1 && Math.abs(e.x - x) < 1 && Math.abs(e.y - y) < 1 && Math.abs(e.z - z) < 1 && e.n + n <= Items.I[key].stack && !o.dur) { e.n += n; e.t = Math.min(e.t, 5); return e; }
    return this.add({ type: 'item', key, n, x, y, z, vx: o.vx ?? rnd(-1.3, 1.3), vy: o.vy ?? rnd(2, 3.4), vz: o.vz ?? rnd(-1.3, 1.3), wait: o.wait ?? .45, dur: o.dur, spin: rnd(0, 6), hw: .12, h: .24 });
  }
  drops(x, y, z, list) { for (const [k, n] of list) this.item(x + .5 + rnd(-.2, .2), y + .4, z + .5 + rnd(-.2, .2), k, n); }

  /* ───────── 物理 ───────── */
  physics(e, dt, o = {}) {
    const W = G.W, f = W.fluidAt(e.x, e.y + e.h * (o.sink ?? .55), e.z); e.inFluid = f;
    if (f) { const up = o.float ?? 1.5; e.vy += (up - e.vy) * Math.min(1, dt * 4); const d = Math.max(0, 1 - dt * 2.2); e.vx *= d; e.vz *= d; }
    else e.vy = Math.max(-46, e.vy - (o.g ?? 26) * dt);
    const vy = e.vy; W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, o.step ?? 0);
    if (e.hitY) { e.landV = vy; e.vy = 0; } else e.landV = 0;
    if (e.hitX) e.vx = 0; if (e.hitZ) e.vz = 0;
  }
  /* 前方一格是否可通行：0 可走、1 可跳上、2 不可通行、3 懸崖或水 */
  probe(e, dx, dz, land) {
    const W = G.W, S = Core.data.solid, X = Math.floor(e.x + dx * (e.hw + .45)), Z = Math.floor(e.z + dz * (e.hw + .45)), Y = Math.floor(e.y + .1), sol = y => S[W.get(X, y, Z)], tall = e.h > 1.02 ? 1 : 0;
    if (sol(Y)) return sol(Y + 1) || (tall && sol(Y + 2)) || W.def(X, Y, Z).rt === Core.RT.FENCE ? 2 : 1;
    if (sol(Y + 1) && tall) return 2; if (!land) return 0;
    const kd = Core.data.kind; if (!e.inFluid && (kd[W.get(X, Y, Z)] || kd[W.get(X, Y - 1, Z)])) return 3; if (kd[W.get(X, Y, Z)] === 2) return 3;
    for (let i = 1; i <= 4; i++) if (sol(Y - i)) return 0; return 3;
  }
  /* 朝方向 a（弧度）以速度 sp 前進；自動跳上一格、碰壁轉向 */
  go(e, dt, a, sp, land) {
    if (e.sideT > 0) { e.sideT -= dt; a += e.side * 1.25; }
    const dx = -Math.sin(a), dz = -Math.cos(a), p = sp > 0 ? this.probe(e, dx, dz, land) : 0; let ok = true;
    if (p === 2 || (p === 3 && land)) { e.stuck += dt; ok = p === 2 ? e.sideT > 0 : false; if (e.stuck > .15 && e.sideT <= 0) { e.side = Math.random() < .5 ? 1 : -1; e.sideT = rnd(.4, .9); e.dir = a + e.side * rnd(1.4, 2.6); e.stuck = 0; } } else e.stuck = 0;
    if ((p === 1 || (e.inFluid && (e.hitX || e.hitZ))) && (e.onGround || e.inFluid)) e.vy = e.inFluid ? 5.4 : 8.3;
    const s = ok ? sp * (e.inFluid ? .6 : 1) : 0, k = Math.min(1, dt * (e.onGround ? 9 : 5)); e.vx += (dx * s - e.vx) * k; e.vz += (dz * s - e.vz) * k;
    e.yaw += wrapA(a - e.yaw) * Math.min(1, dt * 7); return ok;
  }
  halt(e, dt) { const k = Math.min(1, dt * 8); e.vx -= e.vx * k; e.vz -= e.vz * k; }
  toward(e, x, z) { return Math.atan2(-(x - e.x), -(z - e.z)); }
  sight(e, dt) {
    e.seeT -= dt; if (e.seeT > 0) return e.sees; e.seeT = .35; const P = G.P, ey = e.y + (e.k.eye || e.h * .8), dx = P.x - e.x, dy = P.y + 1.3 - ey, dz = P.z - e.z, d = Math.hypot(dx, dy, dz) || 1;
    return e.sees = d < 26 && !G.W.raycast(e.x, ey, e.z, dx / d, dy / d, dz / d, d - .3);
  }

  /* ───────── 傷害 ───────── */
  hurt(e, dmg, kx, kz, src) {
    if (e.dead || e.hurtT > .18) return false; const k = e.k; if (e.kind === 'crab') dmg *= src === 'pick' ? 1.7 : .75;
    e.hp -= dmg; e.hurtT = .42; const r = k.hw > .6 ? .45 : 1; e.vx += kx * 6.4 * r; e.vz += kz * 6.4 * r; if (e.onGround || e.kind === 'wisp') e.vy = 4.2 * r + 1; e.sideT = 0;
    if (src === 'player' || src === 'pick') { if (k.dmg && !k.foe) e.mad = 14; else if (!k.foe) e.flee = rnd(4, 6); e.tame = false; e.alert = 12; if (!k.foe) for (const o of this.list) if (o !== e && o.kind === e.kind && Math.hypot(o.x - e.x, o.z - e.z) < 9) { if (k.ai === 'bird' || !k.dmg) o.flee = rnd(3, 5); } }
    G.A.at(k.foe ? 'hitfoe' : 'hit', e.x, e.y + e.h / 2, e.z); if (e.hp <= 0) this.die(e); else if (k.voice) G.A.at(k.voice, e.x, e.y, e.z, { pitch: 1.18 });
    return true;
  }
  die(e, quiet) {
    e.dead = true; const c = e.kind === 'wraith' ? [.72, .76, .92] : e.kind === 'wisp' ? [.4, 1, .85] : [.92, .9, .86]; G.FX.puff(e.x, e.y + e.h / 2, e.z, c, 18, { r: e.hw * 2.4, size: .2, speed: 1.4, life: 1, em: e.kind === 'wisp' ? 1 : .1 });
    if (!quiet) { if (e.k.voice) G.A.at(e.k.voice, e.x, e.y, e.z, { pitch: .8 }); if (e.age >= 1) for (const [k, a, b] of e.k.drop) this.item(e.x, e.y + .4, e.z, k, a + Math.floor(Math.random() * (b - a + 1))); if (G.onKill) G.onKill(e); }
  }
  blast(x, y, z, R, dmg) {
    for (const e of this.list) if (e.type === 'mob') { const d = Math.hypot(e.x - x, e.y + e.h / 2 - y, e.z - z); if (d < R) { const q = 1 - d / R; this.hurt(e, dmg * q, (e.x - x) / (d + .3) * q * 1.6, (e.z - z) / (d + .3) * q * 1.6, 'blast'); } } else if (e.type === 'item' && !e.dead) { const d = Math.hypot(e.x - x, e.y - y, e.z - z); if (d < R) { e.vx += (e.x - x) * 2; e.vy += 4; e.vz += (e.z - z) * 2; } }
    const P = G.P, d = Math.hypot(P.x - x, P.y + .9 - y, P.z - z); if (d < R) { const q = 1 - d / R; P.vx += (P.x - x) / (d + .3) * q * 12; P.vz += (P.z - z) / (d + .3) * q * 12; P.vy += 7 * q; P.hurt(dmg * q, 'blast'); }
  }

  /* ───────── 每步更新 ───────── */
  update(dt) {
    const W = G.W, P = G.P, L = this.list;
    for (let i = 0; i < L.length; i++) {
      const e = L[i]; if (e.dead) continue; if (!W.lit(e.x, e.z)) { if (e.type === 'mob' && !e.keep && Math.hypot(e.x - P.x, e.z - P.z) > 90) e.dead = true; continue; }
      e.t += dt; e.hurtT = Math.max(0, e.hurtT - dt); this['up_' + e.type](e, dt, P); if (e.y < -8) e.dead = true;
      const l = W.light(Math.floor(e.x), Math.floor(e.y + Math.min(e.h * .6, 1.2)), Math.floor(e.z)), k = Math.min(1, dt * 8); e.sky += ((l >> 4) / 15 - e.sky) * k; e.blk += ((l & 15) / 15 - e.blk) * k;
    }
    let n = 0; for (let i = 0; i < L.length; i++) if (!L[i].dead) L[n++] = L[i]; L.length = n;
    for (const f of this.flash) f[4] -= dt; this.flash = this.flash.filter(f => f[4] > 0);
    this.spawnT -= dt; if (this.spawnT <= 0) { this.spawnT = .5; this.spawn(); }
  }
  up_mob(e, dt, P) {
    const k = e.k, dx = P.x - e.x, dz = P.z - e.z, d = Math.hypot(dx, P.y - e.y, dz); e.d = d; if (d > 100 && !e.keep) { e.dead = true; return; }
    if (e.age < 1) { e.age = Math.min(1, e.age + dt / 260); this.resize(e); }
    e.cd -= dt; e.stT -= dt; e.fedT -= dt; e.voiceT -= dt; if (e.voiceT < 0) { e.voiceT = k.foe ? rnd(4, 10) : rnd(9, 26); if (k.voice && d < 32) G.A.at(k.voice, e.x, e.y, e.z, { vol: .7, pitch: e.age < 1 ? 1.4 : rnd(.92, 1.08) }); }
    this['ai_' + k.ai](e, dt, P, d);
    const sp = Math.hypot(e.vx, e.vz); e.walk += sp * dt * k.gait; e.amp += (Math.min(1, sp / Math.max(1, k.walk * 1.6)) - e.amp) * Math.min(1, dt * 8);
    if (e.inFluid === 2 || (e.kind !== 'fish' && G.W.def(Math.floor(e.x), Math.floor(e.y), Math.floor(e.z)).kind === 2)) { e.burn = (e.burn || 0) + dt; if (e.burn > .4) { e.burn = 0; this.hurt(e, 4, 0, 0, 'lava'); } }
    if (e.landV < -13.5 && k.ai !== 'bird' && k.ai !== 'wraith') this.hurt(e, (-e.landV - 12) * .9, 0, 0, 'fall');
  }
  melee(e, dt, P, d, reach, cause) {
    if (e.atk > 0) { e.atk -= dt; if (e.atk <= 0) { if (Math.hypot(P.x - e.x, P.z - e.z) < reach + .55 && Math.abs(P.y - e.y) < 1.9 && !P.dead) { const a = this.toward(e, P.x, P.z); P.hurt(e.k.dmg, cause || e.kind, -Math.sin(a), -Math.cos(a)); } e.cd = 1.05; } return true; }
    if (e.cd <= 0 && Math.hypot(P.x - e.x, P.z - e.z) < reach && Math.abs(P.y - e.y) < 1.7) { e.atk = .3; G.A.at('swing', e.x, e.y + 1, e.z, { vol: .5 }); return true; } return false;
  }

  /* 陸生動物：吃草、閒晃、逃跑、反擊、跟著食物走 */
  ai_land(e, dt, P, d) {
    const k = e.k, held = P.heldKey(), like = d < 9 && !P.dead && held && k.like.includes(held), fear = k.shy ? k.shy * (P.crouch ? .4 : P.sprinting ? 1.5 : 1) : 0; let head = 0;
    if (e.mad > 0 && !P.dead && !P.ghost) { e.mad -= dt; if (!this.melee(e, dt, P, d, 1.1 + e.hw)) this.go(e, dt, this.toward(e, P.x, P.z), k.run, false); else this.halt(e, dt); if (d > 24) e.mad = 0; }
    else if (e.flee > 0) { e.flee -= dt; this.go(e, dt, this.toward(e, P.x, P.z) + Math.PI + Math.sin(e.id + e.t * .7) * .5, k.run, true); }
    else if (like) { const a = this.toward(e, P.x, P.z); if (d > 1.9 + e.hw) this.go(e, dt, a, k.walk * 1.7, true); else { this.halt(e, dt); e.yaw += wrapA(a - e.yaw) * dt * 5; } }
    else if (fear && !e.tame && !P.ghost && d < fear) { e.flee = rnd(2, 3.4); if (k.voice) G.A.at(k.voice, e.x, e.y, e.z, { pitch: 1.2 }); }
    else if (e.fedT > 0 && this.mate(e, dt)) { /* 走向伴侶 */ }
    else if (e.st === 'idle') { this.halt(e, dt); if (k.graze && e.stT > 1.2) head = 1; if (e.stT <= 0) { e.st = 'go'; e.stT = rnd(1.6, 5); e.dir = e.home && Math.hypot(e.home[0] - e.x, e.home[1] - e.z) > 14 ? this.toward(e, e.home[0], e.home[1]) : rnd(0, TAU); } }
    else { if (!this.go(e, dt, e.dir, k.walk, true) || e.stT <= 0) { e.st = 'idle'; e.stT = rnd(2, 7); } if (e.inFluid) e.stT = 2; }
    e.head += (head - e.head) * Math.min(1, dt * 3); this.physics(e, dt, { step: .6 });
  }
  mate(e, dt) {
    let m = null; for (const o of this.list) if (o !== e && !o.dead && o.kind === e.kind && o.fedT > 0 && o.age >= 1 && Math.hypot(o.x - e.x, o.z - e.z) < 9) { m = o; break; } if (!m || e.age < 1) return false;
    if (Math.hypot(m.x - e.x, m.z - e.z) > e.hw * 2 + .5) this.go(e, dt, this.toward(e, m.x, m.z), e.k.walk * 1.4, true);
    else { e.fedT = m.fedT = 0; const c = this.mob(e.kind, (e.x + m.x) / 2, e.y + .1, (e.z + m.z) / 2, { age: .02, keep: true, tame: true, home: e.home || [e.x, e.z] }); this.love(c); G.A.at('pop', e.x, e.y, e.z); if (G.onEvent) G.onEvent('baby', c); }
    return true;
  }
  love(e, n = 7) { for (let i = 0; i < n; i++) G.FX.add({ x: e.x + rnd(-.5, .5), y: e.y + e.h + rnd(0, .4), z: e.z + rnd(-.5, .5), vy: rnd(.5, 1.1), life: rnd(.8, 1.4), size: rnd(.05, .09), color: pick([[1, .45, .5], [1, .7, .75], [1, .85, .5]]), a: .95, em: .5 }); }
  feed(e, key) {
    const k = e.k; if (!k.like || !k.like.includes(key) || e.dead || (e.tame && e.fedT > 0 && e.hp >= k.hp)) return false;
    e.tame = e.keep = true; e.mad = e.flee = 0; e.hp = Math.min(k.hp, e.hp + 6); e.fedT = 40; e.home = [e.x, e.z]; if (e.age < 1) e.age = Math.min(1, e.age + .15); this.love(e); G.A.at('eat', e.x, e.y, e.z); if (k.voice) G.A.at(k.voice, e.x, e.y, e.z, { pitch: 1.1, vol: .6 }); return true;
  }

  /* 藍鵲：地面跳步、受驚飛走、停在樹梢 */
  ai_bird(e, dt, P, d) {
    const W = G.W, k = e.k, held = P.heldKey(), like = d < 9 && held && k.like.includes(held);
    if (!e.air && !like && !e.tame && !P.ghost && (e.flee > 0 || d < k.shy * (P.crouch ? .45 : 1))) this.takeoff(e);
    if (!e.air && e.st === 'go' && Math.random() < dt * .05) this.takeoff(e);
    if (e.air) {
      const dx = e.tx - e.x, dy = e.ty + (Math.hypot(e.tx - e.x, e.tz - e.z) > 5 ? 3 : 0) - e.y, dz = e.tz - e.z, q = Math.hypot(dx, dy, dz) || 1, s = k.run, f = Math.min(1, dt * 2.6); e.airT -= dt; e.flee = 0;
      e.vx += (dx / q * s - e.vx) * f; e.vy += (dy / q * s + .4 - e.vy) * f; e.vz += (dz / q * s - e.vz) * f; e.yaw += wrapA(Math.atan2(-e.vx, -e.vz) - e.yaw) * Math.min(1, dt * 6);
      W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 0); if (e.hitX || e.hitZ) e.vy = 4; e.walk += dt * 13; if (Math.hypot(dx, dz) < .5 || e.airT < 0) { e.air = false; e.vx *= .3; e.vz *= .3; e.st = 'idle'; e.stT = rnd(2, 6); } e.landV = 0; return;
    }
    if (like) { const a = this.toward(e, P.x, P.z); if (d > 1.6) this.go(e, dt, a, k.walk * 1.6, true); else this.halt(e, dt); }
    else if (e.st === 'idle') { this.halt(e, dt); e.headY = Math.sin(e.t * 1.7 + e.id) > .6 ? .7 : Math.sin(e.t * 1.1 + e.id * 2) < -.6 ? -.7 : 0; if (e.stT <= 0) { e.st = 'go'; e.stT = rnd(.6, 2); e.dir = rnd(0, TAU); } }
    else { this.go(e, dt, e.dir, k.walk, true); if (e.stT <= 0) { e.st = 'idle'; e.stT = rnd(1.5, 5); } }
    if (e.inFluid) this.takeoff(e); this.physics(e, dt, { step: .6, g: 12 });
  }
  takeoff(e) {
    const W = G.W; for (let i = 0; i < 14; i++) { const a = rnd(0, TAU), r = rnd(9, 24), x = Math.floor(e.x + Math.cos(a) * r), z = Math.floor(e.z + Math.sin(a) * r); if (!W.lit(x, z)) continue; const y = W.topY(x, z), id = W.get(x, y, z); if (Core.data.kind[id] || y > e.y + 26) continue; e.tx = x + .5; e.ty = y + 1; e.tz = z + .5; e.air = true; e.airT = 9; e.vy = 4; G.A.at('flap', e.x, e.y, e.z, { vol: .7 }); return; } e.flee = 0;
  }

  /* 綠蠵龜：沙灘慢爬、水裡優游 */
  ai_turtle(e, dt, P, d) {
    const W = G.W, f = W.fluidAt(e.x, e.y + .2, e.z), like = d < 8 && P.heldKey() === 'seagrass'; if (e.stT <= 0) { e.stT = rnd(4, 11); e.dir = rnd(0, TAU); e.st = f || Math.random() < .55 ? 'go' : 'idle'; e.dive = rnd(-.5, .35); }
    const a = like ? this.toward(e, P.x, P.z) : e.dir;
    if (f) { const s = 1.7, k = Math.min(1, dt * 1.6), dx = -Math.sin(a), dz = -Math.cos(a); e.vx += (dx * s - e.vx) * k; e.vz += (dz * s - e.vz) * k; const top = W.fluidAt(e.x, e.y + .7, e.z); e.vy += ((top ? e.dive : -.15) - e.vy) * k; e.yaw += wrapA(a - e.yaw) * Math.min(1, dt * 1.6); W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 1.02); if (e.hitX || e.hitZ) { e.dir += rnd(-.6, .6); e.vy = .9; } if (e.hitY) e.dive = .3; e.inFluid = 1; e.landV = 0; e.walk += dt * 1.6; e.amp = 1; }
    else { if (e.st === 'go' || like) this.go(e, dt, a, e.k.walk, false); else this.halt(e, dt); this.physics(e, dt, { step: .6 }); }
  }
  ai_fish(e, dt, P, d) {
    const W = G.W, f = W.fluidAt(e.x, e.y + .15, e.z);
    if (!f) { this.physics(e, dt); e.flop = (e.flop || 0) + dt; if (e.onGround && Math.random() < dt * 4) { e.vy = 3.4; e.vx = rnd(-1.4, 1.4); e.vz = rnd(-1.4, 1.4); G.A.at('flop', e.x, e.y, e.z, { vol: .4 }); } if (e.flop > 9) this.die(e); return; } e.flop = 0;
    if (d < 3.6 && !P.ghost) { e.dir = this.toward(e, P.x, P.z) + Math.PI + rnd(-.5, .5); e.flee = 1; } else if (e.stT <= 0) { e.stT = rnd(1.5, 4); e.dir += rnd(-1.4, 1.4); e.dive = rnd(-.4, .4); }
    e.flee = Math.max(0, e.flee - dt); const s = e.flee > 0 ? e.k.run : e.k.walk, dx = -Math.sin(e.dir), dz = -Math.cos(e.dir), k = Math.min(1, dt * 3);
    if (Core.data.kind[W.get(Math.floor(e.x + dx * .9), Math.floor(e.y + .15), Math.floor(e.z + dz * .9))] !== 1) { e.dir += (e.id & 1 ? 1 : -1) * dt * 9; }
    const top = W.fluidAt(e.x, e.y + .75, e.z); e.vx += (dx * s - e.vx) * k; e.vz += (dz * s - e.vz) * k; e.vy += ((top ? e.dive || 0 : -.5) - e.vy) * k; e.yaw += wrapA(e.dir - e.yaw) * Math.min(1, dt * 6); W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 0); if (e.hitY) e.dive = rnd(.05, .4); e.landV = 0; e.inFluid = 1; e.walk += dt * 2;
  }

  /* 霧魅：夜裡從霧中走出，會化霧突進，但怕光 */
  ai_wraith(e, dt, P, d) {
    const W = G.W, X = Math.floor(e.x), Y = Math.floor(e.y + .5), Z = Math.floor(e.z), l = W.light(X, Y, Z), glare = l & 15, sun = (l >> 4) > 9 && G.env.day > .42, near = P.heldGlow() > 10 ? 5.2 : 0;
    if (sun || G.safeAt(e.x, e.z) || (glare > 11 && e.t > 2)) { e.wither = (e.wither || 0) + dt * (sun ? 1 : .7); if (Math.random() < dt * 12) G.FX.puff(e.x, e.y + 1, e.z, [.78, .82, .96], 1, { r: .7, size: .22, up: 1 }); if (e.wither > 1) { e.wither = 0; e.hp -= 5; e.hurtT = .3; if (e.hp <= 0) { this.die(e, true); return; } } }
    const range = P.has('amulet') ? 9 : 24, hunt = !P.dead && !P.ghost && d < range && (this.sight(e, dt) || e.alert > 0 || d < 5); if (e.sees && d < range) e.alert = 5; e.alert = Math.max(0, (e.alert || 0) - dt);
    if (e.dash > 0) { e.dash -= dt; if (Math.random() < dt * 40) G.FX.puff(e.x, e.y + 1, e.z, [.75, .8, .96], 1, { r: .5, size: .26 }); }
    else if (hunt) {
      const a = this.toward(e, P.x, P.z), nx = e.x - Math.sin(a) * 1.2, nz = e.z - Math.cos(a) * 1.2, lit = (W.light(Math.floor(nx), Y, Math.floor(nz)) & 15) > 9 && glare <= (W.light(Math.floor(nx), Y, Math.floor(nz)) & 15);
      if ((lit || d < near) && d > 1.5) { const back = d < near - .6; if (back) this.go(e, dt, a + Math.PI, e.k.run * .8, true); else { e.orbit = e.orbit || (Math.random() < .5 ? 1 : -1); this.go(e, dt, a + e.orbit * 1.5, e.k.walk, true); } e.yaw = a; }
      else if (this.melee(e, dt, P, d, 1.55)) { this.halt(e, dt); e.yaw += wrapA(a - e.yaw) * Math.min(1, dt * 9); }
      else { this.go(e, dt, a, e.k.run, false); if (d > 5 && d < 13 && e.sees && e.cd < -2.5 && Math.random() < dt * .5) { e.cd = .4; e.dash = .42; e.vx = -Math.sin(a) * 13; e.vz = -Math.cos(a) * 13; e.vy = 3; G.A.at('dash', e.x, e.y + 1, e.z); } }
    } else if (e.st === 'idle') { this.halt(e, dt); if (e.stT <= 0) { e.st = 'go'; e.stT = rnd(2, 5); e.dir = rnd(0, TAU); } } else { this.go(e, dt, e.dir, e.k.walk, true); if (e.stT <= 0) { e.st = 'idle'; e.stT = rnd(1, 4); } }
    if (Math.random() < dt * 5) G.FX.add({ x: e.x + rnd(-.4, .4), y: e.y + rnd(.1, .7), z: e.z + rnd(-.4, .4), vy: rnd(-.1, .15), life: rnd(1, 1.8), size: rnd(.16, .3), color: [.66, .7, .88], a: .3, grow: .8 });
    this.physics(e, dt, { step: .6, g: 15 }); e.landV = 0;
  }
  /* 岩蟹：看不見，靠腳步震動找人；背殼要用鎬子敲 */
  ai_crab(e, dt, P, d) {
    if (!P.dead && !P.ghost && d < 13 && (P.noise > .25 || d < 2.2)) e.alert = 5; e.alert = Math.max(0, (e.alert || 0) - dt); const a = this.toward(e, P.x, P.z);
    if (e.alert > 0 && !P.dead && d < 26) { if (this.melee(e, dt, P, d, 1.5)) { this.halt(e, dt); e.yaw += wrapA(a - e.yaw) * Math.min(1, dt * 10); } else { const y = e.yaw; this.go(e, dt, a, e.k.run, false); e.yaw = y + wrapA(a + (d > 3 ? (e.id & 1 ? 1.35 : -1.35) : 0) - y) * Math.min(1, dt * 6); } }
    else if (e.st === 'idle') { this.halt(e, dt); if (e.stT <= 0) { e.st = 'go'; e.stT = rnd(1.5, 4); e.dir = rnd(0, TAU); } } else { const y = e.yaw; this.go(e, dt, e.dir, e.k.walk, true); e.yaw = y + wrapA(e.dir + 1.5 - y) * Math.min(1, dt * 4); if (e.stT <= 0) { e.st = 'idle'; e.stT = rnd(2, 5); } }
    this.physics(e, dt, { step: 1.02, float: -1 });
  }
  /* 燐火：飄浮、保持距離、吐火球，碰到水就熄 */
  ai_wisp(e, dt, P, d) {
    const W = G.W, hunt = !P.dead && !P.ghost && d < 20 && (this.sight(e, dt) || e.alert > 0); if (e.sees) e.alert = 4; e.alert = Math.max(0, (e.alert || 0) - dt); if (G.safeAt(e.x, e.z)) { this.die(e, true); return; }
    let tx = 0, ty = 0, tz = 0; const gy = e.y - 1.4 - (W.raycast(e.x, e.y + .3, e.z, 0, -1, 0, 8) || { py: e.y - 4 }).py, bob = Math.sin(e.t * 2.1 + e.id) * .5;
    if (hunt) { const a = this.toward(e, P.x, P.z), f = d > 9 ? 1 : d < 5.5 ? -1 : 0, s = Math.sin(e.t * .6 + e.id) > 0 ? .7 : -.7; tx = (-Math.sin(a) * f - Math.cos(a) * s) * e.k.run; tz = (-Math.cos(a) * f + Math.sin(a) * s) * e.k.run; ty = (P.y + 1.9 - e.y) * 1.1 + bob; e.yaw += wrapA(a - e.yaw) * Math.min(1, dt * 6);
      if (e.sees && e.cd <= 0) { e.charge = (e.charge || 0) + dt; if (e.charge > .75) { e.charge = 0; e.cd = rnd(2, 3.2); const ey = e.y + .4, dx = P.x + P.vx * .22 - e.x, dy = P.y + 1.2 - ey, dz = P.z + P.vz * .22 - e.z, q = Math.hypot(dx, dy, dz) || 1; this.add({ type: 'fire', x: e.x + dx / q * .5, y: ey, z: e.z + dz / q * .5, vx: dx / q * 11, vy: dy / q * 11, vz: dz / q * 11, yaw: Math.atan2(-dx, -dz), pitch: Math.asin(dy / q), from: e }); G.A.at('spit', e.x, e.y, e.z); } } else e.charge = 0; }
    else { if (e.stT <= 0) { e.stT = rnd(2, 5); e.dir = rnd(0, TAU); } tx = -Math.sin(e.dir) * .8; tz = -Math.cos(e.dir) * .8; ty = -gy * .8 + bob; e.yaw += wrapA(e.dir - e.yaw) * dt * 2; }
    const f = Math.min(1, dt * 2.4); e.vx += (tx - e.vx) * f; e.vy += (Math.max(-3, Math.min(3, ty)) - e.vy) * f; e.vz += (tz - e.vz) * f; W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 0); if (e.hitX || e.hitZ) { e.dir = rnd(0, TAU); e.vy += 1.2; }
    if (W.fluidAt(e.x, e.y + .2, e.z) === 1) { this.die(e); G.A.at('fizz', e.x, e.y, e.z); } e.landV = 0; if (Math.random() < dt * 14) G.FX.add({ x: e.x + rnd(-.25, .25), y: e.y + .5, z: e.z + rnd(-.25, .25), vy: rnd(.3, .9), life: rnd(.4, .8), size: rnd(.04, .08), color: [.45, 1, .85], a: .9, em: 1.6 });
  }

  up_item(e, dt, P) {
    e.wait -= dt; const dx = P.x - e.x, dy = P.y + .7 - e.y, dz = P.z - e.z, d = Math.hypot(dx, dy, dz); if (e.t > 420) { e.dead = true; return; }
    if (e.wait <= 0 && !P.dead && d < 2.3 && P.canTake(e.key)) { const s = 9 / Math.max(.6, d); e.vx += (dx * s - e.vx) * Math.min(1, dt * 9); e.vy += (dy * s - e.vy) * Math.min(1, dt * 9); e.vz += (dz * s - e.vz) * Math.min(1, dt * 9); e.x += e.vx * dt; e.y += e.vy * dt; e.z += e.vz * dt; if (d < .85) { const left = P.give(e.key, e.n, e.dur, true); if (left < e.n) G.A.play('pickup', { pitch: rnd(.9, 1.25), vol: .5 }); if (left <= 0) e.dead = true; else e.n = left; } return; }
    this.physics(e, dt, { g: 20, sink: .5, float: .7 }); const f = Math.max(0, 1 - dt * (e.onGround ? 9 : .6)); e.vx *= f; e.vz *= f; if (e.inFluid === 2) { e.dead = true; G.FX.puff(e.x, e.y + .2, e.z, [.3, .28, .28], 5); G.A.at('fizz', e.x, e.y, e.z, { vol: .4 }); }
  }
  up_fall(e, dt) {
    const W = G.W; e.vy = Math.max(-34, e.vy - 24 * dt); W.move(e, 0, e.vy * dt, 0, 0); const X = Math.floor(e.x), Y = Math.floor(e.y + .2), Z = Math.floor(e.z);
    if (e.onGround || e.t > 20) { e.dead = true; const o = W.get(X, Y, Z); if (o === 0 || Core.data.repl[o]) { W.set(X, Y, Z, e.block); G.A.block('place', e.block, X, Y, Z); } else { this.drops(X, Y, Z, Items.drops(e.block, null)); } }
  }
  up_arrow(e, dt, P) {
    if (e.stuckIn) { if (G.W.get(...e.stuckIn) === 0) { e.stuckIn = null; e.vy = 0; } else { if (e.t > 60) e.dead = true; if (Math.hypot(P.x - e.x, P.y + .8 - e.y, P.z - e.z) < 1.5 && P.canTake('arrow') && e.own) { P.give('arrow', 1); G.A.play('pickup', { vol: .5 }); e.dead = true; } return; } }
    e.vy -= 13 * dt; const s = Math.hypot(e.vx, e.vy, e.vz), n = s * dt, dx = e.vx / s, dy = e.vy / s, dz = e.vz / s, h = G.W.raycast(e.x, e.y, e.z, dx, dy, dz, n + .1), m = this.rayMob(e.x, e.y, e.z, dx, dy, dz, h ? h.t : n + .1, .12);
    if (m) { this.hurt(m.e, e.dmg * Math.min(1.3, s / 26), dx * .7, dz * .7, 'player'); m.e.alert = 12; e.dead = true; G.A.at('arrowhit', e.x, e.y, e.z); return; }
    if (h) { e.x = h.px - dx * .12; e.y = h.py - dy * .12; e.z = h.pz - dz * .12; e.stuckIn = [h.x, h.y, h.z]; e.t = 0; G.A.at('arrowhit', e.x, e.y, e.z); return; }
    e.x += e.vx * dt; e.y += e.vy * dt; e.z += e.vz * dt; e.yaw = Math.atan2(-e.vx, -e.vz); e.pitch = Math.asin(e.vy / s); if (G.W.fluidAt(e.x, e.y, e.z)) { const f = Math.max(0, 1 - dt * 3); e.vx *= f; e.vy *= f; e.vz *= f; } if (e.t > 40) e.dead = true;
  }
  up_fire(e, dt, P) {
    const s = Math.hypot(e.vx, e.vy, e.vz), h = G.W.raycast(e.x, e.y, e.z, e.vx / s, e.vy / s, e.vz / s, s * dt + .1); e.x += e.vx * dt; e.y += e.vy * dt; e.z += e.vz * dt;
    if (Math.random() < dt * 40) G.FX.add({ x: e.x, y: e.y, z: e.z, vx: rnd(-.4, .4), vy: rnd(-.2, .5), vz: rnd(-.4, .4), life: rnd(.3, .6), size: rnd(.05, .1), color: [.4, 1, .82], a: .9, em: 1.8 });
    const hit = !P.dead && Math.abs(P.x - e.x) < .5 && Math.abs(P.z - e.z) < .5 && e.y > P.y - .2 && e.y < P.y + 1.95; if (hit) P.hurt(MOBS.wisp.dmg, 'wisp', e.vx / s * .8, e.vz / s * .8);
    if (hit || h || e.t > 4 || G.W.fluidAt(e.x, e.y, e.z)) { e.dead = true; G.FX.puff(e.x, e.y, e.z, [.4, 1, .82], 14, { em: 1.6, size: .1, speed: 2.2, life: .5 }); G.A.at('fizz', e.x, e.y, e.z, { vol: .5 }); }
  }
  up_primed(e, dt) {
    this.physics(e, dt, { g: 20 }); this.halt(e, dt); e.fuse -= dt; if (Math.random() < dt * 34) G.FX.add({ x: e.x + rnd(-.06, .06), y: e.y + .98, z: e.z + rnd(-.06, .06), vx: rnd(-.7, .7), vy: rnd(.8, 2.2), vz: rnd(-.7, .7), life: rnd(.2, .45), size: rnd(.03, .05), color: [1, .8, .35], a: 1, em: 2.4, grav: 5 });
    if (e.fuse > 0) return; e.dead = true; this.boom(e.x, e.y + .4, e.z, 3.5, 26);
  }
  boom(x, y, z, R, dmg) {
    const c = G.W.explode(x, y, z, R); for (const [a, b, d] of c) this.add({ type: 'primed', x: a + .5, y: b, z: d + .5, hw: .38, h: .86, fuse: rnd(.15, .55), vy: rnd(1, 4), vx: rnd(-2, 2), vz: rnd(-2, 2) });
    this.blast(x, y, z, R * 2.1, dmg); G.A.at('boom', x, y, z, { far: 90 }); G.shake(1.1 * Math.max(0, 1 - Math.hypot(G.P.x - x, G.P.y - y, G.P.z - z) / 34)); this.flash.push([x, y, z, 15, .22]);
    G.FX.puff(x, y, z, [1, .75, .35], 22, { r: 2, size: .34, speed: 5, em: 2.2, life: .4, a: .9 }); G.FX.puff(x, y, z, [.42, .4, .4], 26, { r: 3, size: .55, speed: 3, life: 1.5, a: .55, grow: 1 });
    for (let i = 0; i < 34; i++) G.FX.add({ x, y, z, vx: rnd(-7, 7), vy: rnd(1, 9), vz: rnd(-7, 7), life: rnd(.6, 1.5), size: rnd(.05, .09), color: pick([[.86, .16, .12], [.95, .3, .2], [.95, .8, .4]]), layer: -2, grav: 9, drag: 1.6, vr: rnd(-6, 6), hit: true, fade: false });
  }
  up_sky(e, dt) {
    e.vy += ((e.t < .6 ? .5 : 1.25) - e.vy) * Math.min(1, dt); e.vx += (Math.sin(e.t * .23 + e.id) * .7 + .45 - e.vx) * dt * .4; e.vz += (Math.cos(e.t * .19 + e.id * 2) * .6 - e.vz) * dt * .4; e.x += e.vx * dt; e.z += e.vz * dt; const y = e.y + e.vy * dt; if (!Core.data.solid[G.W.get(Math.floor(e.x), Math.floor(y + .7), Math.floor(e.z))]) e.y = y; e.yaw += dt * .15; if (e.t > 110 || e.y > 230) e.dead = true;
  }
  up_rocket(e, dt) {
    e.vy += 26 * dt; e.vy = Math.min(e.vy, 24); e.x += e.vx * dt; e.y += e.vy * dt; e.z += e.vz * dt; for (let i = 0; i < 2; i++) G.FX.add({ x: e.x, y: e.y - .3, z: e.z, vx: rnd(-.5, .5), vy: rnd(-3, -1), vz: rnd(-.5, .5), life: rnd(.4, .8), size: rnd(.05, .1), color: [1, .78, .4], a: 1, em: 2.4, light: 240 });
    if (e.t < e.fuse && !Core.data.solid[G.W.get(Math.floor(e.x), Math.floor(e.y + .4), Math.floor(e.z))]) return; e.dead = true; this.burst(e.x, e.y, e.z);
  }
  /* 煙火：圓、環、五瓣梅、柳 */
  burst(x, y, z) {
    const C = [[1, .32, .26], [1, .78, .3], [.36, .95, .72], [.45, .66, 1], [1, .5, .78], [.95, .95, 1]], a = pick(C), b = pick(C), s = Math.random() * 4 | 0, N = 150, r0 = rnd(0, 6), tilt = rnd(-.6, .6); this.flash.push([x, y, z, 26, .5]);
    for (let i = 0; i < N; i++) {
      let u = rnd(-1, 1), th = rnd(0, TAU), q = Math.sqrt(1 - u * u), dx = q * Math.cos(th), dy = u, dz = q * Math.sin(th), v = rnd(8, 9.6), c = i & 1 ? a : b;
      if (s === 1) { const t = i / N * TAU; dx = Math.cos(t); dz = Math.sin(t); dy = Math.sin(t + r0) * tilt; v = i % 3 ? 10 : 5.5; } else if (s === 2) { const t = i / N * TAU; dx = Math.cos(t) * Math.cos(r0); dz = Math.cos(t) * Math.sin(r0); dy = Math.sin(t); v = 6 + 4.4 * Math.abs(Math.cos(t * 2.5)); if (i % 5 === 0) { v = 1.6; c = C[1]; } } else if (s === 3) v = rnd(6, 11);
      G.FX.add({ x, y, z, vx: dx * v, vy: dy * v + 1, vz: dz * v, life: s === 3 ? rnd(1.9, 2.9) : rnd(1.1, 1.9), size: rnd(.12, .18), color: c, a: 1, em: 3.2, grav: s === 3 ? 4.2 : 2.6, drag: 1.7, grow: -.6, light: 240 });
    }
    G.A.at('burst', x, y, z, { far: 160 });
  }

  /* 竹筏：浮在水面，騎乘時由玩家划槳 */
  up_raft(e, dt, P) {
    const W = G.W; let level = -1; for (let i = 1; i >= -1; i--) { const Y = Math.floor(e.y + .25) + i, id = W.get(Math.floor(e.x), Y, Math.floor(e.z)); if (Core.data.kind[id] === 1 || Core.data.kind[id] === 3) { level = Y + .82; break; } }
    const rid = P.riding === e, on = level >= 0; if (rid) { const I = P.in; e.turn = (e.turn || 0) + ((-I.x * 1.7) - (e.turn || 0)) * Math.min(1, dt * 4); const t = on ? 7.4 * Math.max(-.45, I.z) * (P.sprintKey ? 1.25 : 1) : I.z * .8, fx = -Math.sin(e.yaw), fz = -Math.cos(e.yaw); e.vx += fx * t * dt; e.vz += fz * t * dt; e.row = (e.row || 0) + dt * Math.abs(I.z) * 3.2; if (on && I.z && Math.floor(e.row / Math.PI) !== e.rowN) { e.rowN = Math.floor(e.row / Math.PI); G.A.at('row', e.x, e.y, e.z, { vol: .6 }); } } else e.turn = (e.turn || 0) * Math.max(0, 1 - dt * 3);
    e.yaw += e.turn * dt; if (rid) P.yaw += e.turn * dt;
    if (on) { e.vy += ((level + Math.sin(e.t * 1.6 + e.id) * .035 - .1 - e.y) * 16 - e.vy * 4) * dt; const f = Math.max(0, 1 - dt * .95), rx = Math.cos(e.yaw), rz = -Math.sin(e.yaw), side = (e.vx * rx + e.vz * rz) * Math.min(1, dt * 2.4); e.vx = (e.vx - rx * side) * f; e.vz = (e.vz - rz * side) * f; } else { e.vy -= 22 * dt; if (e.onGround) this.halt(e, dt); }
    const sp = Math.hypot(e.vx, e.vz); W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 0); if (e.hitY) e.vy = 0; if (e.hitX) e.vx *= -.25; if (e.hitZ) e.vz *= -.25;
    if (on && sp > 1.6 && Math.random() < dt * sp * 5) G.FX.add({ x: e.x + Math.sin(e.yaw) * 1 + rnd(-.6, .6), y: level + .03, z: e.z + Math.cos(e.yaw) * 1 + rnd(-.6, .6), vy: rnd(.2, .7), life: rnd(.5, 1), size: rnd(.06, .13), color: [.86, .96, 1], a: .6, grow: 1, grav: 1.6 });
    if (rid) { P.x = e.x; P.z = e.z; P.y = e.y + .32; P.vx = P.vy = P.vz = 0; P.onGround = true; P.fallV = 0; if (P.crouch) P.unride(); }
  }
  up_basket(e, dt) { this.physics(e, dt, { g: 18, float: .9, sink: .4 }); this.halt(e, dt); if (Math.random() < dt * 3) G.FX.add({ x: e.x + rnd(-.3, .3), y: e.y + rnd(.2, .9), z: e.z + rnd(-.3, .3), vy: .5, life: 1.4, size: .05, color: [1, .82, .45], a: .9, em: 1.4 }); }

  /* 釣魚浮標 */
  up_bob(e, dt, P) {
    if (P.dead || !P.heldItem() || !P.heldItem().rod || Math.hypot(P.x - e.x, P.z - e.z) > 20 || P.bob !== e) { e.dead = true; if (P.bob === e) P.bob = null; return; }
    const W = G.W, f = W.fluidAt(e.x, e.y + .05, e.z); if (!f) { e.vy -= 17 * dt; W.move(e, e.vx * dt, e.vy * dt, e.vz * dt, 0); if (e.onGround) { this.halt(e, dt); } e.wet = false; return; }
    if (!e.wet) { e.wet = true; e.bite = rnd(4, 13) * (G.rain > .3 ? .55 : 1); e.vx = e.vz = 0; e.vy *= .1; G.FX.splash(e.x, e.y + .1, e.z, 8); G.A.at('plop', e.x, e.y, e.z); }
    const lv = Math.floor(e.y + .05) + .82; e.bite -= dt; const sunk = e.bite < 0 && e.bite > -1.25; e.vy += ((lv - .02 + Math.sin(e.t * 2.4) * .025 - (sunk ? .3 : 0) - e.y) * 30 - e.vy * 6) * dt; e.y += e.vy * dt;
    if (e.bite < 1.6 && e.bite > 0 && Math.random() < dt * 20) { const a = e.t * 3, r = e.bite * 1.6; G.FX.add({ x: e.x + Math.cos(a) * r, y: lv + .03, z: e.z + Math.sin(a) * r, life: .5, size: .05, color: [.9, 1, 1], a: .7, grow: 1 }); }
    if (sunk && !e.rang) { e.rang = true; G.A.at('bite', e.x, e.y, e.z); G.FX.splash(e.x, lv, e.z, 12); } if (e.bite < -1.25) { e.rang = false; e.bite = rnd(4, 12); }
  }
  reel(e, P) {
    const ok = e.bite < 0 && e.bite > -1.25; e.dead = true; P.bob = null; G.A.at('reel', P.x, P.y + 1, P.z); if (!ok) return false; const r = Math.random(), k = r < .72 ? 'raw_fish' : r < .8 ? 'seagrass' : r < .86 ? 'raw_copper' : r < .91 ? 'bamboo' : r < .95 ? 'coral_red' : r < .985 ? 'jade' : 'dawn';
    const dx = P.x - e.x, dy = P.y - e.y, dz = P.z - e.z; this.item(e.x, e.y + .3, e.z, k, 1, { vx: dx * 1.1, vy: dy * 1.1 + 6.4, vz: dz * 1.1, wait: .3 }); G.FX.splash(e.x, e.y + .2, e.z, 16); if (G.onEvent) G.onEvent('fish', k); return true;
  }

  /* 射線打生物 */
  rayMob(ox, oy, oz, dx, dy, dz, max, pad = .08, any) {
    let best = null; for (const e of this.list) {
      if (e.dead || !(e.type === 'mob' || (any && (e.type === 'raft' || e.type === 'basket')))) continue; let t0 = 0, t1 = max, ok = true;
      for (const [o, d, lo, hi] of [[ox, dx, e.x - e.hw - pad, e.x + e.hw + pad], [oy, dy, e.y - pad, e.y + e.h + pad], [oz, dz, e.z - e.hw - pad, e.z + e.hw + pad]]) { if (Math.abs(d) < 1e-9) { if (o < lo || o > hi) { ok = false; break; } continue; } let a = (lo - o) / d, b = (hi - o) / d; if (a > b) { const s = a; a = b; b = s; } t0 = Math.max(t0, a); t1 = Math.min(t1, b); if (t0 > t1) { ok = false; break; } }
      if (ok && (!best || t0 < best.t)) best = { e, t: t0 };
    } return best;
  }
  blocked(x, y, z, boxes) { const P = G.P, L = this.list; for (const b of boxes) { const x0 = x + b[0] / 16, y0 = y + b[1] / 16, z0 = z + b[2] / 16, x1 = x + b[3] / 16, y1 = y + b[4] / 16, z1 = z + b[5] / 16, hit = e => e.x + e.hw > x0 + .001 && e.x - e.hw < x1 - .001 && e.y + e.h > y0 + .001 && e.y < y1 - .001 && e.z + e.hw > z0 + .001 && e.z - e.hw < z1 - .001; if (hit(P)) return true; for (const e of L) if (!e.dead && (e.type === 'mob' || e.type === 'raft') && hit(e)) return true; } return false; }

  /* ───────── 生成 ───────── */
  ground(x, z) { const W = G.W, D = Core.data; for (let y = Core.H - 1; y > 1; y--) { const id = W.get(x, y, z); if (!id) continue; if (D.kind[id]) return [y, id, true]; if (!D.solid[id] || D.leaf[id] || Core.blocks[id].wood || Core.blocks[id].base === 'bamboo') continue; return [y, id, false]; } return [0, 0, false]; }
  spawn(first) {
    const W = G.W, P = G.P, B = Core.B, D = Core.data; let nA = 0, nF = 0, nE = 0, nT = 0; for (const e of this.list) if (e.type === 'mob') { if (e.k.foe) nE++; else if (e.kind === 'fish') nF++; else if (e.kind === 'turtle') nT++; else if (!e.tame) nA++; } this.counts = { nA, nF, nE, nT };
    const at = (r0, r1) => { const a = rnd(0, TAU), r = rnd(r0, r1), x = Math.floor(P.x + Math.cos(a) * r), z = Math.floor(P.z + Math.sin(a) * r); return W.lit(x, z) ? [x, z, r] : null; }, lo = first ? 9 : 28;
    if (nA < 13 && (first || Math.random() < .35)) { const p = at(lo, 62); if (p) { const [y, id, wet] = this.ground(p[0], p[1]); if (!wet && (id === B.grass || id === B.snowgrass || id === B.soil || id === B.mossrock || id === B.basalt)) { const T = FAUNA[Core.BIOMES[W.biome(p[0], p[1])].key]; if (T && T.length) this.herd(pick(T), p[0], y + 1, p[1]); } } }
    if (nT < 3 && (first || Math.random() < .1)) { const p = at(lo, 58); if (p) { const [y, id, wet] = this.ground(p[0], p[1]); if (!wet && id === B.sand && y <= Core.SEA + 3) this.herd('turtle', p[0], y + 1, p[1]); } }
    if (nF < 14 && (first || Math.random() < .5)) { const p = at(first ? 5 : 12, 40); if (p) { const [y, , wet] = this.ground(p[0], p[1]); if (wet && D.kind[W.get(p[0], y, p[1])] === 1) { let b = y; while (b > 1 && D.kind[W.get(p[0], b - 1, p[1])] === 1) b--; if (y - b >= 1) { const v = Math.random() * 3 | 0, n = 3 + (Math.random() * 3 | 0), fy = b + Math.random() * (y - b); for (let i = 0; i < n; i++) this.mob('fish', p[0] + rnd(.2, .8), fy + rnd(0, .4), p[1] + rnd(.2, .8), { vr: v }); } } } }
    if (!first && G.monsters && !P.dead) {
      const night = G.env.night > .6, day = G.day, cap = night ? Math.min(9, 2 + day * 1.5) : 5; if (nE < cap) for (let i = 0; i < 3; i++) {
        const p = at(17, 42); if (!p || G.safeAt(p[0], p[1])) continue; const [gy, , wet] = this.ground(p[0], p[1]); let y, cave = false;
        if (P.y < gy - 5 || Math.random() < .35 || !night) { cave = true; y = Math.floor(P.y) + (Math.random() * 18 | 0) - 9; let n = 0; while (n < 10 && y > 2 && !D.solid[W.get(p[0], y - 1, p[1])]) { y--; n++; } if (y >= gy - 1) continue; } else { if (wet) continue; y = gy + 1; }
        if (!D.solid[W.get(p[0], y - 1, p[1])] || D.solid[W.get(p[0], y, p[1])] || D.solid[W.get(p[0], y + 1, p[1])] || D.kind[W.get(p[0], y, p[1])]) continue; const l = W.light(p[0], y, p[1]); if ((l & 15) > 4 || (cave && (l >> 4) > 3)) continue; if (Math.abs(y - P.y) > 24) continue;
        const kind = cave ? (Math.random() < .66 ? 'crab' : Math.random() < .55 ? 'wisp' : 'wraith') : Math.random() < (day > 2 ? .24 : .08) ? 'wisp' : 'wraith'; this.mob(kind, p[0] + .5, y + (kind === 'wisp' ? .8 : .02), p[1] + .5); break;
      }
    }
    for (const e of this.list) if (e.type === 'mob' && e.k.foe && (e.d > 62 || (!G.monsters && e.t > 1))) e.dead = true;
  }
  herd(kind, x, y, z) {
    const [a, b] = MOBS[kind].group, n = a + (Math.random() * (b - a + 1) | 0); for (let i = 0; i < n; i++) { const X = x + (i ? Math.round(rnd(-3, 3)) : 0), Z = z + (i ? Math.round(rnd(-3, 3)) : 0); if (!G.W.lit(X, Z)) continue; const [gy, , wet] = this.ground(X, Z); if (wet || Math.abs(gy + 1 - y) > 3) continue; const e = this.mob(kind, X + .5, gy + 1.02, Z + .5, i > 1 && Math.random() < .35 && (kind === 'deer' || kind === 'boar') ? { age: .3 } : null); if (G.W.overlaps(e.x - e.hw, e.y, e.z - e.hw, e.x + e.hw, e.y + e.h, e.z + e.hw)) e.dead = true; }
  }

  /* ───────── 環境粒子：火把、螢火蟲、落櫻、岩漿泡、溫泉霧 ───────── */
  ambient(dt) {
    const W = G.W, P = G.P, B = Core.B, D = Core.data, px = Math.floor(P.x), py = Math.floor(P.y + 1), pz = Math.floor(P.z); this.ambT += dt; const N = Math.min(700, 15000 * dt | 0), full = G.set.particles;
    for (let i = 0; i < N * full; i++) {
      const x = px + (Math.random() * 29 | 0) - 14, y = py + (Math.random() * 19 | 0) - 9, z = pz + (Math.random() * 29 | 0) - 14, id = W.get(x, y, z); if (!id) continue; const d = Core.blocks[id];
      if (d.flame) { let [a, b, c] = d.flame; if (d.wall && d.dir !== 2) { const q = d.dir === 3 ? [16 - a, 16 - c] : d.dir === 0 ? [c, 16 - a] : [16 - c, a]; a = q[0]; c = q[1]; } const fx = x + a / 16, fy = y + b / 16, fz = z + c / 16; G.FX.add({ x: fx + rnd(-.03, .03), y: fy, z: fz + rnd(-.03, .03), vy: rnd(.3, .7), life: rnd(.35, .7), size: rnd(.05, .085), color: [1, .62, .2], a: .95, em: 2.4, grow: -.6 }); if (Math.random() < .3) G.FX.add({ x: fx, y: fy + .1, z: fz, vy: rnd(.4, .8), vx: rnd(-.1, .1), life: rnd(.8, 1.5), size: .06, color: [.32, .3, .3], a: .3, grow: 1.4 }); }
      else if (d.kiln === 1) { const v = Core.DIRS[d.dir]; G.FX.add({ x: x + .5 + v[0] * .54 + rnd(-.2, .2) * Math.abs(v[1]), y: y + rnd(.15, .4), z: z + .5 + v[1] * .54 + rnd(-.2, .2) * Math.abs(v[0]), vy: rnd(.3, .8), life: rnd(.3, .6), size: .06, color: [1, .55, .18], a: .9, em: 2 }); G.FX.add({ x: x + .5, y: y + 1.05, z: z + .4, vy: rnd(.5, .9), life: rnd(1, 2), size: .12, color: [.5, .48, .48], a: .3, grow: 1.5 }); }
      else if (D.kind[id] === 2 && !W.get(x, y + 1, z)) { if (Math.random() < .25) G.FX.add({ x: x + Math.random(), y: y + .95, z: z + Math.random(), vx: rnd(-.5, .5), vy: rnd(1, 3), vz: rnd(-.5, .5), life: rnd(.5, 1), size: rnd(.04, .08), color: [1, .5, .14], a: 1, em: 2.4, grav: 6 }); }
      else if (id === B.spring && !W.get(x, y + 1, z)) { if (Math.random() < .5) G.FX.add({ x: x + Math.random(), y: y + .95, z: z + Math.random(), vx: rnd(-.1, .1), vy: rnd(.25, .6), vz: rnd(-.1, .1), life: rnd(2, 3.6), size: rnd(.22, .4), color: [.93, .97, .97], a: .2, grow: 1.4 }); }
      else if (id === B.cherry_leaves) { if (Math.random() < .05 && !W.get(x, y - 1, z)) G.FX.add({ x: x + Math.random(), y: y - .02, z: z + Math.random(), vx: rnd(.1, .5), vy: -.55, vz: rnd(-.3, .3), life: rnd(5, 9), size: rnd(.035, .055), color: pick([[1, .74, .83], [1, .85, .9], [.98, .66, .78]]), layer: -2, a: 1, vr: rnd(-2, 2), hit: true, fade: false, on: (p, q) => { p.vx += Math.sin(p.t * 2 + p.life * 9) * q * .9; p.vy = -.55 + Math.sin(p.t * 3) * .2; } }); }
      else if (id === B.camphor_leaves || id === B.cypress_leaves) { if (Math.random() < .004 && !W.get(x, y - 1, z)) G.FX.add({ x: x + Math.random(), y: y - .02, z: z + Math.random(), vx: rnd(.1, .4), vy: -.7, vz: rnd(-.2, .2), life: rnd(4, 7), size: .045, color: id === B.camphor_leaves ? pick([[.62, .66, .24], [.72, .5, .22]]) : [.34, .46, .28], layer: -2, vr: rnd(-2, 2), hit: true, fade: false }); }
      else if (id === B.dawn_ore || id === B.crystal || id === B.dawn_lamp || id === B.beacon_lit) { if (Math.random() < .22) G.FX.add({ x: x + rnd(-.1, 1.1), y: y + rnd(0, 1.1), z: z + rnd(-.1, 1.1), vy: rnd(.1, .4), life: rnd(.8, 1.8), size: rnd(.025, .05), color: [1, .78, .5], a: .9, em: 2.2 }); }
      else if (id === B.glowcap && Math.random() < .1) G.FX.add({ x: x + Math.random(), y: y + rnd(.3, .8), z: z + Math.random(), vy: rnd(.05, .25), life: rnd(1.2, 2.4), size: .03, color: [.4, 1, .8], a: .8, em: 1.6 });
    }
    // 螢火蟲：夜晚的草地與水邊
    if (G.env.night > .6 && G.rain < .2 && Math.random() < dt * 9 * full) { const x = px + rnd(-18, 18), z = pz + rnd(-18, 18), X = Math.floor(x), Z = Math.floor(z), bk = W.lit(X, Z) && Core.BIOMES[W.biome(X, Z)].key; if (['meadow', 'camphor', 'bamboo', 'river', 'tea', 'cherry'].includes(bk)) { const [y, , wet] = this.ground(X, Z); if (!wet && Math.abs(y - py) < 12) G.FX.add({ x, y: y + rnd(1.2, 3), z, life: rnd(4, 8), size: .045, color: [.78, 1, .32], a: 1, em: 3, light: 0, on: (p, q) => { p.vx = Math.sin(p.t * .9 + p.life * 5) * .5; p.vz = Math.cos(p.t * .7 + p.life * 7) * .5; p.vy = Math.sin(p.t * 1.3 + p.life) * .22; p.em = 3.4 * Math.pow(Math.max(0, Math.sin(p.t * 2.1 + p.life * 3)), 2); p.a = Math.min(1, p.em); } }); } }
    // 水中氣泡
    if (P.eyeFluid === 1 && Math.random() < dt * 5) G.FX.add({ x: P.x + rnd(-6, 6), y: P.y + rnd(-1, 3), z: P.z + rnd(-6, 6), vy: rnd(.3, .9), life: rnd(1, 2.4), size: rnd(.015, .04), color: [.8, .96, 1], a: .5 });
  }

  /* ───────── 繪製 ───────── */
  pose(e) {
    const k = e.k, w = e.walk, a = e.amp, s = Math.sin, t = e.t; switch (e.kind) {
      case 'deer': case 'boar': case 'bear': { const A = s(w) * a * .75, gr = e.head; return { fl: [A, 0, 0], br: [A, 0, 0], fr: [-A, 0, 0], bl: [-A, 0, 0], body: [0, 0, s(w) * a * .03, 0, Math.abs(s(w)) * a * .5, 0], head: [(e.kind === 'deer' ? -1.15 : -.5) * gr + s(t * 1.3 + e.id) * .05 + (gr > .5 ? s(t * 5) * .06 : 0) + (e.atk > 0 ? .5 : 0), e.headY + s(t * .5 + e.id) * .22 * (1 - gr), 0, 0, (e.kind === 'deer' ? -2.4 : -1) * gr + Math.abs(s(w)) * a * .4, 0] }; }
      case 'magpie': { if (e.air) { const f = s(w) * .95; return { wl: [0, .1, -f - .1], wr: [0, -.1, f + .1], legs: [1.2, 0, 0], tail: [.08 + s(w) * .05, 0, 0], head: [.1, 0, 0] }; } const h = Math.abs(s(w * 1.4)) * a * 1.2; return { wl: [0, -1.2, -.25, .9, 0, 1], wr: [0, 1.2, .25, -.9, 0, 1], body: [.18, 0, 0, 0, h, 0], head: [s(t * 2.1 + e.id) > .82 ? -.7 : 0, e.headY, 0, 0, h, 0], tail: [-.12 + s(t * 2 + e.id) * .08, 0, 0, 0, h, 0], legs: [0, 0, 0, 0, h * .6, 0] }; }
      case 'turtle': { const f = s(w) * (e.inFluid ? .55 : .3); return { fl: [0, f, e.inFluid ? s(w + .8) * .5 : 0], fr: [0, -f, e.inFluid ? -s(w + .8) * .5 : 0], bl: [0, -f * .6, 0], br: [0, f * .6, 0], head: [0, s(t * .7 + e.id) * .25, 0] }; }
      case 'fish': return { tail: [0, s(t * 9 + e.id) * .5, 0], body: [0, s(t * 9 + e.id + 1.2) * .1, 0] };
      case 'wraith': { const up = e.atk > 0 ? 1.9 : e.alert > 0 ? .95 : .18, h = s(t * 1.9 + e.id) * .9; return { hood: [.08 + s(t * 1.1) * .05, s(t * .8 + e.id) * .16, 0, 0, h, 0], torso: [.05, 0, 0, 0, h, 0], w1: [.25 + s(t * 2.3) * .25 + a * .4, 0, .06, 0, h, 0], w2: [.3 + s(t * 2 + 1) * .25 + a * .4, 0, 0, 0, h, 0], w3: [.25 + s(t * 2.6 + 2) * .25 + a * .4, 0, -.06, 0, h, 0], al: [up + s(t * 1.7) * .1, 0, .08, 0, h, 0], ar: [up + s(t * 1.7 + 1.4) * .1, 0, -.08, 0, h, 0] }; }
      case 'crab': { const L = i => s(w * 1.3 + i * 2.1) * .35 * a, c = e.atk > 0 ? .9 : s(t * 1.6 + e.id) * .08 + (e.alert > 0 ? .35 : 0); return { l1: [0, L(0) - .3, L(1) * .5], l2: [0, L(1), L(2) * .5], l3: [0, L(2) + .3, L(0) * .5], r1: [0, L(1) + .3, L(2) * .5], r2: [0, L(2), L(0) * .5], r3: [0, L(0) - .3, L(1) * .5], cl: [c, .18, 0], cr: [c, -.18, 0], shell: [0, 0, s(w * 1.3) * .04 * a, 0, Math.abs(s(w * 1.3)) * a * .4, 0], eyes: [s(t * 2 + e.id) * .1, 0, 0] }; }
      case 'wisp': return { core: [0, s(t * 1.2) * .3, s(t * 1.7) * .12, 0, s(t * 2.4) * .5, 0], ring: [0, t * 2.2, s(t) * .2], ring2: [0, -t * 3.1, 0] };
    } return {};
  }
  draw(cam, F) {
    const b = this.batch, M = this.models; b.reset(); M.length = 0; this.lights.length = 0; const LT = this.lights, far = G.fogEnd;
    for (const f of this.flash) LT.push([f[0], f[1], f[2], f[3] * Math.min(1, f[4] * 5), 0]);
    for (const e of this.list) {
      const x = e.x - cam.x, y = e.y - cam.y, z = e.z - cam.z, d = Math.hypot(x, y, z); if (d > far + 10 && e.type !== 'sky' && e.type !== 'rocket') continue; if (d > 9 && x * F[0] + (y + e.h / 2) * F[1] + z * F[2] < d * .12) continue; const hurt = e.hurtT > 0 ? Math.min(1, e.hurtT * 3) : 0;
      switch (e.type) {
        case 'mob': { const s = (e.kind === 'fish' ? .055 : 1 / 16) * (.5 + .5 * e.age), nm = e.kind === 'fish' ? 'fish' + e.vr : e.kind, up = e.kind === 'wraith' || e.kind === 'wisp', roll = e.kind === 'fish' && e.flop > 0 ? 1.5 : 0, pit = e.air ? Math.max(-.5, Math.min(.5, e.vy * .07)) : e.inFluid && (e.kind === 'fish' || e.kind === 'turtle') ? Math.max(-.6, Math.min(.6, e.vy * .3)) : 0; const m = X34.base(x, y, z, e.yaw, s, pit, roll); b.model(Models[nm], m, this.pose(e), e.sky, e.blk, hurt, up && e.charge ? 1 + e.charge * 1.6 : 1); if (e.kind === 'wisp') LT.push([e.x, e.y + .5, e.z, 6.5 + (e.charge || 0) * 3, d]); break; }
        case 'item': { const it = Items.I[e.key], bob = e.y + .16 + Math.sin(e.t * 2.4 + e.spin) * .05 - cam.y, r = e.t * 1.3 + e.spin, n = e.n > 24 ? 3 : e.n > 1 ? 2 : 1; for (let i = 0; i < n; i++) { const o = i * .09; if (it.block) M.push({ id: it.block, m: M4.trs(x + o, bob + .06 + o * .6, z + o * .5, r, 0, 0, .27), sky: e.sky, blk: e.blk }); else { let m = X34.base(x + o, bob + .1 + o * .6, z + o * .5, r, .025); if (it.rot) m = X34.mul(m, 0, 0, 0, 0, 0, it.rot[2]); b.boxes(m, it.boxes, e.sky, e.blk); } } break; }
        case 'fall': M.push({ id: e.block, m: M4.trs(x, y + .5, z, 0, 0, 0, 1), sky: e.sky, blk: e.blk }); break;
        case 'arrow': b.boxes(X34.base(x, y, z, e.yaw, 1 / 22, e.pitch || 0), Models.arrow, e.sky, e.blk); break;
        case 'fire': b.boxes(X34.base(x, y, z, e.yaw, 1 / 16, e.pitch, e.t * 9), Models.fire, 1, 1); LT.push([e.x, e.y, e.z, 6, d]); break;
        case 'primed': { const p = 1 + Math.max(0, .25 - e.fuse) * .5, f = Math.sin(e.fuse * e.fuse * 9) > 0; M.push({ id: Core.B.cracker, m: M4.trs(x, y + .5 * p, z, e.yaw, 0, 0, p), sky: f ? 1 : e.sky, blk: f ? 1 : e.blk }); LT.push([e.x, e.y + 1, e.z, 5, d]); break; }
        case 'sky': b.boxes(X34.base(x, y + .55, z, e.yaw, .068, Math.sin(e.t * 1.1) * .05, Math.cos(e.t * .9) * .05), Items.SKY_LANTERN, 1, 1, 0, .8 + .2 * Math.sin(e.t * 7 + e.id)); LT.push([e.x, e.y, e.z, 9, d]); break;
        case 'rocket': b.boxes(X34.base(x, y, z, e.yaw, 1 / 16), Models.rocket, 1, 1); LT.push([e.x, e.y, e.z, 7, d]); break;
        case 'raft': { const tip = Math.sin(e.t * 1.5 + e.id) * .02; b.boxes(X34.base(x, y, z, e.yaw, 1 / 16, tip - Math.min(.06, Math.hypot(e.vx, e.vz) * .008), Math.cos(e.t * 1.2) * .02 + (e.turn || 0) * .03), Models.raft, e.sky, e.blk); LT.push([e.x - Math.sin(e.yaw) * .85, e.y + .8, e.z - Math.cos(e.yaw) * .85, 7, d]); break; }
        case 'basket': b.boxes(X34.base(x, y + Math.sin(e.t * 2) * .03, z, e.yaw, 1 / 16), Models.basket, e.sky, Math.max(.6, e.blk)); break;
        case 'bob': { b.boxes(X34.base(x, y, z, 0, 1 / 16), [[0, 1.2, 0, 2.4, 2, 2.4, '#e0402c', {}], [0, -.4, 0, 2, 1.4, 2, '#f6f3ea', {}]], e.sky, e.blk); const h = G.P.rodTip || [G.P.x, G.P.y + 1.4, G.P.z], q = [h[0] - e.x, h[1] - e.y - .1, h[2] - e.z], N = 14; let p0 = [x, y + .1, z]; for (let i = 1; i <= N; i++) { const u = i / N, p1 = [x + q[0] * u, y + .1 + q[1] * u - Math.sin(u * Math.PI) * Math.max(0, .55 - Math.abs(q[1]) * .1), z + q[2] * u], v = [p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]], l = Math.hypot(...v) || 1; b.box(X34.base((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2, (p0[2] + p1[2]) / 2, Math.atan2(-v[0], -v[2]), 1, Math.asin(v[1] / l)), [0, 0, 0, .012, .012, l, '#f3efe2', {}], e.sky, e.blk); p0 = p1; } break; }
      }
    }
  }
  /* 存檔：只留下玩家在意的實體 */
  save() { return this.list.filter(e => !e.dead && (e.type === 'raft' || e.type === 'basket' || (e.type === 'mob' && e.keep) || (e.type === 'item' && e.t < 200))).map(e => { const o = { type: e.type, x: +e.x.toFixed(2), y: +e.y.toFixed(2), z: +e.z.toFixed(2), yaw: +e.yaw.toFixed(2) }; for (const k of ['kind', 'hp', 'age', 'tame', 'keep', 'home', 'key', 'n', 'dur', 'inv', 'vr']) if (e[k] !== undefined) o[k] = e[k]; return o; }); }
  load(L) { for (const o of L || []) { if (o.type === 'mob') { if (MOBS[o.kind]) this.mob(o.kind, o.x, o.y, o.z, o); } else if (o.type === 'raft') this.raft(o.x, o.y, o.z, o.yaw); else if (o.type === 'basket') this.basket(o.x, o.y, o.z, o.inv); else if (o.type === 'item') this.item(o.x, o.y, o.z, o.key, o.n, { dur: o.dur, vx: 0, vy: 0, vz: 0 }); } }
  raft(x, y, z, yaw) { return this.add({ type: 'raft', x, y, z, yaw, hw: .82, h: .32 }); }
  basket(x, y, z, inv) { return this.add({ type: 'basket', x, y, z, inv, hw: .34, h: .8 }); }
}
