// 方嶼 — 物品欄位：背包、木箱與背簍共用
#pragma once

#include "item/Item.h"

namespace fy {

class ByteReader;
class ByteWriter;
class Ingredient;

class Inventory {
 public:
  explicit Inventory(int slots) : slots_(static_cast<std::size_t>(slots)) {}

  int size() const { return static_cast<int>(slots_.size()); }
  ItemStack& operator[](int i) { return slots_[static_cast<std::size_t>(i)]; }
  const ItemStack& operator[](int i) const { return slots_[static_cast<std::size_t>(i)]; }
  const std::vector<ItemStack>& stacks() const { return slots_; }
  bool empty() const;

  int count(const Item& item) const;
  int count(const Ingredient& need) const;
  bool has(const Item& item) const { return count(item) > 0; }
  int roomFor(const Item& item) const;  // 還放得下幾個
  bool hasRoomFor(const Item& item) const { return roomFor(item) > 0; }

  // 先疊到現有的同類物品上，再找空格；回傳放不下的數量
  int add(const ItemStack& stack) { return add(stack, 0, size()); }
  int add(const ItemStack& stack, int first, int last);  // 只使用 [first, last) 的格子
  // 取走指定數量，回傳實際取走多少
  int remove(const Item& item, int count);
  void clear() { std::fill(slots_.begin(), slots_.end(), ItemStack{}); }
  void sort(int first, int last);  // 合併並依類別排序

  void save(ByteWriter& out) const;
  void load(ByteReader& in);

 private:
  std::vector<ItemStack> slots_;
};

// 以物品名稱（而非編號）存檔，日後新增物品也不會錯位
void saveStack(ByteWriter& out, const ItemStack& stack);
ItemStack loadStack(ByteReader& in);

inline bool stacksWith(const ItemStack& a, const ItemStack& b) { return a.item == b.item && a.item && a.item->maxStack() > 1; }

}  // namespace fy
