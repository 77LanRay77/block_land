// 方嶼 — 開始畫面的背景：黃昏時分，鏡頭緩緩繞著一座亮起的燈塔
#pragma once

#include "game/Level.h"

namespace fy {

class TitleScene {
 public:
  TitleScene(ThreadPool& pool, ChunkRenderSink* sink, AudioEngine& audio);

  void update(double dt, double budgetMs);
  Camera camera(double fovDegrees) const;
  double visibility() const { return shown_; }  // 地形載入完才淡入
  Level& level() { return level_; }
  static constexpr int kViewDistance = 12;

 private:
  LevelObserver silent_;
  Level level_;
  BlockPos lamp_;
  bool kindled_ = false;
  double time_ = 0, shown_ = 0;
};

}  // namespace fy
