// 方嶼 — 各種方塊的行為（Block 的子類別）
#pragma once

#include "world/Block.h"
#include "world/Trees.h"

namespace fy {

// 方塊被點擊時能請求的動作；由遊戲關卡實作，方塊本身不需要認識介面或玩家
class BlockInteractor {
 public:
  virtual ~BlockInteractor() = default;
  virtual void openWorkbench(BlockPos) = 0;
  virtual void openKiln(BlockPos) = 0;
  virtual void openChest(BlockPos) = 0;
  virtual void sleepOn(BlockPos foot) = 0;
  virtual void touchBeacon(BlockPos) = 0;
  virtual void ignite(BlockPos) = 0;
  virtual void harvestTea(BlockPos) = 0;
  virtual void openDispenser(BlockPos) = 0;
  virtual void hint(const std::string&) = 0;
};

struct BlockUse {
  World& world;
  BlockPos pos;
  BlockInteractor& host;
};

// ── 地表 ──
class GrassBlock : public Block {
 public:
  using Block::Block;
  void onRandomTick(World&, BlockPos) const override;  // 蔓延；被蓋住就變回土
};

class FarmlandBlock : public Block {
 public:
  using Block::Block;
  void onNeighborChanged(World&, BlockPos) const override;
  void onRandomTick(World&, BlockPos) const override;
};

class FallingBlock : public Block {  // 沙、礫石
 public:
  using Block::Block;
  void onNeighborChanged(World&, BlockPos) const override;
};

// ── 樹木 ──
class LogBlock : public Block {
 public:
  using Block::Block;
  BlockId stateForPlacement(const PlacementContext&) const override;  // 依點擊的面決定直立或橫放
  bool isLog() const override { return true; }
};

class LeavesBlock : public Block {
 public:
  using Block::Block;
  std::vector<ItemDrop> drops(const ToolInfo*, Random&) const override;
  Push push() const override { return Push::Break; }
};

// ── 需要底部支撐的方塊：花草、火把、作物… ──
enum class Support : u8 { Soil, Farmland, Any };

class SupportedBlock : public Block {
 public:
  SupportedBlock(BlockProps p, Support s) : Block(std::move(p)), support_(s) {}
  bool canSurvive(const World&, BlockPos) const override;
  void onNeighborChanged(World&, BlockPos) const override;
  BlockId stateForPlacement(const PlacementContext&) const override;
  Push push() const override { return Push::Break; }

 protected:
  virtual bool canStandOn(BlockId below) const;

 private:
  Support support_;
};

class BambooBlock : public SupportedBlock {
 public:
  explicit BambooBlock(BlockProps p) : SupportedBlock(std::move(p), Support::Soil) {}

 protected:
  bool canStandOn(BlockId below) const override;  // 竹子可以一節一節往上疊
};

class SaplingBlock : public SupportedBlock {
 public:
  SaplingBlock(BlockProps p, TreeKind tree) : SupportedBlock(std::move(p), Support::Soil), tree_(tree) {}
  void onRandomTick(World&, BlockPos) const override;
  bool grow(World&, BlockPos) const;

 private:
  TreeKind tree_;
};

class CropBlock : public SupportedBlock {
 public:
  CropBlock(BlockProps p, int stage) : SupportedBlock(std::move(p), Support::Farmland), stage_(stage) {}
  void onRandomTick(World&, BlockPos) const override;
  void collisionBoxes(const World&, BlockPos, std::vector<BlockBox>&) const override;
  bool ripe() const { return stage_ == 3; }

 private:
  int stage_;
};

class TeaBushBlock : public SupportedBlock {
 public:
  TeaBushBlock(BlockProps p, bool picked) : SupportedBlock(std::move(p), Support::Soil), picked_(picked) {}
  void onRandomTick(World&, BlockPos) const override;
  bool usable() const override { return !picked_; }
  bool onUse(const BlockUse&) const override;

 protected:
  bool canStandOn(BlockId below) const override;

 private:
  bool picked_;
};

class WaterPlantBlock : public SupportedBlock {  // 海草、珊瑚：本身就泡在水裡
 public:
  explicit WaterPlantBlock(BlockProps p) : SupportedBlock(std::move(p), Support::Any) {}
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  BlockId stateForPlacement(const PlacementContext&) const override;
  Fluid fluid() const override { return Fluid::Water; }
  BlockId afterBroken() const override { return block::water; }
};

class TorchBlock : public SupportedBlock {
 public:
  explicit TorchBlock(BlockProps p) : SupportedBlock(std::move(p), Support::Any) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  std::optional<Vec3> flamePosition() const override { return Vec3{.5, 13 / 16.0, .5}; }
};

// ── 掛在牆面的方塊 ──
class WallBlock : public Block {
 public:
  WallBlock(BlockProps p, Direction d) : Block(std::move(p)), facing_(d) {}
  bool canSurvive(const World&, BlockPos) const override;
  void onNeighborChanged(World&, BlockPos) const override;

