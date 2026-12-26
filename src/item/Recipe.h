// 方嶼 — 合成與燒製配方
//
// 合成時把材料擺進格子，每一格用掉一份。怎麼擺才算數由子類別的 compare 決定：
// ShapedRecipe 要擺出指定的形狀，ShapelessRecipe 只要材料齊了就好。
#pragma once

#include <array>
#include <memory>

#include "item/CraftingGrid.h"
#include "item/Item.h"

namespace fy {

// 材料：指定物品，或「任一種原木」這類群組
class Ingredient {
 public:
  explicit Ingredient(const Item& item) : options_{&item}, name_(item.name()) {}
  Ingredient(std::string groupName, std::vector<const Item*> options) : options_(std::move(options)), name_(std::move(groupName)) {}

  bool accepts(const Item& item) const { return std::find(options_.begin(), options_.end(), &item) != options_.end(); }
  const std::vector<const Item*>& options() const { return options_; }
  const std::string& name() const { return name_; }

 private:
  std::vector<const Item*> options_;
  std::string name_;
};

class Recipe {
 public:
  struct Need {
    Ingredient ingredient;
    int count;  // 總共要放幾格
  };
  struct Cell {
    const Ingredient* missing = nullptr;  // 這一格還要放什麼
    bool wrong = false;                   // 這一格放錯了
  };
  using Cells = std::array<Cell, CraftingGrid::kMaxCells>;

  virtual ~Recipe() = default;
  Recipe(const Recipe&) = delete;
  Recipe& operator=(const Recipe&) = delete;

  // 玩家擺的東西離完成還差哪些；擺法不只一種時，配合已經擺好的位置
  virtual Cells compare(const CraftingGrid& grid) const = 0;
  virtual bool shapeless() const = 0;
  bool matches(const CraftingGrid& grid) const;  // 不多不少，全部擺對

  const ItemStack& output() const { return output_; }
  const ItemStack& leftover() const { return leftover_; }  // 用完後還回來的容器
  const std::vector<Need>& needs() const { return needs_; }

  // ── 示範的擺法 ──
  int width() const { return width_; }
  int height() const { return height_; }
  bool fits(int gridSize) const { return width_ <= gridSize && height_ <= gridSize; }  // 2×2 擺得下的，徒手就能做
  const Ingredient* at(int x, int y) const;  // 這一格要放什麼；留空或超出範圍時是 nullptr

 protected:
  Recipe(ItemStack output, int width, const std::vector<std::optional<Ingredient>>& cells);

 private:
  friend class RecipeBook;
  ItemStack output_, leftover_;
  int width_, height_;
  std::vector<Need> needs_;
  std::vector<int> cells_;  // 每格對應到 needs_ 的第幾項，−1 代表留空
  int parts_ = 0;           // 總共要放幾樣東西
};

// 要照著形狀擺；擺在格子的哪個角落都行，左右相反也可以
class ShapedRecipe final : public Recipe {
 public:
  ShapedRecipe(ItemStack output, int width, const std::vector<std::optional<Ingredient>>& cells) : Recipe(output, width, cells) {}
  Cells compare(const CraftingGrid& grid) const override;
  bool shapeless() const override { return false; }
};

// 位置不拘，只看材料齊不齊
class ShapelessRecipe final : public Recipe {
 public:
  ShapelessRecipe(ItemStack output, const std::vector<std::optional<Ingredient>>& ingredients);
  Cells compare(const CraftingGrid& grid) const override;
  bool shapeless() const override { return true; }
};

class RecipeBook {
 public:
  static const RecipeBook& get();

  const std::vector<std::unique_ptr<Recipe>>& crafting() const { return crafting_; }
  const Recipe* match(const CraftingGrid& grid) const;      // 格子裡擺的是哪一張配方；都不是就回傳 nullptr
  std::optional<ItemStack> smelt(const Item& input) const;  // 放進陶窯會得到什麼

 private:
  using Rows = std::vector<std::string>;                       // 每個字元是一格，空白代表留空
  using Legend = std::vector<std::pair<char, std::string>>;  // 字元代表的材料；# 開頭的是一整類

  RecipeBook();
  void shaped(const std::string& output, int count, const Rows& rows, const Legend& legend);
  Recipe& shapeless(const std::string& output, int count, const std::vector<std::string>& ingredients);
  void addByHand();
  void addTools();
  void addFurniture();
  void addBuilding();
  void addGear();
  void addSignals();
  void addSmelting();

  std::vector<std::unique_ptr<Recipe>> crafting_;
  std::vector<std::pair<const Item*, ItemStack>> smelting_;
};

}  // namespace fy
