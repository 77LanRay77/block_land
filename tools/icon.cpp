// 方嶼 — 開發工具：蓋一座夜裡的小島，用遊戲自己的渲染器拍成 App 圖示
//
//   fangyu_icon 輸出.png [邊長=1024]
#include <cstdio>
#include <string>

#include "render/Canvas.h"
#include "render/Renderer.h"

using namespace fy;

namespace {

BlockId named(const std::string& key) { return BlockRegistry::get().find(key); }

// 小島的正中央；四周是一整片海
class Islet {
 public:
  Islet(World& world, BlockPos center) : world_(world), center_(center) {}

  BlockPos at(int x, int y, int z) const { return {center_.x + x, center_.y + y, center_.z + z}; }
  void put(int x, int y, int z, const std::string& key) { world_.set(at(x, y, z), named(key), false); }

  void build() {
    ground();
    tower(-1, 1);
    cherry(3, -3);
    put(1, 1, 3, "azalea");
    put(2, 1, 2, "azalea");
    put(-2, 1, 4, "lily");
    put(4, 1, 0, "petals");
    put(3, 1, 1, "petals");
    put(1, 1, -1, "petals");
    put(0, 1, 4, "tallgrass");
    put(4, 1, 2, "tallgrass");
    put(3, 1, 3, "tallgrass");
  }
  BlockPos lamp() const { return at(-1, 11, 1); }

 private:
  void ground() {
    for (int z = -14; z <= 14; z++)
      for (int x = -14; x <= 14; x++) {
        const double r = std::hypot(x, z) + .7 * std::sin(x * 1.7 + z * .9);
        for (int y = -10; y <= -1; y++)
          if (r < 6.2 - y * .8) put(x, y, z, "sand");  // 往外漸深的淺灘
        if (r < 6) put(x, 0, z, r < 5 ? "grass" : "sand");
      }
  }
  void tower(int cx, int cz) {
    auto layer = [&](int y, int radius, const std::string& key) {
      for (int z = -radius; z <= radius; z++)
        for (int x = -radius; x <= radius; x++) put(cx + x, y, cz + z, key);
    };
    layer(1, 1, "stone_bricks");
    for (int y = 2; y <= 9; y++) layer(y, 1, (y - 2) / 2 % 2 ? "white_cloth" : "red_cloth");
    layer(10, 2, "stone_bricks");
    for (int z = -1; z <= 1; z++)
      for (int x = -1; x <= 1; x++) put(cx + x, 11, cz + z, "glass");
    layer(12, 2, "red_tiles");
    layer(13, 1, "red_tiles");
    put(cx, 14, cz, "red_tiles");
    world_.set(at(cx, 11, cz), block::beaconLit, false);
  }
  void cherry(int cx, int cz) {
    for (int y = 1; y <= 4; y++) put(cx, y, cz, "cherry_log");
    for (int y = 4; y <= 7; y++)
      for (int z = -3; z <= 3; z++)
        for (int x = -3; x <= 3; x++) {
          const double r = std::hypot(std::hypot(x, z), (y - 5) * 1.5);
          if (r < 3.1 && world_.get(at(cx + x, y, cz + z)) == block::air) put(cx + x, y, cz + z, "cherry_leaves");
        }
  }

