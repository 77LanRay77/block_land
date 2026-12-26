// 方嶼 — 天色：依時刻與天氣決定陽光、環境光與霧
#pragma once

#include "core/Math.h"

namespace fy {

inline constexpr double kSunset = .65;  // 一天從日出 0 開始，到 .65 日落

struct Environment {
  double elevation = 0;  // 太陽高度（方向向量的 y）
  double day = 1, night = 0, twilight = 0;
  Vec3 sun, light;       // 太陽方向；主光源方向（夜晚為月亮）
  // 以下皆為線性色彩
  Vec3 sunColor, skyAmbient, groundAmbient, zenith, horizon, glow;
  double glowStrength = 0;
  double mist = 0, mistTop = 64, haze = 0;
  double cloudThreshold = .5, stars = 0;

  static Environment at(double timeOfDay, double rain = 0);
};

}  // namespace fy
