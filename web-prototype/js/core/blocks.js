/* 方嶼 — 方塊登錄表
 * 這個檔案由主執行緒與 Worker 共用（Worker 以 Function.toString() 取得原始碼），
 * 所以整份邏輯包在單一函式裡，不可引用外部變數。 */
function defineBlocks(C) {
  'use strict';
  C.H = 160;          // 世界高度
  C.SEA = 48;         // 海平面（最上層水方塊的 y）
  C.NSEC = C.H / 16;  // 每個區塊的段數

  const RT = C.RT = { NONE: 0, CUBE: 1, LEAVES: 2, CROSS: 3, LIQUID: 4, MODEL: 5, GLASS: 6, FENCE: 7 };
  const texNames = C.texNames = [];
  const texIndex = C.texIndex = Object.create(null);
  const T = C.T = n => {
    if (texIndex[n] === undefined) { texIndex[n] = texNames.length; texNames.push(n); }
    return texIndex[n];
  };
  const blocks = C.blocks = [];
  const B = C.B = Object.create(null);

  // 方向：0 東(+X) 1 西(-X) 2 南(+Z) 3 北(-Z)
  C.DIRS = [[1, 0], [-1, 0], [0, 1], [0, -1]];
  C.DIR_SUFFIX = ['e', 'w', 's', 'n'];
  const DIR_FACE = [0, 1, 4, 5];

  const DEF = {
    rt: RT.CUBE, tex: 'stone', opq: true, solid: true, lo: 15, emit: 0, glow: 0,
    hard: 1, tool: null, tier: 0, snd: 'stone', tint: 0, sway: 0, boxes: null, cross: null, cut: false,
    repl: false, plant: null, item: true, fall: false, wet: false, climb: false, dir: -1, stack: 99, cat: 'nature'
  };
  function def(key, name, o) {
    const d = Object.assign({}, DEF, o);
    d.id = blocks.length; d.key = key; d.name = name;
    if (!d.base) d.base = key; else d.item = false;
    blocks.push(d); B[key] = d.id;
    return d.id;
  }
  // 以「朝南」為基準旋轉模型
  function rot(boxes, dir) {
    return boxes.map(b => {
      const [x0, y0, z0, x1, y1, z1, ...r] = b;
      if (dir === 2) return b;
      if (dir === 3) return [16 - x1, y0, 16 - z1, 16 - x0, y1, 16 - z0, ...r];
      if (dir === 0) return [z0, y0, 16 - x1, z1, y1, 16 - x0, ...r];
      return [16 - z1, y0, x0, 16 - z0, y1, x1, ...r];
    });
  }

  /* ───────── 自然地表 ───────── */
  def('air', '空氣', { rt: RT.NONE, opq: false, solid: false, lo: 0, hard: 0, item: false, repl: true });
  def('grass', '草地', { tex: { t: 'grass_top', b: 'soil', s: 'grass_side' }, tint: 1, hard: .7, tool: 'shovel', snd: 'grass', drop: 'soil' });
  def('soil', '土壤', { tex: 'soil', hard: .6, tool: 'shovel', snd: 'soil' });
  def('farm', '耕地', { tex: { t: 'farm_dry', b: 'soil', s: 'soil' }, hard: .6, tool: 'shovel', snd: 'soil', drop: 'soil', item: false });
  def('farm_wet', '濕潤耕地', { tex: { t: 'farm_wet', b: 'soil', s: 'soil' }, hard: .6, tool: 'shovel', snd: 'soil', drop: 'soil', item: false });
  def('stone', '岩石', { tex: 'stone', hard: 4, tool: 'pick', tier: 1 });
  def('slate', '板岩', { tex: { t: 'slate_top', b: 'slate_top', s: 'slate' }, hard: 5.5, tool: 'pick', tier: 1 });
  def('marble', '大理石', { tex: 'marble', hard: 4.5, tool: 'pick', tier: 1 });
  def('basalt', '玄武岩', { tex: { t: 'basalt_top', b: 'basalt_top', s: 'basalt' }, hard: 5, tool: 'pick', tier: 1 });
  def('coralstone', '咾咕石', { tex: 'coralstone', hard: 3.2, tool: 'pick', tier: 1 });
  def('mossrock', '苔岩', { tex: 'mossrock', hard: 4, tool: 'pick', tier: 1 });
  def('sand', '白沙', { tex: 'sand', hard: .55, tool: 'shovel', snd: 'sand', fall: true });
  def('blacksand', '黑沙', { tex: 'blacksand', hard: .55, tool: 'shovel', snd: 'sand', fall: true });
  def('gravel', '礫石', { tex: 'gravel', hard: .7, tool: 'shovel', snd: 'gravel', fall: true });
  def('clay', '黏土', { tex: 'clay', hard: .75, tool: 'shovel', snd: 'soil' });
  def('snow', '積雪', { tex: 'snow', hard: .45, tool: 'shovel', snd: 'snow' });
  def('snowgrass', '覆雪草地', { tex: { t: 'snow', b: 'soil', s: 'snow_side' }, hard: .7, tool: 'shovel', snd: 'snow', drop: 'soil' });
  def('ice', '冰', { tex: 'ice', hard: .9, tool: 'pick', snd: 'glass' });
  def('core', '嶼心岩', { tex: 'core', hard: -1, item: false });

  /* ───────── 礦脈 ───────── */
  def('coal_ore', '煤層', { tex: 'coal_ore', hard: 4.5, tool: 'pick', tier: 1, drop: 'coal' });
  def('copper_ore', '銅礦脈', { tex: 'copper_ore', hard: 5, tool: 'pick', tier: 2, drop: 'raw_copper' });
  def('iron_ore', '鐵礦脈', { tex: 'iron_ore', hard: 5.5, tool: 'pick', tier: 2, drop: 'raw_iron' });
  def('sulfur_ore', '硫磺礦', { tex: 'sulfur_ore', hard: 4.5, tool: 'pick', tier: 2, drop: { k: 'sulfur', n: [1, 3] } });
  def('jade_ore', '玉石礦', { tex: 'jade_ore', hard: 7, tool: 'pick', tier: 4, drop: 'jade' });
  def('dawn_ore', '曦晶礦', { tex: 'dawn_ore', hard: 6.5, tool: 'pick', tier: 3, drop: { k: 'dawn', n: [1, 2] }, emit: 5 });

  /* ───────── 樹木 ───────── */
  const WOODS = C.WOODS = [['cypress', '檜木'], ['camphor', '樟木'], ['cherry', '櫻木'], ['palm', '椰木']];
  for (const [k, n] of WOODS) {
    const side = k + '_bark', top = k + '_rings';
    def(k + '_log', n, { tex: { t: top, b: top, s: side }, hard: 1.9, tool: 'axe', snd: 'wood', cat: 'nature', wood: true });
    def(k + '_log_x', n, { tex: [top, top, side, side, side, side], hard: 1.9, tool: 'axe', snd: 'wood', base: k + '_log', wood: true });
    def(k + '_log_z', n, { tex: [side, side, side, side, top, top], hard: 1.9, tool: 'axe', snd: 'wood', base: k + '_log', wood: true });
  }
  const leaf = (k, n, o) => def(k + '_leaves', n, Object.assign({
    rt: RT.LEAVES, tex: k + '_leaves', fluff: k + '_fluff', opq: false, lo: 1, hard: .25, tool: 'blade', snd: 'leaf', sway: 2
  }, o));
  leaf('cypress', '檜木葉', { drop: [{ k: 'cypress_sapling', p: .07 }, { k: 'stick', p: .06 }] });
  leaf('camphor', '樟樹葉', { tint: 2, drop: [{ k: 'camphor_sapling', p: .07 }, { k: 'aiyu', p: .06 }, { k: 'stick', p: .05 }] });
  leaf('cherry', '櫻花', { drop: [{ k: 'cherry_sapling', p: .07 }, { k: 'petals', p: .1 }] });
  leaf('palm', '椰葉', { drop: [{ k: 'coconut', p: .16 }, { k: 'fiber', p: .2 }] });

  def('bamboo', '竹子', { rt: RT.MODEL, tex: 'bamboo_stalk', opq: false, lo: 0, hard: .7, tool: 'axe', snd: 'wood', boxes: [[6, 0, 6, 10, 16, 10]], plant: 'soil', selfStack: true });
  def('bamboo_top', '竹梢', { rt: RT.MODEL, tex: 'bamboo_stalk', opq: false, lo: 0, hard: .5, tool: 'axe', snd: 'wood', boxes: [[6.5, 0, 6.5, 9.5, 16, 9.5]], cross: 'bamboo_leaf', crossScale: 1.7, sway: 1, plant: 'soil', selfStack: true, base: 'bamboo' });

  /* ───────── 花草 ───────── */
  const cross = (k, n, o) => def(k, n, Object.assign({
    rt: RT.CROSS, tex: k, opq: false, solid: false, lo: 0, hard: .05, snd: 'leaf', sway: 1, plant: 'soil', cut: true
  }, o));
  cross('tallgrass', '野草', { tint: 1, repl: true, drop: [{ k: 'fiber', p: .45 }, { k: 'rice_seed', p: .12 }] });
  cross('fern', '山蕨', { tint: 2, repl: true, drop: [{ k: 'fiber', p: .5 }] });
  cross('silvergrass', '芒草', { repl: true, tall: 1.35, drop: [{ k: 'fiber', n: [1, 2] }] });
  cross('lily', '野百合', {});
  cross('azalea', '杜鵑', {});
  cross('hydrangea', '繡球花', {});
  cross('daylily', '金針花', {});
  cross('mushroom', '野菇', { sway: 0, plant: 'any' });
  cross('glowcap', '螢菇', { sway: 0, plant: 'any', emit: 7, glow: 2 });
  cross('crystal', '曦晶簇', { sway: 0, plant: 'any', emit: 11, glow: 3, snd: 'glass', hard: .8, tool: 'pick', drop: { k: 'dawn', n: [1, 1] } });
  cross('wild_yam', '野地瓜', { drop: { k: 'yam', n: [1, 3] }, item: false });
  cross('cypress_sapling', '檜木苗', { grow: 'cypress' });
  cross('camphor_sapling', '樟樹苗', { grow: 'camphor' });
  cross('cherry_sapling', '櫻花苗', { grow: 'cherry' });
  def('petals', '落櫻', { rt: RT.MODEL, tex: 'petals', opq: false, solid: false, lo: 0, hard: .05, snd: 'leaf', boxes: [[0, 0, 0, 16, 1, 16]], cut: true, plant: 'any', repl: true, topOnly: true });
  def('teabush', '茶樹', { rt: RT.MODEL, tex: 'tea_leaves', opq: false, lo: 0, hard: .4, tool: 'axe', snd: 'leaf', boxes: [[1, 0, 1, 15, 11, 15]], cut: true, cross: 'tea_sprig', sway: 0, plant: 'soil' });
  def('teabush_cut', '採過的茶樹', { rt: RT.MODEL, tex: 'tea_leaves', opq: false, lo: 0, hard: .4, tool: 'axe', snd: 'leaf', boxes: [[1, 0, 1, 15, 9, 15]], cut: true, plant: 'soil', base: 'teabush' });
  for (let i = 0; i < 4; i++) def('yam_' + i, '地瓜苗', { rt: RT.CROSS, tex: 'yam_' + i, opq: false, solid: false, lo: 0, hard: .05, snd: 'leaf', sway: 1, plant: 'farm', cut: true, item: false, crop: 'yam', stage: i, noJit: true, drop: i === 3 ? { k: 'yam', n: [2, 4] } : 'yam' });
  for (let i = 0; i < 4; i++) def('rice_' + i, '稻苗', { rt: RT.CROSS, tex: 'rice_' + i, opq: false, solid: false, lo: 0, hard: .05, snd: 'leaf', sway: 1, plant: 'farm', cut: true, item: false, crop: 'rice', stage: i, noJit: true, drop: i === 3 ? [{ k: 'rice', n: [2, 3] }, { k: 'rice_seed', n: [1, 2] }] : 'rice_seed' });

  /* ───────── 水中 ───────── */
  const wet = { wet: true, lo: 1, plant: 'any', noJit: false };
  cross('seagrass', '海草', Object.assign({ drop: { k: 'fiber', p: .5 } }, wet));
  cross('coral_red', '紅珊瑚', Object.assign({ sway: 0 }, wet));
  cross('coral_gold', '金珊瑚', Object.assign({ sway: 0 }, wet));
  cross('coral_blue', '藍珊瑚', Object.assign({ sway: 0, emit: 4, glow: 1 }, wet));

  const liquid = (k, n, kind, level, o) => def(k, n, Object.assign({
    rt: RT.LIQUID, tex: k.split('_')[0], opq: false, solid: false, lo: 1, hard: -1, item: false, repl: true, snd: 'water', kind, level
  }, o));
  liquid('water', '水', 1, 0);
  for (let i = 1; i < 8; i++) liquid('water_' + i, '水', 1, i, { base: 'water' });
  liquid('water_f', '水', 1, 8, { base: 'water' });
  liquid('lava', '岩漿', 2, 0, { emit: 15, glow: 3 });
  for (let i = 1; i < 4; i++) liquid('lava_' + i, '岩漿', 2, i, { base: 'lava', emit: 15, glow: 3 });
  liquid('lava_f', '岩漿', 2, 8, { base: 'lava', emit: 15, glow: 3 });
  liquid('spring', '溫泉', 3, 0, { emit: 3 });

  /* ───────── 建材 ───────── */
  const bld = (k, n, o) => def(k, n, Object.assign({ tex: k, cat: 'build' }, o));
  for (const [k, n] of WOODS) bld(k + '_planks', n + '板', { hard: 1.6, tool: 'axe', snd: 'wood', plank: true });
  bld('bamboo_weave', '竹編牆', { hard: 1.2, tool: 'axe', snd: 'wood' });
  bld('stone_bricks', '石磚', { hard: 4.5, tool: 'pick', tier: 1 });
  bld('marble_bricks', '大理石磚', { hard: 4.5, tool: 'pick', tier: 1 });
  bld('slate_tiles', '石板瓦', { hard: 4.5, tool: 'pick', tier: 1 });
  bld('red_bricks', '紅磚', { hard: 4.5, tool: 'pick', tier: 1 });
  bld('red_tiles', '紅瓦', { hard: 3.5, tool: 'pick', tier: 1 });
  bld('glass', '玻璃', { rt: RT.GLASS, opq: false, lo: 0, hard: .4, snd: 'glass', cut: true });
  bld('tile_peony', '牡丹花磚', { hard: 2.5, tool: 'pick', tier: 1 });
  bld('tile_wave', '海波花磚', { hard: 2.5, tool: 'pick', tier: 1 });
  bld('tile_star', '星芒花磚', { hard: 2.5, tool: 'pick', tier: 1 });
  bld('tile_leaf', '蕉葉花磚', { hard: 2.5, tool: 'pick', tier: 1 });
  bld('white_cloth', '素布', { hard: .6, tool: 'blade', snd: 'cloth' });
  bld('indigo_cloth', '藍染布', { hard: .6, tool: 'blade', snd: 'cloth' });
  bld('red_cloth', '紅布', { hard: .6, tool: 'blade', snd: 'cloth' });
  bld('copper_block', '銅磚', { hard: 5, tool: 'pick', tier: 2, snd: 'metal' });
  bld('jade_block', '玉磚', { hard: 6, tool: 'pick', tier: 2, snd: 'glass' });

  // 半磚與階梯
  const SHAPES = C.SHAPES = [
    ['cypress_planks', '檜木'], ['camphor_planks', '樟木'], ['stone_bricks', '石磚'], ['marble_bricks', '大理石'],
    ['slate_tiles', '石板瓦'], ['red_tiles', '紅瓦'], ['red_bricks', '紅磚']];
  for (const [mat, n] of SHAPES) {
    const m = blocks[B[mat]], p = { rt: RT.MODEL, tex: mat, opq: false, lo: 15, hard: m.hard, tool: m.tool, tier: m.tier, snd: m.snd, cat: 'build', shape: true };
    def(mat + '_slab', n + '半磚', Object.assign({}, p, { boxes: [[0, 0, 0, 16, 8, 16]], slab: true }));
    def(mat + '_slab_t', n + '半磚', Object.assign({}, p, { boxes: [[0, 8, 0, 16, 16, 16]], base: mat + '_slab' }));
    for (let d = 0; d < 4; d++) {
      const o = Object.assign({}, p, { boxes: rot([[0, 0, 0, 16, 8, 16], [0, 8, 8, 16, 16, 16]], d), dir: d });
      if (d > 0) o.base = mat + '_stairs_e';
      def(mat + '_stairs_' + C.DIR_SUFFIX[d], n + '階梯', o);
    }
  }
  bld('fence', '竹籬', { rt: RT.FENCE, tex: 'bamboo_stalk', opq: false, lo: 0, hard: 1.2, tool: 'axe', snd: 'wood' });

  /* ───────── 設施 ───────── */
  const util = (k, n, o) => def(k, n, Object.assign({ cat: 'util' }, o));
  util('workbench', '木工台', {
    rt: RT.MODEL, tex: { t: 'bench_top', b: 'camphor_planks', s: 'bench_side' }, opq: false, lo: 0, hard: 1.8, tool: 'axe', snd: 'wood', use: true, full: true,
    boxes: [[0, 11, 0, 16, 15, 16], [1, 0, 1, 4, 11, 4], [12, 0, 1, 15, 11, 4], [1, 0, 12, 4, 11, 15], [12, 0, 12, 15, 11, 15], [2, 3, 2, 14, 5, 14, 'camphor_planks'], [9, 15, 3, 13, 16, 11, 'copper_block']]
  });
  for (const lit of [0, 1]) for (let d = 0; d < 4; d++) {
    const o = {
      rt: RT.MODEL, tex: { t: 'kiln_top', b: 'red_bricks', s: 'kiln_side', f: lit ? 'kiln_front_lit' : 'kiln_front' }, dir: d, opq: false, lo: 0, hard: 4, tool: 'pick', tier: 1,
      emit: lit ? 13 : 0, use: true, full: true, kiln: lit,
      boxes: rot([[0, 0, 0, 16, 11, 16], [1, 11, 1, 15, 14, 15, 'kiln_top'], [4, 14, 2, 12, 16, 9, 'kiln_top']], d)
    };
    if (lit || d) o.base = 'kiln_e';
    util('kiln_' + C.DIR_SUFFIX[d] + (lit ? '_lit' : ''), '陶窯', o);
  }
  for (let d = 0; d < 4; d++) {
    const o = {
      rt: RT.MODEL, tex: { t: 'chest_top', b: 'camphor_planks', s: 'chest_side', f: 'chest_front' }, dir: d, opq: false, lo: 0, hard: 1.8, tool: 'axe', snd: 'wood', use: true,
      boxes: rot([[1, 0, 1, 15, 13, 15], [6.5, 6, 15, 9.5, 10, 16, 'copper_block']], d)
    };
    if (d) o.base = 'chest_e';
    util('chest_' + C.DIR_SUFFIX[d], '木箱', o);
  }
  // 草蓆（兩格）：dir 為由腳到頭的方向
  for (const half of ['foot', 'head']) for (let d = 0; d < 4; d++) {
    const bx = half === 'head' ? [[0, 0, 0, 16, 2, 16], [3, 2, 8, 13, 5, 14, 'indigo_cloth']] : [[0, 0, 0, 16, 2, 16], [1, 2, 3, 15, 4, 16, 'red_cloth']];
    const o = { rt: RT.MODEL, tex: 'straw_mat', opq: false, lo: 0, hard: .5, snd: 'cloth', use: true, bed: half, dir: d, boxes: rot(bx, d) };
    if (half === 'head' || d) o.base = 'mat_foot_e';
    util('mat_' + half + '_' + C.DIR_SUFFIX[d], '草蓆', o);
  }
  // 木門：上下兩半、開關、四向
  for (const half of ['lo', 'hi']) for (const open of [0, 1]) for (let d = 0; d < 4; d++) {
    const o = {
      rt: RT.MODEL, tex: half === 'lo' ? 'door_lo' : 'door_hi', opq: false, lo: 0, hard: 1.6, tool: 'axe', snd: 'wood', use: true, door: half, open, dir: d,
      boxes: rot([open ? [0, 0, 0, 3, 16, 16] : [0, 0, 0, 16, 16, 3]], d)
    };
    if (half === 'hi' || open || d) o.base = 'door_lo_0_e';
    util('door_' + half + '_' + open + '_' + C.DIR_SUFFIX[d], '木門', o);
  }
  for (let d = 0; d < 4; d++) {
    const o = {
      rt: RT.MODEL, tex: 'bamboo_stalk', opq: false, solid: false, lo: 0, hard: .6, tool: 'axe', snd: 'wood', climb: true, dir: d, wall: true,
      boxes: rot([[2, 0, 0, 4, 16, 2], [12, 0, 0, 14, 16, 2], [3, 2, .5, 13, 4, 1.5], [3, 7, .5, 13, 9, 1.5], [3, 12, .5, 13, 14, 1.5]], d)
    };
    if (d) o.base = 'ladder_e';
    util('ladder_' + C.DIR_SUFFIX[d], '竹梯', o);
  }
  const torch = { rt: RT.MODEL, tex: 'bamboo_stalk', opq: false, solid: false, lo: 0, hard: .05, snd: 'wood', emit: 14, cat: 'util' };
  def('torch', '竹火把', Object.assign({}, torch, { plant: 'any', flame: [8, 13, 8], boxes: [[7, 0, 7, 9, 8, 9], [6, 7, 6, 10, 10, 10, 'camphor_bark'], [6.5, 10, 6.5, 9.5, 14, 9.5, 'flame', 3]] }));
  for (let d = 0; d < 4; d++) def('torch_' + C.DIR_SUFFIX[d], '竹火把', Object.assign({}, torch, {
    base: 'torch', dir: d, wall: true, flame: [8, 15, 3],
    boxes: rot([[7, 2, 2, 9, 11, 4], [7, 5, 0, 9, 7, 2, 'camphor_bark'], [6, 9, 1, 10, 12, 5, 'camphor_bark'], [6.5, 12, 1.5, 9.5, 16, 4.5, 'flame', 3]], d)
  }));
  util('lantern', '紅燈籠', {
    rt: RT.MODEL, tex: 'lantern', opq: false, lo: 0, hard: .3, snd: 'cloth', emit: 15,
    boxes: [[4, 4, 4, 12, 13, 12, 'lantern', 2], [3, 5, 3, 13, 12, 13, 'lantern', 2], [5, 13, 5, 11, 14, 11, 'cherry_bark'], [5, 3, 5, 11, 4, 11, 'cherry_bark'], [7.5, 0, 7.5, 8.5, 3, 8.5, 'red_cloth'], [7.5, 14, 7.5, 8.5, 16, 8.5, 'cherry_bark']]
  });
  const lampBox = (t, g) => [[1, 0, 1, 15, 2, 15, 'copper_block'], [1, 14, 1, 15, 16, 15, 'copper_block'], [1, 2, 1, 3, 14, 3, 'copper_block'], [13, 2, 1, 15, 14, 3, 'copper_block'], [1, 2, 13, 3, 14, 15, 'copper_block'], [13, 2, 13, 15, 14, 15, 'copper_block'], [4, 2, 4, 12, 14, 12, t, g]];
  util('dawn_lamp', '曦晶燈', { rt: RT.MODEL, tex: 'dawn_glow', opq: false, lo: 0, hard: .8, snd: 'glass', emit: 15, boxes: lampBox('dawn_glow', 3) });
  util('beacon', '熄滅的燈芯', { rt: RT.MODEL, tex: 'dawn_dim', opq: false, lo: 0, hard: -1, snd: 'glass', use: true, item: false, boxes: lampBox('dawn_dim', 0) });
  util('beacon_lit', '燈塔燈芯', { rt: RT.MODEL, tex: 'dawn_glow', opq: false, lo: 0, hard: -1, snd: 'glass', use: true, item: false, emit: 15, boxes: lampBox('dawn_glow', 3) });
  util('cracker', '爆竹筒', { rt: RT.MODEL, tex: { t: 'cracker_top', b: 'cracker_top', s: 'cracker' }, opq: false, lo: 0, hard: .2, snd: 'cloth', use: true, boxes: [[2, 0, 2, 14, 14, 14], [7.5, 14, 7.5, 8.5, 16, 8.5, 'white_cloth']] });

  // 額外貼圖（非方塊本體使用）
  for (const n of ['tuft', 'flame', 'dawn_glow', 'dawn_dim']) T(n);
  for (let i = 0; i < 8; i++) T('crack_' + i);

  /* ───────── 編譯成平坦陣列，供網格與光照快速查詢 ───────── */
  const N = blocks.length;
  const D = C.data = {
    rt: new Uint8Array(N), opq: new Uint8Array(N), occ: new Uint8Array(N), solid: new Uint8Array(N), lo: new Uint8Array(N), emit: new Uint8Array(N),
    glow: new Uint8Array(N), tint: new Uint8Array(N), sway: new Uint8Array(N), tex: new Uint16Array(N * 6), kind: new Uint8Array(N), level: new Uint8Array(N),
    leaf: new Uint8Array(N), cut: new Uint8Array(N), jit: new Uint8Array(N), fluff: new Int16Array(N).fill(-1), cross: new Int16Array(N).fill(-1),
    tall: new Float32Array(N).fill(1), boxes: new Array(N).fill(null), repl: new Uint8Array(N), crossScale: new Float32Array(N).fill(1), topOnly: new Uint8Array(N), conn: new Uint8Array(N)
  };
  function faces(tex, dir) {
    if (typeof tex === 'string') { const t = T(tex); return [t, t, t, t, t, t]; }
    if (Array.isArray(tex)) return tex.map(T);
    const s = T(tex.s), r = [s, s, T(tex.t), T(tex.b), s, s];
    if (tex.f) r[DIR_FACE[dir < 0 ? 2 : dir]] = T(tex.f);
    return r;
  }
  for (const d of blocks) {
    const i = d.id;
    D.rt[i] = d.rt; D.opq[i] = d.opq ? 1 : 0; D.solid[i] = d.solid ? 1 : 0; D.lo[i] = d.lo; D.emit[i] = d.emit; D.glow[i] = d.glow;
    D.tint[i] = d.tint; D.sway[i] = d.sway; D.leaf[i] = d.rt === RT.LEAVES ? 1 : 0; D.occ[i] = (d.opq || d.rt === RT.LEAVES) ? 1 : 0;
    D.kind[i] = d.kind || (d.wet ? 1 : 0); D.level[i] = d.level || 0; D.cut[i] = d.cut ? 1 : 0; D.jit[i] = d.noJit || d.wet ? 0 : 1;
    D.tall[i] = d.tall || 1; D.repl[i] = d.repl ? 1 : 0; D.topOnly[i] = d.topOnly ? 1 : 0;
    D.conn[i] = (d.opq || d.rt === RT.FENCE || d.door) ? 1 : 0;
    const f = d.faces = faces(d.tex, d.dir);
    for (let k = 0; k < 6; k++) D.tex[i * 6 + k] = f[k];
    if (d.fluff) D.fluff[i] = T(d.fluff);
    if (d.cross) { D.cross[i] = T(d.cross); D.crossScale[i] = d.crossScale || 1; }
    if (d.boxes) D.boxes[i] = d.boxes.map(b => ({ b: b.slice(0, 6), tex: b[6] ? faces(b[6], 2) : f, glow: b[7] || 0 }));
  }
  C.isWater = id => D.kind[id] === 1 || D.kind[id] === 3;
}
