// 訊號與機關：硃砂線、來源、延遲器、門、活塞、發射器與存檔
#include <map>

#include "Test.h"
#include "TestLevel.h"
#include "world/SignalBlocks.h"

using namespace fy;
using namespace fy::test;

namespace {

const BlockTables& tables() { return BlockRegistry::get().tables(); }

// 一刻是 1/20 秒，機關的時間都以刻計算
void ticks(TestLevel& t, int n) { t.run(n / 20.); }
void click(TestLevel& t, int x, int y, int z) {
  const BlockPos p = t.at(x, y, z);
  t.world().blockAt(p).onUse({t.world(), p, t.level()});
}
int wireAt(TestLevel& t, int x, int y, int z) { return tables().wire[t.world().get(t.at(x, y, z))] - 1; }  // 不是硃砂線就是 -1
void wires(TestLevel& t, int x0, int x1, int y, int z) {
  for (int x = x0; x <= x1; x++) t.put(x, y, z, "wire_0");
}
bool lampOn(TestLevel& t, int x, int y, int z) { return t.keyAt(x, y, z) == "signal_lamp_on"; }
Vec3 above(TestLevel& t, int x, int y, int z) { return t.at(x, y, z).center() - Vec3{0, .5, 0}; }

// 完全照定義重算一次：從零開始反覆套用「來源，或隔壁的線減一」，直到不再變化
std::map<std::tuple<int, int, int>, int> recount(TestLevel& t, int radius, int height) {
  const World& w = t.world();
  std::map<std::tuple<int, int, int>, int> now;
  for (int y = 0; y < height; y++)
    for (int z = -radius; z <= radius; z++)
      for (int x = -radius; x <= radius; x++)
        if (wireAt(t, x, y, z) >= 0) now[{x, y, z}] = signal::received(w, t.at(x, y, z), -1, false);
  for (bool changed = true; changed;) {
    changed = false;
    for (auto& [cell, strength] : now) {
      const auto [x, y, z] = cell;
      const BlockPos p = t.at(x, y, z);
      for (const Direction d : kDirections)
        for (const int rise : {-1, 0, 1}) {
          const BlockPos q = neighbor(p, d).up(rise);
          if (!tables().wire[w.get(q)]) continue;
          // 高低差一格時，低的那一條頭上不能有東西蓋住
          if (rise > 0 && tables().opaque[w.get(p.up())]) continue;
          if (rise < 0 && tables().opaque[w.get(q.up())]) continue;
          const auto it = now.find({q.x - t.at(0, 0, 0).x, q.y - t.at(0, 0, 0).y, q.z - t.at(0, 0, 0).z});
          if (it != now.end() && it->second - 1 > strength) {
            strength = it->second - 1;
            changed = true;
          }
        }
    }
  }
  return now;
}

}  // namespace

// ───────────────────────── 線路 ─────────────────────────

TEST("訊號在硃砂線上每走一格弱一級，最遠傳十五格") {
  TestLevel t;
  t.buildStage();
  t.put(-9, 0, 3, "lever_d_0");
  wires(t, -8, 9, 0, 3);
  ticks(t, 2);
  for (int x = -8; x <= 9; x++) CHECK_EQ(wireAt(t, x, 0, 3), 0);
  click(t, -9, 0, 3);
  ticks(t, 1);
  for (int x = -8; x <= 9; x++) {
    const int expected = std::max(0, 15 - (x + 8));
    CHECK_EQ(wireAt(t, x, 0, 3), expected);
  }
  click(t, -9, 0, 3);
  ticks(t, 1);
  for (int x = -8; x <= 9; x++) CHECK_EQ(wireAt(t, x, 0, 3), 0);
}

TEST("線路斷了，後半段就沒有訊號；接回去又通了") {
  TestLevel t;
  t.buildStage();
  t.put(-6, 0, 3, "cinnabar_block");
  wires(t, -5, 5, 0, 3);
  t.put(6, 0, 3, "signal_lamp");
  ticks(t, 2);
  CHECK(lampOn(t, 6, 0, 3));
  t.level().breakBlock(t.at(0, 0, 3), nullptr, true);
  ticks(t, 1);
  CHECK_EQ(wireAt(t, -1, 0, 3), 11);
  CHECK_EQ(wireAt(t, 1, 0, 3), 0);
  ticks(t, 5);  // 燈會晚一點才熄
  CHECK(!lampOn(t, 6, 0, 3));
  CHECK_EQ(t.dropped("cinnabar"), 1);
  t.put(0, 0, 3, "wire_0");
  ticks(t, 1);
  CHECK(lampOn(t, 6, 0, 3));
}

