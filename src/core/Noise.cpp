#include "core/Noise.h"

namespace fy {

namespace {

constexpr double kGrad2[16] = {1, 0, -1, 0, 0, 1, 0, -1, .7071, .7071, -.7071, .7071, .7071, -.7071, -.7071, -.7071};

double fade(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

double grad3(int h, double x, double y, double z) {
  switch (h & 15) {
    case 0: case 12: return x + y;
    case 1: case 14: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x + z;
    case 5: return -x + z;
    case 6: return x - z;
    case 7: return -x - z;
    case 8: return y + z;
    case 9: case 13: return -y + z;
    case 10: return y - z;
    default: return -y - z;
  }
}

}  // namespace

Noise::Noise(u32 seed) {
  Random r(seed);
  std::array<u8, 256> p{};
  for (int i = 0; i < 256; i++) p[i] = static_cast<u8>(i);
  for (int i = 255; i > 0; i--) std::swap(p[i], p[r.below(i + 1)]);
  for (int i = 0; i < 512; i++) perm_[i] = p[i & 255];
}

double Noise::at(double x, double y) const {
  const int x0 = floorInt(x), y0 = floorInt(y);
  const double fx = x - x0, fy = y - y0, u = fade(fx), v = fade(fy);
  const int X = x0 & 255, Y = y0 & 255, a = perm_[X] + Y, b = perm_[X + 1] + Y;
  auto corner = [&](int i, double dx, double dy) {
    const int g = (perm_[i] & 7) << 1;
    return kGrad2[g] * dx + kGrad2[g + 1] * dy;
  };
  const double n00 = corner(a, fx, fy), n10 = corner(b, fx - 1, fy), n01 = corner(a + 1, fx, fy - 1), n11 = corner(b + 1, fx - 1, fy - 1);
  const double nx0 = n00 + u * (n10 - n00), nx1 = n01 + u * (n11 - n01);
  return (nx0 + v * (nx1 - nx0)) * 1.5;
}

double Noise::at(double x, double y, double z) const {
  const auto& p = perm_;
  const int x0 = floorInt(x), y0 = floorInt(y), z0 = floorInt(z);
  const double fx = x - x0, fy = y - y0, fz = z - z0, u = fade(fx), v = fade(fy), w = fade(fz);
  const int X = x0 & 255, Y = y0 & 255, Z = z0 & 255;
  const int A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z, D = p[X + 1] + Y, DA = p[D] + Z, DB = p[D + 1] + Z;
  const double a = grad3(p[AA], fx, fy, fz), b = grad3(p[DA], fx - 1, fy, fz), c = grad3(p[AB], fx, fy - 1, fz), d = grad3(p[DB], fx - 1, fy - 1, fz);
  const double e = grad3(p[AA + 1], fx, fy, fz - 1), f = grad3(p[DA + 1], fx - 1, fy, fz - 1), g = grad3(p[AB + 1], fx, fy - 1, fz - 1), h = grad3(p[DB + 1], fx - 1, fy - 1, fz - 1);
  const double k0 = a + u * (b - a), k1 = c + u * (d - c), k2 = e + u * (f - e), k3 = g + u * (h - g);
  const double m0 = k0 + v * (k1 - k0), m1 = k2 + v * (k3 - k2);
  return m0 + w * (m1 - m0);
}

double Noise::fbm(double x, double y, int octaves) const {
  double sum = 0, amp = 1, total = 0;
  for (int i = 0; i < octaves; i++) {
    sum += amp * at(x, y);
    total += amp;
    amp *= .5;
    x = x * 2.03 + 17.1;
    y = y * 2.03 - 9.7;
  }
  return sum / total;
}

double Noise::ridge(double x, double y, int octaves) const {
  double sum = 0, amp = 1, total = 0, prev = 1;
  for (int i = 0; i < octaves; i++) {
    double n = 1 - std::abs(at(x, y));
    n *= n;
    sum += amp * n * prev;
    total += amp;
    prev = n;
    amp *= .5;
    x = x * 2.07 + 31.3;
    y = y * 2.07 + 12.9;
  }
  return sum / total;
}

}  // namespace fy
