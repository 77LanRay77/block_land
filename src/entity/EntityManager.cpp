#include "entity/EntityManager.h"

#include "core/Bytes.h"
#include "entity/Animals.h"
#include "entity/Monsters.h"
#include "entity/Player.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"

namespace fy {

Mob* EntityManager::spawnMob(const std::string& key, const Vec3& pos) {
  // 生物種類對照表：名稱 → 建立對應類別的函式
  using Maker = std::function<Mob&(EntityManager&, const Vec3&)>;
  static const std::unordered_map<std::string, Maker> kMakers = {
      {"deer", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Deer>(p); }},
      {"boar", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Boar>(p); }},
      {"bear", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Bear>(p); }},
      {"magpie", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Magpie>(p); }},
      {"turtle", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<SeaTurtle>(p); }},
      {"fish", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Fish>(p, m.level_.random().below(3)); }},
      {"wraith", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Wraith>(p); }},
      {"crab", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<RockCrab>(p); }},
      {"wisp", [](EntityManager& m, const Vec3& p) -> Mob& { return m.spawn<Wisp>(p); }},
  };
  const auto it = kMakers.find(key);
  return it == kMakers.end() ? nullptr : &it->second(*this, pos);
}

void EntityManager::dropItem(const Vec3& pos, const ItemStack& stack) {
  if (!stack) return;
  bool merged = false;
  each<ItemEntity>([&](ItemEntity& e) {
    const Vec3 d = e.pos() - pos;
    if (!merged && std::abs(d.x) < 1 && std::abs(d.y) < 1 && std::abs(d.z) < 1) merged = e.absorb(stack);
  });
  if (merged) return;
  Random& r = level_.random();
  const double vx = r.range(-1.3, 1.3), vy = r.range(2, 3.4), vz = r.range(-1.3, 1.3);
  spawn<ItemEntity>(pos, stack, Vec3{vx, vy, vz}, .45);
}

void EntityManager::dropFromBlock(BlockPos p, const std::vector<ItemDrop>& drops) {
  Random& r = level_.random();
  for (const ItemDrop& d : drops) {
    const Item* item = ItemRegistry::get().find(d.item);
    if (!item || d.count <= 0) continue;
    const double x = r.range(-.2, .2), z = r.range(-.2, .2);
    dropItem(p.center() + Vec3{x, -.1, z}, {item, d.count});
  }
}

void EntityManager::update(double dt) {
  const World& w = level_.world();
  const Vec3& p = level_.player().pos();
  for (std::size_t i = 0; i < list_.size(); i++) {
    Entity& e = *list_[i];
    if (e.removed()) continue;
    if (!w.lit(floorInt(e.pos().x), floorInt(e.pos().z))) {  // 腳下的區塊還沒載入，先暫停
      if (e.saveKind() == Entity::SaveKind::None && e.horizontalDistanceTo(p) > 90) e.remove();
      continue;
    }
    e.step(dt);
  }
  std::erase_if(list_, [this](const auto& e) {
    if (e->removed()) level_.player().onEntityRemoved(*e);
    return e->removed();
  });
}

void EntityManager::draw(EntityPainter& painter) const {
  for (const auto& e : list_)
    if (!e->removed() && painter.visible(e->center(), std::max(e->halfWidth(), e->height()), e->drawDistance(painter.fogEnd()))) e->draw(painter);
}

std::optional<EntityManager::Hit> EntityManager::pick(const Vec3& o, const Vec3& d, double reach, double pad, const std::function<bool(const Entity&)>& filter) const {
  std::optional<Hit> best;
  for (const auto& e : list_) {
    if (e->removed() || !filter(*e)) continue;
    if (const auto t = e->hitBy(o, d, best ? best->distance : reach, pad)) best = Hit{e.get(), *t};
  }
  return best;
}

bool EntityManager::occupied(const AABB& box) const {
  return std::any_of(list_.begin(), list_.end(), [&](const auto& e) { return !e->removed() && e->blocksPlacement() && box.intersects(e->box(), .001); });
}

void EntityManager::blast(const Vec3& center, double radius, double damage) {
  each<Entity>([&](Entity& e) {
    const double d = (e.center() - center).length();
    if (d < radius) e.onBlast(center, 1 - d / radius, damage);
  });
}

// ───────────────────────── 存檔 ─────────────────────────

void EntityManager::save(ByteWriter& out) const {
  std::vector<const Entity*> kept;
  for (const auto& e : list_)
    if (!e->removed() && e->saveKind() != Entity::SaveKind::None) kept.push_back(e.get());
  out.put(static_cast<u32>(kept.size()));
  for (const Entity* e : kept) {
    out.put(static_cast<u8>(e->saveKind()));
    e->save(out);
  }
}

void EntityManager::load(ByteReader& in) {
  const u32 n = in.count();
  for (u32 i = 0; i < n; i++) {
    switch (static_cast<Entity::SaveKind>(in.get<u8>())) {
      case Entity::SaveKind::Mob: {
        const std::string key = in.text();
        const Vec3 pos = in.vec3();
        Mob* mob = spawnMob(key, pos);
        if (!mob) throw std::runtime_error("存檔裡有不認識的生物：" + key);
        mob->load(in);
        break;
      }
      case Entity::SaveKind::Item: {
        const Vec3 pos = in.vec3();
        if (const ItemStack s = loadStack(in)) spawn<ItemEntity>(pos, s, Vec3{}, .45);
        break;
      }
      case Entity::SaveKind::Raft: {
        const Vec3 pos = in.vec3();
        const double yaw = in.get<double>();
        spawn<Raft>(pos, yaw);
        break;
      }
      case Entity::SaveKind::Basket: spawn<Basket>(in.vec3()).load(in); break;
      default: throw std::runtime_error("存檔裡有不認識的實體");
    }
  }
}

}  // namespace fy
