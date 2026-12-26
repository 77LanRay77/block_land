// 方嶼 — 選擇與建立世界
#pragma once

#include "game/SaveManager.h"
#include "ui/Screen.h"

namespace fy {

class WorldSelectScreen : public Screen {
 public:
  explicit WorldSelectScreen(Game& game);
  void draw(Ui& ui) override;
  void onEscape() override;

 private:
  struct Entry {
    WorldInfo info;
    GlTexture preview;  // 沒有縮圖時為空
  };
  void reload();
  void drawCard(Ui& ui, const Rect& r, const Entry& e);

  std::vector<Entry> entries_;
  std::string doomed_;  // 等待確認刪除的世界
};

class CreateWorldScreen : public Screen {
 public:
  explicit CreateWorldScreen(Game& game);
  void draw(Ui& ui) override;

 private:
  std::string name_, seed_;
  bool building_ = false, monsters_ = true;
};

}  // namespace fy
