#include "render/IconAtlas.h"

#include "item/ItemRegistry.h"
#include "render/ShaderSources.h"

namespace fy {

namespace {

constexpr int kSize = IconAtlas::kCell * IconAtlas::kGrid;
constexpr double kExtent = 1;  // 每格畫面的半寬（世界單位）

// 先繞 Y 轉出側面，再往下俯視
Affine viewOf(double lean, double turn) { return Affine{}.then(0, 0, 0, lean).then(0, 0, 0, 0, turn); }

struct Bounds {
  Vec3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
  void add(const Vec3& p) {
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
  }
};

// 讓模型置中並盡量填滿格子，但小東西不會放得太大
Affine fit(const Affine& view, const std::vector<ModelBox>& boxes) {
  Bounds b;
  for (const ModelBox& m : boxes) {
    const Affine a = view.then(m.x, m.y, m.z, m.rx, m.ry, m.rz);
    for (int i = 0; i < 8; i++) b.add(a.apply((i & 1 ? .5 : -.5) * m.w, (i & 2 ? .5 : -.5) * m.h, (i & 4 ? .5 : -.5) * m.d));
  }
  const double reach = std::max({b.high.x - b.low.x, b.high.y - b.low.y, 11.0}) / 2, k = kExtent * .9 / reach;
  Affine r = view.scaled(k);
  r.m[3] = -(b.low.x + b.high.x) / 2 * k;
  r.m[7] = -(b.low.y + b.high.y) / 2 * k;
  r.m[11] = -(b.low.z + b.high.z) / 2 * k;
  return r;
}

FrameUniforms studio() {  // 拍照用的固定燈光
  FrameUniforms u{};
  u.viewProjection = Mat4::ortho(kExtent, kExtent, -8, 8);
  u.light = pack(Vec3{-.42, .8, .62}.normalized(), 0);
  u.lightColor = pack({2.1, 2.0, 1.85}, 0);
  u.skyAmbient = pack({.86, .93, 1.05}, .02);
  u.groundAmbient = pack({.52, .5, .5}, 1);
  u.fog = {1e9f, 0, 0, 0};
  u.eye = {0, 0, .95f, 0};
  u.sun = pack({0, 1, 0}, 1);
  u.horizon = {0, 0, 0, 1};
  return u;
}

}  // namespace

IconAtlas::Uv IconAtlas::cell(int index) {
  const int x = index % kGrid, y = index / kGrid;
  constexpr float inset = .5f / kSize;
  // 貼圖的 V 軸朝上，介面的 Y 軸朝下
  return {float(x) / kGrid + inset, float(y + 1) / kGrid - inset, float(x + 1) / kGrid - inset, float(y) / kGrid + inset};
}

IconAtlas::IconAtlas(Renderer& renderer) : texture_(GlTexture::make()) {
  const ShaderProgram box("圖示", shader::box.vertex, shader::box.fragment, {"LDR"});
  const ShaderProgram solid("方塊圖示", shader::chunk.vertex, shader::chunk.fragment, {"ITEM", "LDR"});
  const ShaderProgram cut("鏤空方塊圖示", shader::chunk.vertex, shader::chunk.fragment, {"ITEM", "CUT", "LDR"});
  const BoxDrawer drawer;
  const FrameUniformBuffer uniforms;
  uniforms.upload(studio());

  glActiveTexture(GL_TEXTURE6);
  glBindTexture(GL_TEXTURE_2D, texture_.id());
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  renderer.bindSharedTextures();

  // 一次畫一列，多重取樣後再搬進圖集，節省顯示記憶體
  const GlFramebuffer multisampled = GlFramebuffer::make(), target = GlFramebuffer::make();
  const GlRenderbuffer color = GlRenderbuffer::make(), depth = GlRenderbuffer::make();
  glBindFramebuffer(GL_FRAMEBUFFER, multisampled.id());
  glBindRenderbuffer(GL_RENDERBUFFER, color.id());
  glRenderbufferStorageMultisample(GL_RENDERBUFFER, 8, GL_RGBA8, kSize, kCell);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color.id());
  glBindRenderbuffer(GL_RENDERBUFFER, depth.id());
  glRenderbufferStorageMultisample(GL_RENDERBUFFER, 8, GL_DEPTH_COMPONENT24, kSize, kCell);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth.id());
  glBindFramebuffer(GL_FRAMEBUFFER, target.id());
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_.id(), 0);

  auto drawModel = [&](const std::vector<ModelBox>& model, const Affine& view, const Shade& shade) {
    BoxBatch batch;
    batch.add(fit(view, model), model, shade);
    const auto& list = batch.layer(BoxBatch::Layer::World);
    drawer.upload({&list});
    glDisable(GL_CULL_FACE);
    drawer.draw(box, 0, list.size());
  };
  auto drawBlock = [&](BlockId id) {
    const BlockProps& props = blockOf(id).props();
    const bool sprite = props.render == RenderType::Cross;  // 花草轉成正面，看起來像剪影
    const Affine view = sprite ? viewOf(0, kPi / 4) : viewOf(.5236, -kPi / 4);
    // 不滿一格的方塊放大一點
    double scale = sprite ? 1.5 : 1.16;
    double lift = 0;
    if (props.render == RenderType::Model && !props.boxes.empty()) {
      float w = 0, h = 0;
      for (const BlockBox& b : props.boxes) {
        w = std::max({w, b.x1 - 8, 8 - b.x0, b.z1 - 8, 8 - b.z0});
        h = std::max(h, b.y1);
      }
      scale *= std::clamp(16. / std::max(w * 2., h * 1.), 1., 1.7);
      lift = (8 - h / 2.) / 16 * scale;
    }
    const Affine at = Affine{}.then(0, lift * (sprite ? 1 : .866), 0);
    Affine model = view;
    model.m[7] = at.m[7];
    const Mat4 m = model.toMat4(scale);
    const GpuMesh& mesh = *renderer.terrain().blockMesh(id);
    using Stream = TerrainRenderer::Stream;
    for (const bool cutout : {false, true}) {
      const ShaderProgram& p = cutout ? cut : solid;
      p.use();
      glUniformMatrix4fv(p.uniform("uModel"), 1, GL_FALSE, m.m.data());
      glUniform2f(p.uniform("uL"), 1, 0);
      if (cutout) glDisable(GL_CULL_FACE);
      else glEnable(GL_CULL_FACE);
      TerrainRenderer::drawMesh(mesh, cutout ? Stream::Cutout : Stream::Solid, cutout ? Stream::Detail : Stream::Solid);
    }
  };

  const auto& items = ItemRegistry::get().all();
  const int symbols = static_cast<int>(Symbol::Count), total = kGrid * kGrid;
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  for (int row = 0; row < kGrid; row++) {
    glBindFramebuffer(GL_FRAMEBUFFER, multisampled.id());
    glClearColor(0, 0, 0, 0);
    glViewport(0, 0, kSize, kCell);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    for (int col = 0; col < kGrid; col++) {
      const int index = row * kGrid + col;
      glViewport(col * kCell, 0, kCell, kCell);
      if (index < static_cast<int>(items.size())) {
        const Item& item = *items[static_cast<std::size_t>(index)];
        if (item.block()) drawBlock(item.block());
        else drawModel(item.model(), viewOf(.35 + item.tilt().x, item.tilt().y).then(0, 0, 0, 0, 0, item.tilt().z), Shade{});
      } else if (index >= total - symbols) {
        drawModel(symbolModel(static_cast<Symbol>(total - 1 - index)), viewOf(.12, -.2), Shade{.sky = .82});  // 正面朝向燈光，稍微調暗才不會過曝
      }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, multisampled.id());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.id());
    glBlitFramebuffer(0, 0, kSize, kCell, 0, row * kCell, kSize, (row + 1) * kCell, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }
  glActiveTexture(GL_TEXTURE6);
  glBindTexture(GL_TEXTURE_2D, texture_.id());
  glGenerateMipmap(GL_TEXTURE_2D);
  glBindVertexArray(0);
}

