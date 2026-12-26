/* 方嶼 — 物品、工具、食物與配方 */
const Items = (() => {
  const I = Object.create(null), order = [];
  const add = (key, name, o) => { I[key] = Object.assign({ key, name, stack: 99, kind: 'mat', cat: 'mat' }, o); order.push(key); return I[key]; };
  /* 著色方塊：[中心x,y,z, 寬,高,深, 顏色, {em,rx,ry,rz}]，單位 1/16 格 */
  const b = (x, y, z, w, h, d, c, o) => [x, y, z, w, h, d, c, o || {}];

  /* ───────── 方塊物品 ───────── */
  const alias = { kiln_e: 'kiln', chest_e: 'chest', mat_foot_e: 'mat', door_lo_0_e: 'door', ladder_e: 'ladder' };
  const keyOfBase = base => alias[base] || base.replace(/_stairs_e$/, '_stairs');
  function init() {
    for (const d of Core.blocks) if (d.item && d.id) add(keyOfBase(d.key), d.name, { block: d.id, kind: 'block', cat: d.cat, plant: !!d.plant });
    I.door.name = '木門'; I.mat.name = '草蓆'; I.mushroom.food = { sat: 2 };

    /* ───────── 材料 ───────── */
    add('stick', '木枝', { rot: [0, .3, -.7], boxes: [b(0, 0, 0, 1.7, 15, 1.7, '#8d6140'), b(1.2, 3, 0, 1.2, 3.4, 1.2, '#a5744c', { rz: -.7 })], fuel: 4 });
    add('fiber', '草纖維', { rot: [0, .3, -.4], boxes: [b(-2, 0, 0, 1, 13, 1, '#a9b95c', { rz: .16 }), b(0, .4, .6, 1, 14, 1, '#c3cf78'), b(2, 0, 0, 1, 12.6, 1, '#94a84c', { rz: -.18 }), b(0, -1, 0, 5, 1.6, 2.4, '#7d8f3e')], fuel: 2 });
    const lump = (c1, c2, c3) => [b(-1.6, -1, 0, 7, 6, 6.4, c1, { ry: .3 }), b(2.6, .4, 1, 5, 5.4, 5, c2, { ry: -.4 }), b(0, 2.8, -.6, 4.6, 3.6, 4.4, c3, { ry: .8 })];
    add('coal', '煤炭', { boxes: lump('#26262e', '#33333d', '#44444f'), fuel: 80 });
    add('raw_copper', '銅礦石', { boxes: lump('#7d6a60', '#c2703f', '#dd8f58') });
    add('raw_iron', '鐵礦石', { boxes: lump('#7d7672', '#b48d76', '#d3b39d') });
    add('sulfur', '硫磺', { boxes: lump('#c7a724', '#e3c93c', '#f5e36d') });
    const ingot = (c1, c2, c3) => [b(0, -1.6, 0, 13, 3, 6.4, c1, { ry: .35 }), b(0, .6, 0, 11, 2, 4.8, c2, { ry: .35 }), b(0, 1.7, 0, 9, .5, 3, c3, { ry: .35 })];
    add('copper', '銅錠', { boxes: ingot('#a95a33', '#cc7a4b', '#f0ae83') });
    add('iron', '鐵錠', { boxes: ingot('#8f8a88', '#b9b4b0', '#e6e2de') });
    add('jade', '玉石', { boxes: [b(0, 0, 0, 7, 9, 5, '#2f9c74', { rz: .2 }), b(1.4, 1.6, 1.4, 4, 5, 4, '#6fd3a6', { rz: .2 }), b(-2.6, -2.4, .8, 4, 4.4, 3.6, '#227a59', { rz: -.3 })] });
    add('dawn', '曦晶', { boxes: [b(0, 0, 0, 4, 12, 4, '#ffb070', { em: .5, ry: .5 }), b(-3.2, -2.4, .6, 3, 7.4, 3, '#ff8a78', { em: .45, rz: .35 }), b(3.2, -2, .4, 3, 8, 3, '#ffd694', { em: .55, rz: -.32 })] });
    add('hide', '獸皮', { boxes: [b(0, 0, 0, 11, 9, 1.4, '#a4714a'), b(0, 5, 0, 5, 3, 1.3, '#8d5e3c'), b(-5, -4, 0, 3, 4, 1.3, '#8d5e3c'), b(5, -4, 0, 3, 4, 1.3, '#8d5e3c'), b(0, 0, .8, 7, 5, .4, '#c79a72')] });
    add('feather', '藍鵲羽', { rot: [0, .3, -.7], boxes: [b(0, 1, 0, 3.4, 11, .7, '#3167c9'), b(0, 6.6, 0, 2.4, 2, .7, '#eef3fb'), b(0, -5.4, 0, .8, 4, .8, '#e9e2cf'), b(.9, 1, .3, 1.2, 9, .5, '#5a8de6')] });
    add('mist', '霧絲', { boxes: [b(0, 1.6, 0, 10, 2, 2, '#c9cfe6', { em: .12, rz: .2 }), b(-.6, -.8, .8, 11, 2, 2, '#e4e8f6', { em: .12, rz: -.12 }), b(.6, -3.4, 0, 9, 2, 2, '#adb5d6', { em: .12, rz: .1 })] });
    add('glow', '燐粉', { boxes: [b(-2, -2, 0, 4, 4, 4, '#4fe0c0', { em: .8 }), b(2.4, -2.4, 1, 3, 3, 3, '#8ff5d8', { em: .9 }), b(.4, 1.6, .4, 3.4, 3.4, 3.4, '#c3ffec', { em: 1 })] });
    add('tealeaf', '茶菁', { rot: [0, .3, 0], boxes: [b(0, -3, 0, 1, 6, 1, '#7c9c48'), b(-3, .6, 0, 6, 2.6, 1, '#6fa04a', { rz: -.6 }), b(3, .6, 0, 6, 2.6, 1, '#82b558', { rz: .6 }), b(0, 3.6, 0, 2.4, 6, 1, '#a9d36e')] });
    add('rice', '稻米', { boxes: [b(-2.6, -1, 0, 1.6, 9, 1.6, '#d9bd5a', { rz: .3 }), b(0, 0, 0, 1.6, 11, 1.6, '#e8d078'), b(2.6, -1, 0, 1.6, 9, 1.6, '#d9bd5a', { rz: -.3 }), b(0, -2.6, 0, 5, 1.8, 2.6, '#a8913c')] });
    add('rice_seed', '稻種', { boxes: [b(-2.4, -1, 0, 1.8, 3.2, 1.6, '#d6bc62', { rz: .4 }), b(2, .6, .6, 1.8, 3.2, 1.6, '#ead68c', { rz: -.3 }), b(0, -3, 1, 1.8, 3.2, 1.6, '#c2a74c', { rz: 1 }), b(.4, 3, 0, 1.8, 3.2, 1.6, '#dcc570', { rz: .1 })], place: 'rice_0' });

    /* ───────── 食物 ───────── */
    const food = (k, n, sat, o) => add(k, n, Object.assign({ kind: 'food', cat: 'food', food: Object.assign({ sat }, o && o.food) }, o, { food: Object.assign({ sat }, o && o.food) }));
    const yam = (c1, c2, c3) => [b(0, 0, 0, 10, 5.6, 5.6, c1, { rz: .35 }), b(-4.6, -1.8, 0, 3.4, 3.6, 3.6, c2, { rz: .35 }), b(4.8, 1.8, 0, 3, 3, 3, c2, { rz: .35 }), b(.6, 1.4, 2.2, 5, 1, 1.6, c3, { rz: .35 })];
    food('yam', '地瓜', 2, { boxes: yam('#b4506a', '#983f58', '#cf7286'), place: 'yam_0' });
    food('roast_yam', '烤地瓜', 7, { boxes: yam('#8a4a30', '#6b3624', '#ffb347') });
    food('aiyu', '愛玉子', 2, { boxes: [b(0, 0, 0, 6.4, 8.4, 6.2, '#6f8f3e', { rz: -.25 }), b(-1, -1, .6, 5.6, 6, 5.8, '#86a84c', { rz: -.25 }), b(1.2, 4.8, 0, 2.6, 1.6, 2.6, '#54702e', { rz: -.25 }), b(1.8, 1.4, 3, 1, 1, .5, '#cfdc9a'), b(-1.6, .6, 3.4, 1, 1, .5, '#cfdc9a'), b(.4, -2.6, 3.4, 1, 1, .5, '#cfdc9a')] });
    food('aiyu_jelly', '愛玉凍', 8, { boxes: [b(0, -1.6, 0, 11, 5, 11, '#e9e4d6'), b(0, 1, 0, 9.4, .8, 9.4, '#ffd56a'), b(-2, 1.8, 1, 3, 1.8, 3, '#ffe08c'), b(2.2, 1.7, -1.4, 2.8, 1.6, 2.8, '#ffcb52'), b(1.6, 2, 2.6, 2, 1.2, 2, '#b9dc6c'), b(0, -4.6, 0, 7, 1, 7, '#cfc8b4')], food: { heal: 3 } });
    food('coconut', '椰子', 4, { boxes: [b(0, 0, 0, 9, 9, 9, '#6b4a30', { ry: .4 }), b(0, 4.4, 0, 5.4, 1.2, 5.4, '#f4eee0', { ry: .4 }), b(0, 0, 0, 9.6, 5, 7, '#7d5a3c', { ry: .4 })] });
    const meat = (c1, c2, c3) => [b(0, .6, 0, 9.6, 6.4, 5, c1, { rz: -.2 }), b(-.6, 1, 1.4, 6.4, 3.4, 3.4, c2, { rz: -.2 }), b(6, -1.6, 0, 4, 1.6, 1.6, c3, { rz: -.4 }), b(8, -2.6, 0, 1.8, 2.4, 2, c3, { rz: -.4 })];
    food('raw_meat', '生肉', 2, { boxes: meat('#c5484c', '#e58c8a', '#f0e6d6') }); food('roast_meat', '烤山豬肉', 9, { boxes: meat('#8a4a28', '#b8703e', '#f0e6d6') });
    const fish = (c1, c2, c3) => [b(0, 0, 0, 10, 5, 2.6, c1), b(0, -1.2, .3, 8, 2, 2.6, c2), b(6, 0, 0, 2.4, 6, 1.4, c3), b(-3.6, .8, 1.3, 1, 1, .6, '#14202a'), b(0, 3, 0, 4, 1.4, 1, c3)];
    food('raw_fish', '鮮魚', 2, { boxes: fish('#5b8fb0', '#dce8ee', '#3f6d8c') }); food('roast_fish', '烤魚', 7, { boxes: fish('#a8703c', '#d9a766', '#7d4c26') });
    const crab = (c1, c2, c3) => [b(-3.4, -3, 0, 7, 3, 3, c1, { rz: .5 }), b(1.6, .6, 0, 6.4, 6.4, 3.6, c1, { rz: .5 }), b(3, 5.4, 0, 2.6, 5.4, 3, c2, { rz: .2 }), b(6, 3.4, 0, 2, 4.6, 2.6, c2, { rz: -.5 }), b(1.6, 1, 1.8, 3.4, 3, .5, c3, { rz: .5 })];
    food('crab', '岩蟹螯', 2, { boxes: crab('#66707b', '#98a2ac', '#808a94') }); food('roast_crab', '烤蟹螯', 8, { boxes: crab('#c9502e', '#ee8250', '#f6b184') });
    food('roast_mushroom', '烤野菇', 5, { boxes: [b(0, -2, 0, 3, 7, 3, '#d9bb8c'), b(0, 2.6, 0, 11, 3.4, 9, '#7a4526'), b(0, 4.6, 0, 7, 1.6, 6, '#9c5f36')] });
    food('riceball', '飯糰', 9, { boxes: [b(0, -1.6, 0, 11, 5, 4.6, '#f6f3ea'), b(0, 2, 0, 7.4, 3.4, 4.6, '#fffdf6'), b(0, 4.4, 0, 3.6, 2, 4.2, '#f6f3ea'), b(0, -2.4, 0, 5, 4, 5, '#23342c')] });
    food('tea', '熱茶', 3, { boxes: [b(0, -1, 0, 9, 7, 9, '#e9e4d6'), b(0, 2.6, 0, 7.4, .6, 7.4, '#9c6a2e'), b(0, -4.8, 0, 6, 1, 6, '#cfc8b4'), b(0, 0, 4.6, 5, 3, .4, '#2f7a6a')], food: { buff: 'swift', dur: 75, heal: 4 } });
    food('stew', '山產鍋', 16, { boxes: [b(0, -1.4, 0, 12, 6, 12, '#5a4a44'), b(0, 1.8, 0, 10, .8, 10, '#b5652c'), b(-2, 2.6, 1, 3, 1.6, 3, '#c5723a'), b(2.4, 2.6, -1.4, 3, 1.4, 3, '#e8c98f'), b(1, 2.7, 2.6, 2, 1.2, 2, '#7aa04e'), b(-7, .4, 0, 2, 1.4, 4, '#42352f'), b(7, .4, 0, 2, 1.4, 4, '#42352f')], food: { heal: 6 } });

    /* ───────── 工具 ───────── */
    const TIERS = [['wood', '木', '#a97c50', '#cda06c', 2.2, 70, 0], ['stone', '石', '#7a838e', '#a7afb7', 3.4, 150, 1], ['copper', '銅', '#bd6c40', '#eaa070', 4.8, 290, 2], ['iron', '鐵', '#b0aaa6', '#ebe7e2', 6.5, 560, 3.2], ['jade', '玉', '#2c9870', '#86e6ba', 9.5, 1600, 5]];
    TIERS.forEach(([k, n, c1, c2, sp, dur, dm], i) => {
      const hd = k === 'jade' ? '#4a3328' : '#8d6140', H = [b(0, -2, 0, 1.7, 15, 1.7, hd)], band = b(0, 3.6, 0, 2.3, 1.2, 2.3, i > 2 ? '#c98a4a' : '#c3cf78');
      const T = (type, name, dmg, cd, boxes, rot) => add(k + '_' + type, n + name, { kind: 'tool', cat: 'tool', stack: 1, tool: { type, tier: i + 1, speed: sp, dmg, cd }, dur, rot: rot || [0, -.35, -.75], boxes, fuel: i ? 0 : 6 });
      T('pick', '鎬', 2 + dm * .6, .45, [...H, band, b(0, 5.6, 0, 4, 2.8, 2.6, c1), b(-4.3, 5, 0, 5.2, 2.2, 2, c1, { rz: .3 }), b(4.3, 5, 0, 5.2, 2.2, 2, c1, { rz: -.3 }), b(-7.2, 3.6, 0, 2.6, 1.6, 1.5, c2, { rz: .75 }), b(7.2, 3.6, 0, 2.6, 1.6, 1.5, c2, { rz: -.75 })]);
      T('axe', '斧', 3.5 + dm, .7, [...H, band, b(0, 5, 0, 3, 3.4, 2.4, c1), b(3.2, 5, 0, 4, 5.4, 1.7, c1), b(5.7, 5, 0, 1.4, 7.6, 1.2, c2)]);
      T('shovel', '鏟', 1.6 + dm * .5, .4, [...H, band, b(0, 6.4, 0, 5.2, 5.4, 1.3, c1), b(0, 9.4, 0, 3.6, 1.8, 1.1, c2)]);
      T('blade', '刀', 4 + dm * 1.25, .38, [b(0, -5.4, 0, 1.7, 5.6, 1.8, hd), b(0, -2.4, 0, 3.6, 1.2, 2.4, '#c98a4a'), b(.1, 1.6, 0, 2.7, 7.2, 1, c1), b(.9, 6.8, 0, 2.5, 5, .9, c1, { rz: -.24 }), b(1.35, 2, 0, .8, 7.6, 1.1, c2), b(2.2, 7.2, 0, .8, 4.8, 1, c2, { rz: -.24 })]);
      T('hoe', '鋤', 1.4 + dm * .4, .4, [...H, band, b(2.6, 5.8, 0, 6, 1.8, 2, c1), b(5.4, 4, 0, 1.4, 4.4, 3.4, c2)]);
    });
    add('bow', '竹弓', { kind: 'tool', cat: 'tool', stack: 1, dur: 260, bow: true, rot: [0, -.3, 0], boxes: [b(0, 0, 0, 1.8, 5, 1.8, '#7a4a2c'), b(-.9, 4.6, 0, 1.5, 5, 1.4, '#b5c766', { rz: .3 }), b(-.9, -4.6, 0, 1.5, 5, 1.4, '#b5c766', { rz: -.3 }), b(-3, 8, 0, 1.2, 4, 1.2, '#94a84c', { rz: .75 }), b(-3, -8, 0, 1.2, 4, 1.2, '#94a84c', { rz: -.75 }), b(-4.2, 0, 0, .4, 18, .4, '#efe8d6')] });
    add('arrow', '竹箭', { cat: 'tool', rot: [0, .3, -.75], boxes: [b(0, 0, 0, .9, 14, .9, '#b5c766'), b(0, 7.6, 0, 2, 2.6, 1, '#7a838e'), b(0, -6, 0, 3, 3, .5, '#3167c9'), b(0, -6, 0, .5, 3, 3, '#eef3fb')] });

    add('rod', '竹釣竿', { kind: 'tool', cat: 'tool', stack: 1, dur: 90, rod: true, desc: '對著水面按右鍵拋竿，浮標沉下去時再按一次', rot: [0, -.3, 0], boxes: [b(-2, -1, 0, 1.2, 17, 1.2, '#b5c766', { rz: -.5 }), b(-5.2, -6.6, 0, 1.7, 5, 1.7, '#7a4a2c', { rz: -.5 }), b(3.6, 1.6, 0, .35, 10, .35, '#efe8d6'), b(3.6, -4, 0, 1.6, 1.8, 1.6, '#e0402c'), b(3.6, -5.4, 0, 1.4, 1, 1.4, '#f6f3ea')] });
    /* ───────── 特別道具 ───────── */
    const tube = [b(0, -1, 0, 6.4, 11, 6.4, '#a8bb58'), b(0, -3.6, 0, 6.9, .9, 6.9, '#7d8f3e'), b(0, 1.6, 0, 6.9, .9, 6.9, '#7d8f3e'), b(3.6, 1, 0, 1, 7, 1, '#7a4a2c')];
    add('tube', '竹筒', { cat: 'util', stack: 16, use: 'tube', desc: '對水面按右鍵可以裝水', boxes: [...tube, b(0, 4.7, 0, 4.8, .4, 4.8, '#4c5a26')] });
    add('tube_water', '裝水的竹筒', { cat: 'util', stack: 16, use: 'tube_water', desc: '把水倒在任何地方，種稻子很方便', boxes: [...tube, b(0, 4.7, 0, 4.8, .5, 4.8, '#4fb7c9')] });
    add('vest', '鹿皮背心', { cat: 'util', stack: 1, armor: .2, desc: '帶在身上，受到的傷害減少兩成', boxes: [b(0, 0, 0, 9, 11, 4, '#a4714a'), b(-4, 4.4, 0, 3, 3, 4.2, '#8d5e3c'), b(4, 4.4, 0, 3, 3, 4.2, '#8d5e3c'), b(0, 1, 2.1, 1.4, 9, .4, '#6b4630'), b(-2.4, -2, 2.1, 1.2, 1.2, .5, '#f0ece0'), b(2.4, -2, 2.1, 1.2, 1.2, .5, '#f0ece0')] });
    add('mail', '銅片甲', { cat: 'util', stack: 1, armor: .4, desc: '帶在身上，受到的傷害減少四成', boxes: [b(0, 0, 0, 9.4, 11, 4.4, '#8d5e3c'), b(-4.4, 4.6, 0, 3.6, 3, 4.8, '#cc7a4b'), b(4.4, 4.6, 0, 3.6, 3, 4.8, '#cc7a4b'), ...[-3, 0, 3].flatMap(x => [-3.4, 0, 3.4].map(y => b(x, y, 2.4, 2.6, 2.9, .6, (x + y) & 1 ? '#eaa070' : '#cc7a4b')))] });
    add('sky_lantern', '天燈', { cat: 'util', use: 'sky_lantern', boxes: SKY_LANTERN, rot: [-.2, .5, 0] });
    add('firework', '煙火筒', { cat: 'util', use: 'firework', rot: [0, .3, -.5], boxes: [b(0, 0, 0, 4.4, 9, 4.4, '#c42a26'), b(0, 5.4, 0, 3, 2, 3, '#e9b949'), b(0, 7, 0, 1.4, 1.4, 1.4, '#e9b949'), b(0, -.6, 0, 4.8, 1.6, 4.8, '#2f7a6a'), b(2.6, -5, 0, .8, 10, .8, '#b5c766')] });
    add('raft', '竹筏', { cat: 'util', use: 'raft', stack: 5, boxes: [-5, -2.5, 0, 2.5, 5].map((z, i) => b(0, 0, z, 15, 2.2, 2.2, i & 1 ? '#a8bb58' : '#c3cf78')).concat([b(-4, 1.4, 0, 1.4, 1, 13, '#7a4a2c'), b(4, 1.4, 0, 1.4, 1, 13, '#7a4a2c')]) });
    add('amulet', '平安符', { cat: 'util', stack: 1, charm: .15, desc: '帶在身上，傷害再減一成半，霧魅也不容易發現你', boxes: [b(0, -1, 0, 8, 10, 2, '#c42a26'), b(0, 4.6, 0, 6, 1.6, 2.2, '#e9b949'), b(0, -1, 1.1, 4.4, 5.6, .5, '#f3cf6a'), b(0, -1, 1.4, 2, 2, .5, '#2c9870'), b(0, 7, 0, .7, 4, .7, '#e9b949'), b(-1.4, -7.4, 0, .9, 3, .9, '#e9b949'), b(1.4, -7.4, 0, .9, 3, .9, '#e9b949')] });

    for (const [k, v] of Object.entries({ cypress_log: 18, camphor_log: 18, cherry_log: 18, palm_log: 18, cypress_planks: 9, camphor_planks: 9, cherry_planks: 9, palm_planks: 9, bamboo: 5, bamboo_weave: 5, cypress_sapling: 4, camphor_sapling: 4, cherry_sapling: 4 })) I[k].fuel = v;
    Object.assign(I.cracker, { desc: '放下後對它按右鍵點燃，快跑！' }); I.sky_lantern.desc = '按右鍵放飛，許個願'; I.firework.desc = '按右鍵發射'; I.raft.desc = '放在水面上，再按右鍵搭乘';
    I.dawn.desc = '燈塔的燈芯需要 5 顆'; I.torch.desc = '霧魅怕光，拿在手上就不敢靠近'; I.lantern.desc = '比火把更亮，照得更遠'; I.mist.desc = '霧魅留下的絲，能做平安符'; I.glow.desc = '燐火散去後的粉末'; I.aiyu.desc = '長在樟樹上，洗一洗就變愛玉凍'; I.workbench.desc = '站在旁邊能做更多東西'; I.kiln.desc = '燒陶、煉銅、烤地瓜'; I.chest.desc = '收納 24 格'; I.tea.desc = '回復生命，並讓腳步輕快一陣子'; I.coal.desc = '好燃料，也能做火把'; I.mat.desc = '晚上睡覺，並記住重生點';
    buildRecipes();
  }
  const SKY_LANTERN = [b(0, 1, 0, 9, 11, 9, '#ffb35c', { em: .8 }), b(0, 7, 0, 7, 2, 7, '#ff9a48', { em: .7 }), b(0, -5.4, 0, 7, 1.6, 7, '#ff8038', { em: 1.1 }), b(0, -7, 0, 8, .8, 1, '#7a4a2c'), b(0, -7, 0, 1, .8, 8, '#7a4a2c')];

  /* ───────── 配方 ───────── */
  const TAGS = {
    log: ['任一種原木', ['cypress_log', 'camphor_log', 'cherry_log', 'palm_log']], planks: ['任一種木板', ['cypress_planks', 'camphor_planks', 'cherry_planks', 'palm_planks']],
    stone: ['任一種石材', ['stone', 'slate', 'marble', 'basalt', 'coralstone', 'mossrock']]
  };
  const R = [], K = {};
  function buildRecipes() {
    const r = (out, n, need, bench = true, cat) => R.push({ out, n, need, bench, cat: cat || I[out].cat });
    for (const w of ['cypress', 'camphor', 'cherry', 'palm']) r(w + '_planks', 4, { [w + '_log']: 1 }, false);
    r('stick', 4, { '#planks': 2 }, false); r('stick', 2, { bamboo: 2 }, false); r('workbench', 1, { '#planks': 4 }, false); r('torch', 4, { stick: 1, coal: 1 }, false); r('torch', 2, { stick: 2, fiber: 3 }, false);
    r('mat', 1, { fiber: 10 }, false); r('white_cloth', 1, { fiber: 5 }, false); r('bamboo_weave', 2, { bamboo: 4 }, false);
    const M = { wood: '#planks', stone: '#stone', copper: 'copper', iron: 'iron', jade: 'jade' };
    for (const t in M) { r(t + '_pick', 1, { [M[t]]: 3, stick: 2 }); r(t + '_axe', 1, { [M[t]]: 3, stick: 2 }); r(t + '_shovel', 1, { [M[t]]: 1, stick: 2 }); r(t + '_blade', 1, { [M[t]]: 2, stick: 1 }); r(t + '_hoe', 1, { [M[t]]: 2, stick: 2 }); }
    r('bow', 1, { bamboo: 3, fiber: 4 }); r('arrow', 6, { stick: 2, feather: 1, '#stone': 1 }); r('arrow', 3, { stick: 2, fiber: 2, '#stone': 1 });
    r('kiln', 1, { '#stone': 8 }); r('chest', 1, { '#planks': 8 }); r('door', 1, { '#planks': 6 }); r('ladder', 4, { stick: 6 }); r('fence', 4, { bamboo: 4 }); r('fence', 3, { stick: 6 });
    r('stone_bricks', 4, { stone: 4 }); r('stone_bricks', 4, { coralstone: 4 }); r('marble_bricks', 4, { marble: 4 }); r('slate_tiles', 4, { slate: 4 }); r('red_tiles', 4, { red_bricks: 4 });
    r('red_cloth', 2, { white_cloth: 2, azalea: 1 }); r('indigo_cloth', 2, { white_cloth: 2, hydrangea: 1 });
    r('tile_peony', 4, { marble_bricks: 4, azalea: 1 }); r('tile_wave', 4, { marble_bricks: 4, hydrangea: 1 }); r('tile_star', 4, { marble_bricks: 4, daylily: 1 }); r('tile_leaf', 4, { marble_bricks: 4, fern: 1 });
    r('copper_block', 1, { copper: 4 }); r('jade_block', 1, { jade: 4 }); r('lantern', 2, { red_cloth: 1, bamboo: 1, coal: 1 }); r('dawn_lamp', 1, { dawn: 1, copper: 1 });
    for (const [m] of Core.SHAPES) { r(m + '_slab', 6, { [m]: 3 }); r(m + '_stairs', 4, { [m]: 4 }); }
    r('sky_lantern', 3, { white_cloth: 1, bamboo: 1, coal: 1 }); r('cracker', 2, { sulfur: 2, coal: 1, bamboo: 2 }); r('firework', 3, { sulfur: 1, coal: 1, bamboo: 1 }); r('raft', 1, { bamboo: 8, fiber: 4 }); r('raft', 1, { '#log': 5, fiber: 4 }); r('amulet', 1, { mist: 3, red_cloth: 1, copper: 1 }); r('rod', 1, { bamboo: 3, fiber: 3 }); r('tube', 2, { bamboo: 2 }); r('vest', 1, { hide: 5, fiber: 3 }); r('mail', 1, { copper: 9, hide: 2 }); r('firework', 4, { glow: 1, coal: 1, bamboo: 1 }); r('lantern', 3, { red_cloth: 1, bamboo: 1, glow: 1 }); r('aiyu_jelly', 1, { aiyu: 2, tube_water: 1 }, false, 'food'); R[R.length - 1].ret = { tube: 1 };
    r('stew', 1, { roast_meat: 1, mushroom: 1, yam: 1 }, false, 'food');
    Object.assign(K, { raw_copper: ['copper', 1], raw_iron: ['iron', 1], sand: ['glass', 1], blacksand: ['glass', 1], clay: ['red_bricks', 2], yam: ['roast_yam', 1], raw_meat: ['roast_meat', 1], raw_fish: ['roast_fish', 1], crab: ['roast_crab', 1], mushroom: ['roast_mushroom', 1], rice: ['riceball', 1], tealeaf: ['tea', 1], cypress_log: ['coal', 1], camphor_log: ['coal', 1], cherry_log: ['coal', 1], palm_log: ['coal', 1] });
  }
  const matches = (need, key) => need[0] === '#' ? TAGS[need.slice(1)][1].includes(key) : need === key;
  const needName = need => need[0] === '#' ? TAGS[need.slice(1)][0] : I[need].name;
  const needIcon = need => need[0] === '#' ? TAGS[need.slice(1)][1][0] : need;

  const ofBlock = id => { const d = Core.blocks[id]; return d ? keyOfBase(d.base) : null; };
  const canHarvest = (d, tool) => !d.tier || !!(tool && tool.type === d.tool && tool.tier >= d.tier);
  function drops(id, tool, rnd = Math.random) {
    const d = Core.blocks[id]; if (!canHarvest(d, tool)) return [];
    if (d.rt === Core.RT.LEAVES && tool && tool.type === 'blade') return [[ofBlock(id), 1]];
    if (d.drop === undefined) { const k = ofBlock(id); return I[k] ? [[k, 1]] : []; }
    const out = []; for (const s of Array.isArray(d.drop) ? d.drop : [d.drop]) { const o = typeof s === 'string' ? { k: s } : s; if (o.p !== undefined && rnd() > o.p) continue; const n = o.n ? o.n[0] + Math.floor(rnd() * (o.n[1] - o.n[0] + 1)) : 1; out.push([o.k, n]); } return out;
  }
  /* 挖掘秒數 */
  function digTime(d, tool) { if (d.hard < 0) return Infinity; if (d.hard <= .05) return .04; const right = tool && tool.type === d.tool; return d.hard * (canHarvest(d, tool) ? 1 : 1.7) / (right ? tool.speed : 1); }

  /* ───────── 圖示：等角投影繪製 ───────── */
  const Icons = (() => {
    const cache = new Map(), S = 96; let tex = null; const tinted = new Map();
    const GT = [132, 176, 78];
    function tcv(name, tint) {
      const k = name + (tint || ''); if (tinted.has(k)) return tinted.get(k); const src = tex.canvases[name]; if (!tint) { tinted.set(k, src); return src; }
      const c = document.createElement('canvas'); c.width = c.height = Textures.S; const g = c.getContext('2d'); g.drawImage(src, 0, 0); const d = g.getImageData(0, 0, c.width, c.width), mk = tex.canvases[name + '#mask'], m = mk && mk.getContext('2d').getImageData(0, 0, c.width, c.width).data;
      for (let i = 0; i < d.data.length; i += 4) { const w = m ? m[i] / 255 : 1; for (let j = 0; j < 3; j++) d.data[i + j] = d.data[i + j] * (1 - w + w * GT[j] / 210); } g.putImageData(d, 0, 0); tinted.set(k, c); return c;
    }
    const A = .82, Bv = .41, Cc = .94;
    function drawBlock(g, d, s, ox, oy) {
      const RT = Core.RT, nm = i => Core.texNames[i], tint = d.tint; const P = (x, y, z) => [ox + (x - z) * A * s, oy + (x + z) * Bv * s - y * Cc * s], k = s / 8;
      if (d.rt === RT.CROSS || d.rt === RT.LEAVES) { const im = tcv(d.rt === RT.LEAVES ? d.fluff : nm(d.faces[0]), tint); g.setTransform(1, 0, 0, 1, 0, 0); g.drawImage(im, 7, 5, S - 14, S - 14); return; }
      const bx = d.rt === RT.FENCE ? [{ b: [2, 0, 7, 5, 16, 10] }, { b: [11, 0, 7, 14, 16, 10] }, { b: [0, 10, 7.5, 16, 13, 9.5] }, { b: [0, 4, 7.5, 16, 7, 9.5] }].map(o => ({ b: o.b, tex: d.faces })) : d.boxes ? Core.data.boxes[d.id] : [{ b: [0, 0, 0, 16, 16, 16], tex: d.faces }];
      const L = bx.slice().sort((a, c) => (a.b[0] + a.b[3] + a.b[1] + a.b[4] + a.b[2] + a.b[5]) - (c.b[0] + c.b[3] + c.b[1] + c.b[4] + c.b[2] + c.b[5]));
      for (const o of L) {
        const [x0, y0, z0, x1, y1, z1] = o.b, face = (f, m, u0, v0, u1, v1, sh) => { const im = tcv(nm(o.tex[f]), tint && f !== 3 ? tint : 0); g.setTransform(...m); g.drawImage(im, u0 * 8, v0 * 8, (u1 - u0) * 8, (v1 - v0) * 8, u0 * 8, v0 * 8, (u1 - u0) * 8, (v1 - v0) * 8); if (sh && !d.cut) { g.fillStyle = `rgba(18,20,34,${o.glow ? sh * .4 : sh})`; g.fillRect(u0 * 8, v0 * 8, (u1 - u0) * 8, (v1 - v0) * 8); } };
        let q = P(0, 16, z1); face(4, [A * k, Bv * k, 0, Cc * k, q[0], q[1]], x0, 16 - y1, x1, 16 - y0, .16);
        q = P(x1, 16, 16); face(0, [A * k, -Bv * k, 0, Cc * k, q[0], q[1]], 16 - z1, 16 - y1, 16 - z0, 16 - y0, .36);
        q = P(0, y1, 0); face(2, [A * k, Bv * k, -A * k, Bv * k, q[0], q[1]], x0, z0, x1, z1, 0);
      }
    }
    function drawBoxes(g, boxes, rot, s) {
      const [rx, ry, rz] = rot, faces = []; const R3 = (p, a, c, d) => { let [x, y, z] = p, t; t = x * Math.cos(d) - y * Math.sin(d); y = x * Math.sin(d) + y * Math.cos(d); x = t; t = y * Math.cos(a) - z * Math.sin(a); z = y * Math.sin(a) + z * Math.cos(a); y = t; t = x * Math.cos(c) + z * Math.sin(c); z = -x * Math.sin(c) + z * Math.cos(c); x = t; return [x, y, z]; };
      const F = [[[1, 0, 0], [[1, -1, 1], [1, -1, -1], [1, 1, -1], [1, 1, 1]]], [[-1, 0, 0], [[-1, -1, -1], [-1, -1, 1], [-1, 1, 1], [-1, 1, -1]]], [[0, 1, 0], [[-1, 1, 1], [1, 1, 1], [1, 1, -1], [-1, 1, -1]]], [[0, -1, 0], [[-1, -1, -1], [1, -1, -1], [1, -1, 1], [-1, -1, 1]]], [[0, 0, 1], [[-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]]], [[0, 0, -1], [[1, -1, -1], [-1, -1, -1], [-1, 1, -1], [1, 1, -1]]]], L = [-.35, .78, .52];
      for (const [x, y, z, w, h, d, col, o] of boxes) {
        const loc = p => { const q = R3(p, o.rx || 0, o.ry || 0, o.rz || 0); return R3(R3([q[0] + x, q[1] + y, q[2] + z], 0, 0, rz), rx + .38, ry, 0); };
        for (const [n, c] of F) { const a = c.map(v => loc([v[0] * w / 2, v[1] * h / 2, v[2] * d / 2])), nn = R3(R3(R3(n, o.rx || 0, o.ry || 0, o.rz || 0), 0, 0, rz), rx + .38, ry, 0); if (nn[2] <= .01) continue; const li = Math.max(0, nn[0] * L[0] + nn[1] * L[1] + nn[2] * L[2]); faces.push({ d: a.reduce((t, v) => t + v[2], 0) / 4, a, c: Textures.mix(col, li > .5 ? '#ffffff' : '#15172a', li > .5 ? (li - .5) * .45 : (.5 - li) * .85) }); }
      }
      faces.sort((a, c) => a.d - c.d); g.setTransform(1, 0, 0, 1, S / 2, S / 2); for (const f of faces) { g.fillStyle = g.strokeStyle = Textures.css(f.c); g.lineWidth = .8; g.beginPath(); f.a.forEach((p, i) => i ? g.lineTo(p[0] * s, -p[1] * s) : g.moveTo(p[0] * s, -p[1] * s)); g.closePath(); g.fill(); g.stroke(); }
    }
    return {
      setTextures(t) { tex = t; },
      get(key) {
        if (cache.has(key)) return cache.get(key); const it = I[key]; if (!it) return ''; const c = document.createElement('canvas'); c.width = c.height = S; const g = c.getContext('2d');
        if (it.block) { const d = Core.blocks[it.block]; if (d.door) { const im = document.createElement('canvas'); im.width = 128; im.height = 256; const h = im.getContext('2d'); h.drawImage(tex.canvases.door_hi, 0, 0); h.drawImage(tex.canvases.door_lo, 0, 128); g.drawImage(im, 27, 5, 42, 86); } else if (d.bed) drawBlock(g, Core.blocks[Core.B.mat_head_s], 3.2, S / 2, 40); else if (d.climb) g.drawImage(laddr(), 10, 6, 76, 84); else drawBlock(g, d.kiln !== undefined ? Core.blocks[Core.B.kiln_s] : d.key === 'chest_e' ? Core.blocks[Core.B.chest_s] : d.key.endsWith('_stairs_e') ? Core.blocks[Core.B[d.key.replace(/_e$/, '_n')]] : d, 3.2, S / 2, 55); }
        else drawBoxes(g, it.boxes, it.rot || [0, .5, 0], it.kind === 'tool' ? 4.6 : 4.9);
        const u = c.toDataURL(); cache.set(key, u); return u;
      }
    };
    function laddr() { const c = document.createElement('canvas'); c.width = 128; c.height = 128; const g = c.getContext('2d'), t = tex.canvases.bamboo_stalk; g.drawImage(t, 16, 0, 16, 128); g.drawImage(t, 96, 0, 16, 128); g.save(); g.translate(128, 0); g.rotate(Math.PI / 2); for (const y of [20, 58, 96]) g.drawImage(t, y, 18, 13, 92); g.restore(); return c; }
  })();
  return { I, order, R, K, TAGS, init, matches, needName, needIcon, ofBlock, drops, digTime, canHarvest, Icons, SKY_LANTERN };
})();