TEST("硃砂線會爬上爬下一格，頭上被蓋住就斷開") {
  TestLevel t;
  t.buildStage();
  t.put(-3, 0, 3, "cinnabar_block");
  t.put(-2, 0, 3, "wire_0");
  t.put(-1, 0, 3, "stone");
  t.put(-1, 1, 3, "wire_0");
  t.put(0, 0, 3, "wire_0");
  ticks(t, 1);
  CHECK_EQ(wireAt(t, -2, 0, 3), 15);
  CHECK_EQ(wireAt(t, -1, 1, 3), 14);
  CHECK_EQ(wireAt(t, 0, 0, 3), 13);
  t.put(-2, 1, 3, "stone");  // 蓋住低的那一條
  ticks(t, 1);
  CHECK_EQ(wireAt(t, -1, 1, 3), 0);
  t.put(-2, 1, 3, "glass");  // 玻璃不會擋住訊號
  ticks(t, 1);
  CHECK_EQ(wireAt(t, -1, 1, 3), 14);
}

TEST("訊號會穿過隔壁的實心方塊，但不會從線路流到另一條線路") {
  TestLevel t;
  t.buildStage();
  // 拉桿 → 石頭 → 燈
  t.put(-5, 0, 3, "stone");
  t.put(-6, 0, 3, "lever_e_0");
  t.put(-4, 0, 3, "signal_lamp");
  t.put(-5, 0, 4, "wire_0");
  // 線路 → 石頭 → 燈與另一條線路
  t.put(1, 0, 3, "lever_d_0");
  wires(t, 2, 3, 0, 3);
  t.put(4, 0, 3, "stone");
  t.put(5, 0, 3, "signal_lamp");
  t.put(4, 0, 4, "wire_0");
  click(t, -6, 0, 3);
  click(t, 1, 0, 3);
  ticks(t, 2);
  CHECK(lampOn(t, -4, 0, 3));
  CHECK_EQ(wireAt(t, -5, 0, 4), 15);
  CHECK(lampOn(t, 5, 0, 3));
  CHECK_EQ(wireAt(t, 4, 0, 4), 0);
  t.put(4, 0, 3, "glass");  // 玻璃不導電
  ticks(t, 6);
  CHECK(!lampOn(t, 5, 0, 3));
}

TEST("沒有指向機關的線，不會啟動旁邊的機關") {
  TestLevel t;
  t.buildStage();
  t.put(-3, 0, 3, "cinnabar_block");
  wires(t, -2, 2, 0, 3);
  t.put(3, 0, 3, "signal_lamp");
  t.put(0, 0, 4, "stone");  // 線從它旁邊經過
  t.put(0, 0, 5, "signal_lamp");
  t.put(0, -1, 3, "signal_lamp");  // 腳下的方塊一定收得到
  ticks(t, 2);
  CHECK(lampOn(t, 3, 0, 3));
  CHECK(!lampOn(t, 0, 0, 5));
  CHECK(lampOn(t, 0, -1, 3));
}

TEST("隨意擺放與拆除之後，每條線的強度都和從頭計算的一樣") {
  TestLevel t;
  t.buildStage();
  t.player().teleport(above(t, 0, 12, 0));
  Random r(20261226);
  constexpr int kRadius = 5, kHeight = 4;
  const std::vector<const char*> pieces = {"wire_0", "wire_0", "wire_0", "wire_0", "wire_0", "stone", "stone", "glass", "air", "air", "cinnabar_block", "lever_d_0", "signal_torch", "signal_lamp", "repeater_e_1_0", "repeater_s_2_0", "plate_stone", "camphor_planks_slab"};
  int powered = 0, checked = 0;
  for (int round = 0; round < 60; round++) {
    for (int k = 0; k < 14; k++) {
      const int x = r.between(-kRadius, kRadius), y = r.below(kHeight), z = r.between(-kRadius, kRadius);
      if (t.keyAt(x, y, z).starts_with("lever_d") && r.chance(.5)) {
        click(t, x, y, z);
        continue;
      }
      const BlockId id = blockNamed(r.pick(pieces));
      if (id && !blockOf(id).canSurvive(t.world(), t.at(x, y, z))) continue;
      t.world().set(t.at(x, y, z), id);
    }
    ticks(t, r.between(1, 3));
    bool same = true;
    for (const auto& [cell, strength] : recount(t, kRadius, kHeight)) {
      const auto [x, y, z] = cell;
      same &= wireAt(t, x, y, z) == strength;
      powered += strength > 0;
      checked++;
    }
    CHECK(same);
  }
  CHECK(checked > 1000);
  CHECK(powered > 300);  // 確定真的有測到通電的線路
}

// ───────────────────────── 來源 ─────────────────────────

TEST("按鈕按下去會自己彈起來，木頭的比石頭的久") {
  TestLevel t;
  t.buildStage();
  t.put(-3, 0, 3, "button_wood_d_0");
  t.put(3, 0, 3, "button_stone_d_0");
  t.put(-2, 0, 3, "wire_0");
  click(t, -3, 0, 3);
  click(t, 3, 0, 3);
  ticks(t, 1);
  CHECK_EQ(wireAt(t, -2, 0, 3), 15);
  ticks(t, 18);
  CHECK_EQ(t.keyAt(3, 0, 3), std::string("button_stone_d_1"));
  ticks(t, 2);
  CHECK_EQ(t.keyAt(3, 0, 3), std::string("button_stone_d_0"));
  CHECK_EQ(t.keyAt(-3, 0, 3), std::string("button_wood_d_1"));
  ticks(t, 11);
  CHECK_EQ(t.keyAt(-3, 0, 3), std::string("button_wood_d_0"));
  CHECK_EQ(wireAt(t, -2, 0, 3), 0);
}

