// 方嶼 — 陰影貼圖：從太陽或月亮的方向先畫一次深度
#pragma once

#include "render/GL.h"
#include "core/Math.h"

namespace fy {

class ShadowMap {
 public:
  void setSize(int size);  // 變更時重建貼圖
  // 以相機為中心、radius 為半徑涵蓋的範圍；對齊貼圖像素避免移動時閃爍
  void aim(const Vec3& light, const Vec3& eye, double radius);

  void begin() const;  // 開始繪製深度
  void end() const;
  void bind(int unit) const;

  const Mat4& matrix() const { return matrix_; }
  const Vec3& right() const { return right_; }
  const Vec3& up() const { return up_; }
  double radius() const { return radius_; }

 private:
  int size_ = 0;
  GlTexture depth_;
  GlFramebuffer framebuffer_;
  Mat4 matrix_;
  Vec3 right_, up_;
  double radius_ = 0;
};

}  // namespace fy
