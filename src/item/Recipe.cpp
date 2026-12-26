#include "item/Recipe.h"

#include <limits>
#include <stdexcept>

#include "item/ItemRegistry.h"

namespace fy {

namespace {

struct Group {
  const char *tag, *name;
  std::vector<const char*> keys;
};
// 以 # 開頭的材料代表「同一類都可以」
const Group kGroups[] = {{"#log", "任一種原木", {"cypress_log", "camphor_log", "cherry_log", "palm_log"}},
                         {"#planks", "任一種木板", {"cypress_planks", "camphor_planks", "cherry_planks", "palm_planks"}},
                         {"#stone", "任一種石材", {"stone", "slate", "marble", "basalt", "coralstone", "mossrock"}},
                         {"#coal", "煤炭或木炭", {"coal", "charcoal"}}};

Ingredient ingredientNamed(const std::string& key) {
  const ItemRegistry& items = ItemRegistry::get();
  if (key[0] != '#') return Ingredient(items[key]);
  for (const Group& g : kGroups) {
    if (key != g.tag) continue;
    std::vector<const Item*> options;
    for (const char* k : g.keys) options.push_back(&items[k]);
    return {g.name, std::move(options)};
  }
  throw std::logic_error("配方裡有不認識的材料種類：" + key);
}

// 位置不拘的配方，示範時排成方塊狀；2×2 放得下就不會佔到第三排
int compactWidth(std::size_t ingredients) { return ingredients == 1 ? 1 : ingredients <= 4 ? 2 : 3; }

std::vector<std::optional<Ingredient>> compactLayout(std::vector<std::optional<Ingredient>> cells) {
  const auto width = static_cast<std::size_t>(compactWidth(cells.size()));
  while (cells.size() % width) cells.push_back(std::nullopt);
  return cells;
}

}  // namespace

// ───────────────────────── 配方 ─────────────────────────

Recipe::Recipe(ItemStack output, int width, const std::vector<std::optional<Ingredient>>& cells) : output_(output), width_(width), height_(static_cast<int>(cells.size()) / width) {
  for (const auto& cell : cells) {
    if (!cell) {
      cells_.push_back(-1);
      continue;
    }
    auto it = std::find_if(needs_.begin(), needs_.end(), [&](const Need& n) { return n.ingredient.name() == cell->name(); });
    if (it == needs_.end()) it = needs_.insert(it, {*cell, 0});
    it->count++;
    parts_++;
    cells_.push_back(static_cast<int>(it - needs_.begin()));
  }
}

const Ingredient* Recipe::at(int x, int y) const {
  if (x < 0 || y < 0 || x >= width_ || y >= height_) return nullptr;
  const int i = cells_[static_cast<std::size_t>(y * width_ + x)];
  return i < 0 ? nullptr : &needs_[static_cast<std::size_t>(i)].ingredient;
}

bool Recipe::matches(const CraftingGrid& grid) const {
  if (!fits(grid.size()) || grid.filled() != parts_) return false;  // 大多數配方在這裡就排除了
  const Cells cells = compare(grid);
  return std::none_of(cells.begin(), cells.end(), [](const Cell& c) { return c.missing || c.wrong; });
}

Recipe::Cells ShapedRecipe::compare(const CraftingGrid& grid) const {
  const int spareX = grid.size() - width(), spareY = grid.size() - height();
  Cells best;
  int lowest = std::numeric_limits<int>::max();
  for (int top = 0; top <= spareY; top++)
    for (int left = 0; left <= spareX; left++)
      for (const bool mirrored : {false, true}) {
        // 放錯的格子越少越好；一樣好的話，選靠近中間、沒有左右相反的
        int cost = (std::abs(left - spareX / 2) + std::abs(top - spareY / 2)) * 2 + mirrored;
        Cells cells;
        for (int y = 0; y < grid.size(); y++)
          for (int x = 0; x < grid.size(); x++) {
            const Ingredient* want = at(mirrored ? width() - 1 - (x - left) : x - left, y - top);
            const ItemStack& have = grid.at(x, y);
            Cell& cell = cells[static_cast<std::size_t>(grid.indexOf(x, y))];
            if (!have) {
              cell.missing = want;
            } else if (!want || !want->accepts(*have.item)) {
              cell.wrong = true;
              cost += 100;
            }
          }
        if (cost >= lowest) continue;
        lowest = cost;
        best = cells;
      }
  return best;
}

ShapelessRecipe::ShapelessRecipe(ItemStack output, const std::vector<std::optional<Ingredient>>& ingredients) : Recipe(output, compactWidth(ingredients.size()), compactLayout(ingredients)) {}

Recipe::Cells ShapelessRecipe::compare(const CraftingGrid& grid) const {
  std::vector<const Ingredient*> missing;
  for (const Need& n : needs()) missing.insert(missing.end(), static_cast<std::size_t>(n.count), &n.ingredient);
  Cells cells;
  for (int i = 0; i < grid.cells().size(); i++) {
    const ItemStack& have = grid.cells()[i];
    if (!have) continue;
    const auto it = std::find_if(missing.begin(), missing.end(), [&](const Ingredient* want) { return want->accepts(*have.item); });
    if (it == missing.end()) cells[static_cast<std::size_t>(i)].wrong = true;
    else missing.erase(it);
  }
  auto next = missing.begin();  // 還缺的依序排進空格
  for (int i = 0; i < grid.cells().size() && next != missing.end(); i++)
    if (!grid.cells()[i]) cells[static_cast<std::size_t>(i)].missing = *next++;
  return cells;
}

// ───────────────────────── 配方書 ─────────────────────────

const RecipeBook& RecipeBook::get() {
  static const RecipeBook book;
  return book;
}

const Recipe* RecipeBook::match(const CraftingGrid& grid) const {
  if (grid.empty()) return nullptr;
  for (const auto& r : crafting_)
    if (r->matches(grid)) return r.get();
  return nullptr;
}

std::optional<ItemStack> RecipeBook::smelt(const Item& input) const {
  for (const auto& [item, output] : smelting_)
    if (item == &input) return output;
  return std::nullopt;
}

void RecipeBook::shaped(const std::string& output, int count, const Rows& rows, const Legend& legend) {
  std::vector<std::optional<Ingredient>> cells;
  for (const std::string& row : rows) {
    if (row.size() != rows.front().size()) throw std::logic_error("配方每一列的寬度要相同：" + output);
    for (const char c : row) {
      const auto it = std::find_if(legend.begin(), legend.end(), [c](const auto& l) { return l.first == c; });
      if (it != legend.end()) cells.push_back(ingredientNamed(it->second));
      else if (c == ' ') cells.push_back(std::nullopt);
      else throw std::logic_error("配方裡有沒說明的符號：" + output);
    }
  }
  crafting_.push_back(std::make_unique<ShapedRecipe>(ItemStack{&ItemRegistry::get()[output], count}, static_cast<int>(rows.front().size()), cells));
}

Recipe& RecipeBook::shapeless(const std::string& output, int count, const std::vector<std::string>& ingredients) {
  std::vector<std::optional<Ingredient>> cells;
  for (const std::string& key : ingredients) cells.push_back(ingredientNamed(key));
  crafting_.push_back(std::make_unique<ShapelessRecipe>(ItemStack{&ItemRegistry::get()[output], count}, cells));
  return *crafting_.back();
}

RecipeBook::RecipeBook() {
  addByHand();
  addTools();
  addFurniture();
  addBuilding();
  addGear();
  addSignals();
  addSmelting();
}

// 一上岸就用得到的東西，全部放得進 2×2
void RecipeBook::addByHand() {
  for (const std::string wood : {"cypress", "camphor", "cherry", "palm"}) shapeless(wood + "_planks", 4, {wood + "_log"});
  shaped("stick", 4, {"P", "P"}, {{'P', "#planks"}});
  shaped("stick", 2, {"B", "B"}, {{'B', "bamboo"}});
  shaped("workbench", 1, {"PP", "PP"}, {{'P', "#planks"}});
  shaped("torch", 4, {"C", "S"}, {{'C', "#coal"}, {'S', "stick"}});
  shaped("torch", 1, {"F", "S"}, {{'F', "fiber"}, {'S', "stick"}});
  shaped("white_cloth", 1, {"FF", "FF"}, {{'F', "fiber"}});
  shaped("bamboo_weave", 2, {"BB", "BB"}, {{'B', "bamboo"}});
  shapeless("aiyu_jelly", 1, {"aiyu", "aiyu", "tube_water"}).leftover_ = ItemRegistry::get().stack("tube");
  shapeless("stew", 1, {"roast_meat", "mushroom", "yam"});
}

void RecipeBook::addTools() {
  const std::pair<std::string, std::string> tiers[] = {{"wood", "#planks"}, {"stone", "#stone"}, {"copper", "copper"}, {"iron", "iron"}, {"jade", "jade"}};
  for (const auto& [tier, material] : tiers) {
    const Legend legend = {{'M', material}, {'S', "stick"}};
    shaped(tier + "_pick", 1, {"MMM", " S ", " S "}, legend);
    shaped(tier + "_axe", 1, {"MM", "MS", " S"}, legend);
    shaped(tier + "_shovel", 1, {"M", "S", "S"}, legend);
    shaped(tier + "_blade", 1, {"M", "M", "S"}, legend);
    shaped(tier + "_hoe", 1, {"MM", " S", " S"}, legend);
  }
  const Legend legend = {{'B', "bamboo"}, {'F', "fiber"}, {'S', "stick"}, {'#', "#stone"}, {'V', "feather"}};
  shaped("bow", 1, {" BF", "B F", " BF"}, legend);
  shaped("arrow", 6, {"#", "S", "V"}, legend);
  shaped("arrow", 3, {"#", "S", "F"}, legend);
  shaped("rod", 1, {"  B", " BF", "B F"}, legend);
}

void RecipeBook::addFurniture() {
  const Legend legend = {{'P', "#planks"}, {'#', "#stone"}, {'S', "stick"}, {'B', "bamboo"}, {'F', "fiber"}, {'R', "red_cloth"}, {'C', "#coal"}, {'G', "glow"}, {'D', "dawn"}, {'U', "copper"}};
  shaped("kiln", 1, {"###", "# #", "###"}, legend);
  shaped("chest", 1, {"PPP", "P P", "PPP"}, legend);
  shaped("mat", 1, {"FFF", "FFF", "FFF"}, legend);
  shaped("door", 1, {"PP", "PP", "PP"}, legend);
  shaped("ladder", 4, {"S S", "SSS", "S S"}, legend);
  shaped("fence", 6, {"BBB", "BBB"}, legend);
  shaped("fence", 3, {"SSS", "SSS"}, legend);
  shaped("lantern", 2, {"B", "R", "C"}, legend);
  shaped("lantern", 3, {"B", "R", "G"}, legend);
  shaped("dawn_lamp", 1, {"D", "U"}, legend);
}

void RecipeBook::addBuilding() {
  const std::pair<const char*, const char*> bricks[] = {{"stone_bricks", "stone"}, {"stone_bricks", "coralstone"}, {"marble_bricks", "marble"}, {"slate_tiles", "slate"}, {"red_tiles", "red_bricks"}};
  for (const auto& [output, material] : bricks) shaped(output, 4, {"MM", "MM"}, {{'M', material}});
  shaped("copper_block", 1, {"MM", "MM"}, {{'M', "copper"}});
  shaped("jade_block", 1, {"MM", "MM"}, {{'M', "jade"}});
  shapeless("red_cloth", 2, {"white_cloth", "white_cloth", "azalea"});
  shapeless("indigo_cloth", 2, {"white_cloth", "white_cloth", "hydrangea"});
  const std::pair<const char*, const char*> tiles[] = {{"tile_peony", "azalea"}, {"tile_wave", "hydrangea"}, {"tile_star", "daylily"}, {"tile_leaf", "fern"}};
  for (const auto& [output, flower] : tiles) shaped(output, 4, {" M ", "MFM", " M "}, {{'M', "marble_bricks"}, {'F', flower}});
  // 有半磚與階梯的建材
  for (const auto& item : ItemRegistry::get().all()) {
    const std::string& key = item->key();
    if (!key.ends_with("_slab")) continue;
    const std::string material = key.substr(0, key.size() - 5);
    shaped(key, 6, {"MMM"}, {{'M', material}});
    shaped(material + "_stairs", 6, {"M  ", "MM ", "MMM"}, {{'M', material}});
  }
}

void RecipeBook::addGear() {
  const Legend legend = {{'B', "bamboo"}, {'F', "fiber"}, {'L', "#log"}, {'H', "hide"}, {'U', "copper"}, {'M', "mist"}, {'R', "red_cloth"}, {'W', "white_cloth"}, {'C', "#coal"}, {'Y', "sulfur"}, {'G', "glow"}};
  shaped("tube", 3, {"B B", " B "}, legend);
  shaped("raft", 1, {"BBB", "FFF", "BBB"}, legend);
  shaped("raft", 1, {"LLL", "FFF", "LLL"}, legend);
  shaped("vest", 1, {"F F", "HHH", "HFH"}, legend);
  shaped("mail", 1, {"U U", "UHU", "UUU"}, legend);
  shaped("amulet", 1, {" R ", "MUM", " M "}, legend);
  shaped("sky_lantern", 3, {"W", "B", "C"}, legend);
  shaped("cracker", 2, {" Y ", "BCB", " Y "}, legend);
  shaped("firework", 3, {"Y", "C", "B"}, legend);
  shaped("firework", 4, {"G", "C", "B"}, legend);
}

void RecipeBook::addSignals() {
  const Legend legend = {{'C', "cinnabar"}, {'S', "stick"}, {'#', "#stone"}, {'P', "#planks"}, {'U', "copper"}, {'I', "iron"}, {'T', "signal_torch"}, {'L', "lantern"}, {'A', "aiyu"}, {'O', "piston"}, {'B', "bow"}};
  shaped("signal_torch", 1, {"C", "S"}, legend);
  shaped("lever", 1, {"S", "#"}, legend);
  shaped("button_wood", 1, {"P"}, legend);
  shaped("button_stone", 1, {"#"}, legend);
  shaped("plate_wood", 1, {"PP"}, legend);
  shaped("plate_stone", 1, {"##"}, legend);
  shaped("cinnabar_block", 1, {"CCC", "CCC", "CCC"}, legend);
  shapeless("cinnabar", 9, {"cinnabar_block"});
  shaped("repeater", 1, {"TCT", "###"}, legend);
  shaped("observer", 1, {"###", "CCU", "###"}, legend);
  shaped("signal_lamp", 1, {" C ", "CLC", " C "}, legend);
  shaped("piston", 1, {"PPP", "#U#", "#C#"}, legend);
  shaped("sticky_piston", 1, {"A", "O"}, legend);
  shaped("dispenser", 1, {"###", "#B#", "#C#"}, legend);
  shaped("note", 1, {"PPP", "PCP", "PPP"}, legend);
  shaped("iron_door", 1, {"II", "II", "II"}, legend);
}

void RecipeBook::addSmelting() {
  const std::pair<const char*, std::pair<const char*, int>> kiln[] = {{"raw_copper", {"copper", 1}}, {"raw_iron", {"iron", 1}}, {"sand", {"glass", 1}}, {"blacksand", {"glass", 1}}, {"clay", {"red_bricks", 2}}, {"yam", {"roast_yam", 1}}, {"raw_meat", {"roast_meat", 1}}, {"raw_fish", {"roast_fish", 1}}, {"crab", {"roast_crab", 1}}, {"mushroom", {"roast_mushroom", 1}}, {"rice", {"riceball", 1}}, {"tealeaf", {"tea", 1}}, {"cypress_log", {"charcoal", 1}}, {"camphor_log", {"charcoal", 1}}, {"cherry_log", {"charcoal", 1}}, {"palm_log", {"charcoal", 1}}};
  const ItemRegistry& items = ItemRegistry::get();
  for (const auto& [input, output] : kiln) smelting_.push_back({&items[input], items.stack(output.first, output.second)});
}

}  // namespace fy
