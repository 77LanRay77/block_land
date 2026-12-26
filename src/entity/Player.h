// 方嶼 — 玩家：移動、生理狀態、挖掘、放置與使用物品
#pragma once

#include "entity/Entity.h"
#include "item/Inventory.h"

namespace fy {

class Bobber;
class Raft;

enum class Hand : u8 { Main, Off };  // 主手拿著快捷欄選到的那一格，副手另有一格

// 一幀的操作，由介面層從鍵盤滑鼠轉換而來（自動測試也能直接填寫）
struct PlayerInput {
  double strafe = 0, forward = 0;  // -1 到 1
  double turn = 0, tilt = 0;       // 視角變化（弧度）
  bool jump = false, jumpPressed = false, sprint = false, crouch = false;
  bool attack = false, attackPressed = false;
  bool use = false, usePressed = false;
  bool pick = false;               // 中鍵：選取指著的方塊
  bool drop = false, dropAll = false;
  bool swapHands = false;          // 主手與副手的東西互換
  int slot = -1, scroll = 0;
};

class Player : public LivingEntity {
 public:
  static constexpr int kHotbar = 8, kSlots = 32;
  static constexpr double kMaxSatiety = 20;

  Player(Level& level, const Vec3& spawn);

  void tick(const PlayerInput& input, double dt);  // 取代 step()：帶著這一幀的操作
  void draw(EntityPainter&) const override {}      // 由 PlayerView 負責

  // ── 狀態 ──
  bool building() const;                                         // 建造模式
  bool ignoredByMobs() const { return building() || !alive(); }
  bool crouching() const { return crouching_; }
  bool sprinting() const { return sprinting_; }
  bool flying() const { return flying_; }
  bool swimming() const { return fluid_ != Fluid::None; }
  double noise() const { return noise_; }                        // 腳步震動，岩蟹會察覺
  double satiety() const { return satiety_; }
  double air() const { return air_; }                            // 0–1
  double swiftness() const { return swift_; }                    // 腳步輕快的剩餘秒數
  double hurtTime() const { return hurtTime_; }
  Fluid eyeFluid() const { return eyeFluid_; }
  double pitch() const { return pitch_; }
  Vec3 eye() const { return body_.pos + Vec3{0, eyeHeight_, 0}; }
  Vec3 look() const { return lookDirection(yaw_, pitch_); }
  Direction facing() const;
  void face(double yaw, double pitch);
  double stepOffset() const { return stepOffset_; }              // 跨上台階後，鏡頭還要補上的高度
  double walked() const { return walked_; }                      // 累計步行距離，驅動擺動動畫

  // ── 傷害 ──
  bool hurt(const Damage& d) override;
  void onBlast(const Vec3& center, double strength, double damage) override;
  double protection() const;
  DamageCause causeOfDeath() const { return cause_; }
  void respawn(const Vec3& at);
  void teleport(const Vec3& at);
  void nourish(const Nutrition& n);
  void setSpawnPoint(BlockPos p) { spawnPoint_ = p; }
  const std::optional<BlockPos>& spawnPoint() const { return spawnPoint_; }

  // ── 物品 ──
  Inventory& inventory() { return inventory_; }
  const Inventory& inventory() const { return inventory_; }
  int selected() const { return selected_; }
  void select(int slot);
  Inventory& offhand() { return offhand_; }  // 只有一格；和背包用同一種類別，搬動物品的畫面可以直接沿用
  const Inventory& offhand() const { return offhand_; }
  const ItemStack& held(Hand hand = Hand::Main) const { return hand == Hand::Main ? inventory_[selected_] : offhand_[0]; }
  const ItemStack& inUse() const { return held(hand_); }  // 正在使用的那隻手拿著的東西
  Hand handInUse() const { return hand_; }
  void swapHands();
  int heldGlow() const;                     // 兩隻手裡比較亮的那個
  bool carries(std::string_view itemKey) const;
  int spend(const Item& item, int count);   // 從身上拿走，先用副手的；回傳實際拿走多少
  bool canTake(const Item& item) const { return inventory_.hasRoomFor(item) || (offhand_.has(item) && offhand_.hasRoomFor(item)); }
  int take(const ItemStack& stack);         // 放進背包，回傳放不下的數量
  void takeOrDrop(const ItemStack& stack);  // 放不下的掉在腳邊
  void putBack(ItemStack stack);            // 收回原本就在手上的東西，不算新取得的
  void consumeHeld(int count = 1);          // 用掉正在使用的東西；建造模式不會消耗
  void wearHeld(int amount = 1);
  void throwItem(ItemStack stack);          // 往前丟出

