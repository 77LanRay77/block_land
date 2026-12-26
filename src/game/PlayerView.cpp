#include "game/PlayerView.h"

#include "entity/Models.h"
#include "entity/Player.h"
#include "entity/Things.h"
#include "game/Level.h"
#include "item/ItemTypes.h"

namespace fy {

namespace {

constexpr double kStride = 2.15;  // 每走一格，腳步相位前進多少弧度

// 揮動的節奏：一開始快、收回來慢
double swingArc(double t) { return t > 0 ? std::sin(std::sqrt(t) * kPi) : 0; }

// 畫出手上的工具；釣竿會回傳竿尖的位置，拋出浮標後竿上就不再掛著另一顆
std::optional<Vec3> addTool(const Affine& at, const Item& item, const Player& p, BoxBatch& batch, const Shade& shade) {
  if (!dynamic_cast<const FishingRodItem*>(&item)) {
    batch.add(at, item.model(), shade);
    return std::nullopt;
  }
  constexpr std::size_t kPole = 2;  // 模型的前兩塊是竿身與握把，其餘是釣線與浮標
  const std::size_t shown = p.bobber() ? kPole : item.model().size();
  for (std::size_t i = 0; i < shown; i++) batch.add(at, item.model()[i], shade);
  return at.apply(2.1, 6.4, 0);
}

// 方塊模型有多高（1/16 格）。壓力板這種薄薄一片的，拿在手上要抬高一點才看得到
double heightOf(const Block& b) {
  const auto& boxes = b.props().boxes;
  const auto top = std::ranges::max_element(boxes, {}, &BlockBox::y1);
  return top == boxes.end() ? 16 : top->y1;
}

constexpr Hand kHands[] = {Hand::Main, Hand::Off};

}  // namespace

void PlayerView::update(const Level& level, double dt) {
  const Player& p = level.player();
  time_ += dt;
  if (!started_) {
    lagYaw_ = bodyYaw_ = p.yaw();
    lagPitch_ = p.pitch();
    for (const Hand hand : kHands) holding_[static_cast<std::size_t>(hand)].item = p.held(hand).item;
    started_ = true;
  }
  const double speed = p.velocity().horizontalLength();
  const bool walking = p.onGround() && !p.flying() && !p.vehicle();
  bob_ += ((walking ? std::min(1.25, speed / 4.4) : 0) - bob_) * approach(9, dt);
  stride_ += (std::min(1.0, p.vehicle() ? 0 : speed / 4) - stride_) * approach(10, dt);
  const double zoom = (p.sprinting() && speed > 3 ? .11 : 0) + (p.flying() && speed > 8 ? .08 : 0) + (p.swiftness() > 0 ? .03 : 0) - p.bowPull() * .16;
  zoom_ += (zoom - zoom_) * approach(8, dt);

  // 落地的衝擊以彈簧恢復
  if (p.onGround() && fallSpeed_ < -5) dipSpeed_ -= std::min(3.2, -fallSpeed_ * .16);
  fallSpeed_ = p.onGround() ? 0 : p.velocity().y;
  dipSpeed_ += (-dip_ * 170 - dipSpeed_ * 20) * dt;
  dip_ += dipSpeed_ * dt;

  lagYaw_ += wrapAngle(p.yaw() - lagYaw_) * approach(16, dt);
  lagPitch_ += (p.pitch() - lagPitch_) * approach(16, dt);
  // 身體面向移動方向，但不會離視線太遠
  double want = p.yaw();
  if (speed > .5 && !p.vehicle()) {
    const double heading = yawToward(p.velocity().x, p.velocity().z), away = wrapAngle(heading - p.yaw());
    want = std::abs(away) > kPi * .6 ? wrapAngle(heading + kPi) : heading;
    want = p.yaw() + std::clamp(wrapAngle(want - p.yaw()), -.8, .8);
  }
  bodyYaw_ += wrapAngle(want - bodyYaw_) * approach(9, dt);

  for (const Hand hand : kHands) {
    Holding& h = holding_[static_cast<std::size_t>(hand)];
    if (p.held(hand).item != h.item) h = {p.held(hand).item, 0};
    h.raise = std::min(1.0, h.raise + dt * 5);
  }
}

Camera PlayerView::camera(const Level& level, const Options& o) const {
  const Player& p = level.player();
  Camera c;
  c.yaw = p.yaw();
  c.pitch = p.pitch();
  c.pos = p.eye() - Vec3{0, p.stepOffset(), 0};
  c.fov = o.fov * kPi / 180 * (1 + zoom_);
  if (!p.alive()) {  // 倒下
    c.pos.y = std::max(p.pos().y + .35, c.pos.y - 1.2);
    c.roll = .5;
  }
  if (perspective_ == Perspective::First) {
    const double phase = p.walked() * kStride, amount = bob_ * o.bobbing;
    c.pos += rightOf(c.yaw) * (std::cos(phase) * .03 * amount);
    c.pos.y += std::abs(std::sin(phase)) * -.055 * amount + dip_ * std::min(1.0, o.bobbing * 2);
    c.roll += std::cos(phase) * .0035 * amount;
    c.pitch += std::abs(std::sin(phase + .4)) * .004 * amount;
  } else {
    if (perspective_ == Perspective::Front) {
      c.yaw = wrapAngle(c.yaw + kPi);
      c.pitch = -c.pitch;
    }
    // 往後拉開，被牆擋住就靠近一點
    c.pos.y += .25;
    const Vec3 back = -c.forward();
    double distance = 4.4;
    for (const auto& [x, y] : {std::pair{-.2, -.2}, {.2, -.2}, {-.2, .2}, {.2, .2}})
      if (const auto hit = level.physics().raycast(c.pos + c.right() * x + c.up() * y, back, 4.7); hit && level.world().blockAt(hit->pos).solid()) distance = std::min(distance, hit->distance - .3);
    c.pos += back * std::max(.3, distance);
  }
  if (const double s = level.shaking(); s > 0) {  // 爆炸的震動
    c.yaw += std::sin(time_ * 47) * s * s * .035;
    c.pitch += std::sin(time_ * 61 + 1) * s * s * .035;
    c.roll += std::sin(time_ * 53 + 2) * s * s * .04;
  }
  c.pitch = std::clamp(c.pitch, -kPi / 2 + .001, kPi / 2 - .001);
  return c;
}

void PlayerView::draw(const Level& level, const Options& o, EntityPainter& painter, BoxBatch& batch, Frame& frame) const {
  const Player& p = level.player();
  const bool first = perspective_ == Perspective::First;
  std::optional<Vec3> rodTip;
  if (first && p.alive()) {
    batch.setLayer(BoxBatch::Layer::ShadowOnly);  // 看不到自己，但地上有影子
    drawTraveler(level, painter, batch);
    if (o.showHand) {
      batch.setLayer(BoxBatch::Layer::Held);
      rodTip = drawHands(level, o, batch, frame);
    }
    batch.setLayer(BoxBatch::Layer::World);
  } else {
    rodTip = drawTraveler(level, painter, batch);
  }
  if (rodTip && p.bobber()) drawFishingLine(level, painter, *rodTip);
  if (const int glow = p.heldGlow(); glow > 0 && p.alive()) painter.light(p.eye() + p.look() * .4, glow * .8);
}

// 從竿尖垂到浮標的一串細線段
void PlayerView::drawFishingLine(const Level& level, EntityPainter& painter, const Vec3& tip) const {
  constexpr int kSegments = 18;
  const Vec3 end = level.player().bobber()->pos() + Vec3{0, .1, 0}, start = painter.eye() + tip, span = end - start;
  const double sag = std::max(0.0, .55 - std::abs(span.y) * .1);
  const int light = level.world().light(BlockPos::of(end));
  Vec3 last = start;
  for (int i = 1; i <= kSegments; i++) {
    const double u = static_cast<double>(i) / kSegments;
    const Vec3 next = start + span * u - Vec3{0, std::sin(u * kPi) * sag, 0}, d = next - last, middle = (last + next) * .5;
    const double length = std::max(1e-6, d.length()), width = std::clamp((middle - painter.eye()).length() * .0024, .002, .03);  // 不論遠近看起來一樣細
    painter.box(painter.place(middle, yawToward(d.x, d.z), 1, std::asin(d.y / length)), {0, 0, 0, width, width, length, 0xf3efe2}, {(light >> 4) / 15.0, (light & 15) / 15.0});
    last = next;
  }
}

// ───────────────────────── 第一人稱的手 ─────────────────────────

std::optional<Vec3> PlayerView::drawHands(const Level& level, const Options& o, BoxBatch& batch, Frame& frame) const {
  const auto main = drawHand(level, Hand::Main, o, batch, frame), off = drawHand(level, Hand::Off, o, batch, frame);
  return main ? main : off;
}

// 副手是主手的鏡像：位置左右相反，轉的方向也相反
std::optional<Vec3> PlayerView::drawHand(const Level& level, Hand hand, const Options& o, BoxBatch& batch, Frame& frame) const {
  const Player& p = level.player();
  const ItemStack& held = p.held(hand);
  if (hand == Hand::Off && !held) return std::nullopt;  // 空的副手不佔畫面
  const double side = hand == Hand::Main ? 1 : -1;
  const bool busy = p.handInUse() == hand;  // 吃東西或拉弓的是這隻手
  const Camera& c = frame.camera;
  // 視角越廣，手就畫得越近，看起來大小才會一致
  const double near = std::tan(36 * kPi / 180) / std::tan(c.fov / 2);
  const Affine view = Affine::place(0, 0, 0, c.yaw, 1. / 16, c.pitch, c.roll);
  const int light = level.world().light(BlockPos::of(p.eye()));
  Shade shade{(light >> 4) / 15.0, std::max(light & 15, p.heldGlow()) / 15.0, p.hurtTime() > 0 ? std::min(1.0, p.hurtTime() * 3) : 0, 1};

  const double phase = p.walked() * kStride, amount = bob_ * o.bobbing;
  const double sway = std::clamp(wrapAngle(lagYaw_ - p.yaw()), -.3, .3), nod = std::clamp(lagPitch_ - p.pitch(), -.3, .3);
  const double t = p.swingProgress(hand), arc = swingArc(t), hook = std::sin(t * kPi), lift = t > 0 ? std::sin(std::sqrt(t) * kTau) : 0;
  const double hidden = 1 - smooth(0, 1, holding_[static_cast<std::size_t>(hand)].raise);
  // 隨腳步、轉身與呼吸移動的共同位移（1/16 格）。以下座標都以右手為準，最後再由 place 決定要不要鏡射
  const Vec3 drift{(std::cos(phase) * .55 * amount - sway * 7) * side, -std::abs(std::sin(phase)) * .7 * amount + nod * 7 + std::sin(time_ * 1.4) * .08 - hidden * 9 + dip_ * 5, 0};
  auto place = [&](const Vec3& at, double rx, double ry, double rz = 0) { return view.then(at.x * side, at.y, at.z, rx, ry * side, rz * side); };
  // 模型的 +X 轉向前方的東西（工具與弓）：鏡射之後仍然要朝前，所以只有偏離正前方的角度相反
  auto placeForward = [&](const Vec3& at, double pitch, double yaw, double tilt) { return view.then(at.x * side, at.y, at.z, pitch * side, kPi / 2 + (yaw - kPi / 2) * side, tilt); };

  if (!held) {
    const Vec3 at = drift + Vec3{10.6 - arc * 5.4, -9.2 + lift * 2.6 + arc * 2, (-8.5 - hook * 4) * near};
    const Affine arm = place(at, 2.05 - arc * .4, .3 + arc * .5, .12).scaled(.82);
    batch.add(arm, models::arm(), shade);
    batch.add(arm, ModelBox{0, 8, 0, 3, 15.4, 3.4, 0x2a4d8f}, shade);  // 袖子延伸到畫面外
    return std::nullopt;
  }

  const Item& item = *held.item;
  const double eat = busy ? p.eatingProgress() : 0, pull = busy ? p.bowPull() : 0;
  const BlockId block = item.block();
  if (block) {
    const bool flat = !blockOf(block).solid();
    const double scale = flat ? .56 : .42;
    Vec3 at = drift + Vec3{flat ? 9.4 : 10, (flat ? -7 : -9.2) + std::max(0.0, 4 - heightOf(blockOf(block)) / 2) * scale, -15 * near};
    at += Vec3{-arc * 5, lift * 2.6, -hook * 3};
    if (eat > 0) at = Vec3{2.5, -5.4 + std::abs(std::cos(time_ * 13)) * .8, -10 * near};
    const Affine palm = place(at, .1 - arc * .7, kPi / 4 + (flat ? .3 : 0) + arc * .3);
    frame.heldBlocks.push_back({block, palm.toMat4(16 * scale), shade.sky, shade.block});
    return std::nullopt;
  }

  const bool handheld = item.category() == ItemCategory::Tool && item.key() != "arrow";
  if (handheld) {
    // 模型的 +X 轉向前方；刀刃與鎬頭朝外
    Vec3 at = drift + Vec3{9.2, -6.2, -14.5 * near};
    double pitch = 0, yaw = kPi / 2 - .22, tilt = -.42;
    if (dynamic_cast<const BowItem*>(&item)) {
      at = drift + Vec3{mix(8.4, 4.6, pull), mix(-6, -4, pull), mix(-14, -12.5, pull) * near};
      at.x += pull > .95 ? std::sin(time_ * 38) * .06 : 0;
      tilt = mix(-.25, 0, pull);
      yaw = kPi / 2 + mix(-.3, .08, pull);
      if (pull > 0) batch.add(place(at + Vec3{0, .2, -3 + pull * 5.5}, 0, mix(-.3, .08, pull)), models::arrow(), shade);
    } else if (dynamic_cast<const FishingRodItem*>(&item)) {
      at += Vec3{0, 1.6, 1.5};
      tilt = -.2 - arc * .7;
    } else {
      at += Vec3{-arc * 4.2, lift * 2.6 + arc * 1.4, -hook * 4.5};
      tilt -= arc * 1.25;
      yaw += arc * .5;
      pitch = -arc * .25;
    }
    return addTool(placeForward(at, pitch, yaw, tilt).scaled(.82).then(0, 2, 0), item, p, batch, shade);
  }

  Vec3 at = drift + Vec3{9, -6.6, -14 * near};
  at += Vec3{-arc * 4.5, lift * 2.4, -hook * 3.2};
  if (eat > 0) {  // 送到嘴邊
    const double k = smooth(0, .15, eat);
    at = Vec3{mix(at.x, 1.6, k), mix(at.y, -4.6 + std::abs(std::cos(time_ * 13)) * .9, k), mix(at.z, -9.5 * near, k)};
  }
  batch.add(place(at, item.tilt().x + .22 - arc * .8, item.tilt().y - .85, item.tilt().z * .6).scaled(.58), item.model(), shade);
  return std::nullopt;
}

// ───────────────────────── 旅人 ─────────────────────────

Pose PlayerView::travelerPose(const Player& p) const {
  Pose pose;
  const double phase = p.walked() * kStride, swing = std::sin(phase) * .85 * stride_, breath = std::sin(time_ * 1.7) * .03;
  pose["ll"].rx = swing;
  pose["lr"].rx = -swing;
  pose["al"] = {.rx = -swing * .8, .rz = -.06 - breath};
  pose["ar"] = {.rx = swing * .8, .rz = .06 + breath};
  pose["head"] = {.rx = std::clamp(p.pitch(), -1.1, 1.1), .ry = std::clamp(wrapAngle(p.yaw() - bodyYaw_), -1.2, 1.2)};
  for (const Hand hand : kHands)  // 拿著東西的那隻手抬高一點
    if (p.held(hand)) {
      double& lift = pose[hand == Hand::Main ? "ar" : "al"].rx;
      lift = lift * .4 + .45;
    }
  if (p.vehicle()) {
    pose["ll"] = {.rx = 1.45, .rz = -.12};
    pose["lr"] = {.rx = 1.45, .rz = .12};
    pose["al"].rx = pose["ar"].rx = .7;
  } else if (p.crouching()) {
    pose["torso"] = {.rx = -.42, .dz = -1};
    pose["head"].rx += .42;
    pose["ll"].dz = pose["lr"].dz = 1.4;
  } else if (p.flying() || (p.swimming() && !p.onGround())) {
    const double kick = std::sin(time_ * 7) * .3;
    pose["ll"].rx = -.25 + kick;
    pose["lr"].rx = -.25 - kick;
    pose["al"] = {.rx = .3, .rz = -.5 - kick * .5};
    pose["ar"] = {.rx = .3, .rz = .5 + kick * .5};
  }
  const bool right = p.handInUse() == Hand::Main;
  const char *acting = right ? "ar" : "al", *other = right ? "al" : "ar";
  if (p.bowPull() > 0) {
    pose[acting] = {.rx = kPi / 2 + p.pitch(), .ry = 0};
    pose[other] = {.rx = kPi / 2 + p.pitch(), .ry = right ? -.7 : .7};
  } else if (p.eatingProgress() > 0) {
    pose[acting] = {.rx = 1.9 + std::sin(time_ * 26) * .08, .ry = right ? .45 : -.45};
  } else {
    for (const Hand hand : kHands)
      if (const double arc = swingArc(p.swingProgress(hand)); arc > 0) {
        pose[hand == Hand::Main ? "ar" : "al"].rx += arc * 1.7;
        pose["torso"].ry += arc * (hand == Hand::Main ? .25 : -.25);
      }
  }
  return pose;
}

std::optional<Vec3> PlayerView::drawTraveler(const Level& level, EntityPainter& painter, BoxBatch& batch) const {
  const Player& p = level.player();
  const int light = level.world().light(BlockPos::of(p.center()));
  const Shade shade{(light >> 4) / 15.0, std::max(light & 15, p.heldGlow() * 3 / 4) / 15.0, p.hurtTime() > 0 ? std::min(1.0, p.hurtTime() * 3) : 0, 1};
  Vec3 at = p.pos() - Vec3{0, p.stepOffset(), 0};
  if (p.vehicle()) at.y -= .5;
  const double roll = p.alive() ? 0 : kPi / 2;
  if (!p.alive()) at.y += .2;
  const Affine base = painter.place(at, bodyYaw_, 1. / 16, 0, roll);
  const Pose pose = travelerPose(p);
  batch.add(base, models::traveler(), pose, shade);

  if (!p.alive()) return std::nullopt;
  // 手的位置要沿著關節一路推算：軀幹 → 手臂 → 手掌
  const Joint none;
  auto jointOf = [&](const char* name) { const Joint* j = pose.find(name); return j ? *j : none; };
  const Joint torso = jointOf("torso");
  const Affine chest = base.then(torso.dx, 11 + torso.dy, torso.dz, torso.rx, torso.ry, torso.rz);
  std::optional<Vec3> rodTip;
  for (const Hand hand : kHands) {
    if (!p.held(hand)) continue;
    const bool right = hand == Hand::Main;
    const Joint arm = jointOf(right ? "ar" : "al");
    const Affine palm = chest.then(right ? 5.5 : -5.5, 9.8, 0, arm.rx, arm.ry, arm.rz).then(0, -10, -1.4);
    const Item& item = *p.held(hand).item;
    if (item.block()) {
      const Vec3 center = palm.apply(0, -.5, -2.6) + painter.eye();
      if (perspective_ != Perspective::First) painter.block(item.block(), center, bodyYaw_ + kPi / 4, .32, shade);
    } else if (item.category() == ItemCategory::Tool) {
      if (const auto tip = addTool(palm.then(0, 0, -4, -kPi / 2, 0, 0).then(0, 0, 0, 0, kPi / 2, 0), item, p, batch, shade)) rodTip = tip;
    } else {
      batch.add(palm.then(0, -.5, -2.4, item.tilt().x, item.tilt().y, item.tilt().z).scaled(.5), item.model(), shade);
    }
  }
  return rodTip;
}

}  // namespace fy
