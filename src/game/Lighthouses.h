// 方嶼 — 燈塔：主線目標。點亮後的燈塔周圍是安全區
#pragma once

#include <memory>
#include <mutex>
#include <optional>

#include "core/ThreadPool.h"
#include "render/Renderer.h"
#include "world/TerrainGenerator.h"

namespace fy {

class ByteReader;
class ByteWriter;

class Lighthouses {
 public:
  static constexpr int kCrystalsNeeded = 5;
  static constexpr double kSafeRadius = 48;

  Lighthouses(u32 seed, ThreadPool& pool);

  void update(const Vec3& player);  // 走遠時在背景重新搜尋附近的燈塔
  // 最近一座還沒點亮的燈塔
  std::optional<BlockPos> nearestUnlit(const Vec3& from) const;
  bool protects(const Vec3& p) const;
  int litCount() const { return static_cast<int>(lit_.size()); }
  bool isLit(BlockPos lamp) const { return std::find(lit_.begin(), lit_.end(), lamp) != lit_.end(); }

  int crystalsIn(BlockPos lamp) const;
  void insertCrystals(BlockPos lamp, int count);
  void light(BlockPos lamp);

  void addBeams(std::vector<LightBeam>& out, const Vec3& eye, const Environment& env, double time) const;

  void save(ByteWriter& out) const;
  void load(ByteReader& in);

 private:
  struct Search {  // 與背景工作共用
    explicit Search(u32 seed) : generator(seed) {}
    std::mutex mutex;
    TerrainGenerator generator;
    std::vector<BlockPos> found;
    bool ready = false;
  };

  ThreadPool& pool_;
  std::shared_ptr<Search> search_;
  std::vector<BlockPos> known_, lit_;
  std::vector<std::pair<BlockPos, int>> partial_;  // 已放入部分曦晶的燈塔
  std::optional<Vec3> searchedFrom_;
  bool searching_ = false;
};

}  // namespace fy
