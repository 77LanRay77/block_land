// 方嶼 — 方塊目錄：世界裡每一種方塊的外觀、硬度與行為
#include <stdexcept>

#include "world/BlockTypes.h"
#include "world/SignalBlocks.h"

namespace fy {

template <class T, class... Args>
BlockId BlockRegistry::add(const std::string& key, const std::string& name, BlockProps props, Args&&... args) {
  if (props.base.empty()) props.base = key;
  else props.hasItem = false;
  if (blocks_.size() >= BlockTables::kMax) throw std::length_error("方塊種類超過上限：" + key);
  auto b = std::make_unique<T>(std::move(props), std::forward<Args>(args)...);
  b->id_ = static_cast<BlockId>(blocks_.size());
  b->key_ = key;
  b->name_ = name;
  // 方向、開關等變體，對應的物品都和主方塊相同
  b->itemKey_ = !b->props_.item.empty() ? b->props_.item : b->base() == key ? key : blocks_[byKey_.at(b->base())]->itemKey_;
  const BlockId id = b->id_;
  byKey_[key] = id;
  blocks_.push_back(std::move(b));
  return id;
}

// ───────────────────────── 方塊目錄 ─────────────────────────

namespace {
const FaceTextures kFarmTop(const char* top) { return FaceTextures::column(top, "soil", "soil"); }
}  // namespace

void BlockRegistry::registerTerrain() {
  using enum ToolType;
  add<Block>("air", "空氣", {.render = RenderType::None, .opaque = false, .solid = false, .opacity = 0, .hardness = 0, .replaceable = true, .hasItem = false});
  block::grass = add<GrassBlock>("grass", "草地", {.textures = FaceTextures::column("grass_top", "soil", "grass_side"), .hardness = .7, .tool = Shovel, .sound = SoundType::Grass, .tint = Tint::Grass, .drops = {{{"soil"}}}});
  block::soil = add<Block>("soil", "土壤", {.textures = "soil", .hardness = .6, .tool = Shovel, .sound = SoundType::Soil});
  block::farmland = add<FarmlandBlock>("farm", "耕地", {.textures = kFarmTop("farm_dry"), .hardness = .6, .tool = Shovel, .sound = SoundType::Soil, .hasItem = false, .drops = {{{"soil"}}}});
  block::farmlandWet = add<FarmlandBlock>("farm_wet", "濕潤耕地", {.textures = kFarmTop("farm_wet"), .hardness = .6, .tool = Shovel, .sound = SoundType::Soil, .hasItem = false, .drops = {{{"soil"}}}});

  auto rock = [this](const char* key, const char* name, FaceTextures tex, double hard) { return add<Block>(key, name, {.textures = std::move(tex), .hardness = hard, .tool = Pick, .tier = 1}); };
  block::stone = rock("stone", "岩石", "stone", 4);
  block::slate = rock("slate", "板岩", FaceTextures::column("slate_top", "slate_top", "slate"), 5.5);
  block::marble = rock("marble", "大理石", "marble", 4.5);
  block::basalt = rock("basalt", "玄武岩", FaceTextures::column("basalt_top", "basalt_top", "basalt"), 5);
  block::coralstone = rock("coralstone", "咾咕石", "coralstone", 3.2);
  block::mossrock = rock("mossrock", "苔岩", "mossrock", 4);

  block::sand = add<FallingBlock>("sand", "白沙", {.textures = "sand", .hardness = .55, .tool = Shovel, .sound = SoundType::Sand});
  block::blacksand = add<FallingBlock>("blacksand", "黑沙", {.textures = "blacksand", .hardness = .55, .tool = Shovel, .sound = SoundType::Sand});
  block::gravel = add<FallingBlock>("gravel", "礫石", {.textures = "gravel", .hardness = .7, .tool = Shovel, .sound = SoundType::Gravel});
  block::clay = add<Block>("clay", "黏土", {.textures = "clay", .hardness = .75, .tool = Shovel, .sound = SoundType::Soil});
  block::snow = add<Block>("snow", "積雪", {.textures = "snow", .hardness = .45, .tool = Shovel, .sound = SoundType::Snow});
  block::snowgrass = add<Block>("snowgrass", "覆雪草地", {.textures = FaceTextures::column("snow", "soil", "snow_side"), .hardness = .7, .tool = Shovel, .sound = SoundType::Snow, .drops = {{{"soil"}}}});
  block::ice = add<Block>("ice", "冰", {.textures = "ice", .hardness = .9, .tool = Pick, .sound = SoundType::Glass});
  block::core = add<Block>("core", "嶼心岩", {.textures = "core", .hardness = -1, .hasItem = false});

  auto ore = [this](const char* key, const char* name, double hard, int tier, DropRule drop, int emission = 0) {
    return add<Block>(key, name, {.textures = key, .emission = emission, .hardness = hard, .tool = Pick, .tier = tier, .drops = {{std::move(drop)}}});
  };
  ore("coal_ore", "煤層", 4.5, 1, {"coal"});
  ore("copper_ore", "銅礦脈", 5, 2, {"raw_copper"});
  ore("iron_ore", "鐵礦脈", 5.5, 2, {"raw_iron"});
  ore("sulfur_ore", "硫磺礦", 4.5, 2, {"sulfur", 1, 3});
  ore("jade_ore", "玉石礦", 7, 4, {"jade"});
  block::dawnOre = ore("dawn_ore", "曦晶礦", 6.5, 3, {"dawn", 1, 2}, 5);
  block::cinnabarOre = ore("cinnabar_ore", "硃砂礦", 5, 2, {"cinnabar", 3, 5});
}

void BlockRegistry::registerTrees() {
  const std::array<std::pair<std::string, std::string>, 4> woods = {{{"cypress", "檜木"}, {"camphor", "樟木"}, {"cherry", "櫻木"}, {"palm", "椰木"}}};
  for (const auto& [k, name] : woods) {
    const std::string side = k + "_bark", top = k + "_rings", key = k + "_log";
    const BlockProps wood = {.hardness = 1.9, .tool = ToolType::Axe, .sound = SoundType::Wood};
    BlockProps p = wood;
    p.textures = FaceTextures::column(top, top, side);
    add<LogBlock>(key, name, p);
    p.base = key;
    p.textures = FaceTextures::each({top, top, side, side, side, side});
    add<LogBlock>(key + "_x", name, p);
    p.textures = FaceTextures::each({side, side, side, side, top, top});
    add<LogBlock>(key + "_z", name, p);
  }
  auto leaves = [this](const std::string& k, const char* name, Tint tint, std::vector<DropRule> drops) {
    return add<LeavesBlock>(k + "_leaves", name, {.textures = k + "_leaves", .render = RenderType::Leaves, .opaque = false, .opacity = 1, .hardness = .25, .tool = ToolType::Blade, .sound = SoundType::Leaf, .tint = tint, .sway = 2, .fluff = k + "_fluff", .drops = std::move(drops)});
  };
  block::cypressLeaves = leaves("cypress", "檜木葉", Tint::None, {{"cypress_sapling", 1, 1, .07}, {"stick", 1, 1, .06}});
  block::camphorLeaves = leaves("camphor", "樟樹葉", Tint::Foliage, {{"camphor_sapling", 1, 1, .07}, {"aiyu", 1, 1, .06}, {"stick", 1, 1, .05}});
  block::cherryLeaves = leaves("cherry", "櫻花", Tint::None, {{"cherry_sapling", 1, 1, .07}, {"petals", 1, 1, .1}});
  leaves("palm", "椰葉", Tint::None, {{"coconut", 1, 1, .16}, {"fiber", 1, 1, .2}});

  block::bamboo = add<BambooBlock>("bamboo", "竹子", {.textures = "bamboo_stalk", .render = RenderType::Model, .opaque = false, .opacity = 0, .hardness = .7, .tool = ToolType::Axe, .sound = SoundType::Wood, .boxes = {{6, 0, 6, 10, 16, 10}}});
  block::bambooTop = add<BambooBlock>("bamboo_top", "竹梢", {.textures = "bamboo_stalk", .render = RenderType::Model, .opaque = false, .opacity = 0, .hardness = .5, .tool = ToolType::Axe, .sound = SoundType::Wood, .sway = 1, .boxes = {{6.5, 0, 6.5, 9.5, 16, 9.5}}, .cross = "bamboo_leaf", .crossScale = 1.7, .base = "bamboo"});
}

void BlockRegistry::registerPlants() {
  const BlockProps plant = {.render = RenderType::Cross, .opaque = false, .solid = false, .opacity = 0, .hardness = .05, .sound = SoundType::Leaf, .sway = 1, .cutout = true};
  auto with = [&plant](const char* texture, auto&& change) {
    BlockProps p = plant;
    p.textures = texture;
    change(p);
    return p;
  };
  auto none = [](BlockProps&) {};
  auto flower = [&](const char* key, const char* name, auto&& change, Support s = Support::Soil) { return add<SupportedBlock>(key, name, with(key, change), s); };

  block::tallgrass = flower("tallgrass", "野草", [](BlockProps& p) { p.tint = Tint::Grass; p.replaceable = true; p.drops = {{"fiber", 1, 1, .45}, {"rice_seed", 1, 1, .12}}; });
  block::fern = flower("fern", "山蕨", [](BlockProps& p) { p.tint = Tint::Foliage; p.replaceable = true; p.drops = {{"fiber", 1, 1, .5}, {"fern", 1, 1, .35}}; });
  block::silvergrass = flower("silvergrass", "芒草", [](BlockProps& p) { p.replaceable = true; p.tall = 1.35; p.drops = {{"fiber", 1, 2}}; });
  block::lily = flower("lily", "野百合", none);
  block::azalea = flower("azalea", "杜鵑", none);
  block::hydrangea = flower("hydrangea", "繡球花", none);
  block::daylily = flower("daylily", "金針花", none);
  block::mushroom = flower("mushroom", "野菇", [](BlockProps& p) { p.sway = 0; }, Support::Any);
  block::glowcap = flower("glowcap", "螢菇", [](BlockProps& p) { p.sway = 0; p.emission = 7; p.glow = 2; }, Support::Any);
  block::crystal = flower("crystal", "曦晶簇", [](BlockProps& p) { p.sway = 0; p.emission = 11; p.glow = 3; p.sound = SoundType::Glass; p.hardness = .8; p.tool = ToolType::Pick; p.drops = {{"dawn"}}; }, Support::Any);
  block::wildYam = flower("wild_yam", "野地瓜", [](BlockProps& p) { p.hasItem = false; p.drops = {{"yam", 1, 3}}; });
  add<SaplingBlock>("cypress_sapling", "檜木苗", with("cypress_sapling", none), TreeKind::Cypress);
  add<SaplingBlock>("camphor_sapling", "樟樹苗", with("camphor_sapling", none), TreeKind::Camphor);
  add<SaplingBlock>("cherry_sapling", "櫻花苗", with("cherry_sapling", none), TreeKind::Cherry);

  block::petals = add<SupportedBlock>("petals", "落櫻", {.textures = "petals", .render = RenderType::Model, .opaque = false, .solid = false, .opacity = 0, .hardness = .05, .sound = SoundType::Leaf, .boxes = {{0, 0, 0, 16, 1, 16}}, .cutout = true, .replaceable = true, .topOnly = true}, Support::Any);
  block::teabush = add<TeaBushBlock>("teabush", "茶樹", {.textures = "tea_leaves", .render = RenderType::Model, .opaque = false, .opacity = 0, .hardness = .4, .tool = ToolType::Axe, .sound = SoundType::Leaf, .boxes = {{1, 0, 1, 15, 11, 15}}, .cross = "tea_sprig", .cutout = true}, false);
  block::teabushCut = add<TeaBushBlock>("teabush_cut", "採過的茶樹", {.textures = "tea_leaves", .render = RenderType::Model, .opaque = false, .opacity = 0, .hardness = .4, .tool = ToolType::Axe, .sound = SoundType::Leaf, .boxes = {{1, 0, 1, 15, 9, 15}}, .cutout = true, .base = "teabush"}, true);

  for (int i = 0; i < 4; i++) {
    const std::string key = "yam_" + std::to_string(i);
    BlockProps p = with(key.c_str(), [i](BlockProps& q) { q.hasItem = false; q.jitter = false; q.drops = i == 3 ? std::vector<DropRule>{{"yam", 2, 4}} : std::vector<DropRule>{{"yam"}}; });
    add<CropBlock>(key, "地瓜苗", std::move(p), i);
  }
  for (int i = 0; i < 4; i++) {
    const std::string key = "rice_" + std::to_string(i);
    BlockProps p = with(key.c_str(), [i](BlockProps& q) { q.hasItem = false; q.jitter = false; q.drops = i == 3 ? std::vector<DropRule>{{"rice", 2, 3}, {"rice_seed", 1, 2}} : std::vector<DropRule>{{"rice_seed"}}; });
    add<CropBlock>(key, "稻苗", std::move(p), i);
  }

  auto seaPlant = [&](const char* key, const char* name, auto&& change) {
    BlockProps p = with(key, change);
    p.opacity = 1;
    p.jitter = false;
    return add<WaterPlantBlock>(key, name, std::move(p));
  };
  block::seagrass = seaPlant("seagrass", "海草", [](BlockProps& p) { p.drops = {{"fiber", 1, 1, .5}, {"fern", 1, 1, .35}}; });
  block::coralRed = seaPlant("coral_red", "紅珊瑚", [](BlockProps& p) { p.sway = 0; });
  block::coralGold = seaPlant("coral_gold", "金珊瑚", [](BlockProps& p) { p.sway = 0; });
  block::coralBlue = seaPlant("coral_blue", "藍珊瑚", [](BlockProps& p) { p.sway = 0; p.emission = 4; p.glow = 1; });
}

void BlockRegistry::registerFluids() {
  auto liquid = [this](const std::string& key, const char* name, const char* texture, Fluid kind, int level, const std::string& base) {
    const bool lava = kind == Fluid::Lava;
    return add<LiquidBlock>(key, name, {.textures = texture, .render = RenderType::Liquid, .opaque = false, .solid = false, .opacity = 1, .emission = lava ? 15 : kind == Fluid::Spring ? 3 : 0, .glow = lava ? 3 : 0, .hardness = -1, .sound = SoundType::Water, .replaceable = true, .hasItem = false, .base = base}, kind, level);
  };
  block::water = liquid("water", "水", "water", Fluid::Water, 0, "");
  for (int i = 1; i < 8; i++) liquid("water_" + std::to_string(i), "水", "water", Fluid::Water, i, "water");
  liquid("water_f", "水", "water", Fluid::Water, 8, "water");
  block::lava = liquid("lava", "岩漿", "lava", Fluid::Lava, 0, "");
  for (int i = 1; i < 4; i++) liquid("lava_" + std::to_string(i), "岩漿", "lava", Fluid::Lava, i, "lava");
  liquid("lava_f", "岩漿", "lava", Fluid::Lava, 8, "lava");
  block::spring = liquid("spring", "溫泉", "spring", Fluid::Spring, 0, "");
}

void BlockRegistry::registerBuilding() {
  using enum ToolType;
  auto build = [this](const std::string& key, const std::string& name, double hard, ToolType tool, int tier, SoundType sound = SoundType::Stone) {
    add<Block>(key, name, {.textures = key, .hardness = hard, .tool = tool, .tier = tier, .sound = sound, .category = BlockCategory::Build});
  };
  for (const auto& [k, n] : {std::pair{"cypress", "檜木板"}, {"camphor", "樟木板"}, {"cherry", "櫻木板"}, {"palm", "椰木板"}}) build(std::string(k) + "_planks", n, 1.6, Axe, 0, SoundType::Wood);
  build("bamboo_weave", "竹編牆", 1.2, Axe, 0, SoundType::Wood);
  build("stone_bricks", "石磚", 4.5, Pick, 1);
  build("marble_bricks", "大理石磚", 4.5, Pick, 1);
  build("slate_tiles", "石板瓦", 4.5, Pick, 1);
  build("red_bricks", "紅磚", 4.5, Pick, 1);
  build("red_tiles", "紅瓦", 3.5, Pick, 1);
  add<Block>("glass", "玻璃", {.textures = "glass", .render = RenderType::Glass, .opaque = false, .opacity = 0, .hardness = .4, .sound = SoundType::Glass, .cutout = true, .category = BlockCategory::Build});
  build("tile_peony", "牡丹花磚", 2.5, Pick, 1);
  build("tile_wave", "海波花磚", 2.5, Pick, 1);
  build("tile_star", "星芒花磚", 2.5, Pick, 1);
  build("tile_leaf", "蕉葉花磚", 2.5, Pick, 1);
  build("white_cloth", "素布", .6, Blade, 0, SoundType::Cloth);
  build("indigo_cloth", "藍染布", .6, Blade, 0, SoundType::Cloth);
  build("red_cloth", "紅布", .6, Blade, 0, SoundType::Cloth);
  build("copper_block", "銅磚", 5, Pick, 2, SoundType::Metal);
  build("jade_block", "玉磚", 6, Pick, 2, SoundType::Glass);

  // 半磚與階梯：木板、天然石材、磚瓦都做得出來
  const std::pair<std::string, std::string> shapes[] = {{"cypress_planks", "檜木"}, {"camphor_planks", "樟木"}, {"cherry_planks", "櫻木"}, {"palm_planks", "椰木"},
                                                        {"stone", "岩石"}, {"slate", "板岩"}, {"marble", "大理石"}, {"basalt", "玄武岩"}, {"coralstone", "咾咕石"}, {"mossrock", "苔岩"},
                                                        {"stone_bricks", "石磚"}, {"marble_bricks", "大理石磚"}, {"slate_tiles", "石板瓦"}, {"red_tiles", "紅瓦"}, {"red_bricks", "紅磚"}};
  for (const auto& [mat, name] : shapes) {
    const BlockProps& m = blocks_[byKey_.at(mat)]->props();
    BlockProps p = {.textures = m.textures, .render = RenderType::Model, .opaque = false, .hardness = m.hardness, .tool = m.tool, .tier = m.tier, .sound = m.sound, .category = BlockCategory::Build};
    p.boxes = {{0, 0, 0, 16, 8, 16}};
    add<SlabBlock>(mat + "_slab", name + "半磚", p, false);
    p.base = mat + "_slab";
    p.boxes = {{0, 8, 0, 16, 16, 16}};
    add<SlabBlock>(mat + "_slab_t", name + "半磚", p, true);
    for (const Direction d : kDirections) {
      p.base = d == Direction::East ? "" : mat + "_stairs_e";
      p.item = mat + "_stairs";
      p.boxes = rotated({{0, 0, 0, 16, 8, 16}, {0, 8, 8, 16, 16, 16}}, d);
      add<StairsBlock>(mat + "_stairs_" + kDirSuffix[static_cast<int>(d)], name + "階梯", p);
    }
  }
  add<FenceBlock>("fence", "竹籬", {.textures = "bamboo_stalk", .render = RenderType::Fence, .opaque = false, .opacity = 0, .hardness = 1.2, .tool = Axe, .sound = SoundType::Wood, .category = BlockCategory::Build});
}

void BlockRegistry::registerUtilities() {
  using enum ToolType;
  const BlockProps furniture = {.render = RenderType::Model, .opaque = false, .opacity = 0, .hardness = 1.8, .tool = Axe, .sound = SoundType::Wood, .category = BlockCategory::Utility};
  auto suffix = [](Direction d) { return std::string(kDirSuffix[static_cast<int>(d)]); };

  BlockProps bench = furniture;
  bench.textures = FaceTextures::column("bench_top", "camphor_planks", "bench_side");
  bench.boxes = {{0, 11, 0, 16, 15, 16}, {1, 0, 1, 4, 11, 4}, {12, 0, 1, 15, 11, 4}, {1, 0, 12, 4, 11, 15}, {12, 0, 12, 15, 11, 15}, {2, 3, 2, 14, 5, 14, "camphor_planks"}, {9, 15, 3, 13, 16, 11, "copper_block"}};
  add<WorkbenchBlock>("workbench", "木工台", bench);

  // 有方向的設施，以朝東的那一個為主方塊
  for (const bool lit : {false, true})
    for (const Direction d : kDirections) {
      BlockProps p = furniture;
      p.textures = FaceTextures::column("kiln_top", "red_bricks", "kiln_side", lit ? "kiln_front_lit" : "kiln_front", d);
      p.hardness = 4;
      p.tool = Pick;
      p.tier = 1;
      p.sound = SoundType::Stone;
      p.emission = lit ? 13 : 0;
      p.boxes = rotated({{0, 0, 0, 16, 11, 16}, {1, 11, 1, 15, 14, 15, "kiln_top"}, {4, 14, 2, 12, 16, 9, "kiln_top"}}, d);
      if (lit || d != Direction::East) p.base = "kiln_e";
      p.item = "kiln";
      add<KilnBlock>("kiln_" + suffix(d) + (lit ? "_lit" : ""), "陶窯", p, d, lit);
    }
  for (const Direction d : kDirections) {
    BlockProps p = furniture;
    p.textures = FaceTextures::column("chest_top", "camphor_planks", "chest_side", "chest_front", d);
    p.boxes = rotated({{1, 0, 1, 15, 13, 15}, {6.5, 6, 15, 9.5, 10, 16, "copper_block"}}, d);
    if (d != Direction::East) p.base = "chest_e";
    p.item = "chest";
    add<ChestBlock>("chest_" + suffix(d), "木箱", p);
  }
  for (const bool head : {false, true})
    for (const Direction d : kDirections) {
      BlockProps p = furniture;
      p.textures = "straw_mat";
      p.hardness = .5;
      p.tool = None;
      p.sound = SoundType::Cloth;
      p.boxes = rotated(head ? std::vector<BlockBox>{{0, 0, 0, 16, 2, 16}, {3, 2, 8, 13, 5, 14, "indigo_cloth"}} : std::vector<BlockBox>{{0, 0, 0, 16, 2, 16}, {1, 2, 3, 15, 4, 16, "red_cloth"}}, d);
      if (head || d != Direction::East) p.base = "mat_foot_e";
      p.item = "mat";
      add<MatBlock>(std::string("mat_") + (head ? "head_" : "foot_") + suffix(d), "草蓆", p, d, head);
    }
  // 門要記得自己是不是正被訊號撐開，這樣用手開關時才不會馬上彈回去；鐵門只聽訊號，開著就代表有訊號
  auto door = [&](const std::string& item, const char* name, const BlockProps& material, bool byHand) {
    for (const bool powered : {false, true})
      for (const bool upper : {false, true})
        for (const bool open : {false, true})
          for (const Direction d : kDirections) {
            if (!byHand && powered != open) continue;
            const DoorBlock::State state{d, upper, open, powered};
            BlockProps p = material;
            p.textures = item + (upper ? "_hi" : "_lo");
            p.boxes = rotated({open ? BlockBox{0, 0, 0, 3, 16, 16} : BlockBox{0, 0, 0, 16, 16, 3}}, d);
            if (powered || upper || open || d != Direction::East) p.base = item + "_lo_0_e";
            p.item = item;
            add<DoorBlock>(DoorBlock::keyOf(item, state, byHand), name, p, state, byHand);
          }
  };
  BlockProps wood = furniture, iron = furniture;
  wood.hardness = 1.6;
  iron.hardness = 4;
  iron.tool = Pick;
  iron.sound = SoundType::Metal;
  iron.category = BlockCategory::Signal;
  door("door", "木門", wood, true);
  door("iron_door", "鐵門", iron, false);
  for (const Direction d : kDirections) {
    BlockProps p = furniture;
    p.textures = "bamboo_stalk";
    p.solid = false;
    p.hardness = .6;
    p.boxes = rotated({{2, 0, 0, 4, 16, 2}, {12, 0, 0, 14, 16, 2}, {3, 2, .5, 13, 4, 1.5}, {3, 7, .5, 13, 9, 1.5}, {3, 12, .5, 13, 14, 1.5}}, d);
    if (d != Direction::East) p.base = "ladder_e";
    p.item = "ladder";
    add<LadderBlock>("ladder_" + suffix(d), "竹梯", p, d);
  }

  const BlockProps torch = {.textures = "bamboo_stalk", .render = RenderType::Model, .opaque = false, .solid = false, .opacity = 0, .emission = 14, .hardness = .05, .sound = SoundType::Wood, .category = BlockCategory::Utility};
  BlockProps floor = torch;
  floor.boxes = {{7, 0, 7, 9, 8, 9}, {6, 7, 6, 10, 10, 10, "camphor_bark"}, {6.5, 10, 6.5, 9.5, 14, 9.5, "flame", 3}};
  add<TorchBlock>("torch", "竹火把", floor);
  for (const Direction d : kDirections) {
    BlockProps p = torch;
    p.base = "torch";
    p.boxes = rotated({{7, 2, 2, 9, 11, 4}, {7, 5, 0, 9, 7, 2, "camphor_bark"}, {6, 9, 1, 10, 12, 5, "camphor_bark"}, {6.5, 12, 1.5, 9.5, 16, 4.5, "flame", 3}}, d);
    add<WallTorchBlock>("torch_" + suffix(d), "竹火把", p, d);
  }

  BlockProps lantern = furniture;
  lantern.textures = "lantern";
  lantern.hardness = .3;
  lantern.tool = None;
  lantern.sound = SoundType::Cloth;
  lantern.emission = 15;
  lantern.boxes = {{4, 4, 4, 12, 13, 12, "lantern", 2}, {3, 5, 3, 13, 12, 13, "lantern", 2}, {5, 13, 5, 11, 14, 11, "cherry_bark"}, {5, 3, 5, 11, 4, 11, "cherry_bark"}, {7.5, 0, 7.5, 8.5, 3, 8.5, "red_cloth"}, {7.5, 14, 7.5, 8.5, 16, 8.5, "cherry_bark"}};
  add<Block>("lantern", "紅燈籠", lantern);

  auto lamp = [&furniture](const char* texture, int glow) {
    BlockProps p = furniture;
    p.textures = texture;
    p.tool = None;
    p.sound = SoundType::Glass;
    p.boxes = {{1, 0, 1, 15, 2, 15, "copper_block"}, {1, 14, 1, 15, 16, 15, "copper_block"}, {1, 2, 1, 3, 14, 3, "copper_block"}, {13, 2, 1, 15, 14, 3, "copper_block"}, {1, 2, 13, 3, 14, 15, "copper_block"}, {13, 2, 13, 15, 14, 15, "copper_block"}, {4, 2, 4, 12, 14, 12, texture, glow}};
    return p;
  };
  BlockProps dawnLamp = lamp("dawn_glow", 3), beacon = lamp("dawn_dim", 0), beaconLit = lamp("dawn_glow", 3);
  dawnLamp.hardness = .8;
  dawnLamp.emission = beaconLit.emission = 15;
  beacon.hardness = beaconLit.hardness = -1;
  beacon.hasItem = beaconLit.hasItem = false;
  block::dawnLamp = add<Block>("dawn_lamp", "曦晶燈", dawnLamp);
  block::beacon = add<BeaconBlock>("beacon", "熄滅的燈芯", beacon);
  block::beaconLit = add<BeaconBlock>("beacon_lit", "燈塔燈芯", beaconLit);

  BlockProps cracker = furniture;
  cracker.textures = FaceTextures::column("cracker_top", "cracker_top", "cracker");
  cracker.hardness = .2;
  cracker.tool = None;
  cracker.sound = SoundType::Cloth;
  cracker.boxes = {{2, 0, 2, 14, 14, 14}, {7.5, 14, 7.5, 8.5, 16, 8.5, "white_cloth"}};
  block::cracker = add<CrackerBlock>("cracker", "爆竹筒", cracker);
}

// ───────────────────────── 硃砂與機關 ─────────────────────────

void BlockRegistry::registerSignals() {
  using enum ToolType;
  using Boxes = std::vector<BlockBox>;
  // 貼在表面的小零件：一碰就掉，不會擋路
  const BlockProps part = {.render = RenderType::Model, .opaque = false, .solid = false, .opacity = 0, .hardness = .05, .category = BlockCategory::Signal};
  const BlockProps machine = {.hardness = 2.4, .tool = Pick, .category = BlockCategory::Signal};
  auto with = [](BlockProps p, auto&& change) {
    change(p);
    return p;
  };
  auto facing = [](int face, const char* front, const char* back, const char* side) {
    std::array<std::string, 6> f;
    f.fill(side);
    f[static_cast<std::size_t>(face)] = front;
    f[static_cast<std::size_t>(oppositeFace(face))] = back;
    return FaceTextures::each(f);
  };

  for (int i = 0; i <= signal::kMax; i++) {
    BlockProps p = part;
    p.textures = "cinnabar_wire";
    p.render = RenderType::Wire;
    p.glow = (i + 7) / 8;
    p.hasItem = false;  // 物品是有自己模型的「硃砂」
    p.item = "cinnabar";
    if (i > 0) p.base = "wire_0";
    const BlockId id = add<WireBlock>("wire_" + std::to_string(i), "硃砂線", p, i);
    if (i == 0) block::wire = id;
  }
  add<SignalSourceBlock>("cinnabar_block", "硃砂磚", with(machine, [](BlockProps& p) { p.textures = "cinnabar_block"; p.hardness = 4; p.tier = 1; }));

  for (const bool lit : {true, false}) {
    BlockProps p = part;
    p.textures = "camphor_bark";
    p.sound = SoundType::Wood;
    p.emission = lit ? 7 : 0;
    p.item = "signal_torch";
    const char* head = lit ? "signal_glow" : "signal_dim";
    const int glow = lit ? 3 : 0;
    for (const int support : {3, 0, 1, 4, 5}) {
      if (support == 3) p.boxes = {{7, 0, 7, 9, 9, 9}, {6, 8, 6, 10, 12, 10, head, glow}, {6.5, 12, 6.5, 9.5, 13, 9.5, head, glow}};
      else p.boxes = rotated({{7, 2, 2, 9, 10, 4}, {7, 5, 0, 9, 7, 2}, {6, 9, 1, 10, 13, 5, head, glow}, {6.5, 13, 1.5, 9.5, 14, 4.5, head, glow}}, *horizontal(oppositeFace(support)));
      p.base = lit && support == 3 ? "" : "signal_torch";
      add<SignalTorchBlock>(SignalTorchBlock::keyOf(support, lit), "硃砂火把", p, support, lit);
    }
  }

  for (const bool on : {false, true})
    for (const int support : {3, 2, 0, 1, 4, 5})
      for (const bool alongX : {false, true}) {
        if (alongX && support != 3 && support != 2) continue;
        BlockProps p = part;
        p.textures = "stone";
        // 握把一階一階斜出去；扳到另一側就是打開
        Boxes boxes = {{5, 0, 4, 11, 3, 12}, {7, 2, 6, 9, 5, 9, "camphor_bark"}, {7, 4, 4, 9, 7, 7, "camphor_bark"}, {7, 6, 2, 9, 9, 5, "camphor_bark"}, {6.5, 8, 1, 9.5, 11, 4, on ? "signal_glow" : "signal_dim", on ? 2 : 0}};
        if (on)
          for (BlockBox& b : boxes) b = {b.x0, b.y0, 16 - b.z1, b.x1, b.y1, 16 - b.z0, b.texture, b.glow};
        p.boxes = attached(boxes, support, alongX);
        if (on || support != 3 || alongX) p.base = "lever_d_0";
        p.item = "lever";
        add<LeverBlock>(LeverBlock::keyOf(support, alongX, on), "拉桿", p, support, alongX, on);
      }
  for (const auto& [item, name, texture, ticks] : {std::tuple{"button_wood", "木按鈕", "camphor_planks", 30}, {"button_stone", "石按鈕", "stone", 20}})
    for (const bool pressed : {false, true})
      for (const int support : {3, 2, 0, 1, 4, 5}) {
        BlockProps p = part;
        p.textures = texture;
        p.sound = item == std::string_view("button_wood") ? SoundType::Wood : SoundType::Stone;
        const float h = pressed ? 1 : 2;
        p.boxes = attached({{5, 0, 5, 11, h, 11}, {6, h, 6, 10, h + 1, 10, pressed ? "signal_glow" : "signal_dim", pressed ? 2 : 0}}, support);
        if (pressed || support != 3) p.base = std::string(item) + "_d_0";
        p.item = item;
        add<ButtonBlock>(ButtonBlock::keyOf(item, support, pressed), name, p, support, pressed, ticks);
      }
  for (const auto& [item, name, texture, livingOnly] : {std::tuple{"plate_wood", "木壓力板", "camphor_planks", false}, {"plate_stone", "石壓力板", "stone", true}})
    for (const bool pressed : {false, true}) {
      BlockProps p = part;
      p.textures = texture;
      p.hardness = .5;
      p.sound = livingOnly ? SoundType::Stone : SoundType::Wood;
      p.tool = livingOnly ? Pick : Axe;
      p.boxes = {{1, 0, 1, 15, pressed ? 1.f : 2.f, 15}};
      if (pressed) p.base = item;
      add<PlateBlock>(std::string(item) + (pressed ? "_on" : ""), name, p, pressed, livingOnly);
    }

  for (const bool on : {false, true})
    for (int delay = 1; delay <= RepeaterBlock::kMaxDelay; delay++)
      for (const Direction d : kDirections) {
        BlockProps p = part;
        p.textures = "stone_bricks";
        const char* head = on ? "signal_glow" : "signal_dim";
        const int glow = on ? 2 : 0;
        const float z = 10.f - static_cast<float>(delay) * 2;  // 後面那根針離得越遠，延遲越久
        p.boxes = rotated({{0, 0, 0, 16, 2, 16}, {7, 2, z, 9, 3, 13, "cinnabar_wire", glow}, {6.5, 2, 12, 9.5, 6, 15, head, glow}, {6.5, 2, z, 9.5, 6, z + 3, head, glow}, {7.5, 2, 1, 8.5, 3, z, "cinnabar_wire", glow}}, d);
        if (on || delay > 1 || d != Direction::East) p.base = "repeater_e_1_0";
        p.item = "repeater";
        add<RepeaterBlock>(RepeaterBlock::keyOf(d, delay, on), "延遲器", p, d, delay, on);
      }
  for (const bool on : {false, true})
    for (int face = 0; face < 6; face++) {
      BlockProps p = machine;
      p.textures = facing(face, "observer_front", on ? "observer_back_on" : "observer_back", "observer_side");
      if (on || face) p.base = "observer_e_0";
      p.item = "observer";
      add<ObserverBlock>(ObserverBlock::keyOf(face, on), "偵測器", p, face, on);
    }

  for (const bool on : {false, true}) {
    BlockProps p = machine;
    p.textures = on ? "signal_lamp_on" : "signal_lamp";
    p.emission = on ? 15 : 0;
    p.glow = on ? 3 : 0;
    p.hardness = .5;
    p.tool = None;
    p.sound = SoundType::Glass;
    if (on) p.base = "signal_lamp";
    add<SignalLampBlock>(on ? "signal_lamp_on" : "signal_lamp", "硃砂燈", p, on);
  }

  for (const bool sticky : {false, true}) {
    const std::string item = sticky ? "sticky_piston" : "piston";
    const char* name = sticky ? "黏活塞" : "活塞";
    // 以朝上為準：底座、桿子，以及推東西的那片板子
    const BlockBox base{0, 0, 0, 16, 12, 16}, stub{6, 12, 6, 10, 16, 10, "copper_block"}, rod{6, 0, 6, 10, 12, 10, "copper_block"};
    const Boxes plate = sticky ? Boxes{{0, 12, 0, 16, 15, 16, "piston_plate"}, {0, 15, 0, 16, 16, 16, "piston_sticky"}} : Boxes{{0, 12, 0, 16, 16, 16, "piston_plate"}};
    auto shape = [&](std::initializer_list<BlockBox> first, bool withPlate, int face) {
      Boxes all = first;
      if (withPlate) all.insert(all.end(), plate.begin(), plate.end());
      return attached(all, oppositeFace(face));
    };
    BlockProps p = machine;
    p.textures = "piston_body";
    p.render = RenderType::Model;
    p.opaque = false;
    for (const bool extended : {false, true})
      for (const int face : {2, 0, 1, 3, 4, 5}) {
        BlockProps q = p;
        q.boxes = extended ? shape({base, stub}, false, face) : shape({base}, true, face);
        if (extended || face != 2) q.base = item + "_u_0";
        q.item = item;
        add<PistonBlock>(PistonBlock::keyOf(item, face, extended), name, q, face, sticky, extended);
      }
    for (int face = 0; face < 6; face++) {
      BlockProps q = p;
      q.opacity = 0;
      q.boxes = shape({rod}, true, face);
      q.hasItem = false;
      q.item = item;
      if (face) q.base = item + "_head_e";
      add<PistonHeadBlock>(PistonBlock::headKeyOf(item, face), name, q, face);
    }
  }
  block::moving = add<MovingBlock>("moving", "移動中的方塊", {.render = RenderType::None, .opaque = false, .opacity = 0, .hardness = -1, .hasItem = false});

  for (const bool triggered : {false, true})
    for (int face = 0; face < 6; face++) {
      BlockProps p = machine;
      p.textures = facing(face, "dispenser_front", "dispenser_side", "dispenser_side");
      p.hardness = 4;
      p.tier = 1;
      if (triggered || face) p.base = "dispenser_e_0";
      p.item = "dispenser";
      add<DispenserBlock>(DispenserBlock::keyOf(face, triggered), "發射器", p, face, triggered);
    }
  for (const bool powered : {false, true})
    for (int note = 0; note < NoteBlock::kNotes; note++) {
      BlockProps p = machine;
      p.textures = FaceTextures::column("note_top", "note_side", "note_side");
      p.hardness = 1.6;
      p.tool = Axe;
      p.sound = SoundType::Wood;
      if (powered || note) p.base = "note_0_0";
      p.item = "note";
      add<NoteBlock>(NoteBlock::keyOf(note, powered), "音磚", p, note, powered);
    }
}

}  // namespace fy
