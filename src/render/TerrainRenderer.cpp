#include "render/TerrainRenderer.h"

namespace fy {

namespace {

constexpr int kMaxQuads = 40000;
constexpr double kFarFromHome = 4.5;  // 超過這個距離（區塊），照不到天光的地底區段就不畫

float wrapped(int v) { return static_cast<float>(floorMod(v, 1024)); }

}  // namespace

TerrainRenderer::TerrainRenderer() : indices_(GlBuffer::make()) {
  std::vector<u32> ix;
  ix.reserve(kMaxQuads * 6);
  for (u32 i = 0; i < kMaxQuads; i++)
    for (const u32 k : {0u, 1u, 2u, 0u, 2u, 3u}) ix.push_back(i * 4 + k);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, indices_.id());
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(ix.size() * sizeof(u32)), ix.data(), GL_STATIC_DRAW);
}

TerrainRenderer::~TerrainRenderer() {
  for (auto& [id, mesh] : blockMeshes_) release(mesh);
}

void TerrainRenderer::upload(GpuMesh& mesh, const MeshData& data) {
  if (!mesh.vao) {
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribIPointer(0, 3, GL_UNSIGNED_INT, 12, nullptr);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices_.id());
    glBindVertexArray(0);
  }
  glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.vertices.size() * sizeof(u32)), data.vertices.data(), GL_STATIC_DRAW);
  mesh.quads = data.quads;
  mesh.skyLit = data.skyLit;
  int first = 0;
  for (int i = 0; i < 4; i++) {
    mesh.firstQuad[i] = first;
    first += data.quads[i];
  }
}

void TerrainRenderer::release(GpuMesh& mesh) {
  if (!mesh.vao) return;
  glDeleteVertexArrays(1, &mesh.vao);
  glDeleteBuffers(1, &mesh.vbo);
  mesh = {};
}

void TerrainRenderer::uploadSection(Chunk& chunk, int section, const MeshData& data) {
  GpuMesh& mesh = chunk.meshes[static_cast<std::size_t>(section)];
  if (data.vertices.empty()) release(mesh);
  else upload(mesh, data);
}

void TerrainRenderer::releaseChunk(Chunk& chunk) {
  for (GpuMesh& m : chunk.meshes) release(m);
}

void TerrainRenderer::cull(const World& world, const Vec3& eye, const Mat4& vp, bool outdoors) {
  // 視錐的左右上下四個平面；遠近平面交給霧與硬體處理
  double planes[4][4];
  for (int i = 0; i < 4; i++) {
    const int axis = i / 2;
    const double sign = i % 2 ? -1 : 1;
    for (int k = 0; k < 4; k++) planes[i][k] = vp.m[k * 4 + 3] + sign * vp.m[k * 4 + axis];
  }
  constexpr double kMargin = .6;  // 隨風擺動的葉子可能超出一點
  auto inside = [&](double x, double y, double z, double sizeY) {
    for (const auto& p : planes) {
      const double px = p[0] > 0 ? x + 16 + kMargin : x - kMargin, py = p[1] > 0 ? y + sizeY + kMargin : y - kMargin, pz = p[2] > 0 ? z + 16 + kMargin : z - kMargin;
      if (p[0] * px + p[1] * py + p[2] * pz + p[3] < 0) return false;
    }
    return true;
  };

  visible_.clear();
  eyeY_ = eye.y;
  for (const auto& [pos, c] : world.chunks()) {
    if (!c->hasLight()) continue;
    const double x = pos.x * 16 - eye.x, z = pos.z * 16 - eye.z;
    if (!inside(x, -eye.y, z, kWorldHeight)) continue;
    const double distance = std::hypot(x + 8, z + 8) / 16;
    for (int s = 0; s < kSections; s++) {
      const GpuMesh& m = c->meshes[static_cast<std::size_t>(s)];
      if (!m.vao || (outdoors && !m.skyLit && distance > kFarFromHome)) continue;
      if (inside(x, s * 16 - eye.y, z, 16)) visible_.push_back({&m, float(x), float(z), wrapped(pos.x * 16), wrapped(pos.z * 16), float(distance)});
    }
  }
  std::sort(visible_.begin(), visible_.end(), [](const Item& a, const Item& b) { return a.distance < b.distance; });
  stats = {static_cast<int>(visible_.size()), 0, 0};
}

