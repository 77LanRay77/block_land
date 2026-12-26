// 方嶼 — 生物繪製工具：把世界座標轉成相對相機，並收集方塊、光源
#pragma once

#include "render/Renderer.h"

namespace fy {

class EntityPainter {
 public:
  EntityPainter(BoxBatch& batch, Frame& frame) : batch_(batch), frame_(frame), eye_(frame.camera.pos), forward_(frame.camera.forward()) {}

  // 在世界座標放一個模型；scale 通常是 1/16（模型以 1/16 格為單位）
  Affine place(const Vec3& at, double yaw, double scale = 1.0 / 16, double pitch = 0, double roll = 0) const {
    const Vec3 p = at - eye_;
    return Affine::place(p.x, p.y, p.z, yaw, scale, pitch, roll);
  }
  void boxes(const Affine& at, const std::vector<ModelBox>& list, const Shade& shade) { batch_.add(at, list, shade); }
  void box(const Affine& at, const ModelBox& b, const Shade& shade) { batch_.add(at, b, shade); }
  void model(const Affine& at, const Model& m, const Pose& pose, const Shade& shade) { batch_.add(at, m, pose, shade); }
  // cell：這個方塊屬於世界裡的哪一格（活塞推動中的方塊），明暗才會和旁邊的地形一致
  void block(BlockId id, const Vec3& center, double yaw, double scale, const Shade& shade, std::optional<BlockPos> cell = {}) {
    const Vec3 p = center - eye_;
    frame_.blocks.push_back({id, Mat4::trs(p.x, p.y, p.z, yaw, 0, 0, scale), shade.sky, shade.block, cell});
  }
  void light(const Vec3& at, double radius) { lights_.push_back({at, radius}); }

  // 太遠或在背後就不用畫
  bool visible(const Vec3& center, double size, double limit) const {
    const Vec3 d = center - eye_;
    const double distance = d.length();
    return distance < limit && (distance < 9 || d.dot(forward_) > distance * .12 - size);
  }
  const Vec3& eye() const { return eye_; }
  double time() const { return frame_.time; }
  double fogEnd() const { return frame_.fogEnd; }

  // 顯示卡一次只處理四盞動態光源，挑最重要的
  void finish() {
    auto weight = [this](const PointLight& l) { return (l.pos - eye_).length() - l.radius * 1.5; };
    std::sort(lights_.begin(), lights_.end(), [&](const PointLight& a, const PointLight& b) { return weight(a) < weight(b); });
    if (lights_.size() > 4) lights_.resize(4);
    frame_.lights.insert(frame_.lights.end(), lights_.begin(), lights_.end());
  }

 private:
  BoxBatch& batch_;
  Frame& frame_;
  Vec3 eye_, forward_;
  std::vector<PointLight> lights_;
};

}  // namespace fy
