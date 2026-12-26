// 方嶼 — 夜裡與洞穴中的怪物
#pragma once

#include "entity/Mob.h"

namespace fy {

class Monster : public Mob {
 public:
  using Mob::Mob;
  bool hostile() const override { return true; }

 protected:
  void think(double dt) final;
  virtual void prowl(double dt) = 0;     // 各自的行動方式
  virtual double senseRange() const = 0; // 多遠會注意到玩家
  void onInjured(const Damage& d) override;
  void loiter(double dt, double restMin, double restMax, double roamMin, double roamMax);
  bool canHunt() const;

  double alert_ = 0;  // 記得玩家位置的剩餘時間
};

// 霧魅：從霧中走出，會化霧突進，但怕光
class Wraith : public Monster {
 public:
  Wraith(Level& level, const Vec3& pos) : Monster(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  void prowl(double dt) override;
  double senseRange() const override;
  const Model& model() const override;
  Pose pose() const override;
  bool feelsFall() const override { return false; }

 private:
  void hunt(double dt);
  bool wither(double dt);  // 被光灼傷；消散時回傳 true
  double withering_ = 0, dash_ = 0;
  int orbit_ = 1;
};

// 岩蟹：看不見，靠腳步震動找人；硬殼要用鎬子敲
class RockCrab : public Monster {
 public:
  RockCrab(Level& level, const Vec3& pos) : Monster(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  void prowl(double dt) override;
  double senseRange() const override { return 26; }
  double damageTaken(const Damage& d) const override;
  const Model& model() const override;
  Pose pose() const override;
};

// 燐火：飄在空中保持距離，吐出火球；碰到水就熄滅
class Wisp : public Monster {
 public:
  Wisp(Level& level, const Vec3& pos) : Monster(level, spec(), pos) {}
  static const MobSpec& spec();
  void draw(EntityPainter& painter) const override;

 protected:
  void prowl(double dt) override;
  double senseRange() const override { return 20; }
  const Model& model() const override;
  Pose pose() const override;
  double glowBoost() const override { return 1 + charge_ * 1.6; }
  bool feelsFall() const override { return false; }
  void onDeath() override;

 private:
  void shoot();
  double charge_ = 0;
};

}  // namespace fy
