#include "world/SignalBlocks.h"

#include "world/World.h"

namespace fy {

namespace {

const BlockTables& tables() { return BlockRegistry::get().tables(); }
BlockId find(const std::string& key) { return BlockRegistry::get().find(key); }
const char* bit(bool on) { return on ? "_1" : "_0"; }

// 竹籬的頂端太窄，放不下線路
bool flatTop(BlockId id) { return blockOf(id).sturdyTop() && tables().render[id] != RenderType::Fence; }

}  // namespace

// ───────────────────────── 線路 ─────────────────────────

bool WireBlock::canStandOn(BlockId below) const { return flatTop(below); }

void WireBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (canSurvive(world, p)) world.wires().touch(p);
  else world.breakNaturally(p);
}

int WireBlock::signal(const World& world, BlockPos p, int face) const {
  if (strength_ == 0 || face == 2) return 0;
  if (face == 3) return strength_;
  const WireShape shape = wireShape(tables(), [&](int x, int y, int z) { return world.get(p.offset(x, y, z)); });
  return shape.sides >> static_cast<int>(*horizontal(face)) & 1 ? strength_ : 0;
}

std::string RepeaterBlock::keyOf(Direction out, int delay, bool on) { return std::string("repeater_") + kDirSuffix[static_cast<int>(out)] + "_" + std::to_string(delay) + bit(on); }

bool RepeaterBlock::canStandOn(BlockId below) const { return flatTop(below); }

BlockId RepeaterBlock::stateForPlacement(const PlacementContext& ctx) const { return canSurvive(ctx.world, ctx.pos) ? find(keyOf(ctx.look, 1, false)) : BlockId{0}; }

bool RepeaterBlock::fed(const World& world, BlockPos p) const { return signal::from(world, p, faceOf(opposite(out_))) > 0; }

void RepeaterBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!canSurvive(world, p)) world.breakNaturally(p);
  else if (signal::ready(world, p) && fed(world, p) != on_) world.schedule(p, delay_ * kTicksPerStep);
}

void RepeaterBlock::onScheduledTick(World& world, BlockPos p) const {
  if (!signal::ready(world, p)) return;
  const bool still = fed(world, p);
  if (on_ == still && on_) return;
  // 訊號短到已經結束了，也要完整送出一次，才不會漏掉
  world.set(p, find(keyOf(out_, delay_, !on_)));
  if (!on_ && !still) world.schedule(p, delay_ * kTicksPerStep);
}

bool RepeaterBlock::onUse(const BlockUse& use) const {
  const int next = delay_ % kMaxDelay + 1;
  use.world.set(use.pos, find(keyOf(out_, next, on_)));
  use.world.events().onSwitched(use.pos, next != 1);
  use.host.hint("延遲 0." + std::to_string(next) + " 秒");
  return true;
}

// ───────────────────────── 貼在表面的零件 ─────────────────────────

bool AttachedBlock::holds(const World& world, BlockPos p, int support) {
  const Block& b = world.blockAt(step(p, support));
  return support == 3 ? b.sturdyTop() : b.opaque();
}

std::optional<int> AttachedBlock::supportFor(const PlacementContext& ctx) {
  for (const int support : {oppositeFace(ctx.face), 3})
    if (holds(ctx.world, ctx.pos, support)) return support;
  return std::nullopt;
}

void AttachedBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (canSurvive(world, p)) refresh(world, p);
  else world.breakNaturally(p);
}

std::string SignalTorchBlock::keyOf(int support, bool lit) { return std::string("signal_torch") + (lit ? "" : "_off") + (support == 3 ? "" : std::string("_") + kFaceSuffix[oppositeFace(support)]); }

BlockId SignalTorchBlock::stateForPlacement(const PlacementContext& ctx) const {
  const auto support = supportFor(ctx);
  if (!support || (*support == 2 && !holds(ctx.world, ctx.pos, 3))) return 0;  // 不能倒掛在天花板
  return find(keyOf(*support == 2 ? 3 : *support, true));
}

void SignalTorchBlock::refresh(World& world, BlockPos p) const {
  if (signal::ready(world, p) && lit_ == (signal::from(world, p, support_) > 0)) world.schedule(p, kDelay);
}

void SignalTorchBlock::onScheduledTick(World& world, BlockPos p) const {
  if (!signal::ready(world, p)) return;
  if (const bool lit = signal::from(world, p, support_) == 0; lit != lit_) world.set(p, find(keyOf(support_, lit)));
}

std::string LeverBlock::keyOf(int support, bool alongX, bool on) { return std::string("lever_") + kFaceSuffix[support] + (alongX ? "x" : "") + bit(on); }

BlockId LeverBlock::stateForPlacement(const PlacementContext& ctx) const {
  const auto support = supportFor(ctx);
  return support ? find(keyOf(*support, !horizontal(*support) && kDirX[static_cast<int>(ctx.look)] != 0, false)) : BlockId{0};
}

