// 方嶼 — 由小方塊組成的模型：物品、生物與載具共用
#pragma once

#include <string_view>
#include <vector>

#include "core/Color.h"

namespace fy {

// 模型裡的一個小方塊；座標為中心，單位由外層矩陣決定（通常 1/16 格）
struct ModelBox {
  double x, y, z, w, h, d;
  Color color;
  double glow = 0;
  double rx = 0, ry = 0, rz = 0;
};

// 可以轉動的部位（頭、手、腳…），子部位跟著父部位移動
struct ModelPart {
  std::string_view name;
  Vec3 pivot;
  std::vector<ModelBox> boxes;
  std::vector<ModelPart> children = {};
};
using Model = std::vector<ModelPart>;

struct Joint {
  double rx = 0, ry = 0, rz = 0, dx = 0, dy = 0, dz = 0;
};

// 某一刻的姿勢：部位名稱 → 關節角度
class Pose {
 public:
  Joint& operator[](std::string_view part) {
    for (auto& [name, joint] : joints_)
      if (name == part) return joint;
    return joints_.emplace_back(part, Joint{}).second;
  }
  const Joint* find(std::string_view part) const {
    for (const auto& [name, joint] : joints_)
      if (name == part) return &joint;
    return nullptr;
  }

 private:
  std::vector<std::pair<std::string_view, Joint>> joints_;
};

}  // namespace fy
