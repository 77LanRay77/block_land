// 方嶼 — 動物：可以餵食、馴養與繁殖
#pragma once

#include "entity/Mob.h"

namespace fy {

class Animal : public Mob {
 public:
  using Mob::Mob;

  bool persistent() const override { return tame_ || keep_; }
  bool onUse(Player& player) override;  // 餵食
  bool feed(const std::string& itemKey);
  void save(ByteWriter& out) const override;
  void load(ByteReader& in) override;

  bool tame() const { return tame_; }
  bool adult() const { return growth_ >= 1; }
  void makeBaby(double growth = .02);
  void adopt(const Vec3& home);

 protected:
  void onInjured(const Damage& d) override;
  bool dropsLoot() const override { return adult(); }
  double modelScale() const override { return Mob::modelScale() * (.5 + .5 * growth_); }

  void think(double dt) final;
  virtual void live(double dt) = 0;             // 各種動物自己的作息
  virtual bool fightsBack() const { return false; }
  bool wantsPlayerFood() const;                 // 玩家手上拿著愛吃的東西
  bool courting(double dt);                     // 吃飽的兩隻會走近彼此，生下寶寶
  void showLove(int count = 7) const;
  std::optional<Vec3> homeIfFar() const;

  double flee_ = 0, anger_ = 0;

 private:
  void resize();
  double growth_ = 1, fed_ = 0;
  bool tame_ = false, keep_ = false;
  Vec3 home_;
};

// 四隻腳走路的陸生動物
class LandAnimal : public Animal {
 public:
  using Animal::Animal;

 protected:
  void live(double dt) final;
  Pose pose() const override;
  virtual double shyness() const { return 0; }  // 玩家多近會被嚇跑
  virtual bool grazes() const { return true; }
  virtual double headDip() const { return .5; }   // 低頭吃草時的角度
  virtual double headDrop() const { return 1; }   // 低頭時往下移多少
  virtual DamageCause attackCause() const { return DamageCause::Boar; }

 private:
  double graze_ = 0;
};

class Deer : public LandAnimal {
 public:
  Deer(Level& level, const Vec3& pos) : LandAnimal(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  const Model& model() const override;
  double shyness() const override { return 6.5; }
  double headDip() const override { return 1.15; }
  double headDrop() const override { return 2.4; }
};

class Boar : public LandAnimal {
 public:
  Boar(Level& level, const Vec3& pos) : LandAnimal(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  const Model& model() const override;
  bool fightsBack() const override { return true; }
};

class Bear : public LandAnimal {
 public:
  Bear(Level& level, const Vec3& pos) : LandAnimal(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  const Model& model() const override;
  bool fightsBack() const override { return true; }
  bool grazes() const override { return false; }
  DamageCause attackCause() const override { return DamageCause::Bear; }
};

// 台灣藍鵲：在地上跳步，受驚就飛到樹梢
class Magpie : public Animal {
 public:
  Magpie(Level& level, const Vec3& pos) : Animal(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  void live(double dt) override;
  const Model& model() const override;
  Pose pose() const override;
  double bodyPitch() const override { return flying_ ? std::clamp(velocity_.y * .07, -.5, .5) : 0; }
  bool feelsFall() const override { return false; }

 private:
  void takeOff();
  void fly(double dt);
  bool flying_ = false;
  double airTime_ = 0, glance_ = 0;
  Vec3 perch_;
};

// 綠蠵龜：沙灘上慢慢爬，水裡優游
class SeaTurtle : public Animal {
 public:
  SeaTurtle(Level& level, const Vec3& pos) : Animal(level, spec(), pos) {}
  static const MobSpec& spec();

 protected:
  void live(double dt) override;
  const Model& model() const override;
  Pose pose() const override;
  double bodyPitch() const override { return swimming_ ? std::clamp(velocity_.y * .3, -.6, .6) : 0; }

 private:
  bool swimming_ = false;
  double dive_ = 0;
};

class Fish : public Mob {
 public:
  Fish(Level& level, const Vec3& pos, int variant) : Mob(level, spec(), pos), variant_(variant) {}
  static const MobSpec& spec();

 protected:
  void think(double dt) override;
  const Model& model() const override;
  Pose pose() const override;
  double modelScale() const override { return .055; }
  double bodyPitch() const override { return stranded_ > 0 ? 0 : std::clamp(velocity_.y * .3, -.6, .6); }
  double bodyRoll() const override { return stranded_ > 0 ? 1.5 : 0; }

 private:
  int variant_;
  double stranded_ = 0, dive_ = 0, flee_ = 0;
};

}  // namespace fy