 protected:
  Direction facing_;  // 背牆朝外的方向
};

class WallTorchBlock : public WallBlock {
 public:
  using WallBlock::WallBlock;
  std::optional<Vec3> flamePosition() const override;
};

class LadderBlock : public WallBlock {
 public:
  using WallBlock::WallBlock;
  BlockId stateForPlacement(const PlacementContext&) const override;
  bool climbable() const override { return true; }
};

// ── 流體 ──
class LiquidBlock : public Block {
 public:
  LiquidBlock(BlockProps p, Fluid f, int level) : Block(std::move(p)), fluid_(f), level_(level) {}
  void onNeighborChanged(World&, BlockPos) const override;
  void onScheduledTick(World&, BlockPos) const override;
  Fluid fluid() const override { return fluid_; }
  int fluidLevel() const override { return level_; }
  // 流動規則；水生植物所在的格子也共用
  static void flow(World&, BlockPos);
  static int delay(Fluid f) { return f == Fluid::Lava ? 14 : 4; }

 private:
  static bool canFlowInto(BlockId, Fluid);
  static void flowInto(World&, BlockPos, BlockId, Fluid);
  Fluid fluid_;
  int level_;  // 0 源頭、1–7 漸淺、8 垂直落下
};

// ── 建材 ──
class SlabBlock : public Block {
 public:
  SlabBlock(BlockProps p, bool top) : Block(std::move(p)), top_(top) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  BlockId mergedWith(const std::string& heldItem, int face) const override;
  bool sturdyTop() const override { return top_; }

 private:
  bool top_;
};

class StairsBlock : public Block {
 public:
  using Block::Block;
  BlockId stateForPlacement(const PlacementContext&) const override;
};

class FenceBlock : public Block {
 public:
  using Block::Block;
  void collisionBoxes(const World&, BlockPos, std::vector<BlockBox>&) const override;
};

// ── 設施 ──
class WorkbenchBlock : public Block {
 public:
  using Block::Block;
  bool sturdyTop() const override { return true; }
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
};

class KilnBlock : public Block {
 public:
  KilnBlock(BlockProps p, Direction d, bool lit) : Block(std::move(p)), facing_(d), lit_(lit) {}
  BlockId stateForPlacement(const PlacementContext&) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
  bool lit() const { return lit_; }
  Direction facing() const { return facing_; }
  BlockId withLit(bool lit) const;
  bool sturdyTop() const override { return true; }
  Push push() const override { return Push::Never; }  // 裡面有東西，推不動

 private:
  Direction facing_;
  bool lit_;
};

class ChestBlock : public Block {
 public:
  using Block::Block;
  BlockId stateForPlacement(const PlacementContext&) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
  Push push() const override { return Push::Never; }
};

class MatBlock : public Block {  // 草蓆，占兩格
 public:
  MatBlock(BlockProps p, Direction d, bool head) : Block(std::move(p)), dir_(d), head_(head) {}
  void onNeighborChanged(World&, BlockPos) const override;
  BlockId stateForPlacement(const PlacementContext&) const override;
  void afterPlaced(World&, BlockPos) const override;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
  Push push() const override { return Push::Break; }

 private:
  Direction dir_;  // 由腳到頭
  bool head_;
};

class DoorBlock : public Block {  // 占上下兩格
 public:
  struct State {
    Direction dir = Direction::East;
    bool upper = false, open = false;
    bool powered = false;  // 四周有訊號；訊號來的時候打開，消失時關上
  };
  static std::string keyOf(const std::string& item, const State& state, bool byHand);

  DoorBlock(BlockProps p, const State& state, bool byHand) : Block(std::move(p)), state_(state), byHand_(byHand) {}
  void onNeighborChanged(World&, BlockPos) const override;
  BlockId stateForPlacement(const PlacementContext&) const override;
  void afterPlaced(World&, BlockPos) const override;
  bool usable() const override { return byHand_; }
  bool onUse(const BlockUse&) const override;
  bool readsSignal() const override { return true; }
  Push push() const override { return Push::Break; }

 private:
  BlockId variant(bool upper, bool open, bool powered) const;
  void change(World& world, BlockPos lower, bool open, bool powered) const;  // 上下兩半一起換
  State state_;
  bool byHand_;  // 木門可以用手開，鐵門只聽訊號
};

class BeaconBlock : public Block {
 public:
  using Block::Block;
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
};

class CrackerBlock : public Block {
 public:
  using Block::Block;
  void onNeighborChanged(World&, BlockPos) const override;  // 收到訊號也會點燃
  bool readsSignal() const override { return true; }
  bool usable() const override { return true; }
  bool onUse(const BlockUse&) const override;
};

}  // namespace fy
