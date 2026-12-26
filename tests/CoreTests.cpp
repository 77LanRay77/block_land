// 基礎工具：亂數、數學、二進位讀寫、設定檔、執行緒池與音效
#include <atomic>
#include <filesystem>

#include "Test.h"
#include "TestLevel.h"
#include "game/Settings.h"
#include "platform/Files.h"

using namespace fy;
using namespace fy::test;

TEST("亂數可以重現，而且不會超出範圍") {
  Random a(42), b(42), c(43);
  bool differs = false;
  for (int i = 0; i < 1000; i++) {
    const double x = a.next();
    CHECK_EQ(x, b.next());
    CHECK(x >= 0 && x < 1);
    differs |= x != c.next();
  }
  CHECK(differs);
  for (int i = 0; i < 1000; i++) {
    const int n = a.between(3, 6);
    CHECK(n >= 3 && n <= 6);
  }
}

TEST("種子可以是數字，也可以是任何文字") {
  CHECK_EQ(seedFromText("12345"), 12345u);
  CHECK_EQ(seedFromText("福爾摩沙"), seedFromText("福爾摩沙"));
  CHECK(seedFromText("福爾摩沙") != seedFromText("福爾摩莎"));
}

TEST("矩陣乘上自己的反矩陣是單位矩陣") {
  const Mat4 m = Mat4::perspective(1.2, 1.6, .05, 300) * Mat4::trs(3, -5, 8, .3, 1.1, -.4, 1.5);
  const Mat4 i = m * m.inverse();
  for (int k = 0; k < 16; k++) CHECK_NEAR(i.m[static_cast<std::size_t>(k)], k % 5 == 0 ? 1 : 0, 1e-3);
}

TEST("角度會收斂到正負半圈以內") {
  CHECK_NEAR(wrapAngle(3 * kPi + .2), -kPi + .2, 1e-9);
  CHECK_NEAR(wrapAngle(-kTau * 4 + .5), .5, 1e-9);
}

TEST("二進位資料寫出後能原樣讀回") {
  ByteWriter out;
  out.put(static_cast<u8>(200));
  out.put(-3.25);
  out.put(std::string("燈塔"));
  out.put(BlockPos{-7, 60, 900});
  out.put(Vec3{1.5, -2, 3});
  ByteReader in(out.bytes());
  CHECK_EQ(int(in.get<u8>()), 200);
  CHECK_EQ(in.get<double>(), -3.25);
  CHECK_EQ(in.text(), std::string("燈塔"));
  CHECK(in.blockPos() == (BlockPos{-7, 60, 900}));
  CHECK_EQ(in.vec3().z, 3.0);
  CHECK(in.done());
}

TEST("資料被截斷時會丟出例外，而不是讀到垃圾") {
  ByteWriter out;
  out.put(std::string("這是一段文字"));
  std::vector<u8> bytes = out.bytes();
  bytes.pop_back();
  bool thrown = false;
  try {
    ByteReader(bytes).text();
  } catch (const std::exception&) {
    thrown = true;
  }
  CHECK(thrown);
}

TEST("設定檔能存能讀，看不懂的內容會忽略") {
  const auto folder = std::filesystem::temp_directory_path() / "fangyu-tests-settings";
  const auto file = folder / "settings.txt";
  Settings s;
  s.viewDistance = 9;
  s.invertY = s.invertWheel = true;
  s.volumes.music = .25;
  s.save(file);
  Settings loaded;
  loaded.load(file);
  CHECK_EQ(loaded.viewDistance, 9);
  CHECK(loaded.invertY && loaded.invertWheel);
  CHECK_NEAR(loaded.volumes.music, .25, 1e-9);

  const std::string broken = "view_distance=9999\nfov=abc\n沒有等號\n未知的項目=3\nshadows=2\n";
  writeFile(file, {broken.begin(), broken.end()});
  Settings odd;
  odd.load(file);
  CHECK_EQ(odd.viewDistance, 24);           // 超出範圍的夾回上限
  CHECK_NEAR(odd.fov, Settings{}.fov, 1e-9);  // 不是數字的沿用預設值
  CHECK_EQ(odd.shadows, 2);
  CHECK(!odd.invertWheel);  // 舊設定檔沒有的項目也一樣
  std::filesystem::remove_all(folder);
}

TEST("執行緒池會做完所有工作") {
  ThreadPool pool(4);
  std::atomic<int> sum = 0;
  for (int i = 1; i <= 500; i++) pool.submit([&sum, i] { sum += i; });
  pool.waitIdle();
  CHECK_EQ(sum.load(), 500 * 501 / 2);
}

TEST("音樂與音效混音後不會爆音") {
  AudioEngine& audio = silentAudio();
  sharedPool().waitIdle();  // 等所有聲音合成完
  audio.setMusic(MusicMood::Title);
  audio.setAmbience({.rain = 1, .wind = 1, .waves = 1});
  double peak = 0;
  bool finite = true;
  std::vector<float> buffer(2 * 4410);
  for (int i = 0; i < 40; i++) {  // 四秒
    if (i % 4 == 0) audio.play(Sound::Boom);
    audio.render(buffer.data(), 4410);
    for (const float v : buffer) {
      finite &= std::isfinite(v);
      peak = std::max(peak, double(std::abs(v)));
    }
  }
  CHECK(finite);
  CHECK(peak > .02);
  CHECK(peak <= 1);
  audio.setMusic(MusicMood::Silent);
  audio.setAmbience({});
}
