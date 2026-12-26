// 關卡：玩家的移動、挖放、生理、任務與長時間模擬
#include "Test.h"
#include "TestLevel.h"
#include "entity/Animals.h"
#include "entity/Monsters.h"
#include "entity/Things.h"

using namespace fy;
using namespace fy::test;

TEST("玩家會落在地面上站穩") {
  TestLevel t;
  t.run(2);
  CHECK(t.player().onGround());
  CHECK_EQ(t.player().health(), 20.0);
  t.buildStage();
  t.player().teleport(t.player().pos() + Vec3{0, 2, 0});
  t.run(1.5);
  CHECK(t.player().onGround());
  CHECK_NEAR(t.player().pos().y, t.at(0, 0, 0).y, .002);
}

TEST("牆壁擋得住玩家，蹲著走不會掉下邊緣") {
  TestLevel t;
  t.buildStage();
  for (int x = -2; x <= 2; x++)
    for (int y = 0; y < 3; y++) t.put(x, y, -3, "stone");
  t.run(3, {.forward = 1, .sprint = true});
  const double wall = t.at(0, 0, -3).z + 1;
  CHECK(t.player().pos().z >= wall + t.player().halfWidth() - 1e-3);
  CHECK(t.player().pos().z < wall + .5);

  t.player().teleport(Vec3{t.at(0, 0, 0).x + .5, double(t.at(0, 0, 0).y), double(t.at(0, 0, TestLevel::kStageRadius).z)});
  t.player().face(kPi, 0);  // 面向南邊的懸崖
  t.run(4, {.forward = 1, .crouch = true});
  CHECK(t.player().onGround());
  CHECK_NEAR(t.player().pos().y, t.at(0, 0, 0).y, .002);
  t.run(1.2, {.forward = 1});
  CHECK(t.player().pos().y < t.at(0, 0, 0).y - 1);  // 站起來走就會掉下去
}

TEST("奔跑比走路快，跳得上一格但跳不上兩格") {
  TestLevel t;
  auto distance = [&](bool sprint) {
    t.buildStage();
    const double z = t.player().pos().z;
    t.run(1.4, {.forward = 1, .sprint = sprint});
    return z - t.player().pos().z;
  };
  const double walk = distance(false), sprint = distance(true);
  CHECK(walk > 4);
  CHECK(sprint > walk * 1.2);

  for (int height = 1; height <= 2; height++) {
    t.buildStage();
    for (int x = -2; x <= 2; x++)
      for (int z = -4; z <= -3; z++)
        for (int y = 0; y < height; y++) t.put(x, y, z, "stone");
    t.run(1.1, {.forward = 1, .jump = true, .jumpPressed = true});
    CHECK_EQ(t.player().pos().y > t.at(0, 0, 0).y + height - .01, height == 1);
  }
}

TEST("從高處摔下會受傷，掉進水裡則不會") {
  TestLevel t;
  t.buildStage();
  const Vec3 high = t.player().pos() + Vec3{0, 11, 0};
  t.player().teleport(high);
  t.run(3);
  CHECK(t.player().alive());
  CHECK(t.player().health() < 14);

  t.buildStage();
  t.player().respawn(t.player().pos());
  for (int z = -3; z <= 3; z++)
    for (int x = -3; x <= 3; x++)
      for (int y = 0; y < 3; y++) t.put(x, y, z, std::max(std::abs(x), std::abs(z)) == 3 ? "stone" : "water");
  t.player().teleport(high);
  t.run(2);
  CHECK_EQ(t.player().health(), 20.0);
}

TEST("岩石要用鎬子才挖得到，工具會磨損") {
  TestLevel t;
  t.buildStage();
  t.put(0, 1, -2, "stone");
  t.run(25, {.attack = true, .attackPressed = true});
  CHECK_EQ(t.keyAt(0, 1, -2), std::string("air"));
  CHECK_EQ(t.carried("stone") + t.dropped("stone"), 0);

  t.put(0, 1, -2, "stone");
  t.give("wood_pick");
  t.run(2.5, {.attack = true, .attackPressed = true});
  CHECK_EQ(t.keyAt(0, 1, -2), std::string("air"));
  CHECK_EQ(t.carried("stone") + t.dropped("stone"), 1);
  CHECK(t.player().held().wear >= 1);
}

TEST("放置方塊會用掉一個，而且不能放進自己站的地方") {
  TestLevel t;
  t.buildStage();
  t.give("camphor_planks", 3);
  t.player().face(0, -.75);
  t.run(.1, {.use = true, .usePressed = true});
  CHECK_EQ(t.carried("camphor_planks"), 2);
  t.player().face(0, -kPi / 2 + .01);  // 看著自己腳下
  t.run(.1, {.use = true, .usePressed = true});
  CHECK_EQ(t.carried("camphor_planks"), 2);
  CHECK_EQ(t.keyAt(0, 0, 0), std::string("air"));
}

