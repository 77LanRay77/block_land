// 方嶼 — 數學工具：向量、矩陣、包圍盒
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace fy {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kTau = kPi * 2;

inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double saturate(double v) { return std::clamp(v, 0.0, 1.0); }
inline double smooth(double a, double b, double t) {
  t = saturate((t - a) / (b - a));
  return t * t * (3 - 2 * t);
}
inline int floorInt(double v) { return static_cast<int>(std::floor(v)); }
// 四捨五入，.5 一律往正無限大方向進位
inline int roundInt(double v) { return static_cast<int>(std::floor(v + 0.5)); }
inline int floorDiv(int a, int b) { return static_cast<int>(std::floor(static_cast<double>(a) / b)); }
inline int floorMod(int a, int b) { return ((a % b) + b) % b; }
inline double wrapAngle(double a) { return a - kTau * std::round(a / kTau); }
// 與更新頻率無關的指數趨近係數
inline double approach(double rate, double dt) { return std::min(1.0, rate * dt); }

struct Vec3 {
  double x = 0, y = 0, z = 0;

  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator*(double k) const { return {x * k, y * k, z * k}; }
  Vec3 operator-() const { return {-x, -y, -z}; }
  Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
  Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
  Vec3& operator*=(double k) { x *= k; y *= k; z *= k; return *this; }

  double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
  Vec3 cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
  double length() const { return std::sqrt(dot(*this)); }
  double horizontalLength() const { return std::hypot(x, z); }
  Vec3 normalized() const { const double l = length(); return l > 1e-9 ? *this * (1 / l) : Vec3{}; }
};

struct Vec2 {
  double x = 0, y = 0;
};

// 面向 yaw 時的水平前方（yaw = 0 朝北，也就是 -Z）
inline Vec3 forwardOf(double yaw) { return {-std::sin(yaw), 0, -std::cos(yaw)}; }
inline Vec3 rightOf(double yaw) { return {std::cos(yaw), 0, -std::sin(yaw)}; }
inline Vec3 lookDirection(double yaw, double pitch) {
  const double c = std::cos(pitch);
  return {-std::sin(yaw) * c, std::sin(pitch), -std::cos(yaw) * c};
}
inline double yawToward(double dx, double dz) { return std::atan2(-dx, -dz); }

// 方塊座標
struct BlockPos {
  int x = 0, y = 0, z = 0;

  static BlockPos of(const Vec3& v) { return {floorInt(v.x), floorInt(v.y), floorInt(v.z)}; }
  BlockPos offset(int dx, int dy, int dz) const { return {x + dx, y + dy, z + dz}; }
  BlockPos up(int n = 1) const { return {x, y + n, z}; }
  BlockPos down(int n = 1) const { return {x, y - n, z}; }
  Vec3 center() const { return {x + .5, y + .5, z + .5}; }
  auto operator<=>(const BlockPos&) const = default;
};

struct BlockPosHash {
  std::size_t operator()(const BlockPos& p) const {
    u64 h = static_cast<u32>(p.x) * 0x9E3779B97F4A7C15ull;
    h ^= static_cast<u32>(p.z) * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
    h ^= static_cast<u32>(p.y) * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
    return static_cast<std::size_t>(h);
  }
};

struct AABB {
  double x0, y0, z0, x1, y1, z1;

  bool intersects(const AABB& o, double eps = 1e-4) const {
    return x1 > o.x0 + eps && x0 < o.x1 - eps && y1 > o.y0 + eps && y0 < o.y1 - eps && z1 > o.z0 + eps && z0 < o.z1 - eps;
  }
};

// 行優先排列（column-major）的 4×4 矩陣，可直接交給 OpenGL
struct Mat4 {
  std::array<float, 16> m{};

  static Mat4 identity();
  static Mat4 perspective(double fovY, double aspect, double zNear, double zFar);
  static Mat4 ortho(double halfW, double halfH, double zNear, double zFar);
  // 平移 × Ry × Rx × Rz × 縮放
  static Mat4 trs(double x, double y, double z, double ry = 0, double rx = 0, double rz = 0, double s = 1);
  Mat4 operator*(const Mat4& b) const;
  Mat4 inverse() const;
};

// 3×4 仿射矩陣（列優先），用來組合生物的關節
struct Affine {
  std::array<double, 12> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

  static Affine place(double x, double y, double z, double yaw, double scale = 1.0 / 16, double pitch = 0, double roll = 0);
  // 先平移再以 Ry·Rx·Rz 旋轉
  Affine then(double tx, double ty, double tz, double rx = 0, double ry = 0, double rz = 0) const;
  Affine scaled(double s) const;  // 就地縮放
  Vec3 apply(double x, double y, double z) const;
  Mat4 toMat4(double scale = 1) const;
};

}  // namespace fy
