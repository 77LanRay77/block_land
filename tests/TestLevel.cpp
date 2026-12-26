#include "TestLevel.h"

#include <chrono>
#include <thread>

namespace fy::test {

ThreadPool& sharedPool() {
  BlockRegistry::get();  // 靜態物件會依相反的順序解構：登錄表必須活得比還在使用它的執行緒久
  ItemRegistry::get();
  static ThreadPool pool;
  return pool;
}

AudioEngine& silentAudio() {
  static AudioEngine audio(sharedPool(), AudioEngine::Output::Silent);
  return audio;
}

TestLevel::TestLevel(const LevelConfig& config) : level_(std::make_unique<Level>(config, sharedPool(), nullptr, silentAudio(), observer)) { waitReady(); }

TestLevel::TestLevel(const LevelConfig& config, const std::vector<u8>& save) : level_(std::make_unique<Level>(config, sharedPool(), nullptr, silentAudio(), observer)) {
  ByteReader in(save);
  level_->load(in);
  waitReady();
}

void TestLevel::waitReady() {
  for (int i = 0; i < 20000; i++) {
    level_->stream(50, 3);
    if (level_->ready() && level_->loading(2) >= 1) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  throw std::runtime_error("地形一直沒有載入完成");
}

void TestLevel::run(double seconds, const PlayerInput& input) {
  constexpr double kStep = 1 / 40.;
  PlayerInput in = input;
  for (double t = 0; t < seconds - 1e-9; t += kStep) {
    level_->stream(5, 3);
    level_->update(kStep, in);
    in.jumpPressed = in.attackPressed = in.usePressed = in.pick = in.drop = in.dropAll = in.swapHands = false;  // 「按下」只發生在第一幀
    in.turn = in.tilt = 0;
    in.slot = -1;
    in.scroll = 0;
  }
}

std::vector<u8> TestLevel::save() const {
  ByteWriter out;
  level_->save(out);
  return out.bytes();
}

void TestLevel::buildStage() {
  const BlockPos p = BlockPos::of(player().pos());
  stage_ = {p.x, kStageFloor + 1, p.z};
  for (int z = -kStageRadius; z <= kStageRadius; z++)
    for (int x = -kStageRadius; x <= kStageRadius; x++) {
      world().set(at(x, -1, z), blockNamed("stone"), false);
      for (int y = 0; y < 16; y++) world().set(at(x, y, z), block::air, false);
    }
  player().teleport({stage_.x + .5, double(stage_.y), stage_.z + .5});
  player().face(0, 0);
  run(.1);
}

int TestLevel::dropped(std::string_view item) {
  int n = 0;
  level_->entities().each<ItemEntity>([&](ItemEntity& e) { n += e.stack().item == &ItemRegistry::get()[item] ? e.stack().count : 0; });
  return n;
}

}  // namespace fy::test
