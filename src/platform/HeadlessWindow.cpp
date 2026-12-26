// 方嶼 — 沒有視窗的 OpenGL 環境，供自動測試與截圖使用
#include <OpenGL/OpenGL.h>

#include <stdexcept>

#include "platform/Window.h"
#include "render/GL.h"

namespace fy {

namespace {

class HeadlessWindow : public Window {
 public:
  HeadlessWindow(Size size, double ratio) : size_(size), ratio_(ratio) {
    const CGLPixelFormatAttribute attributes[] = {kCGLPFAOpenGLProfile, static_cast<CGLPixelFormatAttribute>(kCGLOGLPVersion_GL4_Core), kCGLPFAAccelerated, kCGLPFAColorSize, static_cast<CGLPixelFormatAttribute>(24), static_cast<CGLPixelFormatAttribute>(0)};
    CGLPixelFormatObj format = nullptr;
    GLint count = 0;
    if (CGLChoosePixelFormat(attributes, &format, &count) != kCGLNoError || !format) throw std::runtime_error("找不到可用的 OpenGL 4.1 顯示卡");
    const CGLError error = CGLCreateContext(format, nullptr, &context_);
    CGLDestroyPixelFormat(format);
    if (error != kCGLNoError) throw std::runtime_error("無法建立 OpenGL 環境");
    CGLSetCurrentContext(context_);
    glGenFramebuffers(1, &framebuffer_);
    glGenTextures(1, &color_);
    glBindTexture(GL_TEXTURE_2D, color_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.width, size.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
  }
  ~HeadlessWindow() override {
    CGLSetCurrentContext(nullptr);
    CGLDestroyContext(context_);
  }
  bool poll(Input&) override { return true; }  // 輸入由測試腳本提供
  void present() override { glFlush(); }
  Size pixels() const override { return size_; }
  double pixelRatio() const override { return ratio_; }
  unsigned framebuffer() const override { return framebuffer_; }

 private:
  Size size_;
  double ratio_;
  CGLContextObj context_ = nullptr;
  GLuint framebuffer_ = 0, color_ = 0;
};

}  // namespace

std::unique_ptr<Window> Window::openHeadless(Size pixels, double pixelRatio) { return std::make_unique<HeadlessWindow>(pixels, pixelRatio); }

}  // namespace fy