TEST("踩上壓力板就有訊號，離開一秒後停止") {
  TestLevel t;
  t.buildStage();
  t.put(3, 0, 0, "plate_stone");
  t.put(4, 0, 0, "wire_0");
  t.put(3, -1, 1, "signal_lamp");  // 壓力板底下的方塊也會帶電
  ticks(t, 2);
  CHECK_EQ(t.keyAt(3, 0, 0), std::string("plate_stone"));
  t.player().teleport(above(t, 3, 0, 0));
  ticks(t, 3);
  CHECK_EQ(t.keyAt(3, 0, 0), std::string("plate_stone_on"));
  CHECK_EQ(wireAt(t, 4, 0, 0), 15);
  CHECK(lampOn(t, 3, -1, 1));
  ticks(t, 60);  // 站著不動就一直有訊號
  CHECK_EQ(wireAt(t, 4, 0, 0), 15);
  t.player().teleport(above(t, 0, 0, 0));
  ticks(t, 22);
  CHECK_EQ(t.keyAt(3, 0, 0), std::string("plate_stone"));
  CHECK_EQ(wireAt(t, 4, 0, 0), 0);
}

TEST("掉落物壓得動木壓力板，壓不動石壓力板；動物兩種都踩得動") {
  TestLevel t;
  t.buildStage();
  t.put(-4, 0, 4, "plate_wood");
  t.put(4, 0, 4, "plate_stone");
  t->entities().spawn<ItemEntity>(above(t, -4, 1, 4), stackOf("stone"), Vec3{}, 1e9);
  t->entities().spawn<ItemEntity>(above(t, 4, 1, 4), stackOf("stone"), Vec3{}, 1e9);
  ticks(t, 20);
  CHECK_EQ(t.keyAt(-4, 0, 4), std::string("plate_wood_on"));
  CHECK_EQ(t.keyAt(4, 0, 4), std::string("plate_stone"));
  for (const int x : {3, 5})  // 圍起來，鹿才不會走掉
    for (int y = 0; y < 3; y++) t.put(x, y, 4, "glass");
  for (const int z : {3, 5})
    for (int y = 0; y < 3; y++) t.put(4, y, z, "glass");
  t->entities().spawnMob("crab", above(t, 4, 1, 4));
  ticks(t, 20);
  CHECK_EQ(t.keyAt(4, 0, 4), std::string("plate_stone_on"));
}

TEST("硃砂火把一直有訊號，底座帶電時反而熄滅") {
  TestLevel t;
  t.buildStage();
  t.put(-2, 0, 3, "stone");
  t.put(-3, 0, 3, "lever_e_0");
  t.put(-1, 0, 3, "signal_torch_e");
  t.put(0, 0, 3, "wire_0");
  t.put(-1, 1, 3, "stone");  // 火把上方的方塊會帶電
  t.put(-1, 2, 3, "signal_lamp");
  ticks(t, 3);
  CHECK_EQ(wireAt(t, 0, 0, 3), 15);
  CHECK(lampOn(t, -1, 2, 3));
  click(t, -3, 0, 3);
  ticks(t, 4);
  CHECK_EQ(t.keyAt(-1, 0, 3), std::string("signal_torch_off_e"));
  CHECK_EQ(wireAt(t, 0, 0, 3), 0);
  click(t, -3, 0, 3);
  ticks(t, 4);
  CHECK_EQ(t.keyAt(-1, 0, 3), std::string("signal_torch_e"));
  CHECK_EQ(wireAt(t, 0, 0, 3), 15);
}

TEST("偵測器看到變化，就從背後送出短短一下訊號") {
  TestLevel t;
  t.buildStage();
  t.put(0, 0, 4, "observer_e_0");  // 盯著東邊那一格
  t.put(-1, 0, 4, "wire_0");
  ticks(t, 6);
  CHECK_EQ(wireAt(t, -1, 0, 4), 0);
  t.put(1, 0, 4, "stone");
  int pulse = 0;
  for (int i = 0; i < 12; i++) {
    ticks(t, 1);
    pulse += wireAt(t, -1, 0, 4) > 0;
  }
  CHECK_EQ(pulse, 2);
  t.put(0, 0, 5, "stone");  // 旁邊的變化不關它的事
  ticks(t, 6);
  CHECK_EQ(t.keyAt(0, 0, 4), std::string("observer_e_0"));
}

// ───────────────────────── 延遲器 ─────────────────────────

