#include "render/Particles.h"

namespace fy {

void Particles::add(Particle p) {
  if (list_.size() >= kLimit) return;
  if (p.light < 0) p.light = world_.light(BlockPos::of(p.pos));
  p.age = 0;
  list_.push_back(std::move(p));
}

Color Particles::tintOf(BlockId id, int x, int z) const {
  const Tint tint = blockOf(id).props().tint;
  if (tint == Tint::None) return {1, 1, 1};
  const Chunk* c = world_.chunk(x >> 4, z >> 4);
  if (!c || !c->hasBlocks()) return {.5, .7, .3};
  const u16 v = (tint == Tint::Grass ? c->data->grassTint : c->data->foliageTint)[(z & 15) << 4 | (x & 15)];
  return {(v & 31) / 31.0, (v >> 5 & 63) / 63.0, (v >> 11) / 31.0};
}

int Particles::brightestAround(BlockPos p) const {
  const int a = world_.light(p), b = world_.light(p.up());
  return std::max(a >> 4, b >> 4) << 4 | std::max(a & 15, b & 15);
}

void Particles::chip(BlockPos p, BlockId id, const Vec3& from, double spread, int light) {
  const Block& b = blockOf(id);
  const auto& faces = BlockRegistry::get().tables().textures[id];
  const bool grass = id == block::grass;
  constexpr double kPiece = .16;
  Particle c;
  c.pos = from;
  c.velocity.x = (from.x - p.x - .5) * 3 * spread + random_.range(-.5, .5);
  c.velocity.y = 1.4 * spread + random_.range(0, 1.8);
  c.velocity.z = (from.z - p.z - .5) * 3 * spread + random_.range(-.5, .5);
  c.life = random_.range(.5, 1);
  c.size = random_.range(.05, .11);
  if (b.props().cutout || b.props().render == RenderType::Leaves || grass) c.color = tintOf(id, p.x, p.z);
  c.layer = faces[grass ? 0 : 2];
  c.u = random_.range(0, 1 - kPiece);
  c.v = random_.range(0, 1 - kPiece);
  c.uvSize = kPiece;
  c.gravity = 15;
  c.collides = true;
  c.fade = false;
  c.light = light;
  add(std::move(c));
}

void Particles::blockBits(BlockPos p, BlockId id, int count, double spread) {
  const int light = brightestAround(p);
  for (int i = 0; i < count * density; i++) {
    const double x = random_.next(), y = random_.next(), z = random_.next();
    chip(p, id, {p.x + x, p.y + y, p.z + z}, spread, light);
  }
}

void Particles::blockChips(BlockPos p, BlockId id, const Vec3& at, int count) {
  const int light = brightestAround(p);
  for (int i = 0; i < count * density; i++) {
    const double x = random_.range(-.15, .15), y = random_.range(-.15, .15), z = random_.range(-.15, .15);
    chip(p, id, at + Vec3{x, y, z}, 1, light);
  }
}

void Particles::puff(const Vec3& at, const Color& color, int count, const PuffStyle& s) {
  for (int i = 0; i < count * density; i++) {
    const double a = random_.range(0, kTau), speed = s.speed * random_.next(), half = s.radius / 2;
    Particle p;
    p.pos.x = at.x + random_.range(-half, half);
    p.pos.y = at.y + random_.range(-half, half);
    p.pos.z = at.z + random_.range(-half, half);
    p.velocity = {std::cos(a) * speed, s.up * random_.next(), std::sin(a) * speed};
    p.life = s.life * random_.range(.6, 1.2);
    p.size = s.size * random_.range(.7, 1.3);
    p.color = color.withAlpha(s.alpha);
    p.grow = s.grow;
    p.drag = 1.5;
    p.emission = s.emission;
    add(std::move(p));
  }
}

void Particles::splash(const Vec3& at, int count) {
  for (int i = 0; i < count * density; i++) {
    Particle p;
    p.pos.x = at.x + random_.range(-.3, .3);
    p.pos.y = at.y;
    p.pos.z = at.z + random_.range(-.3, .3);
    p.velocity.x = random_.range(-1.5, 1.5);
    p.velocity.y = random_.range(1.5, 4.5);
    p.velocity.z = random_.range(-1.5, 1.5);
    p.life = random_.range(.5, .8);
    p.size = random_.range(.05, .09);
    p.color = {.75, .92, 1, .8};
    p.gravity = 12;
    add(std::move(p));
  }
}

void Particles::update(double dt) {
  const auto& solid = BlockRegistry::get().tables().solid;
  auto blocked = [&](double x, double y, double z) { return solid[world_.get(floorInt(x), floorInt(y), floorInt(z))] != 0; };
  std::size_t kept = 0;
  for (std::size_t i = 0; i < list_.size(); i++) {
    Particle& p = list_[i];
    p.age += dt;
    if (p.age >= p.life) continue;
    p.velocity.y -= p.gravity * dt;
    if (p.drag > 0) p.velocity *= std::max(0.0, 1 - p.drag * dt);
    Vec3 next = p.pos + p.velocity * dt;
    if (p.collides) {
      if (blocked(next.x, p.pos.y, next.z)) {
        p.velocity.x *= -.2;
        p.velocity.z *= -.2;
        next.x = p.pos.x;
        next.z = p.pos.z;
      }
      if (blocked(next.x, next.y, next.z)) {
        p.velocity = {p.velocity.x * .6, 0, p.velocity.z * .6};
        next.y = p.pos.y;
      }
    }
    p.pos = next;
    p.rotation += p.spin * dt;
    if (p.behavior) p.behavior(p, dt);
    if (kept != i) list_[kept] = std::move(p);
    kept++;
  }
  list_.resize(kept);
}

const std::vector<ParticleInstance>& Particles::instances(const Vec3& eye) {
  instances_.clear();
  instances_.reserve(list_.size());
  for (const Particle& p : list_) {
    const double f = p.age / p.life;
    const double alpha = p.fade ? p.color.a * std::min(1.0, (1 - f) * 2.2) * std::min(1.0, f * 12 + .2) : p.color.a;
    const double size = p.size * (1 + p.grow * f) * (p.fade ? 1 : std::min(1.0, (1 - f) * 3));
    const Vec3 r = p.pos - eye;
    instances_.push_back({{float(r.x), float(r.y), float(r.z), float(size)},
                          {float(p.color.r), float(p.color.g), float(p.color.b), float(alpha)},
                          {float(p.layer), float(p.u), float(p.v), float(p.uvSize)},
                          {float((p.light >> 4) / 15.0), float((p.light & 15) / 15.0), float(p.emission), float(p.rotation)}});
  }
  return instances_;
}

}  // namespace fy
