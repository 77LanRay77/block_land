// 方嶼 — 開發工具：不開視窗，照腳本操作遊戲並截圖
//
//   playtest 輸出資料夾 [w=1280] [h=800] [ratio=1] [fps=60] 指令…
//
//   new:種子,survival|building（略過選單直接開新世界）
//   wait:秒  ready（等地形載入）  shot:檔名  print
//   key:E  down:W  up:W  type:文字  move:x,y  click:x,y[,right|middle|shift]  wheel:格
//   smooth:點,筆數（驅動程式做出來的平滑捲動，一格拆成好幾筆）
//   drag:left|right,x,y,x,y,…（按著滑鼠依序經過各點）  button:middle|side1|side2（原地按一下）
//   look:左右,上下（弧度）  hold:left|right,秒  face:yaw,pitch
//   give:物品,數量  tp:x,y,z  time:時刻  rain:0|1  spawn:deer|boar|…  set:x,y,z,方塊
//   fill:x0,y0,z0,x1,y1,z1,方塊
//   find:方塊,半徑  aim:x,y,z（看向方塊中心）  near（列出附近的生物）
//   use:x,y,z（對方塊按右鍵的效果，不必走過去）
//   lamp（傳送到最近一座未點亮的燈塔旁）  facing:Deer|Raft|…（看向最近的這種實體）
//   fight:秒（盯著最近的怪物攻擊）  watch:秒（只盯著看）
//   monkey:秒,種子（隨機亂按、亂點、亂丟物品與生物，用來找當機；秒數是實際時間）
//   juggle:回合,種子（在木箱、背包、木工台、陶窯裡隨意搬東西、點配方鋪料，核對總數有沒有變）
#include <chrono>
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>

#include "entity/Animals.h"
#include "entity/Monsters.h"
#include "entity/Things.h"
#include "game/Game.h"
#include "item/ItemRegistry.h"
#include "render/Canvas.h"
#include "ui/screens/KeyBindingScreen.h"
#include "world/SignalBlocks.h"

using namespace fy;

namespace {

Key keyNamed(const std::string& name) {
  if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z') return static_cast<Key>(static_cast<int>(Key::A) + name[0] - 'A');
  if (name.size() == 1 && name[0] >= '0' && name[0] <= '9') return static_cast<Key>(static_cast<int>(Key::Num0) + name[0] - '0');
  static const std::map<std::string, Key> table = {{"space", Key::Space}, {"enter", Key::Enter}, {"esc", Key::Escape}, {"tab", Key::Tab}, {"shift", Key::Shift}, {"back", Key::Backspace}, {"control", Key::Control}, {"option", Key::Option}, {"command", Key::Command}, {"none", Key::None}, {"comma", Key::Comma}, {"F1", Key::F1}, {"F2", Key::F2}, {"F3", Key::F3}, {"F5", Key::F5}, {"F11", Key::F11}, {"left", Key::Left}, {"right", Key::Right}, {"up", Key::Up}, {"down", Key::Down}};
  const auto it = table.find(name);
  if (it == table.end()) std::printf("沒有這個按鍵：%s\n", name.c_str());
  return it == table.end() ? Key::None : it->second;
}

BlockId blockNamed(const std::string& key) {
  const BlockId id = BlockRegistry::get().find(key);
  if (!id && key != "air") std::printf("沒有這種方塊：%s\n", key.c_str());
  return id;
}

MouseButton buttonNamed(const std::string& name) {
  static const std::map<std::string, MouseButton> table = {{"right", MouseButton::Right}, {"middle", MouseButton::Middle}, {"side1", MouseButton::Side1}, {"side2", MouseButton::Side2}};
  const auto it = table.find(name);
  return it == table.end() ? MouseButton::Left : it->second;
}

std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> out;
  std::istringstream in(s);
  for (std::string part; std::getline(in, part, ',');) out.push_back(part);
  return out;
}

class Playtest {
 public:
  Playtest(std::string folder, Size size, double ratio, double fps) : folder_(std::move(folder)), window_(Window::openHeadless(size, ratio)), game_(*window_, folder_ + "/save", AudioEngine::Output::Silent), dt_(1 / fps), scale_(std::min(size.width / 1280., size.height / 760.) / ratio) {}

