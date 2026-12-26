// 方嶼 — 玩家的視角：鏡頭晃動、第一人稱的手，以及第三人稱的旅人
#pragma once

#include <array>
#include <optional>

#include "entity/EntityPainter.h"

namespace fy {

class Level;
class Item;
class Player;
enum class Hand : u8;

class PlayerView {
 public:
  enum class Perspective : u8 { First, Behind, Front };

  struct Options {
    double fov = 72;      // 垂直視角（度）
    double bobbing = 1;   // 走路時的晃動程度
    bool showHand = true;
  };

  void update(const Level& level, double dt);
  Camera camera(const Level& level, const Options& o) const;
  void draw(const Level& level, const Options& o, EntityPainter& painter, BoxBatch& batch, Frame& frame) const;

  Perspective perspective() const { return perspective_; }
  void nextPerspective() { perspective_ = static_cast<Perspective>((static_cast<int>(perspective_) + 1) % 3); }

 private:
  // 手上拿著釣竿時，回傳竿尖相對於鏡頭的位置
  std::optional<Vec3> drawHands(const Level& level, const Options& o, BoxBatch& batch, Frame& frame) const;
  std::optional<Vec3> drawHand(const Level& level, Hand hand, const Options& o, BoxBatch& batch, Frame& frame) const;
  std::optional<Vec3> drawTraveler(const Level& level, EntityPainter& painter, BoxBatch& batch) const;
  void drawFishingLine(const Level& level, EntityPainter& painter, const Vec3& tip) const;
  Pose travelerPose(const Player& player) const;

  Perspective perspective_ = Perspective::First;
  double bob_ = 0;                   // 晃動幅度，隨速度漸變
  double zoom_ = 0;                  // 奔跑時視野變寬、拉弓時變窄
  double dip_ = 0, dipSpeed_ = 0;    // 落地時鏡頭往下沉
  double fallSpeed_ = 0;
  double lagYaw_ = 0, lagPitch_ = 0;  // 手比視線慢一點點跟上
  double bodyYaw_ = 0, stride_ = 0;
  struct Holding {
    const Item* item = nullptr;
    double raise = 1;                // 換手持物時從下方舉起
  };
  std::array<Holding, 2> holding_;   // 主手與副手
  double time_ = 0;
  bool started_ = false;
};

}  // namespace fy
