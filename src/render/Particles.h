// 方嶼 — 粒子：碎屑、水花、煙、火星與螢火蟲
#pragma once

#include <functional>
#include <vector>

#include "core/Color.h"
#include "world/World.h"

namespace fy {

struct Particle {
  Vec3 pos, velocity;
  double life = 1, size = .1;
  Color color{1, 1, 1};
  double emission = 0;
  double gravity = 0, drag = 0, grow = 0;
  double rotation = 0, spin = 0;
  bool fade = true;       // 淡入淡出；否則只在最後縮小
  bool collides = false;  // 會落在地上
  // 貼圖層；負值為純色：-1 圓點、-2 方塊、-3 雨絲（u、v 為傾斜方向）
  int layer = -1;
  double u = 0, v = 0, uvSize = 0;
  int light = -1;         // -1 代表依所在位置取得
  std::function<void(Particle&, double dt)> behavior = {};

  double age = 0;
};

struct ParticleInstance {
  std::array<float, 4> place, color, texture, light;
};
static_assert(sizeof(ParticleInstance) == 64);

class Particles {
 public:
  explicit Particles(World& world) : world_(world), random_(world.seed() ^ 0x9A771C1Eu) {}

  struct PuffStyle {
    double speed = .8, radius = .4, up = .6, life = .9, size = .14, alpha = .6, grow = .5, emission = 0;
  };

  void add(Particle p);
  void blockBits(BlockPos p, BlockId id, int count = 16, double spread = 1);  // 整格碎裂
  void blockChips(BlockPos p, BlockId id, const Vec3& at, int count);         // 挖掘時從命中點噴出
  void puff(const Vec3& at, const Color& color, int count, const PuffStyle& style);
  void puff(const Vec3& at, const Color& color, int count = 8) { puff(at, color, count, PuffStyle{}); }
  void splash(const Vec3& at, int count = 14);

  void update(double dt);
  void clear() { list_.clear(); }
  const std::vector<ParticleInstance>& instances(const Vec3& eye);

  Random& random() { return random_; }
  double density = 1;  // 設定選單的粒子數量

 private:
  void chip(BlockPos p, BlockId id, const Vec3& from, double spread, int light);
  Color tintOf(BlockId id, int x, int z) const;
  int brightestAround(BlockPos p) const;

  static constexpr std::size_t kLimit = 6000;
  World& world_;
  Random random_;
  std::vector<Particle> list_;
  std::vector<ParticleInstance> instances_;
};

}  // namespace fy
