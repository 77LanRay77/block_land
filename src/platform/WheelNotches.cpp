#include "platform/WheelNotches.h"

#include <algorithm>
#include <cmath>

namespace fy {

namespace {

constexpr double kPause = .1, kRest = .4;           // 停這麼久算滾完一次；慢慢推到一半時要等更久
constexpr double kFastest = .04;                    // 手指再快，一格也要這麼久
constexpr double kTouchFirst = 10, kTouchStep = 36;  // 觸控板滑多遠算一格
constexpr std::size_t kRemembered = 12;

}  // namespace

int WheelNotches::feed(Source source, double distance, double now) {
  if (distance == 0) return 0;
  const int way = distance > 0 ? 1 : -1;
  const double quiet = now - last_;
  double moved = std::abs(distance);
  last_ = now;
  if (source != source_ || settled(quiet)) {
    restart(source, way);
  } else if (way != way_) {
    against_ += moved;
    if (against_ < nudge()) return 0;  // 手指離開時的回彈，不算轉向
    moved = against_;
    restart(source, way);
  }
  against_ = 0;
  travel_ += moved;
  total_ += moved;
  events_++;

  const int before = given_;
  if (source == Source::Wheel) {
    given_ = static_cast<int>(std::ceil(travel_ - .001));  // 解析度高的滾輪會送出不到一格的零頭，一動就算那一格
  } else if (source == Source::Touch) {
    given_ = travel_ < kTouchFirst ? 0 : 1 + static_cast<int>((travel_ - kTouchFirst) / kTouchStep);
  } else if (const double need = given_ == 0 ? nudge() : (given_ + 1) * notch_; travel_ >= need) {
    // 第一格一動就給，之後每滾滿一格的長度再給一格。
    // 猛撥一下會被加速得很長，超出的部分要丟掉，才不會撥一格跳好幾格
    if (given_ > 0 && now - steppedAt_ < kFastest) travel_ = need;
    else given_++, steppedAt_ = now;
  }
  return (given_ - before) * way;
}

bool WheelNotches::settled(double quiet) const {
  if (quiet > kRest) return true;
  if (source_ == Source::Wheel || quiet <= kPause) return false;
  return source_ == Source::Touch || total_ >= notch_ / 2;  // 還沒滾滿半格就停住，多半是同一格還沒推完
}

void WheelNotches::restart(Source source, int way) {
  if (source_ == Source::Smooth) learn();
  source_ = source;
  way_ = way;
  given_ = events_ = 0;
  travel_ = total_ = against_ = 0;
}

// 每滾完一次就記下總長。大家多半一格一格地滾，所以最短的那幾次就是一格的長度；
// 取第三短而不是最短，才不會被輕輕碰到的那一下騙走
void WheelNotches::learn() {
  const bool familiar = recent_.size() >= 5;
  if (total_ < std::max(4.0, familiar ? notch_ * .3 : 0)) return;
  recent_.push_back(total_);
  if (recent_.size() > kRemembered) recent_.erase(recent_.begin());
  std::vector<double> sorted = recent_;
  std::sort(sorted.begin(), sorted.end());
  notch_ = std::max(8.0, sorted[recent_.size() < 5 ? 1 : 2]);
}

double WheelNotches::nudge() const { return source_ == Source::Smooth ? std::max(2.0, notch_ * .2) : source_ == Source::Touch ? kTouchFirst : 0; }

std::string WheelNotches::describe() const {
  if (events_ == 0) return "滾輪　還沒滾動過";
  constexpr const char* kNames[] = {"一般滾輪", "平滑滾輪", "觸控板"};
  const auto whole = [](double v) { return std::to_string(static_cast<int>(std::round(v))); };
  std::string text = std::string(kNames[static_cast<int>(source_)]) + "　上次 " + std::to_string(events_) + " 筆訊號，算 " + std::to_string(given_) + " 格";
  if (source_ != Source::Wheel) text += "　總長 " + whole(total_) + " 點";
  if (source_ == Source::Smooth) text += "（一格約 " + whole(notch_) + "）";
  return text;
}

}  // namespace fy
