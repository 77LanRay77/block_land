#include "item/ItemRegistry.h"

#include <stdexcept>

#include "item/ItemTypes.h"

namespace fy {

namespace {

using Boxes = std::vector<ModelBox>;
using enum ItemCategory;

BlockId blockNamed(const char* key) { return BlockRegistry::get().find(key); }

// ── 幾種共用的造型 ──

Boxes lump(Color a, Color b, Color c) {
  return {{-1.6, -1, 0, 7, 6, 6.4, a, 0, 0, .3}, {2.6, .4, 1, 5, 5.4, 5, b, 0, 0, -.4}, {0, 2.8, -.6, 4.6, 3.6, 4.4, c, 0, 0, .8}};
}
Boxes ingot(Color a, Color b, Color c) {
  return {{0, -1.6, 0, 13, 3, 6.4, a, 0, 0, .35}, {0, .6, 0, 11, 2, 4.8, b, 0, 0, .35}, {0, 1.7, 0, 9, .5, 3, c, 0, 0, .35}};
}
Boxes yamShape(Color skin, Color ends, Color shine) {
  return {{0, 0, 0, 10, 5.6, 5.6, skin, 0, 0, 0, .35}, {-4.6, -1.8, 0, 3.4, 3.6, 3.6, ends, 0, 0, 0, .35}, {4.8, 1.8, 0, 3, 3, 3, ends, 0, 0, 0, .35}, {.6, 1.4, 2.2, 5, 1, 1.6, shine, 0, 0, 0, .35}};
}
Boxes meatShape(Color dark, Color light, Color bone) {
  return {{0, .6, 0, 9.6, 6.4, 5, dark, 0, 0, 0, -.2}, {-.6, 1, 1.4, 6.4, 3.4, 3.4, light, 0, 0, 0, -.2}, {6, -1.6, 0, 4, 1.6, 1.6, bone, 0, 0, 0, -.4}, {8, -2.6, 0, 1.8, 2.4, 2, bone, 0, 0, 0, -.4}};
}
Boxes fishShape(Color back, Color belly, Color fin) {
  return {{0, 0, 0, 10, 5, 2.6, back}, {0, -1.2, .3, 8, 2, 2.6, belly}, {6, 0, 0, 2.4, 6, 1.4, fin}, {-3.6, .8, 1.3, 1, 1, .6, 0x14202a}, {0, 3, 0, 4, 1.4, 1, fin}};
}
Boxes clawShape(Color shell, Color tip, Color shine) {
  return {{-3.4, -3, 0, 7, 3, 3, shell, 0, 0, 0, .5}, {1.6, .6, 0, 6.4, 6.4, 3.6, shell, 0, 0, 0, .5}, {3, 5.4, 0, 2.6, 5.4, 3, tip, 0, 0, 0, .2}, {6, 3.4, 0, 2, 4.6, 2.6, tip, 0, 0, 0, -.5}, {1.6, 1, 1.8, 3.4, 3, .5, shine, 0, 0, 0, .5}};
}
Boxes tubeShape(Color inside) {
  return {{0, -1, 0, 6.4, 11, 6.4, 0xa8bb58}, {0, -3.6, 0, 6.9, .9, 6.9, 0x7d8f3e}, {0, 1.6, 0, 6.9, .9, 6.9, 0x7d8f3e}, {3.6, 1, 0, 1, 7, 1, 0x7a4a2c}, {0, 4.7, 0, 4.8, .45, 4.8, inside}};
}

// 三截燒黑的木頭，切口留著灰白的木紋
Boxes charcoalModel() {
  Boxes all;
  auto log = [&all](double x, double y, double z, double turn, Color bark) {
    all.push_back({x, y, z, 4.4, 4.4, 11, bark, 0, 0, turn});
    all.push_back({x, y, z, 3.2, 3.2, 11.3, 0x837c77, 0, 0, turn});
    all.push_back({x, y, z, 1.8, 1.8, 11.6, 0x1c1918, 0, 0, turn});
  };
  log(-2.8, -2.4, 0, .18, 0x2c2828);
  log(2.6, -2.4, .4, -.12, 0x363130);
  log(-.2, 1.7, 0, .06, 0x423c3a);
  return all;
}

}  // namespace

const std::vector<ModelBox>& skyLanternModel() {
  static const Boxes model = {{0, 1, 0, 9, 11, 9, 0xffb35c, .8}, {0, 7, 0, 7, 2, 7, 0xff9a48, .7}, {0, -5.4, 0, 7, 1.6, 7, 0xff8038, 1.1}, {0, -7, 0, 8, .8, 1, 0x7a4a2c}, {0, -7, 0, 1, .8, 8, 0x7a4a2c}};
  return model;
}

const ItemRegistry& ItemRegistry::get() {
  static const ItemRegistry registry;
  return registry;
}

const Item* ItemRegistry::find(std::string_view key) const {
  const auto it = byKey_.find(key);
  return it == byKey_.end() ? nullptr : it->second;
}

const Item& ItemRegistry::operator[](std::string_view key) const {
  const Item* item = find(key);
  if (!item) throw std::out_of_range("沒有這種物品：" + std::string(key));
  return *item;
}

template <class T, class... Args> T& ItemRegistry::add(ItemInfo info, Args&&... args) {
  auto item = std::make_unique<T>(std::move(info), std::forward<Args>(args)...);
  T& ref = *item;
  ref.index_ = static_cast<int>(items_.size());
  items_.push_back(std::move(item));
  byKey_[ref.key()] = &ref;
  return ref;
}

ItemRegistry::ItemRegistry() {
  registerBlocks();
  registerMaterials();
  registerFood();
  registerTools();
  registerGear();
}

void ItemRegistry::registerBlocks() {
  const std::unordered_map<std::string, double> fuel = {{"cypress_log", 18}, {"camphor_log", 18}, {"cherry_log", 18}, {"palm_log", 18}, {"cypress_planks", 9}, {"camphor_planks", 9}, {"cherry_planks", 9}, {"palm_planks", 9}, {"bamboo", 5}, {"bamboo_weave", 5}, {"cypress_sapling", 4}, {"camphor_sapling", 4}, {"cherry_sapling", 4}};
  const std::unordered_map<std::string, std::string> notes = {{"cracker", "放下後對它按{use}點燃，快跑！"},
                                                              {"torch", "霧魅怕光，拿在手上就不敢靠近。按{swap_hands}可以換到副手"},
                                                              {"lantern", "比火把更亮，照得更遠"},
                                                              {"workbench", "按{use}打開 3×3 的合成格"},
                                                              {"kiln", "燒陶、煉銅、烤地瓜"},
                                                              {"chest", "收納 24 格"},
                                                              {"mat", "晚上睡覺，並記住重生點"},
                                                              {"ladder", "靠著牆往上爬"},
                                                              {"crystal", "敲開能得到曦晶"},
                                                              {"glowcap", "洞穴裡會發光的菇"},
                                                              {"cinnabar_ore", "地底的紅色礦脈，銅鎬以上才挖得動，會掉出好幾份硃砂"},
                                                              {"cinnabar_block", "永遠送出最強的訊號，也方便收納"},
                                                              {"signal_torch", "一直送出訊號；底座收到訊號時反而會熄滅"},
                                                              {"lever", "按{use}扳動，訊號會一直維持"},
                                                              {"button_wood", "按{use}送出 1.5 秒的訊號"},
                                                              {"button_stone", "按{use}送出 1 秒的訊號"},
                                                              {"plate_wood", "人、動物或掉落物壓在上面，就會送出訊號"},
                                                              {"plate_stone", "只有人和動物踩得動，掉落物壓不下去"},
                                                              {"repeater", "把變弱的訊號重新補滿，只往前走。按{use}調整延遲"},
                                                              {"observer", "正面盯著的方塊一有變化，就從背後送出短短的訊號"},
                                                              {"signal_lamp", "收到訊號就亮"},
                                                              {"piston", "收到訊號就往前推，最多推得動 12 個方塊"},
                                                              {"sticky_piston", "推出去之後，縮回來時會把前面的方塊一起拉回來"},
                                                              {"dispenser", "收到訊號就射出一樣東西：竹箭、爆竹、煙火、天燈、水…"},
                                                              {"note", "按{use}換音高，收到訊號就演奏；下面的方塊決定音色"},
                                                              {"iron_door", "用手推不開，只聽訊號的話"}};
  const BlockRegistry& blocks = BlockRegistry::get();
  for (int id = 1; id < blocks.count(); id++) {
    const Block& b = blocks[static_cast<BlockId>(id)];
    if (!b.props().hasItem) continue;
    constexpr ItemCategory kCategories[] = {Nature, Build, Utility, Signal};
    ItemInfo info{.key = b.itemKey(), .name = b.name(), .category = kCategories[static_cast<int>(b.props().category)]};
    if (const auto it = fuel.find(info.key); it != fuel.end()) info.fuelSeconds = it->second;
    if (const auto it = notes.find(info.key); it != notes.end()) info.description = it->second;
    if (info.key == "mushroom") {
      info.description = "可以直接吃，烤過更好";
      add<FoodItem>(std::move(info), Nutrition{.satiety = 2}, BlockId{0}, b.id());
    } else {
      add<BlockItem>(std::move(info), b.id());
    }
  }
}

void ItemRegistry::registerMaterials() {
  add<Item>({.key = "stick", .name = "木枝", .model = {{0, 0, 0, 1.7, 15, 1.7, 0x8d6140}, {1.2, 3, 0, 1.2, 3.4, 1.2, 0xa5744c, 0, 0, 0, -.7}}, .tilt = {0, .3, -.7}, .fuelSeconds = 4});
  add<Item>({.key = "fiber", .name = "草纖維", .model = {{-2, 0, 0, 1, 13, 1, 0xa9b95c, 0, 0, 0, .16}, {0, .4, .6, 1, 14, 1, 0xc3cf78}, {2, 0, 0, 1, 12.6, 1, 0x94a84c, 0, 0, 0, -.18}, {0, -1, 0, 5, 1.6, 2.4, 0x7d8f3e}}, .tilt = {0, .3, -.4}, .fuelSeconds = 2, .description = "割草得來，能搓成繩、織成布"});
  add<Item>({.key = "coal", .name = "煤炭", .model = lump(0x26262e, 0x33333d, 0x44444f), .fuelSeconds = 80, .description = "從煤層挖出來的好燃料，也能做火把"});
  add<Item>({.key = "charcoal", .name = "木炭", .model = charcoalModel(), .fuelSeconds = 80, .description = "原木放進陶窯燒成的，和煤炭一樣耐燒"});
  add<DustItem>({.key = "cinnabar", .name = "硃砂", .category = Signal, .model = {{0, -2.6, 0, 11, 2, 9, 0x9c2318, .15, 0, .2}, {-.6, -1, .3, 7.6, 2, 6.4, 0xc4331f, .25, 0, -.2}, {.2, .6, 0, 4.4, 1.8, 4, 0xe85a35, .4, 0, .4}, {4.4, -1.2, 2.6, 1.6, 1.6, 1.6, 0xe85a35, .4, 0, .6}, {-4.6, -1.2, -2, 1.4, 1.4, 1.4, 0xc4331f, .25, 0, .3}}, .tilt = {.15, .5, 0}, .description = "撒在地上會自己連成線，把訊號傳到 15 格遠"}, block::wire);
  add<Item>({.key = "raw_copper", .name = "銅礦石", .model = lump(0x7d6a60, 0xc2703f, 0xdd8f58), .description = "放進陶窯煉成銅錠"});
  add<Item>({.key = "raw_iron", .name = "鐵礦石", .model = lump(0x7d7672, 0xb48d76, 0xd3b39d), .description = "放進陶窯煉成鐵錠"});
  add<Item>({.key = "sulfur", .name = "硫磺", .model = lump(0xc7a724, 0xe3c93c, 0xf5e36d), .description = "爆竹與煙火的原料"});
  add<Item>({.key = "copper", .name = "銅錠", .model = ingot(0xa95a33, 0xcc7a4b, 0xf0ae83)});
  add<Item>({.key = "iron", .name = "鐵錠", .model = ingot(0x8f8a88, 0xb9b4b0, 0xe6e2de)});
  add<Item>({.key = "jade", .name = "玉石", .model = {{0, 0, 0, 7, 9, 5, 0x2f9c74, 0, 0, 0, .2}, {1.4, 1.6, 1.4, 4, 5, 4, 0x6fd3a6, 0, 0, 0, .2}, {-2.6, -2.4, .8, 4, 4.4, 3.6, 0x227a59, 0, 0, 0, -.3}}, .description = "最堅韌的工具材料"});
  add<Item>({.key = "dawn", .name = "曦晶", .model = {{0, 0, 0, 4, 12, 4, 0xffb070, .5, 0, .5}, {-3.2, -2.4, .6, 3, 7.4, 3, 0xff8a78, .45, 0, 0, .35}, {3.2, -2, .4, 3, 8, 3, 0xffd694, .55, 0, 0, -.32}}, .description = "燈塔的燈芯需要 5 顆"});
  add<Item>({.key = "hide", .name = "獸皮", .model = {{0, 0, 0, 11, 9, 1.4, 0xa4714a}, {0, 5, 0, 5, 3, 1.3, 0x8d5e3c}, {-5, -4, 0, 3, 4, 1.3, 0x8d5e3c}, {5, -4, 0, 3, 4, 1.3, 0x8d5e3c}, {0, 0, .8, 7, 5, .4, 0xc79a72}}});
  add<Item>({.key = "feather", .name = "藍鵲羽", .model = {{0, 1, 0, 3.4, 11, .7, 0x3167c9}, {0, 6.6, 0, 2.4, 2, .7, 0xeef3fb}, {0, -5.4, 0, .8, 4, .8, 0xe9e2cf}, {.9, 1, .3, 1.2, 9, .5, 0x5a8de6}}, .tilt = {0, .3, -.7}, .description = "做竹箭用的尾羽"});
  add<Item>({.key = "mist", .name = "霧絲", .model = {{0, 1.6, 0, 10, 2, 2, 0xc9cfe6, .12, 0, 0, .2}, {-.6, -.8, .8, 11, 2, 2, 0xe4e8f6, .12, 0, 0, -.12}, {.6, -3.4, 0, 9, 2, 2, 0xadb5d6, .12, 0, 0, .1}}, .description = "霧魅留下的絲，能做平安符"});
  add<Item>({.key = "glow", .name = "燐粉", .model = {{-2, -2, 0, 4, 4, 4, 0x4fe0c0, .8}, {2.4, -2.4, 1, 3, 3, 3, 0x8ff5d8, .9}, {.4, 1.6, .4, 3.4, 3.4, 3.4, 0xc3ffec, 1}}, .description = "燐火散去後的粉末"});
  add<Item>({.key = "tealeaf", .name = "茶菁", .model = {{0, -3, 0, 1, 6, 1, 0x7c9c48}, {-3, .6, 0, 6, 2.6, 1, 0x6fa04a, 0, 0, 0, -.6}, {3, .6, 0, 6, 2.6, 1, 0x82b558, 0, 0, 0, .6}, {0, 3.6, 0, 2.4, 6, 1, 0xa9d36e}}, .tilt = {0, .3, 0}, .description = "放進陶窯焙成熱茶"});
  add<Item>({.key = "rice", .name = "稻米", .model = {{-2.6, -1, 0, 1.6, 9, 1.6, 0xd9bd5a, 0, 0, 0, .3}, {0, 0, 0, 1.6, 11, 1.6, 0xe8d078}, {2.6, -1, 0, 1.6, 9, 1.6, 0xd9bd5a, 0, 0, 0, -.3}, {0, -2.6, 0, 5, 1.8, 2.6, 0xa8913c}}, .description = "放進陶窯炊成飯糰"});
  add<SeedItem>({.key = "rice_seed", .name = "稻種", .model = {{-2.4, -1, 0, 1.8, 3.2, 1.6, 0xd6bc62, 0, 0, 0, .4}, {2, .6, .6, 1.8, 3.2, 1.6, 0xead68c, 0, 0, 0, -.3}, {0, -3, 1, 1.8, 3.2, 1.6, 0xc2a74c, 0, 0, 0, 1}, {.4, 3, 0, 1.8, 3.2, 1.6, 0xdcc570, 0, 0, 0, .1}}, .description = "用鋤頭翻土後種下，靠近水長得快"}, blockNamed("rice_0"));
}

void ItemRegistry::registerFood() {
  auto food = [this](const char* key, const char* name, Nutrition n, Boxes model, const char* note = "", BlockId sprout = 0) { add<FoodItem>({.key = key, .name = name, .category = Food, .model = std::move(model), .description = note}, n, sprout); };
  food("yam", "地瓜", {.satiety = 2}, yamShape(0xb4506a, 0x983f58, 0xcf7286), "可以吃，也可以種在耕地上", blockNamed("yam_0"));
  food("roast_yam", "烤地瓜", {.satiety = 7}, yamShape(0x8a4a30, 0x6b3624, 0xffb347));
  food("aiyu", "愛玉子", {.satiety = 2}, {{0, 0, 0, 6.4, 8.4, 6.2, 0x6f8f3e, 0, 0, 0, -.25}, {-1, -1, .6, 5.6, 6, 5.8, 0x86a84c, 0, 0, 0, -.25}, {1.2, 4.8, 0, 2.6, 1.6, 2.6, 0x54702e, 0, 0, 0, -.25}, {1.8, 1.4, 3, 1, 1, .5, 0xcfdc9a}, {-1.6, .6, 3.4, 1, 1, .5, 0xcfdc9a}, {.4, -2.6, 3.4, 1, 1, .5, 0xcfdc9a}}, "長在樟樹上，洗一洗就變愛玉凍");
  food("aiyu_jelly", "愛玉凍", {.satiety = 8, .healing = 3}, {{0, -1.6, 0, 11, 5, 11, 0xe9e4d6}, {0, 1, 0, 9.4, .8, 9.4, 0xffd56a}, {-2, 1.8, 1, 3, 1.8, 3, 0xffe08c}, {2.2, 1.7, -1.4, 2.8, 1.6, 2.8, 0xffcb52}, {1.6, 2, 2.6, 2, 1.2, 2, 0xb9dc6c}, {0, -4.6, 0, 7, 1, 7, 0xcfc8b4}}, "清涼消暑，還能回復一點生命");
  food("coconut", "椰子", {.satiety = 4}, {{0, 0, 0, 9, 9, 9, 0x6b4a30, 0, 0, .4}, {0, 4.4, 0, 5.4, 1.2, 5.4, 0xf4eee0, 0, 0, .4}, {0, 0, 0, 9.6, 5, 7, 0x7d5a3c, 0, 0, .4}});
  food("raw_meat", "生肉", {.satiety = 2}, meatShape(0xc5484c, 0xe58c8a, 0xf0e6d6), "烤過比較好");
  food("roast_meat", "烤山豬肉", {.satiety = 9}, meatShape(0x8a4a28, 0xb8703e, 0xf0e6d6));
  food("raw_fish", "鮮魚", {.satiety = 2}, fishShape(0x5b8fb0, 0xdce8ee, 0x3f6d8c), "黑熊最喜歡");
  food("roast_fish", "烤魚", {.satiety = 7}, fishShape(0xa8703c, 0xd9a766, 0x7d4c26));
  food("crab", "岩蟹螯", {.satiety = 2}, clawShape(0x66707b, 0x98a2ac, 0x808a94));
  food("roast_crab", "烤蟹螯", {.satiety = 8}, clawShape(0xc9502e, 0xee8250, 0xf6b184));
  food("roast_mushroom", "烤野菇", {.satiety = 5}, {{0, -2, 0, 3, 7, 3, 0xd9bb8c}, {0, 2.6, 0, 11, 3.4, 9, 0x7a4526}, {0, 4.6, 0, 7, 1.6, 6, 0x9c5f36}});
  food("riceball", "飯糰", {.satiety = 9}, {{0, -1.6, 0, 11, 5, 4.6, 0xf6f3ea}, {0, 2, 0, 7.4, 3.4, 4.6, 0xfffdf6}, {0, 4.4, 0, 3.6, 2, 4.2, 0xf6f3ea}, {0, -2.4, 0, 5, 4, 5, 0x23342c}});
  food("tea", "熱茶", {.satiety = 3, .healing = 4, .swiftSeconds = 75}, {{0, -1, 0, 9, 7, 9, 0xe9e4d6}, {0, 2.6, 0, 7.4, .6, 7.4, 0x9c6a2e}, {0, -4.8, 0, 6, 1, 6, 0xcfc8b4}, {0, 0, 4.6, 5, 3, .4, 0x2f7a6a}}, "回復生命，並讓腳步輕快一陣子");
  food("stew", "山產鍋", {.satiety = 16, .healing = 6}, {{0, -1.4, 0, 12, 6, 12, 0x5a4a44}, {0, 1.8, 0, 10, .8, 10, 0xb5652c}, {-2, 2.6, 1, 3, 1.6, 3, 0xc5723a}, {2.4, 2.6, -1.4, 3, 1.4, 3, 0xe8c98f}, {1, 2.7, 2.6, 2, 1.2, 2, 0x7aa04e}, {-7, .4, 0, 2, 1.4, 4, 0x42352f}, {7, .4, 0, 2, 1.4, 4, 0x42352f}}, "旅途中最豐盛的一餐");
}

void ItemRegistry::registerTools() {
  struct Tier {
    const char *key, *name;
    Color body, edge;
    double speed;
    int durability;
    double damage;
  };
  const Tier tiers[] = {{"wood", "木", 0xa97c50, 0xcda06c, 2.2, 70, 0}, {"stone", "石", 0x7a838e, 0xa7afb7, 3.4, 150, 1}, {"copper", "銅", 0xbd6c40, 0xeaa070, 4.8, 290, 2}, {"iron", "鐵", 0xb0aaa6, 0xebe7e2, 6.5, 560, 3.2}, {"jade", "玉", 0x2c9870, 0x86e6ba, 9.5, 1600, 5}};
  int level = 0;
  for (const Tier& t : tiers) {
    level++;
    const Color handle = level == 5 ? 0x4a3328 : 0x8d6140, a = t.body, b = t.edge;
    const Boxes grip = {{0, -2, 0, 1.7, 15, 1.7, handle}, {0, 3.6, 0, 2.3, 1.2, 2.3, level > 3 ? 0xc98a4a : 0xc3cf78}};
    auto withGrip = [&grip](Boxes head) {
      head.insert(head.begin(), grip.begin(), grip.end());
      return head;
    };
    auto info = [&](const char* type, const char* name, Boxes model) { return ItemInfo{.key = std::string(t.key) + "_" + type, .name = std::string(t.name) + name, .category = Tool, .maxStack = 1, .model = std::move(model), .tilt = {0, -.35, -.75}, .fuelSeconds = level == 1 ? 6. : 0.}; };
    auto stats = [&](ToolType type, double damage, double cooldown) { return ToolItem::Stats{{type, level, t.speed}, damage, cooldown, t.durability}; };
    add<ToolItem>(info("pick", "鎬", withGrip({{0, 5.6, 0, 4, 2.8, 2.6, a}, {-4.3, 5, 0, 5.2, 2.2, 2, a, 0, 0, 0, .3}, {4.3, 5, 0, 5.2, 2.2, 2, a, 0, 0, 0, -.3}, {-7.2, 3.6, 0, 2.6, 1.6, 1.5, b, 0, 0, 0, .75}, {7.2, 3.6, 0, 2.6, 1.6, 1.5, b, 0, 0, 0, -.75}})), stats(ToolType::Pick, 2 + t.damage * .6, .45));
    add<ToolItem>(info("axe", "斧", withGrip({{0, 5, 0, 3, 3.4, 2.4, a}, {3.2, 5, 0, 4, 5.4, 1.7, a}, {5.7, 5, 0, 1.4, 7.6, 1.2, b}})), stats(ToolType::Axe, 3.5 + t.damage, .7));
    add<ToolItem>(info("shovel", "鏟", withGrip({{0, 6.4, 0, 5.2, 5.4, 1.3, a}, {0, 9.4, 0, 3.6, 1.8, 1.1, b}})), stats(ToolType::Shovel, 1.6 + t.damage * .5, .4));
    add<ToolItem>(info("blade", "刀", {{0, -5.4, 0, 1.7, 5.6, 1.8, handle}, {0, -2.4, 0, 3.6, 1.2, 2.4, 0xc98a4a}, {.1, 1.6, 0, 2.7, 7.2, 1, a}, {.9, 6.8, 0, 2.5, 5, .9, a, 0, 0, 0, -.24}, {1.35, 2, 0, .8, 7.6, 1.1, b}, {2.2, 7.2, 0, .8, 4.8, 1, b, 0, 0, 0, -.24}}), stats(ToolType::Blade, 4 + t.damage * 1.25, .38));
    ItemInfo hoe = info("hoe", "鋤", withGrip({{2.6, 5.8, 0, 6, 1.8, 2, a}, {5.4, 4, 0, 1.4, 4.4, 3.4, b}}));
    hoe.description = "對著草地或土壤按{use}，翻成耕地";
    add<HoeItem>(std::move(hoe), stats(ToolType::Hoe, 1.4 + t.damage * .4, .4));
  }
  add<BowItem>({.key = "bow", .name = "竹弓", .category = Tool, .maxStack = 1, .model = {{0, 0, 0, 1.8, 5, 1.8, 0x7a4a2c}, {-.9, 4.6, 0, 1.5, 5, 1.4, 0xb5c766, 0, 0, 0, .3}, {-.9, -4.6, 0, 1.5, 5, 1.4, 0xb5c766, 0, 0, 0, -.3}, {-3, 8, 0, 1.2, 4, 1.2, 0x94a84c, 0, 0, 0, .75}, {-3, -8, 0, 1.2, 4, 1.2, 0x94a84c, 0, 0, 0, -.75}, {-4.2, 0, 0, .4, 18, .4, 0xefe8d6}}, .tilt = {0, -.3, 0}, .description = "按住{use}拉弓，放開射出；需要竹箭"});
  add<ArrowItem>({.key = "arrow", .name = "竹箭", .category = Tool, .model = {{0, 0, 0, .9, 14, .9, 0xb5c766}, {0, 7.6, 0, 2, 2.6, 1, 0x7a838e}, {0, -6, 0, 3, 3, .5, 0x3167c9}, {0, -6, 0, .5, 3, 3, 0xeef3fb}}, .tilt = {0, .3, -.75}});
  add<FishingRodItem>({.key = "rod", .name = "竹釣竿", .category = Tool, .maxStack = 1, .model = {{-2, -1, 0, 1.2, 17, 1.2, 0xb5c766, 0, 0, 0, -.5}, {-5.2, -6.6, 0, 1.7, 5, 1.7, 0x7a4a2c, 0, 0, 0, -.5}, {2.1, 1.4, 0, .35, 10, .35, 0xefe8d6}, {2.1, -4.2, 0, 1.6, 1.8, 1.6, 0xe0402c}, {2.1, -5.6, 0, 1.4, 1, 1.4, 0xf6f3ea}}, .tilt = {0, -.3, 0}, .description = "對著水面按{use}拋竿，浮標沉下去時再按一次"});
}

void ItemRegistry::registerGear() {
  add<TubeItem>({.key = "tube", .name = "竹筒", .category = Utility, .maxStack = 16, .model = tubeShape(0x4c5a26), .description = "對水面按{use}可以裝水"});
  add<WaterTubeItem>({.key = "tube_water", .name = "裝水的竹筒", .category = Utility, .maxStack = 16, .model = tubeShape(0x4fb7c9), .description = "把水倒在任何地方，種稻子很方便"});
  add<ArmorItem>({.key = "vest", .name = "鹿皮背心", .category = Utility, .maxStack = 1, .model = {{0, 0, 0, 9, 11, 4, 0xa4714a}, {-4, 4.4, 0, 3, 3, 4.2, 0x8d5e3c}, {4, 4.4, 0, 3, 3, 4.2, 0x8d5e3c}, {0, 1, 2.1, 1.4, 9, .4, 0x6b4630}, {-2.4, -2, 2.1, 1.2, 1.2, .5, 0xf0ece0}, {2.4, -2, 2.1, 1.2, 1.2, .5, 0xf0ece0}}, .description = "帶在身上，受到的傷害減少兩成"}, .2);
  Boxes mail = {{0, 0, 0, 9.4, 11, 4.4, 0x8d5e3c}, {-4.4, 4.6, 0, 3.6, 3, 4.8, 0xcc7a4b}, {4.4, 4.6, 0, 3.6, 3, 4.8, 0xcc7a4b}};
  for (const int x : {-1, 0, 1})
    for (const int y : {-1, 0, 1}) mail.push_back({x * 3., y * 3.4, 2.4, 2.6, 2.9, .6, (x + y) & 1 ? 0xeaa070 : 0xcc7a4b});
  add<ArmorItem>({.key = "mail", .name = "銅片甲", .category = Utility, .maxStack = 1, .model = std::move(mail), .description = "帶在身上，受到的傷害減少四成"}, .4);
  add<ArmorItem>({.key = "amulet", .name = "平安符", .category = Utility, .maxStack = 1, .model = {{0, -1, 0, 8, 10, 2, 0xc42a26}, {0, 4.6, 0, 6, 1.6, 2.2, 0xe9b949}, {0, -1, 1.1, 4.4, 5.6, .5, 0xf3cf6a}, {0, -1, 1.4, 2, 2, .5, 0x2c9870}, {0, 7, 0, .7, 4, .7, 0xe9b949}, {-1.4, -7.4, 0, .9, 3, .9, 0xe9b949}, {1.4, -7.4, 0, .9, 3, .9, 0xe9b949}}, .description = "帶在身上，傷害再減一成半，霧魅也不容易發現你"}, .15);
  add<SkyLanternItem>({.key = "sky_lantern", .name = "天燈", .category = Utility, .model = skyLanternModel(), .tilt = {-.2, .5, 0}, .description = "按{use}放飛，許個願"});
  add<FireworkItem>({.key = "firework", .name = "煙火筒", .category = Utility, .model = {{0, 0, 0, 4.4, 9, 4.4, 0xc42a26}, {0, 5.4, 0, 3, 2, 3, 0xe9b949}, {0, 7, 0, 1.4, 1.4, 1.4, 0xe9b949}, {0, -.6, 0, 4.8, 1.6, 4.8, 0x2f7a6a}, {2.6, -5, 0, .8, 10, .8, 0xb5c766}}, .tilt = {0, .3, -.5}, .description = "按{use}發射"});
  Boxes raft;
  for (int i = 0; i < 5; i++) raft.push_back({0, 0, i * 2.5 - 5, 15, 2.2, 2.2, i & 1 ? 0xa8bb58 : 0xc3cf78});
  raft.push_back({-4, 1.4, 0, 1.4, 1, 13, 0x7a4a2c});
  raft.push_back({4, 1.4, 0, 1.4, 1, 13, 0x7a4a2c});
  add<RaftItem>({.key = "raft", .name = "竹筏", .category = Utility, .maxStack = 5, .model = std::move(raft), .description = "放在水面上，再按{use}搭乘"});
}

}  // namespace fy
