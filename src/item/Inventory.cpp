#include "item/Inventory.h"

#include "core/Bytes.h"
#include "item/ItemRegistry.h"
#include "item/Recipe.h"

namespace fy {

bool Inventory::empty() const {
  return std::all_of(slots_.begin(), slots_.end(), [](const ItemStack& s) { return s.empty(); });
}

int Inventory::count(const Item& item) const {
  int n = 0;
  for (const ItemStack& s : slots_)
    if (s && s.item == &item) n += s.count;
  return n;
}

int Inventory::count(const Ingredient& need) const {
  int n = 0;
  for (const ItemStack& s : slots_)
    if (s && need.accepts(*s.item)) n += s.count;
  return n;
}

int Inventory::roomFor(const Item& item) const {
  int room = 0;
  for (const ItemStack& s : slots_)
    if (s.empty()) room += item.maxStack();
    else if (s.item == &item) room += std::max(0, item.maxStack() - s.count);
  return room;
}

int Inventory::add(const ItemStack& stack, int first, int last) {
  if (stack.empty()) return 0;
  int left = stack.count;
  const int limit = stack.item->maxStack();
  if (limit > 1)
    for (int i = first; i < last && left > 0; i++) {
      ItemStack& s = slots_[static_cast<std::size_t>(i)];
      if (s.empty() || s.item != stack.item) continue;
      const int n = std::min(left, limit - s.count);
      if (n <= 0) continue;
      s.count += n;
      left -= n;
    }
  for (int i = first; i < last && left > 0; i++) {
    ItemStack& s = slots_[static_cast<std::size_t>(i)];
    if (s) continue;
    const int n = std::min(left, limit);
    s = {stack.item, n, stack.wear};
    left -= n;
  }
  return left;
}

int Inventory::remove(const Item& item, int count) {
  int left = count;
  // 從後面開始拿，盡量不動到快捷欄
  for (auto s = slots_.rbegin(); s != slots_.rend() && left > 0; ++s) {
    if (s->empty() || s->item != &item) continue;
    const int n = std::min(left, s->count);
    s->count -= n;
    left -= n;
    if (s->count <= 0) *s = {};
  }
  return count - left;
}

void Inventory::sort(int first, int last) {
  std::vector<ItemStack> all;
  for (int i = first; i < last; i++)
    if ((*this)[i]) all.push_back(std::exchange((*this)[i], ItemStack{}));
  auto rank = [](const ItemStack& s) {
    using enum ItemCategory;
    constexpr std::array kOrder{Tool, Food, Utility, Signal, Nature, Build, Material};  // 常用的排前面
    return std::pair(std::ranges::find(kOrder, s.item->category()) - kOrder.begin(), s.item->index());
  };
  std::stable_sort(all.begin(), all.end(), [&](const ItemStack& a, const ItemStack& b) { return rank(a) < rank(b); });
  for (const ItemStack& s : all) add(s, first, last);
}

void Inventory::save(ByteWriter& out) const {
  out.put(static_cast<u32>(slots_.size()));
  for (const ItemStack& s : slots_) saveStack(out, s);
}

void Inventory::load(ByteReader& in) {
  const u32 n = in.count();
  for (u32 i = 0; i < n; i++) {
    const ItemStack s = loadStack(in);
    if (i < slots_.size()) slots_[i] = s;
  }
}

void saveStack(ByteWriter& out, const ItemStack& s) {
  out.put(s ? s.item->key() : std::string());
  if (!s) return;
  out.put(static_cast<i32>(s.count));
  out.put(static_cast<i32>(s.wear));
}

ItemStack loadStack(ByteReader& in) {
  const std::string key = in.text();
  if (key.empty()) return {};
  const int count = in.get<i32>(), wear = in.get<i32>();
  const Item* item = ItemRegistry::get().find(key);
  return item ? ItemStack{item, std::clamp(count, 0, item->maxStack()), std::max(0, wear)} : ItemStack{};
}

}  // namespace fy
