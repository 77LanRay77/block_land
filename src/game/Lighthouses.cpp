#include "game/Lighthouses.h"

#include "core/Bytes.h"

namespace fy {

namespace {
constexpr double kSearchRadius = 1100;
constexpr double kSearchAgain = 180;  // 離上次搜尋的位置多遠才再找一次

double flatDistance(const Vec3& p, BlockPos b) { return std::hypot(b.x + .5 - p.x, b.z + .5 - p.z); }
}  // namespace

Lighthouses::Lighthouses(u32 seed, ThreadPool& pool) : pool_(pool), search_(std::make_shared<Search>(seed)) {}

void Lighthouses::update(const Vec3& player) {
  if (searching_) {
    std::unique_lock lock(search_->mutex, std::try_to_lock);
    if (!lock || !search_->ready) return;
    known_ = std::move(search_->found);
    search_->ready = searching_ = false;
  }
  if (searchedFrom_ && (*searchedFrom_ - player).horizontalLength() < kSearchAgain) return;
  searchedFrom_ = player;
  searching_ = true;
  pool_.submit([search = search_, player] {
    std::lock_guard lock(search->mutex);
    search->found.clear();
    for (const auto& lamp : search->generator.lighthouses(player.x, player.z, kSearchRadius)) search->found.push_back(lamp.pos);
    search->ready = true;
  });
}

std::optional<BlockPos> Lighthouses::nearestUnlit(const Vec3& from) const {
  std::optional<BlockPos> best;
  for (const BlockPos& p : known_)
    if (!isLit(p) && (!best || flatDistance(from, p) < flatDistance(from, *best))) best = p;
  return best;
}

bool Lighthouses::protects(const Vec3& p) const {
  return std::any_of(lit_.begin(), lit_.end(), [&](const BlockPos& l) { return flatDistance(p, l) < kSafeRadius; });
}

int Lighthouses::crystalsIn(BlockPos lamp) const {
  for (const auto& [pos, n] : partial_)
    if (pos == lamp) return n;
  return 0;
}

void Lighthouses::insertCrystals(BlockPos lamp, int count) {
  for (auto& [pos, n] : partial_)
    if (pos == lamp) {
      n += count;
      return;
    }
  partial_.emplace_back(lamp, count);
}

void Lighthouses::light(BlockPos lamp) {
  if (!isLit(lamp)) lit_.push_back(lamp);
  std::erase_if(partial_, [&](const auto& p) { return p.first == lamp; });
}

void Lighthouses::addBeams(std::vector<LightBeam>& out, const Vec3& eye, const Environment& env, double time) const {
  const double strength = .12 + env.night * .88;
  for (const BlockPos& l : lit_) {
    if (flatDistance(eye, l) > 900) continue;
    const double a = time * .35 + (l.x * 7 + l.z * 13) % 100;
    for (const double turn : {0., kPi}) {
      const Vec3 dir = Vec3{std::cos(a + turn), -.035, std::sin(a + turn)}.normalized();
      out.push_back({l.center(), dir, .5, 9, 260, {1.2, .86, .5}, .5 * strength});
    }
  }
}

void Lighthouses::save(ByteWriter& out) const {
  out.put(static_cast<u32>(lit_.size()));
  for (const BlockPos& p : lit_) out.put(p);
  out.put(static_cast<u32>(partial_.size()));
  for (const auto& [pos, n] : partial_) {
    out.put(pos);
    out.put(static_cast<i32>(n));
  }
}

void Lighthouses::load(ByteReader& in) {
  lit_.clear();
  partial_.clear();
  for (u32 n = in.count(12); n > 0; n--) lit_.push_back(in.blockPos());
  for (u32 n = in.count(16); n > 0; n--) {
    const BlockPos p = in.blockPos();
    partial_.emplace_back(p, std::clamp(in.get<i32>(), 0, kCrystalsNeeded));
  }
}

}  // namespace fy
