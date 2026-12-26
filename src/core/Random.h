// 方嶼 — 雜湊與可重現的亂數
#pragma once

#include <cstddef>
#include <initializer_list>
#include <string_view>
#include <vector>

#include "core/Math.h"

namespace fy {

// 座標雜湊：同樣的輸入永遠得到同樣的 32 位元結果
u32 hash2(i32 x, i32 z, u32 seed);
u32 hash3(i32 x, i32 y, i32 z, u32 seed);
// 把玩家輸入的種子文字轉成數字；純數字直接採用
u32 seedFromText(std::string_view utf8);

class Random {
 public:
  explicit Random(u32 seed) : state_(seed) {}

  double next() {  // [0, 1)
    state_ += 0x6D2B79F5u;
    u32 t = (state_ ^ (state_ >> 15)) * (1u | state_);
    t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
    return (t ^ (t >> 14)) / 4294967296.0;
  }
  double range(double a, double b) { return a + (b - a) * next(); }
  int below(int n) { return static_cast<int>(next() * n); }          // 0..n-1
  int between(int a, int b) { return a + below(b - a + 1); }         // a..b（含）
  bool chance(double p) { return next() < p; }
  template <class T> const T& pick(const std::vector<T>& v) { return v[static_cast<std::size_t>(below(static_cast<int>(v.size())))]; }
  template <class T> T pick(std::initializer_list<T> v) { return *(v.begin() + below(static_cast<int>(v.size()))); }

 private:
  u32 state_;
};

}  // namespace fy