TEST("延遲器把訊號補滿，只往前走，延遲可以調整") {
  TestLevel t;
  t.buildStage();
  t.put(-9, 0, 3, "lever_d_0");
  wires(t, -8, 4, 0, 3);
  t.put(5, 0, 3, "repeater_e_1_0");
  t.put(6, 0, 3, "wire_0");
  t.put(5, 0, 4, "wire_0");  // 旁邊不會漏電
  click(t, 5, 0, 3);
  CHECK_EQ(t.keyAt(5, 0, 3), std::string("repeater_e_2_0"));
  CHECK_EQ(t.observer.hints.back(), std::string("延遲 0.2 秒"));
  click(t, -9, 0, 3);
  ticks(t, 1);
  CHECK_EQ(wireAt(t, 4, 0, 3), 3);
  int delay = 0;
  while (wireAt(t, 6, 0, 3) == 0 && delay < 20) {
    ticks(t, 1);
    delay++;
  }
  CHECK(delay >= 3 && delay <= 5);
  CHECK_EQ(wireAt(t, 6, 0, 3), 15);
  CHECK_EQ(wireAt(t, 5, 0, 4), 0);
  click(t, -9, 0, 3);
  ticks(t, 6);
  CHECK_EQ(wireAt(t, 6, 0, 3), 0);
  // 訊號從前面進來不會有反應
  t.put(7, 0, 3, "cinnabar_block");
  ticks(t, 10);
  CHECK_EQ(t.keyAt(5, 0, 3), std::string("repeater_e_2_0"));
  CHECK_EQ(wireAt(t, 4, 0, 3), 0);
}

TEST("再短的訊號也不會在延遲器裡消失") {
  TestLevel t;
  t.buildStage();
  t.put(0, 0, 4, "observer_e_0");
  t.put(-1, 0, 4, "repeater_w_4_0");
  t.put(-2, 0, 4, "wire_0");
  ticks(t, 4);
  t.put(1, 0, 4, "stone");
  int seen = 0;
  for (int i = 0; i < 40; i++) {
    ticks(t, 1);
    seen += wireAt(t, -2, 0, 4) == 15;
  }
  CHECK(seen >= 7 && seen <= 9);
  CHECK_EQ(wireAt(t, -2, 0, 4), 0);
}

TEST("火把與延遲器接成的時鐘會一直跳動") {
  TestLevel t;
  t.buildStage();
  // 火把 → 延遲器 → 線路繞回火把的底座
  t.put(0, 0, 3, "stone");
  t.put(1, 0, 3, "signal_torch_e");
  t.put(2, 0, 3, "repeater_e_2_0");
  t.put(3, 0, 3, "wire_0");
  t.put(3, 0, 4, "wire_0");
  wires(t, 0, 3, 0, 5);
  t.put(0, 0, 4, "wire_0");
  int flips = 0, last = -1;
  for (int i = 0; i < 200; i++) {
    ticks(t, 1);
    const int lit = t.keyAt(1, 0, 3) == "signal_torch_e";
    flips += last >= 0 && lit != last;
    last = lit;
  }
  CHECK(flips >= 20);
}

// ───────────────────────── 門與燈 ─────────────────────────

TEST("木門可以用手開，也聽訊號；鐵門只聽訊號") {
  TestLevel t;
  t.buildStage();
  t.give("door");
  t.give("iron_door");
  t.player().face(0, -.6);
  t.run(.1, {.use = true, .usePressed = true});
  int z = 0;
  while (z > -6 && !t.keyAt(0, 0, z).starts_with("door_lo")) z--;
  CHECK(z < 0);
  CHECK_EQ(t.keyAt(0, 0, z), std::string("door_lo_0_n"));
  CHECK_EQ(t.keyAt(0, 1, z), std::string("door_hi_0_n"));
  click(t, 0, 1, z);
  CHECK_EQ(t.keyAt(0, 0, z), std::string("door_lo_1_n"));
  CHECK_EQ(t.keyAt(0, 1, z), std::string("door_hi_1_n"));
  click(t, 0, 0, z);
  CHECK_EQ(t.keyAt(0, 1, z), std::string("door_hi_0_n"));

  t.put(5, 0, 3, "iron_door_lo_0_n");
  t.put(5, 1, 3, "iron_door_hi_0_n");
  t.put(6, 0, 3, "lever_d_0");
  t.put(1, 0, z, "lever_d_0");
  ticks(t, 2);
  CHECK(!t.world().blockAt(t.at(5, 0, 3)).usable());
  click(t, 5, 0, 3);
  CHECK_EQ(t.keyAt(5, 0, 3), std::string("iron_door_lo_0_n"));
  click(t, 6, 0, 3);
  click(t, 1, 0, z);
  ticks(t, 1);
  CHECK_EQ(t.keyAt(5, 0, 3), std::string("iron_door_lo_1_n"));
  CHECK_EQ(t.keyAt(5, 1, 3), std::string("iron_door_hi_1_n"));
  CHECK_EQ(t.keyAt(0, 1, z), std::string("door_hi_1_n_p"));
  click(t, 6, 0, 3);
  click(t, 1, 0, z);
  ticks(t, 1);
  CHECK_EQ(t.keyAt(5, 1, 3), std::string("iron_door_hi_0_n"));
  CHECK_EQ(t.keyAt(0, 0, z), std::string("door_lo_0_n"));
}

