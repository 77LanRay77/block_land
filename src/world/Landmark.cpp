#include "world/Landmark.h"

#include "world/TerrainGenerator.h"

namespace fy {

namespace {

BlockId id(const char* key) { return BlockRegistry::get().find(key); }
bool opaque(BlockId b) { return BlockRegistry::get().tables().opaque[b]; }

}  // namespace

void Landmark::foundation(LandmarkCanvas& c, const LandmarkSite& s, int dx, int dz, BlockId material, int depth) {
  for (int k = 0; k < depth; k++) {
    const auto here = c.get(s.x + dx, s.y - k, s.z + dz);
    if (k > 0 && here && *here && opaque(*here)) break;
    c.put(s.x + dx, s.y - k, s.z + dz, material);
  }
}

void Landmark::clearCylinder(LandmarkCanvas& c, const LandmarkSite& s, int radius, int y0, int y1) {
  for (int dz = -radius; dz <= radius; dz++)
    for (int dx = -radius; dx <= radius; dx++)
      if (dx * dx + dz * dz <= radius * radius + 1)
        for (int k = y0; k <= y1; k++) c.put(s.x + dx, s.y + k, s.z + dz, block::air);
}

namespace {

// 燈塔：主線目標，蓋在三面環海的岬角
class Lighthouse : public Landmark {
 public:
  Lighthouse() : Landmark("lighthouse", 256, 70, 1) {}

  std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const override {
    const int h = floorInt(here.height);
    if (h < kSeaLevel + 2 || h > kSeaLevel + 18 || here.valley > .2) return std::nullopt;
    const auto [nearLow, nearHigh] = terrain.heightRange(x, z, 5);
    const auto [farLow, farHigh] = terrain.heightRange(x, z, 17);
    if (farLow < kSeaLevel - 1 && nearLow > kSeaLevel && nearHigh - nearLow < 8) return h;
    return std::nullopt;
  }

  void build(const LandmarkSite& s, LandmarkCanvas& c, u32) const override {
    const BlockId stoneBricks = id("stone_bricks"), marbleBricks = id("marble_bricks"), redBricks = id("red_bricks"), redTiles = id("red_tiles"), glass = id("glass"), copper = id("copper_block"), fence = id("fence");
    constexpr int kTower = 18;
    const int x = s.x, y = s.y, z = s.z;
    clearCylinder(c, s, 6, 1, kTower + 9);
    for (int dz = -6; dz <= 6; dz++)
      for (int dx = -6; dx <= 6; dx++) {
        const double d = std::sqrt(dx * dx + dz * dz);
        if (d < 6.2) foundation(c, s, dx, dz, d < 5.2 ? stoneBricks : block::mossrock, 12);
      }
    // 紅白相間的塔身
    for (int k = 1; k <= kTower; k++)
      for (int dz = -4; dz <= 4; dz++)
        for (int dx = -4; dx <= 4; dx++) {
          const double d = std::sqrt(dx * dx + dz * dz), radius = k < 6 ? 3.9 : 3.4;
          if (d < 2.5 || d >= radius) continue;
          const bool window = k % 6 == 4 && ((dx == 0 && dz >= 3) || (dz == 0 && std::abs(dx) >= 3));
          c.put(x + dx, y + k, z + dz, window ? glass : ((k - 1) / 3 & 1) ? redBricks : marbleBricks);
        }
    for (int k = 1; k <= 2; k++)
      for (int dz = 3; dz <= 4; dz++) c.put(x, y + k, z + dz, block::air);
    // 瞭望台、燈室與塔頂
    for (int dz = -5; dz <= 5; dz++)
      for (int dx = -5; dx <= 5; dx++) {
        const double d = std::sqrt(dx * dx + dz * dz);
        if (d < 4.7) c.put(x + dx, y + kTower, z + dz, stoneBricks);
        if (d >= 3.9 && d < 4.7) c.put(x + dx, y + kTower + 1, z + dz, fence);
        if (d >= 2.5 && d < 3.4)
          for (int k = 1; k <= 3; k++) c.put(x + dx, y + kTower + k, z + dz, std::abs(dx) == 2 && std::abs(dz) == 2 ? copper : dx == 0 && dz == 3 && k < 3 ? block::air : glass);
        for (int k = 0; k < 4; k++)
          if (d < 3.9 - k) c.put(x + dx, y + kTower + 4 + k, z + dz, k == 3 ? copper : redTiles);
      }
    for (int k = 1; k <= kTower; k++) c.put(x, y + k, z - 2, id("ladder_s"));
    c.put(x, y + kTower + 1, z, stoneBricks);
    c.put(x, y + kTower + 2, z, block::beacon);
    c.put(x + 2, y + 1, z, id("chest_w"));
    c.put(x - 2, y + 1, z, id("workbench"));
  }
};

// 涼亭：小小的補給點
class Pavilion : public Landmark {
 public:
  Pavilion() : Landmark("pavilion", 112, 7, .7) {}

