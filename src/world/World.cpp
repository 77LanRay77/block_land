#include "world/World.h"

namespace fy {

namespace {
constexpr int kStep[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const BlockTables& tables() { return BlockRegistry::get().tables(); }
}  // namespace

World::World(u32 seed, u32 randomSeed)
    : seed_(seed), random_(randomSeed), relighter_([this](int cx, int cz) { return chunk(cx, cz); }, [this](int x, int y, int z) { markDirty(x, y, z, false); }) {}

World::~World() = default;

// ───────────────────────── 區塊 ─────────────────────────

Chunk* World::chunk(int cx, int cz) const {
  const ChunkPos p{cx, cz};
  if (lastChunk_ && p == lastPos_) return lastChunk_;
  const auto it = chunks_.find(p);
  if (it == chunks_.end()) return nullptr;
  lastPos_ = p;
  return lastChunk_ = it->second.get();
}

Chunk& World::createChunk(ChunkPos p) {
  auto& slot = chunks_[p];
  if (!slot) slot = std::make_unique<Chunk>(p, nextTicket_++);
  return *slot;
}

void World::removeChunk(ChunkPos p) {
  const auto it = chunks_.find(p);
  if (it == chunks_.end()) return;
  dirty_.erase(it->second.get());
  lastChunk_ = nullptr;
  chunks_.erase(it);
}

void World::install(Chunk& c, ChunkData data) {
  c.data = std::make_unique<ChunkData>(std::move(data));
  if (const auto it = edits_.find(c.pos); it != edits_.end())
    for (const auto& [index, id] : it->second) c.data->blocks[index] = id;
  c.state = Chunk::State::Generated;
}

// ───────────────────────── 讀取 ─────────────────────────

BlockId World::get(int x, int y, int z) const {
  if (y < 0) return block::core;
  if (y >= kWorldHeight) return block::air;
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasBlocks() ? c->block(blockIndex(x, y, z)) : block::air;
}

int World::light(int x, int y, int z) const {
  if (y < 0) return 0;
  if (y >= kWorldHeight) return 0xF0;
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasLight() ? c->light[blockIndex(x, y, z)] : 0xF0;
}

int World::brightness(BlockPos p) const {
  const int l = light(p);
  return std::max(static_cast<int>((l >> 4) * daylight), l & 15);
}

Biome World::biome(int x, int z) const {
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasBlocks() ? c->data->biome[(z & 15) << 4 | (x & 15)] : Biome::Ocean;
}

u16 World::grassTint(int x, int z) const {
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasBlocks() ? c->data->grassTint[(z & 15) << 4 | (x & 15)] : u16{0xFFFF};
}

int World::topY(int x, int z) const {
  const BlockTables& t = tables();
  int y = kWorldHeight - 1;
  while (y > 0) {
    const BlockId id = get(x, y, z);
    if (t.solid[id] || t.fluid[id]) break;
    y--;
  }
  return y;
}

bool World::loaded(int x, int z) const {
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasBlocks();
}

bool World::lit(int x, int z) const {
  const Chunk* c = chunk(x >> 4, z >> 4);
  return c && c->hasLight();
}

Fluid World::fluidAt(const Vec3& p) const {
  const BlockTables& t = tables();
  const BlockPos b = BlockPos::of(p);
  const BlockId id = get(b);
  const u8 kind = t.fluid[id];
  if (!kind) return Fluid::None;
  if (t.fluid[get(b.up())] == kind) return static_cast<Fluid>(kind);
  const int level = t.level[id];
  const double surface = level == 0 || level == 8 ? .88 : .8 - level * .1;
  return p.y - b.y < surface ? static_cast<Fluid>(kind) : Fluid::None;
}

// ───────────────────────── 寫入 ─────────────────────────

bool World::set(BlockPos p, BlockId id, bool notify) {
  if (p.y < 0 || p.y >= kWorldHeight) return false;
  Chunk* c = chunk(p.x >> 4, p.z >> 4);
  if (!c || !c->hasBlocks()) return false;
  const int index = blockIndex(p.x, p.y, p.z);
  const BlockId old = c->block(index);
  if (old == id) return false;
  c->data->blocks[index] = id;
  c->version++;
  edits_[c->pos][index] = id;

  const BlockTables& t = tables();
  if (c->hasLight() && (t.opacity[old] != t.opacity[id] || t.emission[old] != t.emission[id])) relighter_.update(p.x, p.y, p.z);
  markDirty(p.x, p.y, p.z, true);

  if (!entities_.empty() && blockOf(old).base() != blockOf(id).base()) {
    if (const auto it = entities_.find(p); it != entities_.end()) {
      const std::unique_ptr<BlockEntity> gone = std::move(it->second);
      entities_.erase(it);
      events().onBlockEntityRemoved(p, *gone);
    }
  }
  if (notify) notifyAround(p);
  if (t.log[old] && !t.log[id] && !t.leaf[id]) findOrphanLeaves(p);
  return true;
}

void World::breakNaturally(BlockPos p) {
  const BlockId id = get(p);
  if (!id) return;
  set(p, blockOf(id).afterBroken());
  events().onBlockBroken(p, id, false);
}

void World::markDirty(int x, int y, int z, bool urgent) {
  const int s0 = std::max(0, y - 1) >> 4, s1 = std::min(kWorldHeight - 1, y + 1) >> 4;
  u16 mask = 0;
  for (int s = s0; s <= s1; s++) mask = static_cast<u16>(mask | 1 << s);
  for (int cz = (z - 1) >> 4; cz <= (z + 1) >> 4; cz++)
    for (int cx = (x - 1) >> 4; cx <= (x + 1) >> 4; cx++) {
      Chunk* c = chunk(cx, cz);
      if (!c || c->state != Chunk::State::Live) continue;
      c->dirtySections |= mask;
      if (urgent) c->urgentSections |= mask;
      dirty_.insert(c);
    }
}

std::vector<BlockPos> World::explode(const Vec3& center, double radius) {
  const BlockTables& t = tables();
  const BlockPos o = BlockPos::of(center);
  const int r = static_cast<int>(std::ceil(radius));
  std::vector<BlockPos> chain;
  for (int b = -r; b <= r; b++)
    for (int c = -r; c <= r; c++)
      for (int a = -r; a <= r; a++) {
        if (std::sqrt(a * a + b * b + c * c) > radius - random_.next() * 1.1) continue;
        const BlockPos p = o.offset(a, b, c);
        const BlockId id = get(p);
        if (!id || blockOf(id).props().hardness < 0 || t.fluid[id]) continue;
        if (id == block::cracker) {
          chain.push_back(p);
          set(p, block::air, false);
          continue;
        }
        set(p, block::air);
        if (random_.chance(.35)) events().onBlockBroken(p, id, true);
      }
  return chain;
}

// ───────────────────────── 方塊實體 ─────────────────────────

BlockEntity* World::entityAt(BlockPos p) const {
  const auto it = entities_.find(p);
  return it == entities_.end() ? nullptr : it->second.get();
}

void World::addEntity(BlockPos p, std::unique_ptr<BlockEntity> entity) { entities_[p] = std::move(entity); }

void World::updateEntities(double seconds) {
  for (const auto& [pos, entity] : entities_)
    if (loaded(pos.x, pos.z)) entity->update(*this, pos, seconds);
}

// ───────────────────────── 時間推進 ─────────────────────────

void World::notifyAround(BlockPos p) {
  updates_.push_back(p);
  for (const auto& s : kStep) updates_.push_back(p.offset(s[0], s[1], s[2]));
}

void World::flushUpdates() {
  // 處理過程可能再產生新的更新，因此用索引走訪並設上限
  constexpr std::size_t kLimit = 4000;
  std::size_t n = 0;
  for (; n < updates_.size() && n < kLimit; n++) {
    const BlockPos p = updates_[n];
    if (const BlockId id = get(p)) blockOf(id).onNeighborChanged(*this, p);
  }
  updates_.erase(updates_.begin(), updates_.begin() + static_cast<std::ptrdiff_t>(n));
}

void World::schedule(BlockPos p, int ticks) {
  if (scheduledSet_.insert(p).second) scheduled_[now_ + ticks].push_back(p);
}

void World::runScheduled() {
  const auto it = scheduled_.begin();
  if (it == scheduled_.end() || it->first > now_) return;
  const std::vector<BlockPos> due = std::move(it->second);
  scheduled_.erase(it);
  constexpr std::size_t kLimit = 300;
  for (std::size_t i = 0; i < due.size(); i++) {
    scheduledSet_.erase(due[i]);
    if (i < kLimit) blockOf(get(due[i])).onScheduledTick(*this, due[i]);
    else schedule(due[i], 1);  // 太多就分散到下一刻
  }
}

void World::tick(const Vec3& center) {
  now_++;
  flushUpdates();
  runScheduled();
  decayLeaves();
  const int cx = floorInt(center.x) >> 4, cz = floorInt(center.z) >> 4;
  for (int j = -4; j <= 4; j++)
    for (int i = -4; i <= 4; i++) {
      const Chunk* c = chunk(cx + i, cz + j);
      if (!c || c->state != Chunk::State::Live) continue;
      for (int k = 0; k < 14; k++) {
        const int index = random_.below(kChunkVolume);
        const BlockId id = c->block(index);
        if (id) blockOf(id).onRandomTick(*this, {c->pos.x * 16 + (index & 15), index >> 8, c->pos.z * 16 + (index >> 4 & 15)});
      }
    }
}

// 砍掉樹幹後，連不到樹幹的葉子會陸續飄落
void World::findOrphanLeaves(BlockPos cut) {
  constexpr int R = 7, S = 2 * R + 1;
  const BlockTables& t = tables();
  std::array<u8, S * S * S> distance{};
  std::vector<std::array<int, 3>> queue;
  auto cell = [&distance](int a, int b, int c) -> u8& { return distance[(b + R) * S * S + (c + R) * S + a + R]; };
  for (int b = -R; b <= R; b++)
    for (int c = -R; c <= R; c++)
      for (int a = -R; a <= R; a++)
        if (t.log[get(cut.offset(a, b, c))]) {
          cell(a, b, c) = 1;
          queue.push_back({a, b, c});
        }
  for (std::size_t h = 0; h < queue.size(); h++) {
    const auto [a, b, c] = queue[h];
    const u8 n = cell(a, b, c);
    if (n > 6) continue;
    for (const auto& s : kStep) {
      const int p = a + s[0], q = b + s[1], r = c + s[2];
      if (std::abs(p) > R || std::abs(q) > R || std::abs(r) > R || cell(p, q, r)) continue;
      if (t.leaf[get(cut.offset(p, q, r))]) {
        cell(p, q, r) = static_cast<u8>(n + 1);
        queue.push_back({p, q, r});
      }
    }
  }
  for (int b = -6; b <= 6; b++)
    for (int c = -5; c <= 5; c++)
      for (int a = -5; a <= 5; a++) {
        const BlockPos p = cut.offset(a, b, c);
        if (!cell(a, b, c) && t.leaf[get(p)] && decayingSet_.insert(p).second) decaying_.push_back(p);
      }
}

void World::decayLeaves() {
  for (int i = 0; i < 3 && !decaying_.empty(); i++) {
    const int k = random_.below(static_cast<int>(decaying_.size()));
    const BlockPos p = decaying_[k];
    decaying_[k] = decaying_.back();
    decaying_.pop_back();
    decayingSet_.erase(p);
    if (tables().leaf[get(p)]) breakNaturally(p);
  }
}

}  // namespace fy
