#include "entity/Animals.h"

#include "core/Bytes.h"
#include "entity/Models.h"
#include "entity/Player.h"
#include "game/Level.h"

namespace fy {

// ───────────────────────── 數值 ─────────────────────────

const MobSpec& Deer::spec() {
  static const MobSpec s{.key = "deer", .name = "梅花鹿", .halfWidth = .42, .height = 1.35, .health = 12, .walkSpeed = 1.4, .runSpeed = 5.8, .gait = 2.3, .diet = {"yam", "rice", "tealeaf", "aiyu"}, .drops = {{"raw_meat", 1, 2}, {"hide", 1, 2}}, .voice = Sound::Deer, .herdMin = 2, .herdMax = 4};
  return s;
}
const MobSpec& Boar::spec() {
  static const MobSpec s{.key = "boar", .name = "山豬", .halfWidth = .45, .height = .98, .health = 18, .walkSpeed = 1.2, .runSpeed = 5.2, .gait = 3.4, .damage = 3, .diet = {"yam", "mushroom", "coconut", "aiyu"}, .drops = {{"raw_meat", 2, 3}, {"hide", 0, 1}}, .voice = Sound::Boar, .herdMin = 1, .herdMax = 3};
  return s;
}
const MobSpec& Bear::spec() {
  static const MobSpec s{.key = "bear", .name = "台灣黑熊", .halfWidth = .68, .height = 1.6, .health = 46, .walkSpeed = 1, .runSpeed = 5.6, .gait = 1.9, .damage = 7, .diet = {"raw_fish", "roast_fish", "yam", "roast_yam", "aiyu"}, .drops = {{"hide", 1, 2}}, .voice = Sound::Bear};
  return s;
}
const MobSpec& Magpie::spec() {
  static const MobSpec s{.key = "magpie", .name = "台灣藍鵲", .halfWidth = .2, .height = .5, .health = 5, .walkSpeed = 1.1, .runSpeed = 6.8, .gait = 6, .diet = {"rice", "rice_seed", "aiyu"}, .drops = {{"feather", 1, 3}}, .voice = Sound::Bird, .herdMin = 2, .herdMax = 4};
  return s;
}
const MobSpec& SeaTurtle::spec() {
  static const MobSpec s{.key = "turtle", .name = "綠蠵龜", .halfWidth = .45, .height = .42, .health = 22, .walkSpeed = .42, .runSpeed = .7, .gait = 5, .diet = {"seagrass"}, .herdMin = 1, .herdMax = 2};
  return s;
}
const MobSpec& Fish::spec() {
  static const MobSpec s{.key = "fish", .name = "魚", .halfWidth = .16, .height = .3, .health = 3, .walkSpeed = 1.1, .runSpeed = 4, .gait = 5, .drops = {{"raw_fish"}}, .herdMin = 3, .herdMax = 5};
  return s;
}

const Model& Deer::model() const { return models::deer(); }
const Model& Boar::model() const { return models::boar(); }
const Model& Bear::model() const { return models::bear(); }
const Model& Magpie::model() const { return models::magpie(); }
const Model& SeaTurtle::model() const { return models::turtle(); }
const Model& Fish::model() const { return models::fish(variant_); }

// ───────────────────────── 餵食、馴養與繁殖 ─────────────────────────

void Animal::resize() {
  const double s = .5 + .5 * growth_;
  body_.halfWidth = spec().halfWidth * s;
  body_.height = spec().height * s;
}

void Animal::makeBaby(double growth) {
  growth_ = growth;
  resize();
}

void Animal::adopt(const Vec3& home) {
  tame_ = keep_ = true;
  home_ = home;
}

std::optional<Vec3> Animal::homeIfFar() const {
  if (persistent() && horizontalDistanceTo(home_) > 14) return home_;
  return std::nullopt;
}

bool Animal::wantsPlayerFood() const {
  if (playerDistance() > 9 || !player().alive()) return false;
  const auto& diet = spec().diet;
  auto tasty = [&](const ItemStack& s) { return s && std::find(diet.begin(), diet.end(), s.item->key()) != diet.end(); };
  return tasty(player().held()) || tasty(player().held(Hand::Off));
}

bool Animal::onUse(Player& p) {
  if (!p.inUse() || !feed(p.inUse().item->key())) return false;
  p.consumeHeld();
  return true;
}

bool Animal::feed(const std::string& key) {
  const auto& diet = spec().diet;
  if (removed() || std::find(diet.begin(), diet.end(), key) == diet.end()) return false;
  if (tame_ && fed_ > 0 && health_ >= maxHealth_) return false;  // 已經吃飽了
  adopt(body_.pos);
  anger_ = flee_ = 0;
  heal(6);
  fed_ = 40;
  if (!adult()) {
    growth_ = std::min(1.0, growth_ + .15);
    resize();
  }
  showLove();
  level_.audio().playAt(Sound::Eat, center());
  speak(1.1, .6);
  level_.report({GameEvent::Type::Fed, spec().key});
  return true;
}

void Animal::showLove(int count) const {
  Random& r = level_.particles().random();
  for (int i = 0; i < count; i++) {
    Particle p;
    p.pos = body_.pos + Vec3{r.range(-.5, .5), body_.height + r.range(0, .4), r.range(-.5, .5)};
    p.velocity.y = r.range(.5, 1.1);
    p.life = r.range(.8, 1.4);
    p.size = r.range(.05, .09);
    p.color = r.pick({Color(1, .45, .5, .95), Color(1, .7, .75, .95), Color(1, .85, .5, .95)});
    p.emission = .5;
    level_.particles().add(std::move(p));
  }
}

bool Animal::courting(double dt) {
  if (fed_ <= 0 || !adult()) return false;
  Animal* mate = nullptr;
  level_.entities().each<Animal>([&](Animal& o) {
    if (!mate && &o != this && !o.removed() && &o.spec() == &spec() && o.fed_ > 0 && o.adult() && horizontalDistanceTo(o.pos()) < 9) mate = &o;
  });
  if (!mate) return false;
  if (horizontalDistanceTo(mate->pos()) > body_.halfWidth * 2 + .5) {
    walk(dt, headingTo(mate->pos()), spec().walkSpeed * 1.4, true);
    return true;
  }
  fed_ = mate->fed_ = 0;
  if (auto* baby = dynamic_cast<Animal*>(level_.entities().spawnMob(spec().key, (body_.pos + mate->pos()) * .5 + Vec3{0, .1, 0}))) {
    baby->makeBaby();
    baby->adopt(home_);
    baby->showLove();
    level_.report({GameEvent::Type::Born, spec().key});
  }
  level_.audio().playAt(Sound::Pop, center());
  return true;
}

void Animal::onInjured(const Damage& d) {
  if (!d.byPlayer()) return;
  Random& r = level_.random();
  if (fightsBack()) anger_ = 14;
  else flee_ = r.range(4, 6);
  tame_ = false;
  // 膽小的同伴會一起逃跑
  level_.entities().each<Animal>([&](Animal& o) {
    if (&o != this && &o.spec() == &spec() && !o.fightsBack() && horizontalDistanceTo(o.pos()) < 9) o.flee_ = r.range(3, 5);
  });
}

void Animal::think(double dt) {
  fed_ -= dt;
  if (!adult()) {
    growth_ = std::min(1.0, growth_ + dt / 260);
    resize();
  }
  live(dt);
}

void Animal::save(ByteWriter& out) const {
  Mob::save(out);
  out.put(growth_);
  out.put(static_cast<u8>(tame_));
  out.put(home_);
}

void Animal::load(ByteReader& in) {
  Mob::load(in);
  growth_ = std::clamp(in.get<double>(), 0.0, 1.0);
  tame_ = in.get<u8>() != 0;
  home_ = in.vec3();
  keep_ = true;
  resize();
}

// ───────────────────────── 陸生動物 ─────────────────────────

void LandAnimal::live(double dt) {
  Random& r = level_.random();
  Player& p = player();
  const double d = playerDistance(), toPlayer = headingTo(p.pos());
  const double fear = shyness() * (p.crouching() ? .4 : p.sprinting() ? 1.5 : 1);
  bool eating = false;

  if (anger_ > 0 && !p.ignoredByMobs()) {
    anger_ -= dt;
    if (melee(dt, 1.1 + body_.halfWidth, attackCause())) halt(dt);
    else walk(dt, toPlayer, spec().runSpeed, false);
    if (d > 24) anger_ = 0;
  } else if (flee_ > 0) {
    flee_ -= dt;
    walk(dt, toPlayer + kPi + std::sin(id() + age_ * .7) * .5, spec().runSpeed, true);
  } else if (courting(dt)) {
    // 正走向伴侶；比跟著食物走優先，玩家不必先把食物收起來
  } else if (wantsPlayerFood()) {
    if (d > 1.9 + body_.halfWidth) {
      walk(dt, toPlayer, spec().walkSpeed * 1.7, true);
    } else {
      halt(dt);
      turn(toPlayer, 5, dt);
    }
  } else if (fear > 0 && !tame() && !p.ignoredByMobs() && d < fear) {
    flee_ = r.range(2, 3.4);
    speak(1.2);
  } else if (mood_ == Mood::Rest) {
    halt(dt);
    eating = grazes() && moodTime_ > 1.2;
    if (moodTime_ <= 0) {
      mood_ = Mood::Roam;
      moodTime_ = r.range(1.6, 5);
      const auto home = homeIfFar();
      heading_ = home ? headingTo(*home) : r.range(0, kTau);
    }
  } else {
    if (!walk(dt, heading_, spec().walkSpeed, true) || moodTime_ <= 0) {
      mood_ = Mood::Rest;
      moodTime_ = r.range(2, 7);
    }
    if (fluid_ != Fluid::None) moodTime_ = 2;
  }
  graze_ += ((eating ? 1 : 0) - graze_) * approach(3, dt);
  applyPhysics(dt, {.step = .6});
}

Pose LandAnimal::pose() const {
  const double s = std::sin(stride_), a = strideAmount_, step = s * a * .75, t = age_;
  Pose p;
  p["fl"].rx = p["br"].rx = step;
  p["fr"].rx = p["bl"].rx = -step;
  p["body"] = {0, 0, s * a * .03, 0, std::abs(s) * a * .5, 0};
  Joint& head = p["head"];
  head.rx = -headDip() * graze_ + std::sin(t * 1.3 + id()) * .05 + (graze_ > .5 ? std::sin(t * 5) * .06 : 0) + (striking() ? .5 : 0);
  head.ry = std::sin(t * .5 + id()) * .22 * (1 - graze_);
  head.dy = -headDrop() * graze_ + std::abs(s) * a * .4;
  return p;
}

// ───────────────────────── 藍鵲 ─────────────────────────

void Magpie::live(double dt) {
  Random& r = level_.random();
  Player& p = player();
  const bool hungry = wantsPlayerFood();
  if (!flying_ && !hungry && !tame() && !p.ignoredByMobs() && (flee_ > 0 || playerDistance() < 5.5 * (p.crouching() ? .45 : 1))) takeOff();
  if (!flying_ && mood_ == Mood::Roam && r.chance(dt * .05)) takeOff();
  if (flying_) return fly(dt);

  if (hungry) {
    if (playerDistance() > 1.6) walk(dt, headingTo(p.pos()), spec().walkSpeed * 1.6, true);
    else halt(dt);
  } else if (mood_ == Mood::Rest) {
    halt(dt);
    glance_ = std::sin(age_ * 1.7 + id()) > .6 ? .7 : std::sin(age_ * 1.1 + id() * 2) < -.6 ? -.7 : 0;
    if (moodTime_ <= 0) {
      mood_ = Mood::Roam;
      moodTime_ = r.range(.6, 2);
      heading_ = r.range(0, kTau);
    }
  } else {
    walk(dt, heading_, spec().walkSpeed, true);
    if (moodTime_ <= 0) {
      mood_ = Mood::Rest;
      moodTime_ = r.range(1.5, 5);
    }
  }
  if (fluid_ != Fluid::None) takeOff();
  applyPhysics(dt, {.gravity = 12, .step = .6});
}

void Magpie::takeOff() {
  Random& r = level_.random();
  const World& w = level_.world();
  flee_ = 0;
  for (int i = 0; i < 14; i++) {
    const double a = r.range(0, kTau), d = r.range(9, 24);
    const int x = floorInt(body_.pos.x + std::cos(a) * d), z = floorInt(body_.pos.z + std::sin(a) * d);
    if (!w.lit(x, z)) continue;
    const int y = w.topY(x, z);
    if (w.blockAt({x, y, z}).fluid() != Fluid::None || y > body_.pos.y + 26) continue;
    perch_ = {x + .5, y + 1., z + .5};
    flying_ = true;
    airTime_ = 9;
    velocity_.y = 4;
    level_.audio().playAt(Sound::Flap, center(), {.7});
    return;
  }
}

void Magpie::fly(double dt) {
  Random& r = level_.random();
  Vec3 to = perch_ - body_.pos;
  if (to.horizontalLength() > 5) to.y += 3;  // 先飛高再降落
  const Vec3 aim = to.normalized() * spec().runSpeed;
  velocity_ += (aim + Vec3{0, .4, 0} - velocity_) * approach(2.6, dt);
  turn(yawToward(velocity_.x, velocity_.z), 6, dt);
  level_.physics().move(body_, velocity_ * dt);
  if (body_.hitX || body_.hitZ) velocity_.y = 4;
  stride_ += dt * 13;
  airTime_ -= dt;
  landingSpeed_ = 0;
  if (to.horizontalLength() < .5 || airTime_ < 0) {
    flying_ = false;
    velocity_.x *= .3;
    velocity_.z *= .3;
    mood_ = Mood::Rest;
    moodTime_ = r.range(2, 6);
  }
}

Pose Magpie::pose() const {
  const double s = std::sin(stride_), t = age_;
  Pose p;
  if (flying_) {
    const double flap = s * .95;
    p["wl"] = {0, .1, -flap - .1};
    p["wr"] = {0, -.1, flap + .1};
    p["legs"].rx = 1.2;
    p["tail"].rx = .08 + s * .05;
    p["head"].rx = .1;
    return p;
  }
  const double hop = std::abs(std::sin(stride_ * 1.4)) * strideAmount_ * 1.2;
  p["wl"] = {0, -1.2, -.25, .9, hop, 1};
  p["wr"] = {0, 1.2, .25, -.9, hop, 1};
  p["body"] = {.18, 0, 0, 0, hop, 0};
  p["head"] = {std::sin(t * 2.1 + id()) > .82 ? -.7 : 0, glance_, 0, 0, hop, 0};
  p["tail"] = {-.12 + std::sin(t * 2 + id()) * .08, 0, 0, 0, hop, 0};
  p["legs"].dy = hop * .6;
  return p;
}

// ───────────────────────── 綠蠵龜 ─────────────────────────

void SeaTurtle::live(double dt) {
  Random& r = level_.random();
  const World& w = level_.world();
  swimming_ = w.fluidAt(body_.pos + Vec3{0, .2, 0}) != Fluid::None;
  const bool hungry = wantsPlayerFood();
  if (moodTime_ <= 0) {
    moodTime_ = r.range(4, 11);
    heading_ = r.range(0, kTau);
    mood_ = swimming_ || r.chance(.55) ? Mood::Roam : Mood::Rest;
    dive_ = r.range(-.5, .35);
  }
  const double heading = hungry ? headingTo(player().pos()) : heading_;
  if (!swimming_) {
    if (mood_ == Mood::Roam || hungry) walk(dt, heading, spec().walkSpeed, false);
    else halt(dt);
    applyPhysics(dt, {.step = .6});
    return;
  }
  const double k = approach(1.6, dt);
  const Vec3 dir = forwardOf(heading);
  const bool submerged = w.fluidAt(body_.pos + Vec3{0, .7, 0}) != Fluid::None;
  velocity_ += Vec3{dir.x * 1.7 - velocity_.x, (submerged ? dive_ : -.15) - velocity_.y, dir.z * 1.7 - velocity_.z} * k;
  turn(heading, 1.6, dt);
  level_.physics().move(body_, velocity_ * dt, 1.02);
  if (body_.hitX || body_.hitZ) {
    heading_ += r.range(-.6, .6);
    velocity_.y = .9;
  }
  if (body_.hitY) dive_ = .3;
  landingSpeed_ = 0;
  stride_ += dt * 1.6;
  strideAmount_ = 1;
}

Pose SeaTurtle::pose() const {
  const double f = std::sin(stride_) * (swimming_ ? .55 : .3), roll = swimming_ ? std::sin(stride_ + .8) * .5 : 0;
  Pose p;
  p["fl"] = {0, f, roll};
  p["fr"] = {0, -f, -roll};
  p["bl"].ry = -f * .6;
  p["br"].ry = f * .6;
  p["head"].ry = std::sin(age_ * .7 + id()) * .25;
  return p;
}

// ───────────────────────── 魚 ─────────────────────────

void Fish::think(double dt) {
  Random& r = level_.random();
  const World& w = level_.world();
  if (w.fluidAt(body_.pos + Vec3{0, .15, 0}) == Fluid::None) {  // 離開水面
    applyPhysics(dt);
    stranded_ += dt;
    if (body_.onGround && r.chance(dt * 4)) {
      velocity_.y = 3.4;
      velocity_.x = r.range(-1.4, 1.4);
      velocity_.z = r.range(-1.4, 1.4);
      level_.audio().playAt(Sound::Flop, center(), {.4});
    }
    if (stranded_ > 9) die(false);
    return;
  }
  stranded_ = 0;
  if (playerDistance() < 3.6 && !player().ignoredByMobs()) {
    heading_ = headingTo(player().pos()) + kPi + r.range(-.5, .5);
    flee_ = 1;
  } else if (moodTime_ <= 0) {
    moodTime_ = r.range(1.5, 4);
    heading_ += r.range(-1.4, 1.4);
    dive_ = r.range(-.4, .4);
  }
  flee_ = std::max(0.0, flee_ - dt);
  const double speed = flee_ > 0 ? spec().runSpeed : spec().walkSpeed;
  const Vec3 dir = forwardOf(heading_);
  if (w.blockAt(BlockPos::of(body_.pos + dir * .9 + Vec3{0, .15, 0})).fluid() != Fluid::Water) heading_ += (id() & 1 ? 1 : -1) * dt * 9;
  const bool submerged = w.fluidAt(body_.pos + Vec3{0, .75, 0}) != Fluid::None;
  velocity_ += Vec3{dir.x * speed - velocity_.x, (submerged ? dive_ : -.5) - velocity_.y, dir.z * speed - velocity_.z} * approach(3, dt);
  turn(heading_, 6, dt);
  level_.physics().move(body_, velocity_ * dt);
  if (body_.hitY) dive_ = r.range(.05, .4);
  landingSpeed_ = 0;
}

Pose Fish::pose() const {
  Pose p;
  p["tail"].ry = std::sin(age_ * 9 + id()) * .5;
  p["body"].ry = std::sin(age_ * 9 + id() + 1.2) * .1;
  return p;
}

}  // namespace fy