TEST("敲掉門的任一半，只會掉出一扇門") {
  TestLevel t;
  t.buildStage();
  for (const int half : {0, 1}) {
    t.put(3, 0, 3, "door_lo_0_n");
    t.put(3, 1, 3, "door_hi_0_n");
    ticks(t, 1);
    t.level().breakBlock(t.at(3, half, 3), nullptr, true);
    ticks(t, 2);
    CHECK_EQ(t.keyAt(3, 0, 3), std::string("air"));
    CHECK_EQ(t.keyAt(3, 1, 3), std::string("air"));
    CHECK_EQ(t.dropped("door"), half + 1);
  }
}

TEST("燈一收到訊號就亮，消失後晚一點才熄") {
  TestLevel t;
  t.buildStage();
  t.put(3, 0, 3, "signal_lamp");
  t.put(4, 0, 3, "lever_d_0");
  click(t, 4, 0, 3);
  ticks(t, 1);
  CHECK(lampOn(t, 3, 0, 3));
  CHECK_EQ(t.world().light(t.at(3, 1, 3)) & 15, 14);
  click(t, 4, 0, 3);
  ticks(t, 2);
  CHECK(lampOn(t, 3, 0, 3));
  ticks(t, 4);
  CHECK(!lampOn(t, 3, 0, 3));
}

// ───────────────────────── 活塞 ─────────────────────────

TEST("活塞把整排方塊往前推，黏活塞再拉回來") {
  TestLevel t;
  t.buildStage();
  for (const auto& [item, z] : {std::pair{"piston", 3}, {"sticky_piston", 5}}) {
    t.put(-4, 0, z, std::string(item) + "_e_0");
    t.put(-3, 0, z, "stone");
    t.put(-2, 0, z, "red_bricks");
    t.put(-5, 0, z, "lever_d_0");
    click(t, -5, 0, z);
    ticks(t, 6);
    CHECK_EQ(t.keyAt(-4, 0, z), std::string(item) + "_e_1");
    CHECK_EQ(t.keyAt(-3, 0, z), std::string(item) + "_head_e");
    CHECK_EQ(t.keyAt(-2, 0, z), std::string("stone"));
    CHECK_EQ(t.keyAt(-1, 0, z), std::string("red_bricks"));
    click(t, -5, 0, z);
    ticks(t, 6);
    CHECK_EQ(t.keyAt(-4, 0, z), std::string(item) + "_e_0");
    const bool sticky = z == 5;
    CHECK_EQ(t.keyAt(-3, 0, z), std::string(sticky ? "stone" : "air"));
    CHECK_EQ(t.keyAt(-2, 0, z), std::string(sticky ? "air" : "stone"));
    CHECK_EQ(t.keyAt(-1, 0, z), std::string("red_bricks"));
  }
  CHECK(t.world().slides().empty());
}

TEST("活塞最多推十二個，推不動木箱，會擠掉花草") {
  TestLevel t;
  t.buildStage();
  auto push = [&](int z) {
    t.put(-9, 1, z, "lever_d_0");
    t.put(-9, 0, z, "piston_e_0");
    ticks(t, 1);
    click(t, -9, 1, z);
    ticks(t, 6);
    return t.keyAt(-9, 0, z) == "piston_e_1";
  };
  for (int x = -8; x <= 3; x++) t.put(x, 0, 3, "stone");
  CHECK(push(3));
  CHECK_EQ(t.keyAt(4, 0, 3), std::string("stone"));
  for (int x = -8; x <= 4; x++) t.put(x, 0, 5, "stone");
  CHECK(!push(5));
  CHECK_EQ(t.keyAt(-8, 0, 5), std::string("stone"));
  t.put(-7, 0, 7, "chest_n");
  t.put(-8, 0, 7, "stone");
  CHECK(!push(7));
  t.put(-8, 0, -4, "stone");
  t.put(-7, 0, -4, "torch");
  CHECK(push(-4));
  CHECK_EQ(t.keyAt(-7, 0, -4), std::string("stone"));
  CHECK_EQ(t.dropped("torch"), 1);
}

TEST("敲掉活塞的底座或推出去的那一截，都會整組消失並掉出一個活塞") {
  TestLevel t;
  t.buildStage();
  int expected = 0;
  for (const int part : {0, 1}) {
    t.put(3, 0, 3, "piston_e_0");
    t.put(2, 0, 3, "cinnabar_block");
    ticks(t, 8);
    CHECK_EQ(t.keyAt(4, 0, 3), std::string("piston_head_e"));
    t.level().breakBlock(t.at(3 + part, 0, 3), nullptr, true);
    ticks(t, 3);
    CHECK_EQ(t.keyAt(3, 0, 3), std::string("air"));
    CHECK_EQ(t.keyAt(4, 0, 3), std::string("air"));
    CHECK_EQ(t.dropped("piston"), ++expected);
  }
}

