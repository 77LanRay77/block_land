// 方嶼 — 2D 畫布：包裝 CoreGraphics，用來繪製貼圖與圖示
//
// 座標以左上角為原點，路徑在填色或描邊後仍會保留，可以接著使用。
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/Color.h"

struct CGContext;

namespace fy {

struct Gradient {
  struct Stop {
    double at;
    Color color;
  };
  bool radial = false;
  double x0 = 0, y0 = 0, r0 = 0, x1 = 0, y1 = 0, r1 = 0;
  std::vector<Stop> stops;

  static Gradient linear(double x0, double y0, double x1, double y1, std::vector<Stop> stops) { return {false, x0, y0, 0, x1, y1, 0, std::move(stops)}; }
  static Gradient circular(double x0, double y0, double r0, double x1, double y1, double r1, std::vector<Stop> stops) { return {true, x0, y0, r0, x1, y1, r1, std::move(stops)}; }
};

class Canvas {
 public:
  Canvas(int width, int height);
  ~Canvas();
  Canvas(const Canvas&) = delete;
  Canvas& operator=(const Canvas&) = delete;

  int width() const { return width_; }
  int height() const { return height_; }

  // ── 變換與狀態 ──
  void save();
  void restore();
  void translate(double x, double y);
  void rotate(double radians);
  void scale(double x, double y);
  void setAlpha(double a);
  void setLineWidth(double w);
  void setRoundCap(bool round);

  // ── 路徑 ──
  void beginPath();
  void moveTo(double x, double y);
  void lineTo(double x, double y);  // 路徑為空時等同 moveTo
  void quadTo(double cx, double cy, double x, double y);
  void cubicTo(double c1x, double c1y, double c2x, double c2y, double x, double y);
  void arc(double x, double y, double r, double from, double to);
  void ellipse(double x, double y, double rx, double ry, double rotation = 0, double from = 0, double to = kTau);
  void circle(double x, double y, double r) { arc(x, y, r, 0, kTau); }
  void roundRect(double x, double y, double w, double h, double r);
  void polygon(const std::vector<Vec2>& points);
  void closePath();
  void clip();

  // ── 上色 ──
  void fill(const Color& c);
  void fill(const Gradient& g);
  void stroke(const Color& c);
  void fillRect(double x, double y, double w, double h, const Color& c);
  void fillRect(double x, double y, double w, double h, const Gradient& g);
  void strokeRect(double x, double y, double w, double h, const Color& c);

  // ── 像素（RGBA，未預乘） ──
  std::vector<u8> pixels() const;
  void setPixels(const std::vector<u8>& rgba);

 private:
  CGContext* context_ = nullptr;
  int width_, height_;
  mutable std::vector<u8> data_;  // 預乘的 RGBA，由 CoreGraphics 直接寫入
};

// 把 RGBA 像素存成 PNG
bool savePng(const std::string& path, int width, int height, const std::vector<u8>& rgba);

struct Picture {
  int width = 0, height = 0;
  std::vector<u8> rgba;
};
std::optional<Picture> loadPicture(const std::string& path);

}  // namespace fy
