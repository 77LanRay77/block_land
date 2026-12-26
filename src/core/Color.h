// 方嶼 — 顏色（sRGB，0–1）
#pragma once

#include "core/Math.h"

namespace fy {

struct Color {
  double r = 0, g = 0, b = 0, a = 1;

  constexpr Color() = default;
  constexpr Color(double red, double green, double blue, double alpha = 1) : r(red), g(green), b(blue), a(alpha) {}
  // 允許直接寫 0xRRGGBB
  constexpr Color(int hex, double alpha = 1) : r((hex >> 16 & 255) / 255.0), g((hex >> 8 & 255) / 255.0), b((hex & 255) / 255.0), a(alpha) {}  // NOLINT

  static constexpr Color bytes(int r, int g, int b, double a = 1) { return {r / 255.0, g / 255.0, b / 255.0, a}; }
  constexpr Color withAlpha(double alpha) const { return {r, g, b, alpha}; }
};

inline Color mix(const Color& x, const Color& y, double t) { return {mix(x.r, y.r, t), mix(x.g, y.g, t), mix(x.b, y.b, t), mix(x.a, y.a, t)}; }

}  // namespace fy
