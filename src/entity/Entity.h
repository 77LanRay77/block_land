// 方嶼 — 實體：世界裡所有會動的東西
//
//   Entity ─┬─ LivingEntity ─┬─ Player
//           │                └─ Mob ─┬─ Animal ─┬─ LandAnimal ── Deer、Boar、Bear
//           │                        │          ├─ Magpie
//           │                        │          └─ SeaTurtle
//           │                        ├─ Fish
//           │                        └─ Monster ── Wraith、RockCrab、Wisp
//           ├─ Projectile ── Arrow、Fireball
//           └─ ItemEntity、FallingBlockEntity、PrimedCracker、SkyLantern、Rocket、Raft、Basket、Bobber
#pragma once

#include <optional>

#include "audio/Sound.h"
#include "entity/EntityPainter.h"
#include "world/Physics.h"

namespace fy {

class ByteReader;
class ByteWriter;
class Level;
class Player;
struct ItemStack;

class Entity {
 public:
  // 需要寫進存檔的種類；None 代表離開遊戲就消失
  enum class SaveKind : u8 { None, Mob, Item, Raft, Basket };

  Entity(Level& level, const Vec3& pos, double halfWidth, double height);
  virtual ~Entity() = default;
  Entity(const Entity&) = delete;
  Entity& operator=(const Entity&) = delete;

  // 由 EntityManager 每幀呼叫：推進時間、更新行為、重新取樣光照
  void step(double dt);
  virtual void draw(EntityPainter& painter) const = 0;
  virtual double drawDistance(double fogEnd) const { return fogEnd + 10; }

  // ── 與玩家的互動 ──
  virtual bool targetable() const { return false; }        // 準心能不能選到
  virtual bool blocksPlacement() const { return false; }   // 佔著位置，不能放方塊
  virtual bool onUse(Player&) { return false; }            // 對它按右鍵
  virtual void onAttack(Player&, const Vec3& /*direction*/) {}  // 對它按左鍵
  virtual void onBlast(const Vec3& center, double strength, double damage);

  // ── 存檔 ──
  virtual SaveKind saveKind() const { return SaveKind::None; }
  virtual void save(ByteWriter&) const {}

  // ── 狀態 ──
  int id() const { return id_; }
  const Vec3& pos() const { return body_.pos; }
  Vec3 center() const { return body_.pos + Vec3{0, body_.height / 2, 0}; }
  AABB box() const { return body_.box(); }
  double halfWidth() const { return body_.halfWidth; }
  double height() const { return body_.height; }
  bool onGround() const { return body_.onGround; }
  Fluid fluid() const { return fluid_; }
  const Vec3& velocity() const { return velocity_; }
  double yaw() const { return yaw_; }
  double age() const { return age_; }
  bool removed() const { return removed_; }
  void remove() { removed_ = true; }
  void push(const Vec3& dv) { velocity_ += dv; }
  void shove(const Vec3& distance);  // 被活塞推著走
  double distanceTo(const Vec3& p) const { return (p - body_.pos).length(); }
  double horizontalDistanceTo(const Vec3& p) const { return (p - body_.pos).horizontalLength(); }

  // 射線與包圍盒的交點距離；pad 為額外的寬容範圍
  std::optional<double> hitBy(const Vec3& origin, const Vec3& direction, double reach, double pad) const;

 protected:
  struct Motion {
    double gravity = 26;
    double step = 0;        // 可自動跨上的高度
    double buoyancy = 1.5;  // 在水中趨近的上升速度
    double waterline = .55; // 身體多高處要泡到水才算在水中
  };

  virtual void update(double dt) = 0;
  // 標準的重力、浮力與碰撞；落地時把撞擊速度記在 landingSpeed_
  void applyPhysics(double dt, const Motion& m);
  void applyPhysics(double dt) { applyPhysics(dt, Motion{}); }
  void slowDown(double rate, double dt);  // 水平方向的摩擦
  BlockPos blockPos() const { return BlockPos::of(body_.pos); }
  Shade shade() const { return {skyLight_, blockLight_, 0, 1}; }
  void sampleLight(double dt);

  Level& level_;
  Body body_;
  Vec3 velocity_;
  double yaw_ = 0;
  double age_ = 0;
  double landingSpeed_ = 0;  // 這一幀落地的速度（負值）
  Fluid fluid_ = Fluid::None;
  double skyLight_ = 1, blockLight_ = 0;

 private:
  static int nextId_;
  int id_;
  bool removed_ = false;
};

// ───────────────────────── 有生命的實體 ─────────────────────────

enum class DamageCause : u8 { Attack, Pick, Arrow, Fall, Drown, Lava, Hunger, Blast, Light, Wraith, Crab, Wisp, Boar, Bear, Trap, Void };

struct Damage {
  double amount = 1;
  DamageCause cause = DamageCause::Attack;
  Vec3 push{};  // 擊退方向（已含強度）

  bool byPlayer() const { return cause == DamageCause::Attack || cause == DamageCause::Pick || cause == DamageCause::Arrow; }
};

class LivingEntity : public Entity {
 public:
  LivingEntity(Level& level, const Vec3& pos, double halfWidth, double height, double maxHealth)
      : Entity(level, pos, halfWidth, height), health_(maxHealth), maxHealth_(maxHealth) {}

  double health() const { return health_; }
  double maxHealth() const { return maxHealth_; }
  bool alive() const { return health_ > 0; }
  // 回傳是否真的受到傷害（可能正在無敵時間或免疫）
  virtual bool hurt(const Damage& d) = 0;
  virtual void heal(double amount) { health_ = std::min(maxHealth_, health_ + amount); }
  void onBlast(const Vec3& center, double strength, double damage) override;

 protected:
  Shade shade() const {
    Shade s = Entity::shade();
    s.hurt = hurtTime_ > 0 ? std::min(1.0, hurtTime_ * 3) : 0;
    return s;
  }

  double health_, maxHealth_;
  double hurtTime_ = 0;
};

}  // namespace fy
