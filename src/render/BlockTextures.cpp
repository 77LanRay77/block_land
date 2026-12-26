#include "render/BlockTextures.h"

#include <cstdio>
#include <mutex>

#include "render/textures/Brush.h"
#include "world/Block.h"

namespace fy {

namespace {

constexpr int S = Brush::S;
constexpr std::size_t kLayerBytes = static_cast<std::size_t>(S) * S * 4;

const PainterBook& painters() {
  static const PainterBook book = [] {
    PainterBook b;
    addTerrainPainters(b);
    addPlantPainters(b);
    addBuildingPainters(b);
    addSignalPainters(b);
    return b;
  }();
  return book;
}

// 讓透明像素帶有鄰近顏色，縮圖才不會出現黑邊
void bleedColors(const std::vector<u8>& source, u8* out) {
  struct Texel {
    float r, g, b;
    bool known;
  };
  std::vector<Texel> t(S * S);
  double sum[3] = {}, count = 0;
  for (int i = 0; i < S * S; i++) {
    const u8* p = &source[static_cast<std::size_t>(i) * 4];
    t[i] = {float(p[0]), float(p[1]), float(p[2]), p[3] > 100};
    if (!t[i].known) continue;
    for (int k = 0; k < 3; k++) sum[k] += p[k];
    count++;
  }
  std::vector<std::pair<int, Texel>> grown;
  for (int pass = 0; pass < 6; pass++) {
    grown.clear();
    for (int y = 0; y < S; y++)
      for (int x = 0; x < S; x++) {
        const int i = y * S + x;
        if (t[i].known) continue;
        Texel mean{0, 0, 0, true};
        int n = 0;
        for (const int j : {y * S + (x + 1) % S, y * S + (x + S - 1) % S, (y + 1) % S * S + x, (y + S - 1) % S * S + x}) {
          if (!t[j].known) continue;
          mean.r += t[j].r;
          mean.g += t[j].g;
          mean.b += t[j].b;
          n++;
        }
        if (n) grown.push_back({i, {mean.r / n, mean.g / n, mean.b / n, true}});
      }
    for (const auto& [i, texel] : grown) t[i] = texel;
  }
  for (int i = 0; i < S * S; i++) {
    const Texel fallback = count > 0 ? Texel{float(sum[0] / count), float(sum[1] / count), float(sum[2] / count), true} : Texel{0, 0, 0, true};
    const Texel& c = t[i].known ? t[i] : fallback;
    out[i * 4] = static_cast<u8>(c.r);
    out[i * 4 + 1] = static_cast<u8>(c.g);
    out[i * 4 + 2] = static_cast<u8>(c.b);
    out[i * 4 + 3] = source[static_cast<std::size_t>(i) * 4 + 3];
  }
}

// 不透明貼圖用 alpha 記錄染色權重與自發光
void packMask(const std::vector<u8>& source, const Canvas* mask, u8* out) {
  std::copy(source.begin(), source.end(), out);
  const std::vector<u8> m = mask ? mask->pixels() : std::vector<u8>{};
  for (int i = 0; i < S * S; i++) {
    int used = 0;
    if (mask) used = m[i * 4 + 1] ? 127 + m[i * 4 + 1] / 2 : m[i * 4] / 2;
    out[i * 4 + 3] = static_cast<u8>(255 - used);
  }
}

void paint(const std::string& name, u8* out) {
  Brush brush(name);
  const auto it = painters().find(name);
  if (it != painters().end()) {
    it->second(brush);
  } else {
    std::fprintf(stderr, "缺少貼圖：%s\n", name.c_str());
    brush.rect(0, 0, S, S, 0xff00ff);
  }
  if (brush.cutout) bleedColors(brush.canvas().pixels(), out);
  else packMask(brush.canvas().pixels(), brush.maskOrNull(), out);
}

}  // namespace

std::vector<u8> BlockTextures::paintAll(ThreadPool& pool) {
  const auto& names = BlockRegistry::get().textureNames();
  painters();
  std::vector<u8> pixels(kLayerBytes * names.size());
  for (std::size_t i = 0; i < names.size(); i++) pool.submit([&names, &pixels, i] { paint(names[i], pixels.data() + i * kLayerBytes); });
  pool.waitIdle();
  return pixels;
}

BlockTextures::BlockTextures(ThreadPool& pool) : texture_(GlTexture::make()) {
  const std::vector<u8> pixels = paintAll(pool);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D_ARRAY, texture_.id());
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, S, S, static_cast<GLsizei>(BlockRegistry::get().textureNames().size()), 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  constexpr GLenum kMaxAnisotropy = 0x84FE;  // GL_TEXTURE_MAX_ANISOTROPY_EXT，斜看地面時比較清楚
  glTexParameterf(GL_TEXTURE_2D_ARRAY, kMaxAnisotropy, 8);
}

}  // namespace fy
