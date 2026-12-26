// 方嶼 — 樹木造型：每種樹是一個 TreeShape 子類別
#pragma once

#include <functional>

#include "world/Block.h"

namespace fy {

enum class TreeKind : u8 { Camphor, Cypress, GiantCypress, Cherry, Palm };

// 接收樹木方塊的函式；leaf 為真代表葉子（只長在空處）
using TreeSink = std::function<void(int x, int y, int z, BlockId id, bool leaf)>;

class TreeShape {
 public:
  virtual ~TreeShape() = default;
  virtual void grow(int x, int y, int z, u32 seed, const TreeSink& put) const = 0;

  static const TreeShape& of(TreeKind kind);

 protected:
  TreeShape(std::string wood);
  // 橢球狀的一團葉子
  void blob(int cx, int cy, int cz, double rx, double ry, u32 seed, const TreeSink& put) const;
  // 由一點伸向另一點的枝幹
  void limb(int x0, int y0, int z0, int x1, int y1, int z1, const TreeSink& put) const;

  BlockId log_, logX_, logZ_, leaves_;
};

}  // namespace fy
