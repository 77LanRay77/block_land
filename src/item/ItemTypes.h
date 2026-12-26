// 方嶼 — 各種物品（Item 的子類別）
#pragma once

#include "item/Item.h"

namespace fy {

class BlockItem : public Item {
 public:
  BlockItem(ItemInfo info, BlockId block) : Item(std::move(info)), block_(block) {}
  BlockId block() const override { return block_; }
  int glow() const override { return blockOf(block_).props().emission; }
  bool use(const ItemUse&) const override;
  bool launch(const ItemLaunch&) const override;  // 爆竹筒會點燃

 private:
  BlockId block_;
};

// 有自己的造型，放下後才變成方塊（硃砂）
class DustItem : public Item {
 public:
  DustItem(ItemInfo info, BlockId placed) : Item(std::move(info)), placed_(placed) {}
  bool use(const ItemUse&) const override;

 private:
  BlockId placed_;
};

// 種在耕地上的種子
class SeedItem : public Item {
 public:
  SeedItem(ItemInfo info, BlockId sprout) : Item(std::move(info)), sprout_(sprout) {}
  bool use(const ItemUse&) const override;

 private:
  BlockId sprout_;
};

class FoodItem : public Item {
 public:
  // sprout：可以種下的食物（地瓜）；placed：也能當方塊放置（野菇）
  FoodItem(ItemInfo info, Nutrition nutrition, BlockId sprout = 0, BlockId placed = 0) : Item(std::move(info)), nutrition_(nutrition), sprout_(sprout), placed_(placed) {}
  const Nutrition* nutrition() const override { return &nutrition_; }
  BlockId block() const override { return placed_; }
  bool use(const ItemUse&) const override;

 private:
  Nutrition nutrition_;
  BlockId sprout_, placed_;
};

class ToolItem : public Item {
 public:
  struct Stats {
    ToolInfo tool;
    double damage, cooldown;
    int durability;
  };
  ToolItem(ItemInfo info, Stats stats) : Item(std::move(info)), stats_(stats) {}
  const ToolInfo* tool() const override { return &stats_.tool; }
  int durability() const override { return stats_.durability; }
  double attackDamage() const override { return stats_.damage; }
  double attackCooldown() const override { return stats_.cooldown; }

 private:
  Stats stats_;
};

class HoeItem : public ToolItem {
 public:
  using ToolItem::ToolItem;
  bool use(const ItemUse&) const override;  // 翻土成耕地
};

class BowItem : public Item {
 public:
  using Item::Item;
  int durability() const override { return 260; }
  bool use(const ItemUse&) const override;  // 按住拉弓，放開射出
};

class ArrowItem : public Item {
 public:
  using Item::Item;
  bool launch(const ItemLaunch&) const override;
};

class FishingRodItem : public Item {
 public:
  using Item::Item;
  int durability() const override { return 90; }
  bool use(const ItemUse&) const override;
};

class TubeItem : public Item {  // 空竹筒
 public:
  using Item::Item;
  bool aimsAtFluids() const override { return true; }
  bool use(const ItemUse&) const override;
  bool launch(const ItemLaunch&) const override;
};

class WaterTubeItem : public Item {
 public:
  using Item::Item;
  bool use(const ItemUse&) const override;
  bool launch(const ItemLaunch&) const override;
};

class SkyLanternItem : public Item {
 public:
  using Item::Item;
  int glow() const override { return 11; }
  bool use(const ItemUse&) const override;
  bool launch(const ItemLaunch&) const override;
};

class FireworkItem : public Item {
 public:
  using Item::Item;
  bool use(const ItemUse&) const override;
  bool launch(const ItemLaunch&) const override;
};

class RaftItem : public Item {
 public:
  using Item::Item;
  bool aimsAtFluids() const override { return true; }
  bool use(const ItemUse&) const override;
};

class ArmorItem : public Item {
 public:
  ArmorItem(ItemInfo info, double protection) : Item(std::move(info)), protection_(protection) {}
  double protection() const override { return protection_; }

 private:
  double protection_;
};

// 天燈的外型，物品與放飛後的實體共用
const std::vector<ModelBox>& skyLanternModel();

}  // namespace fy
