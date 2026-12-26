#include "item/CraftingGrid.h"

#include <limits>

#include "item/Recipe.h"

namespace fy {

namespace {

// 用哪一種材料：先用已經選好的那種，用完了再換數量最多的
const Item* choose(const Ingredient& need, const Item* favorite, const Inventory& from) {
  if (favorite && from.has(*favorite)) return favorite;
  const Item* best = nullptr;
  for (const Item* option : need.options())
    if (from.has(*option) && (!best || from.count(*option) > from.count(*best))) best = option;
  return best;
}

}  // namespace

int CraftingGrid::filled() const {
  const auto& all = cells_.stacks();
  return static_cast<int>(std::count_if(all.begin(), all.end(), [](const ItemStack& s) { return static_cast<bool>(s); }));
}

const Recipe* CraftingGrid::recipe() const { return RecipeBook::get().match(*this); }

void CraftingGrid::consume() {
  for (int i = 0; i < cells_.size(); i++)
    if (ItemStack& s = cells_[i]; s && --s.count <= 0) s = {};
}

bool CraftingGrid::layOut(const Recipe& recipe, Inventory& bag) {
  if (!recipe.fits(size_)) return false;
  // 在複本上試鋪，全部成功才換過來。後面多出來的空間用來暫放格子裡收回的東西
  CraftingGrid next = *this;
  Inventory pool(bag.size() + cells_.size());
  for (int i = 0; i < bag.size(); i++) pool[i] = bag[i];
  Recipe::Cells plan = recipe.compare(next);
  if (std::any_of(plan.begin(), plan.end(), [](const Recipe::Cell& c) { return c.wrong; })) {
    for (int i = 0; i < cells_.size(); i++) pool[bag.size() + i] = std::exchange(next.cells_[i], ItemStack{});
    plan = recipe.compare(next);
  }

  int least = std::numeric_limits<int>::max();  // 材料最少的那一格放了幾份
  for (int i = 0; i < cells_.size(); i++) {
    if (next.cells_[i]) least = std::min(least, next.cells_[i].count);
    else if (plan[static_cast<std::size_t>(i)].missing) least = 0;
  }
  std::vector<const Item*> favorites(recipe.needs().size(), nullptr);
  for (std::size_t n = 0; n < favorites.size(); n++)
    for (const ItemStack& s : next.cells_.stacks())
      if (s && !favorites[n] && recipe.needs()[n].ingredient.accepts(*s.item)) favorites[n] = s.item;

  for (int i = 0; i < cells_.size(); i++) {
    ItemStack& cell = next.cells_[i];
    const Ingredient* want = plan[static_cast<std::size_t>(i)].missing;
    if (!cell && !want) continue;  // 這一格本來就該空著
    if (want) {
      const auto n = static_cast<std::size_t>(std::find_if(recipe.needs().begin(), recipe.needs().end(), [&](const Recipe::Need& need) { return &need.ingredient == want; }) - recipe.needs().begin());
      favorites[n] = choose(*want, favorites[n], pool);
      if (!favorites[n]) return false;
      cell = {favorites[n], 0};
    }
    const int more = least + 1 - cell.count;
    if (more <= 0) continue;
    if (cell.count + more > cell.item->maxStack() || pool.remove(*cell.item, more) < more) return false;
    cell.count += more;
  }
  for (int i = bag.size(); i < pool.size(); i++)
    if (pool.add(std::exchange(pool[i], ItemStack{}), 0, bag.size()) > 0) return false;
  for (int i = 0; i < bag.size(); i++) bag[i] = pool[i];
  *this = std::move(next);
  return true;
}

}  // namespace fy
