// 玩家的動作：瞄準、攻擊、挖掘、放置與使用物品
#include "entity/Player.h"
#include "entity/Things.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"
#include "world/BlockTypes.h"

namespace fy {

void Player::updateTarget() {
  const double reach = building() ? 6 : 4.8;
  const Vec3 from = eye(), dir = look();
  const bool fluids = held() && held().item->aimsAtFluids() && eyeFluid_ == Fluid::None;
  target_ = level_.physics().raycast(from, dir, reach, fluids);
  const auto hit = level_.entities().pick(from, dir, target_ ? target_->distance : reach, .08, [this](const Entity& e) { return e.targetable() && &e != vehicle_; });
  // 生物要靠近一點才碰得到；竹筏與背簍和方塊一樣遠
  const bool reachable = hit && (hit->distance < 4.2 || !dynamic_cast<const LivingEntity*>(hit->entity));
  targetEntity_ = reachable ? hit->entity : nullptr;
}

void Player::swing() {
  if (swing_ <= 0 || swing_ > .5) swing_ = .001;
}

void Player::updateActions(double dt) {
  attackWait_ -= dt;
  useWait_ -= dt;
  if (swing_ > 0) {
    swing_ += dt / kSwingSeconds;
    if (swing_ >= 1) swing_ = 0;
  }
  if (input_.drop || input_.dropAll) {
    if (ItemStack& s = inventory_[selected_]) {
      ItemStack out = s;
      if (!input_.dropAll) out.count = 1;
      s.count -= out.count;
      if (s.count <= 0) s = {};
      throwItem(out);
      swing();
    }
  }
  if (input_.pick) pickTarget();

  if (action_ != Action::None) {
    stopDigging();
    return continueAction(dt);
  }
  if (input_.attackPressed && !targetEntity_ && !target_) {  // 揮空
    swing();
    level_.audio().playAt(Sound::Swing, eye(), {.3, level_.random().range(.9, 1.1)});
  }
  if (input_.attack && targetEntity_) attack();
  if (input_.attack && target_ && !targetEntity_) dig(dt);
  else stopDigging();
  if (input_.usePressed || (input_.use && useWait_ <= 0)) useHeld();
}

// ───────────────────────── 攻擊 ─────────────────────────

double Player::attackDamage() const {
  const double base = held() ? held().item->attackDamage() : 1;
  const bool falling = !body_.onGround && velocity_.y < -1 && !swimming() && !flying_;  // 跳起來往下砍比較痛
  return base * (falling ? 1.4 : 1);
}

void Player::attack() {
  if (attackWait_ > 0) return;
  const Item* item = held().item;
  attackSpan_ = attackWait_ = item ? item->attackCooldown() : .3;
  swing();
  level_.audio().playAt(Sound::Swing, eye(), {.4, level_.random().range(.9, 1.1)});
  targetEntity_->onAttack(*this, look());
  if (item && item->tool() && targetEntity_ && dynamic_cast<LivingEntity*>(targetEntity_)) wearHeld(item->tool()->type == ToolType::Blade ? 1 : 2);
  if (!building()) satiety_ = std::max(0.0, satiety_ - .02);
}

// ───────────────────────── 挖掘 ─────────────────────────

void Player::stopDigging() {
  digProgress_ = 0;
  if (!input_.attack) digWait_ = 0;
}

void Player::dig(double dt) {
  digWait_ -= dt;
  if (digWait_ > 0) return;
  const World& w = level_.world();
  if (target_->pos != digPos_) {
    digProgress_ = 0;
    digPos_ = target_->pos;
  }
  const Block& b = w.blockAt(digPos_);
  if (b.fluid() != Fluid::None && b.props().render == RenderType::Liquid) return stopDigging();
  const ToolInfo* tool = held() ? held().item->tool() : nullptr;
  if (building()) {
    level_.breakBlock(digPos_, tool, false);
    digWait_ = .22;
    swing();
    return;
  }
  if (b.props().hardness < 0) return stopDigging();

  noise_ = std::max(noise_, .5);
  digSound_ -= dt;
  if (digSound_ <= 0) {
    digSound_ = .23;
    swing();
    level_.audio().playBlock(BlockSound::Dig, b.props().sound, digPos_.center(), {.6, level_.random().range(.92, 1.08)});
    level_.particles().blockChips(digPos_, b.id(), target_->point, 3);
  }
  const double seconds = b.digSeconds(tool) * (eyeFluid_ != Fluid::None ? 2 : 1);
  digProgress_ += seconds > 0 ? dt / seconds : 1;
  if (digProgress_ < 1) return;
  level_.breakBlock(digPos_, tool, true);
  if (b.props().hardness > 0) wearHeld(tool ? 1 : 0);
  satiety_ = std::max(0.0, satiety_ - .012);
  digProgress_ = 0;
  digWait_ = seconds > .1 ? .1 : .05;
  digSound_ = 0;
  swing();
}

// ───────────────────────── 使用 ─────────────────────────

void Player::useHeld() {
  useWait_ = .22;
  if (input_.usePressed && targetEntity_ && targetEntity_->onUse(*this)) return swing();
  if (input_.usePressed && target_ && !crouching_) {
    const Block& b = level_.world().blockAt(target_->pos);
    if (b.usable() && b.onUse({level_.world(), target_->pos, level_})) return swing();
  }
  if (!held()) return;
  if (held().item->use({level_, *this, target_}) && action_ == Action::None) swing();
}

void Player::startEating() {
  if (action_ != Action::None) return;
  action_ = Action::Eat;
  actionTime_ = munch_ = 0;
  actionItem_ = held().item;
}

void Player::startDrawingBow() {
  if (action_ != Action::None) return;
  action_ = Action::Draw;
  actionTime_ = 0;
  actionItem_ = held().item;
  level_.audio().playAt(Sound::BowDraw, eye(), {.6});
}

void Player::continueAction(double dt) {
  if (held().item != actionItem_) {
    action_ = Action::None;
    return;
  }
  if (!input_.use) {  // 放開右鍵
    const Action finished = std::exchange(action_, Action::None);
    if (finished == Action::Draw && actionTime_ > .15) shootArrow(std::min(1.0, actionTime_ / kDrawSeconds));
    return;
  }
  actionTime_ += dt;
  if (action_ != Action::Eat) return;
  munch_ -= dt;
  if (munch_ <= 0) {
    munch_ = .24;
    level_.audio().playAt(Sound::Eat, eye(), {.6, level_.random().range(.9, 1.1)});
    const auto& boxes = held().item->model();
    if (!boxes.empty()) {
      Random& r = level_.particles().random();
      for (int i = 0; i < 4; i++) {
        Particle p;
        p.pos = eye() + look() * .45 - Vec3{0, .22, 0};
        p.velocity = Vec3{r.range(-1, 1), r.range(.4, 1.6), r.range(-1, 1)} + velocity_;
        p.life = r.range(.3, .6);
        p.size = r.range(.025, .045);
        p.color = r.pick(boxes).color;
        p.layer = -2;
        p.gravity = 9;
        p.fade = false;
        level_.particles().add(std::move(p));
      }
    }
  }
  if (actionTime_ < kEatSeconds) return;
  action_ = Action::None;
  useWait_ = .3;
  if (const Nutrition* n = held().item->nutrition()) nourish(*n);
  level_.report({GameEvent::Type::Ate, held().item->key()});
  consumeHeld();
}

void Player::shootArrow(double pull) {
  const Item& arrow = ItemRegistry::get()["arrow"];
  if (!building() && !inventory_.remove(arrow, 1)) return;
  const Vec3 dir = look();
  level_.entities().spawn<Arrow>(eye() - Vec3{0, .1, 0} + dir * .4, dir * (12 + 24 * pull) + Vec3{velocity_.x, 0, velocity_.z} * .5, 3 + 4 * pull);
  level_.audio().playAt(Sound::BowShoot, eye(), {.5 + pull * .5, .9 + pull * .2});
  wearHeld();
  swing();
}

void Player::pickTarget() {
  if (!target_) return;
  const Item* item = ItemRegistry::get().find(level_.world().blockAt(target_->pos).itemKey());
  if (!item) return;
  for (int i = 0; i < kSlots; i++)
    if (inventory_[i] && inventory_[i].item == item) {
      if (i < kHotbar) return select(i);
      std::swap(inventory_[i], inventory_[selected_]);
      return;
    }
  if (!building()) return;
  // 建造模式：背包裡沒有也能直接取得，優先放進空的快捷格
  int slot = selected_;
  for (int i = 0; i < kHotbar && inventory_[slot]; i++) slot = i;
  if (inventory_[slot]) slot = selected_;
  inventory_[slot] = {item, 1, 0};
  select(slot);
}

}  // namespace fy
