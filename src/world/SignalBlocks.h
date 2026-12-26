// 方嶼 — 會送出或接收訊號的方塊
//
//   來源　硃砂磚、硃砂火把、拉桿、按鈕、壓力板、偵測器
//   線路　硃砂線、延遲器
//   機關　硃砂燈、活塞、發射器、音磚（門和爆竹筒在 BlockTypes.h）
#pragma once

#include "world/BlockTypes.h"
#include "world/Signal.h"

namespace fy {

// ── 線路 ──
class WireBlock : public SupportedBlock {
 public:
  WireBlock(BlockProps p, int strength) : SupportedBlock(std::move(p), Support::Any), strength_(strength) {}
  int strength() const { return strength_; }
  void onNeighborChanged(World&, BlockPos) const override;  // 交給 WireNetwork 整片結算
  int signal(const World&, BlockPos, int face) const override;
  int strongSignal(const World& world, BlockPos p, int face) const override { return signal(world, p, face); }
  bool sendsSignal() const override { return true; }
  int wireSides() const override { return 0xF; }
  void collisionBoxes(const World&, BlockPos, std::vector<BlockBox>& out) const override { out.push_back({0, 0, 0, 16, 1, 16}); }

 protected:
  bool canStandOn(BlockId below) const override;

 private:
  int strength_;
};

class RepeaterBlock : public SupportedBlock {  // 讓訊號重新變強，也能延後一段時間；只往一個方向走
 public:
  static constexpr int kMaxDelay = 4, kTicksPerStep = 2;
  static std::string keyOf(Direction out, int delay, bool on);

  RepeaterBlock(BlockProps p, Direction out, int delay, bool on) : SupportedBlock(std::move(p), Support::Any), out_(out), delay_(delay), on_(on) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;  // 調整延遲
  int signal(const World&, BlockPos, int face) const override { return on_ && face == faceOf(out_) ? signal::kMax : 0; }
  int strongSignal(const World& world, BlockPos p, int face) const override { return signal(world, p, face); }
  bool sendsSignal() const override { return true; }
  bool readsSignal() const override { return true; }
  int wireSides() const override { return 1 << static_cast<int>(out_) | 1 << static_cast<int>(opposite(out_)); }

 protected:
  bool canStandOn(BlockId below) const override;

 private:
  bool fed(const World&, BlockPos) const;  // 背後有沒有訊號
  Direction out_;
  int delay_;
  bool on_;
};

// ── 來源 ──
class SignalSourceBlock : public Block {  // 硃砂磚：永遠有訊號
 public:
  using Block::Block;
  int signal(const World&, BlockPos, int) const override { return signal::kMax; }
  bool conducts() const override { return false; }
  bool sendsSignal() const override { return true; }
  int wireSides() const override { return 0xF; }
};

// 貼在某一面上的小零件；support 是撐住它的那一面
class AttachedBlock : public Block {
 public:
  AttachedBlock(BlockProps p, int support) : Block(std::move(p)), support_(support) {}
  bool canSurvive(const World& world, BlockPos p) const override { return holds(world, p, support_); }
  void onNeighborChanged(World&, BlockPos) const override;
  bool sendsSignal() const override { return true; }
  int wireSides() const override { return 0xF; }

 protected:
  static bool holds(const World&, BlockPos, int support);
  static std::optional<int> supportFor(const PlacementContext&);  // 先試點到的那一面，不行就放在地上
  virtual void refresh(World&, BlockPos) const {}                 // 還貼得住，但四周有變化
  int support_;
};

class SignalTorchBlock : public AttachedBlock {  // 平常亮著；底座帶電時反而熄滅
 public:
  static std::string keyOf(int support, bool lit);
  SignalTorchBlock(BlockProps p, int support, bool lit) : AttachedBlock(std::move(p), support), lit_(lit) {}
  bool lit() const { return lit_; }
  BlockId stateForPlacement(const PlacementContext&) const override;
  void onScheduledTick(World&, BlockPos) const override;
  int signal(const World&, BlockPos, int face) const override { return lit_ && face != support_ ? signal::kMax : 0; }
  int strongSignal(const World&, BlockPos, int face) const override { return lit_ && face == 2 ? signal::kMax : 0; }
  bool readsSignal() const override { return true; }

 protected:
  void refresh(World&, BlockPos) const override;

 private:
  static constexpr int kDelay = 2;
  int support() const { return support_; }
  bool lit_;
};

// 打開時往四周送出訊號，也讓貼著的方塊帶電
class SwitchBlock : public AttachedBlock {
 public:
  SwitchBlock(BlockProps p, int support, bool on) : AttachedBlock(std::move(p), support), on_(on) {}
  bool usable() const override { return true; }
  int signal(const World&, BlockPos, int) const override { return on_ ? signal::kMax : 0; }
  int strongSignal(const World&, BlockPos, int face) const override { return on_ && face == support_ ? signal::kMax : 0; }

 protected:
  bool on_;
};

class LeverBlock : public SwitchBlock {
 public:
  static std::string keyOf(int support, bool alongX, bool on);
  LeverBlock(BlockProps p, int support, bool alongX, bool on) : SwitchBlock(std::move(p), support, on), alongX_(alongX) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  bool onUse(const BlockUse&) const override;

