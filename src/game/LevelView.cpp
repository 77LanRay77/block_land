#include "game/LevelView.h"

#include "game/Level.h"

namespace fy {

void LevelView::update(const Level& level, double dt) {
  time_ += dt;
  player_.update(level, dt);
  // 走進洞穴時，眼睛會慢慢適應黑暗
  const double sky = (level.world().light(BlockPos::of(level.player().eye())) >> 4) / 15.0;
  exposure_ += (.82 + (1 - sky) * .26 - exposure_) * approach(1.2, dt);
  const Player& p = level.player();
  const double weak = p.alive() && !p.building() ? saturate((6 - p.health()) / 6) * (.35 + .1 * std::sin(time_ * 5)) : 0;
  hurt_ += (std::max(weak, p.hurtTime() > 0 ? .75 : 0.0) - hurt_) * approach(p.hurtTime() > 0 ? 18 : 5, dt);
}

void LevelView::addTarget(const Level& level) {
  const Player& p = level.player();
  if (const auto dig = p.digging(); dig && dig->progress > .02) {
    const int light = level.world().light(p.target() ? p.target()->adjacent() : dig->pos.up());
    frame_.crack = CrackOverlay{dig->pos, level.world().get(dig->pos), std::clamp(static_cast<int>(dig->progress * 8), 0, 7), (light >> 4) / 15.0, (light & 15) / 15.0};
  }
  const auto& hit = p.target();
  if (!hit || p.targetEntity()) return;
  std::vector<BlockBox> shape;
  level.world().blockAt(hit->pos).collisionBoxes(level.world(), hit->pos, shape);
  constexpr double pad = .002;
  for (const BlockBox& b : shape) frame_.outline.push_back({hit->pos.x + b.x0 / 16. - pad, hit->pos.y + b.y0 / 16. - pad, hit->pos.z + b.z0 / 16. - pad, hit->pos.x + b.x1 / 16. + pad, hit->pos.y + b.y1 / 16. + pad, hit->pos.z + b.z1 / 16. + pad});
}

void LevelView::render(Level& level, const Options& o, const Window& window) {
  Frame& f = frame_;
  f.camera = o.camera ? *o.camera : player_.camera(level, o.player);
  f.env = level.environment();
  f.time = time_;
  f.fogEnd = o.viewDistance * 16 - 6;
  const BlockPos eye = BlockPos::of(f.camera.pos);
  f.eyeSky = (level.world().light(eye) >> 4) / 15.0;
  f.eyeFluid = level.world().fluidAt(f.camera.pos);
  f.exposure = o.camera ? .82 : exposure_;
  f.wind = 1 + level.rain() * 1.3;
  f.flicker = .95 + .05 * std::sin(time_ * 9.1) * std::sin(time_ * 5.3 + 1);
  f.hurt = o.camera ? 0 : hurt_;
  f.blur = o.blur;
  f.fade = std::max(o.fade, level.sleepFade());
  if (!o.camera && level.world().blockAt(BlockPos::of(f.camera.pos)).opaque()) f.fade = std::max(f.fade, .97);  // 被沙子埋住時看不到外面
  f.blocks.clear();
  f.heldBlocks.clear();
  f.crack.reset();
  f.outline.clear();
  f.beams.clear();
  f.lights.clear();
  boxes_.clear();

  EntityPainter painter(boxes_, f);
  level.entities().draw(painter);
  for (const Slide& s : level.world().slides()) {  // 活塞推動中的方塊
    const Vec3 at = s.to.center() - normalOf(s.face) * (1 - level.world().progressOf(s));
    const int to = level.world().light(s.to), from = level.world().light(step(s.to, oppositeFace(s.face)));
    painter.block(s.shown, at, 0, 1, {std::max(to >> 4, from >> 4) / 15.0, std::max(to & 15, from & 15) / 15.0}, s.to);
  }
  if (!o.camera) {
    player_.draw(level, o.player, painter, boxes_, f);
    if (o.showTarget && level.player().alive()) addTarget(level);
  }
  level.lighthouses().addBeams(f.beams, f.camera.pos, f.env, f.time);
  level.collectFlashes(f.lights);
  painter.finish();
  f.boxes = &boxes_;
  f.particles = &level.particles();
  renderer_->render(level.world(), f, window);
}

}  // namespace fy
