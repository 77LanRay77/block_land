// 方嶼 — 可以合成的畫面：背包（2×2）與木工台（3×3）
#pragma once

#include "item/CraftingGrid.h"
#include "item/Recipe.h"
#include "ui/screens/ContainerScreens.h"

namespace fy {

// 左邊是背包，右邊是合成格與配方清單。
// 材料可以自己擺，也可以點配方自動鋪好；材料不夠時，格子裡會示範擺法。
class CraftingScreen : public ContainerScreen {
 public:
  void onClosed() override;  // 格子裡的材料收回背包

 protected:
  CraftingScreen(Game& game, int gridSize, std::string title) : ContainerScreen(game), grid_(gridSize), title_(std::move(title)) {}

  void drawContents(Ui& ui) final;
  void quickMove(Inventory& from, int index) override;
  // ── 由子類別決定 ──
  virtual void drawRight(Ui& ui, const Rect& area) { drawCrafting(ui, area); }
  virtual std::string guideNote() const = 0;     // 配方清單下方的提示
  virtual std::string buildingNote() const = 0;  // 建造模式的說明

  void drawTabs(Ui& ui, const Rect& area);
  bool shows(const Item& item) const;  // 屬於目前選的分類

 private:
  void drawTraveler(Ui& ui, Rect area);  // 身體狀況與目前的目標
  void drawCrafting(Ui& ui, Rect area);
  void drawBench(Ui& ui, const Rect& area);    // 合成格與成品
  void drawProduct(Ui& ui, const Rect& r);
  void drawGuide(Ui& ui, Rect area);           // 配方清單
  int craftAll(const Recipe& recipe);          // 一直做到材料用完或背包放不下
  void collect();                              // 把格子清空
  void choose(Ui& ui, const Recipe& recipe);   // 點了清單裡的配方
  std::string recipeNote(const Recipe& recipe) const;  // 點下去會發生什麼事
  int have(const Ingredient& need) const;      // 背包、格子與手上總共有幾份
  bool canCraft(const Recipe& recipe) const;
  const Item& hint(const Ui& ui, const Ingredient& need) const;  // 示範時優先顯示手邊有的那一種

  CraftingGrid grid_;
  std::string title_;
  const Recipe* demo_ = nullptr;  // 材料不夠、正在示範擺法的配方
  int tab_ = 0;
  bool onlyReady_ = false;
};

class InventoryScreen final : public CraftingScreen {
 public:
  explicit InventoryScreen(Game& game) : CraftingScreen(game, 2, "徒手製作") {}

 protected:
  void drawRight(Ui& ui, const Rect& area) override;  // 建造模式改成所有物品任意取用
  std::string guideNote() const override { return "點配方就會鋪好材料；對木工台按{use}，就有 3×3 的格子"; }
  std::string buildingNote() const override { return "建造模式：材料用不完。從右邊挑選物品放進快捷欄，連按兩下{jump}就能飛行，按{pick}可以直接選取指著的方塊。"; }

 private:
  void drawPalette(Ui& ui, Rect area);
  std::string search_;
};

class WorkbenchScreen final : public CraftingScreen {
 public:
  WorkbenchScreen(Game& game, BlockPos pos) : CraftingScreen(game, 3, "木工台"), pos_(pos) {}

 protected:
  bool stillValid() const override;
  std::string guideNote() const override { return "點配方就會鋪好材料；自己擺時，左鍵拖曳平均分，右鍵放一個"; }
  std::string buildingNote() const override { return "建造模式也可以合成，會用掉格子裡的材料。缺什麼就先打開背包（{inventory}），從「所有物品」裡拿一疊。"; }

 private:
  BlockPos pos_;
};

}  // namespace fy
