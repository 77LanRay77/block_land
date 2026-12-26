// 方嶼 — 地形產生器：群島、生態區、洞穴、礦脈、樹木與遺跡
//
// 結果只取決於「種子＋座標」，所以各執行緒可以獨立產生互相吻合的區塊。
// 內部有快取，單一物件不可同時被多個執行緒使用。
#pragma once

#include <deque>
#include <unordered_map>

#include "core/Noise.h"
#include "world/Landmark.h"
#include "world/Trees.h"

namespace fy {

struct TerrainSample {
  double height = 0;     // 地表高度（未取整）
  double continent = 0;  // 離海遠近
  double mountain = 0;
  double temperature = 0, humidity = 0, flavor = 0;
  double tea = 0, basalt = 0, valley = 0, gorge = 0;
  Biome biome = Biome::Ocean;
};

class TerrainGenerator {
 public:
  explicit TerrainGenerator(u32 seed);

  ChunkData generate(ChunkPos pos);
  TerrainSample sample(double x, double z) const;
  bool caveAt(int x, int y, int z, int surface) const;
  u32 seed() const { return seed_; }

  BlockPos findSpawn();
  struct Lamp {
    BlockPos pos;  // 燈芯位置
    double distance;
  };
  std::vector<Lamp> lighthouses(double x, double z, double radius);  // 半徑內（格）的燈塔，由近到遠
  std::vector<LandmarkSite> landmarksIn(int x0, int z0, int x1, int z1);
  // 半徑 d 的圓周上，地表高度的最小與最大值
  std::pair<double, double> heightRange(int x, int z, double d) const;

 private:
  static constexpr int kMargin = 4;
  static constexpr int kPad = 16 + 2 * kMargin;
  static constexpr int kLatticeXZ = 5, kLatticeY = kWorldHeight / 4 + 1;
  using Lattice = std::array<float, kLatticeXZ * kLatticeXZ * kLatticeY>;

  struct Tree {
    int x, y, z;
    TreeKind kind;
    u32 seed;
  };

  double caveNoise(int channel, double x, double y, double z) const;
  double caveLattice(int channel, int x, int y, int z) const;
  static bool isCave(int y, int surface, int lowest, double a, double b, double chamber, double opening);
  const std::vector<Tree>& treesOf(int cx, int cz);
  const std::optional<LandmarkSite>& siteOf(const Landmark& type, int rx, int rz);
  bool nearLandmark(int x, int z);
  void tints(const TerrainSample& s, int index, ChunkData& out) const;

  // generate() 的各個階段
  void sampleColumns(ChunkPos pos, ChunkData& out);
  void fillColumns(ChunkPos pos, ChunkData& out);
  void placeOres(ChunkPos pos, ChunkData& out) const;
  void decorateCaves(ChunkPos pos, ChunkData& out) const;
  void placeCinnabar(ChunkPos pos, ChunkData& out) const;
  void plantTrees(ChunkPos pos, ChunkData& out);
  void coverSurface(ChunkPos pos, ChunkData& out) const;

  u32 seed_;
  Noise warp_, continent_, mountain_, ridge_, hill_, valley_, temperature_, humidity_, flavor_, basalt_, patch_;
  std::array<Noise, 3> cave_;

  std::array<TerrainSample, 256> columns_{};
  std::array<int, kPad * kPad> surface_{};
  std::array<Lattice, 3> lattice_{};
  std::unordered_map<u64, std::vector<Tree>> treeCache_;
  std::deque<u64> treeOrder_;
  std::unordered_map<u64, std::optional<LandmarkSite>> siteCache_;
};

}  // namespace fy
