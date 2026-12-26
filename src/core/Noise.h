// 方嶼 — 梯度雜訊（Perlin noise）與碎形疊加
#pragma once

#include "core/Random.h"

namespace fy {

class Noise {
 public:
  explicit Noise(u32 seed);

  double at(double x, double y) const;
  double at(double x, double y, double z) const;
  double fbm(double x, double y, int octaves) const;     // 碎形布朗運動
  double ridge(double x, double y, int octaves) const;   // 山脊狀雜訊

 private:
  std::array<u8, 512> perm_{};
};

}  // namespace fy
