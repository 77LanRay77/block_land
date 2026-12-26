// 方嶼 — 地形網格：保管每段的 GPU 緩衝，並依視野與距離繪製
#pragma once

#include <unordered_map>

#include "render/GL.h"
#include "world/ChunkStreamer.h"

namespace fy {

class TerrainRenderer : public ChunkRenderSink {
 public:
  enum class Stream { Solid, Cutout, Detail, Water };  // 與 MeshData::quads 的順序一致

  struct Stats {
    int sections = 0, draws = 0, quads = 0;
  };

  TerrainRenderer();
  ~TerrainRenderer() override;

  // ── ChunkRenderSink ──
  void uploadSection(Chunk& chunk, int section, const MeshData& mesh) override;
  void releaseChunk(Chunk& chunk) override;

  // 找出畫面內的區段，由近到遠排序
  void cull(const World& world, const Vec3& eye, const Mat4& viewProjection, bool outdoors);
  // 找出會把影子投進陰影貼圖的區段；right、up 為光源平面的座標軸
  void cullShadows(const World& world, const Vec3& eye, const Vec3& right, const Vec3& up, double radius);

  void drawSolid(const ShaderProgram& p) const { draw(visible_, p, Stream::Solid, Stream::Solid); }
  void drawCutout(const ShaderProgram& p, double detailDistance) const { draw(visible_, p, Stream::Cutout, Stream::Detail, detailDistance); }
  void drawWater(const ShaderProgram& p) const;  // 半透明，由遠到近
  void drawShadowSolid(const ShaderProgram& p) const { draw(casters_, p, Stream::Solid, Stream::Solid); }
  void drawShadowCutout(const ShaderProgram& p) const { draw(casters_, p, Stream::Cutout, Stream::Cutout); }

  // 單一方塊的獨立網格：掉落物、手持方塊與挖掘裂痕
  const GpuMesh* blockMesh(BlockId id);
  // 繪製網格中連續的幾個串流
  static void drawMesh(const GpuMesh& mesh, Stream first, Stream last);

  mutable Stats stats;

 private:
  struct Item {
    const GpuMesh* mesh;
    float x, z;            // 相對相機
    float worldX, worldZ;  // 取 1024 餘數
    float distance;        // 以區塊為單位
  };

  void upload(GpuMesh& mesh, const MeshData& data);
  static void release(GpuMesh& mesh);
  void draw(const std::vector<Item>& items, const ShaderProgram& p, Stream first, Stream last, double detailDistance = 1e9) const;

  GlBuffer indices_;  // 所有網格共用的四邊形索引
  std::vector<Item> visible_, casters_;
  double eyeY_ = 0;

  ChunkMesher mesher_;
  std::unordered_map<BlockId, GpuMesh> blockMeshes_;
};

}  // namespace fy
