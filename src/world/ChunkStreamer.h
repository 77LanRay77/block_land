// 方嶼 — 區塊串流：依玩家位置在背景產生地形、計算光照與網格
#pragma once

#include <atomic>
#include <mutex>

#include "core/ObjectPool.h"
#include "core/ThreadPool.h"
#include "world/ChunkMesher.h"
#include "world/TerrainGenerator.h"
#include "world/World.h"

namespace fy {

// 接收網格的一方（渲染器）；測試時可以不接
class ChunkRenderSink {
 public:
  virtual ~ChunkRenderSink() = default;
  virtual void uploadSection(Chunk& chunk, int section, const MeshData& mesh) = 0;
  virtual void releaseChunk(Chunk& chunk) = 0;
};

class ChunkStreamer {
 public:
  ChunkStreamer(World& world, ThreadPool& pool, ChunkRenderSink* sink);
  ~ChunkStreamer();
  ChunkStreamer(const ChunkStreamer&) = delete;
  ChunkStreamer& operator=(const ChunkStreamer&) = delete;

  void setCenter(const Vec3& p, int radius);
  void update(double budgetMs);  // 每幀呼叫：派工、收件、上傳
  double progress(int radius) const;  // 中心附近已就緒的比例 0–1
  bool idle() const { return inFlight_ == 0; }

 private:
  struct Generated {
    ChunkPos pos;
    u64 ticket;
    ChunkData data;
  };
  struct Meshed {
    ChunkPos pos;
    u64 ticket;
    u64 version;
    ChunkBuilder::Result result;
  };
  // 與背景工作共用；即使串流器先消失，工作仍可安全寫入
  struct Shared {
    explicit Shared(u32 seed);
    std::mutex mutex;
    std::vector<Generated> generated;
    std::vector<Meshed> meshed;
    std::atomic<bool> cancelled = false;
    ObjectPool<TerrainGenerator> generators;
    ObjectPool<ChunkBuilder> builders;
  };
  struct Offset {
    int x, z;
    double distance;
  };

  void dispatch();
  void requestTerrain(Chunk& c);
  bool requestMesh(Chunk& c);
  std::optional<u64> neighborhoodVersion(const Chunk& c) const;  // 3×3 都有地形時才有值
  void collectResults(double budgetMs);
  void rebuildDirty(double budgetMs);
  void rebuild(Chunk& c, unsigned mask);
  void unload(Chunk& c);

  World& world_;
  ThreadPool& pool_;
  ChunkRenderSink* sink_;
  std::shared_ptr<Shared> shared_;
  std::vector<Offset> order_;  // 由近到遠
  int radius_ = 0;
  ChunkPos center_{1 << 29, 1 << 29};
  int inFlight_ = 0;

  // 主執行緒重建網格用的小體積（18×18）
  ChunkMesher mesher_;
  std::vector<BlockId> volumeBlocks_;
  std::vector<u8> volumeLight_;
};

}  // namespace fy
