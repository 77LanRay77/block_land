// 合成：配方的擺法、自動鋪料、合成格與用掉的材料
#include <map>

#include "Test.h"
#include "TestLevel.h"
#include "item/ItemRegistry.h"
#include "item/Recipe.h"

using namespace fy;
using namespace fy::test;

namespace {

std::string describe(const ItemStack& s) { return s ? s.item->name() + "×" + std::to_string(s.count) : "（做不出東西）"; }
std::string productOf(const CraftingGrid& grid) { return describe(grid.recipe() ? grid.recipe()->output() : ItemStack{}); }

// 照著示範把材料擺進格子；有替代材料時混著用，variant 決定從哪一種開始
void lay(CraftingGrid& grid, const Recipe& r, int left, int top, bool mirrored = false, int variant = 0) {
  for (int i = 0; i < grid.cells().size(); i++) grid.cells()[i] = {};
  for (int y = 0; y < r.height(); y++)
    for (int x = 0; x < r.width(); x++)
      if (const Ingredient* want = r.at(mirrored ? r.width() - 1 - x : x, y)) grid.cells()[grid.indexOf(left + x, top + y)] = {want->options()[static_cast<std::size_t>(variant + x + y) % want->options().size()], 1};
}

// 用文字畫出格子裡擺的東西，例如 {"PPP", " S ", " S "}
CraftingGrid gridOf(const std::vector<std::string>& rows) {
  CraftingGrid grid(static_cast<int>(rows.size()));
  for (int y = 0; y < grid.size(); y++)
    for (int x = 0; x < grid.size(); x++) {
      const char c = rows[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
      const char* key = c == 'P' ? "cypress_planks" : c == 'Q' ? "palm_planks" : c == 'S' ? "stick" : c == '#' ? "stone" : c == 'F' ? "fiber" : c == 'C' ? "coal" : c == 'K' ? "charcoal" : nullptr;
      if (key) grid.cells()[grid.indexOf(x, y)] = stackOf(key);
    }
  return grid;
}
std::string made(const std::vector<std::string>& rows) { return productOf(gridOf(rows)); }

const Recipe& recipeOf(std::string_view key) {
  for (const auto& r : RecipeBook::get().crafting())
    if (r->output().item->key() == key) return *r;
  throw std::invalid_argument("沒有這張配方");
}

// 用文字描述格子：物品代號的前兩個字母加上數量，空格是一點
std::string sketch(const CraftingGrid& grid) {
  std::string out;
  for (int i = 0; i < grid.cells().size(); i++) {
    const ItemStack& s = grid.cells()[i];
    if (i) out += i % grid.size() ? ' ' : '/';
    out += s ? s.item->key().substr(0, 2) + std::to_string(s.count) : ".";
  }
  return out;
}
bool same(const Inventory& a, const Inventory& b) {
  return std::equal(a.stacks().begin(), a.stacks().end(), b.stacks().begin(), b.stacks().end(), [](const ItemStack& x, const ItemStack& y) { return x.empty() == y.empty() && (x.empty() || (x.item == y.item && x.count == y.count && x.wear == y.wear)); });
}

}  // namespace

TEST("每張配方照著示範擺就做得出來，擺在哪個角落都行") {
  int placements = 0;
  for (const auto& r : RecipeBook::get().crafting())
    for (const int size : {2, 3}) {
      CHECK_EQ(r->fits(size), r->width() <= size && r->height() <= size);
      for (int top = 0; top + r->height() <= size; top++)
        for (int left = 0; left + r->width() <= size; left++)
          for (const bool mirrored : {false, true})
            for (int variant = 0; variant < 6; variant++) {
              CraftingGrid grid(size);
              lay(grid, *r, left, top, mirrored, variant);
              CHECK_EQ(productOf(grid), describe(r->output()));
              placements++;
            }
    }
  CHECK(placements > 1000);
}

TEST("少放、多放、放錯一樣，就不是原本那張配方") {
  for (const auto& r : RecipeBook::get().crafting()) {
    CraftingGrid grid(3);
    lay(grid, *r, 0, 0);
    for (int i = 0; i < grid.cells().size(); i++) {
      const ItemStack before = std::exchange(grid.cells()[i], stackOf("feather"));  // 蓋掉材料，或放進本來該空著的格子
      const Ingredient* want = r->at(i % 3, i / 3);
      CHECK_EQ(grid.recipe() == r.get(), want && want->accepts(*grid.cells()[i].item));
      grid.cells()[i] = {};
      if (before) CHECK(grid.recipe() != r.get());
      grid.cells()[i] = before;
    }
    CHECK(grid.recipe() == r.get());
  }
}

TEST("形狀要擺對，左右相反也可以，上下顛倒不行") {
  CHECK_EQ(made({"PPP", " S ", " S "}), std::string("木鎬×1"));
  CHECK_EQ(made({" S ", " S ", "PPP"}), std::string("（做不出東西）"));
  CHECK_EQ(made({"PP ", "PS ", " S "}), std::string("木斧×1"));
  CHECK_EQ(made({" PP", " SP", " S "}), std::string("木斧×1"));
  CHECK_EQ(made({"PQ", "QP"}), std::string("木工台×1"));  // 不同的木板可以混用
  CHECK_EQ(made({"   ", " PP", " PP"}), std::string("木工台×1"));
  CHECK_EQ(made({"###", "# #", "###"}), std::string("陶窯×1"));
  CHECK_EQ(made({"###", "###", "###"}), std::string("（做不出東西）"));
  CHECK_EQ(made({"C ", "S "}), std::string("竹火把×4"));
  CHECK_EQ(made({"K ", "S "}), std::string("竹火把×4"));  // 煤炭和木炭都行
  CHECK_EQ(made({"S ", "C "}), std::string("（做不出東西）"));
  CHECK_EQ(made({"C ", " S"}), std::string("（做不出東西）"));
  CHECK_EQ(made({"  ", "  "}), std::string("（做不出東西）"));
}

TEST("位置不拘的配方，怎麼擺都做得出來") {
  const char* parts[] = {"roast_meat", "mushroom", "yam"};
  for (int a = 0; a < 9; a++)
    for (int b = 0; b < 9; b++)
      for (int c = 0; c < 9; c++) {
        if (a == b || b == c || a == c) continue;
        CraftingGrid grid(3);
        grid.cells()[a] = stackOf(parts[0], 3);
        grid.cells()[b] = stackOf(parts[1]);
        grid.cells()[c] = stackOf(parts[2]);
        CHECK(grid.recipe() && grid.recipe()->output().item->key() == "stew");
      }
}

TEST("示範的擺法會配合玩家已經擺好的位置") {
  // 每格一個字：數字代表還缺第幾種材料，X 代表放錯了，o 代表已經放好，. 代表不用放
  auto plan = [&](std::string_view key, const std::vector<std::string>& rows) {
    const Recipe& r = recipeOf(key);
    const CraftingGrid grid = gridOf(rows);
    const Recipe::Cells cells = r.compare(grid);
    std::string out;
    for (int i = 0; i < grid.cells().size(); i++) {
      const Recipe::Cell& c = cells[static_cast<std::size_t>(i)];
      const auto need = std::find_if(r.needs().begin(), r.needs().end(), [&](const Recipe::Need& n) { return &n.ingredient == c.missing; });
      if (i && i % grid.size() == 0) out += '/';
      out += c.wrong ? 'X' : need != r.needs().end() ? static_cast<char>('1' + (need - r.needs().begin())) : grid.cells()[i] ? 'o' : '.';
    }
    return out;
  };
  CHECK_EQ(plan("wood_pick", {"   ", "   ", "   "}), std::string("111/.2./.2."));
  CHECK_EQ(plan("wood_pick", {"P  ", "   ", " S "}), std::string("o11/.2./.o."));
  CHECK_EQ(plan("wood_pick", {"PPP", " # ", " S "}), std::string("ooo/.X./.o."));
  CHECK_EQ(plan("workbench", {"   ", "   ", "   "}), std::string("11./11./..."));
  CHECK_EQ(plan("workbench", {"   ", "   ", "  P"}), std::string(".../.11/.1o"));  // 從右下角開始擺也行
  CHECK_EQ(plan("wood_axe", {" P ", " S ", "   "}), std::string("1o./1o./.2."));
  CHECK_EQ(plan("wood_axe", {" P ", "  S", "   "}), std::string(".o1/.1o/..2"));
  CHECK_EQ(plan("wood_axe", {"P  ", "S  ", "S  "}), std::string("o1./o1./o.."));  // 左右相反
  CHECK_EQ(plan("cypress_planks", {"  ", "  "}), std::string("1./.."));
  CHECK_EQ(plan("cypress_planks", {" S", "  "}), std::string("1X/.."));
}

TEST("木板、天然石材與磚瓦都能做半磚和階梯") {
  const BlockRegistry& blocks = BlockRegistry::get();
  for (const std::string key : {"cypress_planks", "camphor_planks", "cherry_planks", "palm_planks", "stone", "slate", "marble", "basalt", "coralstone", "mossrock", "stone_bricks", "marble_bricks", "slate_tiles", "red_tiles", "red_bricks"}) {
    auto lay3 = [&](const std::vector<std::string>& rows) {
      CraftingGrid grid(3);
      for (int i = 0; i < 9; i++)
        if (rows[static_cast<std::size_t>(i / 3)][static_cast<std::size_t>(i % 3)] != ' ') grid.cells()[i] = stackOf(key, 2);
      return grid.recipe() ? grid.recipe()->output().item->key() + "×" + std::to_string(grid.recipe()->output().count) : std::string("無");
    };
    CHECK_EQ(lay3({"M  ", "MM ", "MMM"}), key + "_stairs×6");
    CHECK_EQ(lay3({"  M", " MM", "MMM"}), key + "_stairs×6");
    CHECK_EQ(lay3({"   ", "MMM", "   "}), key + "_slab×6");
    const Block &whole = blocks[blocks.find(key)], &slab = blocks[blocks.find(key + "_slab")];
    CHECK_EQ(slab.mergedWith(key + "_slab", 2), whole.id());  // 兩片半磚疊起來就是完整一塊
    for (const char* side : {"_e", "_w", "_s", "_n"}) {
      const Block& stairs = blocks[blocks.find(key + "_stairs" + side)];
      CHECK_EQ(stairs.itemKey(), key + "_stairs");
      CHECK_EQ(stairs.props().hardness, whole.props().hardness);
      CHECK(blocks.tables().textures[stairs.id()] == blocks.tables().textures[whole.id()]);
    }
  }
}

TEST("點一下配方就鋪好材料，再點一下每格多一份") {
  Inventory bag(Player::kSlots);
  bag.add(stackOf("cherry_planks", 26));
  bag.add(stackOf("stick", 5));
  CraftingGrid bench(3);
  const Recipe& pick = recipeOf("wood_pick");
  CHECK(bench.layOut(pick, bag));
  CHECK_EQ(sketch(bench), std::string("ch1 ch1 ch1/. st1 ./. st1 ."));
  CHECK(bench.recipe() == &pick);
  CHECK(bench.layOut(pick, bag));
  CHECK_EQ(sketch(bench), std::string("ch2 ch2 ch2/. st2 ./. st2 ."));
  CHECK_EQ(bag.count(ItemRegistry::get()["cherry_planks"]), 20);
  CHECK_EQ(bag.count(ItemRegistry::get()["stick"]), 1);
  const Inventory before = bag;
  CHECK(!bench.layOut(pick, bag));  // 木枝只剩一根，不夠再鋪一份
  CHECK_EQ(sketch(bench), std::string("ch2 ch2 ch2/. st2 ./. st2 ."));
  CHECK(same(bag, before));

  CraftingGrid hands(2);
  CHECK(!hands.layOut(pick, bag));  // 2×2 擺不下
  CHECK(hands.layOut(recipeOf("workbench"), bag));
  CHECK_EQ(sketch(hands), std::string("ch1 ch1/ch1 ch1"));
}

TEST("自動鋪料會配合已經擺好的，擺錯的先收回背包") {
  Inventory bag(Player::kSlots);
  bag.add(stackOf("cypress_planks", 30));
  bag.add(stackOf("palm_planks", 9));
  CraftingGrid bench(3);
  bench.cells()[8] = stackOf("palm_planks", 3);  // 玩家先在右下角放了一疊椰木板
  CHECK(bench.layOut(recipeOf("workbench"), bag));
  CHECK_EQ(sketch(bench), std::string(". . ./. pa1 pa1/. pa1 pa3"));  // 其餘的用同一種木板補齊
  CHECK(bench.layOut(recipeOf("workbench"), bag));
  CHECK_EQ(sketch(bench), std::string(". . ./. pa2 pa2/. pa2 pa3"));

  bench.cells()[0] = stackOf("feather", 2);
  CHECK(bench.layOut(recipeOf("chest"), bag));
  CHECK_EQ(sketch(bench), std::string("cy1 cy1 cy1/cy1 . cy1/cy1 cy1 cy1"));  // 改用數量最多的
  CHECK_EQ(bag.count(ItemRegistry::get()["feather"]), 2);
  CHECK_EQ(bag.count(ItemRegistry::get()["palm_planks"]), 12);

  Inventory few(4);
  few.add(stackOf("cypress_planks", 3));
  few.add(stackOf("palm_planks", 6));
  CraftingGrid mixed(3);
  CHECK(mixed.layOut(recipeOf("chest"), few));  // 一種不夠時混著用
  CHECK_EQ(sketch(mixed), std::string("pa1 pa1 pa1/pa1 . pa1/pa1 cy1 cy1"));
}

TEST("背包放不下換下來的東西時，自動鋪料什麼都不動") {
  Inventory bag(2);
  bag[0] = stackOf("cypress_planks", 3);
  bag[1] = stackOf("stone", 99);
  CraftingGrid hands(2);
  hands.cells()[3] = stackOf("feather", 4);
  const Inventory before = bag;
  CHECK(!hands.layOut(recipeOf("stick"), bag));
  CHECK_EQ(sketch(hands), std::string(". ./. fe4"));
  CHECK(same(bag, before));
  bag[0].count = 2;  // 木板剛好用完，空出來的位置就放得下羽毛
  CHECK(hands.layOut(recipeOf("stick"), bag));
  CHECK_EQ(sketch(hands), std::string("cy1 ./cy1 ."));
  CHECK_EQ(bag.count(ItemRegistry::get()["feather"]), 4);
}

TEST("不管怎麼自動鋪料，東西都不會變多或變少") {
  Random r(12);
  const auto& book = RecipeBook::get().crafting();
  int laid = 0, refused = 0;
  for (int round = 0; round < 6000; round++) {
    Inventory bag(r.between(4, 12));
    CraftingGrid grid(r.chance(.5) ? 2 : 3);
    const Recipe& recipe = *book[static_cast<std::size_t>(r.below(static_cast<int>(book.size())))];
    std::vector<const Item*> likely;
    for (const Recipe::Need& n : recipe.needs()) likely.insert(likely.end(), n.ingredient.options().begin(), n.ingredient.options().end());
    likely.push_back(&ItemRegistry::get()["feather"]);
    for (int i = 0; i < bag.size(); i++)
      if (const Item* item = r.pick(likely); r.chance(.8)) bag[i] = {item, r.chance(.3) ? item->maxStack() : r.between(1, std::min(9, item->maxStack()))};
    for (int i = 0; i < grid.cells().size(); i++)
      if (r.chance(.3)) grid.cells()[i] = {r.pick(likely), 1};
    auto tally = [&] {
      std::map<std::string, int> n;
      for (const Inventory* items : {&bag, &grid.cells()})
        for (const ItemStack& s : items->stacks())
          if (s) n[s.item->key()] += s.count;
      return n;
    };
    const auto before = tally();
    const Inventory bagBefore = bag, gridBefore = grid.cells();
    for (int again = 0; again < 3; again++) {
      const bool ok = grid.layOut(recipe, bag);
      CHECK(tally() == before);
      if (ok) CHECK(recipe.matches(grid));
      else if (again == 0) CHECK(same(bag, bagBefore) && same(grid.cells(), gridBefore));
      (ok ? laid : refused)++;
    }
    for (const Inventory* items : {&bag, &grid.cells()})
      for (const ItemStack& s : items->stacks()) CHECK(s.empty() || s.count <= s.item->maxStack());
  }
  CHECK(laid > 1000 && refused > 1000);
}

TEST("一開始需要的東西徒手就能做，工具與大件物品才需要木工台") {
  auto byHand = [](std::string_view key) {
    const auto& all = RecipeBook::get().crafting();
    return std::any_of(all.begin(), all.end(), [&](const auto& r) { return r->output().item->key() == key && r->fits(2); });
  };
  for (const char* key : {"cypress_planks", "camphor_planks", "cherry_planks", "palm_planks", "stick", "workbench", "torch"}) CHECK(byHand(key));
  for (const char* key : {"wood_pick", "stone_axe", "mat", "kiln", "chest", "door", "raft"}) CHECK(!byHand(key));
}

TEST("合成會用掉格子裡的材料，並推進任務") {
  TestLevel t;
  t.give("camphor_log", 4);  // 直接取得原木就完成第一步
  CHECK_EQ(t->quests().stepIndex(), 1);
  CraftingGrid hands(2);
  hands.cells()[3] = stackOf("camphor_log", 2);
  CHECK_EQ(describe(t->craft(hands)), std::string("樟木板×4"));
  CHECK_EQ(hands.cells()[3].count, 1);
  for (int i = 0; i < 4; i++) hands.cells()[i] = stackOf("camphor_planks", i + 1);
  CHECK_EQ(describe(t->craft(hands)), std::string("木工台×1"));
  CHECK_EQ(t->quests().stepIndex(), 2);
  CHECK(!hands.cells()[0]);  // 每格各用掉一塊
  CHECK_EQ(hands.cells()[3].count, 3);
  CHECK(!t->craft(hands));  // 少了一塊就做不出來，也不會白白用掉材料
  CHECK_EQ(hands.cells()[3].count, 3);
}

TEST("用完的竹筒會還回來，而且不算新取得的東西") {
  TestLevel t;
  CraftingGrid hands(2);
  hands.cells()[0] = stackOf("aiyu");
  hands.cells()[1] = stackOf("tube_water");
  hands.cells()[2] = stackOf("aiyu");
  CHECK_EQ(describe(t->craft(hands)), std::string("愛玉凍×1"));
  CHECK_EQ(t.carried("tube"), 1);
  CHECK(hands.empty());

  t.player().putBack(stackOf("cypress_log", 9));
  CHECK_EQ(t.carried("cypress_log"), 9);
  CHECK_EQ(t->quests().stepIndex(), 0);  // 收回自己的原木，不會完成「蒐集原木」
  for (int i = 0; i < Player::kSlots; i++) t.player().inventory()[i] = stackOf("stone", 99);
  t.player().putBack(stackOf("coal", 7));
  CHECK_EQ(t.dropped("coal"), 7);  // 背包滿了就掉在腳邊
}
