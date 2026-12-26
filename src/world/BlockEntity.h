// 方嶼 — 帶有額外資料的方塊（木箱的內容、陶窯的火候…）
#pragma once

#include <vector>

#include "core/Math.h"

namespace fy {

class World;
class ByteReader;
class ByteWriter;
struct ItemStack;

class BlockEntity {
 public:
  enum class Kind : u8 { Chest = 1, Kiln = 2, Dispenser = 3 };

  virtual ~BlockEntity() = default;
  virtual Kind kind() const = 0;
  virtual void update(World&, BlockPos, double /*seconds*/) {}
  virtual std::vector<ItemStack> contents() const = 0;  // 被破壞時掉出來的東西
  virtual bool insert(const ItemStack& one) = 0;        // 從外面塞進一份東西；放不下就回傳 false
  virtual void save(ByteWriter&) const = 0;
  virtual void load(ByteReader&) = 0;
};

}  // namespace fy
