// 方嶼 — 開發工具：在指定種子、位置與時刻拍一張風景照，不開視窗
//
//   snapshot 輸出.png [seed=1] [x=] [y=] [z=] [up=12] [yaw=0] [pitch=-.1] [t=.2] [rd=10] [w=1440] [h=900] [rain=0] [bench=0]
#include <chrono>
#include <cstdio>
#include <map>
#include <string>

#include "render/Canvas.h"
#include "render/Renderer.h"

using namespace fy;

int main(int argc, char** argv) {
  std::map<std::string, std::string> options;
  for (int i = 2; i < argc; i++) {
    const std::string a = argv[i];
    if (const auto eq = a.find('='); eq != std::string::npos) options[a.substr(0, eq)] = a.substr(eq + 1);
  }
  auto number = [&](const char* key, double fallback) { return options.contains(key) ? std::stod(options[key]) : fallback; };
  if (argc < 2) return std::puts("用法：snapshot 輸出.png [seed=1] [x=] [z=] [t=.2] …"), 1;

  using Clock = std::chrono::steady_clock;
  auto since = [](Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); };
  auto start = Clock::now();
  const auto window = Window::openHeadless({int(number("w", 1440)), int(number("h", 900))});
  ThreadPool pool;
  Renderer renderer(pool);
  renderer.settings.samples = int(number("ms", 4));
  std::printf("渲染器 %.0f ms\n", since(start));

  World world(seedFromText(options.contains("seed") ? options["seed"] : "1"));
  TerrainGenerator generator(world.seed());
  const auto spawn = generator.findSpawn();
  Frame f;
  f.camera.pos = {number("x", spawn.x), 0, number("z", spawn.z)};
  f.camera.pos.y = number("y", std::max(double(generator.sample(int(f.camera.pos.x), int(f.camera.pos.z)).height), double(kSeaLevel)) + number("up", 12));
  f.camera.yaw = number("yaw", 0);
  f.camera.pitch = number("pitch", -.1);
  f.camera.fov = number("fov", 72) * kPi / 180;
  const int radius = int(number("rd", 10));

  start = Clock::now();
  ChunkStreamer streamer(world, pool, &renderer.terrain());
  streamer.setCenter(f.camera.pos, radius);
  while (streamer.progress(radius) < 1) {
    streamer.update(1000);
    pool.waitIdle();
  }
  std::printf("載入 %zu 個區塊 %.0f ms\n", world.chunks().size(), since(start));

  f.env = Environment::at(number("t", .2), number("rain", 0));
  f.time = number("time", 12);
  f.fogEnd = radius * 16 - 6;
  const BlockPos eye = BlockPos::of(f.camera.pos);
  f.eyeSky = (world.light(eye) >> 4) / 15.0;
  f.eyeFluid = world.fluidAt(f.camera.pos);
  f.exposure = number("ex", .82);
  renderer.render(world, f, *window);
  glFinish();
  if (const int frames = int(number("bench", 0))) {
    start = Clock::now();
    double cpu = 0;
    for (int i = 0; i < frames; i++) {
      const auto t = Clock::now();
      f.time += 1 / 60.0;
      renderer.render(world, f, *window);
      cpu += since(t);
      glFinish();
    }
    std::printf("每幀 %.2f ms（送出指令 %.2f ms）\n", since(start) / frames, cpu / frames);
  }
  std::printf("區段 %d 繪製 %d 四邊形 %d  GL 錯誤 0x%x\n", renderer.stats().sections, renderer.stats().draws, renderer.stats().quads, glGetError());

  const Size size = window->pixels();
  const std::size_t row = std::size_t(size.width) * 4;
  std::vector<u8> pixels(row * size.height), flipped(pixels.size());
  glBindFramebuffer(GL_FRAMEBUFFER, window->framebuffer());
  glReadPixels(0, 0, size.width, size.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
  for (int y = 0; y < size.height; y++) std::copy_n(pixels.begin() + std::ptrdiff_t(row * (size.height - 1 - y)), row, flipped.begin() + std::ptrdiff_t(row * y));
  for (std::size_t i = 3; i < flipped.size(); i += 4) flipped[i] = 255;
  return savePng(argv[1], size.width, size.height, flipped) ? 0 : 1;
}
