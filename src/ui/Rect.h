// 方嶼 — 介面排版用的矩形
#pragma once

#include "core/Math.h"

namespace fy {

struct Rect {
  double x = 0, y = 0, w = 0, h = 0;

  double right() const { return x + w; }
  double bottom() const { return y + h; }
  double cx() const { return x + w / 2; }
  double cy() const { return y + h / 2; }
  bool contains(const Vec2& p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }

  Rect inset(double d) const { return {x + d, y + d, w - d * 2, h - d * 2}; }
  Rect inset(double dx, double dy) const { return {x + dx, y + dy, w - dx * 2, h - dy * 2}; }
  Rect shifted(double dx, double dy) const { return {x + dx, y + dy, w, h}; }
  static Rect centered(double cx, double cy, double w, double h) { return {cx - w / 2, cy - h / 2, w, h}; }

  // 從邊緣切下一塊並縮小自己，由外往內排版時很方便
  Rect cutTop(double d, double gap = 0) {
    const Rect r{x, y, w, d};
    y += d + gap;
    h -= d + gap;
    return r;
  }
  Rect cutBottom(double d, double gap = 0) {
    h -= d + gap;
    return {x, y + h + gap, w, d};
  }
  Rect cutLeft(double d, double gap = 0) {
    const Rect r{x, y, d, h};
    x += d + gap;
    w -= d + gap;
    return r;
  }
  Rect cutRight(double d, double gap = 0) {
    w -= d + gap;
    return {x + w + gap, y, d, h};
  }
};

}  // namespace fy
