// 世界：地形、光照、流體、方塊更新與射線
#include <thread>

#include "Test.h"
#include "TestLevel.h"

using namespace fy;
using namespace fy::test;

namespace {

int lightAt(TestLevel& t, int x, int y, int z) { return t.world().light(t.at(x, y, z)) & 15; }

}  // namespace

TEST("地形只由種子與座標決定，和產生的順序無關") {
  TerrainGenerator a(2024), b(2024), other(2025);
  for (int z = -2; z <= 2; z++)
    for (int x = -2; x <= 2; x++) b.generate({x + 40, z - 17});
  const ChunkData first = a.generate({40, -17}), second = b.generate({40, -17});
  CHECK(first.blocks == second.blocks);
  CHECK(first.biome == second.biome);
  CHECK(first.blocks != other.generate({40, -17}).blocks);
}

TEST("地底最深處是挖不穿的岩心，海面以下是水") {
  TerrainGenerator g(5);
  int water = 0;
  for (int cx = -40; cx < 40; cx += 10) {
    const ChunkData c = g.generate({cx, 3});
    for (int i = 0; i < 256; i++) {
      CHECK_EQ(c.blocks[static_cast<std::size_t>(i)], block::core);
      water += c.blocks[static_cast<std::size_t>(kSeaLevel << 8 | i)] == block::water;
      CHECK(c.blocks[static_cast<std::size_t>((kSeaLevel + 1) << 8 | i)] != block::water || c.biome[static_cast<std::size_t>(i)] != Biome::Ocean);
    }
  }
  CHECK(water > 0);
}

TEST("每個種子的出生點都在陸地上，附近也找得到燈塔") {
  for (u32 seed = 1; seed <= 12; seed++) {
    TerrainGenerator g(seed * 7919);
    const BlockPos p = g.findSpawn();
    CHECK(g.sample(p.x, p.z).height > kSeaLevel);
    const auto lamps = g.lighthouses(p.x, p.z, 1100);
    CHECK(!lamps.empty());
    for (std::size_t i = 1; i < lamps.size(); i++) CHECK(lamps[i - 1].distance <= lamps[i].distance);
  }
}

TEST("火把照亮四周，越遠越暗，拿掉就恢復黑暗") {
  TestLevel t;
  t.buildStage();
  for (int z = -5; z <= 5; z++)  // 蓋一間密不透光的小屋
    for (int x = -5; x <= 5; x++)
      for (int y = 0; y <= 4; y++)
        if (std::max(std::abs(x), std::abs(z)) == 5 || y == 4) t.put(x, y, z, "stone");
  CHECK_EQ(t.world().light(t.at(0, 1, 0)), 0);
  t.put(0, 0, 0, "torch");
  const int source = lightAt(t, 0, 0, 0);
  CHECK(source >= 13);
  CHECK_EQ(lightAt(t, 3, 0, 0), source - 3);
  CHECK_EQ(lightAt(t, 2, 1, 2), source - 5);
  CHECK_EQ(lightAt(t, 6, 0, 0), 0);  // 穿不過牆
  t.put(0, 0, 0, "air");
  CHECK_EQ(t.world().light(t.at(0, 1, 0)), 0);
}

TEST("隨意挖放之後，局部更新的光照和整塊重算完全相同") {
  TestLevel t;
  t.buildStage();
  World& w = t.world();
  const BlockPos center = t.at(0, 0, 0);
  const ChunkPos home = ChunkPos::of(center.x, center.z);
  Random r(99);
  const char* kinds[] = {"stone", "air", "torch", "glass", "lantern", "camphor_leaves", "air", "water"};
  for (int i = 0; i < 400; i++) {
    const BlockPos p{home.x * 16 + r.between(-6, 21), center.y + r.between(-5, 9), home.z * 16 + r.between(-6, 21)};
    w.set(p, blockNamed(kinds[r.below(8)]), false);
  }
  std::vector<BlockId> blocks(static_cast<std::size_t>(ChunkLighter::kArea) * ChunkLighter::kLayers);
  for (int y = 0; y < kWorldHeight; y++)
    for (int z = 0; z < 48; z++)
      for (int x = 0; x < 48; x++) blocks[static_cast<std::size_t>((y + 1) * ChunkLighter::kArea + z * 48 + x)] = w.get(home.x * 16 - 16 + x, y, home.z * 16 - 16 + z);
  ChunkLighter lighter;
  const std::vector<u8>& expected = lighter.compute(blocks);
  int wrong = 0;
  for (int y = 0; y < kWorldHeight; y++)
    for (int z = 0; z < 16; z++)
      for (int x = 0; x < 16; x++) {
        const BlockPos p{home.x * 16 + x, y, home.z * 16 + z};
        if (!w.blockAt(p).opaque()) wrong += w.light(p) != expected[static_cast<std::size_t>((y + 1) * ChunkLighter::kArea + (z + 16) * 48 + x + 16)];
      }
  CHECK_EQ(wrong, 0);
}

