// 方嶼 — 選單類畫面：標題、暫停、設定、說明、手記與倒下
#pragma once

#include "ui/Screen.h"

namespace fy {

class Level;

class TitleScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
  void onEscape() override {}
  double blur() const override { return 0; }
  double dim() const override { return 0; }

 private:
  void drawLogo(Ui& ui, double x, double y);
  double age_ = 0;
};

class PauseScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
};

class SettingsScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
  void onClosed() override;

 private:
  int tab_ = 0;
};

class HelpScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;

 private:
  void drawControls(Ui& ui, Rect area);
  void drawMachines(Ui& ui, Rect area);

  int tab_ = 0;
};

class JournalScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
};

class DeathScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) override;
  void onEscape() override {}  // 一定要選擇
  bool pausesLevel() const override { return false; }
  double blur() const override { return .8; }
  double dim() const override { return .5; }

 private:
  double age_ = 0;
};

class MessageScreen : public Screen {
 public:
  MessageScreen(Game& game, std::string title, std::string detail) : Screen(game), title_(std::move(title)), detail_(std::move(detail)) {}
  void draw(Ui& ui) override;

 private:
  std::string title_, detail_;
};

// 進入世界前的載入畫面
void drawLoading(Ui& ui, const Level& level, int radius);

}  // namespace fy
