#include "world/BlockTypes.h"

#include "world/World.h"

namespace fy {

namespace {

const BlockTables& tables() { return BlockRegistry::get().tables(); }
bool isFarmland(BlockId id) { return id == block::farmland || id == block::farmlandWet; }

}  // namespace

// ───────────────────────── 地表 ─────────────────────────

void GrassBlock::onRandomTick(World& world, BlockPos p) const {
  const BlockTables& t = tables();
  if (t.opaque[world.get(p.up())]) {
    world.set(p, block::soil);
    return;
  }
  Random& r = world.random();
  const int dx = r.below(3) - 1, dy = r.below(4) - 2, dz = r.below(3) - 1;
  const BlockPos n = p.offset(dx, dy, dz);
  const BlockId above = world.get(n.up());
  if (world.get(n) == block::soil && !t.opaque[above] && !t.fluid[above] && world.light(n.up()) >> 4 > 7) world.set(n, block::grass);
}

void FarmlandBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (tables().opaque[world.get(p.up())]) world.set(p, block::soil);
}

void FarmlandBlock::onRandomTick(World& world, BlockPos p) const {
  const BlockTables& t = tables();
  auto isWater = [&](BlockPos q) { return t.fluid[world.get(q)] == static_cast<u8>(Fluid::Water); };
  bool moist = false;
  for (int dz = -4; dz <= 4 && !moist; dz++)
    for (int dx = -4; dx <= 4 && !moist; dx++) moist = isWater(p.offset(dx, 0, dz)) || isWater(p.offset(dx, 1, dz));
  if (moist) {
    if (id() == block::farmland) world.set(p, block::farmlandWet);
  } else if (id() == block::farmlandWet) {
    world.set(p, block::farmland);
  } else if (!dynamic_cast<const CropBlock*>(&world.blockAt(p.up())) && world.random().chance(.3)) {
    world.set(p, block::soil);  // 沒人照顧的旱田會變回土
  }
}

void FallingBlock::onNeighborChanged(World& world, BlockPos p) const {
  const BlockId below = world.get(p.down());
  if (below != block::air && !tables().replaceable[below]) return;
  world.set(p, block::air);
  world.events().onBlockFalling(p, id());
}

// ───────────────────────── 樹木 ─────────────────────────

BlockId LogBlock::stateForPlacement(const PlacementContext& ctx) const {
  const BlockRegistry& reg = BlockRegistry::get();
  if (ctx.face < 2) return reg.find(base() + "_x");
  if (ctx.face > 3) return reg.find(base() + "_z");
  return reg.find(base());
}

std::vector<ItemDrop> LeavesBlock::drops(const ToolInfo* tool, Random& random) const {
  if (tool && tool->type == ToolType::Blade) return {{itemKey(), 1}};
  return rollDrops(random);
}

// ───────────────────────── 需要支撐的方塊 ─────────────────────────

bool SupportedBlock::canStandOn(BlockId below) const {
  switch (support_) {
    case Support::Soil: return below == block::grass || below == block::soil || below == block::snowgrass || below == block::mossrock || isFarmland(below);
    case Support::Farmland: return isFarmland(below);
    case Support::Any: return blockOf(below).sturdyTop();
  }
  return true;
}

bool SupportedBlock::canSurvive(const World& world, BlockPos p) const { return canStandOn(world.get(p.down())); }

void SupportedBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!canSurvive(world, p)) world.breakNaturally(p);
}

BlockId SupportedBlock::stateForPlacement(const PlacementContext& ctx) const { return canSurvive(ctx.world, ctx.pos) ? id() : BlockId{0}; }

bool BambooBlock::canStandOn(BlockId below) const { return SupportedBlock::canStandOn(below) || below == block::bamboo || below == block::bambooTop; }

bool TeaBushBlock::canStandOn(BlockId below) const { return SupportedBlock::canStandOn(below) || blockOf(below).opaque(); }

void SaplingBlock::onRandomTick(World& world, BlockPos p) const {
  if (world.random().chance(.3) && world.brightness(p) >= 8) grow(world, p);
}

bool SaplingBlock::grow(World& world, BlockPos p) const {
  const BlockTables& t = tables();
  for (int i = 1; i < 6; i++) {
    const BlockId above = world.get(p.up(i));
    if (above && !t.leaf[above] && !t.replaceable[above]) return false;
  }
  world.set(p, block::air, false);
  const u32 seed = static_cast<u32>(world.random().next() * 1e9);
  TreeShape::of(tree_).grow(p.x, p.y, p.z, seed, [&](int x, int y, int z, BlockId id, bool leaf) {
    const BlockId old = world.get(x, y, z);
    if (old == block::air || (t.replaceable[old] && !t.fluid[old]) || (!leaf && t.leaf[old])) world.set({x, y, z}, id, false);
  });
  if (world.get(p.down()) == block::grass) world.set(p.down(), block::soil);
  return true;
}

