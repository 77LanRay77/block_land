// 方嶼 — 訊號：硃砂線裡流動的強度，以及它怎麼在方塊之間傳遞
//
//   來源（拉桿、按鈕、壓力板、硃砂火把…）→ 硃砂線 → 機關（燈、門、活塞、發射器…）
//
// 強度從 0 到 15，在硃砂線上每走一格就弱 1。來源貼著的實心方塊會「帶電」，再轉給
// 四周的機關；硃砂線也能讓方塊帶電，但這份訊號不會再流進其他硃砂線，否則線路會透過
// 方塊互相餵飽，拿掉來源之後也熄不了。
#pragma once

#include <unordered_map>
#include <unordered_set>

#include "world/Block.h"

namespace fy {

namespace signal {

inline constexpr int kMax = 15;

// p 從 face 那一側收到多強的訊號；wires 為 false 時，不計算硃砂線給的
int from(const World& world, BlockPos p, int face, bool wires = true);
// 六側之中最強的一個；except 是不理會的那一側
int received(const World& world, BlockPos p, int except = -1, bool wires = true);
// 四周的區塊都載入了，看到的訊號才可靠；否則應該維持原狀
bool ready(const World& world, BlockPos p);

}  // namespace signal

// 硃砂線往哪些方向延伸。世界用它判斷訊號流向，網格產生器用它畫出形狀
struct WireShape {
  int sides = 0;   // 第 n 位元代表第 n 個 Direction
  int climbs = 0;  // 這些方向會沿著隔壁方塊的側面往上爬
};

// at(dx, dy, dz) 回傳相對位置的方塊編號
template <class At> WireShape wireShape(const BlockTables& t, At&& at) {
  WireShape shape;
  const bool open = !t.opaque[at(0, 1, 0)];  // 頭上沒有被蓋住，才爬得上去
  int count = 0;
  for (int d = 0; d < 4; d++) {
    const int x = kDirX[d], z = kDirZ[d];
    const BlockId side = at(x, 0, z);
    const bool up = open && t.wire[at(x, 1, z)];
    if (!up && !(t.wireSides[side] >> (d ^ 1) & 1) && !(!t.opaque[side] && t.wire[at(x, -1, z)])) continue;
    shape.sides |= 1 << d;
    if (up) shape.climbs |= 1 << d;
    count++;
  }
  if (count == 0) shape.sides = 0xF;  // 孤單的一點，向四方散開
  if (count == 1) shape.sides |= shape.sides & 0b0101 ? shape.sides << 1 : shape.sides >> 1;  // 只接一邊時，往對面也伸出去
  return shape;
}

// 相連的硃砂線一定要整片一起算。被通知到的線先記下來，等其他更新都處理完再結算，
// 所以同一刻裡不管動了幾處，每片線路都只算一次。
class WireNetwork {
 public:
  void touch(BlockPos p) { touched_.push_back(p); }
  bool settle(World& world);  // 沒有需要結算的線路就回傳 false

 private:
  struct Cell {
    BlockPos pos;
    int before, now = 0;
    std::array<int, 8> links{};  // 相連的線在 cells_ 裡的位置
    int count = 0;
  };
  void solve(World& world, BlockPos start);
  void alert(World& world, BlockPos p);  // 提醒兩格以內的機關重新看訊號

  std::vector<BlockPos> touched_;
  std::vector<Cell> cells_;
  std::unordered_map<BlockPos, int, BlockPosHash> index_;
  std::unordered_set<BlockPos, BlockPosHash> alerted_;
};

}  // namespace fy
