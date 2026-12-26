// 方嶼 — 地表、岩石與礦石的貼圖
#include "render/textures/Brush.h"

namespace fy {

namespace {

constexpr int S = Brush::S;
Color rgba(int r, int g, int b, double a) { return Color::bytes(r, g, b, a); }

void soil(Brush& p) {
  p.base({0x5b3d2d, 0x6b4835, 0x79543d, 0x876148}, 4, 5, 3, {.grain = 9});
  p.dashes(34, {0x4b3225, 0x53382a}, 13, 2.4, .1, 1.1, .7);
  for (int i = 0; i < 11; i++) p.rock(p.spot(), p.spot(), p.range(2.4, 5.4), p.pick({0xa08468, 0x8d7560, 0xb39a7c}));
  p.dashes(40, {0x9b7657, 0xa98464}, 4, 1.6, 0, 3, .7);
}

void grassTop(Brush& p) {
  p.base({0xa9b48e, 0xbcc79f, 0xcdd8ae, 0xdbe5bd}, 5, 5, 3, {.grain = 8});
  p.dashes(210, {0x8f9c76, 0x9fac84}, 9, 2.2, -1.2, 1.6, .8);
  p.dashes(230, {0xe6efc9, 0xf1f8d8, 0xd3dfb4}, 8, 1.9, -1.3, 1.5, .85);
  p.mask().fillRect(0, 0, S, S, 0xff0000);
}

// 從上緣垂下的草或雪
void fringe(Brush& p, const Palette& colors, double edge, double amplitude, bool tinted, const Color& body) {
  const auto n = p.noise(6, 1, 2);
  auto height = [&](double x) { return edge + (n(x, 0) - .5) * amplitude; };
  auto area = [&](Canvas& c, const Color& color) {
    c.beginPath();
    c.moveTo(0, 0);
    for (int x = 0; x <= S; x += 2) c.lineTo(x, height(x % S));
    c.lineTo(S, 0);
    c.closePath();
    c.fill(color);
  };
  Canvas& c = p.canvas();
  Brush::at(c, 0, 5, 0, [&](Canvas& k) { area(k, rgba(40, 24, 18, .35)); });
  area(c, body);
  if (tinted) area(p.mask(), 0xff0000);
  for (int i = 0; i < 120; i++) {
    const double x = p.spot(), bottom = height(x), length = p.range(8, 24), top = std::max(-6.0, bottom - p.range(4, edge));
    const Color color = p.pick(colors);
    const double width = p.range(1.6, 3.2), lean = p.range(-4, 4), tip = std::min(bottom + 8, top + length);
    for (const double px : {x - S, x, x + S}) {
      if (px < -8 || px > S + 8) continue;
      p.blade(px, top, px + lean, tip, width, color);
      if (tinted) Brush::blade(p.mask(), px, top, px + lean, tip, width, 0xff0000);
    }
  }
}

void farmDry(Brush& p) {
  soil(p);
  for (int i = 0; i < 4; i++) {
    const int y = i * 32 + 16;
    p.rect(0, y - 7, S, 14, rgba(58, 36, 26, .62));
    p.rect(0, y - 16, S, 4, rgba(170, 128, 92, .42));
  }
  p.dashes(60, {0xa47c5a, 0x5b3d2d}, 9, 2, 0, .4, .6);
}

void farmWet(Brush& p) {
  farmDry(p);
  p.rect(0, 0, S, S, rgba(34, 20, 18, .48));
  for (int i = 0; i < 4; i++) p.rect(0, i * 32 + 13, S, 3, rgba(130, 160, 180, .22));
}

void stone(Brush& p) {
  p.base({0x6a727e, 0x77808b, 0x858e98, 0x939ba4, 0xa0a8af}, 3, 6, 4, {.grain = 6});
  p.dashes(26, {0x5b636f, 0x646c78}, 26, 2, .06, .5, .75);
  p.dashes(22, {0xaeb6bc, 0xb9c0c5}, 18, 1.7, .06, .5, .7);
  for (int i = 0; i < 5; i++) p.rock(p.spot(), p.spot(), p.range(5, 10), p.pick({0x7f8893, 0x8b949d, 0x747d88}), .6);
}

void mossRock(Brush& p) {
  stone(p);
  const auto n = p.noise(4, 4, 3);
  p.eachPixel([&](int x, int y, std::array<double, 3>& rgb) {
    const double v = n(x, y);
    if (v <= .52) return;
    const std::array<double, 3> moss = v > .62 ? std::array{118., 148., 78.} : v > .57 ? std::array{96., 128., 66.} : std::array{76., 104., 58.};
    for (int k = 0; k < 3; k++) rgb[k] = mix(rgb[k], moss[k], .92);
  });
  p.dashes(60, {0xa3bf6c, 0x5c7c42}, 4, 1.8, 0, 6, .6);
}

void slate(Brush& p) {
  p.base({0x434c5a, 0x4d5766, 0x586272, 0x64707f}, 2, 12, 3);
  p.dashes(48, {0x39414e, 0x3f4855}, 44, 1.8, 0, .12, .8);
  p.dashes(34, {0x77838f, 0x828f9c}, 30, 1.3, 0, .12, .7);
}

void slateTop(Brush& p) {
  p.base({0x4a5361, 0x545e6d, 0x5f6a79, 0x697584}, 3, 3, 3);
  p.dashes(26, {0x3d4552}, 30, 1.7, .5, 1.2, .7);
  p.dashes(20, {0x7d8996}, 20, 1.3, .5, 1.4, .6);
}

void marble(Brush& p) {
  p.base({0xcfd2cf, 0xdcdedb, 0xe8e9e5, 0xf2f2ee}, 3, 3, 3, {.grain = 4});
  p.veins({rgba(120, 138, 134, .5), rgba(146, 158, 154, .45), rgba(104, 122, 126, .4)}, 6, 3.6, .7);
  p.veins({rgba(90, 110, 112, .55)}, 4, 1.5, .9);
  p.veins({rgba(255, 255, 255, .8)}, 4, 2.6, .7);
}

void basalt(Brush& p) {
  p.base({0x33363e, 0x3d4049, 0x474b54, 0x52565f}, 8, 2, 3);
  double x = 0;
  for (const double w : {22., 18., 25., 20., 24., 19.}) {  // 一根根石柱
    p.rect(x, 0, 3.2, S, rgba(18, 19, 25, .85));
    p.rect(x + 3.2, 0, 3, S, rgba(126, 132, 146, .42));
    p.rect(x + w - 4, 0, 4, S, rgba(22, 24, 30, .35));
    const double y = p.spot();
    p.rect(x, y, w, 2.4, rgba(18, 19, 25, .7));
    p.rect(x + 3, y + 2.4, w - 4, 1.6, rgba(126, 132, 146, .35));
    x += w;
  }
}

void basaltTop(Brush& p) {
  p.base({0x3a3d46, 0x464a53, 0x51555f, 0x5b606a}, 5, 5, 3, {.grain = 6});
  Canvas& c = p.canvas();
  constexpr double R = 18.5, W = 32, H = S / 4.0;
  for (int j = -1; j <= 4; j++)
    for (int i = -1; i <= 4; i++) {
      const double cx = i * W + (j & 1 ? W / 2 : 0), cy = j * H;
      std::vector<Vec2> hex;
      for (int k = 0; k < 6; k++) {
        const double a = k * kPi / 3 + kPi / 6;
        hex.push_back({cx + std::cos(a) * R, cy + std::sin(a) * R * 1.08});
      }
      c.polygon(hex);
      c.setLineWidth(3.4);
      c.stroke(rgba(17, 18, 24, .9));
      c.setLineWidth(1.5);
      c.beginPath();
      c.moveTo(hex[3].x + 3, hex[3].y + 3);
      c.lineTo(hex[4].x, hex[4].y + 4);
      c.lineTo(hex[5].x - 3, hex[5].y + 3);
      c.stroke(rgba(132, 138, 152, .35));
    }
}

void coralStone(Brush& p) {
  p.base({0xb8a98e, 0xc6b89c, 0xd3c6ab, 0xdfd4bb}, 4, 4, 3, {.grain = 7});
  for (int i = 0; i < 42; i++) {
    const double r = p.range(1.6, 6), x = p.spot(), y = p.spot();
    p.wrap(x, y, r + 3, [r](Canvas& c) {
      c.beginPath();
      c.circle(0, 1.4, r + 1.4);
      c.fill(rgba(245, 236, 214, .8));
      c.beginPath();
      c.circle(0, 0, r);
      c.fill(r > 3.6 ? 0x8d7d64 : 0xa08f74);
      if (r <= 3.8) return;
      c.setLineWidth(1);
      for (int k = 0; k < 6; k++) {
        c.beginPath();
        c.moveTo(0, 0);
        c.lineTo(std::cos(k * 1.047) * r * .8, std::sin(k * 1.047) * r * .8);
        c.stroke(rgba(214, 200, 172, .8));
      }
    });
  }
}

void sand(Brush& p) {
  p.base({0xdcc490, 0xe5d09f, 0xecdaad, 0xf2e4bd}, 3, 5, 3, {.grain = 8, .contrast = 1.4});
  Canvas& c = p.canvas();
  for (int i = 0; i < 5; i++) {  // 風吹出的沙紋
    const double y = i * S / 5.0 + p.range(4, 10), phase = p.angle();
    auto ripple = [&](double offset, double width, const Color& color) {
      c.setLineWidth(width);
      c.beginPath();
      for (int x = -4; x <= S + 4; x += 4) c.lineTo(x, y + offset + std::sin(x / double(S) * kTau * 2 + phase) * 4);
      c.stroke(color);
    };
    ripple(0, 3, rgba(190, 160, 108, .5));
    ripple(3, 2, rgba(255, 246, 216, .6));
  }
  p.dashes(36, {0xc9ab74, 0xfff4d4}, 2, 1.6, 0, 6, .7);
}

// 岩壁上鑲著一顆顆礦石
Painter ore(std::array<Color, 4> colors, double size = 1, bool glowing = false) {
  return [=](Brush& p) {
    p.base({0x5e6672, 0x6a727d, 0x767e89, 0x828a94}, 3, 6, 4, {.grain = 6});
    p.dashes(18, {0x535b66, 0x98a0a8}, 22, 1.7, .06, .5, .6);
    constexpr int kGems = 8;
    for (int i = 0; i < kGems; i++) {
      const double a = static_cast<double>(i) / kGems * kTau + p.range(-.3, .3), d = i % 2 ? p.range(38, 50) : p.range(8, 24);
      const double x = S / 2 + std::cos(a) * d, y = S / 2 + std::sin(a) * d, r = p.range(8, 14) * size, turn = p.angle();
      const int sides = 5 + p.random.below(2);
      std::vector<Vec2> gem, rim;
      for (int j = 0; j < sides; j++) {
        const double b = turn + static_cast<double>(j) / sides * kTau, q = r * p.range(.75, 1.1);
        gem.push_back({std::cos(b) * q, std::sin(b) * q * .85});
        rim.push_back({gem.back().x * 1.18, gem.back().y * 1.18 + 1.6});
      }
      p.wrap(x, y, r + 3, [&](Canvas& c) {
        Brush::polygon(c, rim, rgba(34, 38, 48, .75));
        Brush::polygon(c, gem, colors[0]);
        Brush::polygon(c, {gem[0], gem[1], gem[2], {0, 0}}, colors[1]);
        Brush::polygon(c, {gem[1], gem[2], {0, 0}}, colors[2]);
        Brush::polygon(c, {{gem[1].x * .5, gem[1].y * .5}, {gem[2].x * .7, gem[2].y * .7}, {1, 1}}, colors[3]);
      });
      if (glowing) p.wrap(p.mask(), x, y, r + 3, [&](Canvas& c) { Brush::polygon(c, gem, 0x00ff00); });
    }
  };
}

}  // namespace

void addTerrainPainters(PainterBook& book) {
  book["grass_top"] = grassTop;
  book["soil"] = soil;
  book["grass_side"] = [](Brush& p) {
    soil(p);
    fringe(p, {0x93a07a, 0xb3be97, 0xccd7ad, 0xe2ebc5, 0xa5b189}, 34, 26, true, 0xb0bb93);
  };
  book["snow_side"] = [](Brush& p) {
    soil(p);
    fringe(p, {0xdfe9f4, 0xeef4fa, 0xffffff, 0xcddcec}, 36, 24, false, 0xe6eef7);
  };
  book["farm_dry"] = farmDry;
  book["farm_wet"] = farmWet;
  book["stone"] = stone;
  book["mossrock"] = mossRock;
  book["slate"] = slate;
  book["slate_top"] = slateTop;
  book["marble"] = marble;
  book["basalt"] = basalt;
  book["basalt_top"] = basaltTop;
  book["coralstone"] = coralStone;
  book["sand"] = sand;
  book["blacksand"] = [](Brush& p) {
    p.base({0x3a3b43, 0x454750, 0x50525c, 0x5b5d67}, 3, 5, 3, {.grain = 10, .contrast = 1.4});
    p.dashes(70, {0x7f828e, 0x2b2c33, 0x9a9caa}, 2, 1.6, 0, 6, .8);
  };
  book["gravel"] = [](Brush& p) {
    p.base({0x565250, 0x625e5b}, 4, 4, 2);
    for (int i = 0; i < 74; i++) p.rock(p.spot(), p.spot(), p.range(5, 11), p.pick({0x8b8782, 0xa19a90, 0x77787c, 0xb3a898, 0x90857a, 0x6f7177}));
  };
  book["clay"] = [](Brush& p) {
    p.base({0x9c8f86, 0xa89b91, 0xb4a79c, 0xbfb3a8}, 2, 6, 3, {.grain = 4});
    p.dashes(18, {0x8d8078, 0xcbbfb3}, 34, 2.4, .05, .25, .5);
  };
  book["snow"] = [](Brush& p) {
    p.base({0xd9e5f1, 0xe6eef7, 0xf1f6fb, 0xfbfdff}, 3, 3, 3, {.grain = 3, .contrast = 1.5});
    p.dashes(26, {0xc9d9ea, 0xffffff}, 12, 2.6, .3, 1.2, .5);
  };
  book["ice"] = [](Brush& p) {
    p.base({0x8dbfdc, 0xa0cde6, 0xb5dbef, 0xc9e8f6}, 3, 3, 2, {.grain = 3});
    p.veins({rgba(255, 255, 255, .75), rgba(238, 250, 255, .6)}, 7, 2, 1.1);
    p.dashes(18, {0xe8f7fd}, 22, 2, -.8, .3, .6);
  };
  book["core"] = [](Brush& p) {
    p.base({0x1c1a26, 0x282536, 0x353047, 0x453d5a}, 4, 4, 3, {.contrast = 2});
    p.veins({rgba(120, 96, 170, .5)}, 5, 2.2, 1);
  };
  book["coal_ore"] = ore({0x22222a, 0x33333d, 0x454550, 0x6c6c7a}, 1.1);
  book["copper_ore"] = ore({0xa4552f, 0xc9713f, 0xe39257, 0x7fc4a4});
  book["iron_ore"] = ore({0x8d6a5a, 0xb28d77, 0xd2b29b, 0xefd9c6});
  book["sulfur_ore"] = ore({0xb39a1e, 0xd8bf2f, 0xf0dc55, 0xfff5a0});
  book["cinnabar_ore"] = ore({0x8c1f15, 0xc4331f, 0xec5f3a, 0xffb893}, 1.05);
  book["jade_ore"] = ore({0x1f7a58, 0x36a378, 0x66c99c, 0xc4f2da}, .95);
  book["dawn_ore"] = ore({0xe2734f, 0xff9d62, 0xffc987, 0xfff1c9}, .9, true);
}

}  // namespace fy
