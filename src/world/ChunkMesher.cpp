#include "world/ChunkMesher.h"

#include "world/Signal.h"

namespace fy {

namespace {

constexpr int kWhite = 0xFFFF;
constexpr int kLiquidHeight[9] = {14, 13, 11, 10, 8, 6, 4, 2, 16};
constexpr int kFaceRight[6][3] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
constexpr int kFaceUp[6][3] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
constexpr int kCornerU[4] = {0, 16, 16, 0}, kCornerV[4] = {16, 16, 0, 0};
constexpr int kSignR[4] = {-1, 1, 1, -1}, kSignU[4] = {-1, -1, 1, 1};
constexpr int kWaterKind = static_cast<int>(Fluid::Water), kLavaKind = static_cast<int>(Fluid::Lava), kSpringKind = static_cast<int>(Fluid::Spring);

// 面 f 的第 k 個角在 axis 軸上是 0 或 1
constexpr int corner(int f, int k, int axis) { return (kFaceNormal[f][axis] + kSignR[k] * kFaceRight[f][axis] + kSignU[k] * kFaceUp[f][axis] + 1) / 2; }

MeshBox plainBox(float x0, float y0, float z0, float x1, float y1, float z1, int layer) {
  MeshBox b{x0, y0, z0, x1, y1, z1, {}, 0};
  b.textures.fill(static_cast<u16>(layer));
  return b;
}

}  // namespace

ChunkMesher::ChunkMesher() : t_(BlockRegistry::get().tables()), tuftLayer_(BlockRegistry::get().texture("tuft")), lavaLayer_(BlockRegistry::get().texture("lava")) {}

void ChunkMesher::setVolume(const MeshVolume& v) {
  bl_ = v.blocks;
  lt_ = v.light;
  if (width_ == v.width) return;
  width_ = v.width;
  area_ = width_ * width_;
  auto offset = [this](const int n[3]) { return n[0] + n[2] * width_ + n[1] * area_; };
  for (int f = 0; f < 6; f++) {
    dn_[f] = offset(kFaceNormal[f]);
    dr_[f] = offset(kFaceRight[f]);
    du_[f] = offset(kFaceUp[f]);
  }
}

void ChunkMesher::emit(Stream& s, int layer, int normal, int glow, int flags, int tint, bool flip) {
  for (int j = 0; j < 4; j++) {
    const Corner& c = q_[flip ? (j + 1) & 3 : j];
    s.push_back(static_cast<u32>(roundInt(c.x * 32) + 64) | static_cast<u32>(roundInt(c.z * 32) + 64) << 10 | static_cast<u32>(roundInt(c.y * 16) + 32) << 20);
    s.push_back(static_cast<u32>(c.u) | static_cast<u32>(c.v) << 5 | static_cast<u32>(layer) << 10 | static_cast<u32>(normal) << 19 | static_cast<u32>(c.ao) << 22 | static_cast<u32>(c.sway) << 24 | static_cast<u32>(glow) << 26 | static_cast<u32>(flags) << 28);
    s.push_back(static_cast<u32>(c.sky) | static_cast<u32>(c.block) << 8 | static_cast<u32>(tint) << 16);
    skyOr_ |= c.sky;
  }
}

void ChunkMesher::emitWater(Stream& s, int normal, int flags) {
  for (const Corner& c : q_) {
    s.push_back(static_cast<u32>(roundInt(c.x * 32) + 64) | static_cast<u32>(roundInt(c.z * 32) + 64) << 10 | static_cast<u32>(roundInt(c.y * 16) + 32) << 20);
    s.push_back(static_cast<u32>(c.u) | static_cast<u32>(c.v) << 5 | static_cast<u32>(normal) << 19 | 3u << 22 | static_cast<u32>(c.sway) << 24 | static_cast<u32>(flags) << 28);
    s.push_back(static_cast<u32>(c.sky) | static_cast<u32>(c.block) << 8 | static_cast<u32>(c.water) << 16);
    skyOr_ |= c.sky;
  }
}

// 完整方塊的一個面：每個角取四格平均亮度，並依遮蔽計算環境光遮蔽
void ChunkMesher::cubeFace(Stream& s, int i, int x, int y, int z, int f, int layer, int sway, int glow, int tint, int rotation) {
  const int p = i + dn_[f], R = dr_[f], U = du_[f];
  const int sky0 = lt_[p] >> 4, block0 = lt_[p] & 15;
  for (int k = 0; k < 4; k++) {
    const int side = p + kSignR[k] * R, vert = p + kSignU[k] * U, diag = p + kSignR[k] * R + kSignU[k] * U;
    const BlockId a = bl_[side], b = bl_[vert], c = bl_[diag];
    const int oa = t_.occluder[a], ob = t_.occluder[b], oc = t_.occluder[c];
    int sky = sky0, blk = block0, n = 1;
    auto gather = [&](int cell) {
      sky += lt_[cell] >> 4;
      blk += lt_[cell] & 15;
      n++;
    };
    if (!t_.opaque[a]) gather(side);
    if (!t_.opaque[b]) gather(vert);
    if (!t_.opaque[c] && !(t_.opaque[a] && t_.opaque[b])) gather(diag);
    const int r = (k + rotation) & 3;
    q_[k] = {static_cast<double>(x + corner(f, k, 0)), static_cast<double>(y + corner(f, k, 1)), static_cast<double>(z + corner(f, k, 2)),
             kCornerU[r], kCornerV[r], oa && ob ? 0 : 3 - oa - ob - oc, sky * 17 / n, blk * 17 / n, sway, 0};
  }
  auto weight = [this](int k) { return q_[k].ao * 40 + q_[k].sky + q_[k].block; };
  emit(s, layer, f, glow, t_.fluid[bl_[p]] == kWaterKind ? 1 : 0, tint, weight(0) + weight(2) < weight(1) + weight(3));
}

// 非完整方塊的亮度：自己不透光時取六鄰最大值
int ChunkMesher::ownLight(int i) const {
  if (t_.opacity[bl_[i]] < 15) return lt_[i];
  int sky = 0, blk = 0;
  for (const int d : dn_) {
    const int l = lt_[i + d];
    sky = std::max(sky, l >> 4);
    blk = std::max(blk, l & 15);
  }
  return sky << 4 | blk;
}

void ChunkMesher::box(Stream& s, int i, int x, int y, int z, const MeshBox& b, int glow, int tint, bool topOnly) {
  const int own = ownLight(i);
  for (int f = 0; f < 6; f++) {
    if (topOnly && f != 2) continue;
    const bool flush = f == 0 ? b.x1 == 16 : f == 1 ? b.x0 == 0 : f == 2 ? b.y1 == 16 : f == 3 ? b.y0 == 0 : f == 4 ? b.z1 == 16 : b.z0 == 0;
    int l = own;
    if (flush) {
      const int nb = i + dn_[f];
      if (t_.opaque[bl_[nb]]) continue;
      if (t_.opacity[bl_[nb]] < 15) l = lt_[nb];
    }
    for (int k = 0; k < 4; k++) {
      const double cx = corner(f, k, 0) ? b.x1 : b.x0, cy = corner(f, k, 1) ? b.y1 : b.y0, cz = corner(f, k, 2) ? b.z1 : b.z0;
      const double u = f == 0 ? 16 - cz : f == 1 ? cz : f == 5 ? 16 - cx : cx, v = f == 2 ? cz : f == 3 ? 16 - cz : 16 - cy;
      q_[k] = {x + cx / 16, y + cy / 16, z + cz / 16, static_cast<int>(u), static_cast<int>(v), 3, (l >> 4) * 17, (l & 15) * 17, 0, 0};
    }
    emit(s, b.textures[f], f, glow, t_.fluid[bl_[i]] == kWaterKind ? 1 : 0, tint, false);
  }
}

void ChunkMesher::crossQuads(Stream& s, int i, int x, int y, int z, int layer, int sway, int glow, int tint, double w, double h, double ox, double oz, double y0) {
  const int l = ownLight(i), flags = t_.fluid[bl_[i]] == kWaterKind ? 1 : 0;
  const double r = w * .5, cx = x + .5 + ox, cz = z + .5 + oz;
  for (int q = 0; q < 2; q++) {
    const double az = q ? cz + r : cz - r, bz = q ? cz - r : cz + r;
    for (int k = 0; k < 4; k++) {
      const bool right = k == 1 || k == 2, up = k > 1;
      q_[k] = {right ? cx + r : cx - r, y + y0 + (up ? h : 0), right ? bz : az, kCornerU[k], kCornerV[k], up ? 3 : 2, (l >> 4) * 17, (l & 15) * 17, up ? sway : 0, 0};
    }
    emit(s, layer, 6, glow, flags, tint, false);
  }
}

int ChunkMesher::fluidHeight(int i, int kind, int dx, int dz) const {
  int sum = 0, n = 0;
  for (int j = 0; j < 4; j++) {
    const int c = i + (j & 1 ? dx : 0) + (j & 2 ? dz : 0);
    const BlockId id = bl_[c];
    if (t_.fluid[id] == kind) {
      if (t_.fluid[bl_[c + area_]] == kind) return 16;
      const int level = t_.level[id], h = kLiquidHeight[level], weight = level == 0 ? 8 : 1;
      sum += h * weight;
      n += weight;
    } else if (!t_.solid[id]) {
      n++;
    }
  }
  return n ? std::max(1, roundInt(static_cast<double>(sum) / n)) : 14;
}

int ChunkMesher::fluidDepth(int i, int kind) const {
  int d = 0;
  while (d < 24 && i > 0 && t_.fluid[bl_[i]] == kind) {
    d++;
    i -= area_;
  }
  return d;
}

void ChunkMesher::fluid(int i, int x, int y, int z, BlockId id) {
  const int kind = t_.fluid[id];
  const bool lava = kind == kLavaKind;
  Stream& s = lava ? streams_[0] : streams_[3];
  const int springBit = (kind == kSpringKind ? 1 : 0) << 10;
  // 四個角的水面高度：(x0,z0) (x1,z0) (x1,z1) (x0,z1)
  const int hh[4] = {fluidHeight(i, kind, -1, -width_), fluidHeight(i, kind, 1, -width_), fluidHeight(i, kind, 1, width_), fluidHeight(i, kind, -1, width_)};
  const int above = i + area_;

  if (t_.fluid[bl_[above]] != kind) {
    const int l = t_.opaque[bl_[above]] ? lt_[i] : lt_[above];
    for (int j = 0; j < 4; j++) {
      const int h = 3 - j, dx = h == 1 || h == 2 ? 1 : -1, dz = h > 1 ? width_ : -width_;
      int depth = 0, foam = 0;
      if (!lava)
        for (int q = 0; q < 4; q++) {
          const int c = i + (q & 1 ? dx : 0) + (q & 2 ? dz : 0);
          if (t_.fluid[bl_[c]] == kind) depth += fluidDepth(c, kind);
          else if (t_.solid[bl_[c]]) foam = 31;
        }
      q_[j] = {static_cast<double>(x + (dx > 0)), y + hh[h] / 16.0, static_cast<double>(z + (dz > 0)), kCornerU[j], kCornerV[j], 3, (l >> 4) * 17, lava ? 255 : (l & 15) * 17,
               hh[h] >= 13 ? 3 : 0, std::min(31, roundInt(depth / 4.0 * 1.3)) | foam << 5 | springBit};
    }
    if (lava) emit(s, lavaLayer_, 2, 3, 0, kWhite, false);
    else emitWater(s, 2, 0);
  }
  for (int f = 0; f < 6; f++) {
    if (f == 2) continue;
    const BlockId nb = bl_[i + dn_[f]];
    if (t_.fluid[nb] == kind || t_.opaque[nb]) continue;
    const int l = lt_[i + dn_[f]];
    for (int j = 0; j < 4; j++) {
      const int cx = corner(f, j, 0), cy = corner(f, j, 1), cz = corner(f, j, 2), h = cz ? (cx ? 2 : 3) : (cx ? 1 : 0);
      q_[j] = {static_cast<double>(x + cx), y + (cy ? hh[h] / 16.0 : 0), static_cast<double>(z + cz), kCornerU[j], cy ? 16 - hh[h] : 16, 3, (l >> 4) * 17, lava ? 255 : (l & 15) * 17, 0, 5 | springBit};
    }
    if (lava) emit(s, lavaLayer_, f, 3, 0, kWhite, false);
    else emitWater(s, f, 2);
  }
}

void ChunkMesher::fence(int i, int x, int y, int z, BlockId id) {
  const int layer = t_.textures[id][0];
  box(streams_[0], i, x, y, z, plainBox(6, 0, 6, 10, 16, 10, layer), 0, kWhite, false);
  const int offsets[4] = {1, -1, width_, -width_};
  for (int d = 0; d < 4; d++) {
    if (!t_.connects[bl_[i + offsets[d]]]) continue;
    for (const auto& [y0, y1] : {std::pair{11.f, 13.f}, std::pair{5.f, 7.f}}) {
      const MeshBox rail = d == 0 ? plainBox(10, y0, 7, 16, y1, 9, layer) : d == 1 ? plainBox(0, y0, 7, 6, y1, 9, layer) : d == 2 ? plainBox(7, y0, 10, 9, y1, 16, layer) : plainBox(7, y0, 0, 9, y1, 6, layer);
      box(streams_[0], i, x, y, z, rail, 0, kWhite, false);
    }
  }
}

// 硃砂線：中央一個結，往相連的方向各伸出一條；顏色隨強度由暗轉亮
void ChunkMesher::wire(int i, int x, int y, int z, BlockId id) {
  const int layer = t_.textures[id][0], glow = t_.glow[id];
  const double k = (t_.wire[id] - 1) / 15.0;
  const int tint = roundInt((.3 + k * .7) * 31) | roundInt((.25 + k * .75) * 63) << 5 | roundInt((.25 + k * .5) * 31) << 11;
  const WireShape shape = wireShape(t_, [&](int dx, int dy, int dz) { return bl_[i + dx + dz * width_ + dy * area_]; });
  auto strip = [&](float x0, float y0, float z0, float x1, float y1, float z1) { box(streams_[0], i, x, y, z, plainBox(x0, y0, z0, x1, y1, z1, layer), glow, tint, false); };
  strip(6, 0, 6, 10, 1, 10);
  constexpr float arms[4][4] = {{10, 7, 16, 9}, {0, 7, 6, 9}, {7, 10, 9, 16}, {7, 0, 9, 6}};
  constexpr float walls[4][4] = {{15, 7, 16, 9}, {0, 7, 1, 9}, {7, 15, 9, 16}, {7, 0, 9, 1}};
  for (int d = 0; d < 4; d++) {
    if (shape.sides >> d & 1) strip(arms[d][0], 0, arms[d][1], arms[d][2], 1, arms[d][3]);
    if (shape.climbs >> d & 1) strip(walls[d][0], 1, walls[d][1], walls[d][2], 16, walls[d][3]);
  }
}

void ChunkMesher::blockMesh(int i, int x, int y, int z, BlockId id, const MeshRegion& r) {
  const int column = z << 4 | x, wx = r.worldX + x, wz = r.worldZ + z;
  const int tint = t_.tint[id] == Tint::Grass ? r.grassTint[column] : t_.tint[id] == Tint::Foliage ? r.foliageTint[column] : kWhite;
  switch (t_.render[id]) {
    case RenderType::None: break;
    case RenderType::Cube: {
      u32 h = 0;
      bool hashed = false;
      auto hash = [&] {
        if (!hashed) h = hash3(wx, y, wz, 11);
        hashed = true;
        return h;
      };
      // 天然地表的頂面隨機旋轉，避免看出重複；耕地與沙紋有方向性，不旋轉
      const bool spin = id <= block::cinnabarOre && id != block::farmland && id != block::farmlandWet && id != block::sand && id != block::blacksand;
      for (int f = 0; f < 6; f++) {
        if (t_.opaque[bl_[i + dn_[f]]]) continue;
        const int rotation = (f == 2 || f == 3) && spin ? static_cast<int>(hash() & 3) : 0;
        cubeFace(streams_[0], i, x, y, z, f, t_.textures[id][f], 0, t_.glow[id], f == 3 ? kWhite : tint, rotation);
      }
      if (id == block::grass && bl_[i + area_] == block::air && (hash() >> 4 & 15) < 7)
        crossQuads(streams_[2], i + area_, x, y + 1, z, tuftLayer_, 1, 0, r.grassTint[column], .82, .3 + (h >> 8 & 7) * .045, (static_cast<int>(h >> 12 & 7) - 3.5) * .06, (static_cast<int>(h >> 15 & 7) - 3.5) * .06, 0);
      break;
    }
    case RenderType::Leaves: {
      bool open = false;
      for (int f = 0; f < 6; f++) {
        const BlockId n = bl_[i + dn_[f]];
        if (t_.opaque[n] || t_.leaf[n]) continue;
        open = true;
        cubeFace(streams_[1], i, x, y, z, f, t_.textures[id][f], 2, 0, tint, 0);
      }
      if (open) {
        const u32 h = hash3(wx, y, wz, 23);
        crossQuads(streams_[2], i, x, y, z, t_.fluff[id], 2, 0, tint, 1.62, 1.86, (static_cast<int>(h & 7) - 3.5) * .05, (static_cast<int>(h >> 3 & 7) - 3.5) * .05, -.43 + (static_cast<int>(h >> 6 & 7) - 3.5) * .03);
      }
      break;
    }
    case RenderType::Cross: {
      double ox = 0, oz = 0, scale = 1;
      if (t_.jitter[id]) {
        const u32 h = hash3(wx, 7, wz, 31);
        ox = (static_cast<int>(h & 15) - 7.5) * .022;
        oz = (static_cast<int>(h >> 4 & 15) - 7.5) * .022;
        scale = .86 + (h >> 8 & 15) * .02;
      }
      crossQuads(streams_[1], i, x, y, z, t_.textures[id][0], t_.sway[id], t_.glow[id], tint, .94, scale * t_.tall[id], ox, oz, 0);
      if (t_.fluid[id] == kWaterKind) fluid(i, x, y, z, id);
      break;
    }
    case RenderType::Liquid: fluid(i, x, y, z, id); break;
    case RenderType::Glass:
      for (int f = 0; f < 6; f++) {
        const BlockId n = bl_[i + dn_[f]];
        if (!t_.opaque[n] && n != id) cubeFace(streams_[1], i, x, y, z, f, t_.textures[id][f], 0, t_.glow[id], kWhite, 0);
      }
      break;
    case RenderType::Model: {
      Stream& s = t_.cutout[id] ? streams_[1] : streams_[0];
      for (const MeshBox& b : t_.boxes[id]) box(s, i, x, y, z, b, b.glow ? b.glow : t_.glow[id], kWhite, t_.topOnly[id]);
      if (t_.cross[id] >= 0) {
        const u32 h = hash3(wx, y, wz, 41);
        const double w = t_.crossScale[id];
        crossQuads(streams_[1], i, x, y, z, t_.cross[id], t_.sway[id], 0, kWhite, w, w > 1 ? 1.3 : 1, (static_cast<int>(h & 7) - 3.5) * .03, (static_cast<int>(h >> 3 & 7) - 3.5) * .03, w > 1 ? -.1 : 0);
      }
      break;
    }
    case RenderType::Fence: fence(i, x, y, z, id); break;
    case RenderType::Wire: wire(i, x, y, z, id); break;
  }
}

MeshData ChunkMesher::build(const MeshVolume& volume, const MeshRegion& r) {
  setVolume(volume);
  for (Stream& s : streams_) s.clear();
  skyOr_ = 0;
  for (int y = r.y0; y < r.y1; y++)
    for (int z = 0; z < r.sizeZ; z++)
      for (int x = 0; x < r.sizeX; x++) {
        const int i = x + r.originX + (z + r.originZ) * width_ + (y + 1) * area_;
        if (const BlockId id = bl_[i]) blockMesh(i, x, y, z, id, r);
      }
  MeshData out;
  std::size_t total = 0;
  for (const Stream& s : streams_) total += s.size();
  out.vertices.reserve(total);
  for (int k = 0; k < 4; k++) {
    out.vertices.insert(out.vertices.end(), streams_[k].begin(), streams_[k].end());
    out.quads[k] = static_cast<int>(streams_[k].size() / 12);
  }
  out.skyLit = skyOr_ > 0;
  return out;
}

ChunkBuilder::Result ChunkBuilder::build(const std::vector<BlockId>& nine, const std::array<u16, 256>& grass, const std::array<u16, 256>& foliage, ChunkPos pos) {
  constexpr int W = ChunkLighter::kWidth, A = ChunkLighter::kArea, L = ChunkLighter::kLayers;
  std::fill_n(volume_.begin(), A, block::stone);
  std::fill_n(volume_.begin() + A * (L - 1), A, block::air);
  for (int j = 0; j < 3; j++)
    for (int i = 0; i < 3; i++) {
      const BlockId* src = nine.data() + (j * 3 + i) * kChunkVolume;
      for (int y = 0; y < kWorldHeight; y++)
        for (int z = 0; z < 16; z++) std::copy_n(src + blockIndex(0, y, z), 16, volume_.begin() + (y + 1) * A + (j * 16 + z) * W + i * 16);
    }
  const std::vector<u8>& light = lighter_.compute(volume_);
  Result out;
  out.light.resize(kChunkVolume);
  for (int y = 0; y < kWorldHeight; y++)
    for (int z = 0; z < 16; z++) std::copy_n(light.begin() + (y + 1) * A + (16 + z) * W + 16, 16, out.light.begin() + blockIndex(0, y, z));
  const BlockId* center = nine.data() + 4 * kChunkVolume;
  for (int s = 0; s < kSections; s++) {
    const BlockId* first = center + s * 4096;
    if (std::all_of(first, first + 4096, [](BlockId id) { return id == block::air; })) continue;
    out.sections[s] = mesher_.build({volume_.data(), light.data(), W}, {16, 16, s * 16, s * 16 + 16, 16, 16, grass.data(), foliage.data(), pos.x * 16, pos.z * 16});
  }
  return out;
}

}  // namespace fy
