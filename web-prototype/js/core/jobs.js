/* 方嶼 — 背景工作：Worker 內的任務處理與主執行緒的工作池 */
function makeJobHandler(C) {
  'use strict';
  let gen = null, build = null, seed = null;
  return function (m) {
    if (m.t === 'init') { if (seed !== m.seed) { seed = m.seed; gen = C.createGen(seed); } build = build || C.makeChunkBuilder(); return null; }
    if (m.t === 'gen') {
      const r = gen.generate(m.cx, m.cz);
      return { msg: { job: m.job, bl: r.bl, gt: r.gt, ft: r.ft, bio: r.bio }, transfer: [r.bl.buffer, r.gt.buffer, r.ft.buffer, r.bio.buffer] };
    }
    if (m.t === 'mesh') {
      const r = build(m.nine, m.gt, m.ft, m.cx, m.cz), tr = [m.nine.buffer, r.light.buffer];
      for (const s of r.secs) if (s) tr.push(s.data.buffer);
      return { msg: { job: m.job, light: r.light, secs: r.secs, nine: m.nine }, transfer: tr };
    }
    return null;
  };
}

class JobPool {
  constructor(Core) {
    this.cbs = new Map(); this.next = 1; this.workers = []; this.inline = null; this.queue = [];
    const n = Math.max(2, Math.min(5, (navigator.hardwareConcurrency || 4) - 2));
    const src = `'use strict';const C={};(${defineBlocks})(C);(${defineNoise})(C);(${defineWorldgen})(C);(${defineLight})(C);(${defineMesher})(C);` +
      `const h=(${makeJobHandler})(C);self.onmessage=e=>{const r=h(e.data);if(r)self.postMessage(r.msg,r.transfer)};`;
    try {
      const url = URL.createObjectURL(new Blob([src], { type: 'text/javascript' }));
      for (let i = 0; i < n; i++) {
        const w = new Worker(url), slot = { w, busy: 0 };
        w.onmessage = e => { slot.busy--; this._done(e.data); };
        w.onerror = e => { console.warn('Worker 無法使用，改在主執行緒計算', e.message); this._fallback(Core); };
        this.workers.push(slot);
      }
    } catch (e) { this._fallback(Core); }
  }
  _fallback(Core) {
    if (this.inline) return;
    for (const s of this.workers) s.w.terminate();
    this.workers = []; this.inline = makeJobHandler(Core);
    if (this.seed !== undefined) this.inline({ t: 'init', seed: this.seed });
    if (this.onReset) this.onReset();
  }
  init(seed) {
    this.seed = seed; this.cbs.clear(); this.queue.length = 0;
    if (this.inline) this.inline({ t: 'init', seed }); else for (const s of this.workers) s.w.postMessage({ t: 'init', seed });
  }
  free() {
    if (this.inline) return Math.max(0, 2 - this.queue.length);
    let f = 0; for (const s of this.workers) f += Math.max(0, 2 - s.busy); return f;
  }
  post(msg, transfer, cb) {
    msg.job = this.next++; this.cbs.set(msg.job, cb);
    if (this.inline) { this.queue.push(msg); return; }
    let best = this.workers[0]; for (const s of this.workers) if (s.busy < best.busy) best = s;
    best.busy++; best.w.postMessage(msg, transfer);
  }
  /* 沒有 Worker 時，每幀在主執行緒處理一件 */
  pump() {
    if (!this.inline || !this.queue.length) return;
    const r = this.inline(this.queue.shift()); if (r) this._done(r.msg);
  }
  _done(m) { const cb = this.cbs.get(m.job); this.cbs.delete(m.job); if (cb) cb(m); }
}