TEST("建造模式不會受傷，也不會用掉材料") {
  TestLevel t({.seed = 1, .building = true});
  t.buildStage();
  t.player().teleport(t.player().pos() + Vec3{0, 14, 0});
  t.run(3);
  CHECK_EQ(t.player().health(), 20.0);
  t.give("camphor_planks", 1);
  t.player().face(0, -.75);
  t.run(.1, {.use = true, .usePressed = true});
  CHECK_EQ(t.carried("camphor_planks"), 1);
}

TEST("主線任務可以一路推進到最後") {
  using Type = GameEvent::Type;
  const std::vector<GameEvent> events = {{Type::Gathered, "cherry_log", 4}, {Type::Crafted, "workbench"}, {Type::Crafted, "wood_pick"}, {Type::Crafted, "stone_pick"}, {Type::Crafted, "torch", 2}, {Type::Crafted, "mat"}, {Type::LighthouseFound}, {Type::Crafted, "kiln"}, {Type::Crafted, "copper_pick"}, {Type::Gathered, "dawn", 5}, {Type::LighthouseLit}, {Type::LighthouseLit, {}, 2}};
  CHECK_EQ(events.size(), QuestLog::steps().size());
  QuestLog q;
  for (std::size_t i = 0; i < events.size(); i++) {
    CHECK_EQ(q.stepIndex(), int(i));
    CHECK_EQ(q.record(events[i]).finished.size(), std::size_t(1));
  }
  CHECK(!q.current());
  for (const QuestLog::Badge& b : QuestLog::badges()) CHECK(ItemRegistry::get().find(b.icon));
}

TEST("帶著五顆曦晶就能點亮燈塔，周圍成為安全區") {
  TestLevel t;
  std::optional<BlockPos> lamp;
  for (int i = 0; i < 400 && !lamp; i++) {
    t.run(.05);
    sharedPool().waitIdle();
    lamp = t->lighthouses().nearestUnlit(t.player().pos());
  }
  CHECK(lamp.has_value());
  if (!lamp) return;
  t.player().teleport({lamp->x + .5, double(lamp->y), lamp->z + 2.2});
  t.waitReady();
  CHECK(t.world().get(*lamp) == block::beacon);
  CHECK(!t->sanctuaryAt(lamp->center()));
  t.give("dawn", 3);
  t->touchBeacon(*lamp);
  CHECK_EQ(t->lighthouses().crystalsIn(*lamp), 3);
  CHECK(t.world().get(*lamp) == block::beacon);
  t.give("dawn", 4);
  t->touchBeacon(*lamp);
  CHECK(t.world().get(*lamp) == block::beaconLit);
  CHECK_EQ(t.carried("dawn"), 2);  // 多的會留著
  CHECK(t->sanctuaryAt(lamp->center() + Vec3{30, -20, 0}));
  CHECK_EQ(t->lighthouses().litCount(), 1);
}

TEST("吃東西恢復飽足，睡一覺就到隔天早上") {
  TestLevel t;
  t.buildStage();
  for (int i = 0; i < 70; i++) t.run(1, {.forward = 1, .turn = 1.8, .sprint = true});  // 繞著圈子跑
  const double hungry = t.player().satiety();
  CHECK(hungry < 20);
  t.buildStage();
  t.give("roast_yam", 2);
  t.run(1.6, {.use = true, .usePressed = true});
  CHECK(t.player().satiety() > hungry);
  CHECK_EQ(t.carried("roast_yam"), 1);

  t->clock().set(.8, 1);
  t.give("mat");
  t.player().select(1);
  t.player().face(0, -.75);
  t.run(.3, {.use = true, .usePressed = true});  // 鋪好草蓆
  t.run(.3, {.use = true, .usePressed = true});  // 躺下
  CHECK(t->sleeping());
  t.run(6);
  CHECK(!t->sleeping());
  CHECK_EQ(t->clock().day(), 2);
  CHECK(!t->clock().night());
  CHECK(t.player().spawnPoint().has_value());
}

TEST("浮標往下沉的時候收竿，就會釣起東西") {
  TestLevel t;
  t.buildStage();
  for (int z = -9; z <= -2; z++)
    for (int x = -4; x <= 4; x++) t.put(x, 0, z, z == -9 || z == -2 || std::abs(x) == 4 ? "stone" : "water");
  t.give("rod");
  t.player().face(0, .1);
  t.run(.05, {.use = true, .usePressed = true});
  t.run(2);
  CHECK(t.player().bobber() != nullptr);
  if (!t.player().bobber()) return;

  // 和真的玩家一樣，盯著浮標看它什麼時候被拉下去
  const double calm = t.player().bobber()->pos().y;
  CHECK_NEAR(calm, t.at(0, 0, 0).y + .8, .06);
  double waited = 0;
  while (waited < 16 && t.player().bobber()->pos().y > calm - .15) {
    t.run(.05);
    waited += .05;
  }
  CHECK(waited < 16);
  t.run(.05, {.use = true, .usePressed = true});
  CHECK(t.player().bobber() == nullptr);
  t.run(3);  // 釣到的東西會飛向玩家，自動撿起
  int things = 0;
  for (int i = 0; i < Player::kSlots; i++) things += t.player().inventory()[i].count;
  CHECK_EQ(things, 2);  // 釣竿和一樣漁獲
}