  World& world_;
  BlockPos center_;
};

// 找一片四周都是海的地方
BlockPos openSea(const TerrainGenerator& g) {
  for (int r = 200; r < 6000; r += 60)
    for (int i = 0; i < 24; i++) {
      const double a = i * kTau / 24, x = std::cos(a) * r, z = std::sin(a) * r;
      bool open = true;
      for (int d = 0; d <= 200 && open; d += 25)
        for (int k = 0; k < 12 && open; k++) open = g.sample(x + std::cos(k * kTau / 12) * d, z + std::sin(k * kTau / 12) * d).height < kSeaLevel - 3;
      if (open) return {int(x), kSeaLevel, int(z)};
    }
  return {0, kSeaLevel, 0};
}

std::vector<u8> readPixels(const Window& window) {
  const Size s = window.pixels();
  const std::size_t row = std::size_t(s.width) * 4;
  std::vector<u8> raw(row * s.height), upright(raw.size());
  glBindFramebuffer(GL_FRAMEBUFFER, window.framebuffer());
  glReadPixels(0, 0, s.width, s.height, GL_RGBA, GL_UNSIGNED_BYTE, raw.data());
  for (int y = 0; y < s.height; y++) std::copy_n(raw.begin() + std::ptrdiff_t(row * (s.height - 1 - y)), row, upright.begin() + std::ptrdiff_t(row * y));
  return upright;
}

// 圓角矩形的覆蓋率；邊緣做反鋸齒
double roundedMask(double x, double y, double left, double size, double radius) {
  const double half = size / 2, cx = left + half;
  const double dx = std::max(0.0, std::abs(x - cx) - (half - radius)), dy = std::max(0.0, std::abs(y - cx) - (half - radius));
  // 用 2.6 次方的超橢圓，接近系統圖示的連續曲線
  return saturate(radius - std::pow(std::pow(dx, 2.6) + std::pow(dy, 2.6), 1 / 2.6) + .5);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return std::puts("用法：fangyu_icon 輸出.png [邊長=1024]"), 1;
  const int side = argc > 2 ? std::stoi(argv[2]) : 1024;
  const int content = side * 824 / 1024, scale = 2;  // 系統圖示的標準留白；以兩倍大小繪製再縮小
  const auto window = Window::openHeadless({content * scale, content * scale});
  ThreadPool pool;
  Renderer renderer(pool);
  World world(1);
  const BlockPos sea = openSea(TerrainGenerator(1));
  ChunkStreamer streamer(world, pool, &renderer.terrain());
  constexpr int kRadius = 12;
  streamer.setCenter(sea.center(), kRadius);
  while (streamer.progress(kRadius) < 1) {
    streamer.update(1000);
    pool.waitIdle();
  }
  Islet islet(world, sea);
  islet.build();
  for (int i = 0; i < 4; i++) streamer.update(1000);

  Frame f;
  const Vec3 look = islet.at(1, 6, 1).center();
  const double around = .82, distance = 33;
  f.camera.pos = look + Vec3{std::sin(around) * distance, 7.5, std::cos(around) * distance};
  const Vec3 to = look - f.camera.pos;
  f.camera.yaw = yawToward(to.x, to.z);
  f.camera.pitch = std::atan2(to.y, to.horizontalLength());
  f.camera.fov = 31 * kPi / 180;
  f.env = Environment::at(.7, 0);
  f.env.haze = f.env.mist = 0;  // 圖示要乾淨俐落，不要霧氣
  f.time = 12;
  f.fogEnd = kRadius * 16 - 6;
  f.exposure = 1.8;
  const Vec3 lamp = islet.lamp().center();
  for (const double turn : {.0, kPi}) f.beams.push_back({lamp, forwardOf(f.camera.yaw - 1.2 + turn) + Vec3{0, .05, 0}, .5, 4.5, 60, {1, .72, .4}, .34});
  f.lights = {{lamp, 14}};
  renderer.render(world, f, *window);

  // 縮小、裁成圓角，並加上淡淡的影子
  const std::vector<u8> photo = readPixels(*window);
  const double left = (side - content) / 2.0, radius = content * .2237;
  std::vector<u8> icon(std::size_t(side) * side * 4);
  for (int y = 0; y < side; y++)
    for (int x = 0; x < side; x++) {
      const double mask = roundedMask(x + .5, y + .5, left, content, radius);
      double shadow = 0;
      for (int k = 0; k < 8; k++) shadow += roundedMask(x + .5, y + .5 - side * (.004 + k * .0018), left - k * side * .0022, content + k * side * .0044, radius + k * side * .0022) / 8;
      double rgb[3] = {};
      const int px = (x - int(left)) * scale, py = (y - int(left)) * scale;
      if (mask > 0 && px >= 0 && py >= 0 && px < content * scale && py < content * scale)
        for (int c = 0; c < 3; c++)
          for (int j = 0; j < scale; j++)
            for (int i = 0; i < scale; i++) rgb[c] += photo[(std::size_t(py + j) * content * scale + px + i) * 4 + c] / double(scale * scale);
      const double alpha = mask + (1 - mask) * shadow * .3;
      u8* out = &icon[(std::size_t(y) * side + x) * 4];
      for (int c = 0; c < 3; c++) out[c] = static_cast<u8>(alpha > 0 ? rgb[c] * mask / alpha : 0);
      out[3] = static_cast<u8>(alpha * 255 + .5);
    }
  return savePng(argv[1], side, side, icon) ? 0 : 1;
}
