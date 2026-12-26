#include "render/Renderer.h"

#include "render/ShaderSources.h"

namespace fy {

namespace {

void* offsetOf(std::size_t bytes) { return reinterpret_cast<void*>(bytes); }
double wrap1024(double v) { return v - std::floor(v / 1024) * 1024; }

// 風、水、雲與星空共用的可拼接雜訊：RG 為大片起伏、B 為細碎斑點、A 為白雜訊
std::vector<u8> makeNoisePixels(int size) {
  Random random(20260);
  auto layer = [&](int period, int octaves) {
    struct Octave {
      int period;
      std::vector<float> grid;
      double weight;
    };
    std::vector<Octave> list;
    double weight = 1;
    for (int o = 0; o < octaves; o++, weight *= .5) {
      Octave k{period << o, {}, weight};
      k.grid.resize(static_cast<std::size_t>(k.period) * k.period);
      for (float& v : k.grid) v = static_cast<float>(random.next());
      list.push_back(std::move(k));
    }
    std::vector<double> out(static_cast<std::size_t>(size) * size);
    for (int y = 0; y < size; y++)
      for (int x = 0; x < size; x++) {
        double sum = 0;
        for (const Octave& k : list) {
          const double fx = double(x) / size * k.period, fy = double(y) / size * k.period;
          const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy), x1 = (x0 + 1) % k.period, y1 = (y0 + 1) % k.period;
          double u = fx - x0, v = fy - y0;
          u = u * u * (3 - 2 * u);
          v = v * v * (3 - 2 * v);
          sum += k.weight * ((k.grid[y0 * k.period + x0] * (1 - u) + k.grid[y0 * k.period + x1] * u) * (1 - v) + (k.grid[y1 * k.period + x0] * (1 - u) + k.grid[y1 * k.period + x1] * u) * v);
        }
        out[static_cast<std::size_t>(y) * size + x] = sum;
      }
    const auto [low, high] = std::minmax_element(out.begin(), out.end());
    const double a = *low, b = *high;
    for (double& v : out) v = (v - a) / (b - a);
    return out;
  };
  const auto r = layer(8, 5), g = layer(8, 5), b = layer(64, 2);
  std::vector<u8> pixels(r.size() * 4);
  for (std::size_t i = 0; i < r.size(); i++) {
    pixels[i * 4] = static_cast<u8>(r[i] * 255);
    pixels[i * 4 + 1] = static_cast<u8>(g[i] * 255);
    pixels[i * 4 + 2] = static_cast<u8>(b[i] * 255);
    pixels[i * 4 + 3] = static_cast<u8>(random.next() * 255);
  }
  return pixels;
}

GlTexture makeNoiseTexture() {
  constexpr int kSize = 256;
  const std::vector<u8> pixels = makeNoisePixels(kSize);
  GlTexture t = GlTexture::make();
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, t.id());
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  return t;
}

template <class T> void uploadStream(const GlBuffer& buffer, const std::vector<T>& data) {
  glBindBuffer(GL_ARRAY_BUFFER, buffer.id());
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.size() * sizeof(T)), data.data(), GL_STREAM_DRAW);
}

ShaderProgram build(const char* name, const shader::Source& s, const std::vector<std::string>& defines = {}) { return ShaderProgram(name, s.vertex, s.fragment, defines); }

}  // namespace

Renderer::Renderer(ThreadPool& pool)
    : textures_(pool),
      noise_(makeNoiseTexture()),
      solid_(build("地形", shader::chunk)),
      cutout_(build("鏤空地形", shader::chunk, {"CUT"})),
      cutoutSmooth_(build("鏤空地形（反鋸齒）", shader::chunk, {"CUT", "A2C"})),
      blockSolid_(build("單一方塊", shader::chunk, {"ITEM"})),
      blockCutout_(build("單一鏤空方塊", shader::chunk, {"ITEM", "CUT"})),
      crack_(build("裂痕", shader::chunk, {"ITEM", "CRACK"})),
      shadowSolid_(build("陰影", shader::shadow)),
      shadowCutout_(build("鏤空陰影", shader::shadow, {"CUT"})),
      shadowBox_(build("生物陰影", shader::box, {"SHADOW"})),
      water_(build("水", shader::water)),
      sky_(build("天空", shader::sky)),
      box_(build("生物", shader::box)),
      particle_(build("粒子", shader::particle)),
      line_(build("選取框", shader::line)),
      beam_(build("光束", shader::beam)) {
  createGeometry();
}

