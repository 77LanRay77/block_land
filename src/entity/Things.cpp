#include "entity/Things.h"

#include "core/Bytes.h"
#include "entity/Models.h"
#include "entity/Monsters.h"
#include "entity/Player.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"
#include "item/ItemTypes.h"

namespace fy {

// ───────────────────────── 掉落物 ─────────────────────────

ItemEntity::ItemEntity(Level& level, const Vec3& pos, const ItemStack& stack, const Vec3& velocity, double pickupDelay) : Entity(level, pos, .12, .24), stack_(stack), wait_(pickupDelay), spin_(level.random().range(0, 6)) { velocity_ = velocity; }

bool ItemEntity::absorb(const ItemStack& more) {
  if (removed() || !stacksWith(stack_, more) || stack_.count + more.count > stack_.item->maxStack()) return false;
  stack_.count += more.count;
  age_ = std::min(age_, 5.0);
  return true;
}

void ItemEntity::update(double dt) {
  if (age_ > 420) return remove();
  wait_ -= dt;
  Player& p = level_.player();
  const Vec3 to = p.pos() + Vec3{0, .7, 0} - body_.pos;
  const double d = to.length();
  if (wait_ <= 0 && p.alive() && d < 2.3 && p.canTake(*stack_.item)) {  // 被吸向玩家
    velocity_ += (to * (9 / std::max(.6, d)) - velocity_) * approach(9, dt);
    body_.pos += velocity_ * dt;
    if (d >= .85) return;
    const int left = p.take(stack_);
    if (left < stack_.count) level_.audio().play(Sound::Pickup, {.5, level_.random().range(.9, 1.25)});
    stack_.count = left;
    if (left <= 0) remove();
    return;
  }
  applyPhysics(dt, {.gravity = kGravity, .buoyancy = .7, .waterline = .5});
  slowDown(body_.onGround ? 9 : kAirDrag, dt);
  if (fluid_ == Fluid::Lava) {
    remove();
    level_.particles().puff(body_.pos + Vec3{0, .2, 0}, {.3, .28, .28}, 5);
    level_.audio().playAt(Sound::Fizz, body_.pos, {.4});
  }
}

void ItemEntity::draw(EntityPainter& painter) const {
  const double bob = .16 + std::sin(age_ * 2.4 + spin_) * .05, yaw = age_ * 1.3 + spin_;
  const int copies = stack_.count > 24 ? 3 : stack_.count > 1 ? 2 : 1;
  for (int i = 0; i < copies; i++) {
    const double o = i * .09;
    const Vec3 at = body_.pos + Vec3{o, bob + o * .6, o * .5};
    if (stack_.item->block()) painter.block(stack_.item->block(), at + Vec3{0, .06, 0}, yaw, .27, shade());
    else painter.boxes(painter.place(at + Vec3{0, .1, 0}, yaw, .025).then(0, 0, 0, 0, 0, stack_.item->tilt().z), stack_.item->model(), shade());
  }
}

void ItemEntity::save(ByteWriter& out) const {
  out.put(body_.pos);
  saveStack(out, stack_);
}

// ───────────────────────── 落下的沙石 ─────────────────────────

FallingBlockEntity::FallingBlockEntity(Level& level, BlockPos p, BlockId block) : Entity(level, {p.x + .5, double(p.y), p.z + .5}, .48, .98), block_(block) {}

void FallingBlockEntity::update(double dt) {
  velocity_.y = std::max(-34.0, velocity_.y - 24 * dt);
  level_.physics().move(body_, {0, velocity_.y * dt, 0});
  if (!body_.onGround && age_ < 20) return;
  remove();
  World& w = level_.world();
  const BlockPos p = BlockPos::of(body_.pos + Vec3{0, .2, 0});
  if (w.blockAt(p).replaceable()) {
    w.set(p, block_);
    level_.audio().playBlock(BlockSound::Place, blockOf(block_).props().sound, p.center());
  } else {
    level_.entities().dropFromBlock(p, blockOf(block_).drops(nullptr, level_.random()));
  }
}

void FallingBlockEntity::draw(EntityPainter& painter) const { painter.block(block_, body_.pos + Vec3{0, .5, 0}, 0, 1, shade()); }

// ───────────────────────── 投射物 ─────────────────────────

Projectile::Projectile(Level& level, const Vec3& pos, const Vec3& velocity) : Entity(level, pos, .1, .1) {
  velocity_ = velocity;
  aim();
}

void Projectile::aim() {
  yaw_ = yawToward(velocity_.x, velocity_.z);
  pitch_ = std::asin(std::clamp(velocity_.y / std::max(1e-6, velocity_.length()), -1.0, 1.0));
}

void Arrow::rest() {
  Player& p = level_.player();
  if (level_.world().get(*stuckIn_) == block::air) {  // 插著的方塊被挖掉了
    stuckIn_.reset();
    velocity_ = {};
    return;
  }
  if (age_ > 60) return remove();
  const Item& arrow = ItemRegistry::get()["arrow"];
  if ((p.pos() + Vec3{0, .8, 0} - body_.pos).length() < 1.5 && p.alive() && p.canTake(arrow)) {
    p.take({&arrow, 1});
    level_.audio().play(Sound::Pickup, {.5});
    remove();
  }
}

void Arrow::update(double dt) {
  if (stuckIn_) return rest();
  velocity_.y -= 13 * dt;
  const double speed = std::max(1e-6, velocity_.length()), travel = speed * dt;
  const Vec3 dir = velocity_ * (1 / speed);
  const auto wall = level_.physics().raycast(body_.pos, dir, travel + .1);
  const auto mob = level_.entities().pick(body_.pos, dir, wall ? wall->distance : travel + .1, .12, [](const Entity& e) { return dynamic_cast<const Mob*>(&e) != nullptr; });
  if (mob) {
    static_cast<Mob*>(mob->entity)->hurt({damage_ * std::min(1.3, speed / 26), stray_ ? DamageCause::Trap : DamageCause::Arrow, Vec3{dir.x, 0, dir.z} * .7});
    level_.audio().playAt(Sound::ArrowHit, body_.pos);
    return remove();
  }
  if (Player& p = level_.player(); stray_ && p.alive() && p.hitBy(body_.pos, dir, wall ? wall->distance : travel + .1, .1)) {
    p.hurt({damage_ * std::min(1.3, speed / 26), DamageCause::Trap, Vec3{dir.x, 0, dir.z} * .7});
    level_.audio().playAt(Sound::ArrowHit, body_.pos);
    return remove();
  }
  if (wall) {
    body_.pos = wall->point - dir * .12;
    stuckIn_ = wall->pos;
    age_ = 0;
    level_.audio().playAt(Sound::ArrowHit, body_.pos);
    return;
  }
  body_.pos += velocity_ * dt;
  aim();
  if (level_.world().fluidAt(body_.pos) != Fluid::None) velocity_ *= 1 - approach(3, dt);
  if (age_ > 40) remove();
}

void Arrow::draw(EntityPainter& painter) const { painter.boxes(painter.place(body_.pos, yaw_, 1 / 22.0, pitch_), models::arrow(), shade()); }

void Fireball::update(double dt) {
  const double speed = velocity_.length();
  const Vec3 dir = velocity_ * (1 / speed);
  const auto wall = level_.physics().raycast(body_.pos, dir, speed * dt + .1);
  body_.pos += velocity_ * dt;
  Particles& fx = level_.particles();
  Random& r = fx.random();
  if (r.chance(dt * 40)) {
    Particle p;
    p.pos = body_.pos;
    p.velocity = {r.range(-.4, .4), r.range(-.2, .5), r.range(-.4, .4)};
    p.life = r.range(.3, .6);
    p.size = r.range(.05, .1);
    p.color = {.4, 1, .82, .9};
    p.emission = 1.8;
    fx.add(std::move(p));
  }
  Player& p = level_.player();
  const bool struck = p.alive() && p.hitBy(body_.pos - velocity_ * dt, dir, speed * dt, .2).has_value();
  if (struck) p.hurt({Wisp::spec().damage, DamageCause::Wisp, Vec3{dir.x, 0, dir.z} * .8});
  if (!struck && !wall && age_ < 4 && level_.world().fluidAt(body_.pos) == Fluid::None) return;
  remove();
  fx.puff(body_.pos, {.4, 1, .82}, 14, {.speed = 2.2, .life = .5, .size = .1, .emission = 1.6});
  level_.audio().playAt(Sound::Fizz, body_.pos, {.5});
}

void Fireball::draw(EntityPainter& painter) const {
  painter.boxes(painter.place(body_.pos, yaw_, 1 / 16.0, pitch_, age_ * 9), models::fireball(), {1, 1});
  painter.light(body_.pos, 6);
}

// ───────────────────────── 火藥 ─────────────────────────

PrimedCracker::PrimedCracker(Level& level, const Vec3& pos, double fuse, const Vec3& velocity) : Entity(level, pos, .38, .86), fuse_(fuse) { velocity_ = velocity; }

void PrimedCracker::update(double dt) {
  applyPhysics(dt, {.gravity = 20});
  slowDown(8, dt);
  fuse_ -= dt;
  Particles& fx = level_.particles();
  Random& r = fx.random();
  if (r.chance(dt * 34)) {  // 引信的火花
    Particle p;
    p.pos = body_.pos + Vec3{r.range(-.06, .06), .98, r.range(-.06, .06)};
    p.velocity = {r.range(-.7, .7), r.range(.8, 2.2), r.range(-.7, .7)};
    p.life = r.range(.2, .45);
    p.size = r.range(.03, .05);
    p.color = {1, .8, .35};
    p.emission = 2.4;
    p.gravity = 5;
    fx.add(std::move(p));
  }
  if (fuse_ > 0) return;
  remove();
  level_.explode(body_.pos + Vec3{0, .4, 0}, 3.5, 26);
}

void PrimedCracker::draw(EntityPainter& painter) const {
  const double swell = 1 + std::max(0.0, .25 - fuse_) * .5;
  const bool flash = std::sin(fuse_ * fuse_ * 9) > 0;
  painter.block(block::cracker, body_.pos + Vec3{0, .5 * swell, 0}, yaw_, swell, flash ? Shade{1, 1} : shade());
  painter.light(body_.pos + Vec3{0, 1, 0}, 5);
}

Rocket::Rocket(Level& level, const Vec3& pos, const Vec3& velocity, double fuse) : Entity(level, pos, .12, .5), fuse_(fuse) { velocity_ = velocity; }

void Rocket::update(double dt) {
  velocity_.y = std::min(24.0, velocity_.y + 26 * dt);
  body_.pos += velocity_ * dt;
  Particles& fx = level_.particles();
  Random& r = fx.random();
  if (r.chance(dt * 110)) {
    Particle p;
    p.pos = body_.pos - Vec3{0, .3, 0};
    p.velocity = {r.range(-.5, .5), r.range(-3, -1), r.range(-.5, .5)};
    p.life = r.range(.4, .8);
    p.size = r.range(.05, .1);
    p.color = {1, .78, .4};
    p.emission = 2.4;
    p.light = 0xF0;
    fx.add(std::move(p));
  }
  if (age_ < fuse_ && !level_.world().blockAt(BlockPos::of(body_.pos + Vec3{0, .4, 0})).solid()) return;
  remove();
  burst();
}

// 煙火花樣：圓、環、五瓣梅、垂柳
void Rocket::burst() {
  enum { Sphere, Ring, Plum, Willow };
  const std::vector<Color> palette = {{1, .32, .26}, {1, .78, .3}, {.36, .95, .72}, {.45, .66, 1}, {1, .5, .78}, {.95, .95, 1}};
  Particles& fx = level_.particles();
  Random& r = fx.random();
  const Color a = r.pick(palette), b = r.pick(palette);
  const int shape = r.below(4);
  const double turn = r.range(0, 6), tilt = r.range(-.6, .6);
  constexpr int kSparks = 130, kTail = 4;  // 每道火花由前到後排成一小串，看起來像拖著尾巴
  level_.flash(body_.pos, 40, .7);
  for (int i = 0; i < kSparks; i++) {
    const double u = r.range(-1, 1), th = r.range(0, kTau), q = std::sqrt(1 - u * u), t = double(i) / kSparks * kTau;
    Vec3 dir{q * std::cos(th), u, q * std::sin(th)};
    double speed = r.range(17, 19.5);
    Color color = i & 1 ? a : b;
    if (shape == Ring) {
      dir = {std::cos(t), std::sin(t + turn) * tilt, std::sin(t)};
      speed = i % 3 ? 20 : 11;
    } else if (shape == Plum) {
      dir = {std::cos(t) * std::cos(turn), std::sin(t), std::cos(t) * std::sin(turn)};
      speed = 12 + 9 * std::abs(std::cos(t * 2.5));
      if (i % 5 == 0) {  // 花蕊
        speed = 3.6;
        color = palette[1];
      }
    } else if (shape == Willow) {
      speed = r.range(13, 21);
    }
    const double life = shape == Willow ? r.range(2.4, 3.4) : r.range(1.5, 2.3), size = r.range(.24, .32);
    for (int k = 0; k < kTail; k++) {
      Particle p;
      p.pos = body_.pos;
      p.velocity = dir * (speed * (1 - k * .055)) + Vec3{0, 1.5, 0};
      p.life = life * (1 - k * .13);
      p.size = size * (1 - k * .2);
      p.color = color;
      p.emission = 2.5 - k * .45;
      p.gravity = shape == Willow ? 5.5 : 3.2;
      p.drag = 1.7;
      p.grow = -.6;
      p.light = 0xF0;
      fx.add(std::move(p));
    }
  }
  level_.audio().playAt(Sound::Burst, body_.pos, {.range = 160});
  level_.report({GameEvent::Type::Firework});
}

void Rocket::draw(EntityPainter& painter) const {
  painter.boxes(painter.place(body_.pos, yaw_), models::rocket(), {1, 1});
  painter.light(body_.pos, 7);
}

// ───────────────────────── 天燈 ─────────────────────────

SkyLantern::SkyLantern(Level& level, const Vec3& pos, double yaw) : Entity(level, pos, .35, 1) { yaw_ = yaw; }

void SkyLantern::update(double dt) {
  velocity_.y += ((age_ < .6 ? .5 : 1.25) - velocity_.y) * approach(1, dt);
  velocity_.x += (std::sin(age_ * .23 + id()) * .7 + .45 - velocity_.x) * dt * .4;
  velocity_.z += (std::cos(age_ * .19 + id() * 2) * .6 - velocity_.z) * dt * .4;
  body_.pos.x += velocity_.x * dt;
  body_.pos.z += velocity_.z * dt;
  const double y = body_.pos.y + velocity_.y * dt;
  if (!level_.world().blockAt(BlockPos::of({body_.pos.x, y + .7, body_.pos.z})).solid()) body_.pos.y = y;
  yaw_ += dt * .15;
  if (age_ > 110 || body_.pos.y > 230) remove();
}

void SkyLantern::draw(EntityPainter& painter) const {
  painter.boxes(painter.place(body_.pos + Vec3{0, .55, 0}, yaw_, .068, std::sin(age_ * 1.1) * .05, std::cos(age_ * .9) * .05), skyLanternModel(), {1, 1, 0, .8 + .2 * std::sin(age_ * 7 + id())});
  painter.light(body_.pos, 9);
}

// ───────────────────────── 竹筏 ─────────────────────────

Raft::Raft(Level& level, const Vec3& pos, double yaw) : Entity(level, pos, .82, .32) { yaw_ = yaw; }

std::optional<double> Raft::waterLevel() const {
  const World& w = level_.world();
  for (int i = 1; i >= -1; i--) {
    const BlockPos p{floorInt(body_.pos.x), floorInt(body_.pos.y + .25) + i, floorInt(body_.pos.z)};
    const Fluid f = w.blockAt(p).fluid();
    if (f == Fluid::Water || f == Fluid::Spring) return p.y + .82;
  }
  return std::nullopt;
}

void Raft::steer(double forward, double turn, bool hurry) {
  wantForward_ = forward;
  wantTurn_ = turn;
  hurry_ = hurry;
}

void Raft::update(double dt) {
  const auto surface = waterLevel();
  const bool ridden = level_.player().vehicle() == this;
  Random& r = level_.random();
  if (ridden) {
    turn_ += (-wantTurn_ * 1.7 - turn_) * approach(4, dt);
    const double thrust = surface ? 7.4 * std::max(-.45, wantForward_) * (hurry_ ? 1.25 : 1) : wantForward_ * .8;
    velocity_ += forwardOf(yaw_) * (thrust * dt);
    row_ += dt * std::abs(wantForward_) * 3.2;
    if (const int strokes = static_cast<int>(row_ / kPi); surface && wantForward_ != 0 && strokes != strokes_) {
      strokes_ = strokes;
      level_.audio().playAt(Sound::Row, body_.pos, {.6});
    }
  } else {
    turn_ *= std::max(0.0, 1 - dt * 3);
  }
  yaw_ += turn_ * dt;

  if (surface) {
    const double target = *surface + std::sin(age_ * 1.6 + id()) * .035 - .1;
    velocity_.y += ((target - body_.pos.y) * 16 - velocity_.y * 4) * dt;
    const Vec3 right = rightOf(yaw_);
    const double drift = (velocity_.x * right.x + velocity_.z * right.z) * approach(2.4, dt);  // 筏身不容易橫移
    velocity_.x -= right.x * drift;
    velocity_.z -= right.z * drift;
    slowDown(.95, dt);
  } else {
    velocity_.y -= 22 * dt;
    if (body_.onGround) slowDown(8, dt);
  }
  const double speed = velocity_.horizontalLength();
  level_.physics().move(body_, velocity_ * dt);
  if (body_.hitY) velocity_.y = 0;
  if (body_.hitX) velocity_.x *= -.25;
  if (body_.hitZ) velocity_.z *= -.25;

  if (surface && speed > 1.6 && r.chance(dt * speed * 5)) {  // 船尾的浪花
    const Vec3 stern = body_.pos - forwardOf(yaw_);
    Particle p;
    p.pos = {stern.x + r.range(-.6, .6), *surface + .03, stern.z + r.range(-.6, .6)};
    p.velocity.y = r.range(.2, .7);
    p.life = r.range(.5, 1);
    p.size = r.range(.06, .13);
    p.color = {.86, .96, 1, .6};
    p.grow = 1;
    p.gravity = 1.6;
    level_.particles().add(std::move(p));
  }
}

bool Raft::onUse(Player& p) {
  p.ride(*this);
  return true;
}

void Raft::onAttack(Player& p, const Vec3&) {
  if (removed()) return;
  if (p.vehicle() == this) p.dismount();
  remove();
  level_.audio().playBlock(BlockSound::Break, SoundType::Wood, body_.pos);
  if (!p.building()) level_.entities().dropItem(body_.pos + Vec3{0, .4, 0}, ItemRegistry::get().stack("raft"));
}

void Raft::draw(EntityPainter& painter) const {
  const double pitch = std::sin(age_ * 1.5 + id()) * .02 - std::min(.06, velocity_.horizontalLength() * .008);
  painter.boxes(painter.place(body_.pos, yaw_, 1 / 16.0, pitch, std::cos(age_ * 1.2) * .02 + turn_ * .03), models::raft(), shade());
  painter.light(body_.pos + forwardOf(yaw_) * .85 + Vec3{0, .8, 0}, 7);  // 船頭的燈籠
}

void Raft::save(ByteWriter& out) const {
  out.put(body_.pos);
  out.put(yaw_);
}

// ───────────────────────── 背簍 ─────────────────────────

Basket::Basket(Level& level, const Vec3& pos) : Entity(level, pos, .34, .8) {}

void Basket::update(double dt) {
  applyPhysics(dt, {.gravity = 18, .buoyancy = .9, .waterline = .4});
  slowDown(8, dt);
  Random& r = level_.random();
  if (r.chance(dt * 3)) {
    Particle p;
    p.pos = body_.pos + Vec3{r.range(-.3, .3), r.range(.2, .9), r.range(-.3, .3)};
    p.velocity.y = .5;
    p.life = 1.4;
    p.size = .05;
    p.color = {1, .82, .45, .9};
    p.emission = 1.4;
    level_.particles().add(std::move(p));
  }
}

bool Basket::onUse(Player& p) {
  // 能裝的直接收回背包，裝不下的留在簍子裡
  for (int i = 0; i < items_.size(); i++)
    if (items_[i]) {
      const int left = p.take(items_[i]);
      if (left > 0) items_[i].count = left;
      else items_[i] = {};
    }
  level_.audio().play(Sound::Pickup);
  if (items_.empty()) {
    remove();
    level_.toast("找回背簍", "東西都在，繼續旅程吧", ItemRegistry::get().find("chest"));
  } else {
    level_.toast("背包滿了", "剩下的東西還在背簍裡", nullptr);
  }
  return true;
}

void Basket::draw(EntityPainter& painter) const {
  Shade s = shade();
  s.block = std::max(.6, s.block);
  painter.boxes(painter.place(body_.pos + Vec3{0, std::sin(age_ * 2) * .03, 0}, yaw_), models::basket(), s);
}

void Basket::save(ByteWriter& out) const {
  out.put(body_.pos);
  items_.save(out);
}

// ───────────────────────── 釣魚浮標 ─────────────────────────

Bobber::Bobber(Level& level, const Vec3& pos, const Vec3& velocity) : Entity(level, pos, .1, .2) { velocity_ = velocity; }

void Bobber::update(double dt) {
  Player& p = level_.player();
  auto isRod = [](const ItemStack& s) { return s && dynamic_cast<const FishingRodItem*>(s.item); };
  const bool holdingRod = isRod(p.held()) || isRod(p.held(Hand::Off));
  if (!p.alive() || !holdingRod || horizontalDistanceTo(p.pos()) > 20 || p.bobber() != this) {
    if (p.bobber() == this) p.setBobber(nullptr);
    return remove();
  }
  Random& r = level_.random();
  if (level_.world().fluidAt(body_.pos + Vec3{0, .05, 0}) == Fluid::None) {
    velocity_.y -= 17 * dt;
    level_.physics().move(body_, velocity_ * dt);
    if (body_.onGround) slowDown(8, dt);
    floating_ = false;
    return;
  }
  if (!floating_) {
    floating_ = true;
    bite_ = r.range(4, 13) * (level_.rain() > .3 ? .55 : 1);  // 下雨天魚比較活躍
    velocity_ = {0, velocity_.y * .1, 0};
    level_.particles().splash(body_.pos + Vec3{0, .1, 0}, 8);
    level_.audio().playAt(Sound::Plop, body_.pos);
  }
  const double surface = std::floor(body_.pos.y + .05) + .82;
  bite_ -= dt;
  const double target = surface - .02 + std::sin(age_ * 2.4) * .025 - (biting() ? .3 : 0);
  velocity_.y += ((target - body_.pos.y) * 30 - velocity_.y * 6) * dt;
  body_.pos.y += velocity_.y * dt;
  if (bite_ < 1.6 && bite_ > 0 && r.chance(dt * 20)) {  // 魚靠近時的水紋
    const double a = age_ * 3, radius = bite_ * 1.6;
    Particle w;
    w.pos = {body_.pos.x + std::cos(a) * radius, surface + .03, body_.pos.z + std::sin(a) * radius};
    w.life = .5;
    w.size = .05;
    w.color = {.9, 1, 1, .7};
    w.grow = 1;
    level_.particles().add(std::move(w));
  }
  if (biting() && !rang_) {
    rang_ = true;
    level_.audio().playAt(Sound::Bite, body_.pos);
    level_.particles().splash({body_.pos.x, surface, body_.pos.z}, 12);
  }
  if (bite_ < -1.25) {  // 錯過了，等下一隻
    rang_ = false;
    bite_ = r.range(4, 12);
  }
}

bool Bobber::reelIn() {
  Player& p = level_.player();
  const bool caught = biting();
  remove();
  p.setBobber(nullptr);
  level_.audio().playAt(Sound::Reel, p.eye());
  if (!caught) return false;
  struct Catch {
    const char* item;
    double chance;
  };
  constexpr Catch kCatches[] = {{"raw_fish", .72}, {"seagrass", .08}, {"raw_copper", .06}, {"bamboo", .05}, {"coral_red", .04}, {"jade", .035}, {"dawn", .015}};
  double roll = level_.random().next();
  const char* key = kCatches[0].item;
  for (const Catch& c : kCatches) {
    key = c.item;
    if ((roll -= c.chance) < 0) break;
  }
  // 算出剛好拋到玩家胸前的初速：x = v(1 - e^-kt) / k，y = vt - gt² / 2（k、g 與 ItemEntity 相同）
  const Vec3 from = body_.pos + Vec3{0, .3, 0}, way = p.pos() + Vec3{0, 1, 0} - from;
  const double flight = .6 + way.length() * .03, reach = (1 - std::exp(-ItemEntity::kAirDrag * flight)) / ItemEntity::kAirDrag;
  const Vec3 pull{way.x / reach, way.y / flight + ItemEntity::kGravity * flight / 2, way.z / reach};
  level_.entities().spawn<ItemEntity>(from, ItemRegistry::get().stack(key), pull, .3);
  level_.particles().splash(body_.pos + Vec3{0, .2, 0}, 16);
  level_.report({GameEvent::Type::Fished, key});
  return true;
}

// 釣線由 PlayerView 畫，因為竿尖的位置要看是第一還是第三人稱
void Bobber::draw(EntityPainter& painter) const { painter.boxes(painter.place(body_.pos, 0), models::bobber(), shade()); }

}  // namespace fy
