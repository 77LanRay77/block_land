#include "render/PostProcessor.h"

#include "render/ShaderSources.h"

namespace fy {

namespace {

constexpr GLenum kFormat = GL_R11F_G11F_B10F;
constexpr int kBloomLevels = 6;

void bindTexture(GLenum unit, const GlTexture& t) {
  glActiveTexture(unit);
  glBindTexture(GL_TEXTURE_2D, t.id());
}

void drawFullscreen() { glDrawArrays(GL_TRIANGLES, 0, 3); }

}  // namespace

PostProcessor::PostProcessor()
    : empty_(GlVertexArray::make()),
      down_("光暈縮小", shader::bloomDown.vertex, shader::bloomDown.fragment),
      up_("光暈放大", shader::bloomUp.vertex, shader::bloomUp.fragment),
      compose_("合成", shader::compose.vertex, shader::compose.fragment) {}

PostProcessor::Level PostProcessor::makeLevel(Size size) {
  Level l{GlTexture::make(), GlFramebuffer::make(), size};
  glActiveTexture(GL_TEXTURE3);
  glBindTexture(GL_TEXTURE_2D, l.texture.id());
  glTexImage2D(GL_TEXTURE_2D, 0, kFormat, size.width, size.height, 0, GL_RGB, GL_FLOAT, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindFramebuffer(GL_FRAMEBUFFER, l.framebuffer.id());
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, l.texture.id(), 0);
  return l;
}

void PostProcessor::resize(Size size, int samples) {
  size = {std::max(2, size.width), std::max(2, size.height)};
  if (size == size_ && samples == samples_) return;
  size_ = size;
  samples_ = samples;
  scene_ = makeLevel(size);
  bloom_.clear();
  Size half = size;
  for (int i = 0; i < kBloomLevels; i++) {
    half = {std::max(2, half.width / 2), std::max(2, half.height / 2)};
    bloom_.push_back(makeLevel(half));
  }

  depth_ = GlRenderbuffer::make();
  glBindRenderbuffer(GL_RENDERBUFFER, depth_.id());
  if (samples > 1) {
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, size.width, size.height);
    colorSamples_ = GlRenderbuffer::make();
    glBindRenderbuffer(GL_RENDERBUFFER, colorSamples_.id());
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, kFormat, size.width, size.height);
    sceneSamples_ = GlFramebuffer::make();
    glBindFramebuffer(GL_FRAMEBUFFER, sceneSamples_.id());
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, colorSamples_.id());
  } else {
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, size.width, size.height);
    sceneSamples_.reset();
    colorSamples_.reset();
    glBindFramebuffer(GL_FRAMEBUFFER, scene_.framebuffer.id());
  }
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_.id());
}

void PostProcessor::beginScene() const {
  glBindFramebuffer(GL_FRAMEBUFFER, multisampled() ? sceneSamples_.id() : scene_.framebuffer.id());
  glViewport(0, 0, size_.width, size_.height);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcessor::drawBloom() const {
  constexpr float kThreshold = .95f, kSpread = .85f;
  down_.use();
  const Level* source = &scene_;
  for (std::size_t i = 0; i < bloom_.size(); i++) {
    const Level& target = bloom_[i];
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer.id());
    glViewport(0, 0, target.size.width, target.size.height);
    bindTexture(GL_TEXTURE3, source->texture);
    glUniform2f(down_.uniform("uT"), 1.f / source->size.width, 1.f / source->size.height);
    glUniform1f(down_.uniform("uThreshold"), i == 0 ? kThreshold : 0);  // 只留下夠亮的部分
    drawFullscreen();
    source = &target;
  }
  up_.use();
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glUniform1f(up_.uniform("uStrength"), kSpread);
  for (std::size_t i = bloom_.size() - 1; i > 0; i--) {
    const Level &from = bloom_[i], &to = bloom_[i - 1];
    glBindFramebuffer(GL_FRAMEBUFFER, to.framebuffer.id());
    glViewport(0, 0, to.size.width, to.size.height);
    bindTexture(GL_TEXTURE3, from.texture);
    glUniform2f(up_.uniform("uT"), .5f / from.size.width, .5f / from.size.height);
    drawFullscreen();
  }
  glDisable(GL_BLEND);
}

void PostProcessor::present(const Look& look, unsigned target, Size targetSize) const {
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(empty_.id());
  if (multisampled()) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sceneSamples_.id());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scene_.framebuffer.id());
    glBlitFramebuffer(0, 0, size_.width, size_.height, 0, 0, size_.width, size_.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }
  if (look.bloom) drawBloom();
  glBindFramebuffer(GL_FRAMEBUFFER, target);
  glViewport(0, 0, targetSize.width, targetSize.height);
  compose_.use();
  bindTexture(GL_TEXTURE3, scene_.texture);
  bindTexture(GL_TEXTURE4, bloom_[0].texture);
  glUniform4f(compose_.uniform("uP"), float(look.exposure), look.bloom ? .16f : 0, float(std::fmod(look.time, 100)), look.submerged ? 1 : 0);
  glUniform3f(compose_.uniform("uQ"), float(look.hurt), float(look.fade), float(look.blur * size_.height / 900));
  glUniform2f(compose_.uniform("uT"), 1.f / size_.width, 1.f / size_.height);
  drawFullscreen();
}

}  // namespace fy