void Renderer::createGeometry() {
  emptyArray_ = GlVertexArray::make();

  particleArray_ = GlVertexArray::make();
  particleShape_ = GlBuffer::make();
  particleInstances_ = GlBuffer::make();
  glBindVertexArray(particleArray_.id());
  uploadStream(particleShape_, std::vector<float>{-1, 1, 1, 1, -1, -1, 1, -1});
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glBindBuffer(GL_ARRAY_BUFFER, particleInstances_.id());
  for (GLuint i = 0; i < 4; i++) {
    glEnableVertexAttribArray(1 + i);
    glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleInstance), offsetOf(i * 16));
    glVertexAttribDivisor(1 + i, 1);
  }

  lineArray_ = GlVertexArray::make();
  lineVertices_ = GlBuffer::make();
  glBindVertexArray(lineArray_.id());
  glBindBuffer(GL_ARRAY_BUFFER, lineVertices_.id());
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);

  // 光束：沿長度切成十段的方錐
  constexpr int kSegments = 10;
  constexpr float kCorner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  std::vector<float> cone;
  for (int s = 0; s < kSegments; s++)
    for (int k = 0; k < 4; k++) {
      const float *a = kCorner[k], *b = kCorner[(k + 1) & 3], near = float(s) / kSegments, far = float(s + 1) / kSegments;
      cone.insert(cone.end(), {near, a[0], a[1], far, a[0], a[1], far, b[0], b[1], near, a[0], a[1], far, b[0], b[1], near, b[0], b[1]});
    }
  beamVertexCount_ = static_cast<int>(cone.size() / 3);
  beamArray_ = GlVertexArray::make();
  beamShape_ = GlBuffer::make();
  glBindVertexArray(beamArray_.id());
  uploadStream(beamShape_, cone);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glBindVertexArray(0);
}

void Renderer::bindSharedTextures() const {
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, textures_.id());
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, noise_.id());
}

void Renderer::uploadUniforms(const Frame& f, bool shadows) {
  const Environment& e = f.env;
  const Vec3& eye = f.camera.pos;
  FrameUniforms& u = uniforms_;
  u.shadowMatrix = shadow_.matrix();
  u.camera = {float(wrap1024(eye.x)), float(eye.y), float(wrap1024(eye.z)), float(std::fmod(f.time, 3600))};
  u.light = pack(e.light, shadows ? 1 : 0);
  u.lightColor = pack(e.sunColor, e.night);
  u.skyAmbient = pack(e.skyAmbient, .008 + settings.brightness * .05);
  u.groundAmbient = pack(e.groundAmbient, f.flicker);
  u.zenith = pack(e.zenith, e.stars);
  u.horizon = pack(e.horizon, e.cloudThreshold);
  u.glow = pack(e.glow, e.glowStrength);
  u.fog = {float(f.fogEnd), float(e.mist), float(e.mistTop), float(e.haze)};
  u.eye = {float(static_cast<int>(f.eyeFluid)), float(shadow_.radius()), float(f.exposure), float(f.wind)};
  u.sun = pack(e.sun, f.eyeSky);
  // 泡在液體裡時的顏色與能見度
  switch (f.eyeFluid) {
    case Fluid::Lava: u.fluid = pack({1.6, .4, .05}, .9); break;
    case Fluid::Spring: u.fluid = pack(Vec3{.2, .5, .45} * (.1 + .9 * e.day), .055); break;
    default: u.fluid = pack({e.skyAmbient.x * .10, e.skyAmbient.y * .62, e.skyAmbient.z * .72}, .055);
  }
  for (std::size_t i = 0; i < u.dynamicLights.size(); i++) u.dynamicLights[i] = i < f.lights.size() ? pack(f.lights[i].pos - eye, f.lights[i].radius) : Float4{};
  uniformBuffer_.upload(u);
}

