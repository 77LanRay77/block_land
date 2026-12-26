// 方嶼 — 後製：HDR 畫布、反鋸齒、光暈與色調
#pragma once

#include <vector>

#include "platform/Window.h"
#include "render/GL.h"

namespace fy {

class PostProcessor {
 public:
  PostProcessor();

  struct Look {
    double exposure = 1, time = 0;
    bool submerged = false;
    bool bloom = true;
    double hurt = 0;  // 受傷時邊緣泛紅
    double fade = 0;  // 1 為全黑
    double blur = 0;  // 選單背景模糊
  };

  void resize(Size size, int samples);
  void beginScene() const;  // 之後的繪製都進到 HDR 畫布
  void present(const Look& look, unsigned target, Size targetSize) const;

  Size size() const { return size_; }
  bool multisampled() const { return static_cast<bool>(sceneSamples_); }

 private:
  struct Level {
    GlTexture texture;
    GlFramebuffer framebuffer;
    Size size;
  };
  static Level makeLevel(Size size);
  void drawBloom() const;

  Size size_;
  int samples_ = -1;
  GlFramebuffer sceneSamples_;  // 多重取樣
  GlRenderbuffer colorSamples_, depth_;
  Level scene_;
  std::vector<Level> bloom_;
  GlVertexArray empty_;
  ShaderProgram down_, up_, compose_;
};

}  // namespace fy
