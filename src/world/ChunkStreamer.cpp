#include "world/ChunkStreamer.h"

#include <chrono>

namespace fy {

namespace {

constexpr int kPadded = 18, kLayer = kPadded * kPadded;
constexpr double kEdge = .3;  // 讓圓形視野的邊緣比較平滑

class Stopwatch {
 public:
  double ms() const { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count(); }

 private:
  std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};

}  // namespace

ChunkStreamer::Shared::Shared(u32 seed)
    : generators([seed] { return std::make_unique<TerrainGenerator>(seed); }), builders([] { return std::make_unique<ChunkBuilder>(); }) {}

ChunkStreamer::ChunkStreamer(World& world, ThreadPool& pool, ChunkRenderSink* sink)
    : world_(world), pool_(pool), sink_(sink), shared_(std::make_shared<Shared>(world.seed())), volumeBlocks_(kLayer * (kWorldHeight + 2)), volumeLight_(kLayer * (kWorldHeight + 2)) {}

ChunkStreamer::~ChunkStreamer() {
  shared_->cancelled = true;
  std::vector<Chunk*> all;
  for (const auto& [pos, c] : world_.chunks()) all.push_back(c.get());
  for (Chunk* c : all) unload(*c);
}

void ChunkStreamer::setCenter(const Vec3& p, int radius) {
  const ChunkPos c = ChunkPos::of(floorInt(p.x), floorInt(p.z));
  if (radius != radius_) {
    radius_ = radius;
    order_.clear();
    // 建網格需要八個鄰居都有地形，所以外圍要多載入一圈（含斜對角）
    const int R = radius + 2;
    for (int z = -R; z <= R; z++)
      for (int x = -R; x <= R; x++)
        if (const double d = std::hypot(x, z); d <= radius + kEdge + 1.415) order_.push_back({x, z, d});
    std::sort(order_.begin(), order_.end(), [](const Offset& a, const Offset& b) { return a.distance < b.distance; });
    center_ = {1 << 29, 1 << 29};
  }
  if (c == center_) return;
  center_ = c;
  std::vector<Chunk*> far;
  for (const auto& [pos, chunk] : world_.chunks())
    if (std::hypot(pos.x - c.x, pos.z - c.z) > radius + 2.6) far.push_back(chunk.get());
  for (Chunk* chunk : far) unload(*chunk);
}

void ChunkStreamer::unload(Chunk& c) {
  if (sink_) sink_->releaseChunk(c);
  world_.removeChunk(c.pos);
}

void ChunkStreamer::update(double budgetMs) {
  const Stopwatch watch;
  collectResults(budgetMs);
  rebuildDirty(budgetMs - watch.ms());
  dispatch();
}

// ───────────────────────── 派工 ─────────────────────────

void ChunkStreamer::dispatch() {
  const int limit = pool_.size() * 3;
  for (const Offset& o : order_) {
    if (inFlight_ >= limit) return;
    const ChunkPos p{center_.x + o.x, center_.z + o.z};
    Chunk* c = world_.chunk(p.x, p.z);
    if (!c) c = &world_.createChunk(p);
    if (c->state == Chunk::State::Empty) requestTerrain(*c);
    else if (c->state == Chunk::State::Generated && o.distance <= radius_ + kEdge) requestMesh(*c);
  }
}

void ChunkStreamer::requestTerrain(Chunk& c) {
  c.state = Chunk::State::Generating;
  inFlight_++;
  pool_.submit([shared = shared_, pos = c.pos, ticket = c.ticket] {
    if (shared->cancelled) return;
    ChunkData data = shared->generators.borrow()->generate(pos);
    std::lock_guard lock(shared->mutex);
    shared->generated.push_back({pos, ticket, std::move(data)});
  });
}

std::optional<u64> ChunkStreamer::neighborhoodVersion(const Chunk& c) const {
  u64 sum = 0;
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
      const Chunk* n = world_.chunk(c.pos.x + i, c.pos.z + j);
      if (!n || !n->hasBlocks()) return std::nullopt;
      sum += n->version;
    }
  return sum;
}

bool ChunkStreamer::requestMesh(Chunk& c) {
  const auto version = neighborhoodVersion(c);
  if (!version) return false;
  std::vector<BlockId> nine(9 * kChunkVolume);
  for (int j = 0; j < 3; j++)
    for (int i = 0; i < 3; i++) {
      const auto& src = world_.chunk(c.pos.x + i - 1, c.pos.z + j - 1)->data->blocks;
      std::copy(src.begin(), src.end(), nine.begin() + (j * 3 + i) * kChunkVolume);
    }
  c.state = Chunk::State::Meshing;
  inFlight_++;
  pool_.submit([shared = shared_, pos = c.pos, ticket = c.ticket, version = *version, nine = std::move(nine), grass = c.data->grassTint, foliage = c.data->foliageTint] {
    if (shared->cancelled) return;
    ChunkBuilder::Result result = shared->builders.borrow()->build(nine, grass, foliage, pos);
    std::lock_guard lock(shared->mutex);
    shared->meshed.push_back({pos, ticket, version, std::move(result)});
  });
  return true;
}

// ───────────────────────── 收件 ─────────────────────────

