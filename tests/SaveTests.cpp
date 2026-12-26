// 存檔：內容完整還原，損毀時改用備份
#include "TemporaryFolder.h"
#include "Test.h"
#include "TestLevel.h"
#include "game/SaveManager.h"
#include "platform/Files.h"

using namespace fy;
using namespace fy::test;

namespace {

void truncate(const std::filesystem::path& file) {
  auto bytes = readFile(file);
  bytes->resize(bytes->size() / 2);
  writeFile(file, *bytes);
}

}  // namespace

TEST("世界存檔後能完整還原") {
  const LevelConfig config{.seed = 11};
  TestLevel t(config);
  t.buildStage();
  t.put(2, 0, 2, "jade_block");
  t.put(-3, 0, -3, "chest_s");
  t->chestAt(t.at(-3, 0, -3)).items()[5] = stackOf("dawn", 4);
  t.put(3, 0, -3, "kiln_s");
  t->kilnAt(t.at(3, 0, -3)).items()[KilnEntity::Input] = stackOf("raw_copper", 6);
  t->kilnAt(t.at(3, 0, -3)).items()[KilnEntity::Fuel] = stackOf("coal", 3);
  t.give("iron_pick");
  t.player().wearHeld(17);
  t.give("rice", 23);
  t->entities().spawn<Raft>(t.at(0, 1, 5).center(), .7);
  t->clock().set(.42, 6);
  t.run(8);

  TestLevel back(config, t.save());
  CHECK_NEAR((back.player().pos() - t.player().pos()).length(), 0, 1e-6);
  CHECK_EQ(back->clock().day(), 6);
  CHECK_NEAR(back->clock().time(), t->clock().time(), 1e-9);
  CHECK_EQ(back.world().blockAt(t.at(2, 0, 2)).key(), std::string("jade_block"));
  CHECK_EQ(back->chestAt(t.at(-3, 0, -3)).items()[5].count, 4);
  CHECK_EQ(back->kilnAt(t.at(3, 0, -3)).items()[KilnEntity::Output].count, 1);
  CHECK(back->kilnAt(t.at(3, 0, -3)).burning());
  CHECK_EQ(back.carried("rice"), 23);
  CHECK_EQ(back.player().held().wear, 17);
  CHECK_EQ(back->quests().stepIndex(), t->quests().stepIndex());
  int rafts = 0;
  back->entities().each<Raft>([&](Raft&) { rafts++; });
  CHECK_EQ(rafts, 1);
}

TEST("主檔壞掉時改用備份，兩份都壞才放棄") {
  const TemporaryFolder folder("fangyu-tests-saves");
  SaveManager saves(folder.path());
  const std::string id = saves.newId();
  RecordingObserver observer;
  const auto make = [&](const LevelConfig& c) { return std::make_unique<Level>(c, sharedPool(), nullptr, silentAudio(), observer); };
  {
    TestLevel t({.name = "備份測試", .seed = 21});
    t.give("jade", 3);
    saves.save(id, t.level());
    t.give("jade", 2);
    saves.save(id, t.level());
  }
  CHECK_EQ(saves.list().size(), std::size_t(1));
  CHECK_EQ(saves.list().front().config.name, std::string("備份測試"));
  const Item& jade = ItemRegistry::get()["jade"];
  CHECK_EQ(saves.open(id, make)->player().inventory().count(jade), 5);

  truncate(folder.path() / id / "level.dat");
  CHECK_EQ(saves.open(id, make)->player().inventory().count(jade), 3);

  truncate(folder.path() / id / "level.bak");
  bool thrown = false;
  try {
    saves.open(id, make);
  } catch (const std::exception&) {
    thrown = true;
  }
  CHECK(thrown);
}