  // ── 由物品觸發的動作 ──
  void startEating();
  void startDrawingBow();
  double attackDamage() const;
  void swing(Hand hand = Hand::Main);
  Bobber* bobber() const { return bobber_; }
  void setBobber(Bobber* b) { bobber_ = b; }

  // ── 載具 ──
  Raft* vehicle() const { return vehicle_; }
  void ride(Raft& raft);
  void dismount();
  void onEntityRemoved(const Entity& e);  // 避免留下失效的指標

  // ── 給畫面讀取的進度 ──
  const std::optional<RayHit>& target() const { return target_; }
  Entity* targetEntity() const { return targetEntity_; }
  struct Digging {
    BlockPos pos;
    double progress;
  };
  std::optional<Digging> digging() const { return digProgress_ > 0 ? std::optional(Digging{digPos_, digProgress_}) : std::nullopt; }
  double eatingProgress() const { return action_ == Action::Eat ? actionTime_ / kEatSeconds : 0; }
  double bowPull() const { return action_ == Action::Draw ? std::min(1.0, actionTime_ / kDrawSeconds) : 0; }
  double swingProgress(Hand hand = Hand::Main) const { return swingHand_ == hand ? swing_ : 0; }  // 0–1，0 代表沒有揮動
  double attackReadiness() const { return attackSpan_ > 0 ? 1 - std::max(0.0, attackWait_) / attackSpan_ : 1; }

  void save(ByteWriter& out) const override;
  void load(ByteReader& in, u32 version);

 protected:
  void update(double dt) override;

 private:
  static constexpr double kEatSeconds = 1.2, kDrawSeconds = .9, kSwingSeconds = .28;
  static constexpr double kStandHeight = 1.8, kCrouchHeight = 1.5, kStandEye = 1.62, kCrouchEye = 1.32;

  // 移動
  void updateStance(double dt);
  void move(double dt);
  void swim(const Vec3& wish, double dt);
  void fly(const Vec3& wish, double dt);
  void keepFromFalling(Vec3& delta) const;  // 蹲下時不會走出邊緣
  void land(double speed);
  void footsteps(double distance);
  void rideAlong(double dt);
  // 生理
  void metabolize(double dt);
  void breathe(double dt);
  void burn(double dt);
  void die(DamageCause cause);
  // 動作
  double reach() const { return building() ? 6 : 4.8; }
  std::optional<RayHit> aimWith(const ItemStack& stack) const;  // 拿著這樣東西時，準心會停在哪裡
  void updateTarget();
  void updateActions(double dt);
  void attack();
  void dig(double dt);
  void stopDigging();
  void useHeld();
  template <class F> bool withEitherHand(F&& act);  // 先試主手，沒有事情可做才輪到副手
  void continueAction(double dt);
  void cancelAction();
  void shootArrow(double pull);
  void pickTarget();

  PlayerInput input_;
  double pitch_ = 0;
  Inventory inventory_{kSlots}, offhand_{1};
  int selected_ = 0;
  Hand hand_ = Hand::Main;  // 正在使用哪隻手；只有使用副手的那段時間會是 Off
  ItemStack& stackInUse() { return hand_ == Hand::Main ? inventory_[selected_] : offhand_[0]; }

  double satiety_ = kMaxSatiety, air_ = 1, swift_ = 0;
  double healTime_ = 0, hungerTime_ = 0, drownTime_ = 0, burnTime_ = 0;
  DamageCause cause_ = DamageCause::Attack;
  std::optional<BlockPos> spawnPoint_;

  bool crouching_ = false, sprinting_ = false, flying_ = false, tapSprint_ = false, wasForward_ = false;
  double lastForwardTap_ = -1, lastJumpTap_ = -1, airborne_ = 0;
  double eyeHeight_ = kStandEye, stepOffset_ = 0, walked_ = 0, stepDistance_ = 0, noise_ = 0;
  Fluid eyeFluid_ = Fluid::None;

  std::optional<RayHit> target_;
  Entity* targetEntity_ = nullptr;
  BlockPos digPos_;
  double digProgress_ = 0, digWait_ = 0, digSound_ = 0;
  double attackWait_ = 0, attackSpan_ = 0, useWait_ = 0, swing_ = 0;
  Hand swingHand_ = Hand::Main;
  enum class Action : u8 { None, Eat, Draw };
  Action action_ = Action::None;
  void begin(Action action);
  double actionTime_ = 0, munch_ = 0;
  const Item* actionItem_ = nullptr;

  Raft* vehicle_ = nullptr;
  Bobber* bobber_ = nullptr;
};

}  // namespace fy