void ChunkStreamer::collectResults(double budgetMs) {
  const Stopwatch watch;
  std::vector<Generated> generated;
  std::vector<Meshed> meshed;
  {
    std::lock_guard lock(shared_->mutex);
    generated.swap(shared_->generated);
    meshed.swap(shared_->meshed);
  }
  // 區塊可能在計算途中被卸載，票號不符就丟棄
  auto find = [this](ChunkPos p, u64 ticket) {
    Chunk* c = world_.chunk(p.x, p.z);
    return c && c->ticket == ticket ? c : nullptr;
  };
  for (Generated& g : generated) {
    inFlight_--;
    if (Chunk* c = find(g.pos, g.ticket)) world_.install(*c, std::move(g.data));
  }
  std::size_t done = 0;
  for (; done < meshed.size() && (done == 0 || watch.ms() < budgetMs); done++) {
    Meshed& m = meshed[done];
    inFlight_--;
    Chunk* c = find(m.pos, m.ticket);
    if (!c) continue;
    if (neighborhoodVersion(*c) != m.version) {  // 計算期間方塊被改過，重來一次
      c->state = Chunk::State::Generated;
      continue;
    }
    c->light = std::move(m.result.light);
    c->state = Chunk::State::Live;
    c->dirtySections = c->urgentSections = 0;
    world_.wakeSignals(c->pos);
    if (sink_)
      for (int s = 0; s < kSections; s++) sink_->uploadSection(*c, s, m.result.sections[s]);
  }
  if (done < meshed.size()) {  // 沒時間處理的留到下一幀
    std::lock_guard lock(shared_->mutex);
    shared_->meshed.insert(shared_->meshed.begin(), std::make_move_iterator(meshed.begin() + static_cast<std::ptrdiff_t>(done)), std::make_move_iterator(meshed.end()));
  }
}

double ChunkStreamer::progress(int radius) const {
  int total = 0, ready = 0;
  for (const Offset& o : order_) {
    if (o.distance > radius + kEdge) break;
    const Chunk* c = world_.chunk(center_.x + o.x, center_.z + o.z);
    total += 2;
    if (c) ready += c->state == Chunk::State::Live ? 2 : c->hasBlocks() ? 1 : 0;
  }
  return total ? static_cast<double>(ready) / total : 0;
}

// ───────────────────────── 重建 ─────────────────────────

void ChunkStreamer::rebuildDirty(double budgetMs) {
  auto& dirty = world_.dirtyChunks();
  if (dirty.empty()) return;
  const Stopwatch watch;
  // 玩家剛改動的部分一定立刻重建，光照擴散的部分可以分幾幀完成
  for (Chunk* c : dirty) {
    if (!c->urgentSections) continue;
    rebuild(*c, c->urgentSections);
    c->dirtySections = static_cast<u16>(c->dirtySections & ~c->urgentSections);
    c->urgentSections = 0;
  }
  std::vector<Chunk*> list(dirty.begin(), dirty.end());
  auto distance = [this](const Chunk* c) { return std::hypot(c->pos.x - center_.x, c->pos.z - center_.z); };
  std::sort(list.begin(), list.end(), [&](const Chunk* a, const Chunk* b) { return distance(a) < distance(b); });
  for (Chunk* c : list) {
    if (watch.ms() > budgetMs) break;
    if (c->dirtySections) rebuild(*c, c->dirtySections);
    c->dirtySections = 0;
    dirty.erase(c);
  }
}

void ChunkStreamer::rebuild(Chunk& c, unsigned mask) {
  if (!c.hasLight() || !sink_ || !mask) return;
  int low = 0, high = kSections - 1;
  while (!(mask >> low & 1)) low++;
  while (!(mask >> high & 1)) high--;
  // 水深要往下看，所以多抓一些
  const int y0 = std::max(0, low * 16 - 26), y1 = std::min(kWorldHeight - 1, high * 16 + 16);
  if (y0 == 0) {
    std::fill_n(volumeBlocks_.begin(), kLayer, block::core);
    std::fill_n(volumeLight_.begin(), kLayer, u8{0});
  }
  if (y1 == kWorldHeight - 1) {
    std::fill_n(volumeBlocks_.begin() + kLayer * (kWorldHeight + 1), kLayer, block::air);
    std::fill_n(volumeLight_.begin() + kLayer * (kWorldHeight + 1), kLayer, u8{0xF0});
  }
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
      const Chunk* n = world_.chunk(c.pos.x + i, c.pos.z + j);
      const int sx = i < 0 ? 15 : 0, nx = i == 0 ? 16 : 1, dx = i < 0 ? 0 : i == 0 ? 1 : 17;
      const int sz = j < 0 ? 15 : 0, nz = j == 0 ? 16 : 1, dz = j < 0 ? 0 : j == 0 ? 1 : 17;
      for (int y = y0; y <= y1; y++)
        for (int z = 0; z < nz; z++) {
          const int from = blockIndex(sx, y, sz + z), to = (y + 1) * kLayer + (dz + z) * kPadded + dx;
          if (n && n->hasBlocks()) std::copy_n(n->data->blocks.begin() + from, nx, volumeBlocks_.begin() + to);
          else std::fill_n(volumeBlocks_.begin() + to, nx, block::air);
          if (n && n->hasLight()) std::copy_n(n->light.begin() + from, nx, volumeLight_.begin() + to);
          else std::fill_n(volumeLight_.begin() + to, nx, u8{0xF0});
        }
    }
  for (int s = low; s <= high; s++)
    if (mask >> s & 1)
      sink_->uploadSection(c, s, mesher_.build({volumeBlocks_.data(), volumeLight_.data(), kPadded}, {1, 1, s * 16, s * 16 + 16, 16, 16, c.data->grassTint.data(), c.data->foliageTint.data(), c.pos.x * 16, c.pos.z * 16}));
}

}  // namespace fy
