// 方嶼 — 物理：碰撞、移動與射線
#pragma once

#include <optional>

#include "world/World.h"

namespace fy {

// 會移動的東西（玩家、生物、掉落物）共用的身體
struct Body {
  Vec3 pos;  // 腳底中心
  double halfWidth = .3, height = 1.8;
  bool onGround = false;
  bool hitX = false, hitY = false, hitZ = false;  // 這次移動是否撞到東西
  double stepped = 0;                             // 這次自動跨上的高度

  AABB box() const { return {pos.x - halfWidth, pos.y, pos.z - halfWidth, pos.x + halfWidth, pos.y + height, pos.z + halfWidth}; }
};

struct RayHit {
  BlockPos pos;
  BlockId id = 0;
  int face = 2;  // 命中面，編號同 kFaceNormal
  double distance = 0;
  Vec3 point;

  BlockPos adjacent() const { return pos.offset(kFaceNormal[face][0], kFaceNormal[face][1], kFaceNormal[face][2]); }
};

class Physics {
 public:
  explicit Physics(const World& world) : world_(world) {}

  // 逐軸移動並處理碰撞；step 為可自動跨上的高度
  void move(Body& body, const Vec3& delta, double step = 0) const;
  bool blocked(const AABB& box) const;
  // 第一個命中的方塊；fluids 為真時也會停在水源方塊
  std::optional<RayHit> raycast(const Vec3& origin, const Vec3& direction, double reach, bool fluids = false) const;
  // 兩點之間沒有不透光方塊阻擋
  bool canSee(const Vec3& from, const Vec3& to) const;

 private:
  void collect(const AABB& area) const;
  Vec3 sweep(Body& body, Vec3 delta) const;

  const World& world_;
  mutable std::vector<AABB> hits_;      // 重複使用，避免每幀配置記憶體
  mutable std::vector<BlockBox> shape_;
};

}  // namespace fy