TEST("站在活塞上會被抬起來，擋在前面會被推開") {
  TestLevel t;
  t.buildStage();
  t.put(3, 0, 0, "piston_u_0");
  t.put(3, 0, 1, "lever_d_0");
  ticks(t, 1);
  t.player().teleport(above(t, 3, 1, 0));
  ticks(t, 2);
  click(t, 3, 0, 1);
  double highest = 0, before = t.player().pos().y, step = 0;
  for (int i = 0; i < 16; i++) {
    const double y = t.player().pos().y;
    t.run(1 / 40.);
    step = std::max(step, t.player().pos().y - y);
    highest = std::max(highest, t.player().pos().y - before);
  }
  CHECK_NEAR(highest, 1, .02);
  CHECK_NEAR(t.player().pos().y, t.at(3, 2, 0).y, .01);
  CHECK(step < .5);  // 分成好幾步抬上去，不是一下子跳過去

  t.put(-4, 0, 3, "piston_e_0");
  t.put(-4, 0, 4, "lever_d_0");
  t.player().teleport(above(t, -3, 0, 3));
  ticks(t, 2);
  click(t, -4, 0, 4);
  ticks(t, 6);
  CHECK(t.player().pos().x - t.player().halfWidth() >= t.at(-2, 0, 0).x - 1e-3);
  CHECK(!t->physics().blocked(t.player().box()));
}

TEST("活塞再怎麼互相亂推，方塊也不會變多或變少") {
  // 挖不動的箱子裡塞滿活塞、偵測器與硃砂磚，讓它們自己推來推去；每一刻都清點世界與存檔的內容
  TestLevel t;
  t.buildStage();
  constexpr int R = 4, H = 5;
  for (int y = -1; y <= H; y++)
    for (int z = -R - 1; z <= R + 1; z++)
      for (int x = -R - 1; x <= R + 1; x++) t.put(x, y, z, "core");
  t.player().teleport(above(t, 0, H + 1, 0));

  auto inside = [&](auto&& visit) {
    for (int y = 0; y < H; y++)
      for (int z = -R; z <= R; z++)
        for (int x = -R; x <= R; x++) visit(t.at(x, y, z));
  };
  using Tally = std::map<std::string, int>;
  auto add = [](Tally& n, BlockId id) {
    if (id && id != block::moving && !dynamic_cast<const PistonHeadBlock*>(&blockOf(id))) n[blockOf(id).itemKey()]++;
  };
  auto inWorld = [&] {
    Tally n;
    inside([&](BlockPos p) { add(n, t.world().get(p)); });
    for (const Slide& s : t.world().slides())
      if (s.shoves) add(n, s.placed);
    return n;
  };
  auto inSave = [&] {
    Tally n;
    inside([&](BlockPos p) { add(n, t.world().edits()[ChunkPos::of(p.x, p.z)][blockIndex(p.x, p.y, p.z)]); });
    return n;
  };

  Random r(77);
  int moves = 0;
  for (int round = 0; round < 14; round++) {
    inside([&](BlockPos p) {
      const std::string face = "_" + std::string(1, "ewudsn"[r.below(6)]) + "_0";
      t.world().set(p, blockNamed(r.pick(std::vector<std::string>{"air", "air", "air", "air", "stone", "stone", "stone", "piston" + face, "piston" + face, "sticky_piston" + face, "sticky_piston" + face, "observer" + face, "observer" + face, "cinnabar_block", "signal_lamp", "note_0_0"})));
    });
    const Tally before = inWorld();
    bool same = true;
    for (int i = 0; i < 100 && same; i++) {
      ticks(t, 1);
      // 隨手對調兩個沒在動的方塊，讓偵測器一直有東西看
      const BlockPos a = t.at(r.between(-R, R), r.below(H), r.between(-R, R)), b = t.at(r.between(-R, R), r.below(H), r.between(-R, R));
      const BlockId was = t.world().get(a), other = t.world().get(b);
      if (blockOf(was).push() != Push::Never && blockOf(other).push() != Push::Never && !t.world().slideAt(a) && !t.world().slideAt(b)) t.world().set(a, other), t.world().set(b, was);
      moves += static_cast<int>(t.world().slides().size());
      same = inWorld() == before && inSave() == before;
    }
    CHECK(same);
    // 拿掉所有訊號之後，活塞全部收回來，不留下半途的方塊或孤單的推桿
    for (int i = 0; i < 3; i++) {
      inside([&](BlockPos p) {
        if (const Block& b = t.world().blockAt(p); b.sendsSignal()) t.world().set(p, block::air);
      });
      ticks(t, 12);
    }
    CHECK(t.world().slides().empty());
    int leftover = 0;
    inside([&](BlockPos p) {
      const Block& b = t.world().blockAt(p);
      const auto* piston = dynamic_cast<const PistonBlock*>(&b);
      leftover += b.id() == block::moving || dynamic_cast<const PistonHeadBlock*>(&b) || (piston && piston->extended());
    });
    CHECK_EQ(leftover, 0);
  }
  CHECK(moves > 2000);  // 確定真的推來推去了
}