bool LeverBlock::onUse(const BlockUse& use) const {
  use.world.set(use.pos, find(keyOf(support_, alongX_, !on_)));
  use.world.events().onSwitched(use.pos, !on_);
  return true;
}

std::string ButtonBlock::keyOf(const std::string& item, int support, bool pressed) { return item + "_" + kFaceSuffix[support] + bit(pressed); }

BlockId ButtonBlock::stateForPlacement(const PlacementContext& ctx) const {
  const auto support = supportFor(ctx);
  return support ? find(keyOf(itemKey(), *support, false)) : BlockId{0};
}

bool ButtonBlock::onUse(const BlockUse& use) const {
  if (on_) return true;
  use.world.set(use.pos, find(keyOf(itemKey(), support_, true)));
  use.world.schedule(use.pos, ticks_);
  use.world.events().onSwitched(use.pos, true);
  return true;
}

void ButtonBlock::refresh(World& world, BlockPos p) const {
  if (on_) world.schedule(p, ticks_);  // 已經在倒數的話不會重來
}

void ButtonBlock::onScheduledTick(World& world, BlockPos p) const {
  if (!on_) return;
  world.set(p, find(keyOf(itemKey(), support_, false)));
  world.events().onSwitched(p, false);
}

// ───────────────────────── 壓力板與偵測器 ─────────────────────────

void PlateBlock::press(World& world, BlockPos p) const {
  if (pressed_) return;
  world.set(p, find(base() + "_on"));
  world.schedule(p, kReleaseTicks);
  world.events().onSwitched(p, true);
}

void PlateBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!canSurvive(world, p)) world.breakNaturally(p);
  else if (pressed_) world.schedule(p, kReleaseTicks);
}

void PlateBlock::onScheduledTick(World& world, BlockPos p) const {
  if (!pressed_) return;
  if (world.events().isSteppedOn(p, livingOnly_)) return world.schedule(p, kReleaseTicks);
  world.set(p, find(base()));
  world.events().onSwitched(p, false);
}

std::string ObserverBlock::keyOf(int face, bool on) { return std::string("observer_") + kFaceSuffix[face] + bit(on); }

BlockId ObserverBlock::stateForPlacement(const PlacementContext& ctx) const { return find(keyOf(ctx.gazeFace(), false)); }

int ObserverBlock::wireSides() const {
  const auto back = horizontal(oppositeFace(face_));
  return back ? 1 << static_cast<int>(*back) : 0;
}

void ObserverBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (on_) world.schedule(p, kPulseTicks);
}

void ObserverBlock::onScheduledTick(World& world, BlockPos p) const {
  world.set(p, find(keyOf(face_, !on_)));
  if (!on_) world.schedule(p, kPulseTicks);
}

// ───────────────────────── 燈 ─────────────────────────

void SignalLampBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!signal::ready(world, p) || (signal::received(world, p) > 0) == on_) return;
  if (on_) return world.schedule(p, kFadeTicks);
  world.set(p, find(base() + "_on"));
  world.events().onPowered(p, *this);
}

void SignalLampBlock::onScheduledTick(World& world, BlockPos p) const {
  if (on_ && signal::ready(world, p) && signal::received(world, p) == 0) world.set(p, find(base()));
}

// ───────────────────────── 活塞 ─────────────────────────

std::string PistonBlock::keyOf(const std::string& item, int face, bool extended) { return item + "_" + kFaceSuffix[face] + bit(extended); }
std::string PistonBlock::headKeyOf(const std::string& item, int face) { return item + "_head_" + kFaceSuffix[face]; }

BlockId PistonBlock::stateForPlacement(const PlacementContext& ctx) const { return find(keyOf(itemKey(), oppositeFace(ctx.gazeFace()), false)); }

bool PistonBlock::settled(const World& world, BlockPos p) const { return !world.slideAt(p) && !world.slideAt(step(p, face_)); }

bool PistonBlock::hasHead(const World& world, BlockPos p) const {
  const auto* head = dynamic_cast<const PistonHeadBlock*>(&world.blockAt(step(p, face_)));
  return head && head->face() == face_;
}

void PistonBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!signal::ready(world, p) || !settled(world, p)) return;  // 動作結束時會再收到一次通知
  if (extended_ && !hasHead(world, p)) return world.breakNaturally(p);  // 被敲掉了
  if ((signal::received(world, p, face_) > 0) != extended_) world.schedule(p, 1);
}

void PistonBlock::onScheduledTick(World& world, BlockPos p) const {
  if (!signal::ready(world, p) || !settled(world, p)) return;
  const bool powered = signal::received(world, p, face_) > 0;
  if (powered == extended_ || (extended_ && !hasHead(world, p))) return;
  if (!powered) retract(world, p);
  else if (!extend(world, p)) return;
  world.events().onPistonMoved(p, powered);
  if (powered) world.events().onPowered(p, *this);
}

