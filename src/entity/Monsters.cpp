#include "entity/Monsters.h"

#include "entity/Models.h"
#include "entity/Player.h"
#include "entity/Things.h"
#include "game/Level.h"

namespace fy {

const MobSpec& Wraith::spec() {
  static const MobSpec s{.key = "wraith", .name = "霧魅", .halfWidth = .32, .height = 1.85, .health = 20, .walkSpeed = 1.2, .runSpeed = 3.7, .gait = 1.4, .damage = 3, .eyeHeight = 1.6, .drops = {{"mist", 0, 2}}, .voice = Sound::Wraith};
  return s;
}
const MobSpec& RockCrab::spec() {
  static const MobSpec s{.key = "crab", .name = "岩蟹", .halfWidth = .46, .height = .72, .health = 24, .walkSpeed = .9, .runSpeed = 3.4, .gait = 5, .damage = 4, .eyeHeight = .6, .drops = {{"crab", 1, 2}}, .voice = Sound::Crab};
  return s;
}
const MobSpec& Wisp::spec() {
  static const MobSpec s{.key = "wisp", .name = "燐火", .halfWidth = .24, .height = .6, .health = 12, .walkSpeed = 1, .runSpeed = 3, .gait = 1, .damage = 4, .eyeHeight = .3, .drops = {{"glow", 1, 2}}, .voice = Sound::Wisp};
  return s;
}

const Model& Wraith::model() const { return models::wraith(); }
const Model& RockCrab::model() const { return models::crab(); }
const Model& Wisp::model() const { return models::wisp(); }

// ───────────────────────── 共同行為 ─────────────────────────

void Monster::think(double dt) {
  if (playerDistance() > 62 || (!level_.config().monsters && age_ > 1)) return remove();
  alert_ = std::max(0.0, alert_ - dt);
  prowl(dt);
}

void Monster::onInjured(const Damage& d) {
  if (d.byPlayer()) alert_ = 12;
}

bool Monster::canHunt() const { return !player().ignoredByMobs() && playerDistance() < senseRange(); }

void Monster::loiter(double dt, double restMin, double restMax, double roamMin, double roamMax) {
  Random& r = level_.random();
  if (mood_ == Mood::Rest) {
    halt(dt);
    if (moodTime_ <= 0) {
      mood_ = Mood::Roam;
      moodTime_ = r.range(roamMin, roamMax);
      heading_ = r.range(0, kTau);
    }
    return;
  }
  walk(dt, heading_, spec().walkSpeed, true);
  if (moodTime_ <= 0) {
    mood_ = Mood::Rest;
    moodTime_ = r.range(restMin, restMax);
  }
}

// ───────────────────────── 霧魅 ─────────────────────────

double Wraith::senseRange() const { return player().carries("amulet") ? 9 : 24; }

bool Wraith::wither(double dt) {
  const World& w = level_.world();
  const int l = w.light(blockPos().up(body_.pos.y - std::floor(body_.pos.y) > .5 ? 1 : 0));
  const bool sun = (l >> 4) > 9 && level_.environment().day > .42;
  if (!sun && !level_.sanctuaryAt(body_.pos) && !((l & 15) > 11 && age_ > 2)) return false;
  Random& r = level_.random();
  withering_ += dt * (sun ? 1 : .7);
  if (r.chance(dt * 12)) level_.particles().puff(body_.pos + Vec3{0, 1, 0}, {.78, .82, .96}, 1, {.radius = .7, .up = 1, .size = .22});
  if (withering_ <= 1) return false;
  withering_ = 0;
  health_ -= 5;
  hurtTime_ = .3;
  if (health_ > 0) return false;
  die(true);
  return true;
}

void Wraith::prowl(double dt) {
  if (wither(dt)) return;
  Random& r = level_.random();
  const bool hunting = canHunt() && (seesPlayer(dt) || alert_ > 0 || playerDistance() < 5);
  if (lastSawPlayer() && canHunt()) alert_ = 5;

  if (dash_ > 0) {
    dash_ -= dt;
    if (r.chance(dt * 40)) level_.particles().puff(body_.pos + Vec3{0, 1, 0}, {.75, .8, .96}, 1, {.radius = .5, .size = .26});
  } else if (hunting) {
    hunt(dt);
  } else {
    loiter(dt, 1, 4, 2, 5);
  }

  if (r.chance(dt * 5)) {  // 腳邊飄散的霧氣
    Particle p;
    p.pos = body_.pos + Vec3{r.range(-.4, .4), r.range(.1, .7), r.range(-.4, .4)};
    p.velocity.y = r.range(-.1, .15);
    p.life = r.range(1, 1.8);
    p.size = r.range(.16, .3);
    p.color = {.66, .7, .88, .3};
    p.grow = .8;
    level_.particles().add(std::move(p));
  }
  applyPhysics(dt, {.gravity = 15, .step = .6});
  landingSpeed_ = 0;
}

void Wraith::hunt(double dt) {
  Random& r = level_.random();
  const World& w = level_.world();
  Player& p = player();
  const double d = playerDistance(), toPlayer = headingTo(p.pos());
  const double keepAway = p.heldGlow() > 10 ? 5.2 : 0;  // 不敢靠近拿著火光的人
  const Vec3 ahead = body_.pos + forwardOf(toPlayer) * 1.2 + Vec3{0, .5, 0};
  const int here = w.light(BlockPos::of(body_.pos + Vec3{0, .5, 0})) & 15, there = w.light(BlockPos::of(ahead)) & 15;
  const bool tooBright = there > 9 && here <= there;

  if ((tooBright || d < keepAway) && d > 1.5) {
    if (d < keepAway - .6) walk(dt, toPlayer + kPi, spec().runSpeed * .8, true);
    else walk(dt, toPlayer + orbit_ * 1.5, spec().walkSpeed, true);  // 在光的邊緣徘徊
    yaw_ = toPlayer;
  } else if (melee(dt, 1.55, DamageCause::Wraith)) {
    halt(dt);
    turn(toPlayer, 9, dt);
  } else {
    walk(dt, toPlayer, spec().runSpeed, false);
    if (d > 5 && d < 13 && lastSawPlayer() && cooldown_ < -2.5 && r.chance(dt * .5)) {
      cooldown_ = .4;
      dash_ = .42;
      velocity_ = forwardOf(toPlayer) * 13 + Vec3{0, 3, 0};
      orbit_ = r.chance(.5) ? 1 : -1;
      level_.audio().playAt(Sound::Dash, center());
    }
  }
}

Pose Wraith::pose() const {
  const double t = age_, a = strideAmount_, hover = std::sin(t * 1.9 + id()) * .9;
  const double reach = striking() ? 1.9 : alert_ > 0 ? .95 : .18;
  Pose p;
  p["hood"] = {.08 + std::sin(t * 1.1) * .05, std::sin(t * .8 + id()) * .16, 0, 0, hover, 0};
  p["torso"] = {.05, 0, 0, 0, hover, 0};
  p["w1"] = {.25 + std::sin(t * 2.3) * .25 + a * .4, 0, .06, 0, hover, 0};
  p["w2"] = {.3 + std::sin(t * 2 + 1) * .25 + a * .4, 0, 0, 0, hover, 0};
  p["w3"] = {.25 + std::sin(t * 2.6 + 2) * .25 + a * .4, 0, -.06, 0, hover, 0};
  p["al"] = {reach + std::sin(t * 1.7) * .1, 0, .08, 0, hover, 0};
  p["ar"] = {reach + std::sin(t * 1.7 + 1.4) * .1, 0, -.08, 0, hover, 0};
  return p;
}

// ───────────────────────── 岩蟹 ─────────────────────────

double RockCrab::damageTaken(const Damage& d) const { return d.amount * (d.cause == DamageCause::Pick ? 1.7 : .75); }

void RockCrab::prowl(double dt) {
  Player& p = player();
  const double d = playerDistance();
  if (!p.ignoredByMobs() && d < 13 && (p.noise() > .25 || d < 2.2)) alert_ = 5;
  if (alert_ > 0 && canHunt()) {
    const double toPlayer = headingTo(p.pos());
    if (melee(dt, 1.5, DamageCause::Crab)) {
      halt(dt);
      turn(toPlayer, 10, dt);
    } else {
      const double facing = yaw_;  // 側著身體橫行
      walk(dt, toPlayer, spec().runSpeed, false);
      yaw_ = facing;
      turn(toPlayer + (d > 3 ? (id() & 1 ? 1.35 : -1.35) : 0), 6, dt);
    }
  } else {
    const double facing = yaw_;
    const bool roaming = mood_ == Mood::Roam;
    loiter(dt, 2, 5, 1.5, 4);
    if (roaming) {
      yaw_ = facing;
      turn(heading_ + 1.5, 4, dt);
    }
  }
  applyPhysics(dt, {.step = 1.02, .buoyancy = -1});
}

Pose RockCrab::pose() const {
  auto swing = [this](int i) { return std::sin(stride_ * 1.3 + i * 2.1) * .35 * strideAmount_; };
  const double t = age_, claw = striking() ? .9 : std::sin(t * 1.6 + id()) * .08 + (alert_ > 0 ? .35 : 0), rock = std::sin(stride_ * 1.3);
  Pose p;
  p["l1"] = {0, swing(0) - .3, swing(1) * .5};
  p["l2"] = {0, swing(1), swing(2) * .5};
  p["l3"] = {0, swing(2) + .3, swing(0) * .5};
  p["r1"] = {0, swing(1) + .3, swing(2) * .5};
  p["r2"] = {0, swing(2), swing(0) * .5};
  p["r3"] = {0, swing(0) - .3, swing(1) * .5};
  p["cl"] = {claw, .18, 0};
  p["cr"] = {claw, -.18, 0};
  p["shell"] = {0, 0, rock * .04 * strideAmount_, 0, std::abs(rock) * strideAmount_ * .4, 0};
  p["eyes"].rx = std::sin(t * 2 + id()) * .1;
  return p;
}

// ───────────────────────── 燐火 ─────────────────────────

void Wisp::prowl(double dt) {
  Random& r = level_.random();
  if (level_.sanctuaryAt(body_.pos)) return die(true);
  Player& p = player();
  const double d = playerDistance(), bob = std::sin(age_ * 2.1 + id()) * .5;
  const bool hunting = canHunt() && (seesPlayer(dt) || alert_ > 0);
  if (lastSawPlayer() && canHunt()) alert_ = 4;

  Vec3 want;
  if (hunting) {
    const double a = headingTo(p.pos()), approachSign = d > 9 ? 1 : d < 5.5 ? -1 : 0, strafe = std::sin(age_ * .6 + id()) > 0 ? -.7 : .7;
    want = (forwardOf(a) * approachSign + rightOf(a) * strafe) * spec().runSpeed;
    want.y = (p.pos().y + 1.9 - body_.pos.y) * 1.1 + bob;
    turn(a, 6, dt);
    if (lastSawPlayer() && cooldown_ <= 0) {
      charge_ += dt;
      if (charge_ > .75) shoot();
    } else {
      charge_ = 0;
    }
  } else {
    charge_ = 0;
    if (moodTime_ <= 0) {
      moodTime_ = r.range(2, 5);
      heading_ = r.range(0, kTau);
    }
    const auto ground = level_.physics().raycast(body_.pos + Vec3{0, .3, 0}, {0, -1, 0}, 8);
    const double above = body_.pos.y - 1.4 - (ground ? ground->point.y : body_.pos.y - 4);
    want = forwardOf(heading_) * .8;
    want.y = -above * .8 + bob;
    turn(heading_, 2, dt);
  }
  want.y = std::clamp(want.y, -3.0, 3.0);
  velocity_ += (want - velocity_) * approach(2.4, dt);
  level_.physics().move(body_, velocity_ * dt);
  if (body_.hitX || body_.hitZ) {
    heading_ = r.range(0, kTau);
    velocity_.y += 1.2;
  }
  landingSpeed_ = 0;
  if (level_.world().fluidAt(body_.pos + Vec3{0, .2, 0}) == Fluid::Water) {
    level_.audio().playAt(Sound::Fizz, center());
    return die(false);
  }
  if (r.chance(dt * 14)) {
    Particle s;
    s.pos = body_.pos + Vec3{r.range(-.25, .25), .5, r.range(-.25, .25)};
    s.velocity.y = r.range(.3, .9);
    s.life = r.range(.4, .8);
    s.size = r.range(.04, .08);
    s.color = {.45, 1, .85, .9};
    s.emission = 1.6;
    level_.particles().add(std::move(s));
  }
}

void Wisp::shoot() {
  Random& r = level_.random();
  Player& p = player();
  charge_ = 0;
  cooldown_ = r.range(2, 3.2);
  const Vec3 from = body_.pos + Vec3{0, .4, 0};
  const Vec3 target = p.pos() + Vec3{0, 1.2, 0} + Vec3{p.velocity().x, 0, p.velocity().z} * .22;  // 稍微預判走向
  const Vec3 dir = (target - from).normalized();
  level_.entities().spawn<Fireball>(from + dir * .5, dir * 11);
  level_.audio().playAt(Sound::Spit, from);
}

void Wisp::onDeath() { level_.particles().puff(center(), {.4, 1, .85}, 18, {.speed = 1.4, .radius = .6, .life = 1, .size = .2, .emission = 1}); }

void Wisp::draw(EntityPainter& painter) const {
  Mob::draw(painter);
  painter.light(body_.pos + Vec3{0, .5, 0}, 6.5 + charge_ * 3);
}

Pose Wisp::pose() const {
  const double t = age_;
  Pose p;
  p["core"] = {0, std::sin(t * 1.2) * .3, std::sin(t * 1.7) * .12, 0, std::sin(t * 2.4) * .5, 0};
  p["ring"] = {0, t * 2.2, std::sin(t) * .2};
  p["ring2"].ry = -t * 3.1;
  return p;
}

}  // namespace fy