// ───────────────────────── 發射器與其他 ─────────────────────────

TEST("發射器每收到一次訊號射出一樣東西") {
  TestLevel t;
  t.buildStage();
  t.put(-5, 0, 3, "dispenser_e_0");
  t.put(-6, 0, 3, "lever_d_0");
  t->dispenserAt(t.at(-5, 0, 3)).items().add(stackOf("arrow", 5));
  click(t, -6, 0, 3);
  ticks(t, 40);
  int arrows = 0;
  t->entities().each<Arrow>([&](Arrow& a) { arrows += a.pos().x > t.at(-4, 0, 0).x; });
  CHECK_EQ(arrows, 1);  // 訊號一直在，也只射一次
  CHECK_EQ(t->dispenserAt(t.at(-5, 0, 3)).items().count(ItemRegistry::get()["arrow"]), 4);
  click(t, -6, 0, 3);
  ticks(t, 2);
  click(t, -6, 0, 3);
  ticks(t, 8);
  CHECK_EQ(t->dispenserAt(t.at(-5, 0, 3)).items().count(ItemRegistry::get()["arrow"]), 3);
}

TEST("發射器的箭會傷到擋在前面的人和動物") {
  TestLevel t;
  t.buildStage();
  t.put(-5, 1, 0, "dispenser_e_0");
  t.put(-5, 2, 0, "button_stone_d_0");
  t->dispenserAt(t.at(-5, 1, 0)).items().add(stackOf("arrow", 5));
  const double health = t.player().health();
  click(t, -5, 2, 0);
  ticks(t, 20);
  CHECK(t.player().health() < health);
}

TEST("發射器會倒水、收水，也會把東西放進木箱和陶窯") {
  TestLevel t;
  t.buildStage();
  auto fire = [&](int x) {
    click(t, x, 1, 4);
    ticks(t, 30);
  };
  for (const int x : {-6, -2, 2, 6}) {
    t.put(x, 0, 4, "dispenser_s_0");
    t.put(x, 1, 4, "button_stone_d_0");
  }
  auto items = [&](int x) -> Inventory& { return t->dispenserAt(t.at(x, 0, 4)).items(); };
  items(-6).add(stackOf("tube_water"));
  fire(-6);
  CHECK_EQ(t.keyAt(-6, 0, 5), std::string("water"));
  CHECK(items(-6).empty());
  items(-6).add(stackOf("tube"));
  fire(-6);
  CHECK_EQ(t.dropped("tube_water"), 1);

  t.put(-2, 0, 5, "chest_n");
  t->world().addEntity(t.at(-2, 0, 5), std::make_unique<ChestEntity>());
  items(-2).add(stackOf("jade", 3));
  fire(-2);
  fire(-2);
  CHECK_EQ(t->chestAt(t.at(-2, 0, 5)).items().count(ItemRegistry::get()["jade"]), 2);
  CHECK_EQ(items(-2).count(ItemRegistry::get()["jade"]), 1);

  t.put(2, 0, 5, "kiln_n");
  items(2).add(stackOf("raw_copper"));
  items(2).add(stackOf("coal"));
  fire(2);
  fire(2);
  CHECK(items(2).empty());
  CHECK(t->kilnAt(t.at(2, 0, 5)).burning());

  t.put(6, 0, 5, "stone");  // 前面堵住就送不出去
  items(6).add(stackOf("jade"));
  fire(6);
  CHECK_EQ(items(6).count(ItemRegistry::get()["jade"]), 1);
  t.level().breakBlock(t.at(6, 0, 4), stackOf("iron_pick").item->tool(), true);
  ticks(t, 2);
  CHECK_EQ(t.dropped("jade"), 1);
  CHECK_EQ(t.dropped("dispenser"), 1);
}

TEST("音磚換音高，爆竹筒收到訊號就點燃") {
  TestLevel t;
  t.buildStage();
  t.put(3, 0, 3, "note_0_0");
  click(t, 3, 0, 3);
  CHECK_EQ(t.keyAt(3, 0, 3), std::string("note_1_0"));
  t.put(4, 0, 3, "lever_d_0");
  click(t, 4, 0, 3);
  ticks(t, 1);
  CHECK_EQ(t.keyAt(3, 0, 3), std::string("note_1_1"));
  for (int i = 0; i < 14; i++) click(t, 3, 0, 3);
  CHECK_EQ(t.keyAt(3, 0, 3), std::string("note_0_1"));

  t.put(-4, 0, 3, "cracker");
  ticks(t, 2);
  CHECK_EQ(t.keyAt(-4, 0, 3), std::string("cracker"));
  t.put(-5, 0, 3, "cinnabar_block");
  ticks(t, 2);
  CHECK_EQ(t.keyAt(-4, 0, 3), std::string("air"));
  int primed = 0;
  t->entities().each<PrimedCracker>([&](PrimedCracker&) { primed++; });
  CHECK_EQ(primed, 1);
}

