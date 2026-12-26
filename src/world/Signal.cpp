#include "world/Signal.h"

#include "world/World.h"

namespace fy {

namespace {
const BlockTables& tables() { return BlockRegistry::get().tables(); }
}  // namespace

// ───────────────────────── 傳遞規則 ─────────────────────────

namespace signal {

namespace {

// 實心方塊帶了多少電：四周所有強訊號裡最強的一個
int charge(const World& world, BlockPos p, bool wires) {
  const BlockTables& t = tables();
  int best = 0;
  for (int f = 0; f < 6; f++) {
    const BlockPos q = step(p, f);
    const BlockId id = world.get(q);
    if (t.sends[id] && (wires || !t.wire[id])) best = std::max(best, blockOf(id).strongSignal(world, q, oppositeFace(f)));
  }
  return best;
}

}  // namespace

int from(const World& world, BlockPos p, int face, bool wires) {
  const BlockTables& t = tables();
  const BlockPos q = step(p, face);
  const BlockId id = world.get(q);
  const int own = t.sends[id] && (wires || !t.wire[id]) ? blockOf(id).signal(world, q, oppositeFace(face)) : 0;
  return t.conducts[id] ? std::max(own, charge(world, q, wires)) : own;
}

int received(const World& world, BlockPos p, int except, bool wires) {
  int best = 0;
  for (int f = 0; f < 6 && best < kMax; f++)
    if (f != except) best = std::max(best, from(world, p, f, wires));
  return best;
}

bool ready(const World& world, BlockPos p) { return world.loaded(p.x - 2, p.z - 2) && world.loaded(p.x + 2, p.z - 2) && world.loaded(p.x - 2, p.z + 2) && world.loaded(p.x + 2, p.z + 2); }

}  // namespace signal

// ───────────────────────── 硃砂線路 ─────────────────────────

bool WireNetwork::settle(World& world) {
  if (touched_.empty()) return false;
  std::vector<BlockPos> starts;
  starts.swap(touched_);
  cells_.clear();
  index_.clear();
  alerted_.clear();
  for (const BlockPos& p : starts) {
    solve(world, p);
    // 強度沒變，形狀也可能變了；指向的機關要重新看一次
    if (tables().wire[world.get(p)] > 1) alert(world, p);
  }
  return true;
}

void WireNetwork::solve(World& world, BlockPos start) {
  const BlockTables& t = tables();
  auto visit = [&](BlockPos p) {
    const int strength = t.wire[world.get(p)] - 1;
    if (strength < 0) return -1;
    const auto [it, added] = index_.try_emplace(p, static_cast<int>(cells_.size()));
    if (added) cells_.push_back({p, strength});
    return it->second;
  };
  const std::size_t first = cells_.size();
  visit(start);

  // 找出整片相連的線。上下錯開一格的也算相連，只要低的那一條頭上沒有被蓋住
  bool whole = true;
  for (std::size_t i = first; i < cells_.size(); i++) {
    const BlockPos p = cells_[i].pos;
    if (!signal::ready(world, p)) {
      whole = false;
      continue;
    }
    auto link = [&](BlockPos q) {
      const int k = visit(q);
      if (Cell& c = cells_[i]; k >= 0 && c.count < static_cast<int>(c.links.size())) c.links[static_cast<std::size_t>(c.count++)] = k;
    };
    const bool open = !t.opaque[world.get(p.up())];
    for (const Direction d : kDirections) {
      const BlockPos side = neighbor(p, d);
      link(side);
      if (open) link(side.up());
      if (!t.opaque[world.get(side)]) link(side.down());
    }
  }
  if (!whole) return;  // 有一段伸進還沒載入的地方，先維持原狀

  // 由強到弱往外擴散
  std::array<std::vector<int>, signal::kMax + 1> wave;
  for (std::size_t i = first; i < cells_.size(); i++) {
    cells_[i].now = signal::received(world, cells_[i].pos, -1, false);
    wave[static_cast<std::size_t>(cells_[i].now)].push_back(static_cast<int>(i));
  }
  for (int s = signal::kMax; s > 1; s--)
    for (const int i : wave[static_cast<std::size_t>(s)]) {
      const Cell& c = cells_[static_cast<std::size_t>(i)];
      if (c.now != s) continue;
      for (int k = 0; k < c.count; k++) {
        const int j = c.links[static_cast<std::size_t>(k)];
        if (Cell& next = cells_[static_cast<std::size_t>(j)]; next.now < s - 1) {
          next.now = s - 1;
          wave[static_cast<std::size_t>(s - 1)].push_back(j);
        }
      }
    }
  for (std::size_t i = first; i < cells_.size(); i++)
    if (cells_[i].now != cells_[i].before) world.set(cells_[i].pos, static_cast<BlockId>(block::wire + cells_[i].now), false);
  for (std::size_t i = first; i < cells_.size(); i++)
    if (cells_[i].now != cells_[i].before) alert(world, cells_[i].pos);
}

void WireNetwork::alert(World& world, BlockPos p) {
  const BlockTables& t = tables();
  for (int b = -2; b <= 2; b++)
    for (int c = -2 + std::abs(b); c <= 2 - std::abs(b); c++)
      for (int a = -2 + std::abs(b) + std::abs(c); a <= 2 - std::abs(b) - std::abs(c); a++) {
        const BlockPos q = p.offset(a, b, c);
        if (t.reads[world.get(q)] && alerted_.insert(q).second) world.recheck(q);
      }
}

}  // namespace fy
