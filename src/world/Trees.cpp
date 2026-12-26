#include "world/Trees.h"

namespace fy {

TreeShape::TreeShape(std::string wood) {
  const BlockRegistry& reg = BlockRegistry::get();
  log_ = reg.find(wood + "_log");
  logX_ = reg.find(wood + "_log_x");
  logZ_ = reg.find(wood + "_log_z");
  leaves_ = reg.find(wood + "_leaves");
}

void TreeShape::blob(int cx, int cy, int cz, double rx, double ry, u32 seed, const TreeSink& put) const {
  const int R = static_cast<int>(std::ceil(rx)), Y = static_cast<int>(std::ceil(ry));
  for (int dy = -Y; dy <= Y; dy++)
    for (int dz = -R; dz <= R; dz++)
      for (int dx = -R; dx <= R; dx++) {
        const double d = (dx * dx + dz * dz) / (rx * rx) + dy * dy / (ry * ry);
        if (d < 1 - (hash3(cx + dx, cy + dy, cz + dz, seed) & 255) / 255.0 * .32) put(cx + dx, cy + dy, cz + dz, leaves_, true);
      }
}

void TreeShape::limb(int x0, int y0, int z0, int x1, int y1, int z1, const TreeSink& put) const {
  const int ax = std::abs(x1 - x0), ay = std::abs(y1 - y0), az = std::abs(z1 - z0), n = std::max({ax, ay, az, 1});
  const BlockId id = ax > az ? (ax > ay ? logX_ : log_) : (az > ay ? logZ_ : log_);
  for (int i = 0; i <= n; i++) {
    const double t = static_cast<double>(i) / n;
    put(roundInt(mix(x0, x1, t)), roundInt(mix(y0, y1, t)), roundInt(mix(z0, z1, t)), id, false);
  }
}

namespace {

// 樟樹：樹幹低矮、樹冠開展
class CamphorTree : public TreeShape {
 public:
  CamphorTree() : TreeShape("camphor") {}
  void grow(int x, int y, int z, u32 seed, const TreeSink& put) const override {
    Random r(seed);
    const int height = 4 + r.below(4), limbs = 2 + r.below(2);
    const double a0 = r.next() * 6.28;
    for (int i = 0; i < height; i++) put(x, y + i, z, log_, false);
    blob(x, y + height + 1, z, 2.9 + r.next() * .9, 2.3, seed, put);
    for (int i = 0; i < limbs; i++) {
      const double a = a0 + i * 6.28 / limbs + r.next() * .6, d = 2 + r.next() * 1.6;
      const int by = y + height - 1 + r.below(2), bx = roundInt(x + std::cos(a) * d), bz = roundInt(z + std::sin(a) * d);
      limb(x, y + height - 2, z, bx, by, bz, put);
      blob(bx, by + 1, bz, 2.2 + r.next() * .7, 1.8, seed, put);
    }
    put(x, y + height, z, log_, false);
  }
};

// 檜木：高聳、層層分明
class CypressTree : public TreeShape {
 public:
  CypressTree() : TreeShape("cypress") {}
  void grow(int x, int y, int z, u32 seed, const TreeSink& put) const override {
    Random r(seed);
    const int height = 11 + r.below(8);
    const double w = 2.7 + r.next() * 1.1;
    for (int i = 0; i < height; i++) put(x, y + i, z, log_, false);
    for (int t = 0; t < height - 3; t++) {
      const int tier = t % 3, yy = y + height - t;
      const double rad = std::min(w, .7 + t * .3) * (tier == 2 ? 1.12 : tier == 1 ? .84 : .55);
      const int R = static_cast<int>(std::ceil(rad));
      for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++)
          if (dx * dx + dz * dz <= rad * rad + .3 && (hash3(x + dx, yy, z + dz, seed) & 15) > 0) put(x + dx, yy, z + dz, leaves_, true);
    }
    put(x, y + height + 1, z, leaves_, true);
  }
};

// 神木：2×2 的巨大檜木，帶板根
class GiantCypressTree : public TreeShape {
 public:
  GiantCypressTree() : TreeShape("cypress") {}
  void grow(int x, int y, int z, u32 seed, const TreeSink& put) const override {
    Random r(seed);
    const int height = 23 + r.below(9);
    for (int i = -2; i < height; i++)
      for (int k = 0; k < 4; k++) put(x + (k & 1), y + i, z + (k >> 1), log_, false);
    constexpr int kRoots[6][2] = {{-1, 0}, {2, 1}, {0, -1}, {1, 2}, {-1, 1}, {2, 0}};
    for (const auto& root : kRoots) {
      const int n = 1 + r.below(3);
      for (int i = -2; i < n; i++) put(x + root[0], y + i, z + root[1], log_, false);
    }
    for (int t = 0; t < height - 8; t++) {
      const int tier = t % 4, yy = y + height - t;
      const double rad = std::min(5.6, 1.4 + t * .32) * (tier == 3 ? 1.08 : tier == 2 ? .9 : tier == 1 ? .62 : .42);
      const int R = static_cast<int>(std::ceil(rad));
      for (int dz = -R; dz <= R + 1; dz++)
        for (int dx = -R; dx <= R + 1; dx++) {
          const double ex = dx - .5, ez = dz - .5;
          if (ex * ex + ez * ez <= rad * rad + .4 && (hash3(x + dx, yy, z + dz, seed) & 15) > 1) put(x + dx, yy, z + dz, leaves_, true);
        }
    }
    blob(x, y + height + 1, z, 1.6, 1.8, seed, put);
  }
};

// 櫻花：多枝、花團錦簇
class CherryTree : public TreeShape {
 public:
  CherryTree() : TreeShape("cherry") {}
  void grow(int x, int y, int z, u32 seed, const TreeSink& put) const override {
    Random r(seed);
    const int height = 3 + r.below(2), limbs = 3 + r.below(2);
    const double a0 = r.next() * 6.28;
    for (int i = 0; i < height; i++) put(x, y + i, z, log_, false);
    for (int i = 0; i < limbs; i++) {
      const double a = a0 + i * 6.28 / limbs + r.next() * .5, d = 2.2 + r.next() * 1.4;
      const int by = y + height + 1 + r.below(2), bx = roundInt(x + std::cos(a) * d), bz = roundInt(z + std::sin(a) * d);
      limb(x, y + height - 1, z, bx, by, bz, put);
      blob(bx, by + 1, bz, 2.4 + r.next() * .8, 1.7, seed, put);
    }
    blob(x, y + height + 3, z, 2.5, 1.8, seed, put);
  }
};

// 椰子樹：微彎的樹幹與八片大葉
class PalmTree : public TreeShape {
 public:
  PalmTree() : TreeShape("palm") {}
  void grow(int x, int y, int z, u32 seed, const TreeSink& put) const override {
    Random r(seed);
    const int height = 6 + r.below(4);
    const double a = r.next() * 6.28, lean = r.next() * 2.4;
    int px = x, pz = z;
    for (int i = 0; i < height; i++) {
      const double t = static_cast<double>(i) / height, k = t * t * lean;
      px = roundInt(x + std::cos(a) * k);
      pz = roundInt(z + std::sin(a) * k);
      put(px, y + i, pz, log_, false);
    }
    const int top = y + height;
    put(px, top, pz, leaves_, true);
    constexpr int kDx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, kDz[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    for (int i = 0; i < 8; i++)
      for (int k = 1; k <= (i & 1 ? 2 : 4); k++) put(px + kDx[i] * k, top + (k < 3 ? 0 : k == 3 ? -1 : -2), pz + kDz[i] * k, leaves_, true);
    put(px, top + 1, pz, leaves_, true);
  }
};

}  // namespace

const TreeShape& TreeShape::of(TreeKind kind) {
  static const CamphorTree camphor;
  static const CypressTree cypress;
  static const GiantCypressTree giant;
  static const CherryTree cherry;
  static const PalmTree palm;
  switch (kind) {
    case TreeKind::Cypress: return cypress;
    case TreeKind::GiantCypress: return giant;
    case TreeKind::Cherry: return cherry;
    case TreeKind::Palm: return palm;
    default: return camphor;
  }
}

}  // namespace fy
