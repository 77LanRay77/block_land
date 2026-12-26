// 副手：對調、輪到誰動作、撿拾、倒下與存檔
#include "Test.h"
#include "TestLevel.h"
#include "entity/Things.h"

using namespace fy;
using namespace fy::test;

namespace {

int inOffhand(TestLevel& t, std::string_view key) { return t.player().offhand().count(ItemRegistry::get()[key]); }
void setHands(TestLevel& t, const ItemStack& main, const ItemStack& off) {
  t.player().inventory().clear();
  t.player().inventory()[t.player().selected()] = main;
  t.player().offhand()[0] = off;
}

}  // namespace

TEST("按一下就把主手和副手的東西對調") {
  TestLevel t;
  t.buildStage();
  t.give("torch", 5);
  t.run(.1, {.swapHands = true});
  CHECK(!t.player().held());
  CHECK_EQ(inOffhand(t, "torch"), 5);
  setHands(t, stackOf("iron_pick"), stackOf("torch", 5));
  t.run(.1, {.swapHands = true});
  CHECK_EQ(t.player().held().item->key(), std::string("torch"));
  CHECK_EQ(inOffhand(t, "iron_pick"), 1);
}

TEST("主手沒有事情可做時，才輪到副手") {
  TestLevel t;
  t.buildStage();
  t.player().face(0, -.75);
  setHands(t, stackOf("iron_pick"), stackOf("torch", 5));
  t.run(.1, {.use = true, .usePressed = true});  // 鎬子放不出東西，所以插上副手的火把
  CHECK_EQ(inOffhand(t, "torch"), 4);
  CHECK_EQ(t.player().held().wear, 0);

  t.buildStage();
  t.player().face(0, -.75);
  setHands(t, stackOf("camphor_planks", 5), stackOf("torch", 5));
  t.run(.1, {.use = true, .usePressed = true});
  CHECK_EQ(t.carried("camphor_planks"), 4);
  CHECK_EQ(inOffhand(t, "torch"), 5);
}

TEST("副手也能吃東西、拉弓和釣魚") {
  TestLevel t;
  t.buildStage();
  t.player().face(0, .3);
  setHands(t, stackOf("iron_pick"), stackOf("tea", 3));
  t.run(1.5, {.use = true, .usePressed = true});
  CHECK_EQ(inOffhand(t, "tea"), 2);
  CHECK(t.player().swiftness() > 0);
  CHECK(t.player().handInUse() == Hand::Main);  // 吃完就回到主手

  setHands(t, stackOf("iron_pick"), stackOf("bow"));
  t.give("arrow", 3);
  t.run(1, {.use = true, .usePressed = true});
  CHECK(t.player().bowPull() > .9);
  t.run(.1);
  CHECK_EQ(t.carried("arrow"), 2);
  CHECK_EQ(t.player().held(Hand::Off).wear, 1);
  CHECK_EQ(t.player().held().wear, 0);

  setHands(t, stackOf("iron_pick"), stackOf("rod"));
  t.run(.1, {.use = true, .usePressed = true});  // 按太久會再收回來
  CHECK(t.player().bobber() != nullptr);
}

TEST("換掉副手的東西會中斷正在做的事，換快捷欄不會") {
  TestLevel t;
  t.buildStage();
  t.player().face(0, .3);
  setHands(t, stackOf("iron_pick"), stackOf("tea", 3));
  t.run(.6, {.use = true, .usePressed = true});
  CHECK(t.player().eatingProgress() > .3);
  t.run(.05, {.use = true, .slot = 3});
  CHECK(t.player().eatingProgress() > .3);
  t.run(.05, {.use = true, .swapHands = true});
  CHECK(t.player().eatingProgress() < .1);  // 茶換到主手，從頭開始喝
  CHECK_EQ(t.carried("tea") + inOffhand(t, "tea"), 3);
}