  std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const override {
    const int h = floorInt(here.height);
    if (h < kSeaLevel + 4 || h > 118 || here.valley > .5) return std::nullopt;
    const auto [low, high] = terrain.heightRange(x, z, 4);
    if (high - low < 2.6 && !terrain.caveAt(x, h, z, h)) return h;
    return std::nullopt;
  }

  void build(const LandmarkSite& s, LandmarkCanvas& c, u32) const override {
    const BlockRegistry& reg = BlockRegistry::get();
    const BlockId stoneBricks = id("stone_bricks"), wave = id("tile_wave"), pillar = id("cypress_log"), planks = id("cypress_planks"), tiles = id("slate_tiles"), slab = id("slate_tiles_slab");
    const int x = s.x, y = s.y, z = s.z;
    clearCylinder(c, s, 4, 1, 6);
    for (int dz = -2; dz <= 2; dz++)
      for (int dx = -2; dx <= 2; dx++) foundation(c, s, dx, dz, (dx + dz) & 1 ? stoneBricks : wave, 5);
    for (const int dz : {-2, 2})
      for (const int dx : {-2, 2})
        for (int k = 1; k <= 3; k++) c.put(x + dx, y + k, z + dz, pillar);
    for (int dz = -3; dz <= 3; dz++)
      for (int dx = -3; dx <= 3; dx++) {
        const int m = std::max(std::abs(dx), std::abs(dz));
        const Direction inward = std::abs(dx) > std::abs(dz) ? (dx > 0 ? Direction::West : Direction::East) : (dz > 0 ? Direction::North : Direction::South);
        const BlockId eave = std::abs(dx) == std::abs(dz) ? slab : reg.variant("slate_tiles_stairs_", inward);
        if (m == 3) {
          c.put(x + dx, y + 4, z + dz, eave);
        } else if (m == 2) {
          c.put(x + dx, y + 4, z + dz, planks);
          c.put(x + dx, y + 5, z + dz, eave);
        } else {
          c.put(x + dx, y + 5, z + dz, tiles);
        }
      }
    c.put(x, y + 6, z, slab);
    c.put(x, y + 4, z, id("lantern"));
    c.put(x - 1, y + 1, z - 2, id("cypress_planks_slab"));
    c.put(x, y + 1, z - 2, id("chest_s"));
    c.put(x + 1, y + 1, z - 2, id("cypress_planks_slab"));
  }
};

// 山中的石板屋遺跡
class SlateHouse : public Landmark {
 public:
  SlateHouse() : Landmark("slatehouse", 176, 7, .75) {}

  std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const override {
    const int h = floorInt(here.height);
    if (h < 66 || h > 112) return std::nullopt;
    const auto [low, high] = terrain.heightRange(x, z, 5);
    if (high - low < 4 && !terrain.caveAt(x, h, z, h)) return floorInt((low + high) / 2);
    return std::nullopt;
  }