void CropBlock::onRandomTick(World& world, BlockPos p) const {
  if (ripe() || world.brightness(p) < 8) return;
  if (world.random().chance(world.get(p.down()) == block::farmlandWet ? .8 : .35)) world.set(p, static_cast<BlockId>(id() + 1));
}

void CropBlock::collisionBoxes(const World&, BlockPos, std::vector<BlockBox>& out) const { out.push_back({3, 0, 3, 13, 4.f + stage_ * 4, 13}); }

void TeaBushBlock::onRandomTick(World& world, BlockPos p) const {
  if (picked_ && world.random().chance(.35)) world.set(p, block::teabush);
}

bool TeaBushBlock::onUse(const BlockUse& use) const {
  if (picked_) return false;
  use.host.harvestTea(use.pos);
  return true;
}

void WaterPlantBlock::onNeighborChanged(World& world, BlockPos p) const {
  world.schedule(p, LiquidBlock::delay(Fluid::Water));
  SupportedBlock::onNeighborChanged(world, p);
}

void WaterPlantBlock::onScheduledTick(World& world, BlockPos p) const { LiquidBlock::flow(world, p); }

BlockId WaterPlantBlock::stateForPlacement(const PlacementContext& ctx) const {
  return ctx.world.get(ctx.pos) == block::water ? SupportedBlock::stateForPlacement(ctx) : BlockId{0};
}

BlockId TorchBlock::stateForPlacement(const PlacementContext& ctx) const {
  if (const auto wall = horizontal(ctx.face); wall && tables().opaque[ctx.world.get(neighbor(ctx.pos, opposite(*wall)))]) return BlockRegistry::get().variant("torch_", *wall);
  return SupportedBlock::stateForPlacement(ctx);
}

// ───────────────────────── 掛在牆面的方塊 ─────────────────────────

bool WallBlock::canSurvive(const World& world, BlockPos p) const { return tables().opaque[world.get(neighbor(p, opposite(facing_)))]; }

void WallBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!canSurvive(world, p)) world.breakNaturally(p);
}

std::optional<Vec3> WallTorchBlock::flamePosition() const {
  const int d = static_cast<int>(facing_);
  return Vec3{.5 - kDirX[d] * 5 / 16.0, 15 / 16.0, .5 - kDirZ[d] * 5 / 16.0};
}

BlockId LadderBlock::stateForPlacement(const PlacementContext& ctx) const {
  const auto wall = horizontal(ctx.face);
  if (!wall || !tables().opaque[ctx.world.get(neighbor(ctx.pos, opposite(*wall)))]) return 0;
  return BlockRegistry::get().variant("ladder_", *wall);
}

// ───────────────────────── 流體 ─────────────────────────

void LiquidBlock::onNeighborChanged(World& world, BlockPos p) const { world.schedule(p, delay(fluid_)); }
void LiquidBlock::onScheduledTick(World& world, BlockPos p) const { flow(world, p); }

bool LiquidBlock::canFlowInto(BlockId id, Fluid kind) {
  if (id == block::air) return true;
  const Block& b = blockOf(id);
  return !b.solid() && b.fluid() != kind && b.fluid() != Fluid::Spring && !b.climbable();
}

void LiquidBlock::flowInto(World& world, BlockPos p, BlockId id, Fluid kind) {
  const BlockId old = world.get(p);
  const BlockTables& t = tables();
  if (t.render[old] == RenderType::Liquid) {  // 水與岩漿相遇，凝固成岩石
    world.set(p, kind == Fluid::Water && t.level[old] == 0 ? block::basalt : block::stone);
    world.events().onFizz(p);
    return;
  }
  if (old != block::air) world.events().onBlockBroken(p, old, false);
  world.set(p, id);
  world.schedule(p, delay(kind));
}

