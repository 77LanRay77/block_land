// 方嶼 — 管理世界裡的所有實體
#pragma once

#include <functional>
#include <memory>

#include "entity/Things.h"
#include "entity/Mob.h"

namespace fy {

class EntityManager {
 public:
  explicit EntityManager(Level& level) : level_(level) {}

  // ── 產生 ──
  template <class T, class... Args> T& spawn(Args&&... args) {
    auto entity = std::make_unique<T>(level_, std::forward<Args>(args)...);
    T& ref = *entity;
    list_.push_back(std::move(entity));
    return ref;
  }
  Mob* spawnMob(const std::string& key, const Vec3& pos);  // 不認識的種類回傳 nullptr
  void dropItem(const Vec3& pos, const ItemStack& stack);  // 會自動併入附近的同類掉落物
  void dropFromBlock(BlockPos p, const std::vector<ItemDrop>& drops);

  // ── 推進與繪製 ──
  void update(double dt);
  void draw(EntityPainter& painter) const;

  // ── 查詢 ──
  const std::vector<std::unique_ptr<Entity>>& all() const { return list_; }
  template <class T, class F> void each(F&& f) {
    // 走訪途中可能有新實體加入，所以用索引
    for (std::size_t i = 0; i < list_.size(); i++)
      if (auto* e = dynamic_cast<T*>(list_[i].get()); e && !e->removed()) f(*e);
  }
  struct Hit {
    Entity* entity;
    double distance;
  };
  std::optional<Hit> pick(const Vec3& origin, const Vec3& direction, double reach, double pad, const std::function<bool(const Entity&)>& filter) const;
  bool occupied(const AABB& box) const;  // 有生物或載具擋著，不能放方塊
  void blast(const Vec3& center, double radius, double damage);

  // ── 存檔 ──
  void save(ByteWriter& out) const;
  void load(ByteReader& in);
  void clear() { list_.clear(); }

 private:
  Level& level_;
  std::vector<std::unique_ptr<Entity>> list_;
};

}  // namespace fy
