// 方嶼 — 著色方塊批次：生物、道具與手持物都由許多小方塊組成，一次送進顯示卡
#pragma once

#include <vector>

#include "model/Model.h"

namespace fy {

// 模型表面的受光狀態
struct Shade {
  double sky = 1, block = 0;  // 0–1
  double hurt = 0;            // 受傷泛紅
  double glow = 1;            // 自發光倍率
};

struct BoxInstance {
  std::array<float, 4> rowX, rowY, rowZ;
  std::array<float, 4> color;  // rgb + 自發光
  std::array<float, 4> light;  // 天光、方塊光、受傷、保留
};
static_assert(sizeof(BoxInstance) == 80);

class BoxBatch {
 public:
  enum class Layer { World, ShadowOnly, Held };  // ShadowOnly：第一人稱時自己的影子

  void clear();
  void setLayer(Layer l) { layer_ = l; }
  void add(const Affine& at, const ModelBox& box, const Shade& shade);
  void add(const Affine& at, const std::vector<ModelBox>& boxes, const Shade& shade);
  void add(const Affine& at, const Model& model, const Pose& pose, const Shade& shade);

  const std::vector<BoxInstance>& layer(Layer l) const { return layers_[static_cast<std::size_t>(l)]; }

 private:
  Layer layer_ = Layer::World;
  std::array<std::vector<BoxInstance>, 3> layers_;
};

}  // namespace fy
