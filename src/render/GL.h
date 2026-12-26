// 方嶼 — OpenGL 物件的 RAII 包裝：離開作用域自動釋放
#pragma once

#include <OpenGL/gl3.h>

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fy {

// Traits 需提供 create() 與 destroy(id)
template <class Traits>
class GlHandle {
 public:
  GlHandle() = default;
  static GlHandle make() {
    GlHandle h;
    h.id_ = Traits::create();
    return h;
  }
  ~GlHandle() { reset(); }
  GlHandle(GlHandle&& o) noexcept : id_(std::exchange(o.id_, 0)) {}
  GlHandle& operator=(GlHandle&& o) noexcept {
    if (this != &o) {
      reset();
      id_ = std::exchange(o.id_, 0);
    }
    return *this;
  }
  GLuint id() const { return id_; }
  explicit operator bool() const { return id_ != 0; }
  void reset() {
    if (id_) Traits::destroy(std::exchange(id_, 0));
  }

 private:
  GLuint id_ = 0;
};

#define FY_GL_TRAITS(Name, Create, Destroy)              \
  struct Name {                                          \
    static GLuint create() {                             \
      GLuint id = 0;                                     \
      Create(1, &id);                                    \
      return id;                                         \
    }                                                    \
    static void destroy(GLuint id) { Destroy(1, &id); }  \
  };
FY_GL_TRAITS(BufferTraits, glGenBuffers, glDeleteBuffers)
FY_GL_TRAITS(TextureTraits, glGenTextures, glDeleteTextures)
FY_GL_TRAITS(VertexArrayTraits, glGenVertexArrays, glDeleteVertexArrays)
FY_GL_TRAITS(FramebufferTraits, glGenFramebuffers, glDeleteFramebuffers)
FY_GL_TRAITS(RenderbufferTraits, glGenRenderbuffers, glDeleteRenderbuffers)
#undef FY_GL_TRAITS

using GlBuffer = GlHandle<BufferTraits>;
using GlTexture = GlHandle<TextureTraits>;
using GlVertexArray = GlHandle<VertexArrayTraits>;
using GlFramebuffer = GlHandle<FramebufferTraits>;
using GlRenderbuffer = GlHandle<RenderbufferTraits>;

class ShaderProgram {
 public:
  ShaderProgram(const std::string& name, const std::string& vertex, const std::string& fragment, const std::vector<std::string>& defines = {});
  ~ShaderProgram() { glDeleteProgram(id_); }
  ShaderProgram(const ShaderProgram&) = delete;
  ShaderProgram& operator=(const ShaderProgram&) = delete;

  void use() const { glUseProgram(id_); }
  GLint uniform(const std::string& name) const {  // 沒有用到的變數回傳 -1，OpenGL 會忽略
    const auto it = uniforms_.find(name);
    return it == uniforms_.end() ? -1 : it->second;
  }

 private:
  GLuint id_ = 0;
  std::unordered_map<std::string, GLint> uniforms_;
};

}  // namespace fy