TEST("倒下時東西留在背簍裡，重生後撿得回來") {
  TestLevel t;
  t.buildStage();
  const Vec3 grave = t.player().pos();
  t.give("iron", 7);
  t.give("jade_pick");
  t.player().hurt({.amount = 999, .cause = DamageCause::Fall});
  t.run(.2);
  CHECK_EQ(t.observer.deaths, 1);
  CHECK(t.player().inventory().empty());
  t->respawn();
  t.waitReady();
  CHECK(t.player().alive());
  CHECK_EQ(t.player().health(), 20.0);
  t.player().teleport(grave);
  t.waitReady();
  Basket* basket = nullptr;
  t->entities().each<Basket>([&](Basket& b) { basket = &b; });
  CHECK(basket != nullptr);
  if (!basket) return;
  basket->onUse(t.player());
  CHECK_EQ(t.carried("iron"), 7);
  CHECK_EQ(t.carried("jade_pick"), 1);
}

TEST("鋤地、播種、收成都行得通") {
  TestLevel t;
  t.buildStage();
  for (int x = -1; x <= 1; x++)
    for (int z = -3; z <= -1; z++) t.put(x, -1, z, "grass");
  t.give("wood_hoe");
  t.give("rice_seed", 3);
  t.player().face(0, -.75);
  t.run(.1, {.use = true, .usePressed = true});
  int field = 0;
  BlockPos crop;
  for (int z = -3; z <= -1; z++)
    if (const BlockPos p = t.at(0, -1, z); t.world().get(p) == block::farmland || t.world().get(p) == block::farmlandWet) {
      field++;
      crop = p.offset(0, 1, 0);
    }
  CHECK_EQ(field, 1);
  t.player().select(1);
  t.run(.1, {.use = true, .usePressed = true});
  CHECK_EQ(t.carried("rice_seed"), 2);
  t.world().daylight = 1;
  const auto* stage = dynamic_cast<const CropBlock*>(&t.world().blockAt(crop));
  CHECK(stage != nullptr);
  for (int i = 0; i < 5000 && stage && !stage->ripe(); i++) {
    stage->onRandomTick(t.world(), crop);
    stage = dynamic_cast<const CropBlock*>(&t.world().blockAt(crop));
  }
  CHECK(stage && stage->ripe());
  t->breakBlock(crop, nullptr, true);
  t.run(1.5);
  CHECK(t.carried("rice") + t.dropped("rice") >= 2);
}

TEST("霧魅會追上來攻擊，打倒後列入紀錄") {
  TestLevel t;
  t.buildStage();
  t->clock().set(.8, 1);
  Mob* wraith = t->entities().spawnMob("wraith", t.at(0, 0, -7).center());
  CHECK(wraith != nullptr);
  t.run(9);
  CHECK(t.player().health() < 20);
  CHECK(t.player().alive());
  CHECK(!wraith->removed());
  for (int i = 0; i < 20 && !wraith->removed(); i++) {
    wraith->hurt({.amount = 6, .cause = DamageCause::Attack});
    if (!wraith->alive()) break;
    t.run(.6);
  }
  bool found = false;
  for (const QuestLog::Badge& b : QuestLog::badges())
    if (b.title == "驅霧者") {
      found = true;
      CHECK_EQ(t->quests().progressOf(b), 1);
    }
  CHECK(found);
}

TEST("餵食兩隻鹿會生下小鹿") {
  TestLevel t({.seed = 1, .monsters = false});
  t.buildStage();
  t.give("yam", 6);
  Mob* a = t->entities().spawnMob("deer", t.at(-1, 0, -2).center());
  Mob* b = t->entities().spawnMob("deer", t.at(1, 0, -2).center());
  CHECK(a && b);
  a->onUse(t.player());
  b->onUse(t.player());
  CHECK_EQ(t.carried("yam"), 4);
  auto count = [&] {
    int n = 0;
    t->entities().each<Deer>([&](Deer& d) { n += d.distanceTo(t.at(0, 0, 0).center()) < 30; });
    return n;
  };
  const int before = count();
  t.run(20);
  CHECK_EQ(count(), before + 1);
}

TEST("在有怪物的夜裡走上兩分鐘，一切都保持正常") {
  TestLevel t({.seed = 3});
  t->clock().set(.7, 1);
  Random r(5);
  for (int i = 0; i < 60; i++) {
    t.run(2, {.strafe = r.range(-1, 1), .forward = 1, .turn = r.range(-1.5, 1.5), .tilt = r.range(-.4, .4), .jump = r.chance(.4), .jumpPressed = true, .sprint = r.chance(.5), .attack = r.chance(.6), .attackPressed = true});
    if (!t.player().alive()) {
      t->respawn();
      t.waitReady();
    }
  }
  const auto& all = t->entities().all();
  CHECK(all.size() < 260);
  for (const auto& e : all) {
    const Vec3& p = e->pos();
    CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
  }
  CHECK(std::isfinite(t.player().pos().y));
  CHECK(t.player().pos().y > 0);
}
