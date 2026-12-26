#include "render/textures/Brush.h"

namespace fy {

Brush::Brush(std::string name) : random(seedFromText(name) ^ 0x5eed), name_(std::move(name)), canvas_(S, S) {}

Canvas& Brush::mask() {
  if (!mask_) {
    mask_ = std::make_unique<Canvas>(S, S);
    mask_->fillRect(0, 0, S, S, 0x000000);
  }
  return *mask_;
}

Brush::Field Brush::noise(int px, int py, int octaves) {
  struct Layer {
    int w, h;
    double weight;
    std::vector<float> values;
  };
  std::vector<Layer> layers;
  double amplitude = 1, total = 0;
  for (int o = 0; o < octaves; o++) {
    Layer l{px << o, py << o, amplitude, {}};
    l.values.resize(static_cast<std::size_t>(l.w) * l.h);
    for (float& v : l.values) v = static_cast<float>(next());
    layers.push_back(std::move(l));
    total += amplitude;
    amplitude *= .5;
  }
  return [layers = std::move(layers), total](double x, double y) {
    double sum = 0;
    for (const Layer& l : layers) {
      const double fx = x / S * l.w, fy = y / S * l.h;
      const int x0 = floorInt(fx), y0 = floorInt(fy);
      double u = fx - x0, v = fy - y0;
      u = u * u * (3 - 2 * u);
      v = v * v * (3 - 2 * v);
      const int i0 = floorMod(x0, l.w), i1 = (i0 + 1) % l.w, j0 = floorMod(y0, l.h) * l.w, j1 = floorMod(y0 + 1, l.h) * l.w;
      sum += l.weight * ((l.values[j0 + i0] * (1 - u) + l.values[j0 + i1] * u) * (1 - v) + (l.values[j1 + i0] * (1 - u) + l.values[j1 + i1] * u) * v);
    }
    return sum / total;
  };
}

void Brush::base(const Palette& ramp, int px, int py, int octaves, BaseStyle style) {
  const Field n = noise(px, py, octaves), fine = noise(32, 32, 1);
  const int steps = static_cast<int>(ramp.size());
  std::vector<u8> out(S * S * 4);
  for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++) {
      const double v = std::clamp((n(x, y) - .5) * style.contrast + .5, 0.0, .9999) * (steps - 1);
      const int i = static_cast<int>(v);
      // 收窄色階之間的過渡，做出膠彩般的色塊
      const double f = saturate((v - i - .5) / (1 - style.hardness + .001) + .5), e = (fine(x, y) - .5) * style.grain;
      const Color c = mix(ramp[i], ramp[std::min(steps - 1, i + 1)], f);
      u8* p = &out[(y * S + x) * 4];
      p[0] = static_cast<u8>(std::clamp(c.r * 255 + e, 0.0, 255.0) + .5);
      p[1] = static_cast<u8>(std::clamp(c.g * 255 + e, 0.0, 255.0) + .5);
      p[2] = static_cast<u8>(std::clamp(c.b * 255 + e, 0.0, 255.0) + .5);
      p[3] = 255;
    }
  canvas_.setPixels(out);
}

void Brush::eachPixel(const std::function<void(int, int, std::array<double, 3>&)>& change) {
  std::vector<u8> d = canvas_.pixels();
  for (int y = 0; y < S; y++)
    for (int x = 0; x < S; x++) {
      u8* p = &d[(y * S + x) * 4];
      std::array<double, 3> rgb = {double(p[0]), double(p[1]), double(p[2])};
      change(x, y, rgb);
      for (int k = 0; k < 3; k++) p[k] = static_cast<u8>(std::clamp(rgb[k], 0.0, 255.0) + .5);
    }
  canvas_.setPixels(d);
}

void Brush::wrap(Canvas& c, double x, double y, double r, const std::function<void(Canvas&)>& draw) {
  for (const double px : {x - S, x, x + S})
    for (const double py : {y - S, y, y + S}) {
      if (px + r <= 0 || px - r >= S || py + r <= 0 || py - r >= S) continue;
      c.save();
      c.translate(px, py);
      draw(c);
      c.restore();
    }
}

void Brush::line(double x0, double y0, double x1, double y1, double width, const Color& color) {
  canvas_.setLineWidth(width);
  canvas_.setRoundCap(true);
  canvas_.beginPath();
  canvas_.moveTo(x0, y0);
  canvas_.lineTo(x1, y1);
  canvas_.stroke(color);
}

void Brush::polygon(Canvas& c, const std::vector<Vec2>& points, const Color& color) {
  c.polygon(points);
  c.fill(color);
}

