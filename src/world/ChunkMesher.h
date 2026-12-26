// 方嶼 — 網格產生器：把方塊體積轉成頂點
//
// 每個頂點 3 個 u32：
//   w0  x:10（1/32 格，+64） z:10 y:12（1/16 格，+32）
//   w1  u:5 v:5 layer:9 normal:3 ao:2 sway:2 glow:2 flags:4
//   w2  sky:8 block:8 tint565:16（水面則為 depth:5 foam:5 kind:2）
#pragma once

#include "world/Lighting.h"

namespace fy {

// 方塊與光照的正方形體積；y 方向上下各多一層底墊
struct MeshVolume {
  const BlockId* blocks;
  const u8* light;
  int width;
};

struct MeshRegion {
  int originX, originZ;  // 體積內的起點
  int y0, y1, sizeX, sizeZ;
  const u16* grassTint;
  const u16* foliageTint;
  int worldX, worldZ;
};

class ChunkMesher {
 public:
  ChunkMesher();
  MeshData build(const MeshVolume& volume, const MeshRegion& region);

 private:
  using Stream = std::vector<u32>;
  struct Corner {
    double x, y, z;
    int u, v, ao, sky, block, sway, water;
  };

  void setVolume(const MeshVolume& v);
  void emit(Stream& s, int layer, int normal, int glow, int flags, int tint, bool flip);
  void emitWater(Stream& s, int normal, int flags);
  void cubeFace(Stream& s, int i, int x, int y, int z, int face, int layer, int sway, int glow, int tint, int rotation);
  void box(Stream& s, int i, int x, int y, int z, const MeshBox& b, int glow, int tint, bool topOnly);
  void crossQuads(Stream& s, int i, int x, int y, int z, int layer, int sway, int glow, int tint, double w, double h, double ox, double oz, double y0);
  void fluid(int i, int x, int y, int z, BlockId id);
  void fence(int i, int x, int y, int z, BlockId id);
  void wire(int i, int x, int y, int z, BlockId id);
  int ownLight(int i) const;
  int fluidHeight(int i, int kind, int dx, int dz) const;
  int fluidDepth(int i, int kind) const;
  void blockMesh(int i, int x, int y, int z, BlockId id, const MeshRegion& r);

  const BlockTables& t_;
  const int tuftLayer_, lavaLayer_;
  std::array<Stream, 4> streams_;
  std::array<Corner, 4> q_{};
  const BlockId* bl_ = nullptr;
  const u8* lt_ = nullptr;
  int width_ = 0, area_ = 0, skyOr_ = 0;
  int dn_[6]{}, dr_[6]{}, du_[6]{};
};

// 背景任務：3×3 區塊方塊 → 中央區塊的光照與各段網格
class ChunkBuilder {
 public:
  struct Result {
    std::vector<u8> light;
    std::array<MeshData, kSections> sections;
  };
  // nine：九個區塊依 z、x 排列，每個 kChunkVolume
  Result build(const std::vector<BlockId>& nine, const std::array<u16, 256>& grass, const std::array<u16, 256>& foliage, ChunkPos pos);

 private:
  ChunkLighter lighter_;
  ChunkMesher mesher_;
  std::vector<BlockId> volume_ = std::vector<BlockId>(ChunkLighter::kArea * ChunkLighter::kLayers);
};

}  // namespace fy
