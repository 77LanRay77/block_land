// 方嶼 — 文字：以 CoreText 排版，把用到的字即時畫進一張圖集
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "render/GL.h"

namespace fy {

enum class FontWeight : unsigned char { Regular, Medium, Bold };

class Font {
 public:
  struct Quad {  // 位置相對於基線起點，單位為像素，Y 軸朝下
    float x, y, w, h;
    float u0, v0, u1, v1;
  };
  struct Line {
    std::vector<Quad> quads;
    double width = 0;
  };

  Font();
  ~Font();
  Font(const Font&) = delete;
  Font& operator=(const Font&) = delete;

  void beginFrame();  // 圖集快滿時在這裡清空重來
  const Line& layout(const std::string& text, double pixels, FontWeight weight, double spacing = 0);
  double width(const std::string& text, double pixels, FontWeight weight, double spacing = 0) { return layout(text, pixels, weight, spacing).width; }
  // 依寬度斷行，標點不會落在行首
  const std::vector<std::string>& wrap(const std::string& text, double pixels, FontWeight weight, double maxWidth);

  GLuint texture() const { return texture_.id(); }

  // 把一個字畫成 size×size 的灰階點陣，用來拼出方塊標題
  static std::vector<unsigned char> rasterize(const std::string& character, int size);

 private:
  struct Glyph {
    float left = 0, top = 0, w = 0, h = 0, u0 = 0, v0 = 0, u1 = 0, v1 = 0;
  };
  const void* fontFor(double pixels, FontWeight weight);  // CTFontRef
  int internFont(const void* font);                       // 含替代字型在內，給每個字型一個編號
  const Glyph& glyph(int font, unsigned short id);
  void clear();

  static constexpr int kAtlas = 2048;
  GlTexture texture_;
  int shelfX_ = 1, shelfY_ = 1, shelfHeight_ = 0;
  bool full_ = false;
  std::unordered_map<long long, const void*> fonts_;
  std::vector<const void*> known_;
  std::unordered_map<long long, Glyph> glyphs_;
  std::unordered_map<std::string, Line> lines_;
  std::unordered_map<std::string, std::vector<std::string>> wrapped_;
};

}  // namespace fy