  void build(const LandmarkSite& s, LandmarkCanvas& c, u32) const override {
    Random r(s.seed);
    const BlockId roof = id("slate_tiles_slab");
    const int x = s.x, y = s.y, z = s.z;
    for (int dz = -3; dz <= 3; dz++)
      for (int dx = -4; dx <= 4; dx++) {
        foundation(c, s, dx, dz, r.chance(.3) ? block::mossrock : block::slate, 6);
        for (int k = 1; k <= 5; k++) c.put(x + dx, y + k, z + dz, block::air);
        const bool edge = std::abs(dx) == 4 || std::abs(dz) == 3;
        if (edge && !(dz == 3 && dx == 0)) {
          int height = 3;
          if (r.chance(.35)) height--;
          if (r.chance(.15)) height--;
          for (int k = 1; k <= height; k++) c.put(x + dx, y + k, z + dz, r.chance(.25) ? block::mossrock : block::slate);
        }
        if (dz < 0 && r.chance(.85)) c.put(x + dx, y + 4, z + dz, roof);
      }
    c.put(x - 3, y + 1, z - 2, id("chest_s"));
    c.put(x + 2, y + 1, z - 2, id("kiln_s"));
    c.put(x + 3, y + 1, z + 1, block::glowcap);
  }
};

// 石滬：退潮捕魚的心形石牆
class StoneWeir : public Landmark {
 public:
  StoneWeir() : Landmark("weir", 208, 12, .75) {}
  bool blocksTrees() const override { return false; }

  std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const override {
    const int h = floorInt(here.height);
    if (here.biome != Biome::Ocean || h < kSeaLevel - 6 || h > kSeaLevel - 2) return std::nullopt;
    const auto [low, high] = terrain.heightRange(x, z, 9);
    if (low > kSeaLevel - 9 && high < kSeaLevel) return h;
    return std::nullopt;
  }

  void build(const LandmarkSite& s, LandmarkCanvas& c, u32) const override {
    for (int i = 0; i < 90; i++) {
      const double t = i / 90.0 * 6.2832;
      if (std::abs(t - 3.1416) < .16) continue;  // 心尖留一道缺口
      const double heartX = 16 * std::pow(std::sin(t), 3), heartY = 13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t);
      wall(c, s.x + roundInt(heartX * .58), s.z - roundInt(heartY * .58));
    }
  }

 private:
  static void wall(LandmarkCanvas& c, int x, int z) {
    for (int k = kSeaLevel; k > kSeaLevel - 10; k--) {
      const auto here = c.get(x, k, z);
      if (here && *here && opaque(*here) && *here != block::coralstone && *here != block::basalt) break;
      c.put(x, k, z, hash3(x, k, z, 5) & 3 ? block::basalt : block::coralstone);
    }
  }
};

// 溫泉：泡著會慢慢回復生命
class HotSpring : public Landmark {
 public:
  HotSpring() : Landmark("spring", 104, 7, .75) {}

  std::optional<int> suitableHeight(TerrainGenerator& terrain, int x, int z, const TerrainSample& here) const override {
    const int h = floorInt(here.height);
    if (h < 60 || h > 122 || here.valley > .3) return std::nullopt;
    const auto [low, high] = terrain.heightRange(x, z, 4);
    if (high - low < 3 && !terrain.caveAt(x, h - 2, z, h)) return floorInt(low);
    return std::nullopt;
  }

  void build(const LandmarkSite& s, LandmarkCanvas& c, u32 worldSeed) const override {
    Random r(s.seed);
    const int x = s.x, y = s.y, z = s.z;
    for (int dz = -5; dz <= 5; dz++)
      for (int dx = -5; dx <= 5; dx++) {
        const double d = std::sqrt(dx * dx + dz * dz) + ((hash2(x + dx, z + dz, worldSeed) & 7) / 7.0 - .5) * .9;
        if (d < 4.6)
          for (int k = 1; k <= 5; k++) c.put(x + dx, y + k, z + dz, block::air);
        if (d < 3.3) {
          c.put(x + dx, y, z + dz, block::spring);
          if (d < 2.1) c.put(x + dx, y - 1, z + dz, block::spring);
          c.put(x + dx, y - (d < 2.1 ? 2 : 1), z + dz, block::mossrock);
        } else if (d < 4.6) {
          foundation(c, s, dx, dz, r.chance(.6) ? block::mossrock : block::stone, 4);
        }
      }
  }
};

}  // namespace

const Landmark& Landmark::lighthouse() {
  static const Lighthouse instance;
  return instance;
}

const std::vector<const Landmark*>& Landmark::all() {
  static const Pavilion pavilion;
  static const SlateHouse slateHouse;
  static const StoneWeir weir;
  static const HotSpring spring;
  static const std::vector<const Landmark*> list = {&lighthouse(), &pavilion, &slateHouse, &weir, &spring};
  return list;
}

}  // namespace fy