 private:
  bool alongX_;  // 在地上或天花板時，握把沿著東西向擺動
};

class ButtonBlock : public SwitchBlock {  // 按下後過一會兒自己彈回來
 public:
  static std::string keyOf(const std::string& item, int support, bool pressed);
  ButtonBlock(BlockProps p, int support, bool pressed, int ticks) : SwitchBlock(std::move(p), support, pressed), ticks_(ticks) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  bool onUse(const BlockUse&) const override;
  void onScheduledTick(World&, BlockPos) const override;

 protected:
  void refresh(World&, BlockPos) const override;

 private:
  int ticks_;
};

class PlateBlock : public SupportedBlock {  // 壓力板：有東西站在上面就送出訊號
 public:
  static constexpr int kReleaseTicks = 20;
  PlateBlock(BlockProps p, bool pressed, bool livingOnly) : SupportedBlock(std::move(p), Support::Any), pressed_(pressed), livingOnly_(livingOnly) {}
  bool livingOnly() const { return livingOnly_; }  // 石頭做的比較硬，掉落物壓不動
  void press(World&, BlockPos) const;              // 由關卡在有東西踩上來時呼叫
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  int signal(const World&, BlockPos, int) const override { return pressed_ ? signal::kMax : 0; }
  int strongSignal(const World&, BlockPos, int face) const override { return pressed_ && face == 3 ? signal::kMax : 0; }
  bool sendsSignal() const override { return true; }
  int wireSides() const override { return 0xF; }

 private:
  bool pressed_, livingOnly_;
};

class ObserverBlock : public Block {  // 偵測器：盯著的那一格一有變化，就從背後送出短短一下訊號
 public:
  static constexpr int kPulseTicks = 2;
  static std::string keyOf(int face, bool on);
  ObserverBlock(BlockProps p, int face, bool on) : Block(std::move(p)), face_(face), on_(on) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  int signal(const World&, BlockPos, int face) const override { return on_ && face == oppositeFace(face_) ? signal::kMax : 0; }
  int strongSignal(const World& world, BlockPos p, int face) const override { return signal(world, p, face); }
  bool conducts() const override { return false; }
  bool sendsSignal() const override { return true; }
  int wireSides() const override;
  int watchedFace() const override { return face_; }

 private:
  int face_;
  bool on_;
};

// ── 機關 ──
class SignalLampBlock : public Block {
 public:
  SignalLampBlock(BlockProps p, bool on) : Block(std::move(p)), on_(on) {}
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  bool readsSignal() const override { return true; }

 private:
  static constexpr int kFadeTicks = 4;  // 訊號閃得快時不會跟著閃
  bool on_;
};

class PistonBlock : public Block {
 public:
  static constexpr int kReach = 12;  // 一次最多推動幾個方塊
  static std::string keyOf(const std::string& item, int face, bool extended);
  static std::string headKeyOf(const std::string& item, int face);

  PistonBlock(BlockProps p, int face, bool sticky, bool extended) : Block(std::move(p)), face_(face), sticky_(sticky), extended_(extended) {}
  int face() const { return face_; }
  bool extended() const { return extended_; }
  BlockId stateForPlacement(const PlacementContext&) const override;
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  bool readsSignal() const override { return true; }
  Push push() const override { return extended_ ? Push::Never : Push::Move; }
  bool sturdyTop() const override { return !extended_ || face_ == 3; }

 private:
  bool settled(const World&, BlockPos) const;  // 沒有正在進行的動作
  bool hasHead(const World&, BlockPos) const;  // 推出去的那一截還在
  bool extend(World&, BlockPos) const;         // 前面推不動就回傳 false
  void retract(World&, BlockPos) const;
  int face_;
  bool sticky_, extended_;
};

class PistonHeadBlock : public Block {
 public:
  PistonHeadBlock(BlockProps p, int face) : Block(std::move(p)), face_(face) {}
  int face() const { return face_; }
  void onNeighborChanged(World&, BlockPos) const override;
  std::vector<ItemDrop> drops(const ToolInfo*, Random&) const override { return {}; }  // 由底座掉落
  Push push() const override { return Push::Never; }
  bool sturdyTop() const override { return face_ == 2; }

 private:
  int face_;
};

// 活塞推動中的方塊：先占住目的地，樣子與碰撞範圍由 World::slides() 決定
class MovingBlock : public Block {
 public:
  using Block::Block;
  void collisionBoxes(const World&, BlockPos, std::vector<BlockBox>& out) const override;
  void onRandomTick(World&, BlockPos) const override;
  std::vector<ItemDrop> drops(const ToolInfo*, Random&) const override { return {}; }
  Push push() const override { return Push::Never; }
};

class DispenserBlock : public Block {
 public:
  static std::string keyOf(int face, bool triggered);
  DispenserBlock(BlockProps p, int face, bool triggered) : Block(std::move(p)), face_(face), triggered_(triggered) {}
  int face() const { return face_; }
  BlockId stateForPlacement(const PlacementContext&) const override;
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
  bool readsSignal() const override { return true; }
  Push push() const override { return Push::Never; }

 private:
  static constexpr int kDelay = 4;
  int face_;
  bool triggered_;  // 訊號還在；要先斷掉才會再發射一次
};

class NoteBlock : public Block {
 public:
  static constexpr int kNotes = 15;  // 五聲音階，三個八度
  static std::string keyOf(int note, bool powered);
  NoteBlock(BlockProps p, int note, bool powered) : Block(std::move(p)), note_(note), powered_(powered) {}
  int note() const { return note_; }
  void onNeighborChanged(World&, BlockPos) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;  // 換下一個音
  bool readsSignal() const override { return true; }

 private:
  int note_;
  bool powered_;
};

}  // namespace fy
