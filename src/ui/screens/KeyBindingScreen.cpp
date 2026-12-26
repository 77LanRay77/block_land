#include "ui/screens/KeyBindingScreen.h"

#include "game/Game.h"

namespace fy {

using theme::gold, theme::muted, theme::paper, theme::red;

namespace {

constexpr double kKeyWidth = 118, kKeyGap = 6, kResetWidth = 52, kRow = 32;
constexpr Color kAlarm = 0xf0826a;

}  // namespace

KeyBindings& KeyBindingScreen::keys() const { return game_.settings().keys; }

void KeyBindingScreen::say(std::string message, bool warning) {
  message_ = std::move(message);
  warning_ = warning;
}

void KeyBindingScreen::onEscape() {
  if (!waiting_) return close();
  waiting_.reset();
  say({});
}

void KeyBindingScreen::onClosed() { game_.storeSettings(); }

// ───────────────────────── 換成新的鍵 ─────────────────────────

bool KeyBindingScreen::listen(Ui& ui) {
  const Input& in = ui.input();
  if (in.pressed(Key::Command)) say("Command 是系統快速鍵在用的，請換一顆鍵", true);
  if (in.pressed(Key::None)) say("這顆鍵沒辦法使用，請換一顆", true);
  if (in.held(Key::Command)) return false;  // 系統的組合鍵，例如螢幕截圖
  const Trigger chosen = Trigger::justPressed(in);
  if (!KeyBindings::allowed(chosen)) return false;

  const auto [action, which] = *waiting_;
  if (chosen.pointing() && !ui.hovered(waitingArea_)) {  // 點到別的地方，代表不想改這一格了
    waiting_.reset();
    say({});
    return false;
  }
  const Trigger before = keys().of(action)[static_cast<std::size_t>(which)];
  const auto other = keys().assign(action, which, chosen);
  waiting_.reset();
  ui.click();
  auto quoted = [](GameAction a) { return "「" + std::string(KeyBindings::info(a).name) + "」"; };
  if (!other) say(joinText(quoted(action) + "改成", chosen.name()));
  else if (before) say(joinText(chosen.name(), "原本是") + quoted(*other) + "，兩邊已經對調");
  else if (keys().bound(*other)) say(joinText(chosen.name(), "原本是") + quoted(*other) + "，現在改給" + quoted(action));
  else say(joinText(chosen.name(), "被拿走後，") + quoted(*other) + "就沒有按鍵了，記得幫它選一顆", true);
  return true;
}

// ───────────────────────── 繪製 ─────────────────────────

void KeyBindingScreen::draw(Ui& ui) {
  if (waiting_ && listen(ui)) ui.setActive(false);  // 這一下是在選鍵，別又當成點了格子
  UiRenderer& d = ui.draw();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 1060, 688);
  ui.panel(panel);
  Rect r = panel.inset(40, 30);
  Rect head = r.cutTop(34, 14);
  ui.heading("更改按鍵", head);
  if (ui.button("全部恢復預設", head.cutRight(150), ButtonStyle::Quiet, !keys().isDefault())) {
    keys().reset();
    say("所有按鍵都恢復成預設了");
  }

  const Rect foot = r.cutBottom(46, 14);
  if (ui.button("完成", {foot.right() - 190, foot.y, 190, foot.h}, ButtonStyle::Primary)) close();
  const std::string help = waiting_ ? "按下想用的鍵；要用滑鼠按鍵的話，就在這一格上面按。按 Esc 取消" : "點一下要改的鍵，再按下新的鍵；點右鍵可以清除";
  ui.text(message_.empty() ? help : message_, foot.x, foot.cy(), {.size = 15, .color = message_.empty() ? muted : warning_ ? kAlarm : gold});

  drawHotbar(ui, r.cutBottom(62, 10));
  Rect left = r.cutLeft((r.w - 48) / 2, 48), right = r;
  using enum KeyBindings::Group;
  drawGroup(ui, left, Move, "移動");
  drawGroup(ui, left, Act, "動作");
  drawGroup(ui, right, Menu, "介面");
  drawGroup(ui, right, Look, "用鍵盤轉動視角");
}

