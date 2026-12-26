#include "game/Level.h"

#include "core/Bytes.h"
#include "entity/Animals.h"
#include "entity/Monsters.h"
#include "item/ItemRegistry.h"
#include "item/Recipe.h"
#include "world/SignalBlocks.h"

namespace fy {

namespace {
constexpr double kTick = 1 / 20.0;
constexpr double kSleepFadeOut = 1.3, kSleepFadeIn = 1.4;

// 有沒有踩在這一格的地面上
bool standsIn(const Entity& e, BlockPos p) {
  constexpr double kEdge = .1, kHeight = .25;
  return e.box().intersects({p.x + kEdge, p.y - .01, p.z + kEdge, p.x + 1 - kEdge, p.y + kHeight, p.z + 1 - kEdge}, 0) && e.pos().y > p.y - .01;
}
}  // namespace

Level::Level(LevelConfig config, ThreadPool& pool, ChunkRenderSink* sink, AudioEngine& audio, LevelObserver& observer)
    : config_(std::move(config)),
      audio_(audio),
      observer_(observer),
      random_(config_.seed ^ 0x51F0A11Du),
      world_(config_.seed, config_.seed ^ 0x7E11u),
      physics_(world_),
      particles_(world_),
      entities_(*this),
      spawner_(*this),
      ambient_(*this),
      lighthouses_(config_.seed, pool),
      env_(Environment::at(clock_.time())),
      streamer_(world_, pool, sink) {
  world_.setListener(this);
  TerrainGenerator terrain(config_.seed);
  worldSpawn_ = terrain.findSpawn();
  player_ = std::make_unique<Player>(*this, Vec3{worldSpawn_.x + .5, double(worldSpawn_.y), worldSpawn_.z + .5});
}

Level::~Level() { world_.setListener(nullptr); }

// ───────────────────────── 每幀流程 ─────────────────────────

void Level::stream(double budgetMs, int viewDistance) {
  streamer_.setCenter(player_->pos(), viewDistance);
  streamer_.update(budgetMs);
  if (!settled_ && streamer_.progress(2) >= 1) settlePlayer();
}

// 地形就緒後，把玩家放到踩得到的地方
void Level::settlePlayer() {
  settled_ = true;
  Vec3 p = player_->pos();
  auto fits = [&](double y) { return !physics_.blocked({p.x - .3, y, p.z - .3, p.x + .3, y + 1.8, p.z + .3}); };
  if (!restored_) {
    // 從出生點往外繞圈，找一塊頭上沒有樹的平地
    std::optional<Vec3> spot;
    for (int i = 0; i < 400 && !spot; i++) {
      const double r = .9 * std::sqrt(i), a = i * 2.39996;
      spot = standingSpot(floorInt(p.x + r * std::cos(a)), floorInt(p.z + r * std::sin(a)));
    }
    p = spot.value_or(Vec3{p.x, double(world_.topY(floorInt(p.x), floorInt(p.z)) + 1), p.z});
  }
  while (!fits(p.y) && p.y < kWorldHeight + 2) p.y = std::floor(p.y) + 1;
  player_->teleport(p);
  if (!populated_) spawner_.populate();  // 野生動物不存檔，讀檔後也要重新安排
  populated_ = true;
  lighthouses_.update(p);
}

std::optional<Vec3> Level::standingSpot(int x, int z) const {
  if (!world_.lit(x, z)) return std::nullopt;
  const int y = world_.topY(x, z);
  const Block& ground = world_.blockAt({x, y, z});
  if (!ground.opaque() || !ground.solid() || ground.isLog() || y <= kSeaLevel - 1) return std::nullopt;
  if (world_.blockAt({x, y + 1, z}).solid() || world_.blockAt({x, y + 2, z}).solid()) return std::nullopt;
  return Vec3{x + .5, y + 1., z + .5};
}

void Level::update(double dt, const PlayerInput& input) {
  if (!settled_) return;
  seconds_ += dt;
  clock_.advance(dt);
  weather_.update(dt, random_);
  env_ = Environment::at(clock_.time(), rain());
  world_.daylight = env_.day;
  updateSleep(dt);
  shake_ = std::max(0.0, shake_ - dt * 2.2);
  for (Flash& f : flashes_) f.left -= dt;
  std::erase_if(flashes_, [](const Flash& f) { return f.left <= 0; });

  const BlockPos feet = BlockPos::of(player_->pos());
  if (world_.lit(feet.x, feet.z)) player_->tick(sleeping() ? PlayerInput{} : input, dt);  // 走太快、地形還沒跟上時先停住
  entities_.update(dt);
  spawner_.update(dt);

  tickDebt_ = std::min(tickDebt_ + dt, .25);
  while (tickDebt_ >= kTick) {
    tickDebt_ -= kTick;
    world_.partialTick = 1;  // 先把人推到這一刻結束時的位置，方塊定下來時才不會壓在身上
    shoveEntities();
    pressPlates();
    world_.partialTick = 0;
    world_.tick(player_->pos());
    world_.updateEntities(kTick);
  }
  world_.partialTick = tickDebt_ / kTick;
  shoveEntities();
  ambient_.update(dt);
  particles_.update(dt);
  lighthouses_.update(player_->pos());
  if (!config_.scenic) updateDiscoveries(dt);
  updateAmbience();
}

void Level::updateAmbience() {
  const Vec3 eye = player_->eye();
  if (!config_.scenic) audio_.setListener(eye, player_->yaw());
  const double open = (world_.light(BlockPos::of(eye)) >> 4) / 15.0;
  const Biome b = world_.biome(floorInt(eye.x), floorInt(eye.z));
  const bool cold = b == Biome::Snow || b == Biome::Alpine;
  const bool shore = b == Biome::Ocean || b == Biome::Beach || b == Biome::Basalt;
  const bool woods = b == Biome::Camphor || b == Biome::Cypress || b == Biome::Bamboo || b == Biome::Cherry || b == Biome::Meadow || b == Biome::Tea;
  Ambience a;
  a.rain = cold ? 0 : rain() * (.25 + .75 * open);
  a.wind = open * (cold ? .8 : .25 + smooth(80, 125, eye.y) * .6) * (1 + rain() * .4);
  a.waves = shore ? open * smooth(30, 0, std::abs(eye.y - kSeaLevel)) : 0;
  a.cave = saturate(1 - open * 4) * smooth(kSeaLevel + 14, kSeaLevel - 6, eye.y);
  a.birds = woods ? env_.day * open * (1 - rain()) : 0;
  a.crickets = woods ? env_.night * open * (1 - rain()) : 0;
  a.underwater = player_->eyeFluid() != Fluid::None;
  audio_.setAmbience(a);
  if (!config_.scenic) audio_.setMusic(a.cave > .6 ? MusicMood::Cave : env_.night > .6 ? MusicMood::Night : MusicMood::Day);
}

void Level::updateDiscoveries(double dt) {
  if (player_->fluid() == Fluid::Spring) {
    soaked_ += dt;
    if (soaked_ > 3) {
      soaked_ = -1e9;
      report({GameEvent::Type::Soaked});
    }
  }
  discoveryWait_ -= dt;
  if (discoveryWait_ > 0) return;
  discoveryWait_ = .8;
  const Vec3& p = player_->pos();
  if (p.y > 118 && player_->onGround()) report({GameEvent::Type::Climbed});

  // 進入新的生態區時，短暫顯示地名
  const Biome here = world_.biome(floorInt(p.x), floorInt(p.z));
  if (here != biome_ && here != Biome::River) {
    if (biome_ || !restored_) observer_.showBanner(biomeName(here), {});
    biome_ = here;
  }
  if (const auto lamp = lighthouses_.nearestUnlit(p); lamp && lamp != visitedLighthouse_ && std::hypot(lamp->x - p.x, lamp->z - p.z) < 16) {
    visitedLighthouse_ = lamp;
    report({GameEvent::Type::LighthouseFound});
  }
}

void Level::collectFlashes(std::vector<PointLight>& out) const {
  for (const Flash& f : flashes_) out.push_back({f.at, f.radius * std::min(1.0, f.left * 5)});
}

// ───────────────────────── 睡覺 ─────────────────────────

void Level::sleepOn(BlockPos foot) {
  if (player_->spawnPoint() != foot) {
    player_->setSpawnPoint(foot);
    hint("之後會在這裡醒來");
  }
  if (config_.building || sleeping()) return;
  if (!clock_.night() && rain() < .6) return hint("天還亮著，睡不著");
  bool danger = false;
  entities_.each<Monster>([&](const Monster& m) { danger |= m.distanceTo(player_->pos()) < 10; });
  if (danger) return hint("附近有怪物，沒辦法安心入睡");
  sleep_ = 0;
  audio_.play(Sound::Sleep);
}

void Level::updateSleep(double dt) {
  if (sleep_ < 0) return;
  const bool before = sleep_ < kSleepFadeOut;
  sleep_ += dt;
  if (before && sleep_ >= kSleepFadeOut) {  // 畫面全黑的瞬間跳到早上
    clock_.skipToMorning();
    weather_.restore(false, random_.range(500, 1000));
    player_->heal(8);
    report({GameEvent::Type::Slept});
  }
  if (sleep_ > kSleepFadeOut + kSleepFadeIn) {
    sleep_ = -1;
    observer_.showBanner("第 " + std::to_string(clock_.day()) + " 天", "天亮了");
  }
}

double Level::sleepFade() const {
  if (sleep_ < 0) return 0;
  return sleep_ < kSleepFadeOut ? smooth(0, 1, sleep_ / kSleepFadeOut) : smooth(1, 0, (sleep_ - kSleepFadeOut) / kSleepFadeIn);
}

// ───────────────────────── 放置與破壞 ─────────────────────────

bool Level::placeBlock(const Item& item, BlockId id, const RayHit& hit) {
  Player& p = *player_;
  auto finish = [&](BlockPos at, BlockId placed) {
    world_.set(at, placed);
    blockOf(placed).afterPlaced(world_, at);
    if (dynamic_cast<const ChestBlock*>(&blockOf(placed))) world_.addEntity(at, std::make_unique<ChestEntity>());
    audio_.playBlock(BlockSound::Place, blockOf(placed).props().sound, at.center(), {.8, random_.range(.92, 1.08)});
    if (blockOf(placed).props().category == BlockCategory::Build) report({GameEvent::Type::Placed, item.key()});
    p.consumeHeld();
    return true;
  };
  // 有人站在那裡就不能放
  auto free = [&](BlockPos at, BlockId placed) {
    std::vector<BlockBox> boxes;
    if (blockOf(placed).solid()) blockOf(placed).collisionBoxes(world_, at, boxes);
    return std::none_of(boxes.begin(), boxes.end(), [&](const BlockBox& b) {
      const AABB box = boxAt(at, b);
      return box.intersects(p.box(), .001) || entities_.occupied(box);
    });
  };

  const Block& clicked = world_.blockAt(hit.pos);
  if (const BlockId whole = clicked.mergedWith(item.key(), hit.face)) return free(hit.pos, whole) && finish(hit.pos, whole);
  const BlockPos at = clicked.replaceable() ? hit.pos : hit.adjacent();
  if (at.y < 1 || at.y >= kWorldHeight) {
    hint("已經到世界的邊緣了");
    return false;
  }
  const Block& existing = world_.blockAt(at);
  for (const int face : {2, 3})  // 目標格裡已經有半磚，合成完整一塊
    if (const BlockId whole = existing.mergedWith(item.key(), face)) return free(at, whole) && finish(at, whole);
  if (!existing.replaceable()) return false;
  const BlockId placed = blockOf(id).stateForPlacement({world_, at, p.facing(), hit.face, hit.point, p.look()});
  if (!placed || !free(at, placed)) return false;
  return finish(at, placed);
}

void Level::breakBlock(BlockPos p, const ToolInfo* tool, bool harvest) {
  const BlockId id = world_.get(p);
  const Block& b = blockOf(id);
  if (!id || (harvest && b.props().hardness < 0)) return;
  if (dynamic_cast<const ChestBlock*>(&b)) chestAt(p);  // 沒開過的寶箱，先決定裡面有什麼
  world_.set(p, b.afterBroken());
  shatter(p, id);
  if (harvest && b.canHarvest(tool)) entities_.dropFromBlock(p, b.drops(tool, random_));
}

void Level::shatter(BlockPos p, BlockId id) {
  particles_.blockBits(p, id);
  audio_.playBlock(BlockSound::Break, blockOf(id).props().sound, p.center(), {.9, random_.range(.92, 1.08)});
}

void Level::onBlockBroken(BlockPos p, BlockId id, bool explosion) {
  if (!explosion || random_.chance(.3)) particles_.blockBits(p, id, explosion ? 6 : 12);
  if (!explosion) audio_.playBlock(BlockSound::Break, blockOf(id).props().sound, p.center(), {.6, random_.range(.92, 1.08)});
  entities_.dropFromBlock(p, blockOf(id).drops(nullptr, random_));
}

void Level::onBlockFalling(BlockPos p, BlockId id) { entities_.spawn<FallingBlockEntity>(p, id); }

void Level::onFizz(BlockPos p) {
  audio_.playAt(Sound::Fizz, p.center());
  particles_.puff(p.center() + Vec3{0, .6, 0}, {.8, .82, .85}, 10);
}

void Level::onBlockEntityRemoved(BlockPos p, BlockEntity& entity) {
  for (const ItemStack& s : entity.contents())
    if (s) entities_.dropItem(p.center(), s);
}

void Level::explode(const Vec3& center, double radius, double damage) {
  for (const BlockPos& c : world_.explode(center, radius)) {  // 連鎖引爆
    const double fuse = random_.range(.15, .55), vx = random_.range(-2, 2), vy = random_.range(1, 4), vz = random_.range(-2, 2);
    entities_.spawn<PrimedCracker>(Vec3{c.x + .5, double(c.y), c.z + .5}, fuse, Vec3{vx, vy, vz});
  }
  const double reach = radius * 2.1;
  entities_.blast(center, reach, damage);
  if (const double d = (player_->center() - center).length(); d < reach) player_->onBlast(center, 1 - d / reach, damage);
  audio_.playAt(Sound::Boom, center, {.range = 90});
  shake(1.1 * std::max(0.0, 1 - (player_->pos() - center).length() / 34));
  flash(center, 15, .22);
  particles_.puff(center, {1, .75, .35}, 22, {.speed = 5, .radius = 2, .life = .4, .size = .34, .alpha = .9, .emission = 2.2});
  particles_.puff(center, {.42, .4, .4}, 26, {.speed = 3, .radius = 3, .life = 1.5, .size = .55, .alpha = .55, .grow = 1});
  Random& r = particles_.random();
  for (int i = 0; i < 34; i++) {  // 滿天的紅紙屑
    Particle p;
    p.pos = center;
    p.velocity = {r.range(-7, 7), r.range(1, 9), r.range(-7, 7)};
    p.life = r.range(.6, 1.5);
    p.size = r.range(.05, .09);
    p.color = r.pick({Color(.86, .16, .12), Color(.95, .3, .2), Color(.95, .8, .4)});
    p.layer = -2;
    p.gravity = 9;
    p.drag = 1.6;
    p.spin = r.range(-6, 6);
    p.collides = true;
    p.fade = false;
    particles_.add(std::move(p));
  }
}

// ───────────────────────── 設施 ─────────────────────────

ChestEntity& Level::chestAt(BlockPos p) {
  if (auto* chest = dynamic_cast<ChestEntity*>(world_.entityAt(p))) return *chest;
  // 玩家放的木箱在放下時就有內容物件，所以這一定是遺跡裡的寶箱
  auto chest = std::make_unique<ChestEntity>();
  ChestEntity& ref = *chest;
  fillWithTreasure(ref.items(), hash3(p.x, p.y, p.z, config_.seed ^ 0xC4E57u));
  world_.addEntity(p, std::move(chest));
  report({GameEvent::Type::ChestOpened});
  return ref;
}

KilnEntity& Level::kilnAt(BlockPos p) {
  if (auto* kiln = dynamic_cast<KilnEntity*>(world_.entityAt(p))) return *kiln;
  auto kiln = std::make_unique<KilnEntity>();
  KilnEntity& ref = *kiln;
  world_.addEntity(p, std::move(kiln));
  return ref;
}

DispenserEntity& Level::dispenserAt(BlockPos p) {
  if (auto* dispenser = dynamic_cast<DispenserEntity*>(world_.entityAt(p))) return *dispenser;
  auto dispenser = std::make_unique<DispenserEntity>();
  DispenserEntity& ref = *dispenser;
  world_.addEntity(p, std::move(dispenser));
  return ref;
}

BlockEntity* Level::facilityAt(BlockPos p) {
  const Block& b = world_.blockAt(p);
  if (dynamic_cast<const ChestBlock*>(&b)) return &chestAt(p);
  if (dynamic_cast<const KilnBlock*>(&b)) return &kilnAt(p);
  if (dynamic_cast<const DispenserBlock*>(&b)) return &dispenserAt(p);
  return nullptr;
}

void Level::openDispenser(BlockPos p) {
  dispenserAt(p);
  observer_.openDispenser(p);
}

void Level::openKiln(BlockPos p) {
  kilnAt(p);
  observer_.openKiln(p);
}

void Level::openChest(BlockPos p) {
  chestAt(p);
  audio_.playAt(Sound::ChestOpen, p.center());
  observer_.openChest(p);
}

void Level::ignite(BlockPos p) {
  world_.set(p, block::air);
  entities_.spawn<PrimedCracker>(Vec3{p.x + .5, double(p.y), p.z + .5}, 3.2);
  audio_.playAt(Sound::Fuse, p.center());
  report({GameEvent::Type::Ignited});
}

void Level::harvestTea(BlockPos p) {
  world_.set(p, block::teabushCut);
  audio_.playBlock(BlockSound::Break, SoundType::Leaf, p.center());
  particles_.blockBits(p, block::teabush, 6);
  entities_.dropItem(p.center() + Vec3{0, .4, 0}, ItemRegistry::get().stack("tealeaf", random_.between(1, 3)));
  report({GameEvent::Type::TeaPicked});
}

void Level::touchBeacon(BlockPos p) {
  const Item& dawn = ItemRegistry::get()["dawn"];
  if (lighthouses_.isLit(p) || world_.get(p) == block::beaconLit) return hint("燈火正亮著，照向遠方的海");
  const int before = lighthouses_.crystalsIn(p), need = Lighthouses::kCrystalsNeeded - before;
  const int given = config_.building ? need : player_->spend(dawn, need);
  if (!given) return toast("熄滅的燈芯", "還需要 " + std::to_string(need) + " 顆曦晶", &dawn);
  audio_.playAt(Sound::Crystal, p.center());
  particles_.puff(p.center(), {1, .78, .5}, 16, {.speed = 1.6, .radius = .8, .up = 1.4, .life = 1.2, .size = .07, .alpha = .95, .grow = 0, .emission = 2.4});
  if (given < need) {
    lighthouses_.insertCrystals(p, given);
    return toast("燈芯微微發亮", "還差 " + std::to_string(need - given) + " 顆曦晶", &dawn);
  }

  kindle(p);
  audio_.play(Sound::Beacon);
  flash(p.center(), 26, 1.2);
  player_->heal(20);
  for (int i = 0; i < 7; i++) {
    const double a = i * kTau / 7, delay = 1.1 + i * .16;
    entities_.spawn<Rocket>(p.center() + Vec3{std::cos(a) * 2.6, 1.5, std::sin(a) * 2.6}, Vec3{std::cos(a) * 1.6, 5, std::sin(a) * 1.6}, delay);
  }
  // 附近的霧魅隨光散去
  std::vector<Monster*> nearby;
  entities_.each<Monster>([&](Monster& m) {
    if (sanctuaryAt(m.pos())) nearby.push_back(&m);
  });
  for (Monster* m : nearby) {
    particles_.puff(m->center(), {.78, .82, .96}, 14);
    m->remove();
  }
  const int count = lighthouses_.litCount();
  observer_.showBanner("燈塔重新亮起", count == 1 ? "這片海又有了方向" : "已經點亮 " + std::to_string(count) + " 座燈塔");
  report({GameEvent::Type::LighthouseLit});
}

void Level::kindle(BlockPos lamp) {
  lighthouses_.light(lamp);
  world_.set(lamp, block::beaconLit);
}

// ───────────────────────── 機關 ─────────────────────────

void Level::onSwitched(BlockPos p, bool on) { audio_.playAt(Sound::Switch, p.center(), {.55, on ? 1.12 : .9}); }
void Level::onDoorMoved(BlockPos p, bool open) { audio_.playAt(open ? Sound::DoorOpen : Sound::DoorClose, p.center()); }
void Level::onPistonMoved(BlockPos p, bool out) { audio_.playAt(out ? Sound::PistonOut : Sound::PistonIn, p.center(), {.8, random_.range(.95, 1.06)}); }
void Level::onPowered(BlockPos, const Block& machine) { report({GameEvent::Type::Powered, machine.itemKey()}); }

void Level::onTriggered(BlockPos p, const Block& machine) {
  if (const auto* dispenser = dynamic_cast<const DispenserBlock*>(&machine)) dispense(p, dispenser->face());
  else if (const auto* note = dynamic_cast<const NoteBlock*>(&machine)) playNote(p, note->note());
  else if (machine.id() == block::cracker) ignite(p);
}

void Level::pressPlates() {
  const BlockTables& t = BlockRegistry::get().tables();
  auto press = [&](const Entity& e) {
    const AABB b = e.box();
    const int y = floorInt(b.y0 + .01);
    for (int z = floorInt(b.z0); z <= floorInt(b.z1); z++)
      for (int x = floorInt(b.x0); x <= floorInt(b.x1); x++) {
        const BlockPos p{x, y, z};
        if (!t.sends[world_.get(p)] || !standsIn(e, p)) continue;
        const auto* plate = dynamic_cast<const PlateBlock*>(&world_.blockAt(p));
        if (plate && (!plate->livingOnly() || dynamic_cast<const LivingEntity*>(&e))) plate->press(world_, p);
      }
  };
  if (player_->alive()) press(*player_);
  entities_.each<Entity>(press);
}

bool Level::isSteppedOn(BlockPos p, bool livingOnly) {
  if (player_->alive() && standsIn(*player_, p)) return true;
  return std::any_of(entities_.all().begin(), entities_.all().end(), [&](const auto& e) { return !e->removed() && standsIn(*e, p) && (!livingOnly || dynamic_cast<const LivingEntity*>(e.get())); });
}

void Level::shoveEntities() {
  std::vector<BlockBox> shape;
  for (const Slide& s : world_.slides()) {
    if (!s.shoves) continue;
    shape.clear();
    world_.blockAt(s.to).collisionBoxes(world_, s.to, shape);
    const Vec3 way = normalOf(s.face);
    for (const BlockBox& b : shape) {
      const AABB box = boxAt(s.to, b);
      auto shove = [&](Entity& e) {
        const AABB o = e.box();
        if (!box.intersects(o, .001)) return;
        const double depth = s.face == 0 ? box.x1 - o.x0 : s.face == 1 ? o.x1 - box.x0 : s.face == 2 ? box.y1 - o.y0 : s.face == 3 ? o.y1 - box.y0 : s.face == 4 ? box.z1 - o.z0 : o.z1 - box.z0;
        e.shove(way * depth);
      };
      if (player_->alive()) shove(*player_);
      entities_.each<Entity>(shove);
    }
  }
}

// 隨機挑一樣射出去；前面是木箱、陶窯或另一台發射器的話，就直接放進去
void Level::dispense(BlockPos p, int face) {
  Inventory& items = dispenserAt(p).items();
  const BlockPos front = step(p, face);
  const Vec3 way = normalOf(face), mouth = p.center() + way * .72;
  std::vector<int> filled;
  for (int i = 0; i < items.size(); i++)
    if (items[i]) filled.push_back(i);
  auto send = [&](const ItemStack& one) {
    if (BlockEntity* box = facilityAt(front)) return box->insert(one);
    if (physics_.blocked({mouth.x - .12, mouth.y - .12, mouth.z - .12, mouth.x + .12, mouth.y + .12, mouth.z + .12})) return false;
    if (one.item->launch({*this, front, mouth, way})) return true;
    const Vec3 scatter{random_.range(-.5, .5), random_.range(.6, 1.6), random_.range(-.5, .5)};
    entities_.spawn<ItemEntity>(mouth - Vec3{0, .12, 0}, one, way * 4.5 + scatter, .45);
    return true;
  };
  bool sent = false;
  if (!filled.empty()) {
    ItemStack& s = items[random_.pick(filled)];
    ItemStack one = s;
    one.count = 1;
    sent = send(one);
    if (sent && --s.count <= 0) s = {};
  }
  audio_.playAt(sent ? Sound::Dispense : Sound::Empty, mouth, {.8});
  if (sent) particles_.puff(mouth, {.7, .7, .7}, 6, {.speed = .7, .radius = .1, .life = .5, .size = .09, .alpha = .5});
}

// 音色由墊在下面的方塊決定，和樂團裡的樂器一樣
void Level::playNote(BlockPos p, int note) {
  constexpr int kLowest = 5;
  const SoundType under = world_.blockAt(p.down()).props().sound;
  const bool strings = under == SoundType::Wood || under == SoundType::Cloth, chime = under == SoundType::Stone || under == SoundType::Metal || under == SoundType::Glass;
  audio_.playNote(strings ? Instrument::Zither : chime ? Instrument::Bell : Instrument::Flute, kLowest + note, p.center(), {.volume = 1, .range = 48});
  Particle n;
  n.pos = p.center() + Vec3{0, .7, 0};
  n.velocity = {0, .9, 0};
  n.life = .7;
  n.size = .09;
  const double hue = note / static_cast<double>(NoteBlock::kNotes) * 2;
  n.color = hue < 1 ? Color(.3, .75 + hue * .2, .95 - hue * .6) : Color(.35 + (hue - 1) * .65, .95 - (hue - 1) * .6, .35);
  n.emission = 1.2;
  particles_.add(std::move(n));
}

// ───────────────────────── 玩家 ─────────────────────────

ItemStack Level::craft(CraftingGrid& grid) {
  const Recipe* recipe = grid.recipe();
  if (!recipe) return {};
  grid.consume();
  player_->putBack(recipe->leftover());
  report({GameEvent::Type::Crafted, recipe->output().item->key(), recipe->output().count});
  return recipe->output();
}

void Level::onItemGained(const Item& item, int count) {
  observer_.showItemGained(item, count);
  report({GameEvent::Type::Gathered, item.key(), count});
}

void Level::onPlayerDeath() {
  // 所有東西留在原地的背簍裡
  Inventory &bag = player_->inventory(), &off = player_->offhand();
  if (!bag.empty() || !off.empty()) {
    Inventory& basket = entities_.spawn<Basket>(player_->pos() + Vec3{0, .2, 0}).items();
    for (int i = 0; i < bag.size(); i++) basket[i] = std::exchange(bag[i], {});
    basket[bag.size()] = std::exchange(off[0], {});
  }
  observer_.playerDied();
}

void Level::respawn() {
  Vec3 at{worldSpawn_.x + .5, double(worldSpawn_.y), worldSpawn_.z + .5};
  bool atMat = false;
  if (const auto& mat = player_->spawnPoint()) {
    // 只有草蓆還在才會在那裡醒來；區塊沒載入時先相信它還在
    atMat = !world_.loaded(mat->x, mat->z) || dynamic_cast<const MatBlock*>(&world_.blockAt(*mat));
    if (atMat) at = {mat->x + .5, mat->y + .4, mat->z + .5};
  }
  player_->respawn(at);
  settled_ = false;
  restored_ = atMat;  // 回到出生點時重新找地面高度
  entities_.each<Monster>([](Monster& m) { m.remove(); });
}

void Level::report(const GameEvent& e) {
  const QuestLog::Progress p = quests_.record(e);
  for (const auto* step : p.finished) {
    audio_.play(Sound::Quest);
    observer_.showToast("完成：" + step->title, quests_.current() ? "下一步：" + quests_.current()->detail : "方嶼的旅程還在繼續", nullptr);
  }
  for (const auto* badge : p.earned) {
    audio_.play(Sound::Quest, {.8, 1.2});
    observer_.showToast("旅人印記：" + badge->title, badge->detail, ItemRegistry::get().find(badge->icon));
  }
}

// ───────────────────────── 存檔 ─────────────────────────

void Level::save(ByteWriter& out) const {
  out.put(static_cast<u8>(settled_ || restored_));  // 0：還沒站穩，下次要重新找落腳處
  out.put(clock_.time());
  out.put(static_cast<i32>(clock_.day()));
  out.put(static_cast<u8>(weather_.raining()));
  out.put(weather_.left());
  out.put(seconds_);
  player_->save(out);
  quests_.save(out);
  lighthouses_.save(out);
  saveEdits(out);
  entities_.save(out);
}

void Level::load(ByteReader& in, u32 version) {
  restored_ = in.get<u8>() != 0;
  const double time = in.get<double>();
  clock_.set(time, in.get<i32>());
  const bool raining = in.get<u8>() != 0;
  weather_.restore(raining, in.get<double>());
  seconds_ = in.get<double>();
  player_->load(in, version);
  quests_.load(in);
  lighthouses_.load(in);
  loadEdits(in, version);
  entities_.load(in);
  env_ = Environment::at(clock_.time(), rain());
}

// 改動過的方塊以名稱對照表存檔，之後新增方塊也不會錯位
void Level::saveEdits(ByteWriter& out) const {
  const auto& edits = const_cast<World&>(world_).edits();
  std::vector<int> index(BlockTables::kMax, -1);
  std::vector<BlockId> palette;
  for (const auto& [pos, chunk] : edits)
    for (const auto& [at, id] : chunk)
      if (index[id] < 0) {
        index[id] = static_cast<int>(palette.size());
        palette.push_back(id);
      }
  out.put(static_cast<u32>(palette.size()));
  for (const BlockId id : palette) out.put(blockOf(id).key());
  out.put(static_cast<u32>(edits.size()));
  for (const auto& [pos, chunk] : edits) {
    out.put(pos.x);
    out.put(pos.z);
    out.put(static_cast<u32>(chunk.size()));
    for (const auto& [at, id] : chunk) {
      out.put(static_cast<u16>(at));
      out.put(static_cast<u16>(index[id]));
    }
  }
  out.put(static_cast<u32>(world_.blockEntities().size()));
  for (const auto& [pos, entity] : world_.blockEntities()) {
    out.put(static_cast<u8>(entity->kind()));
    out.put(pos);
    entity->save(out);
  }
}

void Level::loadEdits(ByteReader& in, u32 version) {
  world_.edits().clear();
  std::vector<BlockId> palette;
  for (u32 n = in.count(4); n > 0; n--) palette.push_back(BlockRegistry::get().find(in.text()));
  for (u32 n = in.count(12); n > 0; n--) {
    const int x = in.get<int>(), z = in.get<int>();
    ChunkEdits& chunk = world_.edits()[{x, z}];
    for (u32 k = in.count(version >= 2 ? 4 : 3); k > 0; k--) {
      const u16 at = in.get<u16>();
      const u16 which = version >= 2 ? in.get<u16>() : in.get<u8>();
      if (at >= kChunkVolume || which >= palette.size()) throw std::runtime_error("存檔裡的方塊資料有誤");
      chunk[at] = palette[which];
    }
  }
  for (u32 n = in.count(13); n > 0; n--) {
    const auto kind = static_cast<BlockEntity::Kind>(in.get<u8>());
    const BlockPos pos = in.blockPos();
    std::unique_ptr<BlockEntity> entity;
    if (kind == BlockEntity::Kind::Chest) entity = std::make_unique<ChestEntity>();
    else if (kind == BlockEntity::Kind::Kiln) entity = std::make_unique<KilnEntity>();
    else if (kind == BlockEntity::Kind::Dispenser) entity = std::make_unique<DispenserEntity>();
    else throw std::runtime_error("存檔裡有不認識的設施");
    entity->load(in);
    world_.addEntity(pos, std::move(entity));
  }
}

}  // namespace fy
