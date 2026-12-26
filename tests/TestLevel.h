// 方嶼 — 給測試用的關卡：沒有畫面與聲音，時間由測試推進
#pragma once

#include <stdexcept>

#include "core/Bytes.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"

namespace fy::test {

ThreadPool& sharedPool();
AudioEngine& silentAudio();

inline ItemStack stackOf(std::string_view key, int count = 1) {
  ItemStack s = ItemRegistry::get().stack(key, count);
  if (!s) throw std::invalid_argument("測試用了不存在的物品：" + std::string(key));
  return s;
}
inline BlockId blockNamed(std::string_view key) {
  const BlockId id = BlockRegistry::get().find(key);
  if (!id && key != "air") throw std::invalid_argument("測試用了不存在的方塊：" + std::string(key));
  return id;
}

// 關卡會通知介面的事，這裡只把它們記下來
struct RecordingObserver : LevelObserver {
  std::vector<std::string> toasts, hints, banners;
  int deaths = 0;
  void showToast(const std::string& title, const std::string&, const Item*) override { toasts.push_back(title); }
  void showHint(const std::string& text) override { hints.push_back(text); }
  void showBanner(const std::string& title, const std::string&) override { banners.push_back(title); }
  void playerDied() override { deaths++; }
};

class TestLevel {
 public:
  explicit TestLevel(const LevelConfig& config = {});
  TestLevel(const LevelConfig& config, const std::vector<u8>& save);  // 從存檔內容還原

  Level& level() { return *level_; }
  Level* operator->() { return level_.get(); }
  Player& player() { return level_->player(); }
  World& world() { return level_->world(); }

  void waitReady();  // 等玩家周圍的地形載入完成
  void run(double seconds, const PlayerInput& input = {});
  std::vector<u8> save() const;

  // 在半空中清出一塊平坦的石台並把玩家放到中央，規則測試就不受地形影響。
  // 之後以 at() 取得座標：原點是玩家腳下那格的正上方，-Z 為北（玩家面對的方向）
  static constexpr int kStageRadius = 9, kStageFloor = 128;
  void buildStage();
  BlockPos at(int x, int y, int z) const { return {stage_.x + x, stage_.y + y, stage_.z + z}; }
  void put(int x, int y, int z, std::string_view block) { world().set(at(x, y, z), blockNamed(block)); }
  std::string keyAt(int x, int y, int z) { return world().blockAt(at(x, y, z)).key(); }
  void give(std::string_view item, int count = 1) { player().take(stackOf(item, count)); }
  int carried(std::string_view item) { return player().inventory().count(ItemRegistry::get()[item]); }
  int dropped(std::string_view item);  // 掉在地上的數量

  RecordingObserver observer;

 private:
  std::unique_ptr<Level> level_;
  BlockPos stage_;
};

}  // namespace fy::test
