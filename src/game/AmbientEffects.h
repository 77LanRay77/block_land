// 方嶼 — 環境小動態：火焰、螢火蟲、落櫻、溫泉蒸氣、雨雪
#pragma once

#include "render/Particles.h"

namespace fy {

class Level;

class AmbientEffects {
 public:
  explicit AmbientEffects(Level& level) : level_(level) {}
  void update(double dt);

 private:
  void sampleBlocks(double dt);  // 隨機抽查附近的方塊
  void emitFrom(BlockPos p, BlockId id);
  void flame(const Vec3& at, bool smoke);
  void spark(const Vec3& at);  // 通電的硃砂迸出的火星
  void fireflies(double dt);
  void precipitation(double dt);
  void bubbles(double dt);
  Random& random() const;
  void add(Particle p) const;

  Level& level_;
};

}  // namespace fy
