// 方嶼 — 遺跡與景點：每一種都是 Landmark 的子類別，自己決定選址與建造方式
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "world/Chunk.h"

namespace fy {

class TerrainGenerator;
struct TerrainSample;
class Landmark;

struct LandmarkSite {
  const Landmark* type = nullptr;
  int x = 0, y = 0, z = 0;
  u32 seed = 0;
};

// 建造時的畫布：以世界座標讀寫，超出目前區塊的部分會被忽略
class LandmarkCanvas {
 public:
  LandmarkCanvas(ChunkData& chunk, ChunkPos pos) : blocks_(chunk.blocks), x0_(pos.x * 16), z0_(pos.z * 16) {}
  void put(int x, int y, int z, BlockId id) {
    if (inside(x, y, z) && y >= 1) blocks_[blockIndex(x, y, z)] = id;
  }
  std::optional<BlockId> get(int x, int y, int z) const {
    if (!inside(x, y, z)) return std::nullopt;
    return blocks_[blockIndex(x, y, z)];
  }

 private:
  bool inside(int x, int y, int z) const { return x >= x0_ && z >= z0_ && x < x0_ + 16 && z < z0_ + 16 && y >= 0 && y < kWorldHeight; }
  std::vector<BlockId>& blocks_;
  int x0_, z0_;
};

class Landmark {
 public:
  virtual ~Landmark() = default;

  const std::string& key() const { return key_; }
  int spacing() const { return spacing_; }    // 每隔幾格規劃一處
  int attempts() const { return attempts_; }  // 選址嘗試次數
  double chance() const { return chance_; }
  virtual bool blocksTrees() const { return true; }

  // 這個位置適合嗎？適合的話回傳地基高度
  virtual std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const = 0;
  virtual void build(const LandmarkSite& site, LandmarkCanvas& canvas, u32 worldSeed) const = 0;

  // 建造順序固定，才能在每個區塊得到一致結果
  static const std::vector<const Landmark*>& all();
  static const Landmark& lighthouse();

 protected:
  Landmark(std::string key, int spacing, int attempts, double chance) : key_(std::move(key)), spacing_(spacing), attempts_(attempts), chance_(chance) {}

  // 由地面往下填地基，碰到實心方塊為止
  static void foundation(LandmarkCanvas& c, const LandmarkSite& s, int dx, int dz, BlockId id, int depth);
  static void clearCylinder(LandmarkCanvas& c, const LandmarkSite& s, int radius, int y0, int y1);

 private:
  std::string key_;
  int spacing_, attempts_;
  double chance_;
};

}  // namespace fy
