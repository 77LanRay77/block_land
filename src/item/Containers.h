// 方嶼 — 木箱、發射器與陶窯的內容
#pragma once

#include "item/Inventory.h"
#include "world/BlockEntity.h"

namespace fy {

// 單純用來放東西的設施
class StorageEntity : public BlockEntity {
 public:
  explicit StorageEntity(int slots) : items_(slots) {}
  std::vector<ItemStack> contents() const override { return items_.stacks(); }
  bool insert(const ItemStack& one) override { return items_.add(one) == 0; }
  void save(ByteWriter& out) const override { items_.save(out); }
  void load(ByteReader& in) override { items_.load(in); }
  Inventory& items() { return items_; }

 private:
  Inventory items_;
};

class ChestEntity : public StorageEntity {
 public:
  ChestEntity() : StorageEntity(24) {}
  Kind kind() const override { return Kind::Chest; }
};

class DispenserEntity : public StorageEntity {
 public:
  DispenserEntity() : StorageEntity(9) {}
  Kind kind() const override { return Kind::Dispenser; }
};

// 陶窯：放入燃料與材料，隨時間燒出成品
class KilnEntity : public BlockEntity {
 public:
  enum Slot { Input, Fuel, Output, SlotCount };
  static constexpr double kSecondsPerItem = 6;

  Kind kind() const override { return Kind::Kiln; }
  void update(World& world, BlockPos pos, double seconds) override;
  std::vector<ItemStack> contents() const override { return items_.stacks(); }
  bool insert(const ItemStack& one) override;  // 自己分辨是材料還是燃料
  void save(ByteWriter& out) const override;
  void load(ByteReader& in) override;

  Inventory& items() { return items_; }
  double progress() const { return progress_ / kSecondsPerItem; }                 // 目前這份燒了多少
  double flame() const { return burnTotal_ > 0 ? saturate(burn_ / burnTotal_) : 0; }  // 火還剩多少
  bool burning() const { return burn_ > 0; }

 private:
  bool canSmelt() const;
  Inventory items_{SlotCount};
  double burn_ = 0, burnTotal_ = 0, progress_ = 0;
};

// 遺跡裡的木箱：同一個世界同一個位置，內容永遠一樣
void fillWithTreasure(Inventory& items, u32 seed);

}  // namespace fy