  void run(const std::string& command) {
    const auto colon = command.find(':');
    const std::string name = command.substr(0, colon), rest = colon == std::string::npos ? "" : command.substr(colon + 1);
    const auto args = split(rest);
    auto number = [&](std::size_t i, double fallback = 0) { return i < args.size() ? std::stod(args[i]) : fallback; };
    Level* level = game_.level();
    if (name == "items") {
      for (const auto& i : ItemRegistry::get().all()) std::printf("%s=%s ", i->key().c_str(), i->name().c_str());
      std::puts("");
    } else if (name == "wait") {
      for (double t = number(0); t > 0; t -= dt_) frame();
    } else if (name == "ready") {
      const auto start = std::chrono::steady_clock::now();
      for (int i = 0; i < 1200 && !game_.playing(); i++) frame();
      std::printf("ready: %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    } else if (name == "shot") {
      shot(rest);
    } else if (name == "key") {
      input_.keyDown(keyNamed(rest));
      frame();
      frame();
      input_.keyUp(keyNamed(rest));
      frame();
    } else if (name == "down") {
      input_.keyDown(keyNamed(rest));
    } else if (name == "up") {
      input_.keyUp(keyNamed(rest));
    } else if (name == "type") {
      input_.type(rest);
      frame();
    } else if (name == "move") {
      input_.moveTo(number(0) * scale_, number(1) * scale_);
      frame();
      frame();
    } else if (name == "click") {
      const std::string how = args.size() > 2 ? args[2] : "";
      const MouseButton b = buttonNamed(how);
      input_.moveTo(number(0) * scale_, number(1) * scale_);
      frame();
      if (how == "shift") input_.keyDown(Key::Shift);
      input_.buttonDown(b);
      frame();
      frame();
      input_.buttonUp(b);
      if (how == "shift") input_.keyUp(Key::Shift);
      frame();
    } else if (name == "drag") {
      const MouseButton b = buttonNamed(args[0]);
      input_.moveTo(number(1) * scale_, number(2) * scale_);
      frame();
      input_.buttonDown(b);
      frame();
      for (std::size_t i = 3; i + 1 < args.size(); i += 2) {
        input_.moveTo(number(i) * scale_, number(i + 1) * scale_);
        frame();
      }
      input_.buttonUp(b);
      frame();
    } else if (name == "button") {
      input_.buttonDown(buttonNamed(args[0]));
      frame();
      frame();
      input_.buttonUp(buttonNamed(args[0]));
      frame();
    } else if (name == "wheel") {
      input_.scroll(WheelNotches::Source::Wheel, number(0), now());
      frame();
    } else if (name == "smooth") {
      for (int i = 0; i < number(1, 8); i++) {
        input_.scroll(WheelNotches::Source::Smooth, number(0) / number(1, 8), now());
        frame();
      }
    } else if (name == "look") {
      input_.moveBy(-number(0) / .0023, -number(1) / .0023);
      frame();
    } else if (name == "hold") {
      const MouseButton b = buttonNamed(args[0]);
      input_.buttonDown(b);
      for (double t = number(1, .05); t > 0; t -= dt_) frame();
      input_.buttonUp(b);
      frame();
    } else if (name == "print") {
      print();
    } else if (name == "new") {
      LevelConfig c{.name = "試玩", .seed = static_cast<u32>(number(0, 1)), .building = args.size() > 1 && args[1] == "building"};
      game_.createWorld(c);
      run("ready");
    } else if (name == "monkey") {
      monkey(number(0, 20), static_cast<u32>(number(1, 1)));
    } else if (!level) {
      std::printf("還沒有關卡，略過 %s\n", command.c_str());
    } else if (name == "find") {
      find(BlockRegistry::get().find(args[0]), static_cast<int>(number(1, 12)));
    } else if (name == "aim") {
      const Vec3 to = Vec3{number(0) + .5, number(1) + .5, number(2) + .5} - level->player().eye();
      level->player().face(yawToward(to.x, to.z), std::atan2(to.y, to.horizontalLength()));
      frame();
    } else if (name == "facing") {
      const Entity* best = nullptr;
      Player& p = level->player();
      for (const auto& e : level->entities().all()) {
        const Entity& entity = *e;
        if (std::string(typeid(entity).name()).find(rest) != std::string::npos && (!best || e->distanceTo(p.pos()) < best->distanceTo(p.pos()))) best = e.get();
      }
      if (best) {
        const Vec3 to = best->center() - p.eye();
        p.face(yawToward(to.x, to.z), std::atan2(to.y, to.horizontalLength()));
        std::printf("  %s 在 %.1f 格外\n", rest.c_str(), to.length());
        frame();
      }
    } else if (name == "lamp") {
      if (const auto at = level->lighthouses().nearestUnlit(level->player().pos())) {
        std::printf("燈塔 (%d,%d,%d)\n", at->x, at->y, at->z);
        level->player().teleport({at->x + .5, double(at->y), at->z + 2.2});
      } else {
        std::puts("附近沒有燈塔");
      }
    } else if (name == "fight" || name == "watch") {
      chase(number(0, 5), name == "fight");
    } else if (name == "near") {
      for (const auto& e : level->entities().all()) {
        const Entity& entity = *e;
        std::printf("  %s 距離 %.1f\n", typeid(entity).name(), entity.distanceTo(level->player().pos()));
      }
    } else if (name == "juggle") {
      juggle(static_cast<int>(number(0, 40)), static_cast<u32>(number(1, 1)));
    } else if (name == "face") {
      level->player().face(number(0), number(1));
    } else if (name == "give") {
      if (const ItemStack s = ItemRegistry::get().stack(args[0], static_cast<int>(number(1, 1)))) level->player().take(s);
      else std::printf("沒有這種物品：%s\n", args[0].c_str());
    } else if (name == "tp") {
      level->player().teleport({number(0), number(1), number(2)});
    } else if (name == "time") {
      level->clock().set(number(0), level->clock().day());
    } else if (name == "rain") {
      level->weather().restore(number(0) > 0, 600);
    } else if (name == "set") {
      level->world().set({int(number(0)), int(number(1)), int(number(2))}, blockNamed(args[3]));
    } else if (name == "fill") {
      const BlockId id = blockNamed(args[6]);
      for (int y = int(number(1)); y <= int(number(4)); y++)
        for (int z = int(number(2)); z <= int(number(5)); z++)
          for (int x = int(number(0)); x <= int(number(3)); x++) level->world().set({x, y, z}, id);
    } else if (name == "use") {
      const BlockPos p{int(number(0)), int(number(1)), int(number(2))};
      level->world().blockAt(p).onUse({level->world(), p, *level});
      frame();
      frame();
    } else if (name == "spawn") {
      spawn(args[0], level->player().pos() + level->player().look() * number(1, 4) + Vec3{0, .6, 0});
    } else {
      std::printf("看不懂的指令：%s\n", command.c_str());
    }
  }

  void frame() {
    const auto start = std::chrono::steady_clock::now();
    if (!game_.frame(input_, dt_)) std::puts("（遊戲要求離開）");
    window_->present();
    input_.beginFrame();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    slowest_ = std::max(slowest_, ms);
    total_ += ms;
    frames_++;
  }
  double now() const { return frames_ * dt_; }  // 遊戲裡過了多久
  void finish() {
    game_.prepareToQuit();
    std::printf("%d 幀，平均 %.2f ms，最慢 %.1f ms\n", frames_, total_ / std::max(1, frames_), slowest_);
  }

 private:
  void spawn(const std::string& kind, const Vec3& at) {
    auto& e = game_.level()->entities();
    if (kind == "deer") e.spawn<Deer>(at);
    else if (kind == "boar") e.spawn<Boar>(at);
    else if (kind == "bear") e.spawn<Bear>(at);
    else if (kind == "magpie") e.spawn<Magpie>(at);
    else if (kind == "turtle") e.spawn<SeaTurtle>(at);
    else if (kind == "wraith") e.spawn<Wraith>(at);
    else if (kind == "crab") e.spawn<RockCrab>(at);
    else if (kind == "wisp") e.spawn<Wisp>(at);
  }

  // 像一隻猴子那樣玩遊戲。開始畫面不點，免得真的把世界丟進垃圾桶
  void monkey(double seconds, u32 seed) {
    using Clock = std::chrono::steady_clock;
    const auto until = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    Random r(seed);
    const std::vector<Key> taps = {Key::E, Key::E, Key::E, Key::J, Key::Q, Key::X, Key::X, Key::V, Key::H, Key::F, Key::F, Key::G, Key::Escape, Key::Escape, Key::Enter, Key::Tab, Key::Backspace, Key::F3, Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5, Key::Num6, Key::Num7, Key::Num8};
    const std::vector<Key> holds = {Key::W, Key::W, Key::A, Key::S, Key::D, Key::Space, Key::Shift, Key::C, Key::Left, Key::Right};
    const std::vector<std::string> creatures = {"deer", "boar", "bear", "magpie", "turtle", "wraith", "crab", "wisp"};
    std::vector<const Item*> items;
    for (const auto& i : ItemRegistry::get().all()) items.push_back(i.get());
    std::vector<BlockId> machines;  // 所有機關的所有狀態，連平常擺不出來的也放進來
    for (int id = 1; id < BlockRegistry::get().count(); id++)
      if (const Block& b = blockOf(static_cast<BlockId>(id)); b.props().category == BlockCategory::Signal || b.sendsSignal() || b.readsSignal()) machines.push_back(b.id());
    std::vector<Key> tapped;
    int worlds = 0, deaths = 0, uses = 0, screens = 0;
    while (Clock::now() < until) {
      for (const Key k : tapped) input_.keyUp(k);
      tapped.clear();
      Level* level = game_.level();
      if (!level) {  // 被點到「存檔並回到標題」：一半的機會讀回來，一半開新的
        const auto& saved = game_.saves().list();
        if (!saved.empty() && r.chance(.6)) game_.openWorld(saved.front().id);
        else game_.createWorld({.name = "亂按", .seed = static_cast<u32>(r.below(100000)), .building = r.chance(.3)});
        for (int i = 0; i < 3000 && !(game_.level() && game_.level()->ready()); i++) frame();
        worlds++;
        continue;
      }
      Player& p = level->player();
      if (r.chance(.08)) {
        tapped.push_back(r.pick(taps));
        input_.keyDown(tapped.back());
      }
      if (!game_.playing() && r.chance(.03)) {  // 別一直停在選單裡
        tapped.push_back(Key::Escape);
        input_.keyDown(Key::Escape);
      }
      if (r.chance(.08)) {
        const Key k = r.pick(holds);
        if (input_.held(k)) input_.keyUp(k);
        else input_.keyDown(k);
      }
      if (r.chance(.15)) input_.moveTo(r.range(0, 1280) * scale_, r.range(0, 800) * scale_);
      if (r.chance(.2)) input_.moveBy(r.range(-300, 300), r.range(-160, 160));
      for (const MouseButton b : {MouseButton::Left, MouseButton::Right})
        if (r.chance(.1)) {
          if (input_.held(b)) input_.buttonUp(b);
          else input_.buttonDown(b), uses++;
        }
      if (r.chance(.02)) input_.buttonDown(MouseButton::Middle), input_.buttonUp(MouseButton::Middle);
      if (r.chance(.04)) input_.scroll(r.pick({WheelNotches::Source::Wheel, WheelNotches::Source::Smooth, WheelNotches::Source::Touch}), r.between(-3, 3) * r.pick({1, 9}), now());
      if (r.chance(.01)) input_.type(r.pick(std::vector<std::string>{"島", "abc", "123", "🌊", " "}));
      if (r.chance(.06)) {
        const Item* item = r.pick(items);
        p.take({item, r.between(1, item->maxStack())});
      }
      if (r.chance(.02)) spawn(r.pick(creatures), p.pos() + Vec3{r.range(-5, 5), 1, r.range(-5, 5)});
      if (r.chance(.004)) p.teleport(p.pos() + Vec3{r.range(-250, 250), r.range(-40, 40), r.range(-250, 250)});
      if (r.chance(.01)) {  // 旁邊冒出一張木工台、木箱或陶窯，直接打開
        const BlockPos at = BlockPos::of(p.pos()).offset(r.between(-2, 2), r.between(0, 1), r.between(-2, 2));
        level->world().set(at, blockNamed(r.pick({"workbench", "workbench", "chest_s", "kiln_s", "dispenser_s_0"})));
        level->world().blockAt(at).onUse({level->world(), at, *level});
      }
      if (r.chance(.12)) {  // 四周冒出各種機關，碰巧接在一起就會動
        const BlockPos at = BlockPos::of(p.pos()).offset(r.between(-4, 4), r.between(-1, 2), r.between(-4, 4));
        level->world().set(at, r.pick(machines));
        if (dynamic_cast<const DispenserBlock*>(&level->world().blockAt(at))) level->dispenserAt(at).items()[r.below(9)] = {r.pick(items), 1};
      }
      if (r.chance(.002)) game_.open<KeyBindingScreen>();
      if (r.chance(.006)) level->clock().set(r.next(), level->clock().day());
      if (r.chance(.006)) level->weather().restore(r.chance(.5), 60);
      if (!p.alive()) deaths++, input_.moveTo(640 * scale_, 464 * scale_), input_.buttonDown(MouseButton::Left);
      frame();
      if (!game_.playing()) screens++;
    }
    for (const Key k : holds) input_.keyUp(k);
    input_.buttonUp(MouseButton::Left);
    input_.buttonUp(MouseButton::Right);
    std::printf("亂按結束：%d 幀，進出世界 %d 次，倒下 %d 幀，按鍵 %d 次，開著選單 %d 幀，OpenGL 錯誤 0x%x\n", frames_, worlds, deaths, uses, screens, glGetError());
  }

  // 隨意點擊、拖曳與按快捷鍵，每回合關上畫面後清點一次。只用合不出東西、也燒不起來的物品，總數才應該不變
  void juggle(int rounds, u32 seed) {
    Random r(seed);
    Level& level = *game_.level();
    Player& p = level.player();
    const BlockPos feet = BlockPos::of(p.pos());
    const std::vector<std::pair<BlockPos, const char*>> places = {{feet.offset(1, 0, 0), "chest_s"}, {feet.offset(-1, 0, 0), "workbench"}, {feet.offset(0, 0, 1), "kiln_s"}, {feet.offset(0, 0, -1), "dispenser_s_0"}};
    for (const auto& [at, block] : places) level.world().set(at, blockNamed(block));
    for (int i = 0; i < 3; i++)
      for (const char* key : {"feather", "dawn", "hide", "sulfur", "stick", "stone", "cherry_planks", "palm_planks", "coal", "charcoal"}) p.inventory()[r.below(Player::kSlots)] = ItemRegistry::get().stack(key, r.between(2, 60));
    for (int i = 0; i < 3; i++) p.inventory()[r.below(Player::kSlots)] = {&ItemRegistry::get()["iron_pick"], 1, r.between(1, 99)};

    // 0 木箱、1 木工台、2 陶窯、3 背包、4 發射器。每個畫面都有背包、快捷欄、副手，再加上自己的格子
    auto slotsOn = [](int which) {
      std::vector<Vec2> at;
      auto grid = [&at](double x, double y, int columns, int rows) {
        for (int i = 0; i < columns * rows; i++) at.push_back({x + i % columns * 59, y + i / columns * 59});
      };
      const bool wide = which == 1 || which == 3;  // 木工台與背包分成左右兩塊
      const double x = wide ? 165 : 433, y = wide ? 471 : which == 2 ? 436 : 449;
      grid(x, y, 8, 3);
      grid(x, y + 186, 8, 1);
      for (int i = 0; i < 3; i++) at.push_back({x - 102, y + 186});  // 副手，多點幾次
      if (which == 0) grid(x, 205, 8, 3);
      else if (which == 2) at.insert(at.end(), {{511, 232}, {511, 300}, {778, 266}});
      else if (which == 4) grid(449, 205, 3, 3);
      else {
        grid(725, 202, which == 1 ? 3 : 2, which == 1 ? 3 : 2);
        for (int i = 0; i < 21; i++) at.push_back({705 + i % 7 * 64., (which == 1 ? 445 : 386) + i / 7 * 64.});
      }
      return at;
    };
    // 不碰成品，才不會真的做出東西來
    auto onProduct = [](int which, const Vec2& at) { return (which == 1 || which == 3) && std::abs(at.x - (which == 1 ? 1034 : 1005)) < 64 && std::abs(at.y - (which == 1 ? 249 : 219)) < 64; };

    using Tally = std::map<std::string, int>;
    auto count = [&] {
      Tally n;
      auto add = [&n](const ItemStack& s) {
        if (!s) return;
        n[s.item->name()] += s.count;
        n[s.item->name() + "的磨損"] += s.wear;
      };
      for (const ItemStack& s : p.inventory().stacks()) add(s);
      add(p.offhand()[0]);
      for (const ItemStack& s : level.chestAt(places[0].first).items().stacks()) add(s);
      for (const ItemStack& s : level.kilnAt(places[2].first).items().stacks()) add(s);
      for (const ItemStack& s : level.dispenserAt(places[3].first).items().stacks()) add(s);
      level.entities().each<ItemEntity>([&](const ItemEntity& d) { add(d.stack()); });
      return n;
    };
    const Tally before = count();
    int actions = 0, wrong = 0;
    const std::vector<Key> keys = {Key::Num1, Key::Num2, Key::Num3, Key::Num5, Key::Num8, Key::Q, Key::X, Key::X, Key::F, Key::F, Key::F};
    for (int round = 0; round < rounds; round++) {
      const int which = r.below(5);
      const std::vector<Vec2> slots = slotsOn(which);
      if (which != 3) {
        const BlockPos at = places[static_cast<std::size_t>(which == 4 ? 3 : which)].first;
        level.world().blockAt(at).onUse({level.world(), at, level});
      } else {
        run("key:E");
      }
      frame();
      for (int i = 0; i < 40 && !game_.playing(); i++, actions++) {
        auto somewhere = [&] {  // 大多點在格子上，偶爾點在按鈕、空白處或面板外
          Vec2 at = r.pick(slots);
          if (r.chance(.12))
            do at = {r.range(20, 1260), r.range(20, 780)};
            while (onProduct(which, at));
          input_.moveTo((at.x + r.range(-20, 20)) * scale_, (at.y + r.range(-20, 20)) * scale_);
        };
        const MouseButton b = r.chance(.6) ? MouseButton::Left : MouseButton::Right;
        const bool shift = r.chance(.12);
        somewhere();
        frame();
        if (shift) input_.keyDown(Key::Shift);
        if (r.chance(.15)) {
          const Key k = r.pick(keys);
          input_.keyDown(k);
          frame();
          input_.keyUp(k);
        } else {
          input_.buttonDown(b);
          frame();
          for (int n = r.chance(.6) ? r.between(1, 9) : 0; n > 0; n--) {
            somewhere();
            if (r.chance(.04)) input_.buttonDown(r.chance(.5) ? MouseButton::Left : MouseButton::Right);  // 拖到一半又按另一顆
            frame();
          }
          input_.buttonUp(MouseButton::Left);
          input_.buttonUp(MouseButton::Right);
          if (r.chance(.3)) {  // 連按兩下
            frame();
            input_.buttonDown(b);
            frame();
            input_.buttonUp(b);
          }
        }
        input_.keyUp(Key::Shift);
        frame();
      }
      if (!game_.playing()) run("key:esc");
      const Tally after = count();
      if (after == before) continue;
      wrong++;
      for (const auto& [name, n] : before)
        if (const int now = after.contains(name) ? after.at(name) : 0; now != n) std::printf("  第 %d 回合：%s 原本 %d，變成 %d\n", round, name.c_str(), n, now);
      if (wrong > 3) break;
    }
    std::printf("搬了 %d 次，總數不對 %d 回合\n", actions, wrong);
  }

  void shot(const std::string& name) {
    const Size s = window_->pixels();
    std::vector<u8> raw(static_cast<std::size_t>(s.width * s.height) * 4), flipped(raw.size());
    glBindFramebuffer(GL_FRAMEBUFFER, window_->framebuffer());
    glReadPixels(0, 0, s.width, s.height, GL_RGBA, GL_UNSIGNED_BYTE, raw.data());
    const std::ptrdiff_t row = s.width * 4;
    for (int y = 0; y < s.height; y++) std::copy_n(raw.begin() + row * (s.height - 1 - y), row, flipped.begin() + row * y);
    for (std::size_t i = 3; i < flipped.size(); i += 4) flipped[i] = 255;
    savePng(folder_ + "/" + name + ".png", s.width, s.height, flipped);
    if (const GLenum e = glGetError()) std::printf("OpenGL 錯誤 0x%x（%s）\n", e, name.c_str());
  }

  void chase(double seconds, bool attack) {
    for (double t = 0; t < seconds; t += dt_) {
      Level& level = *game_.level();
      Player& p = level.player();
      const LivingEntity* foe = nullptr;
      level.entities().each<Monster>([&](const Monster& m) {
        if (!foe || m.distanceTo(p.pos()) < foe->distanceTo(p.pos())) foe = &m;
      });
      if (foe) {
        const Vec3 to = foe->pos() + Vec3{0, .8, 0} - p.eye();
        p.face(yawToward(to.x, to.z), std::atan2(to.y, to.horizontalLength()));
        if (attack && to.length() < 4 && std::fmod(t, .5) < dt_) input_.buttonDown(MouseButton::Left);
        else input_.buttonUp(MouseButton::Left);
      }
      frame();
    }
    input_.buttonUp(MouseButton::Left);
  }

  void find(BlockId id, int radius) {
    const World& w = game_.level()->world();
    const BlockPos at = BlockPos::of(game_.level()->player().pos());
    std::vector<std::pair<double, BlockPos>> hits;
    for (int y = -radius; y <= radius; y++)
      for (int z = -radius; z <= radius; z++)
        for (int x = -radius; x <= radius; x++)
          if (w.get(at.offset(x, y, z)) == id) hits.push_back({std::sqrt(x * x + y * y + z * z), at.offset(x, y, z)});
    std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::printf("  %s：%zu 個", blockOf(id).name().c_str(), hits.size());
    for (std::size_t i = 0; i < std::min<std::size_t>(6, hits.size()); i++) std::printf("（%d,%d,%d）", hits[i].second.x, hits[i].second.y, hits[i].second.z);
    std::puts("");
  }

  void print() {
    Level* level = game_.level();
    if (!level) return void(std::puts("標題畫面"));
    const Player& p = level->player();
    std::printf("位置 %.2f %.2f %.2f 視線 %.2f %.2f 生命 %.1f 飽足 %.1f 空氣 %.2f 時刻 %.3f 第%d天 手持 %s×%d 實體 %zu", p.pos().x, p.pos().y, p.pos().z, p.yaw(), p.pitch(), p.health(), p.satiety(), p.air(), level->clock().time(), level->clock().day(), p.held() ? p.held().item->name().c_str() : "空手", p.held().count, level->entities().all().size());
    if (p.target()) std::printf(" 指著 %s (%d,%d,%d)", level->world().blockAt(p.target()->pos).name().c_str(), p.target()->pos.x, p.target()->pos.y, p.target()->pos.z);
    if (const auto* step = level->quests().current()) std::printf(" 任務 %s %d/%d", step->title.c_str(), level->quests().currentProgress(), step->goal);
    std::printf("\n  背包：");
    for (const ItemStack& s : p.inventory().stacks())
      if (s) std::printf("%s×%d ", s.item->name().c_str(), s.count);
    if (const ItemStack& s = p.held(Hand::Off)) std::printf("｜副手 %s×%d", s.item->name().c_str(), s.count);
    std::puts("");
  }

  std::string folder_;
  std::unique_ptr<Window> window_;
  Game game_;
  Input input_;
  double dt_, scale_;
  double slowest_ = 0, total_ = 0;
  int frames_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  if (argc < 2) return std::puts("用法：playtest 輸出資料夾 [w=1280] [h=800] 指令…"), 1;
  std::map<std::string, double> options = {{"w", 1280}, {"h", 800}, {"ratio", 1}, {"fps", 60}};
  std::vector<std::string> commands;
  for (int i = 2; i < argc; i++) {
    const std::string a = argv[i];
    if (const auto eq = a.find('='); eq != std::string::npos && options.contains(a.substr(0, eq))) options[a.substr(0, eq)] = std::stod(a.substr(eq + 1));
    else commands.push_back(a);
  }
  if (commands.empty())  // 從標準輸入讀，一行一個指令
    for (std::string line; std::getline(std::cin, line);)
      if (!line.empty() && line[0] != '#') commands.push_back(line);
  std::filesystem::create_directories(argv[1]);
  Playtest test(argv[1], {int(options["w"]), int(options["h"])}, options["ratio"], options["fps"]);
  for (const auto& c : commands) test.run(c);
  test.finish();
}