void Renderer::uploadInstances(const Frame& f) {
  particleCount_ = 0;
  if (f.particles) {
    const auto& list = f.particles->instances(f.camera.pos);
    particleCount_ = list.size();
    if (particleCount_) uploadStream(particleInstances_, list);
  }
  using Layer = BoxBatch::Layer;
  if (f.boxes) boxes_.upload({&f.boxes->layer(Layer::World), &f.boxes->layer(Layer::ShadowOnly), &f.boxes->layer(Layer::Held)});
}

void Renderer::render(const World& world, const Frame& f, const Window& window) {
  const Size target = window.pixels();
  post_.resize({roundInt(target.width * settings.resolution), roundInt(target.height * settings.resolution)}, settings.samples);
  shadow_.setSize(settings.shadowSize);

  const Vec3& eye = f.camera.pos;
  const double aspect = double(post_.size().width) / post_.size().height;
  uniforms_.viewProjection = Mat4::perspective(f.camera.fov, aspect, .05, std::max(260.0, f.fogEnd * 1.6)) * f.camera.view();
  uniforms_.inverseViewProjection = uniforms_.viewProjection.inverse();
  shadow_.aim(f.env.light, eye, std::min(72.0, f.fogEnd * .8));
  const Vec3& sun = f.env.sunColor;
  const bool shadows = settings.shadows && f.shadows && sun.x + sun.y + sun.z > .04;
  uploadUniforms(f, shadows);
  uploadInstances(f);
  bindSharedTextures();

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  if (shadows) drawShadows(world, f);
  shadow_.bind(2);

  terrain_.cull(world, eye, uniforms_.viewProjection, f.eyeSky > .35);
  post_.beginScene();
  drawOpaque(f);
  drawSky();
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  drawOverlays(f);
  drawTransparent(f);
  glDisable(GL_BLEND);
  glDepthMask(GL_TRUE);
  drawHeld(f);
  post_.present({f.exposure, f.time, f.eyeFluid != Fluid::None, settings.bloom, f.hurt, f.fade, f.blur}, window.framebuffer(), target);
}

void Renderer::drawShadows(const World& world, const Frame& f) {
  terrain_.cullShadows(world, f.camera.pos, shadow_.right(), shadow_.up(), shadow_.radius());
  shadow_.begin();
  shadowSolid_.use();
  terrain_.drawShadowSolid(shadowSolid_);
  glDisable(GL_CULL_FACE);
  shadowCutout_.use();
  terrain_.drawShadowCutout(shadowCutout_);
  if (f.boxes) boxes_.draw(shadowBox_, 0, f.boxes->layer(BoxBatch::Layer::World).size() + f.boxes->layer(BoxBatch::Layer::ShadowOnly).size());
  glEnable(GL_CULL_FACE);
  shadow_.end();
}

void Renderer::drawBlocks(const std::vector<BlockModel>& list) {
  if (list.empty()) return;
  using Stream = TerrainRenderer::Stream;
  for (const bool cut : {false, true}) {
    const ShaderProgram& p = cut ? blockCutout_ : blockSolid_;
    p.use();
    if (cut) glDisable(GL_CULL_FACE);
    else glEnable(GL_CULL_FACE);
    const GLint model = p.uniform("uModel"), light = p.uniform("uL"), cell = p.uniform("uCell");
    for (const BlockModel& b : list) {
      glUniformMatrix4fv(model, 1, GL_FALSE, b.transform.m.data());
      glUniform2f(light, float(b.sky), float(b.light));
      if (b.cell) glUniform4f(cell, float(floorMod(b.cell->x, 1024)), float(b.cell->y), float(floorMod(b.cell->z, 1024)), 1);
      else glUniform4f(cell, 0, 0, 0, 0);
      TerrainRenderer::drawMesh(*terrain_.blockMesh(b.block), cut ? Stream::Cutout : Stream::Solid, cut ? Stream::Detail : Stream::Solid);
    }
  }
}

void Renderer::drawOpaque(const Frame& f) {
  solid_.use();
  terrain_.drawSolid(solid_);
  glDisable(GL_CULL_FACE);  // 葉子與草兩面都要看得到
  const bool smoothEdges = post_.multisampled();
  const ShaderProgram& cut = smoothEdges ? cutoutSmooth_ : cutout_;
  cut.use();
  if (smoothEdges) glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
  terrain_.drawCutout(cut, settings.detailDistance);
  glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
  drawBlocks(f.blocks);
  glEnable(GL_CULL_FACE);
  if (f.boxes) boxes_.draw(box_, 0, f.boxes->layer(BoxBatch::Layer::World).size());
}