void TerrainRenderer::cullShadows(const World& world, const Vec3& eye, const Vec3& right, const Vec3& up, double radius) {
  constexpr double kSectionRadius = 14;
  casters_.clear();
  eyeY_ = eye.y;
  const double reach = radius * 1.5 + 16;
  for (const auto& [pos, c] : world.chunks()) {
    if (!c->hasLight()) continue;
    const Vec3 base{pos.x * 16 + 8 - eye.x, 0, pos.z * 16 + 8 - eye.z};
    if (std::hypot(base.x, base.z) > reach) continue;
    for (int s = 0; s < kSections; s++) {
      const GpuMesh& m = c->meshes[static_cast<std::size_t>(s)];
      if (!m.vao || !m.skyLit) continue;
      const Vec3 center{base.x, s * 16 + 8 - eye.y, base.z};
      if (std::abs(center.dot(right)) > radius + kSectionRadius || std::abs(center.dot(up)) > radius + kSectionRadius) continue;
      casters_.push_back({&m, float(base.x - 8), float(base.z - 8), wrapped(pos.x * 16), wrapped(pos.z * 16), 0});
    }
  }
}

void TerrainRenderer::drawMesh(const GpuMesh& m, Stream first, Stream last) {
  int count = 0;
  for (int k = static_cast<int>(first); k <= static_cast<int>(last); k++) count += m.quads[static_cast<std::size_t>(k)];
  if (!count) return;
  const std::size_t offset = static_cast<std::size_t>(m.firstQuad[static_cast<std::size_t>(first)]) * 6 * sizeof(u32);
  glBindVertexArray(m.vao);
  glDrawElements(GL_TRIANGLES, count * 6, GL_UNSIGNED_INT, reinterpret_cast<const void*>(offset));
}

void TerrainRenderer::draw(const std::vector<Item>& items, const ShaderProgram& p, Stream first, Stream last, double detailDistance) const {
  const GLint offset = p.uniform("uOff"), world = p.uniform("uWOff");
  for (const Item& i : items) {
    // 遠處省略小草等細節
    const Stream end = last == Stream::Detail && i.distance > detailDistance ? Stream::Cutout : last;
    int count = 0;
    for (int k = static_cast<int>(first); k <= static_cast<int>(end); k++) count += i.mesh->quads[static_cast<std::size_t>(k)];
    if (!count) continue;
    glUniform3f(offset, i.x, static_cast<float>(-eyeY_), i.z);
    glUniform2f(world, i.worldX, i.worldZ);
    drawMesh(*i.mesh, first, end);
    stats.draws++;
    stats.quads += count;
  }
}

void TerrainRenderer::drawWater(const ShaderProgram& p) const {
  const GLint offset = p.uniform("uOff"), world = p.uniform("uWOff");
  for (auto it = visible_.rbegin(); it != visible_.rend(); ++it) {
    const int count = it->mesh->quads[static_cast<std::size_t>(Stream::Water)];
    if (!count) continue;
    glUniform3f(offset, it->x, static_cast<float>(-eyeY_), it->z);
    glUniform2f(world, it->worldX, it->worldZ);
    drawMesh(*it->mesh, Stream::Water, Stream::Water);
    stats.draws++;
    stats.quads += count;
  }
}

const GpuMesh* TerrainRenderer::blockMesh(BlockId id) {
  auto [it, isNew] = blockMeshes_.try_emplace(id);
  if (isNew) {
    std::array<BlockId, 27> blocks{};
    std::array<u8, 27> light;
    light.fill(0xF0);
    blocks[13] = id;
    const u16 green = 13 | 38 << 5 | 7 << 11;  // 手上的草與葉子用固定的綠色
    upload(it->second, mesher_.build({blocks.data(), light.data(), 3}, {1, 1, 0, 1, 1, 1, &green, &green, 0, 0}));
  }
  return &it->second;
}

}  // namespace fy
