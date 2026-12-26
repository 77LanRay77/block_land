// 方嶼 — 更改按鍵：列出所有動作，點一下再按新的鍵就換好了
#pragma once

#include "game/KeyBindings.h"
#include "ui/Screen.h"

namespace fy {

class KeyBindingScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
  void onEscape() override;  // 正在等按鍵時只取消等待
  void onClosed() override;
  bool grabsKeys() const override { return waiting_.has_value(); }

 private:
  struct Cell {
    GameAction action;
    int which;  // 0 主要、1 備用
    bool operator==(const Cell&) const = default;
  };

  KeyBindings& keys() const;
  bool listen(Ui& ui);  // 等玩家按下新的鍵；換好了就回傳 true
  void drawGroup(Ui& ui, Rect& column, KeyBindings::Group group, const char* title);
  void drawHotbar(Ui& ui, Rect area);
  void drawKey(Ui& ui, const Rect& r, const Cell& cell);
  void say(std::string message, bool warning = false);

  std::optional<Cell> waiting_;
  Rect waitingArea_;  // 正在等按鍵的那一格
  std::string message_;
  bool warning_ = false;
};

}  // namespace fy