void Brush::rock(double x, double y, double r, const Color& color, double squash) {
  const int n = 7 + random.below(3);
  const double start = angle();
  std::vector<Vec2> body, shade, lit;
  for (int i = 0; i < n; i++) {
    const double a = start + static_cast<double>(i) / n * kTau, k = r * range(.78, 1.08);
    const Vec2 p{std::cos(a) * k, std::sin(a) * k * squash};
    body.push_back(p);
    shade.push_back({p.x + 1, p.y + 2});
    lit.push_back({p.x * .62 - r * .12, p.y * .55 - r * .16});
  }
  const Color light = mix(color, 0xffffff, .22), dark = mix(color, 0x1a1a22, .42);
  wrap(x, y, r + 3, [&](Canvas& c) {
    polygon(c, shade, dark);
    polygon(c, body, color);
    polygon(c, lit, light);
  });
}

void Brush::dashes(int count, const Palette& colors, double length, double width, double direction, double jitter, double alpha) {
  for (int i = 0; i < count; i++) {
    const double x = spot(), y = spot(), l = length * range(.5, 1.3), a = direction + (next() - .5) * jitter;
    const Color color = pick(colors);
    const double w = width * range(.6, 1.3), bx = range(-2, 2), by = range(-2, 2), dx = std::cos(a) * l / 2, dy = std::sin(a) * l / 2;
    wrap(x, y, l, [&](Canvas& c) {
      c.setAlpha(alpha);
      c.setLineWidth(w);
      c.setRoundCap(true);
      c.beginPath();
      c.moveTo(-dx, -dy);
      c.quadTo(bx, by, dx, dy);
      c.stroke(color);
    });
  }
}

void Brush::veins(const Palette& colors, int count, double width, double wander) {
  constexpr int kSteps = 26;
  for (int i = 0; i < count; i++) {
    double x = spot(), y = spot(), a = angle();
    const Color color = pick(colors);
    for (int k = 0; k < kSteps; k++) {
      const double nx = std::cos(a) * 6, ny = std::sin(a) * 6, w = width * (1 - std::abs(static_cast<double>(k) / kSteps - .5) * 1.5) + .4;
      wrap(x, y, 9, [&](Canvas& c) {
        c.setLineWidth(w);
        c.setRoundCap(true);
        c.beginPath();
        c.moveTo(0, 0);
        c.lineTo(nx, ny);
        c.stroke(color);
      });
      x = std::fmod(x + nx + S, S);
      y = std::fmod(y + ny + S, S);
      a += (next() - .5) * wander;
    }
  }
}

void Brush::blade(Canvas& c, double x0, double y0, double x1, double y1, double width, const Color& color, double bend) {
  const double mx = (x0 + x1) / 2 + bend, my = (y0 + y1) / 2, dx = x1 - x0, dy = y1 - y0, length = std::max(1e-6, std::hypot(dx, dy)), nx = -dy / length * width, ny = dx / length * width;
  c.beginPath();
  c.moveTo(x0 - nx, y0 - ny);
  c.quadTo(mx - nx * .9, my - ny * .9, x1, y1);
  c.quadTo(mx + nx * .9, my + ny * .9, x0 + nx, y0 + ny);
  c.closePath();
  c.fill(color);
}

void Brush::leaf(Canvas& c, double l, double w, const Color& color) {
  c.beginPath();
  c.moveTo(-l / 2, 0);
  c.quadTo(0, -w, l / 2, 0);
  c.quadTo(0, w, -l / 2, 0);
  c.fill(color);
}

void Brush::leaf(Canvas& c, double l, double w, const Color& color, const Color& rib) {
  leaf(c, l, w, color);
  c.setLineWidth(1);
  c.beginPath();
  c.moveTo(-l / 2, 0);
  c.lineTo(l / 2, 0);
  c.stroke(rib);
}

void Brush::flower(Canvas& c, int petals, double r, double w, const Color& color) {
  for (int i = 0; i < petals; i++) {
    c.save();
    c.rotate(static_cast<double>(i) / petals * kTau);
    c.beginPath();
    c.ellipse(r * .55, 0, r * .55, w);
    c.fill(color);
    c.restore();
  }
}

void Brush::flower(Canvas& c, int petals, double r, double w, const Color& color, const Color& core) {
  flower(c, petals, r, w, color);
  c.beginPath();
  c.circle(0, 0, r * .26);
  c.fill(core);
}

void Brush::at(Canvas& c, double x, double y, double rotation, const std::function<void(Canvas&)>& draw) {
  c.save();
  c.translate(x, y);
  if (rotation != 0) c.rotate(rotation);
  draw(c);
  c.restore();
}

}  // namespace fy
