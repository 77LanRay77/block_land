// 方嶼 — 介面繪圖：所有圖形、文字與圖示收集成一批，最後一次畫出
//
// 座標單位是「介面點」，會依視窗大小自動縮放，左上角為原點。
#pragma once

#include "platform/Window.h"
#include "render/IconAtlas.h"
#include "ui/Font.h"
#include "ui/Rect.h"

namespace fy {

enum class Align : u8 { Left, Center, Right };

struct TextStyle {
  double size = 16;
  Color color{.953, .918, .839};
  FontWeight weight = FontWeight::Regular;
  Align align = Align::Left;
  double spacing = 0;  // 字距
  double shadow = 0;   // 陰影濃度；直接疊在世界畫面上的文字用
};

class UiRenderer {
 public:
  UiRenderer(Font& font, const IconAtlas& icons);

  void begin(const Window& window, double userScale);
  void end();

  double width() const { return width_; }
  double height() const { return height_; }
  double scale() const { return scale_; }  // 一個介面點等於幾個像素
  Rect screen() const { return {0, 0, width_, height_}; }

  // ── 圖形 ──
  void fill(const Rect& r, const Color& c, double corner = 0) { gradient(r, c, c, corner); }
  void gradient(const Rect& r, const Color& top, const Color& bottom, double corner = 0);
  void fade(const Rect& r, const Color& left, const Color& right);  // 由左到右的漸層
  void border(const Rect& r, const Color& c, double thickness = 1.5, double corner = 0);
  void glow(const Rect& r, const Color& c, double spread);           // 柔和的外暈或陰影
  void ring(double cx, double cy, double radius, double thickness, const Color& c, double from = 0, double portion = 1);
  void line(double x0, double y0, double x1, double y1, const Color& c, double thickness = 1.5);  // 水平或垂直線

  // ── 文字：y 為文字的垂直中心 ──
  void text(const std::string& s, double x, double y, const TextStyle& style);
  double textWidth(const std::string& s, const TextStyle& style);
  // 自動斷行，回傳總高度；y 為第一行的頂端
  double paragraph(const std::string& s, const Rect& area, const TextStyle& style, double lineHeight = 1.5, bool measureOnly = false);

  // ── 圖示 ──
  void item(const Item& item, const Rect& r, double alpha = 1, double gray = 0) { icon(icons_.of(item), r, alpha, gray); }
  void symbol(Symbol s, const Rect& r, double alpha = 1, double gray = 0) { icon(icons_.of(s), r, alpha, gray); }
  void picture(GLuint texture, const Rect& r, double alpha = 1);  // 任意圖片（世界縮圖）

  // ── 裁切與整體透明度 ──
  void pushClip(const Rect& r);
  void popClip();
  void pushAlpha(double a);
  void popAlpha();

 private:
  struct Shape {
    float rect[4], uv[4], top[4], bottom[4], params[4], clip[4];
  };
  enum class Kind { Fill, Border, Glow, Ring, Glyph, Icon, Picture };

  void icon(const IconAtlas::Uv& uv, const Rect& r, double alpha, double gray);
  Shape& push(Kind kind, const Rect& r, const Color& top, const Color& bottom, double a = 0, double b = 0, double c = 0);
  void flush();

  Font& font_;
  const IconAtlas& icons_;
  ShaderProgram program_;
  GlVertexArray array_;
  GlBuffer buffer_;
  std::vector<Shape> shapes_;
  std::vector<Rect> clips_;
  std::vector<double> alphas_;
  double width_ = 0, height_ = 0, scale_ = 1;
  Size pixels_;
  unsigned framebuffer_ = 0;
};

}  // namespace fy
