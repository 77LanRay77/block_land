// 方嶼 — 沒有生命的實體：掉落物、投射物、爆竹、天燈、竹筏…
#pragma once

#include "entity/Entity.h"
#include "item/Inventory.h"

namespace fy {

class ItemEntity : public Entity {
 public:
  static constexpr double kGravity = 20, kAirDrag = .6;

  ItemEntity(Level& level, const Vec3& pos, const ItemStack& stack, const Vec3& velocity, double pickupDelay);
  void draw(EntityPainter& painter) const override;
  SaveKind saveKind() const override { return age_ < 200 ? SaveKind::Item : SaveKind::None; }
  void save(ByteWriter& out) const override;

  const ItemStack& stack() const { return stack_; }
  bool absorb(const ItemStack& more);  // 併入同類物品

 protected:
  void update(double dt) override;

 private:
  ItemStack stack_;
  double wait_, spin_;
};

class FallingBlockEntity : public Entity {
 public:
  FallingBlockEntity(Level& level, BlockPos p, BlockId block);
  void draw(EntityPainter& painter) const override;

 protected:
  void update(double dt) override;

 private:
  BlockId block_;
};

// ── 投射物 ──
class Projectile : public Entity {
 public:
  Projectile(Level& level, const Vec3& pos, const Vec3& velocity);

 protected:
  void aim();  // 讓造型朝向飛行方向
  double pitch_ = 0;
};

class Arrow : public Projectile {
 public:
  // stray：不是玩家射的，也會傷到玩家（發射器）
  Arrow(Level& level, const Vec3& pos, const Vec3& velocity, double damage, bool stray = false) : Projectile(level, pos, velocity), damage_(damage), stray_(stray) {}
  void draw(EntityPainter& painter) const override;

 protected:
  void update(double dt) override;

 private:
  void rest();  // 插在方塊上，等玩家撿回
  double damage_;
  bool stray_;
  std::optional<BlockPos> stuckIn_;
};

class Fireball : public Projectile {
 public:
  using Projectile::Projectile;
  void draw(EntityPainter& painter) const override;

 protected:
  void update(double dt) override;
};

// ── 火藥 ──
class PrimedCracker : public Entity {
 public:
  PrimedCracker(Level& level, const Vec3& pos, double fuse, const Vec3& velocity = {});
  void draw(EntityPainter& painter) const override;

 protected:
  void update(double dt) override;

 private:
  double fuse_;
};

class Rocket : public Entity {  // 升空後炸開成煙火
 public:
  Rocket(Level& level, const Vec3& pos, const Vec3& velocity, double fuse);
  void draw(EntityPainter& painter) const override;
  double drawDistance(double) const override { return 400; }

 protected:
  void update(double dt) override;

 private:
  void burst();
  double fuse_;
};

class SkyLantern : public Entity {
 public:
  SkyLantern(Level& level, const Vec3& pos, double yaw);
  void draw(EntityPainter& painter) const override;
  double drawDistance(double) const override { return 500; }

 protected:
  void update(double dt) override;
};

// ── 載具與容器 ──
class Raft : public Entity {
 public:
  Raft(Level& level, const Vec3& pos, double yaw);
  void draw(EntityPainter& painter) const override;
  bool targetable() const override { return true; }
  bool blocksPlacement() const override { return true; }
  bool onUse(Player& player) override;                          // 上船
  void onAttack(Player& player, const Vec3& direction) override;  // 收回物品欄
  SaveKind saveKind() const override { return SaveKind::Raft; }
  void save(ByteWriter& out) const override;

  void steer(double forward, double turn, bool hurry);
  Vec3 seat() const { return body_.pos + Vec3{0, .32, 0}; }
  double turnRate() const { return turn_; }

 protected:
  void update(double dt) override;

 private:
  std::optional<double> waterLevel() const;
  double turn_ = 0, row_ = 0, wantForward_ = 0, wantTurn_ = 0;
  int strokes_ = 0;
  bool hurry_ = false;
};

class Basket : public Entity {  // 倒下時留在原地的背簍，裝著所有東西
 public:
  static constexpr int kSlots = 33;  // 背包的 32 格，加上副手
  Basket(Level& level, const Vec3& pos);
  void draw(EntityPainter& painter) const override;
  bool targetable() const override { return true; }
  bool onUse(Player& player) override;
  void onBlast(const Vec3&, double, double) override {}
  SaveKind saveKind() const override { return SaveKind::Basket; }
  void save(ByteWriter& out) const override;
  void load(ByteReader& in) { items_.load(in); }
  Inventory& items() { return items_; }

 protected:
  void update(double dt) override;

 private:
  Inventory items_{kSlots};
};

class Bobber : public Entity {  // 釣魚浮標
 public:
  Bobber(Level& level, const Vec3& pos, const Vec3& velocity);
  void draw(EntityPainter& painter) const override;
  bool reelIn();  // 收竿；時機正確就釣起東西並回傳 true

 protected:
  void update(double dt) override;

 private:
  bool biting() const { return bite_ < 0 && bite_ > -1.25; }
  double bite_ = 1;
  bool floating_ = false, rang_ = false;
};

}  // namespace fy
