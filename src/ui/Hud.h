// 方嶼 — 遊戲中的資訊：快捷欄、生命、羅盤、任務與通知
#pragma once

#include <deque>

#include "game/Level.h"
#include "ui/Ui.h"

namespace fy {

class Hud {
 public:
  // ── 關卡傳來的消息 ──
  void toast(const std::string& title, const std::string& detail, const Item* icon);
  void hint(const std::string& text);
  void banner(const std::string& title, const std::string& detail);
  void gained(const Item& item, int count);
  void teachControls() { lessonAge_ = 0; }  // 第一次進入世界時，在快捷欄上方列出基本操作
  void reset() { *this = Hud(); }

  void update(const Level& level, double dt);
  void draw(Ui& ui, Level& level, bool firstPerson);
  void drawToasts(Ui& ui, bool inMenu);  // 打開選單時改放在正上方，不擋住面板

 private:
  struct Toast {
    std::string title, detail;
    const Item* icon;
    double age = 0;
  };
  struct Gain {
    const Item* item;
    int count;
    double age = 0;
  };

  void drawCrosshair(Ui& ui, const Player& p) const;
  void drawHotbar(Ui& ui, const Player& p);
  void drawVitals(Ui& ui, const Player& p, const Rect& bar);
  void drawCompass(Ui& ui, Level& level) const;
  void drawClock(Ui& ui, const Level& level) const;
  void drawQuest(Ui& ui, Level& level);
  void drawGains(Ui& ui) const;
  void drawBanner(Ui& ui) const;
  void drawLesson(Ui& ui, bool building) const;

  std::deque<Toast> toasts_;
  std::vector<Gain> gains_;
  std::string hint_, bannerTitle_, bannerDetail_;
  double hintAge_ = 99, bannerAge_ = 99, lessonAge_ = 99;
  const Item* lastHeld_ = nullptr;
  int lastSlot_ = -1;
  double nameAge_ = 99, slide_ = 0;
  double health_ = 20, satiety_ = 20, questAge_ = 0;
  int questStep_ = -1;
  double time_ = 0;
};

// 時刻的說法，例如「清晨」「黃昏」
const char* partOfDay(double time);

}  // namespace fy
