#include "render/ShadowMap.h"

namespace fy {

void ShadowMap::setSize(int size) {
  if (size == size_) return;
  size_ = size;
  depth_ = GlTexture::make();
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, depth_.id());
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  framebuffer_ = GlFramebuffer::make();
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_.id());
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth_.id(), 0);
  glDrawBuffer(GL_NONE);
  glReadBuffer(GL_NONE);
}

void ShadowMap::aim(const Vec3& light, const Vec3& eye, double radius) {
  constexpr double kDepthRange = 190;
  radius_ = radius;
  right_ = Vec3{light.z, 0, -light.x}.normalized();
  up_ = light.cross(right_);
  const double texel = 2 * radius / size_;
  const double a = right_.dot(eye), b = up_.dot(eye);
  const double ox = a - std::floor(a / texel + .5) * texel, oy = b - std::floor(b / texel + .5) * texel;
  const Vec3 r = right_ * (1 / radius), u = up_ * (1 / radius), d = light * (-1 / kDepthRange);
  matrix_.m = {float(r.x), float(u.x), float(d.x), 0, float(r.y), float(u.y), float(d.y), 0, float(r.z), float(u.z), float(d.z), 0, float(ox / radius), float(oy / radius), 0, 1};
}

void ShadowMap::begin() const {
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_.id());
  glViewport(0, 0, size_, size_);
  glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.6f, 3);
}

void ShadowMap::end() const {
  glDisable(GL_POLYGON_OFFSET_FILL);
}

void ShadowMap::bind(int unit) const {
  glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
  glBindTexture(GL_TEXTURE_2D, depth_.id());
}

}  // namespace fy
