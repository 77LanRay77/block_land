#include "entity/Entity.h"

#include "game/Level.h"

namespace fy {

int Entity::nextId_ = 1;

Entity::Entity(Level& level, const Vec3& pos, double halfWidth, double height) : level_(level), id_(nextId_++) {
  body_.pos = pos;
  body_.halfWidth = halfWidth;
  body_.height = height;
}

void Entity::step(double dt) {
  age_ += dt;
  update(dt);
  if (body_.pos.y < -8) remove();
  sampleLight(dt);
}

void Entity::sampleLight(double dt) {
  const int l = level_.world().light(BlockPos::of(body_.pos + Vec3{0, std::min(body_.height * .6, 1.2), 0}));
  const double k = approach(8, dt);
  skyLight_ += ((l >> 4) / 15.0 - skyLight_) * k;
  blockLight_ += ((l & 15) / 15.0 - blockLight_) * k;
}

void Entity::shove(const Vec3& distance) {
  const bool grounded = body_.onGround;
  level_.physics().move(body_, distance);
  body_.onGround = grounded;
}

void Entity::applyPhysics(double dt, const Motion& m) {
  fluid_ = level_.world().fluidAt(body_.pos + Vec3{0, body_.height * m.waterline, 0});
  if (fluid_ != Fluid::None) {
    velocity_.y += (m.buoyancy - velocity_.y) * approach(4, dt);
    slowDown(2.2, dt);
  } else {
    velocity_.y = std::max(-46.0, velocity_.y - m.gravity * dt);
  }
  const double falling = velocity_.y;
  level_.physics().move(body_, velocity_ * dt, m.step);
  landingSpeed_ = body_.hitY ? falling : 0;
  if (body_.hitY) velocity_.y = 0;
  if (body_.hitX) velocity_.x = 0;
  if (body_.hitZ) velocity_.z = 0;
}

void Entity::slowDown(double rate, double dt) {
  const double k = 1 - approach(rate, dt);
  velocity_.x *= k;
  velocity_.z *= k;
}

void Entity::onBlast(const Vec3& center, double strength, double) {
  const Vec3 away = body_.pos - center;
  velocity_ += Vec3{away.x * 2, 4 * std::min(1.0, strength * 2), away.z * 2};
}

void LivingEntity::onBlast(const Vec3& center, double strength, double damage) {
  const Vec3 away = this->center() - center;
  const double d = away.length() + .3;
  hurt({damage * strength, DamageCause::Blast, Vec3{away.x / d, 0, away.z / d} * (strength * 1.6)});
}

std::optional<double> Entity::hitBy(const Vec3& o, const Vec3& d, double reach, double pad) const {
  const AABB b = box();
  double enter = 0, leave = reach;
  auto slab = [&](double origin, double dir, double low, double high) {
    if (std::abs(dir) < 1e-9) return origin >= low && origin <= high;
    double a = (low - origin) / dir, c = (high - origin) / dir;
    if (a > c) std::swap(a, c);
    enter = std::max(enter, a);
    leave = std::min(leave, c);
    return enter <= leave;
  };
  if (slab(o.x, d.x, b.x0 - pad, b.x1 + pad) && slab(o.y, d.y, b.y0 - pad, b.y1 + pad) && slab(o.z, d.z, b.z0 - pad, b.z1 + pad)) return enter;
  return std::nullopt;
}

}  // namespace fy
