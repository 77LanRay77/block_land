// 方嶼 — 合成格：背包裡是 2×2，木工台是 3×3
//
// 把材料擺成某張配方的樣子就能做出成品；可以自己擺，也可以照著配方自動鋪好。
#pragma once

#include "item/Inventory.h"

namespace fy {

class Recipe;

class CraftingGrid {
 public:
  static constexpr int kMaxSize = 3, kMaxCells = kMaxSize * kMaxSize;

  explicit CraftingGrid(int size) : size_(size), cells_(size * size) {}

  int size() const { return size_; }
  bool empty() const { return cells_.empty(); }
  Inventory& cells() { return cells_; }
  const Inventory& cells() const { return cells_; }
  int indexOf(int x, int y) const { return y * size_ + x; }
  const ItemStack& at(int x, int y) const { return cells_[indexOf(x, y)]; }

  int filled() const;            // 有幾格放了東西
  const Recipe* recipe() const;  // 現在擺的是哪一張配方；還不成形時是 nullptr
  void consume();                // 做一次：每一格用掉一份
  // 從背包拿材料照著配方鋪好。已經擺對的留在原位；全部擺好之後再鋪，就是每格多一份。
  // 格子裡擺的是別的東西時會先收回背包。材料不夠或背包放不下就回傳 false，什麼都不動
  bool layOut(const Recipe& recipe, Inventory& bag);

 private:
  int size_;
  Inventory cells_;
};

}  // namespace fy
