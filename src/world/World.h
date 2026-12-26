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
#include "world/Signal.h"

namespace fy {

// 世界事件的觀察者
class WorldListener {
 public:
  virtual ~WorldListener() = default;
  virtual void onBlockBroken(BlockPos, BlockId, bool /*explosion*/) {}
  virtual void onBlockFalling(BlockPos, BlockId) {}
  virtual void onFizz(BlockPos) {}  // 水火相遇
  virtual void onBlockEntityRemoved(BlockPos, BlockEntity&) {}
  // ── 機關 ──
  virtual void onSwitched(BlockPos, bool /*on*/) {}         // 拉桿、按鈕、壓力板被扳動
  virtual void onDoorMoved(BlockPos, bool /*open*/) {}
  virtual void onPistonMoved(BlockPos, bool /*out*/) {}
  virtual void onPowered(BlockPos, const Block&) {}         // 有機關因為訊號而動了起來
  virtual void onTriggered(BlockPos, const Block&) {}       // 發射器、音磚、爆竹筒：實際效果由關卡決定
  virtual bool isSteppedOn(BlockPos, bool /*livingOnly*/) { return false; }
};

// 活塞正在推動的方塊
struct Slide {
  BlockPos to;
  int face;         // 往哪一面移動
  BlockId shown;    // 途中的樣子
  BlockId placed;   // 到了之後放下什麼
  bool shoves;      // 會不會把擋路的生物推開；縮回來的活塞頭不會
  i64 since;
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
  void schedule(BlockPos p, int ticks);  // 同一個位置一次只排一件事
  void recheck(BlockPos p) { updates_.push_back(p); }  // 下一輪更新時重新看一次四周
  std::vector<BlockPos> explode(const Vec3& center, double radius);  // 回傳被引爆的爆竹筒

  // ── 方塊實體 ──
  BlockEntity* entityAt(BlockPos p) const;
  void addEntity(BlockPos p, std::unique_ptr<BlockEntity> entity);
  const auto& blockEntities() const { return entities_; }
  void updateEntities(double seconds);

  // ── 機關 ──
  WireNetwork& wires() { return wires_; }
  void slide(BlockPos to, int face, BlockId id);                                // 方塊往前移一格，途中占住目的地
  void slideHome(BlockPos piston, int face, BlockId head, BlockId retracted);  // 活塞頭縮回底座
  const std::vector<Slide>& slides() const { return slides_; }
  const Slide* slideAt(BlockPos to) const;
  double progressOf(const Slide& m) const { return std::min(1.0, (static_cast<double>(now_ - m.since) + partialTick) / kSlideTicks); }
  void wakeSignals(ChunkPos p);  // 區塊就緒時呼叫：計時不會存檔，讓附近的機關重新看一次四周

  // ── 時間：每秒 20 次 ──
  void tick(const Vec3& center);
  double daylight = 1;     // 0–1，影響植物成長
  double partialTick = 0;  // 離下一刻還有多久（0–1），讓活塞在兩刻之間也平順

  // ── 區塊（由 ChunkStreamer 與存檔使用） ──
  Chunk* chunk(int cx, int cz) const;
  Chunk& createChunk(ChunkPos p);
  void removeChunk(ChunkPos p);
  void install(Chunk& c, ChunkData data);  // 放入地形並套用玩家改動
  const auto& chunks() const { return chunks_; }
  std::unordered_set<Chunk*>& dirtyChunks() { return dirty_; }
  std::unordered_map<ChunkPos, ChunkEdits, ChunkPosHash>& edits() { return edits_; }

 private:
  static constexpr int kSlideTicks = 3;
  struct Errand {
    BlockPos pos;
    BlockId group;  // 排程當時是哪一種方塊；換成別種之後就作廢
  };

  void markDirty(int x, int y, int z, bool urgent);
  void notifyAround(BlockPos p, bool signal);
  void beginSlide(const Slide& m);
  void finishSlides();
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
  std::map<i64, std::vector<Errand>> scheduled_;
  std::unordered_map<BlockPos, BlockId, BlockPosHash> pending_;  // 已經排了事情的位置
  WireNetwork wires_;
  std::vector<Slide> slides_;
  std::vector<BlockPos> decaying_;
  std::unordered_set<BlockPos, BlockPosHash> decayingSet_;
};

}  // namespace fy
