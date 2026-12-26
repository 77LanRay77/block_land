// 按鍵設定：更換、對調、存檔與說明文字
#include <map>

#include "TemporaryFolder.h"
#include "Test.h"
#include "game/QuestLog.h"
#include "game/Settings.h"
#include "item/ItemRegistry.h"
#include "platform/Files.h"

using namespace fy;
using namespace fy::test;

namespace {

// 同一顆鍵最多只屬於一個動作
bool consistent(const KeyBindings& keys) {
  std::map<std::string, int> used;
  for (const auto& i : KeyBindings::actions())
    for (const Trigger& t : keys.of(i.action))
      if (t && ++used[t.id()] > 1) return false;
  return true;
}

void writeText(const std::filesystem::path& file, const std::string& text) { writeFile(file, {text.begin(), text.end()}); }

}  // namespace

TEST("預設按鍵不會互相衝突") {
  CHECK_EQ(KeyBindings::actions().size(), static_cast<std::size_t>(GameAction::Count));
  for (std::size_t i = 0; i < KeyBindings::actions().size(); i++) {
    const auto& info = KeyBindings::actions()[i];
    CHECK(info.action == static_cast<GameAction>(i));
    CHECK(KeyBindings::allowed(info.defaults[0]));
  }
  const KeyBindings keys;
  CHECK(consistent(keys));
  CHECK(keys.isDefault());
}

TEST("換成別人的鍵時，兩個動作會對調") {
  KeyBindings keys;
  CHECK(!keys.assign(GameAction::Forward, 0, Key::Z));  // 沒有人在用
  CHECK_EQ(keys.label(GameAction::Forward), std::string("Z"));

  CHECK(keys.assign(GameAction::Crouch, 0, Key::Space) == GameAction::Jump);
  CHECK_EQ(keys.label(GameAction::Crouch), std::string("空白鍵"));
  CHECK_EQ(keys.label(GameAction::Jump), std::string("C"));

  CHECK(keys.assign(GameAction::Forward, 1, Key::Q) == GameAction::Drop);  // 從空的備用鍵搶過來，對方就沒有了
  CHECK(!keys.bound(GameAction::Drop));
  CHECK_EQ(keys.label(GameAction::Drop), std::string("未設定"));

  CHECK(!keys.assign(GameAction::Crouch, 0, Key::Control));  // 主要與備用互換
  CHECK_EQ(keys.label(GameAction::Crouch), std::string("Control"));
  CHECK(keys.of(GameAction::Crouch)[1] == Trigger(Key::Space));
  CHECK(consistent(keys));

  keys.reset(GameAction::Drop);
  CHECK(keys.isDefault(GameAction::Drop));
  CHECK(!keys.of(GameAction::Forward)[1]);
  keys.reset();
  CHECK(keys.isDefault());
}

TEST("Esc 與 Command 不能拿來設定") {
  KeyBindings keys;
  for (const Trigger& t : {Trigger(Key::Escape), Trigger(Key::Command), Trigger(Key::None), Trigger()}) {
    CHECK(!KeyBindings::allowed(t));
    keys.assign(GameAction::Jump, 0, t);
  }
  CHECK(keys.isDefault());
}

TEST("改了按鍵之後，動作只聽新的鍵") {
  KeyBindings keys;
  keys.assign(GameAction::Use, 0, MouseButton::Side1);
  keys.assign(GameAction::Forward, 0, Key::I);
  Input in;
  in.keyDown(Key::W);
  in.buttonDown(MouseButton::Right);
  CHECK(!keys.held(in, GameAction::Forward));
  CHECK(!keys.pressed(in, GameAction::Use));
  in.beginFrame();
  in.keyDown(Key::I);
  in.buttonDown(MouseButton::Side1);
  CHECK(keys.pressed(in, GameAction::Forward) && keys.pressed(in, GameAction::Use));
  CHECK_EQ(keys.axis(in, GameAction::Forward, GameAction::Back), 1.0);
  CHECK(Trigger::justPressed(in) == Trigger(Key::I));
  in.beginFrame();
  CHECK(!keys.pressed(in, GameAction::Forward) && keys.held(in, GameAction::Forward));
  in.beginFrame();
  in.keyDown(Key::F);  // 備用的鍵也有效
  CHECK(keys.pressed(in, GameAction::Use));
}

