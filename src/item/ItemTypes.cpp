#include "item/ItemTypes.h"

#include "entity/Player.h"
#include "entity/Things.h"
#include "game/Level.h"
#include "item/ItemRegistry.h"

namespace fy {

namespace {

// 對著哪一格放東西：點到草這類可取代的方塊就放在原位，否則放在點擊面的外側
BlockPos placementCell(const World& world, const RayHit& hit) { return world.blockAt(hit.pos).replaceable() ? hit.pos : hit.adjacent(); }

bool plant(const ItemUse& use, BlockId sprout) {
  if (!use.target || use.target->face != 2) return false;
  const BlockId ground = use.target->id;
  const BlockPos above = use.target->pos.up();
  if ((ground != block::farmland && ground != block::farmlandWet) || use.level.world().get(above) != block::air) return false;
  use.level.world().set(above, sprout);
  use.level.audio().playBlock(BlockSound::Place, SoundType::Grass, above.center());
  use.level.report({GameEvent::Type::Planted, blockOf(sprout).base()});
  use.player.consumeHeld();
  return true;
}

}  // namespace

bool BlockItem::use(const ItemUse& use) const { return use.target && use.level.placeBlock(*this, block_, *use.target); }

bool SeedItem::use(const ItemUse& use) const { return plant(use, sprout_); }

bool FoodItem::use(const ItemUse& use) const {
  if (sprout_ && plant(use, sprout_)) return true;
  Player& p = use.player;
  const bool hungry = p.satiety() < Player::kMaxSatiety - .5 || (nutrition_.healing > 0 && p.health() < p.maxHealth()) || nutrition_.swiftSeconds > 0;
  if (hungry && !p.building()) {
    p.startEating();
    return true;
  }
  return placed_ && use.target && use.level.placeBlock(*this, placed_, *use.target);
}

bool HoeItem::use(const ItemUse& use) const {
  if (!use.target || use.target->face == 3) return false;
  World& w = use.level.world();
  const BlockPos p = use.target->pos;
  const BlockId id = w.get(p);
  if ((id != block::grass && id != block::soil && id != block::snowgrass) || w.blockAt(p.up()).opaque()) return false;
  w.set(p, block::farmland);
  use.level.audio().playAt(Sound::Till, p.center());
  use.level.particles().blockChips(p, block::soil, use.target->point, 6);
  use.level.report({GameEvent::Type::Tilled});
  use.player.wearHeld();
  return true;
}

bool BowItem::use(const ItemUse& use) const {
  if (!use.player.building() && !use.player.carries("arrow")) {
    use.level.hint("沒有竹箭了");
    return false;
  }
  use.player.startDrawingBow();
  return true;
}

bool FishingRodItem::use(const ItemUse& use) const {
  Player& p = use.player;
  if (Bobber* b = p.bobber()) {
    if (b->reelIn()) p.wearHeld();
    return true;
  }
  p.setBobber(&use.level.entities().spawn<Bobber>(p.eye() + p.look() * .6, p.look() * 13 + Vec3{0, 3, 0}));
  use.level.audio().playAt(Sound::BowShoot, p.eye(), {.35, 1.5});
  return true;
}

bool TubeItem::use(const ItemUse& use) const {
  if (!use.target) return false;
  const Fluid f = blockOf(use.target->id).fluid();
  if (f != Fluid::Water && f != Fluid::Spring) return false;
  use.level.audio().playAt(Sound::Pour, use.target->point, {.8, 1.2});
  use.player.consumeHeld();
  use.player.takeOrDrop(ItemRegistry::get().stack("tube_water"));
  return true;
}

bool WaterTubeItem::use(const ItemUse& use) const {
  if (!use.target) return false;
  World& w = use.level.world();
  const BlockPos p = placementCell(w, *use.target);
  if (!w.blockAt(p).replaceable()) return false;
  if (w.blockAt(p).fluid() == Fluid::Lava) {
    w.set(p, w.blockAt(p).fluidLevel() == 0 ? block::basalt : block::stone);
    use.level.onFizz(p);
  } else {
    if (const BlockId old = w.get(p); old && w.blockAt(p).fluid() == Fluid::None) use.level.onBlockBroken(p, old, false);
    w.set(p, block::water);
  }
  use.level.audio().playAt(Sound::Pour, p.center());
  use.player.consumeHeld();
  if (!use.player.building()) use.player.takeOrDrop(ItemRegistry::get().stack("tube"));
  return true;
}

bool SkyLanternItem::use(const ItemUse& use) const {
  Player& p = use.player;
  const Vec3 at = p.eye() + p.look() * .9 - Vec3{0, .4, 0};
  if (use.level.world().blockAt(BlockPos::of(at + Vec3{0, .7, 0})).solid()) return false;
  use.level.entities().spawn<SkyLantern>(at, p.yaw());
  use.level.audio().playAt(Sound::Lantern, at);
  use.level.report({GameEvent::Type::LanternFlown});
  p.consumeHeld();
  return true;
}

bool FireworkItem::use(const ItemUse& use) const {
  Player& p = use.player;
  Random& r = use.level.random();
  const Vec3 at = use.target && use.target->face == 2 ? use.target->point + Vec3{0, .1, 0} : p.eye() + p.look() * .8;
  const Vec3 drift{r.range(-1.2, 1.2), 6, r.range(-1.2, 1.2)};
  use.level.entities().spawn<Rocket>(at, drift, r.range(1.2, 1.7));
  use.level.audio().playAt(Sound::Launch, at, {.range = 60});
  p.consumeHeld();
  return true;
}

bool RaftItem::use(const ItemUse& use) const {
  if (!use.target || use.target->face != 2) return false;
  const Vec3 at = use.target->point + Vec3{0, .05, 0};
  const AABB space{at.x - .82, at.y + .05, at.z - .82, at.x + .82, at.y + .5, at.z + .82};
  if (use.level.physics().blocked(space) || use.level.entities().occupied(space)) {
    use.level.hint("這裡太窄了，放不下竹筏");
    return false;
  }
  use.level.entities().spawn<Raft>(at, use.player.yaw());
  use.level.audio().playBlock(BlockSound::Place, SoundType::Wood, at);
  use.player.consumeHeld();
  return true;
}

}  // namespace fy
