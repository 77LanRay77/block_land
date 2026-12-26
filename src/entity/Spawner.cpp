#include "entity/Spawner.h"

#include "entity/Animals.h"
#include "entity/EntityManager.h"
#include "entity/Player.h"
#include "game/Level.h"

namespace fy {

namespace {

// 各生態區會出現的動物；重複列出代表比較常見
const std::vector<std::string>& faunaOf(Biome b) {
  static const std::unordered_map<Biome, std::vector<std::string>> table = {
      {Biome::Meadow, {"deer", "deer", "boar", "magpie"}},
      {Biome::Camphor, {"boar", "magpie", "deer", "boar", "bear"}},
      {Biome::Bamboo, {"boar", "magpie"}},
      {Biome::Tea, {"deer", "magpie"}},
      {Biome::Cypress, {"bear", "deer", "deer", "magpie"}},
      {Biome::Cherry, {"deer", "deer", "magpie"}},
      {Biome::Silver, {"deer", "boar"}},
      {Biome::Alpine, {"deer", "deer", "bear"}},
      {Biome::Snow, {"bear"}},
      {Biome::Gorge, {"magpie"}},
      {Biome::River, {"magpie", "deer"}},
      {Biome::Basalt, {"magpie"}},
  };
  static const std::vector<std::string> none;
  const auto it = table.find(b);
  return it == table.end() ? none : it->second;
}

const MobSpec& specOf(const std::string& kind) {
  if (kind == "deer") return Deer::spec();
  if (kind == "boar") return Boar::spec();
  if (kind == "bear") return Bear::spec();
  if (kind == "turtle") return SeaTurtle::spec();
  return Magpie::spec();
}

}  // namespace

Spawner::Census Spawner::count() const {
  Census c;
  level_.entities().each<Mob>([&](const Mob& m) {
    if (m.hostile()) c.monsters++;
    else if (dynamic_cast<const Fish*>(&m)) c.fish++;
    else if (dynamic_cast<const SeaTurtle*>(&m)) c.turtles++;
    else if (!m.persistent()) c.animals++;
  });
  return c;
}

std::optional<Spawner::Spot> Spawner::randomSpot(double nearest, double farthest) {
  Random& r = level_.random();
  const double a = r.range(0, kTau), d = r.range(nearest, farthest);
  const Vec3& p = level_.player().pos();
  const Spot s{floorInt(p.x + std::cos(a) * d), floorInt(p.z + std::sin(a) * d)};
  if (!level_.world().lit(s.x, s.z)) return std::nullopt;
  return s;
}

Spawner::Ground Spawner::groundAt(int x, int z) const {
  const World& w = level_.world();
  const BlockTables& t = BlockRegistry::get().tables();
  for (int y = kWorldHeight - 1; y > 1; y--) {
    const BlockId id = w.get(x, y, z);
    if (!id) continue;
    if (t.fluid[id]) return {y, id, true};
    if (!t.solid[id] || t.leaf[id] || t.log[id] || id == block::bamboo || id == block::bambooTop) continue;
    return {y, id, false};
  }
  return {};
}

void Spawner::update(double dt) {
  wait_ -= dt;
  if (wait_ > 0) return;
  wait_ = .5;
  const Census c = count();
  spawnAnimals(c, false);
  spawnFish(c, false);
  if (level_.config().monsters && !level_.player().ignoredByMobs()) spawnMonsters(c);
}

void Spawner::populate() {
  for (int i = 0; i < 60; i++) {
    const Census c = count();
    spawnAnimals(c, true);
    spawnFish(c, true);
  }
}

void Spawner::spawnAnimals(const Census& c, bool first) {
  Random& r = level_.random();
  const World& w = level_.world();
  const double nearest = first ? 9 : 28;
  if (c.animals < 13 && (first || r.chance(.35)))
    if (const auto s = randomSpot(nearest, 62)) {
      const Ground g = groundAt(s->x, s->z);
      const bool natural = g.block == block::grass || g.block == block::snowgrass || g.block == block::soil || g.block == block::mossrock || g.block == block::basalt;
      const auto& fauna = faunaOf(w.biome(s->x, s->z));
      if (!g.wet && natural && !fauna.empty()) herd(r.pick(fauna), s->x, g.y + 1, s->z);
    }
  if (c.turtles < 3 && (first || r.chance(.1)))
    if (const auto s = randomSpot(nearest, 58)) {
      const Ground g = groundAt(s->x, s->z);
      if (!g.wet && g.block == block::sand && g.y <= kSeaLevel + 3) herd("turtle", s->x, g.y + 1, s->z);
    }
}

void Spawner::herd(const std::string& kind, int x, int y, int z) {
  Random& r = level_.random();
  const MobSpec& spec = specOf(kind);
  const int n = r.between(spec.herdMin, spec.herdMax);
  for (int i = 0; i < n; i++) {
    const int mx = x + (i ? r.between(-3, 3) : 0), mz = z + (i ? r.between(-3, 3) : 0);
    if (!level_.world().lit(mx, mz)) continue;
    const Ground g = groundAt(mx, mz);
    if (g.wet || std::abs(g.y + 1 - y) > 3) continue;
    const Vec3 at{mx + .5, g.y + 1.02, mz + .5};
    if (level_.physics().blocked({at.x - spec.halfWidth, at.y, at.z - spec.halfWidth, at.x + spec.halfWidth, at.y + spec.height, at.z + spec.halfWidth})) continue;
    Mob* mob = level_.entities().spawnMob(kind, at);
    // 鹿群與豬群裡偶爾會有幼崽
    if (auto* land = dynamic_cast<LandAnimal*>(mob); land && i > 1 && r.chance(.35)) land->makeBaby(.3);
  }
}

void Spawner::spawnFish(const Census& c, bool first) {
  Random& r = level_.random();
  const World& w = level_.world();
  if (c.fish >= 14 || !(first || r.chance(.5))) return;
  const auto s = randomSpot(first ? 5 : 12, 40);
  if (!s) return;
  const Ground g = groundAt(s->x, s->z);
  auto isWater = [&](int y) { return w.blockAt({s->x, y, s->z}).fluid() == Fluid::Water; };
  if (!g.wet || !isWater(g.y)) return;
  int bottom = g.y;
  while (bottom > 1 && isWater(bottom - 1)) bottom--;
  if (g.y - bottom < 1) return;
  const int variant = r.below(3), n = r.between(3, 5);
  const double depth = bottom + r.next() * (g.y - bottom);
  for (int i = 0; i < n; i++) {
    const double x = s->x + r.range(.2, .8), y = depth + r.range(0, .4), z = s->z + r.range(.2, .8);
    level_.entities().spawn<Fish>(Vec3{x, y, z}, variant);
  }
}

void Spawner::spawnMonsters(const Census& c) {
  Random& r = level_.random();
  const World& w = level_.world();
  const Vec3& player = level_.player().pos();
  const bool night = level_.environment().night > .6;
  const int day = level_.clock().day();
  const int limit = night ? std::min(9, static_cast<int>(2 + day * 1.5)) : 5;  // 前幾天比較溫和
  if (c.monsters >= limit) return;
  for (int i = 0; i < 3; i++) {
    const auto s = randomSpot(17, 42);
    if (!s || level_.sanctuaryAt({s->x + .5, 0, s->z + .5})) continue;
    const Ground g = groundAt(s->x, s->z);
    const bool cave = player.y < g.y - 5 || r.chance(.35) || !night;
    int y = g.y + 1;
    if (cave) {
      y = floorInt(player.y) + r.below(18) - 9;
      for (int n = 0; n < 10 && y > 2 && !w.blockAt({s->x, y - 1, s->z}).solid(); n++) y--;
      if (y >= g.y - 1) continue;
    } else if (g.wet) {
      continue;
    }
    const BlockPos p{s->x, y, s->z};
    if (!w.blockAt(p.down()).solid() || w.blockAt(p).solid() || w.blockAt(p.up()).solid() || w.blockAt(p).fluid() != Fluid::None) continue;
    const int l = w.light(p);
    if ((l & 15) > 4 || (cave && (l >> 4) > 3) || std::abs(y - player.y) > 24) continue;
    std::string kind;
    if (cave) kind = r.chance(.66) ? "crab" : r.chance(.55) ? "wisp" : "wraith";
    else kind = r.chance(day > 2 ? .24 : .08) ? "wisp" : "wraith";
    level_.entities().spawnMob(kind, {p.x + .5, p.y + (kind == "wisp" ? .8 : .02), p.z + .5});
    return;
  }
}

}  // namespace fy
