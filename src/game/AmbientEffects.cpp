#include "game/AmbientEffects.h"

#include "entity/Player.h"
#include "game/Level.h"
#include "world/BlockTypes.h"
#include "world/SignalBlocks.h"

namespace fy {

Random& AmbientEffects::random() const { return level_.particles().random(); }
void AmbientEffects::add(Particle p) const { level_.particles().add(std::move(p)); }

void AmbientEffects::update(double dt) {
  sampleBlocks(dt);
  fireflies(dt);
  precipitation(dt);
  bubbles(dt);
}

void AmbientEffects::sampleBlocks(double dt) {
  const World& w = level_.world();
  Random& r = random();
  const BlockPos c = BlockPos::of(level_.player().eye());
  const int n = static_cast<int>(std::min(700.0, 15000 * dt) * level_.particles().density);
  for (int i = 0; i < n; i++) {
    const int dx = r.below(29) - 14, dy = r.below(19) - 9, dz = r.below(29) - 14;
    const BlockPos p = c.offset(dx, dy, dz);
    if (const BlockId id = w.get(p)) emitFrom(p, id);
  }
}

void AmbientEffects::flame(const Vec3& at, bool smoke) {
  Random& r = random();
  Particle f;
  f.pos = at + Vec3{r.range(-.03, .03), 0, r.range(-.03, .03)};
  f.velocity.y = r.range(.3, .7);
  f.life = r.range(.35, .7);
  f.size = r.range(.05, .085);
  f.color = {1, .62, .2, .95};
  f.emission = 2.4;
  f.grow = -.6;
  add(std::move(f));
  if (!smoke) return;
  Particle s;
  s.pos = at + Vec3{0, .1, 0};
  s.velocity = {r.range(-.1, .1), r.range(.4, .8), 0};
  s.life = r.range(.8, 1.5);
  s.size = .06;
  s.color = {.32, .3, .3, .3};
  s.grow = 1.4;
  add(std::move(s));
}

void AmbientEffects::spark(const Vec3& at) {
  Random& r = random();
  Particle q;
  q.pos = at + Vec3{r.range(-.12, .12), r.range(-.02, .06), r.range(-.12, .12)};
  q.velocity = {r.range(-.12, .12), r.range(.15, .5), r.range(-.12, .12)};
  q.life = r.range(.4, .9);
  q.size = r.range(.018, .032);
  q.color = {1, .24, .1, .9};
  q.emission = 2;
  add(std::move(q));
}

void AmbientEffects::emitFrom(BlockPos p, BlockId id) {
  Random& r = random();
  const World& w = level_.world();
  const Block& b = blockOf(id);
  const Vec3 corner{double(p.x), double(p.y), double(p.z)};
  const bool openAbove = w.get(p.up()) == block::air;

  if (const auto at = b.flamePosition()) return flame(corner + *at, r.chance(.3));
  if (const auto* wire = dynamic_cast<const WireBlock*>(&b)) {  // 訊號越強，火星越多
    if (r.chance(wire->strength() / 40.0)) spark(corner + Vec3{.5, .08, .5});
    return;
  }
  if (const auto* torch = dynamic_cast<const SignalTorchBlock*>(&b)) {
    const BlockBox& tip = b.props().boxes.back();
    if (torch->lit() && r.chance(.5)) spark(corner + Vec3{(tip.x0 + tip.x1) / 32, tip.y1 / 16, (tip.z0 + tip.z1) / 32});
    return;
  }
  if (const auto* kiln = dynamic_cast<const KilnBlock*>(&b); kiln && kiln->lit()) {
    const int d = static_cast<int>(kiln->facing());
    const double side = r.range(-.2, .2);
    flame(corner + Vec3{.5 + kDirX[d] * .54 + side * std::abs(kDirZ[d]), r.range(.15, .4), .5 + kDirZ[d] * .54 + side * std::abs(kDirX[d])}, false);
    Particle s;
    s.pos = corner + Vec3{.5, 1.05, .4};
    s.velocity.y = r.range(.5, .9);
    s.life = r.range(1, 2);
    s.size = .12;
    s.color = {.5, .48, .48, .3};
    s.grow = 1.5;
    return add(std::move(s));
  }

  Particle q;
  if (b.fluid() == Fluid::Lava) {
    if (!openAbove || !r.chance(.25)) return;
    q.pos = corner + Vec3{r.next(), .95, r.next()};
    q.velocity = {r.range(-.5, .5), r.range(1, 3), r.range(-.5, .5)};
    q.life = r.range(.5, 1);
    q.size = r.range(.04, .08);
    q.color = {1, .5, .14};
    q.emission = 2.4;
    q.gravity = 6;
  } else if (id == block::spring) {
    if (!openAbove || !r.chance(.5)) return;
    q.pos = corner + Vec3{r.next(), .95, r.next()};
    q.velocity = {r.range(-.1, .1), r.range(.25, .6), r.range(-.1, .1)};
    q.life = r.range(2, 3.6);
    q.size = r.range(.22, .4);
    q.color = {.93, .97, .97, .2};
    q.grow = 1.4;
  } else if (id == block::cherryLeaves) {
    if (!r.chance(.05) || w.get(p.down()) != block::air) return;
    q.pos = corner + Vec3{r.next(), -.02, r.next()};
    q.velocity = {r.range(.1, .5), -.55, r.range(-.3, .3)};
    q.life = r.range(5, 9);
    q.size = r.range(.035, .055);
    q.color = r.pick({Color(1, .74, .83), Color(1, .85, .9), Color(.98, .66, .78)});
    q.layer = -2;
    q.spin = r.range(-2, 2);
    q.collides = true;
    q.fade = false;
    q.behavior = [](Particle& petal, double dt) {  // 花瓣左右飄
      petal.velocity.x += std::sin(petal.age * 2 + petal.life * 9) * dt * .9;
      petal.velocity.y = -.55 + std::sin(petal.age * 3) * .2;
    };
  } else if (id == block::camphorLeaves || id == block::cypressLeaves) {
    if (!r.chance(.004) || w.get(p.down()) != block::air) return;
    q.pos = corner + Vec3{r.next(), -.02, r.next()};
    q.velocity = {r.range(.1, .4), -.7, r.range(-.2, .2)};
    q.life = r.range(4, 7);
    q.size = .045;
    q.color = id == block::cypressLeaves ? Color(.34, .46, .28) : r.pick({Color(.62, .66, .24), Color(.72, .5, .22)});
    q.layer = -2;
    q.spin = r.range(-2, 2);
    q.collides = true;
    q.fade = false;
  } else if (id == block::dawnOre || id == block::crystal || id == block::dawnLamp || id == block::beaconLit) {
    if (!r.chance(.22)) return;
    q.pos = corner + Vec3{r.range(-.1, 1.1), r.range(0, 1.1), r.range(-.1, 1.1)};
    q.velocity.y = r.range(.1, .4);
    q.life = r.range(.8, 1.8);
    q.size = r.range(.025, .05);
    q.color = {1, .78, .5, .9};
    q.emission = 2.2;
  } else if (id == block::glowcap) {
    if (!r.chance(.1)) return;
    q.pos = corner + Vec3{r.next(), r.range(.3, .8), r.next()};
    q.velocity.y = r.range(.05, .25);
    q.life = r.range(1.2, 2.4);
    q.size = .03;
    q.color = {.4, 1, .8, .8};
    q.emission = 1.6;
  } else {
    return;
  }
  add(std::move(q));
}

// 夜晚的草地與水邊
void AmbientEffects::fireflies(double dt) {
  Random& r = random();
  if (level_.environment().night < .6 || level_.rain() > .2 || !r.chance(dt * 9 * level_.particles().density)) return;
  const World& w = level_.world();
  const Vec3& c = level_.player().pos();
  const double x = c.x + r.range(-18, 18), z = c.z + r.range(-18, 18);
  const int bx = floorInt(x), bz = floorInt(z);
  if (!w.lit(bx, bz)) return;
  const Biome b = w.biome(bx, bz);
  if (b != Biome::Meadow && b != Biome::Camphor && b != Biome::Bamboo && b != Biome::River && b != Biome::Tea && b != Biome::Cherry) return;
  // 從玩家高度往下找地面，樹林裡也看得到
  int y = floorInt(c.y) + 6;
  while (y > c.y - 12 && !w.blockAt({bx, y, bz}).solid()) y--;
  if (w.blockAt({bx, y + 1, bz}).fluid() != Fluid::None || y <= c.y - 12) return;
  Particle p;
  p.pos = {x, y + r.range(1.4, 3), z};
  p.life = r.range(4, 8);
  p.size = .045;
  p.color = {.78, 1, .32};
  p.emission = 3;
  p.light = 0;
  p.behavior = [](Particle& f, double) {  // 一明一滅地繞圈
    f.velocity = {std::sin(f.age * .9 + f.life * 5) * .5, std::sin(f.age * 1.3 + f.life) * .22, std::cos(f.age * .7 + f.life * 7) * .5};
    f.emission = 3.4 * std::pow(std::max(0.0, std::sin(f.age * 2.1 + f.life * 3)), 2);
    f.color.a = std::min(1.0, f.emission);
  };
  add(std::move(p));
}

void AmbientEffects::precipitation(double dt) {
  const double rain = level_.rain();
  if (rain < .05 || level_.player().eyeFluid() != Fluid::None) return;
  Random& r = random();
  const World& w = level_.world();
  const Vec3 c = level_.player().eye();
  const int count = static_cast<int>(rain * 900 * dt * level_.particles().density + r.next());
  for (int i = 0; i < count; i++) {
    const double d = 15 * std::sqrt(r.next()), a = r.range(0, kTau), x = c.x + std::cos(a) * d, z = c.z + std::sin(a) * d;
    const int bx = floorInt(x), bz = floorInt(z);
    if (!w.lit(bx, bz)) continue;
    const double top = c.y + r.range(5, 11);
    if ((w.light(BlockPos::of({x, top, z})) >> 4) < 15) continue;  // 有屋頂或樹蔭
    const Biome biome = w.biome(bx, bz);
    const bool snow = biome == Biome::Snow || (biome == Biome::Alpine && c.y > 92);
    // 找出會落在哪裡，粒子到地面就結束
    int ground = floorInt(top);
    while (ground > c.y - 14 && !w.blockAt({bx, ground, bz}).solid() && w.blockAt({bx, ground, bz}).fluid() == Fluid::None) ground--;
    const double fall = top - ground - 1;
    if (fall <= .5) continue;
    Particle p;
    p.pos = {x, top, z};
    if (snow) {
      p.velocity = {r.range(-.7, .3), -r.range(1.8, 2.6), r.range(-.5, .5)};
      p.life = std::min(6.0, fall / -p.velocity.y);
      p.size = r.range(.03, .055);
      p.color = {.96, .98, 1, .9};
    } else {
      p.velocity = {-1.2, -r.range(19, 23), .4};
      p.life = fall / -p.velocity.y;
      p.size = .34;
      p.layer = -3;
      p.u = -1.2 / 21;
      p.v = .4 / 21;
      p.color = {.72, .82, .92, .34};
      p.fade = false;
      if (r.chance(.35) && d < 9) {  // 落地的小水花
        Particle s;
        s.pos = {x + p.velocity.x * p.life, ground + 1.03, z + p.velocity.z * p.life};
        s.velocity = {r.range(-.6, .6), r.range(.8, 1.6), r.range(-.6, .6)};
        s.life = .28;
        s.size = .028;
        s.color = {.8, .9, 1, .5};
        s.gravity = 8;
        add(std::move(s));
      }
    }
    add(std::move(p));
  }
}

void AmbientEffects::bubbles(double dt) {
  Random& r = random();
  const Player& player = level_.player();
  if (player.eyeFluid() != Fluid::Water || !r.chance(dt * 5)) return;
  Particle p;
  p.pos = player.pos() + Vec3{r.range(-6, 6), r.range(-1, 3), r.range(-6, 6)};
  p.velocity.y = r.range(.3, .9);
  p.life = r.range(1, 2.4);
  p.size = r.range(.015, .04);
  p.color = {.8, .96, 1, .5};
  add(std::move(p));
}

}  // namespace fy
