// 物品：登錄表、背包、配方與陶窯
#include <set>

#include "Test.h"
#include "TestLevel.h"
#include "core/Bytes.h"
#include "entity/Animals.h"
#include "entity/Monsters.h"
#include "item/Recipe.h"

using namespace fy;
using namespace fy::test;

TEST("每樣物品都有名字與外觀") {
  std::set<std::string> names;
  for (const auto& item : ItemRegistry::get().all()) {
    CHECK(!item->name().empty());
    CHECK(item->block() || !item->model().empty());
    if (!names.insert(item->name()).second) CHECK_EQ(item->key(), std::string("（名稱重複）"));
    CHECK(item->maxStack() >= 1);
    CHECK(item->durability() == 0 || item->maxStack() == 1);  // 會磨損的東西不能疊
  }
}

TEST("放進背包會先疊滿同類，再找空格") {
  Inventory bag(4);
  CHECK_EQ(bag.add(stackOf("stone", 90)), 0);
  CHECK_EQ(bag.add(stackOf("stone", 20)), 0);
  CHECK_EQ(bag[0].count, 99);
  CHECK_EQ(bag[1].count, 11);
  bag.add(stackOf("wood_pick"));
  bag.add(stackOf("wood_pick"));
  CHECK_EQ(bag.count(ItemRegistry::get()["wood_pick"]), 2);  // 工具各佔一格
  CHECK_EQ(bag.roomFor(ItemRegistry::get()["stone"]), 88);
  CHECK_EQ(bag.add(stackOf("stone", 100)), 12);
  CHECK_EQ(bag.add(stackOf("coal", 5)), 5);
  CHECK_EQ(bag.roomFor(ItemRegistry::get()["coal"]), 0);
  CHECK_EQ(bag.remove(ItemRegistry::get()["stone"], 150), 150);
  CHECK_EQ(bag.count(ItemRegistry::get()["stone"]), 48);
  CHECK_EQ(bag.remove(ItemRegistry::get()["stone"], 999), 48);
}

TEST("整理背包不會弄丟東西") {
  Inventory bag(32);
  Random r(8);
  const char* keys[] = {"stone", "coal", "stick", "yam", "torch"};
  for (int i = 0; i < 25; i++) bag[r.below(32)] = stackOf(keys[r.below(5)], r.between(1, 60));
  int before[5];
  for (int i = 0; i < 5; i++) before[i] = bag.count(ItemRegistry::get()[keys[i]]);
  bag.sort(0, 32);
  for (int i = 0; i < 5; i++) CHECK_EQ(bag.count(ItemRegistry::get()[keys[i]]), before[i]);
  bool gap = false;
  for (int i = 0; i < 32; i++) {
    if (!bag[i]) gap = true;
    else CHECK(!gap);  // 整理後中間不留空格
  }
}

TEST("整理背包時，同一類的東西排在一起，工具在最前面") {
  Inventory bag(32);
  const auto& items = ItemRegistry::get().all();
  Random r(3);
  for (int i = 0; i < 32; i++) bag[i] = {items[r.below(static_cast<int>(items.size()))].get(), 1};
  bag[31] = stackOf("copper_pick", 1);
  bag[30] = stackOf("lever", 1);
  bag.sort(0, 32);
  CHECK(bag[0].item->category() == ItemCategory::Tool);
  std::set<ItemCategory> seen;
  for (int i = 0; i < 32 && bag[i]; i++)
    if (!i || bag[i].item->category() != bag[i - 1].item->category()) CHECK(seen.insert(bag[i].item->category()).second);
  CHECK(seen.contains(ItemCategory::Signal));
}

TEST("從大自然出發，每一張配方都做得出來") {
  const ItemRegistry& items = ItemRegistry::get();
  std::set<const Item*> have;
  std::set<BlockId> nature;
  for (u32 seed = 1; seed <= 2; seed++) {
    TerrainGenerator g(seed);
    for (int cz = -48; cz <= 48; cz += 8)
      for (int cx = -48; cx <= 48; cx += 8) {
        const ChunkData c = g.generate({cx, cz});
        nature.insert(c.blocks.begin(), c.blocks.end());
      }
  }
  for (const MobSpec* m : {&Deer::spec(), &Boar::spec(), &Bear::spec(), &Magpie::spec(), &Fish::spec(), &Wraith::spec(), &RockCrab::spec(), &Wisp::spec()})
    for (const DropRule& d : m->drops) have.insert(&items[d.item]);
  have.insert(&items["tealeaf"]);  // 採茶
  have.insert(&items["rice"]);     // 種稻

  nature.erase(block::air);
  Random r(3);
  for (bool grew = true; grew;) {
    const std::size_t before = have.size();
    std::vector<const ToolInfo*> tools = {nullptr};
    for (const Item* i : have)
      if (i->tool()) tools.push_back(i->tool());
    for (const BlockId id : nature) {
      const Block& b = blockOf(id);
      if (b.props().hardness < 0) continue;
      for (const ToolInfo* tool : tools)
        if (b.canHarvest(tool))
          for (int k = 0; k < 60; k++)
            for (const ItemDrop& d : b.drops(tool, r)) have.insert(&items[d.item]);
    }
    if (have.count(&items["tube"])) have.insert(&items["tube_water"]);  // 到水邊裝水
    for (const auto& recipe : RecipeBook::get().crafting()) {
      const bool possible = std::all_of(recipe->needs().begin(), recipe->needs().end(), [&](const Recipe::Need& need) {
        const auto& options = need.ingredient.options();
        return std::any_of(options.begin(), options.end(), [&](const Item* i) { return have.count(i) > 0; });
      });
      if (possible) have.insert(recipe->output().item);
    }
    for (const auto& i : items.all())
      if (have.count(i.get()))
        if (const auto out = RecipeBook::get().smelt(*i)) have.insert(out->item);
    grew = have.size() > before;
  }
  for (const auto& recipe : RecipeBook::get().crafting())
    if (!have.count(recipe->output().item)) CHECK_EQ(recipe->output().item->name(), std::string("（應該要做得出來）"));
  for (const char* key : {"dawn", "jade_pick", "raft", "cracker", "dawn_lamp", "stew", "aiyu_jelly", "mail"}) CHECK(have.count(&items[key]));
}

