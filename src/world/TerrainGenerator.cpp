#include "world/TerrainGenerator.h"

namespace fy {

namespace {

constexpr int kSea = kSeaLevel;

// 「離海遠近」到基礎高度的對照
constexpr std::array<std::pair<double, double>, 10> kHeightCurve = {{{-1.4, 12}, {-.45, 24}, {-.2, 35}, {-.06, 44}, {0, 48.4}, {.05, 51}, {.14, 54.5}, {.35, 61}, {.7, 70}, {1.4, 80}}};

double baseHeight(double c) {
  if (c <= kHeightCurve.front().first) return kHeightCurve.front().second;
  for (std::size_t i = 1; i < kHeightCurve.size(); i++)
    if (c < kHeightCurve[i].first) {
      const auto& [x0, y0] = kHeightCurve[i - 1];
      const auto& [x1, y1] = kHeightCurve[i];
      return mix(y0, y1, (c - x0) / (x1 - x0));
    }
  return kHeightCurve.back().second;
}

u16 pack565(double r, double g, double b) {
  return static_cast<u16>(static_cast<int>(std::min(1.0, r) * 31 + .5) | static_cast<int>(std::min(1.0, g) * 63 + .5) << 5 | static_cast<int>(std::min(1.0, b) * 31 + .5) << 11);
}

double unit(u32 h) { return h / 4294967296.0; }

struct Ore {
  const char* key;
  int tries, size, y0, y1;
};
constexpr Ore kOres[] = {{"coal_ore", 13, 11, 18, 118}, {"copper_ore", 9, 8, 12, 88}, {"iron_ore", 9, 7, 6, 66}, {"sulfur_ore", 4, 6, 5, 56}, {"dawn_ore", 3, 4, 5, 34}, {"jade_ore", 3, 4, 4, 28}, {"gravel", 3, 26, 20, 90}, {"clay", 1, 20, 34, 60}};

// 後來才加入的礦石：另外撒，不動到上面那些礦脈的亂數，舊世界挖過的地方才對得上
constexpr Ore kCinnabar{"cinnabar_ore", 6, 7, 5, 52};

bool isRock(BlockId id) { return id == block::stone || id == block::slate || id == block::marble || id == block::basalt; }

// 在岩石裡隨機走動，留下一條條礦脈
void scatter(const Ore& ore, Random& r, ChunkData& out) {
  const BlockId id = BlockRegistry::get().find(ore.key);
  for (int t = 0; t < ore.tries; t++) {
    int x = static_cast<int>(1 + r.next() * 14);
    const double u = r.next(), v = r.next();
    int y = static_cast<int>(ore.y0 + (u + v) * .5 * (ore.y1 - ore.y0));
    int z = static_cast<int>(1 + r.next() * 14);
    const int n = static_cast<int>(ore.size * (.5 + r.next() * .8));
    for (int i = 0; i < n; i++) {
      if (x >= 0 && x < 16 && z >= 0 && z < 16 && y > 2) {
        BlockId& cell = out.blocks[blockIndex(x, y, z)];
        if (isRock(cell)) cell = id;
      }
      switch (r.below(6)) {
        case 0: x++; break;
        case 1: x--; break;
        case 2: z++; break;
        case 3: z--; break;
        case 4: y++; break;
        default: y--;
      }
    }
  }
}

// 每個生態區長什麼樹、機率多少
std::optional<std::pair<TreeKind, double>> treeFor(Biome b) {
  switch (b) {
    case Biome::Meadow: return {{TreeKind::Camphor, .022}};
    case Biome::Camphor: return {{TreeKind::Camphor, .3}};
    case Biome::Cypress: return {{TreeKind::Cypress, .36}};
    case Biome::Cherry: return {{TreeKind::Cherry, .17}};
    case Biome::Beach: return {{TreeKind::Palm, .07}};
    case Biome::Tea: return {{TreeKind::Cherry, .012}};
    case Biome::Silver: return {{TreeKind::Camphor, .012}};
    case Biome::Alpine: return {{TreeKind::Cypress, .035}};
    case Biome::Gorge: return {{TreeKind::Camphor, .05}};
    case Biome::Basalt: return {{TreeKind::Palm, .012}};
    default: return std::nullopt;
  }
}

}  // namespace

const char* biomeName(Biome b) {
  constexpr const char* kNames[] = {"近海", "沙灘", "海風草原", "樟樹林", "竹林", "茶丘", "檜木霧林", "櫻花谷", "芒草坡", "高山草坡", "雪峰", "玄武岩岸", "大理石峽谷", "溪流"};
  return kNames[static_cast<int>(b)];
}

TerrainGenerator::TerrainGenerator(u32 seed)
    : seed_(seed),
      warp_(seed ^ 0x1a2b), continent_(seed ^ 0x77e1), mountain_(seed ^ 0x3c41), ridge_(seed ^ 0x90ab), hill_(seed ^ 0x5d2f), valley_(seed ^ 0x2e8d),
      temperature_(seed ^ 0x6b13), humidity_(seed ^ 0x4f77), flavor_(seed ^ 0x8c05), basalt_(seed ^ 0x19d3), patch_(seed ^ 0xd004),
      cave_{Noise(seed ^ 0xa001), Noise(seed ^ 0xb002), Noise(seed ^ 0xc003)} {}

TerrainSample TerrainGenerator::sample(double x, double z) const {
  // 扭曲座標讓海岸線自然彎曲
  const double wx = x + 46 * warp_.at(x / 190, z / 190), wz = z + 46 * warp_.at(x / 190 + 37.7, z / 190 - 11.3);
  const double c = continent_.fbm(wx / 640, wz / 640, 4) * 1.3 + .44 * std::exp(-(x * x + z * z) / 62000);
  const double mountain = smooth(.12, .46, c) * smooth(-.2, .3, mountain_.fbm(x / 430, z / 430, 2));
  double h = baseHeight(c);
  if (mountain > 0) h += mountain * std::pow(ridge_.ridge(wx / 250, wz / 250, 5), 1.25) * 104;
  h += hill_.fbm(x / 88, z / 88, 3) * (1.5 + 9.5 * smooth(0, .3, c));
  h += hill_.at(x / 19 + 50, z / 19) * 1.15 * smooth(-.05, .1, c);

  // 茶丘梯田
  const double tea = smooth(.26, .4, flavor_.at(x / 300 + 71, z / 300)) * (1 - smooth(.1, .4, mountain)) * smooth(.07, .17, c);
  if (tea > 0) {
    const double k = (h + 5 + 9 * hill_.at(x / 64 - 9, z / 64)) / 4, f = std::floor(k);
    h = mix(h, (f + smooth(.74, 1, k - f)) * 4 + .3, tea);
  }

  // 玄武岩柱狀海岸
  const double basalt = smooth(.24, .42, basalt_.at(x / 250, z / 250) + patch_.at(x / 31 + 3, z / 31) * .05) * smooth(-.09, -.02, c) * smooth(.2, .1, c);
  if (basalt > .02) {
    const int s = floorInt(z / 3), q = floorInt(x / 3 + (s & 1) * .5), n = static_cast<int>(hash2(q, s, seed_) & 7);
    h = mix(h, std::floor(h + 3.5) + (n < 3 ? 0 : n < 5 ? 1 : n < 7 ? 2 : 4), basalt);
  }

  // 溪谷與峽谷
  const double river = std::abs(valley_.fbm(wx / 470, wz / 470, 2)), width = .017 + .009 * valley_.at(x / 300, z / 300), land = smooth(.03, .12, c);
  const double spread = mix(.085, .036, mountain), valley = (1 - smooth(width, width + spread, river)) * land;
  if (valley > 0) {
    if (h > kSea) h = mix(h, std::min(h, kSea + 2 + (h - kSea) * .1), std::pow(valley, .7));
    const double channel = (1 - smooth(width * .85, width * 1.3, river)) * land;
    if (channel > 0) h = mix(h, std::min(h, kSea - 3.4), channel);
  }
  if (h > kWorldHeight - 12) h = kWorldHeight - 12 + (h - kWorldHeight + 12) * .1;

  const double edge = patch_.at(x / 37 - 8, z / 37) * .075 + patch_.at(x / 11, z / 11 + 6) * .03;  // 讓生態區交界呈自然鋸齒
  TerrainSample o;
  o.height = h;
  o.continent = c;
  o.mountain = mountain;
  o.temperature = temperature_.fbm(x / 560, z / 560, 2) - std::max(0.0, h - 62) / 95;
  o.humidity = humidity_.fbm(x / 480, z / 480, 2) * 1.2 + edge;
  o.flavor = flavor_.at(x / 260, z / 260 + 40) + edge;
  o.tea = tea;
  o.basalt = basalt;
  o.valley = valley;
  o.gorge = smooth(.2, .5, mountain) * smooth(.05, .4, valley);
  const double jitter = patch_.at(x / 23, z / 23) * 5;

  if (h < kSea + .5) o.biome = c < .04 ? Biome::Ocean : Biome::River;
  else if (basalt > .45) o.biome = Biome::Basalt;
  else if (h < kSea + 3.4 && c < .1) o.biome = Biome::Beach;
  else if (o.gorge > .5) o.biome = Biome::Gorge;
  else if (h > 126 + jitter) o.biome = Biome::Snow;
  else if (h > 104 + jitter) o.biome = Biome::Alpine;
  else if (h > 76 + jitter) o.biome = o.humidity > -.16 ? Biome::Cypress : Biome::Silver;
  else if (tea > .5) o.biome = Biome::Tea;
  else if (o.flavor > .34) o.biome = Biome::Cherry;
  else if (o.flavor < -.36) o.biome = Biome::Bamboo;
  else if (o.humidity > .06) o.biome = Biome::Camphor;
  else if (o.humidity < -.36) o.biome = Biome::Silver;
  else o.biome = Biome::Meadow;
  return o;
}

void TerrainGenerator::tints(const TerrainSample& s, int i, ChunkData& out) const {
  const double lush = smooth(-.45, .4, s.humidity), high = smooth(82, 124, s.height), cherry = smooth(.28, .4, s.flavor) * (1 - high), silver = smooth(-.22, -.42, s.humidity);
  double r = mix(.60, .31, lush), g = mix(.62, .58, lush), b = mix(.22, .17, lush);
  auto toward = [&](double R, double G, double B, double k) {
    r = mix(r, R, k);
    g = mix(g, G, k);
    b = mix(b, B, k);
  };
  toward(.46, .55, .29, high);
  toward(.50, .68, .27, cherry);
  toward(.72, .60, .24, silver * .8);
  toward(.36, .62, .15, s.tea * .7);
  out.grassTint[i] = pack565(r, g, b);
  out.foliageTint[i] = pack565(mix(.42, .22, lush) + high * .05, mix(.55, .50, lush), mix(.17, .15, lush) + high * .08);
}

// ───────────────────────── 洞穴 ─────────────────────────

double TerrainGenerator::caveNoise(int channel, double x, double y, double z) const {
  const Noise& n = cave_[channel];
  return channel == 2 ? n.at(x / 86, y / 44, z / 86) : n.at(x / 54, y / 33, z / 54);
}

bool TerrainGenerator::isCave(int y, int surface, int lowest, double a, double b, double chamber, double opening) {
  if (y < 4 || y > surface) return false;
  if (lowest <= kSea + 1 && y > lowest - 6) return false;  // 水邊不挖穿
  if (y > surface - 5 && opening < .1) return false;
  if (a * a + b * b < .0115 - .0045 * smooth(44, 92, y)) return true;  // 蜿蜒的隧道
  return chamber > .36 + .5 * smooth(30, 56, y);                      // 大洞窟
}

double TerrainGenerator::caveLattice(int channel, int x, int y, int z) const {
  const int gx = floorDiv(x, 4), gy = floorDiv(y, 4), gz = floorDiv(z, 4);
  const double fx = x / 4.0 - gx, fy = y / 4.0 - gy, fz = z / 4.0 - gz;
  auto v = [&](int i, int j, int m) { return caveNoise(channel, (gx + i) * 4, (gy + j) * 4, (gz + m) * 4); };
  return mix(mix(mix(v(0, 0, 0), v(1, 0, 0), fx), mix(v(0, 0, 1), v(1, 0, 1), fx), fz), mix(mix(v(0, 1, 0), v(1, 1, 0), fx), mix(v(0, 1, 1), v(1, 1, 1), fx), fz), fy);
}

bool TerrainGenerator::caveAt(int x, int y, int z, int surface) const {
  return isCave(y, surface, surface, caveLattice(0, x, y, z), caveLattice(1, x, y, z), caveLattice(2, x, y, z), flavor_.at(x / 90.0, z / 90.0));
}

// ───────────────────────── 樹木與遺跡的位置 ─────────────────────────

const std::vector<TerrainGenerator::Tree>& TerrainGenerator::treesOf(int cx, int cz) {
  const u64 key = ChunkPos{cx, cz}.key();
  if (const auto it = treeCache_.find(key); it != treeCache_.end()) return it->second;
  std::vector<Tree> out;
  Random r(hash2(cx, cz, seed_ ^ 0x51ed));
  // 偶爾出現的神木
  if (hash2(cx, cz, seed_ ^ 0x9e1) % 7 == 0) {
    const int x = cx * 16 + 8, z = cz * 16 + 8;
    const TerrainSample s = sample(x, z);
    if (s.biome == Biome::Cypress) {
      const int h = floorInt(s.height);
      if (std::abs(sample(x + 2, z + 2).height - s.height) < 3 && !caveAt(x, h, z, h)) out.push_back({x, h + 1, z, TreeKind::GiantCypress, static_cast<u32>(r.next() * 1e9)});
    }
  }
  const bool giant = !out.empty();
  for (int gz = 0; gz < 4; gz++)
    for (int gx = 0; gx < 4; gx++) {
      const int x = cx * 16 + gx * 4 + r.below(4), z = cz * 16 + gz * 4 + r.below(4);
      const double u = r.next();
      const u32 seed = static_cast<u32>(r.next() * 1e9);
      const TerrainSample s = sample(x, z);
      const int h = floorInt(s.height);
      if (h <= kSea) continue;
      const auto rule = treeFor(s.biome);
      if (!rule || u >= rule->second) continue;
      if (giant && std::abs(x - out[0].x) < 5 && std::abs(z - out[0].z) < 5) continue;
      const double slope = std::abs(sample(x + 2, z + 1).height - s.height);
      if (slope > (rule->first == TreeKind::Cypress ? 4 : 2.2) || caveAt(x, h, z, h) || caveAt(x, h - 1, z, h)) continue;
      if (nearLandmark(x, z)) continue;
      out.push_back({x, h + 1, z, rule->first, seed});
    }
  if (treeOrder_.size() > 900) {
    treeCache_.erase(treeOrder_.front());
    treeOrder_.pop_front();
  }
  treeOrder_.push_back(key);
  return treeCache_.emplace(key, std::move(out)).first->second;
}

std::pair<double, double> TerrainGenerator::heightRange(int x, int z, double d) const {
  double low = 999, high = -999;
  for (int a = 0; a < 8; a++) {
    const double h = sample(x + roundInt(std::cos(a * .785) * d), z + roundInt(std::sin(a * .785) * d)).height;
    low = std::min(low, h);
    high = std::max(high, h);
  }
  return {low, high};
}

const std::optional<LandmarkSite>& TerrainGenerator::siteOf(const Landmark& type, int rx, int rz) {
  const std::string& name = type.key();
  const u64 key = static_cast<u64>(name[0] * 31 + static_cast<int>(name.size())) << 48 ^ static_cast<u64>(static_cast<u32>(rx) & 0xFFFFFF) << 24 ^ (static_cast<u32>(rz) & 0xFFFFFF);
  if (const auto it = siteCache_.find(key); it != siteCache_.end()) return it->second;
  std::optional<LandmarkSite> found;
  constexpr int kEdge = 12;
  const int spacing = type.spacing();
  Random r(hash2(rx, rz, seed_ ^ static_cast<u32>(static_cast<int>(name.size()) * 7919 + name[0])));
  if (type.chance() >= 1 || r.chance(type.chance())) {
    for (int t = 0; t < type.attempts() && !found; t++) {
      const int x = rx * spacing + kEdge + r.below(spacing - 2 * kEdge), z = rz * spacing + kEdge + r.below(spacing - 2 * kEdge);
      if (const auto y = type.suitableHeight(*this, x, z, sample(x, z))) found = LandmarkSite{&type, x, *y, z, hash2(x, z, seed_)};
    }
  }
  return siteCache_.emplace(key, found).first->second;
}

std::vector<LandmarkSite> TerrainGenerator::landmarksIn(int x0, int z0, int x1, int z1) {
  std::vector<LandmarkSite> out;
  for (const Landmark* type : Landmark::all()) {
    const int R = type->spacing();
    for (int rz = floorDiv(z0, R); rz <= floorDiv(z1, R); rz++)
      for (int rx = floorDiv(x0, R); rx <= floorDiv(x1, R); rx++) {
        const auto& s = siteOf(*type, rx, rz);
        if (s && s->x >= x0 && s->x <= x1 && s->z >= z0 && s->z <= z1) out.push_back(*s);
      }
  }
  return out;
}

bool TerrainGenerator::nearLandmark(int x, int z) {
  for (const LandmarkSite& s : landmarksIn(x - 9, z - 9, x + 9, z + 9))
    if (s.type->blocksTrees()) return true;
  return false;
}

std::vector<TerrainGenerator::Lamp> TerrainGenerator::lighthouses(double x, double z, double radius) {
  const Landmark& type = Landmark::lighthouse();
  const auto region = [&](double v) { return floorInt(v / type.spacing()); };
  std::vector<Lamp> out;
  for (int rz = region(z - radius); rz <= region(z + radius); rz++)
    for (int rx = region(x - radius); rx <= region(x + radius); rx++)
      if (const auto& s = siteOf(type, rx, rz)) {
        const double distance = std::hypot(s->x - x, s->z - z);
        if (distance <= radius) out.push_back({{s->x, s->y + 20, s->z}, distance});
      }
  std::sort(out.begin(), out.end(), [](const Lamp& a, const Lamp& b) { return a.distance < b.distance; });
  return out;
}

BlockPos TerrainGenerator::findSpawn() {
  std::optional<BlockPos> best;
  double bestScore = -1e9;
  auto pleasant = [](Biome b) { return b == Biome::Meadow || b == Biome::Camphor || b == Biome::Cherry || b == Biome::Tea; };
  auto wooded = [](Biome b) { return b == Biome::Camphor || b == Biome::Cherry || b == Biome::Cypress; };
  for (int radius = 0; radius < 420; radius += 9) {
    const double steps = std::max(1.0, radius / 5.0);
    for (int a = 0; a < steps; a++) {
      const double angle = a / steps * 6.2832;
      const int x = roundInt(std::cos(angle) * radius), z = roundInt(std::sin(angle) * radius);
      const TerrainSample s = sample(x, z);
      const int h = floorInt(s.height);
      if (h < kSea + 3 || h > kSea + 22 || !pleasant(s.biome)) continue;
      double rough = 0;
      for (int d = 0; d < 4; d++) rough = std::max(rough, std::abs(sample(x + kDirX[d] * 4, z + kDirZ[d] * 4).height - s.height));
      if (rough > 2.5 || caveAt(x, h, z, h) || nearLandmark(x, z)) continue;
      int woods = 0;
      for (int i = 0; i < 6; i++) woods += wooded(sample(x + roundInt(std::cos(i) * 26), z + roundInt(std::sin(i) * 26)).biome);
      const double score = woods * 14 + (s.biome == Biome::Meadow ? 12 : 0) - radius * .22 - rough * 4;
      if (score > bestScore) {
        bestScore = score;
        best = BlockPos{x, h + 1, z};
      }
      if (radius > 200 && best) return *best;
    }
  }
  return best.value_or(BlockPos{0, std::max(kSea + 1, floorInt(sample(0, 0).height) + 1), 0});
}

// ───────────────────────── 產生區塊 ─────────────────────────

ChunkData TerrainGenerator::generate(ChunkPos pos) {
  ChunkData out;
  sampleColumns(pos, out);
  fillColumns(pos, out);
  placeOres(pos, out);
  decorateCaves(pos, out);
  placeCinnabar(pos, out);
  LandmarkCanvas canvas(out, pos);
  for (const LandmarkSite& s : landmarksIn(pos.x * 16 - 11, pos.z * 16 - 11, pos.x * 16 + 26, pos.z * 16 + 26)) s.type->build(s, canvas, seed_);
  plantTrees(pos, out);
  coverSurface(pos, out);
  return out;
}

void TerrainGenerator::sampleColumns(ChunkPos pos, ChunkData& out) {
  for (int z = -kMargin; z < 16 + kMargin; z++)
    for (int x = -kMargin; x < 16 + kMargin; x++) {
      const TerrainSample s = sample(pos.x * 16 + x, pos.z * 16 + z);
      surface_[(z + kMargin) * kPad + x + kMargin] = floorInt(s.height);
      if (x < 0 || z < 0 || x > 15 || z > 15) continue;
      const int i = z * 16 + x;
      columns_[i] = s;
      tints(s, i, out);
      out.biome[i] = s.biome;
    }
  // 洞穴雜訊每 4 格取樣一次，之後再內插
  for (int gy = 0; gy < kLatticeY; gy++)
    for (int gz = 0; gz < kLatticeXZ; gz++)
      for (int gx = 0; gx < kLatticeXZ; gx++) {
        const int i = (gy * kLatticeXZ + gz) * kLatticeXZ + gx, y = gy * 4;
        for (int k = 0; k < 3; k++) lattice_[k][i] = y > 132 ? (k == 2 ? -1.f : 1.f) : static_cast<float>(caveNoise(k, pos.x * 16 + gx * 4, y, pos.z * 16 + gz * 4));
      }
}

void TerrainGenerator::fillColumns(ChunkPos pos, ChunkData& out) {
  using namespace block;
  auto& bl = out.blocks;
  auto interpolate = [](const Lattice& L, int i, double fx, double fy, double fz) {
    constexpr int G = kLatticeXZ;
    auto edge = [&](int at) { return L[at] + (static_cast<double>(L[at + 1]) - L[at]) * fx; };
    const double a = edge(i), b = edge(i + G), c = edge(i + G * G), d = edge(i + G * G + G);
    const double e = a + (b - a) * fz, f = c + (d - c) * fz;
    return e + (f - e) * fy;
  };

  for (int z = 0; z < 16; z++)
    for (int x = 0; x < 16; x++) {
      const TerrainSample& s = columns_[z * 16 + x];
      const int m = (z + kMargin) * kPad + x + kMargin, h = surface_[m], wx = pos.x * 16 + x, wz = pos.z * 16 + z, column = z << 4 | x;
      const int* H = &surface_[m];
      double slope = std::max(std::abs(H[1] - H[-1]), std::abs(H[kPad] - H[-kPad]));
      for (const int n : {H[1], H[-1], H[kPad], H[-kPad]}) slope = std::max(slope, std::abs(n - h) * 1.5);
      const double speck = unit(hash2(wx, wz, seed_ ^ 0x3131));
      const double marbleBelt = basalt_.at(wx / 210.0 + 90, wz / 210.0) + s.gorge * 1.2;
      const double deep = 21 + 6 * patch_.at(wx / 40.0, wz / 40.0);
      const BlockId rock = s.basalt > .4 ? basalt : marbleBelt > .3 ? marble : stone;
      const bool darkBeach = basalt_.at(wx / 130.0, wz / 130.0) > .3;

      // 各生態區的表土、底土與底岩
      BlockId top = grass, fill = soil, sub = air;
      int depth = 3, subDepth = 0;
      switch (s.biome) {
        case Biome::Ocean:
          top = fill = h > kSea - 10 ? sand : speck < .15 ? clay : gravel;
          if (darkBeach && h > kSea - 10) top = fill = blacksand;
          sub = coralstone;
          subDepth = 3;
          break;
        case Biome::River:
          top = fill = patch_.at(wx / 14.0, wz / 14.0) > .15 ? gravel : patch_.at(wx / 21.0 + 5, wz / 21.0) > .3 ? clay : sand;
          break;
        case Biome::Beach:
          top = fill = darkBeach ? blacksand : sand;
          depth = 4;
          sub = coralstone;
          subDepth = 4;
          break;
        case Biome::Basalt:
          if (patch_.at(wx / 13.0, wz / 13.0) > .12 && h > kSea + 3) {
            depth = 1;
            fill = basalt;
          } else {
            top = fill = basalt;
          }
          break;
        case Biome::Gorge:
          if (slope >= 4) top = fill = marble;
          else if (h < kSea + 3 && speck < .4) top = fill = gravel;
          break;
        case Biome::Snow:
          if (slope >= 7) {
            top = fill = rock;
          } else {
            top = snow;
            fill = speck < .5 ? snow : rock;
            depth = 2;
          }
          break;
        case Biome::Alpine:
          if (slope >= 6) top = fill = rock;
          else if (h > 116 + speck * 8) top = snowgrass;
          break;
        case Biome::Cypress:
          if (slope >= 7) top = fill = speck < .5 ? mossrock : rock;
          else if (speck < .035) top = mossrock;
          break;
        default:
          if (slope >= 7) top = fill = rock;
      }
      if (h <= kSea && top == grass) top = soil;

      for (int y = 0; y <= h; y++) {
        BlockId id;
        if (y == 0 || (y < 3 && static_cast<int>(hash3(wx, y, wz, seed_) & 3) < 3 - y)) id = core;
        else if (y == h) id = top;
        else if (y > h - depth) id = fill;
        else if (sub && y > h - depth - subDepth) id = sub;
        else id = y < deep ? slate : rock;
        bl[y << 8 | column] = id;
      }
      for (int y = h + 1; y <= kSea; y++) bl[y << 8 | column] = water;

      // 洞穴雕刻：靠近水面的地方先找出附近最低的地表，避免把海水挖漏
      int lowest = h;
      if (h < kSea + 14)
        for (int dz = -3; dz <= 3; dz++)
          for (int dx = -3; dx <= 3; dx++) lowest = std::min(lowest, H[dz * kPad + dx]);
      const double opening = flavor_.at(wx / 90.0, wz / 90.0), fx = (x & 3) / 4.0, fz = (z & 3) / 4.0;
      for (int y = 4, last = std::min(h, 131); y <= last; y++) {
        const int g = ((y >> 2) * kLatticeXZ + (z >> 2)) * kLatticeXZ + (x >> 2);
        const double fy = (y & 3) / 4.0;
        const double a = interpolate(lattice_[0], g, fx, fy, fz), b = interpolate(lattice_[1], g, fx, fy, fz), c = y < 60 ? interpolate(lattice_[2], g, fx, fy, fz) : -1;
        if (isCave(y, h, lowest, a, b, c, opening)) bl[y << 8 | column] = y < 8 ? lava : air;
      }
    }
}

void TerrainGenerator::placeOres(ChunkPos pos, ChunkData& out) const {
  Random r(hash2(pos.x, pos.z, seed_ ^ 0x0e5));
  for (const Ore& ore : kOres) scatter(ore, r, out);
}

void TerrainGenerator::placeCinnabar(ChunkPos pos, ChunkData& out) const {
  Random r(hash2(pos.x, pos.z, seed_ ^ 0xC1A));
  scatter(kCinnabar, r, out);
}

// 洞穴地面的發光植物與晶簇
void TerrainGenerator::decorateCaves(ChunkPos pos, ChunkData& out) const {
  for (int z = 0; z < 16; z++)
    for (int x = 0; x < 16; x++) {
      const int wx = pos.x * 16 + x, wz = pos.z * 16 + z, top = std::min(surface_[(z + kMargin) * kPad + x + kMargin] - 6, 74);
      const double patch = patch_.at(wx / 26.0 + 70, wz / 26.0);
      for (int y = 8; y < top; y++) {
        BlockId& cell = out.blocks[blockIndex(x, y, z)];
        if (cell != block::air || !isRock(out.blocks[blockIndex(x, y - 1, z)])) continue;
        const double u = unit(hash3(wx, y, wz, seed_ ^ 0x777));
        if (y < 46 && u < .007) cell = block::crystal;
        else if (patch > .2 && u > .93) cell = block::glowcap;
        else if (u > .4 && u < .403) cell = block::mushroom;
      }
    }
}

void TerrainGenerator::plantTrees(ChunkPos pos, ChunkData& out) {
  const BlockTables& t = BlockRegistry::get().tables();
  const int x0 = pos.x * 16, z0 = pos.z * 16;
  auto put = [&](int x, int y, int z, BlockId id, bool leaf) {
    x -= x0;
    z -= z0;
    if (x < 0 || z < 0 || x > 15 || z > 15 || y < 1 || y >= kWorldHeight) return;
    BlockId& cell = out.blocks[blockIndex(x, y, z)];
    const bool fluid = t.fluid[cell] != 0;
    if (leaf) {
      if (cell == block::air || (t.replaceable[cell] && !fluid)) cell = id;
    } else if ((!t.opaque[cell] || t.leaf[cell] || cell == block::grass || cell == block::soil) && !fluid) {
      cell = id;
    }
  };
  for (int dz = -1; dz <= 1; dz++)
    for (int dx = -1; dx <= 1; dx++)
      for (const Tree& tree : treesOf(pos.x + dx, pos.z + dz)) {
        if (tree.x < x0 - 9 || tree.x > x0 + 24 || tree.z < z0 - 9 || tree.z > z0 + 24) continue;
        TreeShape::of(tree.kind).grow(tree.x, tree.y, tree.z, tree.seed, put);
        const int lx = tree.x - x0, lz = tree.z - z0;
        if (lx >= 0 && lz >= 0 && lx < 16 && lz < 16) {
          BlockId& below = out.blocks[blockIndex(lx, tree.y - 1, lz)];
          if (below == block::grass) below = block::soil;
        }
      }
}

// 地表植被
void TerrainGenerator::coverSurface(ChunkPos pos, ChunkData& out) const {
  using namespace block;
  const BlockTables& t = BlockRegistry::get().tables();
  auto& bl = out.blocks;
  for (int z = 0; z < 16; z++)
    for (int x = 0; x < 16; x++) {
      const TerrainSample& s = columns_[z * 16 + x];
      const int m = (z + kMargin) * kPad + x + kMargin, h = surface_[m], wx = pos.x * 16 + x, wz = pos.z * 16 + z;
      if (h >= kWorldHeight - 18) continue;
      const BlockId ground = bl[blockIndex(x, h, z)];
      BlockId& above = bl[blockIndex(x, h + 1, z)];
      const double u = unit(hash2(wx, wz, seed_ ^ 0x77)), v = unit(hash2(wx, wz, seed_ ^ 0x99));
      const double patch = patch_.at(wx / 17.0, wz / 17.0), region = patch_.at(wx / 74.0 + 9, wz / 74.0);
      if (h < kSea) {
        if (above != water || h + 1 >= kSea || !t.opaque[ground]) continue;
        const int depth = kSea - h;
        if (s.biome == Biome::Ocean && region > .12 && depth < 13 && depth > 2 && u < .2 + patch * .25) above = v < .4 ? coralRed : v < .74 ? coralGold : coralBlue;
        else if (patch > -.05 && u < .3 && depth < 17) above = seagrass;
        continue;
      }
      if (above != air || ground != grass) continue;
      BlockId p = air;
      switch (s.biome) {
        case Biome::Meadow:
          p = u < .13 + .22 * std::max(0.0, patch) ? tallgrass : u > .994 ? wildYam : region > .32 && v < .32 ? daylily : patch > .42 && v < .2 ? (h < kSea + 10 ? lily : azalea) : air;
          break;
        case Biome::Camphor: p = u < .15 ? tallgrass : u < .22 ? fern : u > .993 ? wildYam : u > .984 ? mushroom : patch > .45 && v < .16 ? hydrangea : air; break;
        case Biome::Bamboo:
          if (u < .16) {
            const int n = 7 + static_cast<int>(v * 7);
            for (int i = 0; i < n && h + 1 + i < kWorldHeight; i++) bl[blockIndex(x, h + 1 + i, z)] = i > n - 4 ? bambooTop : bamboo;
          } else {
            p = u < .26 ? fern : u > .985 ? mushroom : air;
          }
          break;
        case Biome::Tea: {
          // 茶樹沿著等高線一排一排種
          const int slope = std::max(std::abs(surface_[m + 1] - h), std::abs(surface_[m + kPad] - h));
          const int row = floorMod(wx + roundInt(3 * patch_.at(wx / 30.0, wz / 30.0)), 3), gap = floorMod(wz, 17);
          p = slope == 0 && row == 0 && gap > 1 && s.tea > .8 ? teabush : u < .03 ? tallgrass : u > .985 ? hydrangea : air;
          break;
        }
        case Biome::Cypress: p = u < .22 ? fern : u < .27 ? tallgrass : u > .985 ? mushroom : patch > .35 && v < .18 ? hydrangea : air; break;
        case Biome::Cherry: p = u < .12 ? tallgrass : u < .36 ? petals : patch > .3 && v < .14 ? azalea : air; break;
        case Biome::Silver: p = u < .42 + .3 * patch ? silvergrass : u < .55 ? tallgrass : region > .3 && v < .3 ? daylily : air; break;
        case Biome::Alpine: p = u < .18 ? tallgrass : region > .1 && v < .4 ? daylily : patch > .3 && v < .22 ? azalea : air; break;
        case Biome::Gorge: p = u < .14 ? fern : u < .22 ? tallgrass : patch > .35 && v < .14 ? lily : air; break;
        case Biome::Basalt: p = u < .3 ? tallgrass : v < .12 ? lily : air; break;
        default: p = u < .1 ? tallgrass : air;
      }
      if (p) above = p;
    }
}

}  // namespace fy
