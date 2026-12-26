#include "item/Containers.h"

#include "core/Bytes.h"
#include "item/ItemRegistry.h"
#include "item/Recipe.h"
#include "world/BlockTypes.h"

namespace fy {

bool KilnEntity::canSmelt() const {
  const ItemStack& in = items_[Input];
  const ItemStack& out = items_[Output];
  if (!in) return false;
  const auto result = RecipeBook::get().smelt(*in.item);
  return result && (!out || (out.item == result->item && out.count + result->count <= out.item->maxStack()));
}

void KilnEntity::update(World& world, BlockPos pos, double seconds) {
  const bool wasBurning = burning();
  burn_ = std::max(0.0, burn_ - seconds);
  if (canSmelt()) {
    ItemStack& fuel = items_[Fuel];
    if (burn_ <= 0 && fuel && fuel.item->fuelSeconds() > 0) {
      burn_ = burnTotal_ = fuel.item->fuelSeconds();
      if (--fuel.count <= 0) fuel = {};
    }
    if (burning()) {
      progress_ += seconds;
      if (progress_ >= kSecondsPerItem) {
        progress_ = 0;
        ItemStack& in = items_[Input];
        const ItemStack made = *RecipeBook::get().smelt(*in.item);
        ItemStack& out = items_[Output];
        if (out) out.count += made.count;
        else out = made;
        if (--in.count <= 0) in = {};
      }
    } else {
      progress_ = std::max(0.0, progress_ - seconds * 2);
    }
  } else {
    progress_ = 0;
  }
  if (burning() == wasBurning) return;
  if (const auto* kiln = dynamic_cast<const KilnBlock*>(&world.blockAt(pos)); kiln && kiln->lit() != burning()) world.set(pos, kiln->withLit(burning()), false);
}

bool KilnEntity::insert(const ItemStack& one) {
  const Slot slot = RecipeBook::get().smelt(*one.item) ? Input : Fuel;
  if (slot == Fuel && one.item->fuelSeconds() <= 0) return false;
  return items_.add(one, slot, slot + 1) == 0;
}

void KilnEntity::save(ByteWriter& out) const {
  items_.save(out);
  out.put(burn_);
  out.put(burnTotal_);
  out.put(progress_);
}

void KilnEntity::load(ByteReader& in) {
  items_.load(in);
  // 原木以前會燒成煤炭。陶窯只有這樣才燒得出煤炭，所以還留在成品格裡的其實是木炭
  if (ItemStack& out = items_[Output]; out && out.item->key() == "coal") out.item = &ItemRegistry::get()["charcoal"];
  burn_ = in.get<double>();
  burnTotal_ = in.get<double>();
  progress_ = in.get<double>();
}

void fillWithTreasure(Inventory& items, u32 seed) {
  struct Loot {
    const char* key;
    int min, max;
    double weight;
  };
  static const std::vector<Loot> kCommon = {{"torch", 2, 8, 3}, {"roast_yam", 1, 4, 3}, {"riceball", 1, 3, 2}, {"coal", 2, 7, 3}, {"stick", 3, 8, 2}, {"fiber", 3, 9, 2}, {"arrow", 4, 12, 2}, {"rice_seed", 2, 5, 2}, {"yam", 1, 4, 2}, {"bamboo", 2, 8, 2}, {"tealeaf", 2, 5, 2}, {"red_cloth", 1, 4, 1.5}};
  static const std::vector<Loot> kRare = {{"copper", 1, 5, 4}, {"iron", 1, 3, 3}, {"sky_lantern", 1, 3, 2}, {"firework", 1, 4, 2}, {"lantern", 1, 3, 2}, {"bow", 1, 1, 1.4}, {"rod", 1, 1, 1.2}, {"copper_pick", 1, 1, 1}, {"copper_blade", 1, 1, 1}, {"vest", 1, 1, 1}, {"tea", 1, 2, 2}, {"jade", 1, 2, .9}, {"cracker", 1, 3, 1.4}};
  Random r(seed);
  auto roll = [&](const std::vector<Loot>& table) {
    double total = 0;
    for (const Loot& l : table) total += l.weight;
    double pick = r.next() * total;
    for (const Loot& l : table)
      if ((pick -= l.weight) < 0) return ItemRegistry::get().stack(l.key, r.between(l.min, l.max));
    return ItemRegistry::get().stack(table.front().key);
  };
  // 散落在箱子各處，打開時比較有尋寶的感覺
  auto place = [&](const ItemStack& s) {
    for (int tries = 0; tries < 40; tries++)
      if (ItemStack& slot = items[r.below(items.size())]; !slot) {
        slot = s;
        return;
      }
  };
  const int common = r.between(3, 5), rare = r.between(1, 3);
  for (int i = 0; i < common; i++) place(roll(kCommon));
  for (int i = 0; i < rare; i++) place(roll(kRare));
  if (r.chance(.35)) place(ItemRegistry::get().stack("dawn", r.between(1, 2)));
}

}  // namespace fy
