// 方嶼 — 建材、花磚與設施的貼圖
#include "render/textures/Brush.h"

namespace fy {

namespace {

constexpr int S = Brush::S;
Color rgba(int r, int g, int b, double a) { return Color::bytes(r, g, b, a); }

// ───────────────────────── 木料與磚 ─────────────────────────

Painter planks(Palette colors, Color dark, Color light) {
  return [=](Brush& p) {
    p.base(colors, 2, 10, 3, {.contrast = 1.6});
    Canvas& c = p.canvas();
    constexpr int kSeams[] = {18, 78, 44, 104};
    for (int i = 0; i < 4; i++) {
      const int y = i * 32, seam = kSeams[i];
      for (int k = 0; k < 7; k++) {
        const double yy = y + p.range(6, 28), a = p.range(-3, 3), b = p.range(-3, 3);
        const Color& color = p.next() < .5 ? dark : light;
        c.setLineWidth(p.range(1, 2));
        c.beginPath();
        c.moveTo(0, yy);
        c.cubicTo(40, yy + a, 88, yy + b, S, yy);
        c.stroke(color.withAlpha(.34));
      }
      p.rect(0, y, S, 3, dark);
      p.rect(0, y + 3, S, 2.4, light);
      p.rect(seam, y, 2.6, 32, dark);
      p.rect(seam + 2.6, y + 4, 1.8, 28, light);
      for (const int nx : {seam - 7, seam + 9})
        for (const int ny : {9, 25}) {
          c.beginPath();
          c.circle(nx, y + ny, 1.9);
          c.fill(dark);
        }
    }
  };
}

const Painter kCypressPlanks = planks({0xbb7f55, 0xc98e62, 0xd59c70}, 0x7d482f, 0xecbb90);
const Painter kCamphorPlanks = planks({0xb8955d, 0xc7a56c, 0xd4b47d}, 0x7a5c36, 0xedd6a2);

void bambooWeave(Brush& p) {
  p.rect(0, 0, S, S, 0x6d5a30);
  constexpr int kStrips = 8, w = S / kStrips;
  for (int j = 0; j < kStrips; j++)
    for (int i = 0; i < kStrips; i++) {
      const int x = i * w, y = j * w;
      const Color color = p.pick({0xc9b368, 0xd6c27a, 0xbba558});
      if ((i + j) >> 1 & 1) {
        p.rect(x - 1, y + 1.5, w + 2, w - 3, color);
        p.rect(x - 1, y + 2, w + 2, 2.4, 0xece0a4);
        p.rect(x - 1, y + w - 4, w + 2, 2, 0x96803f);
      } else {
        p.rect(x + 1.5, y - 1, w - 3, w + 2, color);
        p.rect(x + 2, y - 1, 2.4, w + 2, 0xece0a4);
        p.rect(x + w - 4, y - 1, 2, w + 2, 0x96803f);
      }
    }
}

struct BrickStyle {
  Palette colors;
  Color mortar, light, dark;
  int rows, perRow;
  double radius = 3;
};

Painter bricks(BrickStyle style) {
  return [style = std::move(style)](Brush& p) {
    p.rect(0, 0, S, S, style.mortar);
    Canvas& c = p.canvas();
    const double h = static_cast<double>(S) / style.rows, w = static_cast<double>(S) / style.perRow;
    for (int j = 0; j < style.rows; j++)
      for (int i = -1; i <= style.perRow; i++) {
        const double x = i * w + (j & 1 ? w / 2 : 0), y = j * h;
        const Color& color = style.colors[hash2(floorMod(i, style.perRow), j, static_cast<int>(p.name().size()) * 7) % style.colors.size()];
        c.beginPath();
        c.roundRect(x + 2, y + 2.6, w - 3.4, h - 3.4, style.radius);
        c.fill(style.dark);
        c.beginPath();
        c.roundRect(x + 2, y + 2, w - 4, h - 5, style.radius);
        c.fill(color);
        p.rect(x + 4, y + 3.4, w - 8, 2, style.light.withAlpha(.45));
      }
    p.dashes(60, {style.dark, style.light}, 6, 1.6, 0, 1, .3);
  };
}

const Painter kRedBricks = bricks({{0xa8452f, 0xb85238, 0x9b3d2b, 0xc26045}, 0xcbb79f, 0xe08e70, 0x7a2d20, 8, 4, 1.6});

void slateTiles(Brush& p) {
  p.rect(0, 0, S, S, 0x2f3743);
  const Palette colors = {0x566274, 0x4b5667, 0x616e80, 0x525d6f};
  for (int j = 4; j >= 0; j--)
    for (int i = -1; i < 5; i++) {
      const double x = i * 32 + (j & 1 ? 16 : 0), y = j * 32;
      const Color& color = colors[hash2(floorMod(i, 4), j % 4, 3) % 4];
      Brush::polygon(p.canvas(), {{x, y - 34}, {x + 32, y - 34}, {x + 31, y - 4}, {x + 24, y + 1}, {x + 8, y + 1}, {x + 1, y - 4}}, 0x262d38);
      Brush::polygon(p.canvas(), {{x + 1, y - 35}, {x + 31, y - 35}, {x + 29.6, y - 6}, {x + 23, y - 2}, {x + 9, y - 2}, {x + 2.4, y - 6}}, color);
      p.line(x + 6, y - 30, x + 6, y - 10, 1.6, rgba(154, 168, 186, .5));
      p.line(x + 18, y - 28, x + 24, y - 12, 1.2, rgba(38, 46, 58, .5));
    }
}

void redTiles(Brush& p) {
  p.rect(0, 0, S, S, 0x7c2d1e);
  Canvas& c = p.canvas();
  for (int i = 0; i < 4; i++) c.fillRect(i * 32 + 2, 0, 28, S, Gradient::linear(i * 32, 0, i * 32 + 32, 0, {{0, 0x7f3020}, {.35, 0xd0704a}, {.55, 0xc65f3c}, {1, 0x74291b}}));
  for (int j = 0; j < 4; j++)
    for (int i = 0; i < 4; i++) {
      c.setLineWidth(3);
      c.beginPath();
      c.arc(i * 32 + 16, j * 32 + 4, 15, .15, 3);
      c.stroke(rgba(80, 24, 16, .85));
      c.setLineWidth(1.6);
      c.beginPath();
      c.arc(i * 32 + 16, j * 32 + 7.4, 15, .4, 2.7);
      c.stroke(rgba(244, 176, 140, .45));
    }
}

void glass(Brush& p) {
  p.cutout = true;
  Canvas& c = p.canvas();
  c.setLineWidth(7);
  c.strokeRect(3, 3, S - 6, S - 6, 0xd9efe9);
  c.setLineWidth(2.4);
  c.strokeRect(7.5, 7.5, S - 15, S - 15, 0x8fb9b4);
  p.line(26, 58, 58, 26, 6, 0xf2fffb);
  p.line(30, 74, 48, 56, 4, 0xe3f7f2);
  p.line(86, 100, 100, 86, 4, 0xe3f7f2);
}

// ───────────────────────── 花磚 ─────────────────────────

// 以中心為軸重複四次，花磚才會四面對稱
void fourfold(Brush& p, const std::function<void(Canvas&)>& draw) {
  for (int q = 0; q < 4; q++) Brush::at(p.canvas(), 64, 64, q * kPi / 2, draw);
}

void frame(Brush& p, double width, const Color& color) {
  p.canvas().setLineWidth(width);
  p.canvas().strokeRect(width / 2, width / 2, S - width, S - width, color);
}

void peonyTile(Brush& p) {
  p.rect(0, 0, S, S, 0xf0e4c9);
  fourfold(p, [](Canvas& c) {
    for (const auto& [radius, color] : {std::pair{34., 0x1f6b58}, std::pair{24., 0xe8b83f}, std::pair{13., 0xb52f3a}}) {
      c.beginPath();
      c.moveTo(-64, -64);
      c.arc(-64, -64, radius, 0, kPi / 2);
      c.fill(color);
    }
    c.rotate(kPi / 4);
    c.translate(0, -44);
    c.rotate(kPi / 2);
    Brush::leaf(c, 34, 13, 0x2b8468, 0x174f42);
  });
  Brush::at(p.canvas(), 64, 64, 0, [](Canvas& c) {
    Brush::flower(c, 8, 37, 12, 0xa92836);
    c.rotate(.39);
    Brush::flower(c, 8, 29, 9, 0xd44a52);
    c.rotate(.39);
    Brush::flower(c, 8, 20, 6.4, 0xf08a86, 0xf2c94c);
  });
  frame(p, 4, 0x1f6b58);
}

void waveTile(Brush& p) {
  p.rect(0, 0, S, S, 0xefe9d8);
  Canvas& c = p.canvas();
  // 青海波：由上往下一排排疊上去
  for (int row = 0; row <= 9; row++)
    for (int i = -1; i <= 4; i++) {
      const double x = i * 32 + (row & 1 ? 16 : 0), y = row * 16;
      for (const auto& [radius, color] : {std::pair{17., 0xf3eee0}, std::pair{15.4, 0x1d4f8c}, std::pair{11.6, 0xf3eee0}, std::pair{9.4, 0x2f7ab8}, std::pair{5.8, 0xf3eee0}, std::pair{3.8, 0x1d4f8c}}) {
        c.beginPath();
        c.arc(x, y, radius, kPi, kTau);
        c.closePath();
        c.fill(color);
      }
    }
  frame(p, 3, 0x1d4f8c);
}

void starTile(Brush& p) {
  p.rect(0, 0, S, S, 0x23636b);
  fourfold(p, [](Canvas& c) {
    Brush::polygon(c, {{0, 0}, {-15, -26}, {0, -60}, {15, -26}}, 0xe6b34a);
    Brush::polygon(c, {{0, 0}, {0, -60}, {15, -26}}, 0xc98d2b);
    Brush::polygon(c, {{-64, -64}, {-36, -64}, {-64, -36}}, 0xb8432f);
    c.rotate(kPi / 4);
    Brush::polygon(c, {{0, 0}, {-12, -24}, {0, -50}, {12, -24}}, 0xf0e4c9);
    Brush::polygon(c, {{0, 0}, {0, -50}, {12, -24}}, 0xd8c8a4);
  });
  p.canvas().beginPath();
  p.canvas().circle(64, 64, 11);
  p.canvas().fill(0xb8432f);
  frame(p, 3, 0xf0e4c9);
}

void leafTile(Brush& p) {
  p.rect(0, 0, S, S, 0xf2ead2);
  fourfold(p, [](Canvas& c) {
    c.beginPath();
    c.circle(0, -52, 8);
    c.fill(0xe2a33b);
    c.rotate(kPi / 4);
    c.translate(0, -42);
    c.rotate(kPi / 2);
    Brush::leaf(c, 76, 26, 0x3f8f4f, 0x1f5a35);
    c.setLineWidth(2);
    for (int k = -3; k < 4; k++) {
      const double x = k * 9, reach = 9 - std::abs(k) * 2;
      c.beginPath();
      c.moveTo(x + 7, -reach);
      c.lineTo(x, 0);
      c.lineTo(x + 7, reach);
      c.stroke(0xcfe39a);
    }
  });
  p.canvas().beginPath();
  p.canvas().circle(64, 64, 9);
  p.canvas().fill(0xc4472f);
  frame(p, 3.4, 0x1f5a35);
}

// ───────────────────────── 布與金屬 ─────────────────────────

void cloth(Brush& p, const Palette& colors) {
  p.base(colors, 4, 4, 2, {.grain = 3, .contrast = 1.2});
  for (int i = 0; i < S; i += 4) {
    p.rect(i, 0, 1.4, S, rgba(0, 0, 0, .07));
    p.rect(0, i, S, 1.4, rgba(255, 255, 255, .08));
  }
}

void indigoCloth(Brush& p) {  // 藍染花紋
  cloth(p, {0x1f3d78, 0x284a8b, 0x31589c});
  struct Motif {
    double x, y, r;
  };
  for (const auto& [x, y, r] : {Motif{32, 32, 22}, Motif{96, 96, 22}, Motif{96, 32, 13}, Motif{32, 96, 13}})
    for (int k = 0; k < 14; k++)
      Brush::at(p.canvas(), x, y, k / 14.0 * kTau, [r = r](Canvas& c) {
        c.beginPath();
        c.ellipse(r * .7, 0, r * .3, 1.7);
        c.fill(rgba(232, 240, 250, .86));
      });
}

void copperBlock(Brush& p) {
  p.base({0xb2633a, 0xc17348, 0xcf8558}, 3, 3, 3, {.grain = 4});
  Canvas& c = p.canvas();
  for (const int x : {0, 64})
    for (const int y : {0, 64}) {
      c.setLineWidth(3);
      c.strokeRect(x + 2, y + 2, 60, 60, 0x74391f);
      c.setLineWidth(2);
      c.beginPath();
      c.moveTo(x + 6, y + 58);
      c.lineTo(x + 6, y + 6);
      c.lineTo(x + 58, y + 6);
      c.stroke(rgba(255, 206, 160, .7));
    }
  p.veins({rgba(96, 176, 150, .5)}, 3, 3, 1.4);
}

void jadeBlock(Brush& p) {
  p.base({0x2f8d69, 0x43a47c, 0x5dba91, 0x7dcfa9}, 2, 3, 3, {.grain = 3});
  p.veins({rgba(214, 248, 230, .6), rgba(26, 96, 70, .5)}, 6, 2.8, .8);
  frame(p, 4, rgba(18, 80, 58, .8));
  p.canvas().setLineWidth(2);
  p.canvas().strokeRect(6, 6, S - 12, S - 12, rgba(222, 252, 236, .55));
}

// ───────────────────────── 設施 ─────────────────────────

void benchTop(Brush& p) {
  kCamphorPlanks(p);
  Canvas& c = p.canvas();
  c.setLineWidth(6);
  c.strokeRect(3, 3, S - 6, S - 6, 0x6a4c2b);
  for (int i = 0; i < 9; i++) p.rect(14 + i * 12, 100, 1.8, i % 4 ? 8 : 14, 0x5b4024);  // 桌邊的刻度
  c.setLineWidth(2);
  c.beginPath();
  c.circle(50, 54, 25);
  c.stroke(rgba(90, 60, 30, .6));
  p.line(25, 54, 75, 54, 1.6, rgba(90, 60, 30, .6));
}

void kilnSide(Brush& p) {
  kRedBricks(p);
  p.rect(0, 0, S, S, rgba(40, 20, 14, .2));
  const auto n = p.noise(4, 4, 3);
  p.eachPixel([&](int x, int y, std::array<double, 3>& rgb) {  // 煙燻痕跡，越上面越黑
    const double v = n(x, y) * .8 + .2 * (1 - y / double(S)), soot = (v - .5) * 1.4;
    if (soot <= 0) return;
    constexpr double kSoot[] = {46, 36, 34};
    for (int k = 0; k < 3; k++) rgb[k] = mix(rgb[k], kSoot[k], soot);
  });
}

Painter kilnFront(bool lit) {
  return [lit](Brush& p) {
    kilnSide(p);
    auto arch = [](Canvas& c) {
      c.beginPath();
      c.moveTo(34, 116);
      c.lineTo(34, 78);
      c.arc(64, 78, 30, kPi, kTau);
      c.lineTo(94, 116);
      c.closePath();
    };
    Canvas& c = p.canvas();
    arch(c);
    c.setLineWidth(9);
    c.stroke(0xd8b594);
    using Stops = std::vector<Gradient::Stop>;
    c.fill(Gradient::circular(64, 104, 4, 64, 96, 46, lit ? Stops{{0, 0xfff3b8}, {.35, 0xffb545}, {.75, 0xe2551c}, {1, 0x7c1d0e}} : Stops{{0, 0x2b211f}, {1, 0x120e10}}));
    if (!lit) return;
    arch(p.mask());
    p.mask().fill(0x00ff00);
  };
}

void chestSide(Brush& p) {
  kCamphorPlanks(p);
  p.rect(0, 0, 10, S, 0x8a5a34);
  p.rect(S - 10, 0, 10, S, 0x8a5a34);
  p.rect(0, 24, S, 8, 0x5b3b21);
  p.rect(0, 26, S, 2, 0xd4a76c);
}

void strawMat(Brush& p) {
  p.base({0xc9ba7c, 0xd5c78b, 0xdfd39b}, 2, 16, 2, {.grain = 4});
  for (int y = 0; y < S; y += 6) p.rect(0, y, S, 1.6, rgba(120, 104, 54, .4));
  for (int x = 16; x < S; x += 32) p.rect(x, 0, 2.4, S, rgba(120, 104, 54, .5));
  p.rect(0, 0, 9, S, 0x2c5a54);
  p.rect(S - 9, 0, 9, S, 0x2c5a54);
}

Painter door(bool upper) {
  return [upper](Brush& p) {
    kCypressPlanks(p);
    Canvas& c = p.canvas();
    constexpr int kFrame = 0x6b3b26;
    c.setLineWidth(12);
    c.strokeRect(6, upper ? 6 : -10, S - 12, S + 6, kFrame);
    if (upper) {  // 紙窗格
      p.rect(24, 24, 80, 74, 0xf4ead0);
      for (int i = 0; i < 4; i++) {
        p.rect(24 + i * 26, 22, 4, 78, kFrame);
        p.rect(22, 22 + i * 25, 84, 4, kFrame);
      }
    } else {
      p.rect(22, 22, 84, 80, 0xb0714a);
      c.setLineWidth(4);
      c.strokeRect(24, 24, 80, 76, kFrame);
      Brush::at(c, 64, 62, 0, [](Canvas& k) { Brush::flower(k, 4, 25, 9, 0x8a4b30, 0xd99a62); });
    }
  };
}

void lantern(Brush& p) {
  p.canvas().fillRect(0, 0, S, S, Gradient::linear(0, 0, 0, S, {{0, 0xc3261f}, {.5, 0xff6a3a}, {1, 0xc3261f}}));
  for (int x = 6; x < S; x += 14) {
    p.rect(x, 0, 2.2, S, rgba(120, 14, 14, .55));
    p.rect(x + 3, 0, 2, S, rgba(255, 196, 130, .35));
  }
  p.rect(0, 16, S, 7, 0xf3c14f);
  p.rect(0, S - 26, S, 7, 0xf3c14f);
}

void cracker(Brush& p) {
  cloth(p, {0xb0201f, 0xc42a26, 0xd53a30});
  for (const int y : {8, 104}) {
    p.rect(0, y, S, 14, 0xe9b949);
    p.rect(0, y + 3, S, 2, 0xfff0b0);
    p.rect(0, y + 11, S, 2, 0xa3741c);
  }
  for (const int x : {32, 96}) Brush::at(p.canvas(), x, 64, 0, [](Canvas& c) { Brush::flower(c, 8, 20, 5, 0xf3cf6a, 0xb0201f); });
}

void crackerTop(Brush& p) {
  p.rect(0, 0, S, S, 0xc42a26);
  for (int j = 0; j < 4; j++)
    for (int i = 0; i < 4; i++)
      for (const auto& [radius, color] : {std::pair{12., 0xe8d6b0}, std::pair{5., 0x4a3630}}) {
        p.canvas().beginPath();
        p.canvas().circle(16 + i * 32, 16 + j * 32, radius);
        p.canvas().fill(color);
      }
}

// 挖掘時的裂痕：八個階段共用同一組亂數，看起來是同一道裂痕逐漸蔓延
Painter crack(int stage) {
  return [stage](Brush& p) {
    p.cutout = true;
    p.random = Random(4242);
    struct Step {
      double turn, length, branch;
    };
    const double reach = 14 + stage * 8.4;
    for (int k = 0; k < 7; k++) {
      double x = 64, y = 64, a = k / 7.0 * kTau + p.range(-.3, .3), travelled = 0;
      std::array<Step, 12> steps{};
      for (Step& s : steps) {
        s.turn = p.range(-.75, .75);
        s.length = p.range(6, 10);
        s.branch = p.next();
      }
      for (const Step& s : steps) {
        if (travelled > reach) break;
        a += s.turn;
        const double nx = x + std::cos(a) * s.length, ny = y + std::sin(a) * s.length;
        p.line(x + 1.4, y + 1.6, nx + 1.4, ny + 1.6, 2, rgba(255, 250, 235, .5));
        p.line(x, y, nx, ny, 3.4 - travelled / 42, rgba(22, 16, 22, .92));
        if (s.branch < .3 && stage > 2) p.line(nx, ny, nx + std::cos(a + 1.3) * s.length * 1.4, ny + std::sin(a + 1.3) * s.length * 1.4, 1.8, rgba(22, 16, 22, .8));
        x = nx;
        y = ny;
        travelled += s.length;
      }
    }
  };
}

}  // namespace

void addBuildingPainters(PainterBook& book) {
  book["cypress_planks"] = kCypressPlanks;
  book["camphor_planks"] = kCamphorPlanks;
  book["cherry_planks"] = planks({0xc37a68, 0xd08a77, 0xdc9b88}, 0x85453c, 0xf3bfae);
  book["palm_planks"] = planks({0xc9b17c, 0xd5bf8d, 0xe0cc9e}, 0x8f7646, 0xf5e7c0);
  book["bamboo_weave"] = bambooWeave;
  book["stone_bricks"] = bricks({{0x848d97, 0x8f98a1, 0x79828d, 0x99a1a9}, 0x4d545f, 0xc3cace, 0x5f6772, 4, 2});
  book["marble_bricks"] = bricks({{0xe6e7e3, 0xdcdedb, 0xefefeb, 0xd3d7d4}, 0xa5aba8, 0xffffff, 0xb9bfbc, 4, 2});
  book["red_bricks"] = kRedBricks;
  book["slate_tiles"] = slateTiles;
  book["red_tiles"] = redTiles;
  book["glass"] = glass;
  book["tile_peony"] = peonyTile;
  book["tile_wave"] = waveTile;
  book["tile_star"] = starTile;
  book["tile_leaf"] = leafTile;
  book["white_cloth"] = [](Brush& p) { cloth(p, {0xddd6c6, 0xe7e1d3, 0xf0ebdf}); };
  book["red_cloth"] = [](Brush& p) { cloth(p, {0xa92a2c, 0xbb3634, 0xc94440}); };
  book["indigo_cloth"] = indigoCloth;
  book["copper_block"] = copperBlock;
  book["jade_block"] = jadeBlock;

  book["bench_top"] = benchTop;
  book["bench_side"] = [](Brush& p) {
    kCamphorPlanks(p);
    p.rect(0, 0, S, 8, 0x6a4c2b);
  };
  book["kiln_side"] = kilnSide;
  book["kiln_top"] = [](Brush& p) {
    p.base({0x8c5a43, 0x9a674e, 0xa8755a}, 4, 4, 3);
    p.veins({rgba(60, 34, 26, .6)}, 5, 2, 1.1);
  };
  book["kiln_front"] = kilnFront(false);
  book["kiln_front_lit"] = kilnFront(true);
  book["chest_side"] = chestSide;
  book["chest_top"] = [](Brush& p) {
    kCamphorPlanks(p);
    p.canvas().setLineWidth(12);
    p.canvas().strokeRect(6, 6, S - 12, S - 12, 0x8a5a34);
  };
  book["chest_front"] = [](Brush& p) {
    chestSide(p);
    Brush::at(p.canvas(), 64, 82, 0, [](Canvas& c) { Brush::flower(c, 6, 20, 6, 0xa34a34, 0xe6b34a); });
  };
  book["straw_mat"] = strawMat;
  book["door_lo"] = door(false);
  book["door_hi"] = door(true);
  book["lantern"] = lantern;
  book["dawn_glow"] = [](Brush& p) {
    p.base({0xff8f5e, 0xffb072, 0xffd08f, 0xfff0c4}, 3, 3, 3, {.grain = 3, .contrast = 1.8});
    p.veins({rgba(255, 255, 240, .8)}, 6, 2.4, 1);
  };
  book["dawn_dim"] = [](Brush& p) {
    p.base({0x6b6370, 0x7b727e, 0x8c838d, 0x9f969d}, 3, 3, 3, {.grain = 3, .contrast = 1.8});
    p.veins({rgba(200, 190, 196, .5)}, 6, 2, 1);
  };
  book["cracker"] = cracker;
  book["cracker_top"] = crackerTop;
  book["flame"] = [](Brush& p) { p.canvas().fillRect(0, 0, S, S, Gradient::linear(0, S, 0, 0, {{0, 0xff6a1f}, {.45, 0xffb13d}, {1, 0xfff2b5}})); };
  book["water"] = [](Brush& p) { p.base({0x1f7f98, 0x2a92a8, 0x3aa6b6}, 3, 3, 2); };
  book["spring"] = [](Brush& p) { p.base({0x7fcfc4, 0x97ddd0, 0xb4ebdd}, 3, 3, 2); };
  book["lava"] = [](Brush& p) {
    p.base({0x5a1410, 0xa82a12, 0xe2541a, 0xff8d2a, 0xffc956}, 3, 3, 4, {.grain = 4, .contrast = 2.2});
    p.mask().fillRect(0, 0, S, S, 0x00ff00);
  };
  for (int i = 0; i < 8; i++) book["crack_" + std::to_string(i)] = crack(i);
}

}  // namespace fy
