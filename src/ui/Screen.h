// 方嶼 — 畫面的基底類別：開始畫面、背包、設定…都是一個 Screen
#pragma once

#include "ui/Ui.h"

namespace fy {

class Game;

class Screen {
 public:
  explicit Screen(Game& game) : game_(game) {}
  virtual ~Screen() = default;
  Screen(const Screen&) = delete;
  Screen& operator=(const Screen&) = delete;

  virtual void draw(Ui& ui) = 0;             // 繪製並處理互動
  virtual void onEscape() { close(); }       // 按下 Esc
  virtual void onClosed() {}                 // 即將移除
  virtual bool grabsKeys() const { return false; }  // 正在等玩家選按鍵，截圖之類的快速鍵先不要作用
  virtual bool pausesLevel() const { return true; }
  virtual double blur() const { return 1; }  // 背後世界的模糊程度
  virtual double dim() const { return .3; }  // 背後變暗多少
  virtual bool showsHud() const { return false; }

  void close() { closed_ = true; }
  bool closed() const { return closed_; }

 protected:
  Game& game_;

 private:
  bool closed_ = false;
};

}  // namespace fy