TEST("陶窯一份煤炭可以燒完一批礦石") {
  TestLevel t;
  KilnEntity kiln;
  kiln.items()[KilnEntity::Input] = stackOf("raw_iron", 8);
  kiln.items()[KilnEntity::Fuel] = stackOf("coal", 2);
  auto run = [&](double seconds) {
    for (double s = 0; s < seconds; s += .05) kiln.update(t.world(), {}, .05);
  };
  run(KilnEntity::kSecondsPerItem / 2);
  CHECK(kiln.burning());
  CHECK_NEAR(kiln.progress(), .5, .05);
  CHECK_EQ(kiln.items()[KilnEntity::Fuel].count, 1);
  run(KilnEntity::kSecondsPerItem * 8);
  CHECK(!kiln.items()[KilnEntity::Input]);
  CHECK_EQ(kiln.items()[KilnEntity::Output].count, 8);
  CHECK(kiln.items()[KilnEntity::Output].item == &ItemRegistry::get()["iron"]);
  CHECK_EQ(kiln.items()[KilnEntity::Fuel].count, 1);
}

TEST("原木燒成木炭，煤炭只能從煤層挖") {
  const ItemRegistry& items = ItemRegistry::get();
  for (const char* log : {"cypress_log", "camphor_log", "cherry_log", "palm_log"}) CHECK(RecipeBook::get().smelt(items[log])->item == &items["charcoal"]);
  for (const auto& i : items.all())
    if (const auto out = RecipeBook::get().smelt(*i)) CHECK(out->item != &items["coal"]);
  CHECK(items["coal"].name() != items["charcoal"].name());
  CHECK_EQ(items["coal"].fuelSeconds(), items["charcoal"].fuelSeconds());
  Random r(1);
  const ToolInfo pick{ToolType::Pick, 1, 1};
  const auto drops = blockOf(BlockRegistry::get().find("coal_ore")).drops(&pick, r);
  CHECK(drops.size() == 1 && drops[0].item == "coal");
  Inventory bag(4);
  bag.add(stackOf("coal", 5));
  bag.add(stackOf("charcoal", 5));
  CHECK(bag[0].item != bag[1].item);  // 不會疊在一起
}

TEST("舊存檔的陶窯裡，原木燒成的煤炭會換成木炭") {
  TestLevel t;
  KilnEntity before;
  before.items()[KilnEntity::Input] = stackOf("cherry_log", 3);
  before.items()[KilnEntity::Fuel] = stackOf("coal", 2);
  before.items()[KilnEntity::Output] = stackOf("coal", 5);
  ByteWriter out;
  before.save(out);
  KilnEntity kiln;
  ByteReader in(out.bytes());
  kiln.load(in);
  CHECK(kiln.items()[KilnEntity::Output].item == &ItemRegistry::get()["charcoal"]);
  CHECK_EQ(kiln.items()[KilnEntity::Output].count, 5);
  CHECK(kiln.items()[KilnEntity::Fuel].item == &ItemRegistry::get()["coal"]);  // 燃料是玩家自己放的，不動
  for (double s = 0; s < KilnEntity::kSecondsPerItem * 3 + 1; s += .05) kiln.update(t.world(), {}, .05);
  CHECK_EQ(kiln.items()[KilnEntity::Output].count, 8);  // 接著燒會繼續疊上去
}

TEST("沒有燃料或燒不了的東西，陶窯不會點火") {
  TestLevel t;
  KilnEntity kiln;
  kiln.items()[KilnEntity::Input] = stackOf("raw_iron", 2);
  kiln.update(t.world(), {}, 1);
  CHECK(!kiln.burning());
  kiln.items()[KilnEntity::Input] = stackOf("stick", 2);
  kiln.items()[KilnEntity::Fuel] = stackOf("coal", 1);
  kiln.update(t.world(), {}, 1);
  CHECK(!kiln.burning());
  CHECK_EQ(kiln.items()[KilnEntity::Fuel].count, 1);
}

TEST("遺跡木箱的內容由位置決定") {
  Inventory a(24), b(24);
  fillWithTreasure(a, 1234);
  fillWithTreasure(b, 1234);
  CHECK(!a.empty());
  for (int i = 0; i < 24; i++) CHECK(a[i].item == b[i].item && a[i].count == b[i].count);
}
