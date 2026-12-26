// 方嶼 — 物品圖示：啟動時把每個物品的 3D 模型拍成小圖，排在同一張貼圖裡
#pragma once

#include <unordered_map>

#include "item/Item.h"
#include "render/Renderer.h"

namespace fy {

// 介面用的小圖案，和物品一樣由小方塊堆成
enum class Symbol : u8 { Heart, Bowl, Bubble, Shield, Beacon, Home, Bag, Sun, Moon, Rain, Swift, Check, Lock, Gear, Seal, Dice, Trash, Count };

class IconAtlas {
 public:
  static constexpr int kCell = 128, kGrid = 16;
  struct Uv {
    float u0, v0, u1, v1;
  };

  explicit IconAtlas(Renderer& renderer);
  GLuint texture() const { return texture_.id(); }
  Uv of(const Item& item) const { return cell(item.index()); }
  Uv of(Symbol s) const { return cell(kGrid * kGrid - 1 - static_cast<int>(s)); }

 private:
  static Uv cell(int index);
  static const std::vector<ModelBox>& symbolModel(Symbol s);
  GlTexture texture_;
};

}  // namespace fy
