// 方嶼 — 把滾輪的訊號換算成「滾了幾格」
//
// 同樣滾一格，每種裝置送來的東西差很多：
//   一般滾輪  一格一筆，但距離被系統加速過，慢慢滾只有 0.1 行
//   平滑滾輪  驅動程式把一格拆成一長串小距離，總長因滑鼠與設定而異
//   觸控板    連續的手勢，沒有「格」可言，滑過固定的距離就算一格
// 遊戲只想知道滾了幾格，這些差異都留在這裡處理。
#pragma once

#include <string>
#include <vector>

#include "core/Math.h"

namespace fy {

class WheelNotches {
 public:
  enum class Source : u8 { Wheel, Smooth, Touch };

  // distance：一般滾輪是格數，其他是點，往上為正；now 是訊號發生的時間（秒）。
  // 回傳這筆訊號讓滾輪前進了幾格
  int feed(Source source, double distance, double now);

  double notchSize() const { return notch_; }  // 平滑滾輪的一格大約多長（點）
  std::string describe() const;                // 最近一次滾動的情形，顯示在效能資訊裡

 private:
  bool settled(double quiet) const;  // 上一次滾動已經告一段落
  void restart(Source source, int way);
  void learn();
  double nudge() const;  // 至少要動這麼多才算數，避免輕輕碰到就換格

  Source source_ = Source::Wheel;
  int way_ = 1, given_ = 0, events_ = 0;  // 方向、這次滾動算了幾格、收到幾筆訊號
  double travel_ = 0, total_ = 0;         // 用來算格數的距離、實際的總長
  double against_ = 0;                    // 往反方向的小回彈
  double last_ = -1e9, steppedAt_ = -1e9;
  double notch_ = 40;
  std::vector<double> recent_ = {40};     // 最近幾次滾動的總長；還不認識這顆滑鼠時先猜 40
};

}  // namespace fy
