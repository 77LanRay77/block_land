// 方嶼 — 畫貼圖用的筆刷組：雜訊底色、筆觸、岩塊、葉片、花朵…
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

#include "core/Random.h"
#include "render/Canvas.h"

namespace fy {

using Palette = std::vector<Color>;

class Brush {
 public:
  static constexpr int S = 128;  // 貼圖邊長

  explicit Brush(std::string name);

  const std::string& name() const { return name_; }
  Canvas& canvas() { return canvas_; }
  Canvas& mask();  // 紅 = 隨環境染色的權重、綠 = 自發光
  const Canvas* maskOrNull() const { return mask_.get(); }

  bool cutout = false;  // 有鏤空的貼圖（葉子、花草、玻璃）
  Random random;

  // ── 亂數 ──
  double next() { return random.next(); }
  double range(double a, double b) { return random.range(a, b); }
  double spot() { return random.next() * S; }
  double angle() { return random.next() * 6.28; }
  const Color& pick(const Palette& p) { return random.pick(p); }

  // ── 底色 ──
  using Field = std::function<double(double x, double y)>;
  Field noise(int px, int py, int octaves = 3);  // 可無縫拼接的雜訊，回傳 0–1
  struct BaseStyle {
    double grain = 5, contrast = 1.7, hardness = .72;
  };
  void base(const Palette& ramp, int px, int py, int octaves, BaseStyle style);
  void base(const Palette& ramp, int px = 4, int py = 4, int octaves = 3) { base(ramp, px, py, octaves, BaseStyle{}); }
  // 逐像素修改；change(x, y, rgb)
  void eachPixel(const std::function<void(int x, int y, std::array<double, 3>& rgb)>& change);

  // ── 圖形 ──
  // 讓跨越邊界的圖形在對側重複，貼圖才能無縫相接
  void wrap(double x, double y, double radius, const std::function<void(Canvas&)>& draw) { wrap(canvas_, x, y, radius, draw); }
  void wrap(Canvas& target, double x, double y, double radius, const std::function<void(Canvas&)>& draw);
  void rect(double x, double y, double w, double h, const Color& c) { canvas_.fillRect(x, y, w, h, c); }
  void line(double x0, double y0, double x1, double y1, double width, const Color& c);
  void rock(double x, double y, double r, const Color& c, double squash = .75);
  void dashes(int count, const Palette& colors, double length, double width, double angle, double jitter, double alpha = 1);
  void veins(const Palette& colors, int count, double width, double wander);
  void blade(double x0, double y0, double x1, double y1, double width, const Color& c, double bend = 0) { blade(canvas_, x0, y0, x1, y1, width, c, bend); }

  static void blade(Canvas& c, double x0, double y0, double x1, double y1, double width, const Color& color, double bend = 0);
  static void polygon(Canvas& c, const std::vector<Vec2>& points, const Color& color);
  static void leaf(Canvas& c, double length, double width, const Color& color);
  static void leaf(Canvas& c, double length, double width, const Color& color, const Color& rib);
  static void flower(Canvas& c, int petals, double radius, double width, const Color& color);
  static void flower(Canvas& c, int petals, double radius, double width, const Color& color, const Color& core);
  // 在 (x, y) 旋轉後繪製
  static void at(Canvas& c, double x, double y, double rotation, const std::function<void(Canvas&)>& draw);

 private:
  std::string name_;
  Canvas canvas_;
  std::unique_ptr<Canvas> mask_;
};

using Painter = std::function<void(Brush&)>;
using PainterBook = std::unordered_map<std::string, Painter>;

void addTerrainPainters(PainterBook& book);   // 地表、岩石、礦石
void addPlantPainters(PainterBook& book);     // 樹木、花草、水中生物
void addBuildingPainters(PainterBook& book);  // 建材與設施
void addSignalPainters(PainterBook& book);    // 硃砂與機關（會借用建材的木紋，要最後加入）

}  // namespace fy