void LiquidBlock::flow(World& world, BlockPos p) {
  const BlockTables& t = tables();
  const BlockId id = world.get(p);
  const Fluid kind = static_cast<Fluid>(t.fluid[id]);
  if (kind == Fluid::None || kind == Fluid::Spring || !world.loaded(p.x, p.z)) return;
  const bool isWater = kind == Fluid::Water;
  const int reach = isWater ? 7 : 3;
  // 源頭、逐級變淺、垂直落下三種狀態的編號
  auto withLevel = [isWater](int level) { return static_cast<BlockId>(isWater ? block::water + level : block::lava + (level == 8 ? 4 : level)); };
  auto kindAt = [&](BlockPos q) { return static_cast<Fluid>(t.fluid[world.get(q)]); };
  int level = t.level[id];

  if (!isWater) {
    for (const BlockPos q : {neighbor(p, Direction::East), neighbor(p, Direction::West), neighbor(p, Direction::South), neighbor(p, Direction::North), p.up()})
      if (kindAt(q) == Fluid::Water) {
        world.set(p, level == 0 ? block::basalt : block::stone);
        world.events().onFizz(p);
        return;
      }
  }

  // 不是源頭的話，依鄰居重新計算水位
  if (level != 0) {
    int next;
    if (kindAt(p.up()) == kind) {
      next = 8;
    } else {
      int best = 99, sources = 0;
      for (const Direction d : kDirections) {
        const BlockId n = world.get(neighbor(p, d));
        if (static_cast<Fluid>(t.fluid[n]) != kind) continue;
        const int l = t.level[n];
        sources += l == 0;
        best = std::min(best, l == 8 ? 0 : l);
      }
      next = best + 1;
      if (isWater && sources >= 2) {  // 兩個源頭之間會形成新的源頭
        const BlockId below = world.get(p.down());
        if (t.solid[below] || (static_cast<Fluid>(t.fluid[below]) == Fluid::Water && t.level[below] == 0)) next = 0;
      }
      if (next > reach) next = -1;
    }
    if (next != level) {
      if (next < 0) {
        world.set(p, block::air);
        return;
      }
      world.set(p, withLevel(next));
      level = next;
    }
  }

  // 先往下，再往四周
  const BlockPos below = p.down();
  if (p.y > 0 && canFlowInto(world.get(below), kind)) {
    flowInto(world, below, withLevel(8), kind);
    if (level != 0) return;
  } else if (kindAt(below) == kind && level != 0) {
    return;
  }
  const int spread = (level == 8 ? 0 : level) + 1;
  if (spread > reach) return;
  for (const Direction d : kDirections) {
    const BlockPos q = neighbor(p, d);
    if (!world.loaded(q.x, q.z)) continue;
    const BlockId n = world.get(q);
    if (canFlowInto(n, kind)) flowInto(world, q, withLevel(spread), kind);
    else if (t.render[n] == RenderType::Liquid && static_cast<Fluid>(t.fluid[n]) == kind && t.level[n] != 8 && t.level[n] > spread) world.set(q, withLevel(spread));
  }
}

// ───────────────────────── 建材 ─────────────────────────

BlockId SlabBlock::stateForPlacement(const PlacementContext& ctx) const {
  const bool upper = ctx.face == 3 || (ctx.face != 2 && ctx.hit.y - std::floor(ctx.hit.y) > .5);
  const BlockRegistry& reg = BlockRegistry::get();
  return reg.find(upper ? base() + "_t" : base());
}

BlockId SlabBlock::mergedWith(const std::string& heldItem, int face) const {
  if (heldItem != itemKey() || face != (top_ ? 3 : 2)) return 0;
  return BlockRegistry::get().find(base().substr(0, base().size() - std::string_view("_slab").size()));
}

BlockId StairsBlock::stateForPlacement(const PlacementContext& ctx) const { return BlockRegistry::get().variant(itemKey() + "_", ctx.look); }

void FenceBlock::collisionBoxes(const World& world, BlockPos p, std::vector<BlockBox>& out) const {
  const BlockTables& t = tables();
  out.push_back({6, 0, 6, 10, 16, 10});
  const std::array<BlockBox, 4> rails = {BlockBox{10, 4, 7, 16, 14, 9}, {0, 4, 7, 6, 14, 9}, {7, 4, 10, 9, 14, 16}, {7, 4, 0, 9, 14, 6}};
  for (const Direction d : kDirections)
    if (t.connects[world.get(neighbor(p, d))]) out.push_back(rails[static_cast<int>(d)]);
}

// ───────────────────────── 設施 ─────────────────────────

bool WorkbenchBlock::onUse(const BlockUse& use) const {
  use.host.openWorkbench(use.pos);
  return true;
}

