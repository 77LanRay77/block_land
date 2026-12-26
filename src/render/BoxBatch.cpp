#include "render/BoxBatch.h"

namespace fy {

void BoxBatch::clear() {
  for (auto& l : layers_) l.clear();
  layer_ = Layer::World;
}

void BoxBatch::add(const Affine& at, const ModelBox& b, const Shade& s) {
  const Affine a = at.then(b.x, b.y, b.z, b.rx, b.ry, b.rz);
  BoxInstance& i = layers_[static_cast<std::size_t>(layer_)].emplace_back();
  // 單位立方體的原點在角落，平移半個邊長讓模型座標落在中心
  auto row = [&](int r) {
    const double x = a.m[r] * b.w, y = a.m[r + 1] * b.h, z = a.m[r + 2] * b.d;
    return std::array<float, 4>{float(x), float(y), float(z), float(a.m[r + 3] - (x + y + z) * .5)};
  };
  i.rowX = row(0);
  i.rowY = row(4);
  i.rowZ = row(8);
  i.color = {float(b.color.r), float(b.color.g), float(b.color.b), float(b.glow * s.glow)};
  i.light = {float(s.sky), float(s.block), float(s.hurt), 0};
}

void BoxBatch::add(const Affine& at, const std::vector<ModelBox>& boxes, const Shade& shade) {
  for (const ModelBox& b : boxes) add(at, b, shade);
}

void BoxBatch::add(const Affine& at, const Model& model, const Pose& pose, const Shade& shade) {
  for (const ModelPart& p : model) {
    const Joint* j = pose.find(p.name);
    const Affine a = j ? at.then(p.pivot.x + j->dx, p.pivot.y + j->dy, p.pivot.z + j->dz, j->rx, j->ry, j->rz) : at.then(p.pivot.x, p.pivot.y, p.pivot.z);
    add(a, p.boxes, shade);
    if (!p.children.empty()) add(a, p.children, pose, shade);
  }
}

}  // namespace fy
