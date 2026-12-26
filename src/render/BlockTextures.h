// 方嶼 — 方塊貼圖陣列：啟動時由筆刷程式即時繪製，不需要任何圖檔
#pragma once

#include "core/ThreadPool.h"
#include "render/GL.h"

namespace fy {

class BlockTextures {
 public:
  explicit BlockTextures(ThreadPool& pool);
  GLuint id() const { return texture_.id(); }

  // 只產生像素、不需要 OpenGL；依登錄表的貼圖順序排列
  static std::vector<unsigned char> paintAll(ThreadPool& pool);

 private:
  GlTexture texture_;
};

}  // namespace fy