// ───────────────────────── 從放下到存檔 ─────────────────────────

TEST("機關照著玩家的視線擺放，硃砂撒在地上就成線") {
  TestLevel t;
  t.buildStage();
  auto place = [&](const char* item, double yaw, double pitch) {
    t.buildStage();
    t.player().inventory().clear();
    t.give(item, 3);
    t.player().face(yaw, pitch);
    t.run(.1, {.use = true, .usePressed = true});
    for (int z = -5; z <= 5; z++)
      for (int x = -5; x <= 5; x++)
        if (t.keyAt(x, 0, z) != "air") return t.keyAt(x, 0, z);
    return std::string("沒有放下");
  };
  CHECK_EQ(place("cinnabar", 0, -.6), std::string("wire_0"));
  CHECK_EQ(place("repeater", 0, -.6), std::string("repeater_n_1_0"));
  CHECK_EQ(place("piston", 0, -.6), std::string("piston_s_0"));       // 朝向玩家
  CHECK_EQ(place("piston", 0, -1.2), std::string("piston_u_0"));      // 低頭看就朝上
  CHECK_EQ(place("dispenser", 0, -.6), std::string("dispenser_s_0"));
  CHECK_EQ(place("observer", 0, -.6), std::string("observer_n_0"));   // 盯著玩家看的方向
  CHECK_EQ(place("lever", 0, -.6), std::string("lever_d_0"));
  CHECK_EQ(place("signal_torch", 0, -.6), std::string("signal_torch"));
  CHECK_EQ(place("plate_wood", 0, -.6), std::string("plate_wood"));
}

TEST("拆掉底下的方塊，上面的零件會跟著掉下來") {
  TestLevel t;
  t.buildStage();
  for (const auto& [key, item] : {std::pair{"wire_0", "cinnabar"}, {"lever_d_0", "lever"}, {"button_wood_d_0", "button_wood"}, {"plate_stone", "plate_stone"}, {"signal_torch", "signal_torch"}, {"repeater_e_1_0", "repeater"}}) {
    t.put(4, 0, 4, "stone");
    t.put(4, 1, 4, key);
    ticks(t, 1);
    CHECK_EQ(t.keyAt(4, 1, 4), std::string(key));
    t.put(4, 0, 4, "air");
    ticks(t, 1);
    CHECK_EQ(t.keyAt(4, 1, 4), std::string("air"));
    CHECK_EQ(t.dropped(item), 1);
  }
}

TEST("動作做到一半存檔，讀回來會繼續運作") {
  TestLevel t({.seed = 77});
  t.buildStage();
  t.put(-4, 0, 3, "sticky_piston_e_0");
  t.put(-3, 0, 3, "jade_block");
  t.put(-5, 0, 3, "button_wood_d_0");
  t.put(3, 0, 3, "dispenser_e_0");
  t->dispenserAt(t.at(3, 0, 3)).items().add(stackOf("jade", 7));
  t.player().teleport(above(t, 0, 0, -3));
  ticks(t, 2);
  click(t, -5, 0, 3);
  ticks(t, 3);
  CHECK(!t.world().slides().empty());  // 正推到一半
  const std::vector<u8> saved = t.save();

  TestLevel again({.seed = 77}, saved);
  auto key = [&](int x, int y, int z) { return again.world().blockAt(t.at(x, y, z)).key(); };
  CHECK_EQ(key(-2, 0, 3), std::string("jade_block"));
  CHECK_EQ(key(-3, 0, 3), std::string("sticky_piston_head_e"));
  CHECK_EQ(key(-5, 0, 3), std::string("button_wood_d_1"));
  again.run(2.5);  // 按鈕彈起來，活塞也收回去
  CHECK_EQ(key(-5, 0, 3), std::string("button_wood_d_0"));
  CHECK_EQ(key(-4, 0, 3), std::string("sticky_piston_e_0"));
  CHECK_EQ(key(-3, 0, 3), std::string("jade_block"));
  CHECK_EQ(key(-2, 0, 3), std::string("air"));
  CHECK_EQ(again->dispenserAt(t.at(3, 0, 3)).items().count(ItemRegistry::get()["jade"]), 7);
}

TEST("硃砂礦只長在岩石裡，也不會更動原本的礦脈") {
  TerrainGenerator g(541334616);
  int found = 0, high = 0, others = 0;
  for (int cz = 0; cz < 6; cz++)
    for (int cx = 0; cx < 6; cx++) {
      const ChunkData c = g.generate({cx, cz});
      for (int i = 0; i < kChunkVolume; i++) {
        const BlockId id = c.blocks[static_cast<std::size_t>(i)];
        found += id == block::cinnabarOre;
        high += id == block::cinnabarOre && (i >> 8) > 64;
        others += id == block::dawnOre;
      }
    }
  CHECK(found > 36 * 5);
  CHECK(found < 36 * 60);
  CHECK_EQ(high, 0);
  CHECK(others > 0);
}
