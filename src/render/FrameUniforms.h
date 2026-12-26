// 方嶼 — 每一幀共用的著色器參數，對應 GLSL 的 Frame 區塊（std140）
#pragma once

#include "core/Math.h"
#include "render/GL.h"

namespace fy {

using Float4 = std::array<float, 4>;
inline Float4 pack(const Vec3& v, double w) { return {float(v.x), float(v.y), float(v.z), float(w)}; }

struct FrameUniforms {
  Mat4 viewProjection, inverseViewProjection, shadowMatrix;
  Float4 camera{}, light{}, lightColor{}, skyAmbient{}, groundAmbient{}, zenith{}, horizon{}, glow{}, fog{}, eye{}, sun{}, fluid{};
  std::array<Float4, 4> dynamicLights{};
};
static_assert(sizeof(FrameUniforms) == 448);

class FrameUniformBuffer {
 public:
  FrameUniformBuffer() : buffer_(GlBuffer::make()) {
    glBindBuffer(GL_UNIFORM_BUFFER, buffer_.id());
    glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameUniforms), nullptr, GL_DYNAMIC_DRAW);
  }
  void upload(const FrameUniforms& u) const {
    glBindBuffer(GL_UNIFORM_BUFFER, buffer_.id());
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, &u);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, buffer_.id());
  }

 private:
  GlBuffer buffer_;
};

}  // namespace fy
