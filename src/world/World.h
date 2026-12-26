// 方嶼 — 世界：方塊讀寫、方塊更新、隨機成長與流體排程
//
// 世界不認識畫面與玩家：發生的事情透過 WorldListener 通知，
// 區塊的載入與網格則由 ChunkStreamer 負責。
#pragma once

#include <map>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "world/BlockEntity.h"
#include "world/Chunk.h"
#include "world/Lighting.h"

namespace fy {

// 世界事件的觀察者
class WorldListener {
 public:
  virtual ~WorldListener() = default;
  virtual void onBlockBroken(BlockPos, BlockId, bool /*explosion*/) {}
  virtual void onBlockFalling(BlockPos, BlockId) {}
  virtual void onFizz(BlockPos) {}  // 水火相遇
  virtual void onBlockEntityRemoved(BlockPos, BlockEntity&) {}
};

struct ChunkPosHash {
  std::size_t operator()(const ChunkPos& p) const { return static_cast<std::size_t>(p.key() * 0x9E3779B97F4A7C15ull >> 7); }
};

using ChunkEdits = std::unordered_map<int, BlockId>;

class World {
 public:
  explicit World(u32 seed, u32 randomSeed = 1);
  ~World();
  World(const World&) = delete;
  World& operator=(const World&) = delete;

  u32 seed() const { return seed_; }
  void setListener(WorldListener* listener) { listener_ = listener; }
  WorldListener& events() { return listener_ ? *listener_ : nobody_; }
  Random& random() { return random_; }

  // ── 讀取 ──
  BlockId get(int x, int y, int z) const;
  BlockId get(BlockPos p) const { return get(p.x, p.y, p.z); }
  const Block& blockAt(BlockPos p) const { return blockOf(get(p)); }
  int light(int x, int y, int z) const;  // 高 4 位元天光、低 4 位元方塊光
  int light(BlockPos p) const { return light(p.x, p.y, p.z); }
  int brightness(BlockPos p) const;      // 考慮日夜後的實際亮度 0–15
  Biome biome(int x, int z) const;
  u16 grassTint(int x, int z) const;
  int topY(int x, int z) const;          // 最高的實心或液體方塊
  bool loaded(int x, int z) const;
  bool lit(int x, int z) const;
  Fluid fluidAt(const Vec3& p) const;

  // ── 寫入 ──
  bool set(BlockPos p, BlockId id, bool notify = true);
  void breakNaturally(BlockPos p);  // 失去支撐等自然破壞
  void schedule(BlockPos p, int ticks);
  std::vector<BlockPos> explode(const Vec3& center, double radius);  // 回傳被引爆的爆竹筒

  // ── 方塊實體 ──
  BlockEntity* entityAt(BlockPos p) const;
  void addEntity(BlockPos p, std::unique_ptr<BlockEntity> entity);
  const auto& blockEntities() const { return entities_; }
  void updateEntities(double seconds);

  // ── 時間：每秒 20 次 ──
  void tick(const Vec3& center);
  double daylight = 1;  // 0–1，影響植物成長

  // ── 區塊（由 ChunkStreamer 與存檔使用） ──
  Chunk* chunk(int cx, int cz) const;
  Chunk& createChunk(ChunkPos p);
  void removeChunk(ChunkPos p);
  void install(Chunk& c, ChunkData data);  // 放入地形並套用玩家改動
  const auto& chunks() const { return chunks_; }
  std::unordered_set<Chunk*>& dirtyChunks() { return dirty_; }
  std::unordered_map<ChunkPos, ChunkEdits, ChunkPosHash>& edits() { return edits_; }

 private:
  void markDirty(int x, int y, int z, bool urgent);
  void notifyAround(BlockPos p);
  void flushUpdates();
  void runScheduled();
  void decayLeaves();
  void findOrphanLeaves(BlockPos cut);

  u32 seed_;
  Random random_;
  WorldListener* listener_ = nullptr;
  WorldListener nobody_;

  std::unordered_map<ChunkPos, std::unique_ptr<Chunk>, ChunkPosHash> chunks_;
  mutable ChunkPos lastPos_{};
  mutable Chunk* lastChunk_ = nullptr;
  std::unordered_map<ChunkPos, ChunkEdits, ChunkPosHash> edits_;
  std::unordered_map<BlockPos, std::unique_ptr<BlockEntity>, BlockPosHash> entities_;
  std::unordered_set<Chunk*> dirty_;
  Relighter relighter_;

  i64 now_ = 0;
  u64 nextTicket_ = 1;
  std::vector<BlockPos> updates_;
  std::map<i64, std::vector<BlockPos>> scheduled_;
  std::unordered_set<BlockPos, BlockPosHash> scheduledSet_;
  std::vector<BlockPos> decaying_;
  std::unordered_set<BlockPos, BlockPosHash> decayingSet_;
};

}  // namespace fy
