// 方嶼 — 關卡：一場進行中的遊戲，把世界、玩家、生物與規則串在一起
//
// 不處理畫面與選單；需要介面配合的事情透過 LevelObserver 通知。
#pragma once

#include "audio/AudioEngine.h"
#include "entity/EntityManager.h"
#include "entity/Player.h"
#include "entity/Spawner.h"
#include "game/AmbientEffects.h"
#include "game/Lighthouses.h"
#include "game/QuestLog.h"
#include "game/Sky.h"
#include "item/Containers.h"
#include "item/CraftingGrid.h"
#include "render/Particles.h"
#include "world/BlockTypes.h"
#include "world/ChunkStreamer.h"

namespace fy {

struct LevelConfig {
  std::string name = "方嶼";
  u32 seed = 1;
  bool building = false;  // 建造模式：不會受傷、材料無限
  bool monsters = true;
  bool scenic = false;    // 只當作開始畫面的背景：不換音樂、不推進任務
};

// 關卡想告訴介面的事
class LevelObserver {
 public:
  virtual ~LevelObserver() = default;
  virtual void openWorkbench(BlockPos) {}
  virtual void openKiln(BlockPos) {}
  virtual void openChest(BlockPos) {}
  virtual void openDispenser(BlockPos) {}
  virtual void showToast(const std::string& /*title*/, const std::string& /*detail*/, const Item* /*icon*/) {}
  virtual void showHint(const std::string&) {}
  virtual void showBanner(const std::string& /*title*/, const std::string& /*detail*/) {}
  virtual void showItemGained(const Item&, int /*count*/) {}
  virtual void playerDied() {}
};

class Level final : public BlockInteractor, public WorldListener {
 public:
  Level(LevelConfig config, ThreadPool& pool, ChunkRenderSink* sink, AudioEngine& audio, LevelObserver& observer);
  ~Level() override;

  // ── 每幀 ──
  void update(double dt, const PlayerInput& input);
  void stream(double budgetMs, int viewDistance);  // 暫停時也要持續載入地形
  double loading(int radius) const { return streamer_.progress(radius); }
  bool ready() const { return settled_; }          // 玩家腳下的地形是否已就緒

  // ── 成員 ──
  const LevelConfig& config() const { return config_; }
  void setMonsters(bool on) { config_.monsters = on; }
  World& world() { return world_; }
  const World& world() const { return world_; }
  const Physics& physics() const { return physics_; }
  Player& player() { return *player_; }
  const Player& player() const { return *player_; }
  EntityManager& entities() { return entities_; }
  const EntityManager& entities() const { return entities_; }
  Particles& particles() { return particles_; }
  AudioEngine& audio() { return audio_; }
  Random& random() { return random_; }
  DayClock& clock() { return clock_; }
  const DayClock& clock() const { return clock_; }
  Weather& weather() { return weather_; }
  const Environment& environment() const { return env_; }
  double rain() const { return weather_.rain(); }
  QuestLog& quests() { return quests_; }
  const Lighthouses& lighthouses() const { return lighthouses_; }
  bool sanctuaryAt(const Vec3& p) const { return lighthouses_.protects(p); }
  double seconds() const { return seconds_; }  // 這個世界總共玩了多久
  double sleepFade() const;                    // 睡覺時的黑幕 0–1
  bool sleeping() const { return sleep_ >= 0; }

  // ── 規則 ──
  bool placeBlock(const Item& item, BlockId id, const RayHit& hit);
  void breakBlock(BlockPos p, const ToolInfo* tool, bool harvest);
  void explode(const Vec3& center, double radius, double damage);
  void kindle(BlockPos lamp);        // 點亮燈塔
  ItemStack craft(CraftingGrid& grid);  // 用掉格子裡的一份材料，回傳成品；擺得不成形就是空的
  ChestEntity& chestAt(BlockPos p);
  KilnEntity& kilnAt(BlockPos p);
  DispenserEntity& dispenserAt(BlockPos p);
  void onItemGained(const Item& item, int count);
  void onPlayerDeath();
  void respawn();

  // ── 回饋 ──
  void report(const GameEvent& e);
  void toast(const std::string& title, const std::string& detail, const Item* icon) { observer_.showToast(title, detail, icon); }
  void hint(const std::string& text) override { observer_.showHint(text); }
  void shake(double amount) { shake_ = std::min(1.2, shake_ + amount); }
  double shaking() const { return shake_; }
  void flash(const Vec3& at, double radius, double seconds) { flashes_.push_back({at, radius, seconds}); }
  void collectFlashes(std::vector<PointLight>& out) const;

  // ── 方塊觸發的動作（BlockInteractor） ──
  void openWorkbench(BlockPos p) override { observer_.openWorkbench(p); }
  void openKiln(BlockPos p) override;
  void openChest(BlockPos p) override;
  void openDispenser(BlockPos p) override;
  void sleepOn(BlockPos foot) override;
  void touchBeacon(BlockPos p) override;
  void ignite(BlockPos p) override;
  void harvestTea(BlockPos p) override;

  // ── 世界事件（WorldListener） ──
  void onBlockBroken(BlockPos p, BlockId id, bool explosion) override;
  void onBlockFalling(BlockPos p, BlockId id) override;
  void onFizz(BlockPos p) override;
  void onBlockEntityRemoved(BlockPos p, BlockEntity& entity) override;
  void onSwitched(BlockPos p, bool on) override;
  void onDoorMoved(BlockPos p, bool open) override;
  void onPistonMoved(BlockPos p, bool out) override;
  void onPowered(BlockPos p, const Block& machine) override;
  void onTriggered(BlockPos p, const Block& machine) override;
  bool isSteppedOn(BlockPos p, bool livingOnly) override;

  // 第 2 版多了副手，方塊對照表也能超過 256 種；舊版的存檔照樣讀得進來
  static constexpr u32 kSaveVersion = 2;
  void save(ByteWriter& out) const;
  void load(ByteReader& in, u32 version = kSaveVersion);

 private:
  struct Flash {
    Vec3 at;
    double radius, left;
  };

  void settlePlayer();
  std::optional<Vec3> standingSpot(int x, int z) const;  // 這一格能站人的地面
  void updateSleep(double dt);
  void updateAmbience();
  void updateDiscoveries(double dt);
  void shatter(BlockPos p, BlockId id);  // 碎裂的粒子與聲音
  void pressPlates();
  void shoveEntities();                    // 活塞把擋在路上的人和東西推開
  void dispense(BlockPos p, int face);
  void playNote(BlockPos p, int note);
  BlockEntity* facilityAt(BlockPos p);     // 這一格能不能收東西
  void saveEdits(ByteWriter& out) const;
  void loadEdits(ByteReader& in, u32 version);

  LevelConfig config_;
  AudioEngine& audio_;
  LevelObserver& observer_;
  Random random_;
  World world_;
  Physics physics_;
  Particles particles_;
  EntityManager entities_;
  std::unique_ptr<Player> player_;
  Spawner spawner_;
  AmbientEffects ambient_;
  Lighthouses lighthouses_;
  QuestLog quests_;
  DayClock clock_;
  Weather weather_;
  Environment env_;
  ChunkStreamer streamer_;

  BlockPos worldSpawn_;
  bool settled_ = false, populated_ = false, restored_ = false;
  double tickDebt_ = 0, seconds_ = 0, shake_ = 0, sleep_ = -1;
  double discoveryWait_ = 0, soaked_ = 0;
  std::optional<Biome> biome_;
  std::optional<BlockPos> visitedLighthouse_;
  std::vector<Flash> flashes_;
};

}  // namespace fy