const std::vector<ModelBox>& IconAtlas::symbolModel(Symbol s) {
  using Boxes = std::vector<ModelBox>;
  // 用點陣圖描述外形，每個字元是一個小方塊
  auto pixels = [](std::initializer_list<const char*> rows, std::initializer_list<std::pair<char, Color>> palette, double depth = 2.4) {
    Boxes out;
    const double h = static_cast<double>(rows.size());
    double y = h / 2 - .5;
    for (const char* row : rows) {
      const double w = static_cast<double>(std::string_view(row).size());
      for (int x = 0; row[x]; x++)
        for (const auto& [key, color] : palette)
          if (row[x] == key) out.push_back({(x - w / 2 + .5) * 1.6, y * 1.6, 0, 1.6, 1.6, depth, color});
      y -= 1;
    }
    return out;
  };
  constexpr Color red = 0xd8452f, light = 0xff8d6c, cream = 0xf3ead6, jade = 0x3fb58a, gold = 0xf0bd4f, wood = 0x8d6140, dark = 0x3a5358;
  static const std::array<Boxes, static_cast<std::size_t>(Symbol::Count)> models = {
      pixels({".rr.rr.", "rlrrrrr", "rlrrrrr", "rrrrrrr", ".rrrrr.", "..rrr..", "...r..."}, {{'r', red}, {'l', light}}),
      pixels({"..www..", ".wwwww.", "wwwwwww", "bbbbbbb", "bgbgbgb", ".bbbbb.", "..bbb.."}, {{'w', cream}, {'b', 0x2f7a9c}, {'g', 0x7cc4dc}}),
      pixels({"..bbb..", ".blbbb.", "blbbbbb", "bbbbbbb", "bbbbbbb", ".bbbbb.", "..bbb.."}, {{'b', 0x4fb0d8}, {'l', 0xd9f3ff}}),
      pixels({"ccccccc", "cjjjjjc", "cjjgjjc", "cjgggjc", "cjjgjjc", ".cjjjc.", "..ccc.."}, {{'c', cream}, {'j', jade}, {'g', gold}}),
      pixels({"..rrr..", ".rgggr.", ".rgggr.", "..www..", "..rrr..", "..www..", ".wwwww."}, {{'r', red}, {'g', gold}, {'w', cream}}),
      pixels({"...r...", "..rrr..", ".rrrrr.", "rrrrrrr", ".wwwww.", ".wwdww.", ".wwdww."}, {{'r', jade}, {'w', cream}, {'d', wood}}),
      pixels({"..www..", ".w...w.", "bbbbbbb", "bgbgbgb", "bbbbbbb", "bgbgbgb", ".bbbbb."}, {{'w', wood}, {'b', 0xc9a75c}, {'g', 0x8a6a34}}),
      pixels({"y..y..y", ".yyyyy.", ".ygggy.", "yygggyy", ".ygggy.", ".yyyyy.", "y..y..y"}, {{'y', gold}, {'g', 0xffe08c}}),
      pixels({"..mmm..", ".mmm...", "mmm....", "mmm....", "mmm...m", ".mmmmm.", "..mmm.."}, {{'m', 0xcfdcf2}}),
      pixels({"..www..", ".wwwww.", "wwwwwww", "wwwwwww", ".b.b.b.", ".......", "b.b.b.."}, {{'w', 0xdde6ea}, {'b', 0x5aa6dd}}),
      pixels({"...jj..", "..jj...", ".jj..jj", "jjjjjj.", "..jj...", ".jj....", "jj....."}, {{'j', 0x86e6ba}}),
      pixels({".......", "......j", ".....jj", "j...jj.", "jj.jj..", ".jjj...", "..j...."}, {{'j', jade}}),
      pixels({"..ccc..", ".c...c.", ".c...c.", "ggggggg", "gggdggg", "gggdggg", "ggggggg"}, {{'c', cream}, {'g', 0x9aa8a6}, {'d', dark}}),
      pixels({"..g.g..", ".ggggg.", "gg...gg", ".g...g.", "gg...gg", ".ggggg.", "..g.g.."}, {{'g', cream}}),
      pixels({"rrrrrrr", "rcrcrcr", "rcccccr", "rrcrcrr", "rcccccr", "rcrcrcr", "rrrrrrr"}, {{'r', red}, {'c', cream}}),
      pixels({"ccccccc", "crcccrc", "ccccccc", "cccrccc", "ccccccc", "crcccrc", "ccccccc"}, {{'c', cream}, {'r', red}}),
      pixels({"..rrr..", "rrrrrrr", ".......", ".rrrrr.", ".rdrdr.", ".rdrdr.", ".rrrrr."}, {{'r', light}, {'d', 0x8a2c1c}}),
  };
  return models[static_cast<std::size_t>(s)];
}

}  // namespace fy
