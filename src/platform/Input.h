// 方嶼 — 輸入狀態：鍵盤、滑鼠與文字
#pragma once

#include <array>
#include <string>

#include "core/Math.h"
#include "platform/WheelNotches.h"

namespace fy {

// 依實體位置而非字元，切換到注音輸入法時 WASD 也照常運作
enum class Key : u8 {
  None,
  A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
  Space, Enter, Escape, Tab, Backspace, Delete, Shift, Control, Option, Command,
  Left, Right, Up, Down, Home, End,
  F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
  Comma, Period, Slash, Semicolon, Quote, LeftBracket, RightBracket, Backslash, Minus, Equal, Grave,
  Count
};

enum class MouseButton : u8 { Left, Right, Middle, Side1, Side2, Count };

class Input {
 public:
  static constexpr double kPointsPerNotch = 60;  // 一般滾輪滾一格，清單捲動多遠

  // ── 由視窗寫入 ──
  void beginFrame() {  // 清除只在單一幀有效的狀態
    pressed_.fill(false);
    released_.fill(false);
    clicked_.fill(false);
    unclicked_.fill(false);
    repeated_.fill(false);
    delta_ = {};
    wheel_ = 0;
    notches_ = 0;
    text_.clear();
  }
  void keyDown(Key k, bool repeat = false) {
    const auto i = static_cast<std::size_t>(k);
    if (repeat) {
      repeated_[i] = true;
      return;
    }
    // 不是連續重複就一定是新的一次按下；即使上次的放開事件遺失了也要算數
    pressed_[i] = held_[i] = true;
  }
  void keyUp(Key k) {
    const auto i = static_cast<std::size_t>(k);
    if (held_[i]) released_[i] = true;
    held_[i] = false;
  }
  void buttonDown(MouseButton b) {
    const auto i = static_cast<std::size_t>(b);
    clicked_[i] = true;
    down_[i] = true;
  }
  void buttonUp(MouseButton b) {
    const auto i = static_cast<std::size_t>(b);
    if (down_[i]) unclicked_[i] = true;
    down_[i] = false;
  }
  void moveTo(double x, double y) { mouse_ = {x, y}; }
  void moveBy(double dx, double dy) {
    delta_.x += dx;
    delta_.y += dy;
  }
  void scroll(WheelNotches::Source source, double distance, double now) {
    notches_ += gauge_.feed(source, distance, now);
    wheel_ += source == WheelNotches::Source::Wheel ? distance * kPointsPerNotch : distance;
  }
  void type(const std::string& utf8) { text_ += utf8; }
  void setComposition(std::string utf8) { composition_ = std::move(utf8); }
  void releaseAll() {  // 視窗失去焦點時，避免按鍵卡住
    for (std::size_t i = 0; i < held_.size(); i++)
      if (held_[i]) keyUp(static_cast<Key>(i));
    for (std::size_t i = 0; i < down_.size(); i++)
      if (down_[i]) buttonUp(static_cast<MouseButton>(i));
  }

  // ── 由遊戲讀取 ──
  bool held(Key k) const { return held_[static_cast<std::size_t>(k)]; }
  bool pressed(Key k) const { return pressed_[static_cast<std::size_t>(k)]; }
  bool released(Key k) const { return released_[static_cast<std::size_t>(k)]; }
  bool pressedOrRepeated(Key k) const { return pressed(k) || repeated_[static_cast<std::size_t>(k)]; }
  bool held(MouseButton b) const { return down_[static_cast<std::size_t>(b)]; }
  bool pressed(MouseButton b) const { return clicked_[static_cast<std::size_t>(b)]; }
  bool released(MouseButton b) const { return unclicked_[static_cast<std::size_t>(b)]; }
  Vec2 mouse() const { return mouse_; }       // 單位為點，左上角為原點
  Vec2 mouseDelta() const { return delta_; }  // 滑鼠鎖定時用來轉動視角
  double wheel() const { return wheel_; }     // 清單該捲動多遠（點），往上為正
  int notches() const { return notches_; }    // 滾輪滾了幾格，往上為正
  const WheelNotches& wheelGauge() const { return gauge_; }
  const std::string& text() const { return text_; }
  const std::string& composition() const { return composition_; }  // 輸入法組字中的文字
  void consume(Key k) { pressed_[static_cast<std::size_t>(k)] = false; }
  void consume(MouseButton b) { clicked_[static_cast<std::size_t>(b)] = false; }

 private:
  template <class E> using Flags = std::array<bool, static_cast<std::size_t>(E::Count)>;
  Flags<Key> held_{}, pressed_{}, released_{}, repeated_{};
  Flags<MouseButton> down_{}, clicked_{}, unclicked_{};
  Vec2 mouse_, delta_;
  double wheel_ = 0;
  int notches_ = 0;
  WheelNotches gauge_;
  std::string text_, composition_;
};

}  // namespace fy