void KeyBindingScreen::drawGroup(Ui& ui, Rect& column, KeyBindings::Group group, const char* title) {
  auto cellOf = [](const Rect& row, int which) { return Rect{row.right() - kResetWidth - 8 - (2 - which) * kKeyWidth - (1 - which) * kKeyGap, row.y + 2, kKeyWidth, row.h - 4}; };
  const Rect head = column.cutTop(26, 2);
  ui.text(title, head.x, head.cy(), {.size = 14, .color = gold, .weight = FontWeight::Medium, .spacing = 2});
  for (int i = 0; i < KeyBindings::kPerAction; i++) ui.text(i ? "備用" : "主要", cellOf(head, i).cx(), head.cy(), {.size = 12, .color = muted.withAlpha(.8), .align = Align::Center, .spacing = 1});
  for (const KeyBindings::Info& info : KeyBindings::actions()) {
    if (info.group != group) continue;
    const Rect row = column.cutTop(kRow);
    ui.text(info.name, row.x, row.cy(), {.size = 15, .color = keys().bound(info.action) ? paper : kAlarm});
    for (int i = 0; i < KeyBindings::kPerAction; i++) drawKey(ui, cellOf(row, i), {info.action, i});
    if (keys().isDefault(info.action)) continue;
    if (ui.button("還原", {row.right() - kResetWidth, row.y + 3, kResetWidth, row.h - 6}, ButtonStyle::Quiet)) {
      keys().reset(info.action);
      say("「" + std::string(info.name) + "」恢復成預設了");
    }
  }
  column.cutTop(10);
}

// 快捷欄排成一列，和遊戲裡看到的樣子一樣
void KeyBindingScreen::drawHotbar(Ui& ui, Rect area) {
  const Rect head = area.cutTop(24, 4);
  ui.text("快捷欄（第 1 到第 8 格）", head.x, head.cy(), {.size = 14, .color = gold, .weight = FontWeight::Medium, .spacing = 2});
  constexpr int n = Player::kHotbar;
  const double w = (area.w - (n - 1) * kKeyGap) / n;
  for (int i = 0; i < n; i++) drawKey(ui, {area.x + i * (w + kKeyGap), area.y, w, area.h}, {slotAction(i), 0});
}

void KeyBindingScreen::drawKey(Ui& ui, const Rect& r, const Cell& cell) {
  UiRenderer& d = ui.draw();
  const Trigger& trigger = keys().of(cell.action)[static_cast<std::size_t>(cell.which)];
  const bool waiting = waiting_ == cell, over = ui.hovered(r), missing = cell.which == 0 && !keys().bound(cell.action);
  const double pulse = .5 + .5 * std::sin(ui.time() * 6);
  d.fill(r, waiting ? gold.withAlpha(.14 + .16 * pulse) : trigger ? Color(0x2a5255, over ? 1 : .75) : Color(0, 0, 0, over ? .42 : .25), 4);
  d.border(r, waiting ? gold : missing ? kAlarm.withAlpha(.8) : paper.withAlpha(over ? .7 : trigger ? .28 : .1), waiting ? 2 : 1.2, 4);
  const std::string words = waiting ? "按下新的鍵…" : trigger ? trigger.name() : missing ? "未設定" : "—";
  ui.text(words, r.cx(), r.cy(), {.size = 14, .color = waiting ? gold : missing ? kAlarm : trigger ? paper : muted.withAlpha(.5), .weight = FontWeight::Medium, .align = Align::Center});
  if (waiting) waitingArea_ = r;
  if (ui.clicked(r)) {
    waiting_ = cell;
    waitingArea_ = r;
    say({});
    ui.click();
  } else if (over && trigger && ui.input().pressed(MouseButton::Right)) {
    const std::string name = trigger.name();
    keys().clear(cell.action, cell.which);
    const bool none = !keys().bound(cell.action);
    say("「" + std::string(KeyBindings::info(cell.action).name) + (none ? "」現在沒有按鍵了" : joinText("」不再使用", name)), none);
    ui.click();
  }
}

}  // namespace fy
