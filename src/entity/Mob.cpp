#include "entity/Mob.h"

#include "core/Bytes.h"
#include "entity/Player.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"

namespace fy {

Mob::Mob(Level& level, const MobSpec& spec, const Vec3& pos)
    : LivingEntity(level, pos, spec.halfWidth, spec.height, spec.health), spec_(spec) {
  Random& r = level.random();
  yaw_ = r.range(0, kTau);
  heading_ = r.range(0, kTau);
  stride_ = r.range(0, 6);
  moodTime_ = r.range(0, 4);
  voiceTime_ = r.range(3, 14);
  sightTime_ = r.range(0, .4);
}

Player& Mob::player() const { return level_.player(); }

void Mob::speak(double pitch, double volume) const {
  if (spec_.voice) level_.audio().playAt(*spec_.voice, center(), {volume, pitch});
}

// ───────────────────────── 每幀流程 ─────────────────────────

void Mob::update(double dt) {
  playerDistance_ = distanceTo(player().pos());
  if (playerDistance_ > 100 && !persistent()) return remove();

  hurtTime_ = std::max(0.0, hurtTime_ - dt);
  cooldown_ -= dt;
  moodTime_ -= dt;
  voiceTime_ -= dt;
  if (voiceTime_ < 0) {
    Random& r = level_.random();
    voiceTime_ = hostile() ? r.range(4, 10) : r.range(9, 26);
    if (playerDistance_ < 32) speak(r.range(.92, 1.08), .7);
  }

  think(dt);
  if (removed()) return;

  const double speed = velocity_.horizontalLength();
  stride_ += speed * dt * spec_.gait;
  strideAmount_ += (std::min(1.0, speed / std::max(1.0, spec_.walkSpeed * 1.6)) - strideAmount_) * approach(8, dt);

  if (level_.world().fluidAt(body_.pos + Vec3{0, .1, 0}) == Fluid::Lava) {
    burn_ += dt;
    if (burn_ > .4) {
      burn_ = 0;
      hurt({4, DamageCause::Lava});
    }
  }
  if (landingSpeed_ < -13.5 && feelsFall()) hurt({(-landingSpeed_ - 12) * .9, DamageCause::Fall});
}

// ───────────────────────── 移動 ─────────────────────────

Mob::Path Mob::probe(double dx, double dz, bool careful) const {
  const World& w = level_.world();
  const BlockTables& t = BlockRegistry::get().tables();
  const double ahead = body_.halfWidth + .45;
  const BlockPos p{floorInt(body_.pos.x + dx * ahead), floorInt(body_.pos.y + .1), floorInt(body_.pos.z + dz * ahead)};
  auto solid = [&](int up) { return t.solid[w.get(p.up(up))] != 0; };
  const bool tall = body_.height > 1.02;
  if (solid(0)) return solid(1) || (tall && solid(2)) || t.render[w.get(p)] == RenderType::Fence ? Path::Blocked : Path::Hop;
  if (tall && solid(1)) return Path::Blocked;
  if (!careful) return Path::Clear;
  const u8 here = t.fluid[w.get(p)];
  if (fluid_ == Fluid::None && (here || t.fluid[w.get(p.down())])) return Path::Danger;
  if (here == static_cast<u8>(Fluid::Lava)) return Path::Danger;
  for (int i = 1; i <= 4; i++)
    if (solid(-i)) return Path::Clear;
  return Path::Danger;
}

bool Mob::walk(double dt, double heading, double speed, bool careful) {
  if (detour_ > 0) {
    detour_ -= dt;
    heading += detourSide_ * 1.25;
  }
  const Vec3 dir = forwardOf(heading);
  const Path path = speed > 0 ? probe(dir.x, dir.z, careful) : Path::Clear;
  bool ok = true;
  if (path == Path::Blocked || path == Path::Danger) {
    blocked_ += dt;
    ok = path == Path::Blocked && detour_ > 0;
    if (blocked_ > .15 && detour_ <= 0) {
      Random& r = level_.random();
      detourSide_ = r.chance(.5) ? 1 : -1;
      detour_ = r.range(.4, .9);
      heading_ = heading + detourSide_ * r.range(1.4, 2.6);
      blocked_ = 0;
    }
  } else {
    blocked_ = 0;
  }
  const bool swimming = fluid_ != Fluid::None;
  if ((path == Path::Hop || (swimming && (body_.hitX || body_.hitZ))) && (body_.onGround || swimming)) velocity_.y = swimming ? 5.4 : 8.3;
  const double s = ok ? speed * (swimming ? .6 : 1) : 0, k = approach(body_.onGround ? 9 : 5, dt);
  velocity_.x += (dir.x * s - velocity_.x) * k;
  velocity_.z += (dir.z * s - velocity_.z) * k;
  turn(heading, 7, dt);
  return ok;
}

// ───────────────────────── 感知與攻擊 ─────────────────────────

bool Mob::seesPlayer(double dt) {
  sightTime_ -= dt;
  if (sightTime_ > 0) return sees_;
  sightTime_ = .35;
  const Vec3 eye = body_.pos + Vec3{0, spec_.eyeHeight > 0 ? spec_.eyeHeight : body_.height * .8, 0};
  const Vec3 target = player().pos() + Vec3{0, 1.3, 0};
  return sees_ = (target - eye).length() < 26 && level_.physics().canSee(eye, target);
}

bool Mob::melee(double dt, double reach, DamageCause cause) {
  Player& p = player();
  const double flat = horizontalDistanceTo(p.pos()), rise = std::abs(p.pos().y - body_.pos.y);
  if (strike_ > 0) {
    strike_ -= dt;
    if (strike_ <= 0) {
      if (flat < reach + .55 && rise < 1.9 && p.alive()) p.hurt({spec_.damage, cause, forwardOf(headingTo(p.pos()))});
      cooldown_ = 1.05;
    }
    return true;
  }
  if (cooldown_ > 0 || flat >= reach || rise >= 1.7) return false;
  strike_ = .3;
  level_.audio().playAt(Sound::Swing, center(), {.5});
  return true;
}

void Mob::onAttack(Player& attacker, const Vec3& direction) {
  const ItemStack& held = attacker.held();
  const ToolInfo* tool = held ? held.item->tool() : nullptr;
  const Vec3 push = Vec3{direction.x, 0, direction.z}.normalized() * (attacker.sprinting() ? 1.35 : 1);
  hurt({attacker.attackDamage(), tool && tool->type == ToolType::Pick ? DamageCause::Pick : DamageCause::Attack, push});
}

bool Mob::hurt(const Damage& d) {
  if (removed() || hurtTime_ > .18) return false;
  health_ -= damageTaken(d);
  hurtTime_ = .42;
  const double weight = spec_.halfWidth > .6 ? .45 : 1;  // 大型動物不容易被推動
  velocity_.x += d.push.x * 6.4 * weight;
  velocity_.z += d.push.z * 6.4 * weight;
  if (body_.onGround && d.push.length() > .01) velocity_.y = 4.2 * weight + 1;
  detour_ = 0;
  onInjured(d);
  level_.audio().playAt(hostile() ? Sound::HitFoe : Sound::Hit, center());
  if (health_ <= 0) die(false);
  else speak(1.18);
  return true;
}

void Mob::die(bool quietly) {
  if (removed()) return;
  remove();
  health_ = 0;
  onDeath();
  if (quietly) return;
  speak(.8);
  if (dropsLoot()) {
    Random& r = level_.random();
    for (const DropRule& rule : spec_.drops) {
      if (!r.chance(rule.chance)) continue;
      if (const int n = r.between(rule.min, rule.max)) level_.entities().dropItem(body_.pos + Vec3{0, .4, 0}, ItemRegistry::get().stack(rule.item, n));
    }
  }
  level_.report({GameEvent::Type::Defeated, spec_.key});
}

// ───────────────────────── 繪製與存檔 ─────────────────────────

void Mob::draw(EntityPainter& painter) const {
  Shade s = shade();
  s.glow = glowBoost();
  painter.model(painter.place(body_.pos, yaw_, modelScale(), bodyPitch(), bodyRoll()), model(), pose(), s);
}

void Mob::save(ByteWriter& out) const {
  out.put(spec_.key);
  out.put(body_.pos);
  out.put(yaw_);
  out.put(health_);
}

void Mob::load(ByteReader& in) {  // 種類與位置在建立物件時已讀過
  yaw_ = in.get<double>();
  health_ = std::clamp(in.get<double>(), 1.0, maxHealth_);
}

}  // namespace fy