void Renderer::drawSky() {
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_FALSE);
  sky_.use();
  glBindVertexArray(emptyArray_.id());
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::drawOverlays(const Frame& f) {
  const Vec3& eye = f.camera.pos;
  if (f.crack) {
    const CrackOverlay& c = *f.crack;
    const Vec3 at = c.pos.center() - eye;
    crack_.use();
    glUniformMatrix4fv(crack_.uniform("uModel"), 1, GL_FALSE, Mat4::trs(at.x, at.y, at.z, 0, 0, 0, 1.002).m.data());
    glUniform2f(crack_.uniform("uL"), float(c.sky), float(c.light));
    glUniform1f(crack_.uniform("uCrack"), float(BlockRegistry::get().texture("crack_" + std::to_string(c.stage))));
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.5f, -2);
    TerrainRenderer::drawMesh(*terrain_.blockMesh(c.block), TerrainRenderer::Stream::Solid, TerrainRenderer::Stream::Cutout);
    glDisable(GL_POLYGON_OFFSET_FILL);
  }
  if (!f.outline.empty()) {
    std::vector<float> v;
    for (const AABB& b : f.outline) {
      const double x[2] = {b.x0 - eye.x, b.x1 - eye.x}, y[2] = {b.y0 - eye.y, b.y1 - eye.y}, z[2] = {b.z0 - eye.z, b.z1 - eye.z};
      auto corner = [&](int i) { v.insert(v.end(), {float(x[i & 1]), float(y[i >> 1 & 1]), float(z[i >> 2 & 1])}); };
      for (int i = 0; i < 8; i++)
        for (const int axis : {1, 2, 4})
          if (!(i & axis)) {
            corner(i);
            corner(i | axis);
          }
    }
    line_.use();
    glUniform4f(line_.uniform("uC"), .012f, .016f, .02f, .62f);
    uploadStream(lineVertices_, v);
    glBindVertexArray(lineArray_.id());
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(v.size() / 3));
  }
}

void Renderer::drawTransparent(const Frame& f) {
  water_.use();
  glDepthMask(GL_TRUE);
  terrain_.drawWater(water_);
  glDepthMask(GL_FALSE);
  if (!f.beams.empty()) {
    beam_.use();
    glBlendFunc(GL_ONE, GL_ONE);
    glBindVertexArray(beamArray_.id());
    for (const LightBeam& b : f.beams) {
      const Vec3 o = b.origin - f.camera.pos;
      glUniform3f(beam_.uniform("uO"), float(o.x), float(o.y), float(o.z));
      glUniform3f(beam_.uniform("uD"), float(b.direction.x), float(b.direction.y), float(b.direction.z));
      glUniform3f(beam_.uniform("uS"), float(b.startWidth), float(b.endWidth), float(b.length));
      glUniform4f(beam_.uniform("uC"), float(b.color.x), float(b.color.y), float(b.color.z), float(b.strength));
      glDrawArrays(GL_TRIANGLES, 0, beamVertexCount_);
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  }
  if (particleCount_) {
    const Vec3 r = f.camera.right(), u = f.camera.up();
    particle_.use();
    glUniform3f(particle_.uniform("uR"), float(r.x), float(r.y), float(r.z));
    glUniform3f(particle_.uniform("uU"), float(u.x), float(u.y), float(u.z));
    glBindVertexArray(particleArray_.id());
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(particleCount_));
  }
}

void Renderer::drawHeld(const Frame& f) {
  const std::size_t held = f.boxes ? f.boxes->layer(BoxBatch::Layer::Held).size() : 0;
  if (f.heldBlocks.empty() && !held) return;
  glDepthRange(0, .1);  // 壓到深度的最前段，手持物就永遠在最前面，不會插進牆裡
  drawBlocks(f.heldBlocks);
  glEnable(GL_CULL_FACE);
  if (held) boxes_.draw(box_, f.boxes->layer(BoxBatch::Layer::World).size() + f.boxes->layer(BoxBatch::Layer::ShadowOnly).size(), held);
  glDepthRange(0, 1);
}

}  // namespace fy
