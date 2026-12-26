// 方嶼 — 生物的共同基礎：外型、步行、視線與近身攻擊
#pragma once

#include <string>

#include "entity/Entity.h"
#include "world/Block.h"

namespace fy {

// 每一種生物的固定數值
struct MobSpec {
  std::string key, name;
  double halfWidth, height, health;
  double walkSpeed, runSpeed;
  double gait;                      // 每走一格腳擺動多少
  double damage = 0;
  double eyeHeight = 0;             // 0 代表依身高推算
  std::vector<std::string> diet = {};
  std::vector<DropRule> drops = {};
  std::optional<Sound> voice = std::nullopt;
  int herdMin = 1, herdMax = 1;
};

class Mob : public LivingEntity {
 public:
  Mob(Level& level, const MobSpec& spec, const Vec3& pos);

  const MobSpec& spec() const { return spec_; }
  virtual bool hostile() const { return false; }
  virtual bool persistent() const { return false; }  // 玩家在意的生物：不會自己消失，也會存檔

  bool targetable() const override { return true; }
  bool blocksPlacement() const override { return true; }
  void onAttack(Player&, const Vec3& direction) override;
  bool hurt(const Damage& d) override;
  void draw(EntityPainter& painter) const override;

  SaveKind saveKind() const override { return persistent() ? SaveKind::Mob : SaveKind::None; }
  void save(ByteWriter& out) const override;
  virtual void load(ByteReader& in);

 protected:
  void update(double dt) final;  // 共同流程；差異交給 think()

  // ── 由子類別覆寫 ──
  virtual void think(double dt) = 0;
  virtual const Model& model() const = 0;
  virtual Pose pose() const = 0;
  virtual double modelScale() const { return 1.0 / 16; }
  virtual double bodyPitch() const { return 0; }
  virtual double bodyRoll() const { return 0; }
  virtual double glowBoost() const { return 1; }
  virtual double damageTaken(const Damage& d) const { return d.amount; }
  virtual void onInjured(const Damage&) {}
  virtual void onDeath() {}               // 被打倒時的額外效果
  virtual bool dropsLoot() const { return true; }
  virtual bool feelsFall() const { return true; }

  // ── 行動 ──
  enum class Path : u8 { Clear, Hop, Blocked, Danger };
  Path probe(double dx, double dz, bool careful) const;  // 前方一格能不能走
  // 朝 heading 前進，自動跳上一格並繞過障礙；careful 時不會走下懸崖或下水。回傳是否走得動
  bool walk(double dt, double heading, double speed, bool careful);
  void halt(double dt) { slowDown(8, dt); }
  void turn(double heading, double rate, double dt) { yaw_ += wrapAngle(heading - yaw_) * approach(rate, dt); }
  double headingTo(const Vec3& p) const { return yawToward(p.x - body_.pos.x, p.z - body_.pos.z); }
  void die(bool quietly);
  void speak(double pitch = 1, double volume = 1) const;

  // ── 對玩家的感知 ──
  Player& player() const;
  double playerDistance() const { return playerDistance_; }
  bool seesPlayer(double dt);  // 每 .35 秒檢查一次視線
  bool lastSawPlayer() const { return sees_; }
  // 近身攻擊；攻擊動作進行中回傳 true
  bool melee(double dt, double reach, DamageCause cause);
  bool striking() const { return strike_ > 0; }

  enum class Mood : u8 { Rest, Roam };
  Mood mood_ = Mood::Rest;
  double moodTime_;          // 目前狀態還剩多久
  double heading_;           // 閒晃的方向
  double stride_, strideAmount_ = 0;  // 步伐相位與幅度
  double cooldown_ = 1;      // 距離下次攻擊
  double detour_ = 0;        // 繞路剩餘時間

 private:
  const MobSpec& spec_;
  double playerDistance_ = 1e9;
  double voiceTime_, sightTime_, strike_ = 0, burn_ = 0, blocked_ = 0;
  int detourSide_ = 1;
  bool sees_ = false;
};

}  // namespace fy
