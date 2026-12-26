#include "game/TitleScene.h"

namespace fy {

namespace {
constexpr u32 kSeed = 1;
constexpr double kDusk = .632;  // 太陽快要落下的時刻
}  // namespace

TitleScene::TitleScene(ThreadPool& pool, ChunkRenderSink* sink, AudioEngine& audio) : level_({.name = "方嶼", .seed = kSeed, .building = true, .monsters = false, .scenic = true}, pool, sink, audio, silent_) {
  lamp_ = TerrainGenerator(kSeed).lighthouses(0, 0, 300).at(0).pos;
  level_.player().teleport({lamp_.x + .5, double(lamp_.y), lamp_.z + .5});
  level_.clock().set(kDusk, 1);
}

void TitleScene::update(double dt, double budgetMs) {
  time_ += dt;
  level_.stream(budgetMs, kViewDistance);
  if (!level_.ready()) return;
  if (!kindled_) {
    kindled_ = true;
    level_.kindle(lamp_);
  }
  level_.clock().set(kDusk, 1);
  level_.weather().restore(false, 1e6);
  level_.update(dt, {});
  if (level_.loading(7) >= 1) shown_ = std::min(1.0, shown_ + dt / 1.4);
}

Camera TitleScene::camera(double fov) const {
  Camera c;
  const double a = .9 + time_ * .016;  // 繞一圈大約六分半鐘
  const Vec3 target = lamp_.center() - Vec3{0, 6, 0};
  c.pos = target + Vec3{std::cos(a) * 46, 9 + std::sin(time_ * .05) * 3, std::sin(a) * 46};
  // 燈塔放在畫面右側，左邊留給選單
  const double yaw = yawToward(target.x - c.pos.x, target.z - c.pos.z);
  c.yaw = wrapAngle(yaw + .34);
  c.pitch = -.05;
  c.fov = fov * kPi / 180;
  return c;
}

}  // namespace fy
