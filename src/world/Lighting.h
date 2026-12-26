// 方嶼 — 光照：天光與方塊光，各 0–15
#pragma once

#include <functional>

#include "world/Chunk.h"

namespace fy {

// 一次算完 3×3 區塊的光照，中央區塊的結果是精確的（背景執行緒使用）
class ChunkLighter {
 public:
  static constexpr int kWidth = 48;
  static constexpr int kArea = kWidth * kWidth;
  static constexpr int kLayers = kWorldHeight + 2;  // 上下各多一層底墊

  ChunkLighter();
  // blocks 為 48×48×162；會就地把最外圈改成不透光。回傳打包後的亮度
  const std::vector<u8>& compute(std::vector<BlockId>& blocks);

 private:
  void spread(std::vector<u8>& light, const std::vector<BlockId>& blocks, bool sky);
  std::vector<u8> sky_, block_;
  std::vector<i16> top_;
  std::vector<i32> queue_;
  std::size_t head_ = 0, tail_ = 0;
};

// 挖放方塊時只更新受影響的格子，結果與 ChunkLighter 一致
class Relighter {
 public:
  using ChunkLookup = std::function<Chunk*(int cx, int cz)>;
  using CellMarker = std::function<void(int x, int y, int z)>;

  Relighter(ChunkLookup lookup, CellMarker mark) : lookup_(std::move(lookup)), mark_(std::move(mark)) {}
  void update(int x, int y, int z);  // 方塊寫入之後呼叫

 private:
  void channel(int shift, int sx, int sy, int sz);
  Chunk* chunkAt(int x, int z) const { return grid_[static_cast<std::size_t>((z >> 4) * 5 + (x >> 4))]; }

  ChunkLookup lookup_;
  CellMarker mark_;
  std::array<Chunk*, 25> grid_{};
  std::vector<i32> add_, remove_;
  std::vector<u8> removeLevel_;
  int originX_ = 0, originZ_ = 0;
};

}  // namespace fy
