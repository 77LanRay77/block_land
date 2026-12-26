// 方嶼 — 搬動物品的畫面：共用的基底、木箱、發射器與陶窯（背包與木工台在 CraftingScreens.h）
#pragma once

#include "game/Level.h"
#include "ui/Screen.h"

namespace fy {

// 共用的部分：玩家的格子、用滑鼠抓著的物品、各種搬移方式
class ContainerScreen : public Screen {
 public:
  using Screen::Screen;
  void draw(Ui& ui) final;
  void onClosed() override;
  bool pausesLevel() const override { return false; }  // 打開背包時世界不會停下來
  double blur() const override { return .7; }

 protected:
  static constexpr double kCell = 54, kGap = 5;
  static constexpr int kColumns = 8;
  static constexpr double gridWidth(int columns = kColumns) { return columns * (kCell + kGap) - kGap; }
  static constexpr double gridHeight(int rows) { return rows * (kCell + kGap) - kGap; }
  static constexpr double kBackpackHeight = 4 * kCell + 2 * kGap + 14;

  struct SlotRules {
    bool takeOnly = false;                          // 只能拿、不能放（陶窯成品）
    std::function<bool(const Item&)> accepts = {};  // 可以放進來的物品；空的代表什麼都行
    std::optional<Symbol> placeholder = {};
    const Item* ghost = nullptr;                    // 空格裡提示該放什麼
    bool wrong = false;                             // 這一格和示範的擺法不同
  };

  // ── 由子類別決定 ──
  virtual void drawContents(Ui& ui) = 0;
  virtual void quickMove(Inventory& from, int index) = 0;  // Shift＋左鍵：直接送到另一邊
  virtual bool stillValid() const { return true; }         // 木箱被拆掉、走得太遠時自動關閉

  Player& player() const;
  Level& level() const;
  bool within(BlockPos p) const;  // 玩家還在旁邊
  void panel(Ui& ui, const Rect& r);
  void slot(Ui& ui, const Rect& r, Inventory& items, int index) { slot(ui, r, items, index, SlotRules{}); }
  void slot(Ui& ui, const Rect& r, Inventory& items, int index, const SlotRules& rules);
  void grid(Ui& ui, double x, double y, Inventory& items, int first, int last, int columns = kColumns);
  void drawBackpack(Ui& ui, const Rect& at);  // 24 格背包、8 格快捷欄，左邊再掛一格副手
  void sortButton(Ui& ui, const Rect& r, Inventory& items, int first, int last);
  // 送進目標的 [first, last) 格；放不下的留在原處
  static void moveInto(Inventory& from, int index, Inventory& to, int first, int last);
  void moveWithinBackpack(int index);         // 在背包與快捷欄之間來回

  ItemStack cursor_;  // 滑鼠抓著的物品

 private:
  // 按著滑鼠劃過好幾格：左鍵把手上的東西平均分開，右鍵每格放一個
  struct Spread {
    struct Share {
      Inventory* items;
      int index;
      int given;  // 這次拖曳放了多少進去，重新平分時只收回這些
    };
    MouseButton button;
    const Item* item;
    std::vector<Share> shares;
  };

  void leftClick(ItemStack& s, const SlotRules& rules);
  void rightClick(ItemStack& s, const SlotRules& rules);
  void swapWith(ItemStack& s, ItemStack& other, const SlotRules& rules);  // 用按鍵和快捷欄或副手對調
  void drawOffhand(Ui& ui, const Rect& hotbar);
  void gather(Inventory& items);              // 連按兩下：把同類物品收在一起
  void throwAway(ItemStack& s, bool all);     // 丟到地上
  bool crossed(const Vec2& mouse, const Rect& r) const;  // 滑鼠從上一幀到現在有沒有經過這裡
  void spreadInto(Ui& ui, Inventory& items, int index, const SlotRules& rules);
  void shareEvenly();

  bool overPanel_ = false;
  double clickTime_ = -1;
  std::pair<const Inventory*, int> lastClick_{nullptr, -1};
  std::optional<Spread> spread_;
  Vec2 lastMouse_;
};

// 單純存放東西的設施：上半部是它的格子，下半部是背包
class StorageScreen : public ContainerScreen {
 public:
  StorageScreen(Game& game, BlockPos pos) : ContainerScreen(game), pos_(pos) {}

 protected:
  virtual Inventory& storage() const = 0;
  void quickMove(Inventory& from, int index) override;
  // 面板、標題與背包都畫好；回傳標題列剩下的空間，以及三排格子的範圍
  struct Areas {
    Rect head, slots;
  };
  Areas drawFrame(Ui& ui, const std::string& title);
  BlockPos pos_;
};

class ChestScreen : public StorageScreen {
 public:
  using StorageScreen::StorageScreen;
  void onClosed() override;

 protected:
  Inventory& storage() const override { return level().chestAt(pos_).items(); }
  void drawContents(Ui& ui) override;
  bool stillValid() const override;
};

class DispenserScreen : public StorageScreen {
 public:
  using StorageScreen::StorageScreen;

 protected:
  Inventory& storage() const override { return level().dispenserAt(pos_).items(); }
  void drawContents(Ui& ui) override;
  bool stillValid() const override;
};

class KilnScreen : public ContainerScreen {
 public:
  KilnScreen(Game& game, BlockPos pos) : ContainerScreen(game), pos_(pos) {}

 protected:
  void drawContents(Ui& ui) override;
  void quickMove(Inventory& from, int index) override;
  bool stillValid() const override;

 private:
  BlockPos pos_;
};

}  // namespace fy
