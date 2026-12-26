// 方嶼 — 渲染器：依序畫出陰影、地形、生物、天空、水、粒子與手持物
#pragma once

#include "platform/Window.h"
#include "render/BlockTextures.h"
#include "render/BoxDrawer.h"
#include "render/Camera.h"
#include "render/Environment.h"
#include "render/FrameUniforms.h"
#include "render/Particles.h"
#include "render/PostProcessor.h"
#include "render/ShadowMap.h"
#include "render/TerrainRenderer.h"

namespace fy {

struct RenderSettings {
  bool shadows = true;
  int shadowSize = 2048;
  int samples = 4;            // 多重取樣反鋸齒，1 為關閉
  bool bloom = true;
  double detailDistance = 5;  // 小草顯示距離（區塊）
  double resolution = 1;      // 解析度倍率
  double brightness = .5;     // 暗處亮度
};

// 掉落在地上、拿在手上或被活塞推著走的方塊
struct BlockModel {
  BlockId block = 0;
  Mat4 transform;  // 相對相機
  double sky = 1, light = 0;
  std::optional<BlockPos> cell = {};  // 屬於世界裡的哪一格；有的話，明暗會和那裡的地形一致
};

struct CrackOverlay {
  BlockPos pos;
  BlockId block = 0;
  int stage = 0;  // 0–7
  double sky = 1, light = 0;
};

struct LightBeam {
  Vec3 origin, direction;
  double startWidth = 1, endWidth = 1, length = 1;
  Vec3 color{1, 1, 1};
  double strength = 1;
};

struct PointLight {
  Vec3 pos;
  double radius = 0;
};

// 一幀需要的所有資訊
struct Frame {
  Camera camera;
  Environment env;
  double time = 0;             // 秒，驅動風、水與雲
  double fogEnd = 150;
  double eyeSky = 1;           // 眼睛所在位置的天光 0–1
  Fluid eyeFluid = Fluid::None;
  double exposure = .82, wind = 1, flicker = 1;
  double hurt = 0, fade = 0, blur = 0;
  bool shadows = true;

  const BoxBatch* boxes = nullptr;
  Particles* particles = nullptr;
  std::vector<BlockModel> blocks, heldBlocks;
  std::optional<CrackOverlay> crack;
  std::vector<AABB> outline;   // 世界座標
  std::vector<LightBeam> beams;
  std::vector<PointLight> lights;
};

class Renderer {
 public:
  explicit Renderer(ThreadPool& pool);

  RenderSettings settings;
  TerrainRenderer& terrain() { return terrain_; }
  const TerrainRenderer::Stats& stats() const { return terrain_.stats; }

  void render(const World& world, const Frame& frame, const Window& window);
  // 供圖示與介面共用
  const BlockTextures& blockTextures() const { return textures_; }
  void bindSharedTextures() const;

 private:
  void uploadUniforms(const Frame& f, bool shadows);
  void uploadInstances(const Frame& f);
  void drawShadows(const World& world, const Frame& f);
  void drawOpaque(const Frame& f);
  void drawSky();
  void drawOverlays(const Frame& f);
  void drawTransparent(const Frame& f);
  void drawHeld(const Frame& f);
  void drawBlocks(const std::vector<BlockModel>& list);
  void createGeometry();

  BlockTextures textures_;
  GlTexture noise_;
  TerrainRenderer terrain_;
  ShadowMap shadow_;
  PostProcessor post_;
  FrameUniforms uniforms_;
  FrameUniformBuffer uniformBuffer_;

  ShaderProgram solid_, cutout_, cutoutSmooth_, blockSolid_, blockCutout_, crack_;
  ShaderProgram shadowSolid_, shadowCutout_, shadowBox_;
  ShaderProgram water_, sky_, box_, particle_, line_, beam_;

  BoxDrawer boxes_;
  GlVertexArray emptyArray_, particleArray_, lineArray_, beamArray_;
  GlBuffer particleShape_, particleInstances_, lineVertices_, beamShape_;
  int beamVertexCount_ = 0;
  std::size_t particleCount_ = 0;
};

}  // namespace fy
