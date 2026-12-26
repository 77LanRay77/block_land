#include "entity/Player.h"

#include "core/Bytes.h"
#include "entity/Things.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"

namespace fy {

Player::Player(Level& level, const Vec3& spawn) : LivingEntity(level, spawn, .3, kStandHeight, 20) {}

void Player::tick(const PlayerInput& input, double dt) {
  input_ = input;
  step(dt);
}

bool Player::building() const { return level_.config().building; }

Direction Player::facing() const {
  const Vec3 f = forwardOf(yaw_);
  if (std::abs(f.x) > std::abs(f.z)) return f.x > 0 ? Direction::East : Direction::West;
  return f.z > 0 ? Direction::South : Direction::North;
}

void Player::face(double yaw, double pitch) {
  yaw_ = wrapAngle(yaw);
  pitch_ = std::clamp(pitch, -kPi / 2 + .001, kPi / 2 - .001);
}

// ───────────────────────── 每幀流程 ─────────────────────────

void Player::update(double dt) {
  hurtTime_ = std::max(0.0, hurtTime_ - dt);
  noise_ = std::max(0.0, noise_ - dt * 1.5);
  stepOffset_ *= std::exp(-dt * 14);
  if (!alive()) {
    velocity_.x = velocity_.z = 0;
    applyPhysics(dt);
    target_.reset();
    targetEntity_ = nullptr;
    stopDigging();
    return;
  }
  if (body_.pos.y < -4) return void(hurt({1000, DamageCause::Void}));

  face(yaw_ + input_.turn, pitch_ + input_.tilt);
  if (input_.slot >= 0) select(input_.slot);
  if (input_.scroll) select(floorMod(selected_ + input_.scroll, kHotbar));

  metabolize(dt);
  if (!alive()) return;
  if (vehicle_) rideAlong(dt);
  else move(dt);
  updateTarget();
  updateActions(dt);
}

// ───────────────────────── 移動 ─────────────────────────

void Player::updateStance(double dt) {
  const World& w = level_.world();
  fluid_ = w.fluidAt(body_.pos + Vec3{0, .8, 0});
  // 想站起來時，頭上要有空間
  const bool wantsCrouch = input_.crouch && !flying_ && !swimming();
  AABB standing = body_.box();
  standing.y1 = standing.y0 + kStandHeight;
  crouching_ = wantsCrouch || (body_.height < kStandHeight && level_.physics().blocked(standing));
  body_.height = crouching_ ? kCrouchHeight : kStandHeight;
  eyeHeight_ += ((crouching_ ? kCrouchEye : kStandEye) - eyeHeight_) * approach(14, dt);
  eyeFluid_ = w.fluidAt(eye());

  // 按住 Shift 或連按兩下前進都能奔跑
  const bool forward = input_.forward > .1;
  if (forward && !wasForward_) {
    if (age_ - lastForwardTap_ < .28) tapSprint_ = true;
    lastForwardTap_ = age_;
  }
  if (!forward) tapSprint_ = false;
  wasForward_ = forward;
  sprinting_ = forward && (input_.sprint || tapSprint_) && !crouching_ && action_ == Action::None && (building() || satiety_ > 3);

  // 建造模式連按兩下跳躍切換飛行
  if (input_.jumpPressed && building()) {
    if (age_ - lastJumpTap_ < .3) {
      flying_ = !flying_;
      lastJumpTap_ = -1;
    } else {
      lastJumpTap_ = age_;
    }
  }
  if (!building()) flying_ = false;
}

void Player::move(double dt) {
  updateStance(dt);
  Vec3 wish = rightOf(yaw_) * input_.strafe + forwardOf(yaw_) * input_.forward;
  if (const double l = wish.length(); l > 1) wish *= 1 / l;

  const World& w = level_.world();
  const bool ladder = !flying_ && (w.blockAt(blockPos()).climbable() || w.blockAt(BlockPos::of(body_.pos + Vec3{0, .9, 0})).climbable());
  const Vec3 before = body_.pos;
  const bool wasOnGround = body_.onGround;
  const double fallingBefore = velocity_.y;
  double startY = velocity_.y;

  if (flying_) {
    fly(wish, dt);
    startY = velocity_.y;
  } else if (swimming()) {
    swim(wish, dt);
    startY = velocity_.y;
  } else {
    double speed = crouching_ ? 1.6 : sprinting_ ? 6.4 : 4.4;
    if (swift_ > 0) speed *= 1.22;
    if (action_ != Action::None) speed *= .5;
    if (ladder) speed = std::min(speed, 2.4);
    const double k = 1 - std::exp(-(body_.onGround || ladder ? 13 : 3.2) * dt);
    velocity_.x += (wish.x * speed - velocity_.x) * k;
    velocity_.z += (wish.z * speed - velocity_.z) * k;

    airborne_ = body_.onGround ? 0 : airborne_ + dt;
    if (ladder) {
      const bool climbing = input_.jump || ((body_.hitX || body_.hitZ) && wish.length() > .1);
      velocity_.y = climbing ? 3.1 : input_.crouch ? 0 : std::max(velocity_.y - 26 * dt, -2.4);
      startY = velocity_.y;
    } else if (input_.jump && airborne_ < .09 && velocity_.y <= .01) {  // 剛離開邊緣的一瞬間仍可起跳
      velocity_.y = startY = 8.3;
      airborne_ = 1;
      if (sprinting_) velocity_ += forwardOf(yaw_) * .8;
      if (!building()) satiety_ = std::max(0.0, satiety_ - (sprinting_ ? .04 : .015));
    }
    if (!ladder) velocity_.y = std::max(-50.0, velocity_.y - 26 * dt);
  }

  // 以平均速度位移，跳躍高度不會隨畫面更新率改變
  Vec3 delta{velocity_.x * dt, (startY + velocity_.y) / 2 * dt, velocity_.z * dt};
  if (crouching_ && wasOnGround && velocity_.y <= 0) keepFromFalling(delta);
  level_.physics().move(body_, delta, flying_ || velocity_.y > 0 ? 0 : .6);
  stepOffset_ += body_.stepped;

  if (body_.hitY) {
    if (delta.y < 0 && !flying_ && !swimming() && !ladder) land(fallingBefore);
    velocity_.y = 0;
    if (flying_ && body_.onGround && input_.crouch) flying_ = false;
  }
  if (body_.hitX) velocity_.x = 0;
  if (body_.hitZ) velocity_.z = 0;

  const double travelled = (body_.pos - before).horizontalLength();
  if (body_.onGround) {
    walked_ += travelled;
    footsteps(travelled);
  }
  if (fluid_ == Fluid::None && w.fluidAt(body_.pos + Vec3{0, .8, 0}) != Fluid::None && fallingBefore < -5) {  // 跳進水裡
    level_.particles().splash(body_.pos + Vec3{0, 1, 0}, 18);
    level_.audio().playAt(Sound::Splash, body_.pos, {std::min(1.0, -fallingBefore / 16)});
  }
}

void Player::swim(const Vec3& wish, double dt) {
  const double thick = fluid_ == Fluid::Lava ? .4 : 1;
  const bool diving = sprinting_ && eyeFluid_ != Fluid::None;
  const double speed = (sprinting_ ? 4.6 : 2.9) * thick, k = approach(5, dt);
  Vec3 aim = wish * speed;
  aim.y = input_.jump ? 3.4 * thick : input_.crouch ? -3 * thick : eyeFluid_ != Fluid::None ? -.5 : -.3;
  if (diving && !input_.jump && !input_.crouch) {  // 潛泳：朝著看的方向游
    const Vec3 l = look();
    aim = l * speed;
  }
  velocity_ += (aim - velocity_) * k;
  if (input_.jump && eyeFluid_ == Fluid::None && (body_.hitX || body_.hitZ)) velocity_.y = 6.2;  // 攀上岸
  airborne_ = 1;
  if (velocity_.horizontalLength() > 1.5) {
    stepDistance_ += velocity_.horizontalLength() * dt;
    if (stepDistance_ > 2.6) {
      stepDistance_ = 0;
      level_.audio().playAt(Sound::Swim, body_.pos, {.4, level_.random().range(.9, 1.1)});
    }
  }
}

void Player::fly(const Vec3& wish, double dt) {
  const double speed = sprinting_ ? 20 : 10;
  Vec3 aim = wish * speed;
  aim.y = ((input_.jump ? 1 : 0) - (input_.crouch ? 1 : 0)) * speed * .8;
  velocity_ += (aim - velocity_) * (1 - std::exp(-9 * dt));
  airborne_ = 1;
}

void Player::keepFromFalling(Vec3& d) const {
  auto supported = [this](double dx, double dz) {
    const AABB b = body_.box();
    return level_.physics().blocked({b.x0 + dx, b.y0 - .62, b.z0 + dz, b.x1 + dx, b.y0 - .02, b.z1 + dz});
  };
  constexpr double kStep = .02;
  auto shrink = [](double v) { return std::abs(v) <= kStep ? 0 : v - std::copysign(kStep, v); };
  if (!supported(0, 0)) return;
  while (d.x != 0 && !supported(d.x, 0)) d.x = shrink(d.x);
  while (d.z != 0 && !supported(0, d.z)) d.z = shrink(d.z);
  while (d.x != 0 && d.z != 0 && !supported(d.x, d.z)) {
    d.x = shrink(d.x);
    d.z = shrink(d.z);
  }
}

void Player::land(double speed) {
  if (speed > -6) return;
  noise_ = std::max(noise_, .8);
  const SoundType material = level_.world().blockAt(BlockPos::of(body_.pos - Vec3{0, .2, 0})).props().sound;
  level_.audio().playBlock(BlockSound::Step, material, body_.pos, {std::min(1.2, -speed / 11), .8});
  if (speed < -13.5 && !building()) hurt({(-speed - 12) * .9, DamageCause::Fall});
}

void Player::footsteps(double distance) {
  stepDistance_ += distance;
  if (stepDistance_ < (sprinting_ ? 2.5 : 1.95)) return;
  stepDistance_ = 0;
  if (crouching_) return;
  noise_ = std::max(noise_, sprinting_ ? 1 : .55);
  // 踩在地毯、落櫻這類薄的東西上時，聲音來自它們
  const World& w = level_.world();
  const BlockId inside = w.get(BlockPos::of(body_.pos + Vec3{0, .05, 0}));
  const Block& ground = inside && blockOf(inside).solid() ? blockOf(inside) : w.blockAt(BlockPos::of(body_.pos - Vec3{0, .2, 0}));
  if (ground.id()) level_.audio().playBlock(BlockSound::Step, ground.props().sound, body_.pos, {sprinting_ ? .5 : .34, level_.random().range(.92, 1.08)});
}

// ───────────────────────── 竹筏 ─────────────────────────

void Player::ride(Raft& raft) {
  vehicle_ = &raft;
  velocity_ = {};
  stopDigging();
  level_.hint("按{crouch}或{jump}下船");
  level_.report({GameEvent::Type::Rode});
}

void Player::dismount() {
  if (!vehicle_) return;
  const Vec3 side = rightOf(vehicle_->yaw());
  vehicle_->steer(0, 0, false);
  // 找一個站得住的位置下船
  for (const Vec3 offset : {side * 1.3, side * -1.3, forwardOf(vehicle_->yaw()) * 1.6, Vec3{0, .4, 0}}) {
    Body test = body_;
    test.height = kStandHeight;
    test.pos = vehicle_->seat() + offset + Vec3{0, .3, 0};
    if (!level_.physics().blocked(test.box())) {
      body_.pos = test.pos;
      break;
    }
  }
  vehicle_ = nullptr;
}

void Player::rideAlong(double dt) {
  crouching_ = sprinting_ = false;
  body_.height = kStandHeight;
  eyeHeight_ = 1.35;
  vehicle_->steer(input_.forward, input_.strafe, input_.sprint);
  face(yaw_ + vehicle_->turnRate() * dt, pitch_);
  body_.pos = vehicle_->seat();
  velocity_ = {};
  body_.onGround = true;
  fluid_ = Fluid::None;
  eyeFluid_ = level_.world().fluidAt(eye());
  if (input_.crouch || input_.jumpPressed) dismount();
}

void Player::onEntityRemoved(const Entity& e) {
  if (vehicle_ == &e) vehicle_ = nullptr;
  if (bobber_ == &e) bobber_ = nullptr;
  if (targetEntity_ == &e) targetEntity_ = nullptr;
}

// ───────────────────────── 生理狀態 ─────────────────────────

void Player::metabolize(double dt) {
  swift_ = std::max(0.0, swift_ - dt);
  burn(dt);
  breathe(dt);
  if (building()) {
    satiety_ = kMaxSatiety;
    health_ = maxHealth_;
    return;
  }
  const bool resting = velocity_.horizontalLength() < .1;
  satiety_ = std::max(0.0, satiety_ - dt * (sprinting_ ? 1 / 28.0 : swimming() ? 1 / 45.0 : resting ? 1 / 140.0 : 1 / 80.0));

  const bool soaking = fluid_ == Fluid::Spring;  // 泡溫泉恢復得特別快
  if (health_ < maxHealth_ && (soaking || satiety_ >= 12)) {
    healTime_ += dt;
    if (healTime_ > (soaking ? 1.0 : 3.6)) {
      healTime_ = 0;
      heal(1);
      if (!soaking) satiety_ = std::max(0.0, satiety_ - .45);
    }
  } else {
    healTime_ = 0;
  }
  if (satiety_ <= 0) {
    hungerTime_ += dt;
    if (hungerTime_ > 4) {
      hungerTime_ = 0;
      if (health_ > 2) hurt({1, DamageCause::Hunger});  // 餓不死，但會很虛弱
    }
  }
}

void Player::breathe(double dt) {
  const bool underwater = eyeFluid_ == Fluid::Water || eyeFluid_ == Fluid::Spring;
  if (!underwater || building()) {
    air_ = std::min(1.0, air_ + dt * .5);
    drownTime_ = 0;
    return;
  }
  air_ = std::max(0.0, air_ - dt / 18);
  if (air_ > 0) return;
  drownTime_ += dt;
  if (drownTime_ > 1) {
    drownTime_ = 0;
    hurt({2, DamageCause::Drown});
  }
}

void Player::burn(double dt) {
  const bool inLava = level_.world().fluidAt(body_.pos + Vec3{0, .1, 0}) == Fluid::Lava || fluid_ == Fluid::Lava;
  burnTime_ = inLava ? burnTime_ + dt : .4;
  if (burnTime_ <= .5) return;
  burnTime_ = 0;
  if (hurt({4, DamageCause::Lava})) level_.audio().playAt(Sound::Fizz, body_.pos, {.6});
}

void Player::nourish(const Nutrition& n) {
  satiety_ = std::min(kMaxSatiety, satiety_ + n.satiety);
  heal(n.healing);
  swift_ = std::max(swift_, n.swiftSeconds);
}

// ───────────────────────── 受傷與復活 ─────────────────────────

double Player::protection() const {
  double armor = 0, charm = 0;
  for (const Inventory* items : {&inventory_, &offhand_})
    for (const ItemStack& s : items->stacks()) {
      if (!s) continue;
      double& best = s.item->key() == "amulet" ? charm : armor;
      best = std::max(best, s.item->protection());
    }
  return 1 - (1 - armor) * (1 - charm);
}

bool Player::hurt(const Damage& d) {
  if (!alive() || (building() && d.cause != DamageCause::Void)) return false;
  const bool gradual = d.cause == DamageCause::Drown || d.cause == DamageCause::Lava || d.cause == DamageCause::Hunger;
  if (hurtTime_ > 0 && !gradual) return false;
  const bool armorHelps = !gradual && d.cause != DamageCause::Fall && d.cause != DamageCause::Void;
  health_ -= d.amount * (armorHelps ? 1 - protection() : 1);
  hurtTime_ = .5;
  if (!vehicle_) {
    velocity_.x += d.push.x * 7;
    velocity_.z += d.push.z * 7;
    if (d.push.length() > .01) velocity_.y = std::max(velocity_.y, 3.6);
  }
  level_.shake(std::min(.7, d.amount * .06));
  if (health_ <= 0) die(d.cause);
  else level_.audio().play(Sound::Hurt, {.8, level_.random().range(.94, 1.06)});
  return true;
}

void Player::onBlast(const Vec3& center, double strength, double damage) {
  const Vec3 away = this->center() - center;
  const double d = away.length() + .3;
  velocity_ += Vec3{away.x / d * 12, 7, away.z / d * 12} * strength;
  hurt({damage * strength, DamageCause::Blast});
}

void Player::die(DamageCause cause) {
  health_ = 0;
  cause_ = cause;
  cancelAction();
  dismount();
  stopDigging();
  level_.audio().play(Sound::Death);
  level_.onPlayerDeath();
}

void Player::teleport(const Vec3& at) {
  vehicle_ = nullptr;
  body_.pos = at;
  velocity_ = {};
  stepOffset_ = 0;
}

void Player::respawn(const Vec3& at) {
  teleport(at);
  health_ = maxHealth_;
  satiety_ = std::max(satiety_, 14.0);
  air_ = 1;
  swift_ = hurtTime_ = burnTime_ = 0;
  pitch_ = 0;
}

// ───────────────────────── 物品 ─────────────────────────

void Player::select(int slot) {
  if (slot == selected_ || slot < 0 || slot >= kHotbar) return;
  selected_ = slot;
  if (hand_ == Hand::Main) cancelAction();  // 副手正在做的事不受影響
  stopDigging();
}

void Player::swapHands() {
  ItemStack &main = inventory_[selected_], &off = offhand_[0];
  if (!main && !off) return;
  std::swap(main, off);
  cancelAction();
  stopDigging();
  level_.audio().play(Sound::Pop, {.3, 1.15});
}

int Player::heldGlow() const {
  int glow = 0;
  for (const Hand hand : {Hand::Main, Hand::Off})
    if (held(hand)) glow = std::max(glow, held(hand).item->glow());
  return glow;
}

bool Player::carries(std::string_view key) const {
  const Item* item = ItemRegistry::get().find(key);
  return item && (inventory_.has(*item) || offhand_.has(*item));
}

int Player::spend(const Item& item, int count) {
  const int fromOffhand = offhand_.remove(item, count);
  return fromOffhand + inventory_.remove(item, count - fromOffhand);
}

int Player::take(const ItemStack& stack) {
  if (!stack) return 0;
  ItemStack rest = stack;
  if (stacksWith(offhand_[0], rest)) rest.count = offhand_.add(rest);  // 副手拿著同樣的東西，先把它補滿
  const int left = inventory_.add(rest);
  if (left < stack.count) level_.onItemGained(*stack.item, stack.count - left);
  return left;
}

void Player::takeOrDrop(const ItemStack& stack) {
  ItemStack rest = stack;
  rest.count = take(stack);
  if (rest) throwItem(rest);
}

void Player::putBack(ItemStack stack) {
  stack.count = inventory_.add(stack);
  if (stack) throwItem(stack);
}

void Player::consumeHeld(int count) {
  if (building()) return;
  ItemStack& s = stackInUse();
  s.count -= count;
  if (s.count <= 0) s = {};
}

void Player::wearHeld(int amount) {
  ItemStack& s = stackInUse();
  if (building() || !s || !s.item->durability()) return;
  s.wear += amount;
  if (s.wear < s.item->durability()) return;
  level_.audio().play(Sound::ToolBreak);
  level_.toast(s.item->name() + "用壞了", "再做一把吧", s.item);
  s = {};
}

void Player::throwItem(ItemStack stack) {
  if (!stack) return;
  Random& r = level_.random();
  const Vec3 jitter{r.range(-.3, .3), r.range(-.2, .3), r.range(-.3, .3)};
  level_.entities().spawn<ItemEntity>(eye() - Vec3{0, .35, 0} + look() * .3, stack, look() * 5.5 + Vec3{0, 1.4, 0} + jitter, 1.2);
}

// ───────────────────────── 存檔 ─────────────────────────

void Player::save(ByteWriter& out) const {
  out.put(body_.pos);
  out.put(yaw_);
  out.put(pitch_);
  out.put(health_);
  out.put(satiety_);
  out.put(air_);
  out.put(swift_);
  out.put(static_cast<i32>(selected_));
  out.put(static_cast<u8>(flying_));
  out.put(static_cast<u8>(spawnPoint_.has_value()));
  if (spawnPoint_) out.put(*spawnPoint_);
  inventory_.save(out);
  offhand_.save(out);
}

void Player::load(ByteReader& in, u32 version) {
  body_.pos = in.vec3();
  const double yaw = in.get<double>(), pitch = in.get<double>();
  face(yaw, pitch);
  health_ = std::clamp(in.get<double>(), 0.0, maxHealth_);
  satiety_ = std::clamp(in.get<double>(), 0.0, kMaxSatiety);
  air_ = saturate(in.get<double>());
  swift_ = in.get<double>();
  selected_ = std::clamp(in.get<i32>(), 0, kHotbar - 1);
  flying_ = in.get<u8>() != 0;
  if (in.get<u8>()) spawnPoint_ = in.blockPos();
  inventory_.load(in);
  if (version >= 2) offhand_.load(in);  // 第 1 版還沒有副手
}

}  // namespace fy
