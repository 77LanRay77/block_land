#include "world/Physics.h"

namespace fy {

void Physics::collect(const AABB& a) const {
  const BlockTables& t = BlockRegistry::get().tables();
  hits_.clear();
  // 往下多看一格：竹籬比一格高
  for (int y = floorInt(a.y0) - 1; y <= floorInt(a.y1); y++)
    for (int z = floorInt(a.z0); z <= floorInt(a.z1); z++)
      for (int x = floorInt(a.x0); x <= floorInt(a.x1); x++) {
        const BlockId id = world_.get(x, y, z);
        if (!t.solid[id]) continue;
        const RenderType render = t.render[id];
        if (render == RenderType::Cube || render == RenderType::Leaves || render == RenderType::Glass) {
          hits_.push_back({double(x), double(y), double(z), x + 1.0, y + 1.0, z + 1.0});
          continue;
        }
        shape_.clear();
        blockOf(id).collisionBoxes(world_, {x, y, z}, shape_);
        for (const BlockBox& b : shape_) hits_.push_back({x + b.x0 / 16.0, y + b.y0 / 16.0, z + b.z0 / 16.0, x + b.x1 / 16.0, y + (render == RenderType::Fence ? 1.45 : b.y1 / 16.0), z + b.z1 / 16.0});
      }
}

Vec3 Physics::sweep(Body& body, Vec3 d) const {
  constexpr double E = 1e-5;
  AABB b = body.box();
  collect({b.x0 + std::min(0.0, d.x), b.y0 + std::min(0.0, d.y), b.z0 + std::min(0.0, d.z), b.x1 + std::max(0.0, d.x), b.y1 + std::max(0.0, d.y), b.z1 + std::max(0.0, d.z)});
  auto overlapX = [&](const AABB& o) { return b.x1 > o.x0 + E && b.x0 < o.x1 - E; };
  auto overlapY = [&](const AABB& o) { return b.y1 > o.y0 + E && b.y0 < o.y1 - E; };
  auto overlapZ = [&](const AABB& o) { return b.z1 > o.z0 + E && b.z0 < o.z1 - E; };
  // 沿單一軸前進，碰到障礙就停在表面
  auto limit = [](double v, double low, double high, double o0, double o1) {
    if (v < 0 && low >= o1 - E) return std::max(v, o1 - low);
    if (v > 0 && high <= o0 + E) return std::min(v, o0 - high);
    return v;
  };
  for (const AABB& o : hits_)
    if (overlapX(o) && overlapZ(o)) d.y = limit(d.y, b.y0, b.y1, o.y0, o.y1);
  b.y0 += d.y;
  b.y1 += d.y;
  for (const AABB& o : hits_)
    if (overlapY(o) && overlapZ(o)) d.x = limit(d.x, b.x0, b.x1, o.x0, o.x1);
  b.x0 += d.x;
  b.x1 += d.x;
  for (const AABB& o : hits_)
    if (overlapY(o) && overlapX(o)) d.z = limit(d.z, b.z0, b.z1, o.z0, o.z1);
  body.pos += d;
  return d;
}

void Physics::move(Body& body, const Vec3& d, double step) const {
  constexpr double E = 1e-6;
  const bool wasOnGround = body.onGround;
  const Vec3 start = body.pos, moved = sweep(body, d);
  body.stepped = 0;
  body.hitX = std::abs(moved.x - d.x) > E;
  body.hitY = std::abs(moved.y - d.y) > E;
  body.hitZ = std::abs(moved.z - d.z) > E;
  body.onGround = body.hitY && d.y < 0;
  if (step <= 0 || !(body.hitX || body.hitZ) || !(wasOnGround || body.onGround)) return;

  // 撞到矮階：試著抬高再走一次，走得更遠才採用
  const Vec3 flat = body.pos;
  body.pos = start;
  const double up = sweep(body, {0, step, 0}).y;
  const Vec3 climbed = sweep(body, {d.x, 0, d.z});
  sweep(body, {0, -up, 0});
  if (climbed.x * climbed.x + climbed.z * climbed.z > moved.x * moved.x + moved.z * moved.z + 1e-8) {
    body.onGround = true;
    body.stepped = body.pos.y - flat.y;
    body.hitX = std::abs(climbed.x - d.x) > E;
    body.hitZ = std::abs(climbed.z - d.z) > E;
  } else {
    body.pos = flat;
  }
}

bool Physics::blocked(const AABB& box) const {
  collect(box);
  return std::any_of(hits_.begin(), hits_.end(), [&](const AABB& o) { return box.intersects(o); });
}

std::optional<RayHit> Physics::raycast(const Vec3& o, const Vec3& d, double reach, bool fluids) const {
  const BlockTables& t = BlockRegistry::get().tables();
  constexpr double kFar = 1e30;
  BlockPos cell = BlockPos::of(o);
  auto axis = [](double origin, double dir, int c, int& step, double& delta, double& next) {
    step = dir > 0 ? 1 : dir < 0 ? -1 : 0;
    delta = step ? std::abs(1 / dir) : kFar;
    next = step ? (step > 0 ? c + 1 - origin : origin - c) * delta : kFar;
  };
  int sx, sy, sz;
  double dx, dy, dz, tx, ty, tz, distance = 0;
  axis(o.x, d.x, cell.x, sx, dx, tx);
  axis(o.y, d.y, cell.y, sy, dy, ty);
  axis(o.z, d.z, cell.z, sz, dz, tz);

  for (int i = 0; i < 200 && distance <= reach; i++) {
    const BlockId id = world_.get(cell);
    const bool liquid = t.render[id] == RenderType::Liquid;
    if (id != block::air && (!liquid || (fluids && t.level[id] == 0))) {
      shape_.clear();
      blockOf(id).collisionBoxes(world_, cell, shape_);
      std::optional<RayHit> best;
      for (const BlockBox& b : shape_) {
        double enter = -kFar, leave = kFar;
        int face = 2;
        auto slab = [&](double low, double high, double origin, double dir, int positive, int negative) {
          if (std::abs(dir) < 1e-9) {
            if (origin < low || origin > high) leave = -1;
            return;
          }
          double a = (low - origin) / dir, c = (high - origin) / dir;
          int f = negative;
          if (a > c) {
            std::swap(a, c);
            f = positive;
          }
          if (a > enter) {
            enter = a;
            face = f;
          }
          leave = std::min(leave, c);
        };
        slab(cell.x + b.x0 / 16, cell.x + b.x1 / 16, o.x, d.x, 0, 1);
        slab(cell.y + b.y0 / 16, cell.y + b.y1 / 16, o.y, d.y, 2, 3);
        slab(cell.z + b.z0 / 16, cell.z + b.z1 / 16, o.z, d.z, 4, 5);
        if (leave < enter || leave <= 0 || enter > reach) continue;
        const double at = std::max(0.0, enter);
        if (!best || at < best->distance) best = RayHit{cell, id, face, at, o + d * at};
      }
      if (best) return best;
    }
    if (tx < ty && tx < tz) {
      distance = tx;
      tx += dx;
      cell.x += sx;
    } else if (ty < tz) {
      distance = ty;
      ty += dy;
      cell.y += sy;
    } else {
      distance = tz;
      tz += dz;
      cell.z += sz;
    }
  }
  return std::nullopt;
}

bool Physics::canSee(const Vec3& from, const Vec3& to) const {
  const BlockTables& t = BlockRegistry::get().tables();
  const Vec3 d = to - from;
  const int steps = static_cast<int>(d.length() * 2.5) + 1;
  for (int i = 1; i < steps; i++)
    if (t.opaque[world_.get(BlockPos::of(from + d * (static_cast<double>(i) / steps)))]) return false;
  return true;
}

}  // namespace fy