bool PistonBlock::extend(World& world, BlockPos p) const {
  std::vector<BlockPos> line;  // 要一起往前移的方塊，由近到遠
  BlockPos at = step(p, face_);
  for (;; at = step(at, face_)) {
    if (at.y < 0 || at.y >= kWorldHeight || !world.loaded(at.x, at.z)) return false;
    const Push how = world.blockAt(at).push();
    if (how == Push::Break) break;  // 有空位了；草、火把這類東西會被擠掉
    if (how == Push::Never || static_cast<int>(line.size()) == kReach) return false;
    line.push_back(at);
  }
  if (world.get(at) != block::air && tables().render[world.get(at)] != RenderType::Liquid) world.breakNaturally(at);
  for (auto it = line.rbegin(); it != line.rend(); ++it) {
    const BlockId id = world.get(*it);
    world.slide(step(*it, face_), face_, id);
  }
  world.slide(step(p, face_), face_, find(headKeyOf(itemKey(), face_)));
  world.set(p, find(keyOf(itemKey(), face_, true)));
  return true;
}

void PistonBlock::retract(World& world, BlockPos p) const {
  const BlockPos front = step(p, face_), beyond = step(front, face_);
  const BlockId head = world.get(front), pulled = world.get(beyond);
  if (sticky_ && world.loaded(beyond.x, beyond.z) && blockOf(pulled).push() == Push::Move) {
    world.set(beyond, block::air);
    world.slide(front, oppositeFace(face_), pulled);
  } else {
    world.set(front, block::air);
  }
  world.slideHome(p, oppositeFace(face_), head, find(keyOf(itemKey(), face_, false)));
}

void PistonHeadBlock::onNeighborChanged(World& world, BlockPos p) const {
  const auto* body = dynamic_cast<const PistonBlock*>(&world.blockAt(step(p, oppositeFace(face_))));
  if (!body || body->face() != face_ || !body->extended()) world.set(p, block::air);
}

void MovingBlock::collisionBoxes(const World& world, BlockPos p, std::vector<BlockBox>& out) const {
  const Slide* m = world.slideAt(p);
  if (!m) return;
  const std::size_t first = out.size();
  if (blockOf(m->shown).solid()) blockOf(m->shown).collisionBoxes(world, p, out);
  const Vec3 rest = normalOf(m->face) * (16 * (1 - world.progressOf(*m)));  // 還差多少才到
  const auto x = static_cast<float>(rest.x), y = static_cast<float>(rest.y), z = static_cast<float>(rest.z);
  for (std::size_t i = first; i < out.size(); i++) {
    BlockBox& b = out[i];
    b.x0 -= x, b.x1 -= x, b.y0 -= y, b.y1 -= y, b.z0 -= z, b.z1 -= z;
  }
}

void MovingBlock::onRandomTick(World& world, BlockPos p) const {
  if (!world.slideAt(p)) world.set(p, block::air);  // 不應該發生；萬一發生了也不要留下看不見的牆
}

// ───────────────────────── 發射器與音磚 ─────────────────────────

std::string DispenserBlock::keyOf(int face, bool triggered) { return std::string("dispenser_") + kFaceSuffix[face] + bit(triggered); }

BlockId DispenserBlock::stateForPlacement(const PlacementContext& ctx) const { return find(keyOf(oppositeFace(ctx.gazeFace()), false)); }

void DispenserBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!signal::ready(world, p)) return;
  const bool powered = signal::received(world, p) > 0;
  if (powered == triggered_) return;
  world.set(p, find(keyOf(face_, powered)));
  if (powered) world.schedule(p, kDelay);
}

void DispenserBlock::onScheduledTick(World& world, BlockPos p) const {
  world.events().onTriggered(p, *this);
  world.events().onPowered(p, *this);
}

bool DispenserBlock::onUse(const BlockUse& use) const {
  use.host.openDispenser(use.pos);
  return true;
}

std::string NoteBlock::keyOf(int note, bool powered) { return "note_" + std::to_string(note) + bit(powered); }

void NoteBlock::onNeighborChanged(World& world, BlockPos p) const {
  if (!signal::ready(world, p)) return;
  const bool powered = signal::received(world, p) > 0;
  if (powered == powered_) return;
  world.set(p, find(keyOf(note_, powered)));
  if (!powered) return;
  world.events().onTriggered(p, *this);
  world.events().onPowered(p, *this);
}

bool NoteBlock::onUse(const BlockUse& use) const {
  const BlockId next = find(keyOf((note_ + 1) % kNotes, powered_));
  use.world.set(use.pos, next);
  use.world.events().onTriggered(use.pos, blockOf(next));
  return true;
}

}  // namespace fy