TEST("怎麼亂改都不會有兩個動作搶同一顆鍵，存檔後也一模一樣") {
  Random r(5);
  std::vector<Trigger> triggers;
  for (int k = 0; k < static_cast<int>(Key::Count); k++) triggers.push_back(static_cast<Key>(k));
  for (int b = 0; b < static_cast<int>(MouseButton::Count); b++) triggers.push_back(static_cast<MouseButton>(b));
  for (const Trigger& t : triggers)
    if (t != Trigger(Key::None)) CHECK(Trigger::fromId(t.id()) == t);

  KeyBindings keys;
  for (int i = 0; i < 4000; i++) {
    const auto action = static_cast<GameAction>(r.below(static_cast<int>(GameAction::Count)));
    const int which = r.below(KeyBindings::kPerAction);
    if (r.chance(.7)) {
      const Trigger t = r.pick(triggers);
      keys.assign(action, which, t);
      if (KeyBindings::allowed(t)) CHECK(keys.of(action)[static_cast<std::size_t>(which)] == t);
    } else if (r.chance(.7)) {
      keys.clear(action, which);
    } else {
      keys.reset(action);
      CHECK(keys.isDefault(action));
    }
    CHECK(consistent(keys));
    KeyBindings back;
    back.load(keys.save());
    CHECK(back.save() == keys.save());
  }
}

TEST("設定檔裡看不懂或衝突的按鍵，不會影響其他動作") {
  KeyBindings keys;
  keys.load({{"jump", "banana"}, {"fly", "x none"}, {"attack", ""}, {"crouch", "escape none"}, {"back", "w"}, {"left", "w none"}, {"drop", "none none"}});
  CHECK(keys.isDefault(GameAction::Jump) && keys.isDefault(GameAction::Attack) && keys.isDefault(GameAction::Crouch));
  CHECK_EQ(keys.label(GameAction::Back), std::string("W"));  // 玩家指定的優先
  CHECK(!keys.bound(GameAction::Forward));                    // 預設的 W 已經被拿走
  CHECK(!keys.bound(GameAction::StrafeLeft));                 // 重複的只算第一個
  CHECK(!keys.bound(GameAction::Drop));                       // 特地清掉的就維持沒有
  CHECK(consistent(keys));
}

TEST("設定存檔包含按鍵；舊的設定檔維持預設按鍵") {
  const TemporaryFolder folder("fangyu-test-settings");
  const auto file = folder.path() / "settings.txt";
  Settings s;
  s.fov = 88;
  s.keys.assign(GameAction::Inventory, 0, Key::B);
  s.keys.assign(GameAction::Attack, 1, MouseButton::Side2);
  s.save(file);
  Settings back;
  back.load(file);
  CHECK_EQ(back.fov, 88);
  CHECK(back.keys.save() == s.keys.save());

  writeText(file, "view_distance=9\nfov=70\n");  // 還不能改按鍵的舊版本留下來的
  Settings old;
  old.load(file);
  CHECK_EQ(old.viewDistance, 9);
  CHECK(old.keys.isDefault());
}

TEST("說明文字會換成目前的按鍵，中英文之間留空格") {
  KeyBindings keys;
  CHECK_EQ(keys.explain("按{inventory}打開背包"), std::string("按 E 打開背包"));
  CHECK_EQ(keys.explain("按住{attack}"), std::string("按住滑鼠左鍵"));
  CHECK_EQ(keys.explain("蹲下（{crouch}）走"), std::string("蹲下（C）走"));
  CHECK_EQ(keys.explain("{jump}，{jump}"), std::string("空白鍵，空白鍵"));
  CHECK_EQ(keys.explain("用{look_left} {look_right}轉動"), std::string("用 ← → 轉動"));
  CHECK_EQ(keys.explain("沒有 {這種} 代號，也沒有{結尾"), std::string("沒有 {這種} 代號，也沒有{結尾"));
  CHECK_EQ(keys.movement(), std::string("W A S D"));
  CHECK_EQ(keys.hotbar(), std::string("1 – 8"));
  keys.assign(GameAction::Inventory, 0, Key::Space);
  keys.assign(GameAction::Slot3, 0, Key::Z);
  CHECK_EQ(keys.explain("按{inventory}打開背包"), std::string("按空白鍵打開背包"));
  CHECK_EQ(keys.explain("按{jump}跳"), std::string("按 E 跳"));
  keys.clear(GameAction::Slot6, 0);
  CHECK_EQ(keys.hotbar(), std::string("1 2 Z 4 5 — 7 8"));
}

TEST("遊戲裡提到按鍵的說明，用的都是認得的代號") {
  const KeyBindings keys;
  auto clean = [&](const std::string& text) { return keys.explain(text).find_first_of("{}") == std::string::npos; };
  for (const auto& step : QuestLog::steps())
    if (!clean(step.hint)) CHECK_EQ(step.hint, std::string("（有不認得的按鍵代號）"));
  int mentioned = 0;
  for (const auto& item : ItemRegistry::get().all()) {
    if (!clean(item->description())) CHECK_EQ(item->description(), std::string("（有不認得的按鍵代號）"));
    CHECK(item->description().find("右鍵") == std::string::npos);  // 不寫死，才會跟著玩家的設定變
    mentioned += item->description().find('{') != std::string::npos;
  }
  CHECK(mentioned >= 9);
}
