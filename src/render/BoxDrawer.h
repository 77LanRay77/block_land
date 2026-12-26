// 方嶼 — 用實例化繪製大量小方塊；場景與物品圖示共用
#pragma once

#include <initializer_list>

#include "render/BoxBatch.h"
#include "render/GL.h"

namespace fy {

class BoxDrawer {
 public:
  BoxDrawer();
  // 把幾個清單依序放進同一個緩衝
  void upload(std::initializer_list<const std::vector<BoxInstance>*> lists) const;
  void draw(const ShaderProgram& p, std::size_t first, std::size_t count) const;

 private:
  GlVertexArray array_;
  GlBuffer shape_, instances_;
};

}  // namespace fy
