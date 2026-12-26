// 方嶼 — 物品登錄表
#pragma once

#include <memory>
#include <unordered_map>

#include "item/Item.h"

namespace fy {

class ItemRegistry {
 public:
  static const ItemRegistry& get();

  const std::vector<std::unique_ptr<Item>>& all() const { return items_; }
  const Item* find(std::string_view key) const;
  const Item& operator[](std::string_view key) const;  // 找不到時丟出例外
  ItemStack stack(std::string_view key, int count = 1) const { return {find(key), count, 0}; }

 private:
  ItemRegistry();
  template <class T, class... Args> T& add(ItemInfo info, Args&&... args);
  void registerBlocks();
  void registerMaterials();
  void registerFood();
  void registerTools();
  void registerGear();

  std::vector<std::unique_ptr<Item>> items_;
  std::unordered_map<std::string_view, const Item*> byKey_;
};

}  // namespace fy
