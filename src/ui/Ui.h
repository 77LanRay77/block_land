// 方嶼 — 介面工具箱：按鈕、滑桿、輸入框、物品格與提示框
//
// 採用「即時模式」：畫面每幀直接呼叫 button() 之類的函式，
// 同時完成繪製與互動，不需要另外維護一棵控制項的樹。
#pragma once

#include <functional>
#include <optional>
#include <unordered_map>

#include "audio/AudioEngine.h"
#include "game/KeyBindings.h"
#include "item/Inventory.h"
#include "item/Recipe.h"
#include "ui/UiRenderer.h"

namespace fy {

namespace theme {
inline constexpr Color ink = 0x0f2a2c, deep = 0x081a1c, paper = 0xf3ead6, red = 0xc8412b, jade = 0x3fb58a, gold = 0xf0bd4f, muted = 0xa9b8b2;
}

enum class ButtonStyle : u8 { Normal, Primary, Danger, Quiet };

class Ui {
 public:
  Ui(UiRenderer& renderer, AudioEngine& audio, const KeyBindings& keys) : draw_(renderer), audio_(audio), keys_(keys) {}

  void begin(const Window& window, const Input& input, double dt, double userScale);
  void end();
  UiRenderer& draw() { return draw_; }

  // ── 輸入 ──
  void setActive(bool on) { active_ = on; }  // 被上層畫面蓋住時只畫、不反應
  bool active() const { return active_; }
  const Input& input() const { return *input_; }
  Vec2 mouse() const { return mouse_; }
  bool hovered(const Rect& r) const { return active_ && r.contains(mouse_) && clip_.contains(mouse_); }
  bool clicked(const Rect& r) const { return hovered(r) && input_->pressed(MouseButton::Left); }
  bool shift() const { return input_->held(Key::Shift); }
  double time() const { return time_; }
  double dt() const { return dt_; }
  // 正在輸入文字時，組字視窗應該出現的位置（介面點）
  const std::optional<Vec2>& caret() const { return caret_; }
  void click() { audio_.play(Sound::Click, {.7}); }
  AudioEngine& audio() { return audio_; }

  // ── 玩家設定的按鍵 ──
  const KeyBindings& keys() const { return keys_; }
  // 選單裡也通用的動作（關閉背包、丟出物品…）。打字時要讓路；滑鼠左右鍵在選單裡另有用途，不算在內
  bool pressed(GameAction a) const { return shortcut(a, &Trigger::pressed); }
  bool pressedOrRepeated(GameAction a) const { return shortcut(a, &Trigger::pressedOrRepeated); }
  std::string explain(const std::string& s) const { return keys_.explain(s); }  // 把 {jump} 換成實際的按鍵名稱

  // ── 文字 ──
  void text(const std::string& s, double x, double y, const TextStyle& style = {}) { draw_.text(s, x, y, style); }
  void heading(const std::string& s, const Rect& r);        // 面板標題，左側有朱紅色印記
  void label(const std::string& s, double x, double y);     // 小標籤
  double keyCap(const std::string& keys, double x, double cy);  // 畫一顆鍵帽，回傳寬度
  double keyCapWidth(const std::string& keys) const;

  // ── 控制項 ──
  void panel(const Rect& r);
  bool button(const std::string& label, const Rect& r, ButtonStyle style = ButtonStyle::Normal, bool enabled = true);
  bool symbolButton(Symbol s, const Rect& r, const std::string& tip, bool enabled = true);
  bool tab(const std::string& label, const Rect& r, bool selected);
  bool toggle(const std::string& label, const Rect& r, bool& value);
  bool slider(const std::string& label, const Rect& r, double& value, double low, double high, double step, const std::function<std::string(double)>& format);
  bool choice(const std::string& label, const Rect& r, int& index, const std::vector<std::string>& options);
  // 回傳是否按下 Enter
  bool textField(const std::string& id, const Rect& r, std::string& value, const std::string& placeholder, int maxChars);
  void focus(const std::string& id) { focused_ = id; }
  bool typing() const { return !focused_.empty(); }  // 正在輸入文字時，快速鍵要讓路
  void bar(const Rect& r, double portion, const Color& color, const Color& back = {0, 0, 0, .45});

  // 捲動區：回傳內容的左上角位置；結束時呼叫 endScroll
  Rect beginScroll(const std::string& id, const Rect& area, double contentHeight);
  void endScroll();

  // ── 物品 ──
  struct SlotLook {
    bool selected = false;
    bool dimmed = false;                 // 還做不出來的配方
    bool ready = false;                  // 材料齊全的配方
    bool wrong = false;                  // 和示範的擺法不一樣
    const Item* ghost = nullptr;         // 空格裡淡淡地顯示該放什麼
    std::optional<Symbol> placeholder = {};
  };
  // 畫出一格並回傳滑鼠是否在上面
  bool slot(const Rect& r, const ItemStack& stack, const SlotLook& look);
  bool slot(const Rect& r, const ItemStack& stack) { return slot(r, stack, SlotLook{}); }
  void stack(const Rect& r, const ItemStack& stack, bool dimmed = false);  // 只有圖示、數量與耐久
  void itemTip(const Item& item, const ItemStack* stack = nullptr);
  // 配方的擺法與材料；have 回答手邊有多少份，note 是額外的提醒
  void recipeTip(const Recipe& recipe, const std::function<int(const Ingredient&)>& have, const std::string& note = {});
  const Item& sample(const Ingredient& ingredient) const;  // 有替代材料時，隨時間輪流顯示
  void tip(const std::string& title, const std::string& detail = {});
  void setCursorStack(const ItemStack& s) { cursor_ = s; }  // 滑鼠抓著的物品，最後才畫

 private:
  struct TipLine {
    std::string text;
    Color color = theme::paper;
    double size = 14;
    FontWeight weight = FontWeight::Regular;
    const Item* icon = nullptr;
    const Recipe* layout = nullptr;  // 畫出這張配方的擺法
  };
  bool shortcut(GameAction a, bool (Trigger::*test)(const Input&) const) const;
  double ease(const std::string& id, bool on, double speed = 14);  // 平滑的 0–1 狀態
  void drawTip();
  void drawLayout(const Recipe& recipe, double x, double y);

  UiRenderer& draw_;
  AudioEngine& audio_;
  const KeyBindings& keys_;
  const Input* input_ = nullptr;
  const Window* window_ = nullptr;
  Vec2 mouse_;
  double wheel_ = 0;
  Rect clip_;
  std::vector<Rect> clips_;
  double dt_ = 0, time_ = 0;
  bool active_ = true;
  std::unordered_map<std::string, double> eased_;
  std::unordered_map<std::string, double> scroll_, scrollTarget_;
  std::string dragging_, focused_;
  bool focusDrawn_ = false;  // 輸入框還在畫面上；消失後就取消焦點
  std::size_t caretAt_ = 0;
  double blink_ = 0;
  std::optional<Vec2> caret_;
  std::vector<TipLine> tip_;
  ItemStack cursor_;
};

}  // namespace fy
