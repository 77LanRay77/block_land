// 方嶼 — 時刻與天氣
#pragma once

#include "core/Random.h"
#include "render/Environment.h"

namespace fy {

class DayClock {
 public:
  static constexpr double kSecondsPerDay = 1200;

  double time() const { return time_; }  // 0 日出、.65 日落、1 隔天日出
  int day() const { return day_; }       // 第幾天，從 1 開始
  bool night() const { return time_ > kSunset + .015 && time_ < .985; }
  void advance(double seconds) {
    time_ += seconds / kSecondsPerDay;
    while (time_ >= 1) {
      time_ -= 1;
      day_++;
    }
  }
  void skipToMorning() {
    if (time_ > .3) day_++;
    time_ = .012;
  }
  void set(double time, int day) {
    time_ = time - std::floor(time);
    day_ = std::max(1, day);
  }

 private:
  double time_ = .06;
  int day_ = 1;
};

class Weather {
 public:
  double rain() const { return rain_; }  // 0 放晴、1 下雨，之間為過渡
  bool raining() const { return raining_; }
  void update(double dt, Random& r) {
    left_ -= dt;
    if (left_ <= 0) change(!raining_, r);
    const double step = dt / 14;
    rain_ = raining_ ? std::min(1.0, rain_ + step) : std::max(0.0, rain_ - step);
  }
  void change(bool raining, Random& r) {
    raining_ = raining;
    left_ = raining ? r.range(80, 210) : r.range(420, 1100);
  }
  void restore(bool raining, double left) {
    raining_ = raining;
    left_ = left;
    rain_ = raining ? 1 : 0;
  }
  double left() const { return left_; }

 private:
  bool raining_ = false;
  double rain_ = 0, left_ = 600;
};

}  // namespace fy