TEST("水會往四周流，水源拿掉後會流乾") {
  TestLevel t;
  t.buildStage();
  for (int z = -9; z <= 9; z++)
    for (int x = -9; x <= 9; x++)
      if (std::max(std::abs(x), std::abs(z)) == 9) t.put(x, 0, z, "stone");  // 圍起來
  t.player().teleport(t.at(0, 6, 0).center());
  auto wet = [&] {
    int n = 0;
    for (int z = -8; z <= 8; z++)
      for (int x = -8; x <= 8; x++) n += t.world().blockAt(t.at(x, 0, z)).fluid() == Fluid::Water;
    return n;
  };
  t.world().set(t.at(0, 0, 0), block::water);
  t.run(6);
  CHECK(wet() > 40);
  CHECK(t.world().blockAt(t.at(3, 0, 0)).fluidLevel() != 0);
  t.put(0, 0, 0, "stone");
  t.run(12);
  CHECK_EQ(wet(), 0);
}

TEST("失去支撐的沙子會掉下來，火把會脫落") {
  TestLevel t;
  t.buildStage();
  t.put(3, 4, 0, "stone");
  t.put(3, 5, 0, "sand");
  t.put(-3, 0, 0, "stone");
  t.put(-3, 1, 0, "torch");
  t.run(.3);
  CHECK_EQ(t.keyAt(3, 5, 0), std::string("sand"));
  t.put(3, 4, 0, "air");
  t.put(-3, 0, 0, "air");
  t.run(2);
  CHECK_EQ(t.keyAt(3, 0, 0), std::string("sand"));
  CHECK_EQ(t.keyAt(-3, 1, 0), std::string("air"));
}

TEST("樹幹砍斷後，樹葉會慢慢凋落") {
  TestLevel t;
  t.buildStage();
  t.put(0, 0, -4, "camphor_log");
  t.put(0, 1, -4, "camphor_log");
  int leaves = 0;
  for (int x = -1; x <= 1; x++)
    for (int z = -5; z <= -3; z++) {
      t.put(x, 2, z, "camphor_leaves");
      leaves++;
    }
  auto left = [&] {
    int n = 0;
    for (int x = -1; x <= 1; x++)
      for (int z = -5; z <= -3; z++) n += t.keyAt(x, 2, z) == "camphor_leaves";
    return n;
  };
  t.run(3);
  CHECK_EQ(left(), leaves);  // 還連著樹幹時不會掉
  t.level().breakBlock(t.at(0, 1, -4), nullptr, true);
  t.level().breakBlock(t.at(0, 0, -4), nullptr, true);
  t.run(40);
  CHECK_EQ(left(), 0);
}

TEST("射線會停在第一個方塊，並回報正確的面") {
  TestLevel t;
  t.buildStage();
  t.put(0, 1, -4, "stone");
  const Vec3 eye = t.at(0, 1, 0).center();
  const auto hit = t->physics().raycast(eye, {0, 0, -1}, 8);
  CHECK(hit.has_value());
  if (!hit) return;
  CHECK(hit->pos == t.at(0, 1, -4));
  CHECK(hit->adjacent() == t.at(0, 1, -3));
  CHECK_NEAR(hit->distance, 3.5, 1e-6);
  CHECK(!t->physics().raycast(eye, {0, 0, -1}, 3.4));
  CHECK(!t->physics().canSee(eye, t.at(0, 1, -7).center()));
}

TEST("爆炸會炸開石頭，但炸不掉岩心") {
  TestLevel t;
  t.buildStage();
  for (int y = 0; y < 3; y++)
    for (int x = -1; x <= 1; x++) t.put(x, y, -6, "stone");
  t.put(2, 1, -6, "core");
  t->explode(t.at(0, 1, -6).center(), 3.4, 1);
  CHECK_EQ(t.keyAt(0, 1, -6), std::string("air"));
  CHECK_EQ(t.keyAt(2, 1, -6), std::string("core"));
}
