// 方嶼 — 樹木、花草與水中生物的貼圖
#include "render/textures/Brush.h"

namespace fy {

namespace {

constexpr int S = Brush::S;
constexpr double kUp = -kPi / 2;
Color rgba(int r, int g, int b, double a) { return Color::bytes(r, g, b, a); }

// 依筆畫順序由深到淺選色，越後面畫的越亮，葉叢才有立體感
const Color& ramp(const Palette& p, double position, int lowest = 0) { return p[std::clamp(floorInt(position), lowest, static_cast<int>(p.size()) - 1)]; }

// 在圓形範圍內隨機散布
void scatter(Brush& p, int count, double cx, double cy, double radius, double squash, const std::function<void(Canvas&)>& draw) {
  for (int i = 0; i < count; i++) {
    const double a = p.angle(), d = std::sqrt(p.next()) * radius;
    Brush::at(p.canvas(), cx + std::cos(a) * d, cy + std::sin(a) * d * squash, 0, draw);
  }
}

// ───────────────────────── 樹幹 ─────────────────────────

Painter rings(Color light, Color mid, Color dark, Color bark) {
  return [=](Brush& p) {
    Canvas& c = p.canvas();
    p.rect(0, 0, S, S, bark);
    c.save();
    c.beginPath();
    c.roundRect(8, 8, S - 16, S - 16, 30);
    c.clip();
    p.rect(0, 0, S, S, mid);
    c.setLineWidth(1.5);
    for (double r = 62; r > 3; r -= 5.4) {
      c.beginPath();
      for (double a = 0; a <= 6.3; a += .22) {
        const double k = r + std::sin(a * 3 + r) * 1.3 + std::sin(a * 5) * .9;
        c.lineTo(64 + std::cos(a) * k * 1.02, 64 + std::sin(a) * k);
      }
      c.closePath();
      c.fill(static_cast<int>(r / 5.4) & 1 ? light : mid);
      c.stroke(dark.withAlpha(.5));
    }
    c.beginPath();
    c.circle(64, 64, 3);
    c.fill(dark);
    for (int i = 0; i < 5; i++) {
      const double a = p.angle(), r = p.range(26, 50);
      p.line(64 + std::cos(a) * 8, 64 + std::sin(a) * 8, 64 + std::cos(a) * r, 64 + std::sin(a) * r, 1.6, dark);
    }
    c.restore();
  };
}

void cypressBark(Brush& p) {
  p.base({0x5d2f22, 0x74402d, 0x8a5039, 0x9d6248}, 14, 2, 3, {.grain = 6, .contrast = 2});
  p.dashes(42, {0x4a231a, 0x532a1f}, 58, 2.6, 1.571, .08, .85);
  p.dashes(36, {0xb67857, 0xc48766}, 40, 1.8, 1.571, .08, .75);
}

void camphorBark(Brush& p) {
  p.base({0x57483a, 0x685746, 0x796753, 0x8a7761}, 9, 3, 3, {.grain = 7, .contrast = 1.8});
  for (int i = 0; i < 26; i++) {
    const double x = p.spot(), y = p.spot(), a = p.range(4, 8), b = p.range(-4, 1);
    p.wrap(x, y, 30, [&](Canvas& c) {
      c.setLineWidth(3);
      c.setRoundCap(true);
      c.beginPath();
      c.moveTo(0, -20);
      c.lineTo(a, -4);
      c.lineTo(b, 10);
      c.lineTo(5, 24);
      c.stroke(0x40342a);
    });
  }
  p.dashes(34, {0xa08c74, 0x94806a}, 18, 2, 1.571, .4, .7);
}

void cherryBark(Brush& p) {
  p.base({0x5a3236, 0x6b3e42, 0x7c4b4e, 0x8b595b}, 3, 6, 3);
  p.dashes(26, {0xb08a80, 0xc29c8f}, 20, 3, 0, .06, .75);
  p.dashes(26, {0x45242a}, 26, 2, 0, .08, .8);
}

void palmBark(Brush& p) {
  p.base({0x8f7a59, 0xa08a67, 0xb09b76, 0xbfab86}, 6, 4, 3, {.grain = 6});
  Canvas& c = p.canvas();
  for (int i = 0; i < 6; i++) {
    const double y = i * S / 6.0 + 6;
    auto ring = [&](double offset, double width, const Color& color) {
      c.setLineWidth(width);
      c.beginPath();
      for (int x = 0; x <= S; x += 8) c.lineTo(x, y + offset + std::sin(x / double(S) * kTau * 2) * 2.6);
      c.stroke(color);
    };
    ring(0, 3.4, rgba(88, 70, 46, .8));
    ring(3.4, 2, rgba(224, 206, 166, .65));
  }
}

// ───────────────────────── 樹葉 ─────────────────────────

struct LeafStyle {
  Palette colors;
  double radius;
  int count;
  std::function<void(Brush&, Canvas&, const Color&)> draw;
};

LeafStyle cypressLeaf() {
  return {{0x173c30, 0x1f4d3a, 0x2a6147, 0x397655, 0x4f8c64, 0x6da278}, 13, 190, [](Brush&, Canvas& c, const Color& color) {
            c.setRoundCap(true);
            c.setLineWidth(3);
            c.beginPath();
            c.moveTo(-11, 0);
            c.lineTo(11, 0);
            c.stroke(color);
            c.setLineWidth(2.6);
            c.beginPath();
            for (double k = -8; k < 10; k += 4.5) {
              const double l = 6.5 - std::abs(k) * .3;
              c.moveTo(k + 4, -l);
              c.lineTo(k, 0);
              c.lineTo(k + 4, l);
            }
            c.stroke(color);
          }};
}
LeafStyle camphorLeaf() {
  return {{0x7a8a66, 0x93a47c, 0xacbd92, 0xc3d3a7, 0xd8e6ba, 0xeaf5cd}, 13, 190, [](Brush&, Canvas& c, const Color& color) { Brush::leaf(c, 21, 8, color, rgba(70, 88, 52, .45)); }};
}
LeafStyle cherryLeaf() {
  return {{0xb9587f, 0xd0769a, 0xe294b1, 0xf0b0c6, 0xf9cbd9, 0xffe3ea}, 11, 210, [](Brush& p, Canvas& c, const Color& color) { Brush::flower(c, 5, 9.5, 4.1, color, p.next() < .6 ? 0xb8406c : 0xf4d06f); }};
}
LeafStyle palmLeaf() {
  return {{0x3f6a2c, 0x4f7f35, 0x639540, 0x7aaa4d, 0x94bd60, 0xb2cf7c}, 22, 130, [](Brush&, Canvas& c, const Color& color) { Brush::leaf(c, 40, 5, color, rgba(48, 78, 30, .4)); }};
}

// 整面可拼接的葉叢
Painter foliage(LeafStyle style) {
  return [style = std::move(style)](Brush& p) {
    p.cutout = true;
    for (int i = 0; i < style.count; i++) {
      const double t = static_cast<double>(i) / style.count;
      const Color& color = ramp(style.colors, t * 5 + p.range(-.6, 1));
      const double a = p.angle(), x = p.spot(), y = p.spot();
      const Random before = p.random;  // 同一片葉子在貼圖兩側要長得一樣
      p.wrap(x, y, style.radius, [&](Canvas& c) {
        p.random = before;
        c.rotate(a);
        style.draw(p, c, color);
      });
    }
  };
}

// 突出樹冠外的一簇葉子
Painter fluff(LeafStyle style, bool radiating) {
  return [style = std::move(style), radiating](Brush& p) {
    p.cutout = true;
    const double count = style.count * .62;
    for (int i = 0; i < count; i++) {
      const Color& color = ramp(style.colors, i / count * 5 + p.range(-.4, 1), 1);
      const double a = p.angle(), d = std::sqrt(p.next()) * (52 - style.radius * .4), b = p.angle();
      Brush::at(p.canvas(), 64 + std::cos(b) * d, 64 + std::sin(b) * d, radiating ? b : a, [&](Canvas& c) { style.draw(p, c, color); });
    }
  };
}

// ───────────────────────── 草 ─────────────────────────

const Palette kGreens = {0x3f6f35, 0x52883f, 0x6ba04c, 0x88b65e};

void grassBlades(Brush& p, int count, double low, double high, const Palette& colors, double width = 3.4, double spread = 34) {
  p.cutout = true;
  for (int i = 0; i < count; i++) {
    const double x = 64 + p.range(-spread, spread) * .75, h = p.range(low, high), dx = (x - 64) * .5 + p.range(-14, 14);
    p.blade(x, S + 2, x + dx, S - h, width * p.range(.75, 1.2), ramp(colors, static_cast<double>(i) / count * colors.size()), dx * -.25);
  }
}

void fern(Brush& p) {
  p.cutout = true;
  for (int i = 0; i < 7; i++) {
    const double a = kUp + (i - 3) * .36 + p.range(-.08, .08), length = p.range(74, 100);
    const Color color = p.pick({0x9db183, 0xb6c99a, 0xcfe0b2});
    double x = 64, y = S;
    for (int k = 0; k < 16; k++) {
      const double t = k / 16.0, b = a + (i - 3) * .05 * k * .5, nx = x + std::cos(b) * length / 16, ny = y + std::sin(b) * length / 16;
      p.line(x, y, nx, ny, 2.2, 0x8a9a6c);
      const double w = 15 * std::sin((t * .86 + .14) * kPi);
      for (const int side : {-1, 1}) p.blade(nx, ny, nx + std::cos(b + side * 1.15) * w, ny + std::sin(b + side * 1.15) * w, 2.5, color);
      x = nx;
      y = ny;
    }
  }
}

void silverGrass(Brush& p) {
  grassBlades(p, 20, 40, 92, {0x8c8a45, 0xa5a055, 0xbdb56a, 0xd2ca83}, 2.8, 30);
  Canvas& c = p.canvas();
  for (int i = 0; i < 6; i++) {
    const double x = 64 + (i - 2.5) * 9, tx = x + (i - 2.5) * 7 + p.range(-3, 3), ty = p.range(26, 48);
    c.setLineWidth(2);
    c.beginPath();
    c.moveTo(x, S);
    c.quadTo(x, 80, tx, ty);
    c.stroke(0xb5a86a);
    for (int k = 0; k < 22; k++) {
      const double t = k / 22.0, a = kUp + p.range(-.7, .7) + (tx - 64) * .008, px = tx - (tx - x) * t * .3, py = ty + t * 24;
      p.blade(px, py, px + std::cos(a) * 15, py + std::sin(a) * 15, 1.5, p.pick({0xf2e7d6, 0xe6d5c2, 0xd6bfae, 0xfbf4e8}));
    }
  }
}

// ───────────────────────── 花 ─────────────────────────

void stemLeaves(Brush& p, int count, double height) {
  p.cutout = true;
  for (int i = 0; i < count; i++) {
    const int side = i & 1 ? 1 : -1;
    const double reach = p.range(18, 40), h = p.range(height * .5, height);
    p.blade(64, S, 64 + side * reach, S - h, 4.4, p.pick(kGreens), side * 6);
  }
}

struct Bloom {
  double x, y, angle;
};

void lily(Brush& p) {
  stemLeaves(p, 8, 62);
  for (const Bloom& b : {Bloom{46, 34, -.5}, Bloom{82, 26, .5}, Bloom{66, 52, .1}}) {
    p.line(64, S, b.x, b.y + 14, 3, 0x5f8f45);
    Brush::at(p.canvas(), b.x, b.y, b.angle, [&](Canvas& c) {
      for (int k = 0; k < 5; k++) {
        c.save();
        c.rotate((k - 2) * .5 + kUp);
        c.translate(13, 0);
        Brush::leaf(c, 32, 9, k & 1 ? 0xfdfcf6 : 0xebe9df, rgba(170, 180, 140, .6));
        c.restore();
      }
      c.setLineWidth(2);
      for (int k = -1; k < 2; k++) {
        c.beginPath();
        c.moveTo(0, 2);
        c.lineTo(k * 5, -17);
        c.stroke(0xe2a93a);
      }
    });
  }
}

void daylily(Brush& p) {
  stemLeaves(p, 12, 66);
  for (const Bloom& b : {Bloom{38, 32, -.4}, Bloom{70, 20, 0}, Bloom{92, 40, .5}}) {
    p.line(64, S, b.x, b.y, 3, 0x6c9447);
    Brush::at(p.canvas(), b.x, b.y, b.angle, [&](Canvas& c) {
      Brush::flower(c, 6, 17, 5.4, 0xf08a24);
      c.rotate(.5);
      Brush::flower(c, 6, 11, 3.4, 0xffc04d, 0xc4501c);
    });
  }
}

void shrub(Brush& p, const Palette& leaves) {
  p.cutout = true;
  scatter(p, 46, 64, 82, 40, .86, [&](Canvas& c) {
    c.rotate(p.angle());
    Brush::leaf(c, 24, 8, p.pick(leaves), rgba(30, 50, 26, .4));
  });
  p.rect(60, 104, 7, 24, 0x6b5138);
}

void azalea(Brush& p) {
  shrub(p, {0x2f5a33, 0x3f6f3c, 0x548648});
  for (int i = 0; i < 13; i++) {
    const double a = i * 2.4, d = 8 + i * 2.7;
    Brush::at(p.canvas(), 64 + std::cos(a) * d, 72 + std::sin(a) * d * .8, p.angle(), [&](Canvas& c) { Brush::flower(c, 5, 12, 5.2, p.pick({0xe0478d, 0xee6aa6, 0xc93a7c, 0xf79ac2}), 0x8f1f55); });
  }
}

void hydrangea(Brush& p) {
  shrub(p, {0x2f6238, 0x417844, 0x5a9152});
  struct Head {
    double x, y, r;
    Palette colors;
  };
  const Head heads[] = {{42, 58, 20, {0x6d8fe0, 0x8fadf0, 0x5674c9}}, {84, 50, 22, {0x8a7fdc, 0xaaa0ef, 0x6f63c4}}, {64, 86, 19, {0x79a6ea, 0xa5c8f7, 0x5d86d2}}};
  for (const Head& h : heads) {
    p.canvas().beginPath();
    p.canvas().circle(h.x, h.y, h.r * .9);
    p.canvas().fill(h.colors[2]);
    for (int i = 0; i < 26; i++) {
      const double a = i * 2.4, d = std::sqrt(i / 26.0) * h.r;
      Brush::at(p.canvas(), h.x + std::cos(a) * d, h.y + std::sin(a) * d, i, [&](Canvas& c) { Brush::flower(c, 4, 6.4, 3, p.pick(h.colors), 0xf2f0ff); });
    }
  }
}

struct Cap {
  double x, height, radius;
};

Painter mushrooms(Color cap, Color shine, Color spots, Color stem, std::vector<Cap> list) {
  return [=](Brush& p) {
    p.cutout = true;
    Canvas& c = p.canvas();
    for (const auto& [x, h, r] : list) {
      c.beginPath();
      c.moveTo(x - r * .22, S);
      c.quadTo(x - r * .1, S - h * .5, x - r * .16, S - h);
      c.lineTo(x + r * .16, S - h);
      c.quadTo(x + r * .14, S - h * .5, x + r * .24, S);
      c.fill(stem);
      c.beginPath();
      c.ellipse(x, S - h, r, r * .8, 0, kPi, kTau);
      c.quadTo(x, S - h + r * .34, x - r, S - h);
      c.fill(cap);
      c.beginPath();
      c.ellipse(x - r * .14, S - h - r * .2, r * .66, r * .46, -.2, kPi, kTau);
      c.fill(shine);
      for (int i = 0; i < 4; i++) {
        c.beginPath();
        c.circle(x + (i - 1.5) * r * .4, S - h - r * (.34 + (i % 2) * .2), r * .1);
        c.fill(spots);
      }
    }
  };
}

void crystal(Brush& p) {
  p.cutout = true;
  Canvas& c = p.canvas();
  struct Spike {
    double x, width, height, lean;
  };
  for (const auto& [x, w, h, lean] : {Spike{40, 15, 62, -20}, Spike{88, 16, 70, 22}, Spike{64, 20, 108, 2}, Spike{26, 10, 34, -16}, Spike{106, 11, 40, 18}}) {
    const double tx = x + lean, ty = S - h;
    c.polygon({{x - w, S}, {tx - w * .8, ty + w}, {tx, ty}, {tx + w * .8, ty + w}, {x + w, S}});
    c.fill(Gradient::linear(0, S, 0, ty, {{0, 0xf0637a}, {.5, 0xff9f68}, {1, 0xffe9b0}}));
    Brush::polygon(c, {{x - w, S}, {tx - w * .8, ty + w}, {tx, ty}, {tx - w * .1, ty + w * 1.3}, {x - w * .1, S}}, rgba(255, 246, 214, .5));
    Brush::polygon(c, {{x + w * .5, S}, {tx + w * .4, ty + w * 1.2}, {tx + w * .8, ty + w}, {x + w, S}}, rgba(190, 52, 92, .35));
  }
}

// 番薯的心形葉
void heartLeaf(Canvas& c, const Color& color) {
  c.beginPath();
  c.moveTo(0, 12);
  c.cubicTo(-18, 0, -10, -14, 0, -6);
  c.cubicTo(10, -14, 18, 0, 0, 12);
  c.fill(color);
}

void wildYam(Brush& p) {
  p.cutout = true;
  scatter(p, 22, 64, 94, 44, .55, [&](Canvas& c) {
    c.rotate(p.range(-.8, .8));
    heartLeaf(c, p.pick({0x4c7a3e, 0x639350, 0x7eab62}));
    c.setLineWidth(1.4);
    c.beginPath();
    c.moveTo(0, 11);
    c.lineTo(0, -4);
    c.stroke(rgba(120, 48, 84, .6));
  });
  for (const auto& [x, y] : {std::pair{44, 74}, std::pair{82, 68}}) Brush::at(p.canvas(), x, y, 0, [](Canvas& c) { Brush::flower(c, 5, 12, 6.4, 0xd9a4d8, 0x8d3f8a); });
}

Painter sapling(Palette colors, Color trunk) {
  return [=](Brush& p) {
    p.cutout = true;
    p.line(64, S, 64, 46, 5, trunk);
    scatter(p, 34, 64, 50, 34, 1, [&](Canvas& c) {
      c.rotate(p.angle());
      Brush::leaf(c, 20, 8, p.pick(colors), rgba(20, 40, 20, .35));
    });
  };
}

void cypressSapling(Brush& p) {
  p.cutout = true;
  p.line(64, S, 64, 14, 5, 0x7a4531);
  for (int k = 0; k < 9; k++) {
    const double y = 20 + k * 10, w = 8 + k * 4.2;
    for (const int side : {-1, 1}) p.blade(64, y, 64 + side * w, y + 12, 5, p.pick({0x23533e, 0x357050, 0x4c8a63}));
  }
}

void petals(Brush& p) {
  p.cutout = true;
  for (int i = 0; i < 74; i++) {
    const Color color = p.pick({0xf7c3d3, 0xffdfe8, 0xec9db8, 0xfdd0dd});
    const double a = p.angle(), x = p.spot(), y = p.spot();
    p.wrap(x, y, 8, [&](Canvas& c) {
      c.rotate(a);
      Brush::leaf(c, 11, 4.6, color);
    });
  }
}

void teaLeaves(Brush& p) {
  p.cutout = true;
  p.rect(0, 0, S, S, 0x23482a);
  for (int i = 0; i < 190; i++) {
    const Color color = ramp({0x2c5a31, 0x39703a, 0x4a8545, 0x639c51, 0x8dbb62}, i / 190.0 * 5 + p.range(-.4, .4));
    const double a = p.angle(), x = p.spot(), y = p.spot();
    p.wrap(x, y, 11, [&](Canvas& c) {
      c.rotate(a);
      Brush::leaf(c, 17, 6.4, color, rgba(20, 44, 22, .4));
    });
  }
}

void teaSprig(Brush& p) {
  p.cutout = true;
  for (int i = 0; i < 26; i++) {
    const double x = p.range(12, 116), y = p.range(16, 40);
    for (const int side : {-1, 0, 1}) p.blade(x, y + 12, x + side * 8, y - (side ? 2 : 10), 3.2, p.pick({0xa8cf6a, 0x8fbd58, 0xc5e286}));
  }
}

// ───────────────────────── 作物（四個生長階段） ─────────────────────────

Painter yam(int stage) {
  return [stage](Brush& p) {
    p.cutout = true;
    Canvas& c = p.canvas();
    const double height = 22 + stage * 14, size = .7 + stage * .18;
    for (int k = 0; k < 5 + stage * 7; k++) {
      const double x = p.range(14, 114), y = S - p.range(4, height), a = p.range(-.7, .7);
      p.line(x, S, x, y, 2, 0x8a5a78);
      const Color color = p.pick({0x4f7f3e, 0x679850, 0x86b265});
      Brush::at(c, x, y, a, [&](Canvas& k2) {
        k2.scale(size, size);
        heartLeaf(k2, color);
      });
    }
    if (stage < 3) return;
    for (const int x : {34, 66, 98}) {  // 成熟時番薯會露出土面
      c.beginPath();
      c.ellipse(x, 120, 12, 9, .2);
      c.fill(0xb4506a);
      c.beginPath();
      c.ellipse(x - 3, 117, 6, 3, .2);
      c.fill(0xcf7286);
    }
  };
}

Painter rice(int stage) {
  return [stage](Brush& p) {
    p.cutout = true;
    const bool ripe = stage == 3;
    const Palette colors = ripe ? Palette{0xb99a3a, 0xd2b34d, 0xe6cc6a} : Palette{0x5c9440, 0x78ac4f, 0x9ac566};
    for (int k = 0; k < 14 + stage * 5; k++) {
      const double x = p.range(8, 120), h = (26 + stage * 25) * p.range(.75, 1.1), lean = p.range(-10, 10);
      p.blade(x, S + 2, x + lean, S - h, 2.8, p.pick(colors));
    }
    if (stage < 2) return;
    Canvas& c = p.canvas();
    for (int k = 0; k < 8; k++) {  // 稻穗
      const double x = 14 + k * 14, y = S - 62 - stage * 10 + p.range(-6, 6);
      c.setLineWidth(2);
      c.beginPath();
      c.moveTo(x, S);
      c.quadTo(x, y, x + 12, y + 8);
      c.stroke(ripe ? 0xd9bd5a : 0xa6c86e);
      for (int q = 0; q < 6; q++) {
        c.beginPath();
        c.ellipse(x + 4 + q * 1.9, y + 2 + q * 3.2, 2.4, 3.8, .5);
        c.fill(ripe ? p.pick({0xf1d878, 0xe3bf50}) : Color(0xc3dc8a));
      }
    }
  };
}

// ───────────────────────── 竹子與水中植物 ─────────────────────────

void bambooStalk(Brush& p) {
  p.canvas().fillRect(0, 0, S, S, Gradient::linear(0, 0, S, 0, {{0, 0x5f8b35}, {.35, 0xa8c75f}, {.55, 0xbcd674}, {1, 0x557e30}}));
  p.dashes(40, {rgba(80, 116, 44, .5), rgba(222, 238, 160, .45)}, 40, 1.6, 1.571, .04, .8);
  for (const int y : {10, 74}) {
    p.rect(0, y, S, 5, 0x47692a);
    p.rect(0, y + 5, S, 4, 0xdbe6a4);
    p.rect(0, y - 3, S, 3, rgba(240, 244, 214, .55));
  }
}

void bambooLeaf(Brush& p) {
  p.cutout = true;
  for (int i = 0; i < 40; i++) {
    const double a = p.range(-.4, 3.5), x = 64 + p.range(-34, 34), y = 60 + p.range(-46, 40), dx = std::cos(a) * p.range(20, 36), dy = std::abs(std::sin(a)) * p.range(10, 30);
    p.blade(x, y, x + dx, y + dy, 3.6, p.pick({0x5c9140, 0x78ac4e, 0x97c462, 0x4a7a35}));
  }
}

void seagrass(Brush& p) {
  p.cutout = true;
  Canvas& c = p.canvas();
  c.setRoundCap(true);
  for (int i = 0; i < 13; i++) {
    const double x = 20 + i * 7.4, h = p.range(56, 120);
    const Color color = p.pick({0x2f7f5c, 0x46996d, 0x6ab582});
    c.setLineWidth(p.range(4, 7));
    c.beginPath();
    c.moveTo(x, S);
    c.cubicTo(x + 9, S - h * .4, x - 11, S - h * .7, x + 5, S - h);
    c.stroke(color);
  }
}

void coralBranch(Brush& p, const Palette& colors, double x, double y, double a, double length, double width, int depth) {
  const double nx = x + std::cos(a) * length, ny = y + std::sin(a) * length;
  p.line(x, y, nx, ny, width, colors[depth % 3]);
  p.line(x - 1, y, nx - 1, ny, width * .3, colors[3]);
  if (depth == 4) {
    p.canvas().beginPath();
    p.canvas().circle(nx, ny, width * .7);
    p.canvas().fill(colors[3]);
    return;
  }
  for (const int side : {-1, 1}) {
    const double turn = p.range(.25, .6), shrink = p.range(.7, .9);
    coralBranch(p, colors, nx, ny, a + side * turn, length * shrink, width * .76, depth + 1);
  }
}

Painter coral(Palette colors) {
  return [=](Brush& p) {
    p.cutout = true;
    coralBranch(p, colors, 64, S, kUp, 30, 12, 0);
    coralBranch(p, colors, 44, S, -1.9, 20, 8, 1);
    coralBranch(p, colors, 86, S, -1.2, 20, 8, 1);
  };
}

}  // namespace

void addPlantPainters(PainterBook& book) {
  book["cypress_rings"] = rings(0xe3b98d, 0xd4a274, 0xa66c48, 0x6b3a28);
  book["camphor_rings"] = rings(0xe6cf9f, 0xd8bb86, 0xa98455, 0x6e5a43);
  book["cherry_rings"] = rings(0xeec0a6, 0xdfa68b, 0xa9624f, 0x6a3d40);
  book["palm_rings"] = rings(0xe8d8ae, 0xdcc794, 0xb1935e, 0x8d7552);
  book["cypress_bark"] = cypressBark;
  book["camphor_bark"] = camphorBark;
  book["cherry_bark"] = cherryBark;
  book["palm_bark"] = palmBark;

  const std::pair<std::string, LeafStyle> leaves[] = {{"cypress", cypressLeaf()}, {"camphor", camphorLeaf()}, {"cherry", cherryLeaf()}, {"palm", palmLeaf()}};
  for (const auto& [name, style] : leaves) {
    book[name + "_leaves"] = foliage(style);
    book[name + "_fluff"] = fluff(style, name == "palm");
  }

  book["tallgrass"] = [](Brush& p) { grassBlades(p, 24, 46, 108, {0x8d9b74, 0xa8b68b, 0xc1cfa1, 0xdce8bb, 0xeef7d1}); };
  book["tuft"] = [](Brush& p) { grassBlades(p, 20, 40, 118, {0x93a17a, 0xabb98e, 0xc5d2a5, 0xdfeabf, 0xeff8d4}, 4.4, 50); };
  book["fern"] = fern;
  book["silvergrass"] = silverGrass;
  book["lily"] = lily;
  book["daylily"] = daylily;
  book["azalea"] = azalea;
  book["hydrangea"] = hydrangea;
  book["mushroom"] = mushrooms(0xa8653c, 0xc98a58, 0xf1dfc2, 0xe6d6bb, {{44, 44, 22}, {82, 62, 28}, {104, 30, 15}});
  book["glowcap"] = mushrooms(0x1fae9b, 0x6ff0cf, 0xe6fff5, 0xbff5e4, {{36, 40, 18}, {66, 74, 25}, {94, 50, 20}, {112, 26, 11}});
  book["crystal"] = crystal;
  book["wild_yam"] = wildYam;
  book["cypress_sapling"] = cypressSapling;
  book["camphor_sapling"] = sapling({0x4b7a34, 0x639447, 0x82b05c}, 0x75614a);
  book["cherry_sapling"] = sapling({0xe794b2, 0xf4b7ca, 0xfdd9e3, 0xcf6f95}, 0x6b3e42);
  book["petals"] = petals;
  book["tea_leaves"] = teaLeaves;
  book["tea_sprig"] = teaSprig;
  for (int i = 0; i < 4; i++) {
    book["yam_" + std::to_string(i)] = yam(i);
    book["rice_" + std::to_string(i)] = rice(i);
  }
  book["bamboo_stalk"] = bambooStalk;
  book["bamboo_leaf"] = bambooLeaf;
  book["seagrass"] = seagrass;
  book["coral_red"] = coral({0xc2334a, 0xd9485a, 0xe8646f, 0xffa9a6});
  book["coral_gold"] = coral({0xd4862a, 0xe9a03c, 0xf6ba58, 0xffe2a0});
  book["coral_blue"] = coral({0x2f62c8, 0x477fe0, 0x69a2f2, 0xb9e0ff});
}

}  // namespace fy