TEST("副手拿著火把一樣會發光，護具和竹箭也算數") {
  TestLevel t;
  t.buildStage();
  setHands(t, stackOf("iron_pick"), stackOf("torch"));
  CHECK(t.player().heldGlow() > 10);
  setHands(t, {}, stackOf("mail"));
  CHECK_NEAR(t.player().protection(), .4, 1e-9);
  setHands(t, {}, stackOf("arrow", 4));
  t.give("arrow", 2);  // 撿到同樣的東西，先補進副手
  CHECK_EQ(inOffhand(t, "arrow"), 6);
  CHECK_EQ(t.carried("arrow"), 0);
  CHECK_EQ(t.player().spend(ItemRegistry::get()["arrow"], 5), 5);
  CHECK_EQ(inOffhand(t, "arrow"), 1);
}

TEST("倒下時副手的東西也留在背簍裡，撿得回來") {
  TestLevel t;
  t.buildStage();
  setHands(t, {}, stackOf("jade_blade"));
  t.player().hurt({1000, DamageCause::Attack});
  CHECK(!t.player().held(Hand::Off));
  t->respawn();
  t.waitReady();
  int blades = 0;
  t->entities().each<Basket>([&](Basket& b) {
    blades += b.items().count(ItemRegistry::get()["jade_blade"]);
    b.onUse(t.player());
  });
  CHECK_EQ(blades, 1);
  CHECK_EQ(t.carried("jade_blade"), 1);
}

TEST("副手會跟著世界一起存檔") {
  const LevelConfig config{.seed = 12};
  TestLevel t(config);
  setHands(t, stackOf("iron_pick"), {&ItemRegistry::get()["bow"], 1, 7});
  TestLevel back(config, t.save());
  CHECK_EQ(back.player().held().item->key(), std::string("iron_pick"));
  CHECK_EQ(back.player().held(Hand::Off).item->key(), std::string("bow"));
  CHECK_EQ(back.player().held(Hand::Off).wear, 7);
}

TEST("沒有副手的舊存檔照樣讀得進來") {
  // 照第 1 版的格式逐項寫出來：玩家資料到背包為止，方塊的編號只佔一個位元組
  const LevelConfig config{.seed = 12};
  ByteWriter out;
  out.put(u8{1});
  out.put(.4);
  out.put(i32{5});
  out.put(u8{0});
  out.put(300.);
  out.put(1234.);
  out.put(Vec3{8.5, 120, 8.5});
  for (const double v : {.1, .2, 17., 15., 1., 0.}) out.put(v);  // 視線、生命、飽足、空氣、輕快
  out.put(i32{2});
  out.put(u8{0});
  out.put(u8{0});
  out.put(static_cast<u32>(Player::kSlots));
  for (int i = 0; i < Player::kSlots; i++) saveStack(out, i == 2 ? stackOf("jade", 6) : ItemStack{});
  out.put(i32{3});  // 任務
  out.put(u32{0});
  out.put(u32{0});  // 燈塔
  out.put(u32{0});
  out.put(u32{2});  // 改動過的方塊
  out.put(std::string("stone"));
  out.put(std::string("jade_block"));
  out.put(u32{1});
  out.put(0);
  out.put(0);
  out.put(u32{2});
  out.put(static_cast<u16>(blockIndex(8, 119, 8)));
  out.put(u8{0});
  out.put(static_cast<u16>(blockIndex(4, 119, 4)));
  out.put(u8{1});
  out.put(u32{0});  // 木箱與陶窯
  out.put(u32{0});  // 實體

  RecordingObserver observer;
  Level level(config, sharedPool(), nullptr, silentAudio(), observer);
  ByteReader in(out.bytes());
  level.load(in, 1);
  CHECK(in.done());
  CHECK_EQ(level.clock().day(), 5);
  CHECK_EQ(level.player().held().count, 6);
  CHECK(!level.player().held(Hand::Off));
  CHECK_EQ(level.quests().stepIndex(), 3);
  while (level.loading(1) < 1) level.stream(50, 2);
  CHECK_EQ(level.world().blockAt({8, 119, 8}).key(), std::string("stone"));
  CHECK_EQ(level.world().blockAt({4, 119, 4}).key(), std::string("jade_block"));
}
