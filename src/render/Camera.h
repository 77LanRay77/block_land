// 方嶼 — 相機
#pragma once

#include "core/Math.h"

namespace fy {

struct Camera {
  Vec3 pos;
  double yaw = 0, pitch = 0, roll = 0;
  double fov = 72 * kPi / 180;  // 垂直視角（弧度）

  Vec3 forward() const { return lookDirection(yaw, pitch); }
  Vec3 right() const { return basisRight() * std::cos(roll) + basisUp() * std::sin(roll); }
  Vec3 up() const { return basisUp() * std::cos(roll) - basisRight() * std::sin(roll); }

  // 只含旋轉；世界一律以相機為原點繪製，離原點再遠也不會抖動
  Mat4 view() const {
    const Vec3 r = right(), u = up(), f = forward();
    Mat4 v;
    v.m = {float(r.x), float(u.x), float(-f.x), 0, float(r.y), float(u.y), float(-f.y), 0, float(r.z), float(u.z), float(-f.z), 0, 0, 0, 0, 1};
    return v;
  }

 private:
  Vec3 basisRight() const { return rightOf(yaw); }
  Vec3 basisUp() const { return {std::sin(yaw) * std::sin(pitch), std::cos(pitch), std::cos(yaw) * std::sin(pitch)}; }
};

}  // namespace fy
