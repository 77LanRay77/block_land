#include "game/KeyBindings.h"

#include <algorithm>
#include <sstream>

namespace fy {

namespace {

struct TriggerName {
  Trigger trigger;
  std::string id, name, shortName;
};

const std::vector<TriggerName>& triggerNames() {
  static const std::vector<TriggerName> table = [] {
    std::vector<TriggerName> t;
    auto key = [&t](Key k, std::string id, const std::string& name) { t.push_back({k, std::move(id), name, name}); };
    auto mouse = [&t](MouseButton b, std::string id, const std::string& name) { t.push_back({b, std::move(id), "滑鼠" + name, name}); };
    for (int i = 0; i < 26; i++) key(static_cast<Key>(static_cast<int>(Key::A) + i), std::string(1, static_cast<char>('a' + i)), std::string(1, static_cast<char>('A' + i)));
    for (int i = 0; i < 10; i++) key(static_cast<Key>(static_cast<int>(Key::Num0) + i), std::to_string(i), std::to_string(i));
    for (int i = 0; i < 12; i++) key(static_cast<Key>(static_cast<int>(Key::F1) + i), "f" + std::to_string(i + 1), "F" + std::to_string(i + 1));
    key(Key::Space, "space", "空白鍵");
    key(Key::Enter, "enter", "Enter");
    key(Key::Escape, "escape", "Esc");
    key(Key::Tab, "tab", "Tab");
    key(Key::Backspace, "backspace", "退格鍵");
    key(Key::Delete, "delete", "Delete");
    key(Key::Shift, "shift", "Shift");
    key(Key::Control, "control", "Control");
    key(Key::Option, "option", "Option");
    key(Key::Command, "command", "Command");
    key(Key::Left, "left", "←");
    key(Key::Right, "right", "→");
    key(Key::Up, "up", "↑");
    key(Key::Down, "down", "↓");
    key(Key::Home, "home", "Home");
    key(Key::End, "end", "End");
    key(Key::Comma, "comma", ",");
    key(Key::Period, "period", ".");
    key(Key::Slash, "slash", "/");
    key(Key::Semicolon, "semicolon", ";");
    key(Key::Quote, "quote", "'");
    key(Key::LeftBracket, "left_bracket", "[");
    key(Key::RightBracket, "right_bracket", "]");
    key(Key::Backslash, "backslash", "\\");
    key(Key::Minus, "minus", "-");
    key(Key::Equal, "equal", "=");
    key(Key::Grave, "grave", "`");
    mouse(MouseButton::Left, "mouse_left", "左鍵");
    mouse(MouseButton::Right, "mouse_right", "右鍵");
    mouse(MouseButton::Middle, "mouse_middle", "中鍵");
    mouse(MouseButton::Side1, "mouse_side1", "側鍵 1");
    mouse(MouseButton::Side2, "mouse_side2", "側鍵 2");
    return t;
  }();
  return table;
}

const TriggerName* nameOf(const Trigger& t) {
  for (const TriggerName& n : triggerNames())
    if (n.trigger == t) return &n;
  return nullptr;
}

constexpr const char* kUnbound = "未設定";
constexpr const char* kNoTrigger = "none";

bool startsWithAny(std::string_view text, std::initializer_list<std::string_view> prefixes) {
  return std::any_of(prefixes.begin(), prefixes.end(), [&](std::string_view p) { return text.starts_with(p); });
}
bool isMark(std::string_view text) { return startsWithAny(text, {" ", "\xE3\x80", "\xEF\xBC", "\xEF\xBD"}); }  // 空格、「、。」與全形標點
bool isWide(std::string_view text) { return !text.empty() && static_cast<unsigned char>(text[0]) >= 0x80 && !isMark(text) && !text.starts_with("\xE2\x86"); }  // 中文字；箭頭不算
std::string_view lastCharacter(std::string_view s) {
  std::size_t i = s.size();
  while (i > 0 && (static_cast<unsigned char>(s[--i]) & 0xC0) == 0x80) {
  }
  return s.substr(i);
}

}  // namespace

std::string joinText(std::string left, std::string_view right) {
  const std::string_view last = lastCharacter(left);
  auto latin = [](std::string_view c) { return !c.empty() && !isWide(c) && !isMark(c); };
  if ((isWide(last) && latin(right)) || (latin(last) && isWide(right))) left += ' ';
  return left.append(right);
}

// ───────────────────────── 單一按鍵 ─────────────────────────

bool Trigger::held(const Input& in) const {
  if (const Key* k = std::get_if<Key>(&source_)) return in.held(*k);
  if (const MouseButton* b = std::get_if<MouseButton>(&source_)) return in.held(*b);
  return false;
}

bool Trigger::pressed(const Input& in) const {
  if (const Key* k = std::get_if<Key>(&source_)) return in.pressed(*k);
  if (const MouseButton* b = std::get_if<MouseButton>(&source_)) return in.pressed(*b);
  return false;
}

bool Trigger::pressedOrRepeated(const Input& in) const {
  if (const Key* k = std::get_if<Key>(&source_)) return in.pressedOrRepeated(*k);
  return pressed(in);
}

std::string Trigger::name() const {
  const TriggerName* n = nameOf(*this);
  return n ? n->name : kUnbound;
}

std::string Trigger::shortName() const {
  const TriggerName* n = nameOf(*this);
  return n ? n->shortName : kUnbound;
}

std::string Trigger::id() const {
  const TriggerName* n = nameOf(*this);
  return n ? n->id : kNoTrigger;
}

std::optional<Trigger> Trigger::fromId(std::string_view id) {
  if (id == kNoTrigger) return Trigger();
  for (const TriggerName& n : triggerNames())
    if (n.id == id) return n.trigger;
  return std::nullopt;
}

Trigger Trigger::justPressed(const Input& in) {
  for (const TriggerName& n : triggerNames())
    if (n.trigger.pressed(in)) return n.trigger;
  return {};
}

// ───────────────────────── 動作與預設按鍵 ─────────────────────────

const std::vector<KeyBindings::Info>& KeyBindings::actions() {
  using enum GameAction;
  using enum Group;
  static const std::vector<Info> list = {
      {Forward, Move, "forward", "前進", {Key::W}},
      {Back, Move, "back", "後退", {Key::S}},
      {StrafeLeft, Move, "left", "往左走", {Key::A}},
      {StrafeRight, Move, "right", "往右走", {Key::D}},
      {Jump, Move, "jump", "跳躍、往上游", {Key::Space}},
      {Sprint, Move, "sprint", "奔跑", {Key::Shift}},
      {Crouch, Move, "crouch", "蹲下", {Key::C, Key::Control}},
      {Attack, Act, "attack", "挖掘、攻擊", {MouseButton::Left}},
      {Use, Act, "use", "放置、使用", {MouseButton::Right, Key::F}},
      {Pick, Act, "pick", "選取指著的方塊", {MouseButton::Middle, Key::G}},
      {Drop, Act, "drop", "丟出物品", {Key::Q}},
      {SwapHands, Act, "swap_hands", "和副手交換", {Key::X}},
      {LookUp, Look, "look_up", "往上看", {Key::Up}},
      {LookDown, Look, "look_down", "往下看", {Key::Down}},
      {LookLeft, Look, "look_left", "往左看", {Key::Left}},
      {LookRight, Look, "look_right", "往右看", {Key::Right}},
      {Inventory, Menu, "inventory", "背包與合成", {Key::E, Key::Tab}},
      {Journal, Menu, "journal", "旅人手記", {Key::J}},
      {Perspective, Menu, "perspective", "切換人稱視角", {Key::V, Key::F5}},
      {HideHud, Menu, "hide_hud", "隱藏介面", {Key::H, Key::F1}},
      {Screenshot, Menu, "screenshot", "把畫面存成圖片", {Key::F2}},
      {Debug, Menu, "debug", "座標與效能資訊", {Key::F3}},
      {Fullscreen, Menu, "fullscreen", "全螢幕", {Key::F11}},
      {Slot1, Hotbar, "slot1", "快捷欄第 1 格", {Key::Num1}},
      {Slot2, Hotbar, "slot2", "快捷欄第 2 格", {Key::Num2}},
      {Slot3, Hotbar, "slot3", "快捷欄第 3 格", {Key::Num3}},
      {Slot4, Hotbar, "slot4", "快捷欄第 4 格", {Key::Num4}},
      {Slot5, Hotbar, "slot5", "快捷欄第 5 格", {Key::Num5}},
      {Slot6, Hotbar, "slot6", "快捷欄第 6 格", {Key::Num6}},
      {Slot7, Hotbar, "slot7", "快捷欄第 7 格", {Key::Num7}},
      {Slot8, Hotbar, "slot8", "快捷欄第 8 格", {Key::Num8}},
  };
  return list;
}

bool KeyBindings::held(const Input& in, GameAction a) const {
  return std::any_of(of(a).begin(), of(a).end(), [&](const Trigger& t) { return t.held(in); });
}
bool KeyBindings::pressed(const Input& in, GameAction a) const {
  return std::any_of(of(a).begin(), of(a).end(), [&](const Trigger& t) { return t.pressed(in); });
}
bool KeyBindings::pressedOrRepeated(const Input& in, GameAction a) const {
  return std::any_of(of(a).begin(), of(a).end(), [&](const Trigger& t) { return t.pressedOrRepeated(in); });
}

// ───────────────────────── 修改 ─────────────────────────

std::optional<GameAction> KeyBindings::assign(GameAction a, int which, const Trigger& t) {
  if (!allowed(t)) return std::nullopt;
  Trigger& mine = at(a)[static_cast<std::size_t>(which)];
  for (const Info& other : actions())
    for (Trigger& theirs : at(other.action))
      if (theirs == t) {
        std::swap(theirs, mine);  // 也包含同一個動作的主要與備用互換
        return other.action == a ? std::nullopt : std::optional(other.action);
      }
  mine = t;
  return std::nullopt;
}

void KeyBindings::reset() {
  for (const Info& i : actions()) at(i.action) = i.defaults;
}

void KeyBindings::reset(GameAction a) {
  for (int i = 0; i < kPerAction; i++) {
    const Trigger& t = info(a).defaults[static_cast<std::size_t>(i)];
    if (t) assign(a, i, t);
    else clear(a, i);
  }
}

bool KeyBindings::isDefault() const {
  return std::all_of(actions().begin(), actions().end(), [this](const Info& i) { return isDefault(i.action); });
}

// ───────────────────────── 說明文字 ─────────────────────────

std::string KeyBindings::label(GameAction a) const { return (of(a)[0] ? of(a)[0] : of(a)[1]).name(); }
std::string KeyBindings::shortLabel(GameAction a) const { return (of(a)[0] ? of(a)[0] : of(a)[1]).shortName(); }

std::string KeyBindings::movement() const {
  return shortLabel(GameAction::Forward) + " " + shortLabel(GameAction::StrafeLeft) + " " + shortLabel(GameAction::Back) + " " + shortLabel(GameAction::StrafeRight);
}

std::string KeyBindings::hotbar() const {
  constexpr int kSlots = static_cast<int>(GameAction::Count) - static_cast<int>(GameAction::Slot1);
  bool digits = true;
  std::string all;
  for (int i = 0; i < kSlots; i++) {
    digits = digits && isDefault(slotAction(i));
    all += (i ? " " : "") + (bound(slotAction(i)) ? shortLabel(slotAction(i)) : "—");
  }
  return digits ? "1 – 8" : all;
}

std::string KeyBindings::explain(const std::string& text) const {
  const std::string_view all = text;
  std::string out;
  std::size_t plain = 0;  // 還沒接上去的一般文字從這裡開始
  for (std::size_t open = all.find('{'); open != all.npos; open = all.find('{', open + 1)) {
    const std::size_t close = all.find('}', open);
    if (close == all.npos) break;
    const auto id = all.substr(open + 1, close - open - 1);
    const auto it = std::find_if(actions().begin(), actions().end(), [&](const Info& a) { return id == a.id; });
    if (it == actions().end()) continue;
    out = joinText(joinText(std::move(out), all.substr(plain, open - plain)), label(it->action));
    plain = close + 1;
  }
  return joinText(std::move(out), all.substr(plain));
}

// ───────────────────────── 存檔 ─────────────────────────

KeyBindings::Saved KeyBindings::save() const {
  Saved out;
  for (const Info& i : actions()) out.emplace_back(i.id, of(i.action)[0].id() + " " + of(i.action)[1].id());
  return out;
}

void KeyBindings::load(const Saved& saved) {
  std::vector<GameAction> order;  // 玩家設定過的排前面，搶到同一顆鍵時以它們為準
  std::array<std::optional<Triggers>, static_cast<std::size_t>(GameAction::Count)> chosen;
  for (const auto& [id, keys] : saved) {
    const auto it = std::find_if(actions().begin(), actions().end(), [&key = id](const Info& a) { return key == a.id; });
    if (it == actions().end()) continue;
    Triggers triggers;
    std::istringstream words(keys);
    std::string word;
    bool readable = false;
    for (std::size_t i = 0; i < triggers.size() && words >> word; i++) {
      const auto t = Trigger::fromId(word);
      readable = t && (t->empty() || allowed(*t));
      if (!readable) break;
      triggers[i] = *t;
    }
    if (!readable) continue;
    auto& slot = chosen[static_cast<std::size_t>(it->action)];
    if (!slot) order.push_back(it->action);
    slot = triggers;
  }
  for (const Info& i : actions())
    if (!chosen[static_cast<std::size_t>(i.action)]) order.push_back(i.action);

  std::vector<Trigger> used;
  for (const GameAction a : order) {
    Triggers t = chosen[static_cast<std::size_t>(a)].value_or(info(a).defaults);
    for (Trigger& one : t) {
      if (!one) continue;
      if (std::find(used.begin(), used.end(), one) != used.end()) one = {};
      else used.push_back(one);
    }
    at(a) = t;
  }
}

}  // namespace fy
