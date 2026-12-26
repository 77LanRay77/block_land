#include "render/GL.h"

#include <stdexcept>

namespace fy {

namespace {

GLuint compile(GLenum type, const std::string& name, const std::string& body, const std::vector<std::string>& defines) {
  std::string source = "#version 410 core\n";
  for (const std::string& d : defines) source += "#define " + d + "\n";
  source += body;
  const char* text = source.c_str();
  const GLuint shader = glCreateShader(type);
  glShaderSource(shader, 1, &text, nullptr);
  glCompileShader(shader);
  GLint ok = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[4096] = "";
    glGetShaderInfoLog(shader, sizeof log, nullptr, log);
    glDeleteShader(shader);
    throw std::runtime_error("著色器「" + name + "」編譯失敗：\n" + log);
  }
  return shader;
}

}  // namespace

ShaderProgram::ShaderProgram(const std::string& name, const std::string& vertex, const std::string& fragment, const std::vector<std::string>& defines) {
  const GLuint v = compile(GL_VERTEX_SHADER, name, vertex, defines), f = compile(GL_FRAGMENT_SHADER, name, fragment, defines);
  id_ = glCreateProgram();
  glAttachShader(id_, v);
  glAttachShader(id_, f);
  glLinkProgram(id_);
  glDeleteShader(v);
  glDeleteShader(f);
  GLint ok = 0;
  glGetProgramiv(id_, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[4096] = "";
    glGetProgramInfoLog(id_, sizeof log, nullptr, log);
    glDeleteProgram(id_);
    throw std::runtime_error("著色器「" + name + "」連結失敗：\n" + log);
  }
  GLint count = 0;
  glGetProgramiv(id_, GL_ACTIVE_UNIFORMS, &count);
  for (GLint i = 0; i < count; i++) {
    char buffer[128];
    GLint size = 0;
    GLenum type = 0;
    glGetActiveUniform(id_, static_cast<GLuint>(i), sizeof buffer, nullptr, &size, &type, buffer);
    const GLint location = glGetUniformLocation(id_, buffer);
    if (location >= 0) uniforms_[buffer] = location;
  }
  if (const GLuint block = glGetUniformBlockIndex(id_, "Frame"); block != GL_INVALID_INDEX) glUniformBlockBinding(id_, block, 0);
  // 每個取樣器固定對應一個貼圖單元
  use();
  constexpr std::pair<const char*, GLint> kUnits[] = {{"uTex", 0}, {"uNoise", 1}, {"uShadow", 2}, {"uA", 3}, {"uB", 4}, {"uFont", 5}, {"uIcons", 6}};
  for (const auto& [sampler, unit] : kUnits) glUniform1i(uniform(sampler), unit);
}

}  // namespace fy
