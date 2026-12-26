// 方嶼 — 關卡的畫面：把關卡目前的狀態整理成渲染器需要的一幀
#pragma once

#include "game/PlayerView.h"

namespace fy {

class LevelView {
 public:
  struct Options {
    PlayerView::Options player;
    int viewDistance = 16;
    double blur = 0, fade = 0;            // 打開選單時的模糊與變暗
    bool showTarget = true;               // 準心指著的方塊框線
    std::optional<Camera> camera = {};    // 開始畫面與拍照用的自訂鏡頭
  };

  explicit LevelView(Renderer& renderer) : renderer_(&renderer) {}

  void update(const Level& level, double dt);
  void render(Level& level, const Options& o, const Window& window);
  PlayerView& player() { return player_; }
  const Camera& camera() const { return frame_.camera; }

 private:
  void addTarget(const Level& level);

  Renderer* renderer_;
  PlayerView player_;
  BoxBatch boxes_;
  Frame frame_;
  double exposure_ = .82, time_ = 0, hurt_ = 0;
};

}  // namespace fy
