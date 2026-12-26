// 方嶼 — 硃砂與機關的貼圖
//
// 機關可以朝六個方向擺，同一張側面貼圖會轉來轉去，所以側面都畫成上下左右對稱。
#include "render/textures/Brush.h"

namespace fy {

namespace {

constexpr int S = Brush::S;
constexpr int kCopper = 0xc27a48, kCopperDark = 0x74391f, kCopperLight = 0xf2bd8e;
Color rgba(int r, int g, int b, double a) { return Color::bytes(r, g, b, a); }

void disc(Canvas& c, double x, double y, double r, const Color& color) {
  c.beginPath();
  c.circle(x, y, r);
  c.fill(color);
}

void ring(Canvas& c, double x, double y, double r, double width, const Color& color) {
  c.setLineWidth(width);
  c.beginPath();
  c.circle(x, y, r);
  c.stroke(color);
}

void rivet(Brush& p, double x, double y, double r = 4) {
  disc(p.canvas(), x + .8, y + 1, r, kCopperDark);
  disc(p.canvas(), x, y, r - .8, kCopper);
  disc(p.canvas(), x - 1, y - 1.2, r * .36, kCopperLight);
}

// ───────────────────────── 硃砂 ─────────────────────────

void grains(Brush& p) {  // 撒在地上的硃砂，明暗再由訊號強度決定
  p.base({0xc23a22, 0xd84a2c, 0xea6038}, 6, 6, 3, {.grain = 16, .contrast = 2});
  p.dashes(260, {0x9c2616, 0xff8a58, 0xffb285}, 3.4, 2.6, 0, 3, .75);
  p.mask().fillRect(0, 0, S, S, 0xff0000);
}

void cinnabarBlock(Brush& p) {
  p.base({0x98241a, 0xac2f20, 0xbf3e2a}, 3, 3, 3, {.grain = 7});
  p.dashes(70, {0x7a190f, 0xe06a48}, 5, 2, .8, 3, .45);
  Canvas& c = p.canvas();
  c.setLineWidth(5);
  c.strokeRect(2.5, 2.5, S - 5, S - 5, 0x6c150d);
  c.setLineWidth(2);
  c.strokeRect(6.5, 6.5, S - 13, S - 13, rgba(255, 150, 110, .55));
  for (int q = 0; q < 4; q++)
    Brush::at(c, 64, 64, q * kPi / 2, [](Canvas& k) {
      Brush::polygon(k, {{0, -10}, {13, -30}, {0, -50}, {-13, -30}}, 0x7a190f);
      Brush::polygon(k, {{0, -14}, {9.4, -30}, {0, -46}, {-9.4, -30}}, 0xff7a4a);
      Brush::polygon(k, {{0, -14}, {0, -46}, {-9.4, -30}}, 0xffa070);
    });
  for (int q = 0; q < 4; q++)
    Brush::at(p.mask(), 64, 64, q * kPi / 2, [](Canvas& k) { Brush::polygon(k, {{0, -14}, {9.4, -30}, {0, -46}, {-9.4, -30}}, 0x007000); });
}

void glowing(Brush& p) { p.base({0xe02a16, 0xee3a20, 0xf85a38}, 5, 5, 2, {.grain = 6}); }  // 亮度由方塊決定，太亮會從紅色變成黃色

void dim(Brush& p) { p.base({0x4c1913, 0x5e2119, 0x722b20}, 5, 5, 2, {.grain = 7}); }

// ───────────────────────── 石造的外殼 ─────────────────────────

void casing(Brush& p) {
  p.base({0x616a75, 0x6d7681, 0x79828c, 0x858d96}, 4, 4, 4, {.grain = 7});
  p.dashes(26, {0x545d68, 0x99a1a9}, 14, 1.6, .4, 3, .5);
  Canvas& c = p.canvas();
  c.setLineWidth(6);
  c.strokeRect(3, 3, S - 6, S - 6, 0x4a525d);
  c.setLineWidth(2.4);
  c.strokeRect(7.4, 7.4, S - 14.8, S - 14.8, rgba(196, 204, 210, .5));
}

void grooved(Brush& p) {  // 對稱的側面：中央一塊凹下去的方框
  casing(p);
  Canvas& c = p.canvas();
  p.rect(36, 36, 56, 56, 0x4f5863);
  p.rect(40, 40, 48, 48, 0x69727d);
  c.setLineWidth(2);
  c.strokeRect(41, 41, 46, 46, rgba(210, 218, 224, .35));
  for (const int x : {20, 108})
    for (const int y : {20, 108}) rivet(p, x, y);
}

void observerFront(Brush& p) {  // 一張瞪大眼睛的石獅臉
  casing(p);
  Canvas& c = p.canvas();
  for (const int side : {-1, 1}) {
    const double x = 64 + side * 25;
    disc(c, x, 55, 21, 0x3d444e);
    disc(c, x, 54, 19, kCopper);
    disc(c, x, 54, 15, 0xf1e8d2);
    disc(c, x, 54, 8.4, 0x1c1a20);
    disc(c, x - 3, 50, 2.8, 0xffffff);
    Brush::at(c, x, 28, side * .24, [](Canvas& k) {
      Brush::polygon(k, {{-20, 5}, {-14, -5}, {14, -5}, {20, 5}, {0, 1}}, 0x444c57);
      Brush::polygon(k, {{-17, 2}, {-12, -4}, {12, -4}, {17, 2}, {0, -1}}, 0x99a1a9);
    });
  }
  Brush::polygon(c, {{64, 66}, {73, 80}, {55, 80}}, 0x444c57);
  c.beginPath();
  c.roundRect(32, 88, 64, 18, 7);
  c.fill(0x2a2f38);
  for (int i = 0; i < 6; i++) p.rect(37 + i * 9.4, 90, 6.4, 7, 0xe6dcc6);
}

Painter observerBack(bool on) {
  return [on](Brush& p) {
    grooved(p);
    Canvas& c = p.canvas();
    disc(c, 64, 64, 19, 0x363d47);
    disc(c, 64, 64, 16, kCopper);
    disc(c, 64, 64, 11.4, on ? 0xff6a30 : 0x5e2119);
    disc(c, 60, 60, 3.6, on ? 0xffd0a0 : 0x8a3a2c);
    if (on) disc(p.mask(), 64, 64, 11.4, 0x00ff00);
  };
}

void dispenserFront(Brush& p) {  // 銅環圍著的龍口
  casing(p);
  Canvas& c = p.canvas();
  for (int k = 0; k < 8; k++)
    Brush::at(c, 64, 64, k * kPi / 4, [](Canvas& q) {
      Brush::polygon(q, {{-9, -36}, {0, -52}, {9, -36}}, kCopperDark);
      Brush::polygon(q, {{-6, -37}, {0, -48}, {6, -37}}, kCopper);
    });
  disc(c, 64, 64, 39, kCopperDark);
  disc(c, 64, 63, 36.6, kCopper);
  ring(c, 64, 63, 33.6, 2.2, kCopperLight);
  disc(c, 64, 64, 28, 0x33211a);
  c.beginPath();
  c.circle(64, 64, 26);
  c.fill(Gradient::circular(64, 70, 2, 64, 64, 26, {{0, 0x05070b}, {.7, 0x0c1016}, {1, 0x222a34}}));
}

// ───────────────────────── 活塞 ─────────────────────────

void pistonBody(Brush& p) {
  casing(p);
  Canvas& c = p.canvas();
  for (int q = 0; q < 4; q++)
    Brush::at(c, 64, 64, q * kPi / 2, [](Canvas& k) {
      k.fillRect(-44, -52, 88, 11, kCopperDark);
      k.fillRect(-43, -51, 86, 8, kCopper);
      k.fillRect(-43, -50.4, 86, 1.8, kCopperLight);
    });
  for (const int x : {17, 111})
    for (const int y : {17, 111}) rivet(p, x, y, 5);
  p.rect(34, 34, 60, 60, 0x565f6a);
  p.rect(37, 37, 54, 54, 0x707984);
}

void plate(Brush& p, const Painter& wood) {
  wood(p);
  Canvas& c = p.canvas();
  c.setLineWidth(10);
  c.strokeRect(5, 5, S - 10, S - 10, kCopperDark);
  c.setLineWidth(6.4);
  c.strokeRect(4.6, 4.6, S - 9.2, S - 9.2, kCopper);
  c.setLineWidth(1.8);
  c.strokeRect(3, 3, S - 6, S - 6, kCopperLight);
  for (const int x : {20, 108})
    for (const int y : {20, 108}) rivet(p, x, y, 4.4);
}

void jelly(Brush& p) {  // 抹了一層愛玉
  p.base({0xc99a34, 0xdcae48, 0xecc566}, 3, 3, 3, {.grain = 3, .contrast = 1.5});
  Canvas& c = p.canvas();
  for (int i = 0; i < 15; i++) {
    const double x = p.spot(), y = p.spot(), r = p.range(5, 13);
    p.wrap(x, y, r + 2, [&](Canvas& k) {
      k.beginPath();
      k.ellipse(0, 0, r, r * .72);
      k.fill(rgba(255, 224, 140, .5));
      k.beginPath();
      k.ellipse(-r * .3, -r * .28, r * .3, r * .14, -.5);
      k.fill(rgba(255, 252, 232, .85));
    });
  }
  c.setLineWidth(4);
  c.strokeRect(2, 2, S - 4, S - 4, rgba(128, 86, 22, .7));
}

// ───────────────────────── 燈、音磚與鐵門 ─────────────────────────

Painter lamp(bool on) {
  return [on](Brush& p) {
    constexpr int kFrame = 0x4e2a1c;
    p.rect(0, 0, S, S, kFrame);
    Canvas& c = p.canvas();
    for (const int x : {10, 68})
      for (const int y : {10, 68}) {
        using Stops = std::vector<Gradient::Stop>;
        c.beginPath();
        c.roundRect(x, y, 50, 50, 4);
        c.fill(Gradient::circular(64, 64, 6, 64, 64, 80, on ? Stops{{0, 0xfff4c8}, {.45, 0xffcf78}, {1, 0xf08a3c}} : Stops{{0, 0x8a4a36}, {.6, 0x6c3428}, {1, 0x4c241d}}));
        c.setLineWidth(1.8);
        c.strokeRect(x + 3, y + 3, 44, 44, on ? rgba(255, 252, 226, .55) : rgba(214, 150, 124, .25));
        if (on) p.mask().fillRect(x, y, 50, 50, 0x00c000);
      }
    c.setLineWidth(3);
    c.strokeRect(1.5, 1.5, S - 3, S - 3, 0x2e1710);
    disc(c, 64, 64, 11, kCopperDark);
    disc(c, 64, 64, 9, kCopper);
    disc(c, 64, 64, 4.4, on ? 0xff7a40 : 0x5e2119);
    disc(c, 61, 61, 1.8, kCopperLight);
  };
}

void noteTop(Brush& p, const Painter& wood) {  // 音孔與琴弦
  wood(p);
  Canvas& c = p.canvas();
  c.setLineWidth(9);
  c.strokeRect(4.5, 4.5, S - 9, S - 9, 0x5e3a20);
  disc(c, 64, 64, 28, 0x4a2c18);
  disc(c, 64, 64, 24, 0x1b120d);
  ring(c, 64, 64, 31, 2.4, 0xe2b26a);
  for (int i = 0; i < 5; i++) {
    const double y = 40 + i * 12;
    p.line(12, y + 1.6, 116, y + 1.6, 1.4, rgba(30, 16, 8, .55));
    p.line(12, y, 116, y, 1.6, 0xf3e6c4);
  }
  for (const int x : {14, 107}) p.rect(x, 32, 7, 64, 0x7a4a2c);
}

void noteSide(Brush& p, const Painter& wood) {  // 雕著祥雲
  wood(p);
  p.rect(0, 0, S, S, rgba(70, 34, 14, .22));
  Canvas& c = p.canvas();
  c.setLineWidth(9);
  c.strokeRect(4.5, 4.5, S - 9, S - 9, 0x5e3a20);
  c.setLineWidth(5);
  c.setRoundCap(true);
  auto cloud = [&](double dx, double dy, const Color& color) {
    c.beginPath();
    c.moveTo(30 + dx, 82 + dy);
    c.lineTo(98 + dx, 82 + dy);
    c.stroke(color);
    for (const auto& [x, y, r] : {std::array{44., 66., 13.}, {66., 56., 17.}, {87., 67., 12.}}) {
      c.beginPath();
      c.arc(x + dx, y + dy, r, kPi * .8, kTau + .6);
      c.stroke(color);
      c.beginPath();
      c.arc(x + dx, y + dy, r * .45, kPi, kTau + 1.6);
      c.stroke(color);
    }
  };
  cloud(1.6, 2, 0x4a2a16);
  cloud(0, 0, 0xe0ae68);
}

Painter ironDoor(bool upper) {
  return [upper](Brush& p) {
    p.base({0x8b8784, 0x989490, 0xa6a29e, 0xb3aeaa}, 3, 9, 3, {.grain = 5});
    p.dashes(24, {0x7a7673, 0xcac5c0}, 24, 1.4, 1.57, .1, .45);
    Canvas& c = p.canvas();
    c.setLineWidth(10);
    c.strokeRect(5, upper ? 5 : -10, S - 10, S + 5, 0x5d5a58);
    c.setLineWidth(2);
    c.strokeRect(11, upper ? 11 : -10, S - 22, S - 1, rgba(236, 232, 226, .6));
    if (upper) {  // 有柵欄的小窗
      p.rect(34, 30, 60, 46, 0x3e3c3c);
      p.rect(37, 33, 54, 40, 0x181a1f);
      for (int i = 0; i < 4; i++) p.rect(44 + i * 12, 32, 4.6, 42, 0x8f8b88);
      p.rect(36, 51, 56, 4.6, 0xa6a29e);
    } else {  // 門環
      disc(c, 96, 26, 8, 0x4f4c4b);
      disc(c, 96, 25, 6, kCopper);
      ring(c, 96, 37, 10, 3.6, kCopperDark);
      ring(c, 96, 36, 10, 2, kCopperLight);
      p.rect(24, 62, 80, 8, 0x5d5a58);
      p.rect(24, 63, 80, 2, 0xcac5c0);
    }
    for (const int x : {20, 108})
      for (const int y : {upper ? 20 : 12, 62, 108}) {
        disc(c, x + .8, y + 1, 3.6, 0x4f4c4b);
        disc(c, x, y, 2.8, 0xd8d3ce);
      }
  };
}

}  // namespace

void addSignalPainters(PainterBook& book) {
  const Painter wood = book.at("camphor_planks");
  book["cinnabar_wire"] = grains;
  book["cinnabar_block"] = cinnabarBlock;
  book["signal_glow"] = glowing;
  book["signal_dim"] = dim;
  book["observer_front"] = observerFront;
  book["observer_side"] = grooved;
  book["observer_back"] = observerBack(false);
  book["observer_back_on"] = observerBack(true);
  book["dispenser_front"] = dispenserFront;
  book["dispenser_side"] = grooved;
  book["piston_body"] = pistonBody;
  book["piston_plate"] = [wood](Brush& p) { plate(p, wood); };
  book["piston_sticky"] = jelly;
  book["signal_lamp"] = lamp(false);
  book["signal_lamp_on"] = lamp(true);
  book["note_top"] = [wood](Brush& p) { noteTop(p, wood); };
  book["note_side"] = [wood](Brush& p) { noteSide(p, wood); };
  book["iron_door_lo"] = ironDoor(false);
  book["iron_door_hi"] = ironDoor(true);
}

}  // namespace fy