BlockId KilnBlock::stateForPlacement(const PlacementContext& ctx) const { return BlockRegistry::get().variant("kiln_", opposite(ctx.look)); }
BlockId KilnBlock::withLit(bool lit) const { return BlockRegistry::get().variant("kiln_", facing_, lit ? "_lit" : ""); }

bool KilnBlock::onUse(const BlockUse& use) const {
  use.host.openKiln(use.pos);
  return true;
}

BlockId ChestBlock::stateForPlacement(const PlacementContext& ctx) const { return BlockRegistry::get().variant("chest_", opposite(ctx.look)); }

bool ChestBlock::onUse(const BlockUse& use) const {
  use.host.openChest(use.pos);
  return true;
}

BlockId MatBlock::stateForPlacement(const PlacementContext& ctx) const {
  const BlockPos head = neighbor(ctx.pos, ctx.look);
  if (!ctx.world.blockAt(head).replaceable() || !ctx.world.blockAt(ctx.pos.down()).sturdyTop() || !ctx.world.blockAt(head.down()).sturdyTop()) return 0;
  return BlockRegistry::get().variant("mat_foot_", ctx.look);
}

void MatBlock::afterPlaced(World& world, BlockPos p) const {
  if (!head_) world.set(neighbor(p, dir_), BlockRegistry::get().variant("mat_head_", dir_));
}

void MatBlock::onNeighborChanged(World& world, BlockPos p) const {
  const BlockId partner = BlockRegistry::get().variant(head_ ? "mat_foot_" : "mat_head_", dir_);
  if (world.get(neighbor(p, head_ ? opposite(dir_) : dir_)) != partner) world.set(p, block::air);
}

bool MatBlock::onUse(const BlockUse& use) const {
  use.host.sleepOn(head_ ? neighbor(use.pos, opposite(dir_)) : use.pos);
  return true;
}

std::string DoorBlock::keyOf(const std::string& item, const State& s, bool byHand) {
  return item + (s.upper ? "_hi" : "_lo") + (s.open ? "_1_" : "_0_") + kDirSuffix[static_cast<int>(s.dir)] + (byHand && s.powered ? "_p" : "");
}

BlockId DoorBlock::variant(bool upper, bool open, bool powered) const { return BlockRegistry::get().find(keyOf(itemKey(), {state_.dir, upper, open, powered}, byHand_)); }

BlockId DoorBlock::stateForPlacement(const PlacementContext& ctx) const {
  if (!ctx.world.blockAt(ctx.pos.up()).replaceable() || !ctx.world.blockAt(ctx.pos.down()).sturdyTop()) return 0;
  return BlockRegistry::get().find(keyOf(itemKey(), {.dir = ctx.look}, byHand_));
}

void DoorBlock::afterPlaced(World& world, BlockPos p) const {
  if (!state_.upper) world.set(p.up(), variant(true, state_.open, state_.powered));
}

void DoorBlock::change(World& world, BlockPos lower, bool open, bool powered) const {
  world.set(lower, variant(false, open, powered), false);
  world.set(lower.up(), variant(true, open, powered), false);
  if (open != state_.open) world.events().onDoorMoved(lower, open);
}

void DoorBlock::onNeighborChanged(World& world, BlockPos p) const {
  const BlockPos lower = state_.upper ? p.down() : p;
  const auto* other = dynamic_cast<const DoorBlock*>(&world.blockAt(state_.upper ? lower : p.up()));
  if (!other || other->state_.upper == state_.upper) return void(world.set(p, block::air));
  if (!state_.upper && !world.blockAt(p.down()).sturdyTop()) return world.breakNaturally(p);
  if (!signal::ready(world, p)) return;
  const bool powered = signal::received(world, lower) > 0 || signal::received(world, lower.up()) > 0;
  if (powered == state_.powered) return;
  change(world, lower, powered, powered);
  if (powered) world.events().onPowered(lower, *this);
}

bool DoorBlock::onUse(const BlockUse& use) const {
  if (!byHand_) return false;
  change(use.world, state_.upper ? use.pos.down() : use.pos, !state_.open, state_.powered);
  return true;
}

bool BeaconBlock::onUse(const BlockUse& use) const {
  use.host.touchBeacon(use.pos);
  return true;
}

void CrackerBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!signal::ready(world, p) || signal::received(world, p) == 0) return;
  world.events().onPowered(p, *this);
  world.events().onTriggered(p, *this);
}

bool CrackerBlock::onUse(const BlockUse& use) const {
  use.host.ignite(use.pos);
  return true;
}

}  // namespace fy
