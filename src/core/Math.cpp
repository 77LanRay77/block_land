#include "core/Math.h"

namespace fy {

Mat4 Mat4::identity() {
  Mat4 r;
  r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1;
  return r;
}

Mat4 Mat4::perspective(double fovY, double aspect, double zNear, double zFar) {
  const double t = 1 / std::tan(fovY / 2);
  Mat4 r;
  r.m[0] = static_cast<float>(t / aspect);
  r.m[5] = static_cast<float>(t);
  r.m[10] = static_cast<float>((zFar + zNear) / (zNear - zFar));
  r.m[11] = -1;
  r.m[14] = static_cast<float>(2 * zFar * zNear / (zNear - zFar));
  return r;
}

Mat4 Mat4::ortho(double halfW, double halfH, double zNear, double zFar) {
  Mat4 r;
  r.m[0] = static_cast<float>(1 / halfW);
  r.m[5] = static_cast<float>(1 / halfH);
  r.m[10] = static_cast<float>(-2 / (zFar - zNear));
  r.m[14] = static_cast<float>(-(zFar + zNear) / (zFar - zNear));
  r.m[15] = 1;
  return r;
}

Mat4 Mat4::trs(double x, double y, double z, double ry, double rx, double rz, double s) {
  return Affine::place(x, y, z, ry, s, rx, rz).toMat4();
}

Mat4 Mat4::operator*(const Mat4& b) const {
  Mat4 r;
  for (int c = 0; c < 4; c++)
    for (int row = 0; row < 4; row++)
      r.m[c * 4 + row] = m[row] * b.m[c * 4] + m[4 + row] * b.m[c * 4 + 1] + m[8 + row] * b.m[c * 4 + 2] + m[12 + row] * b.m[c * 4 + 3];
  return r;
}

Mat4 Mat4::inverse() const {
  // 以高斯消去法求逆，精度以 double 計算
  double a[4][8] = {};
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 4; c++) a[r][c] = m[c * 4 + r];
    a[r][4 + r] = 1;
  }
  for (int i = 0; i < 4; i++) {
    int p = i;
    for (int r = i + 1; r < 4; r++)
      if (std::abs(a[r][i]) > std::abs(a[p][i])) p = r;
    if (p != i) std::swap(a[p], a[i]);
    const double d = a[i][i] != 0 ? 1 / a[i][i] : 0;
    for (double& v : a[i]) v *= d;
    for (int r = 0; r < 4; r++) {
      if (r == i) continue;
      const double k = a[r][i];
      for (int c = 0; c < 8; c++) a[r][c] -= k * a[i][c];
    }
  }
  Mat4 out;
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 4; c++) out.m[c * 4 + r] = static_cast<float>(a[r][4 + c]);
  return out;
}

Affine Affine::place(double x, double y, double z, double yaw, double scale, double pitch, double roll) {
  Affine base;
  base.m = {scale, 0, 0, x, 0, scale, 0, y, 0, 0, scale, z};
  return base.then(0, 0, 0, pitch, yaw, roll);
}

Affine Affine::then(double tx, double ty, double tz, double rx, double ry, double rz) const {
  const auto& a = m;
  Affine r;
  const double px = a[0] * tx + a[1] * ty + a[2] * tz + a[3];
  const double py = a[4] * tx + a[5] * ty + a[6] * tz + a[7];
  const double pz = a[8] * tx + a[9] * ty + a[10] * tz + a[11];
  if (rx == 0 && ry == 0 && rz == 0) {
    r.m = {a[0], a[1], a[2], px, a[4], a[5], a[6], py, a[8], a[9], a[10], pz};
    return r;
  }
  const double cy = std::cos(ry), sy = std::sin(ry), cx = std::cos(rx), sx = std::sin(rx), cz = std::cos(rz), sz = std::sin(rz);
  const double q[9] = {cy * cz + sy * sx * sz, -cy * sz + sy * sx * cz, sy * cx, cx * sz, cx * cz, -sx, -sy * cz + cy * sx * sz, sy * sz + cy * sx * cz, cy * cx};
  for (int row = 0; row < 3; row++)
    for (int col = 0; col < 3; col++) r.m[row * 4 + col] = a[row * 4] * q[col] + a[row * 4 + 1] * q[3 + col] + a[row * 4 + 2] * q[6 + col];
  r.m[3] = px;
  r.m[7] = py;
  r.m[11] = pz;
  return r;
}

Affine Affine::scaled(double s) const {
  Affine r = *this;
  for (std::size_t row = 0; row < 3; row++)
    for (std::size_t col = 0; col < 3; col++) r.m[row * 4 + col] *= s;
  return r;
}

Vec3 Affine::apply(double x, double y, double z) const {
  return {m[0] * x + m[1] * y + m[2] * z + m[3], m[4] * x + m[5] * y + m[6] * z + m[7], m[8] * x + m[9] * y + m[10] * z + m[11]};
}

Mat4 Affine::toMat4(double s) const {
  Mat4 r;
  for (int row = 0; row < 3; row++) {
    for (int col = 0; col < 3; col++) r.m[col * 4 + row] = static_cast<float>(m[row * 4 + col] * s);
    r.m[12 + row] = static_cast<float>(m[row * 4 + 3]);
  }
  r.m[15] = 1;
  return r;
}

}  // namespace fy
