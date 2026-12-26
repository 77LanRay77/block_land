// 方嶼 — 物品基底類別
//
// 物品的外觀與數值放在 ItemInfo，按下右鍵會發生什麼事則由子類別覆寫 use()。
#pragma once

#include <optional>
#include <string>

#include "model/Model.h"
#include "world/Physics.h"

namespace fy {

class Level;
class Player;
class Item;

enum class ItemCategory : u8 { Nature, Build, Utility, Signal, Tool, Food, Material };

// 同一格裡的一疊物品
struct ItemStack {
  const Item* item = nullptr;
  int count = 0;
  int wear = 0;  // 工具已消耗的耐久

  bool empty() const { return !item || count <= 0; }
  explicit operator bool() const { return !empty(); }
};

struct Nutrition {
  double satiety = 0;
  double healing = 0;
  double swiftSeconds = 0;  // 腳步輕快的持續時間
};

struct ItemInfo {
  std::string key, name;
  ItemCategory category = ItemCategory::Material;
  int maxStack = 99;
  std::vector<ModelBox> model = {};
  Vec3 tilt{0, .5, 0};   // 圖示與手持時的角度
  double fuelSeconds = 0;
  std::string description = {};  // 可以用 {use} 之類的代號代表按鍵
};

struct ItemUse {
  Level& level;
  Player& player;
  std::optional<RayHit> target;  // 準心指著的方塊
};

// 從發射器射出去
struct ItemLaunch {
  Level& level;
  BlockPos front;         // 發射口前面那一格
  Vec3 mouth, direction;  // 發射口的位置與朝向
};

class Item {
 public:
  explicit Item(ItemInfo info) : info_(std::move(info)) {}
  virtual ~Item() = default;
  Item(const Item&) = delete;
  Item& operator=(const Item&) = delete;

  const std::string& key() const { return info_.key; }
  const std::string& name() const { return info_.name; }
  const std::string& description() const { return info_.description; }
  ItemCategory category() const { return info_.category; }
  int maxStack() const { return info_.maxStack; }
  double fuelSeconds() const { return info_.fuelSeconds; }
  const std::vector<ModelBox>& model() const { return info_.model; }
  const Vec3& tilt() const { return info_.tilt; }
  int index() const { return index_; }  // 在登錄表中的順序

  // ── 由子類別覆寫 ──
  virtual BlockId block() const { return 0; }  // 以方塊外觀呈現
  virtual const ToolInfo* tool() const { return nullptr; }
  virtual int durability() const { return 0; }  // 0 代表不會磨損
  virtual double attackDamage() const { return 1; }
  virtual double attackCooldown() const { return .3; }
  virtual const Nutrition* nutrition() const { return nullptr; }
  virtual double protection() const { return 0; }  // 帶在身上時減少的傷害比例
  virtual int glow() const { return 0; }           // 拿在手上時發出的亮度
  virtual bool aimsAtFluids() const { return false; }
  // 按下（或按住）右鍵；回傳是否有動作
  virtual bool use(const ItemUse&) const { return false; }
  // 從發射器射出去時做些什麼；回傳 false 就只是把東西丟出來
  virtual bool launch(const ItemLaunch&) const { return false; }

 private:
  friend class ItemRegistry;
  ItemInfo info_;
  int index_ = 0;
};

}  // namespace fy
