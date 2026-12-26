// 滾輪：不管是哪一種滑鼠，滾一格就是一格
#include "Test.h"
#include "core/Random.h"
#include "platform/Input.h"

using namespace fy;
using Source = WheelNotches::Source;

namespace {

// 模擬一顆有平滑捲動的滑鼠：每滾一格送出好幾筆小距離，glide 是停手後還會滑多久
struct SmoothMouse {
  double notch;  // 一格的總長（點）
  double glide = 0;
  double now = 10;
  WheelNotches wheel = {};

  // 連滾 count 格，每格花 seconds 秒；boost 是滾得快時被放大的倍數。回傳遊戲算出幾格
  int roll(int count, double seconds, double boost = 1) {
    int got = 0;
    double left = 0;
    constexpr double kFrame = 1 / 90.;
    const double end = std::abs(count) * seconds, pace = count * notch * boost / end;
    for (double t = 0; t < end || std::abs(left) > .5; t += kFrame, now += kFrame) {
      if (t < end) left += pace * std::min(kFrame, end - t);
      const double out = glide > 0 ? left * (1 - std::exp(-kFrame / glide)) : left;
      left -= out;
      got += wheel.feed(Source::Smooth, out, now);
    }
    return got;
  }
  void rest(double seconds) { now += seconds; }
};

}  // namespace

TEST("一般滾輪一筆就是一格，不受系統的加速影響") {
  Input in;
  double now = 5;
  for (int i = 0; i < 20; i++) {
    in.beginFrame();
    in.scroll(Source::Wheel, i % 2 ? 1 : -1, now += .3);
    CHECK_EQ(in.notches(), i % 2 ? 1 : -1);
    CHECK_EQ(in.wheel(), (i % 2 ? 1 : -1) * Input::kPointsPerNotch);
  }
  in.beginFrame();
  CHECK_EQ(in.notches(), 0);
  for (int i = 0; i < 3; i++) in.scroll(Source::Wheel, -1, now += .004);  // 同一幀裡滾了三格，一格都不能少
  in.scroll(Source::Wheel, -2, now += .004);
  CHECK_EQ(in.notches(), -5);
}

TEST("解析度高的滾輪把一格分成八份，加起來還是一格") {
  WheelNotches wheel;
  double now = 5;
  for (int notch = 0; notch < 6; notch++) {
    int got = 0;
    for (int i = 0; i < 8; i++) got += wheel.feed(Source::Wheel, .125, now += .01);
    CHECK_EQ(got, 1);
    if (notch == 3) now += 1;
  }
}

TEST("平滑捲動的滑鼠，一格一格滾就一格一格換") {
  for (const double notch : {10., 24., 40., 70., 110.})
    for (const double glide : {0., .05, .09}) {
      SmoothMouse mouse{notch, glide};
      Random r(static_cast<u32>(notch * 10 + glide * 1000));
      mouse.roll(1, .08);  // 第一次還不認識這顆滑鼠
      mouse.rest(.5);
      int wrong = 0;
      for (int i = 0; i < 40; i++) {
        const int way = r.chance(.3) ? -1 : 1;
        wrong += mouse.roll(way, r.range(.03, .2), r.range(.9, 1.15)) != way;
        mouse.rest(r.range(.25, .8));
      }
      CHECK_EQ(wrong, 0);
      CHECK_NEAR(mouse.wheel.notchSize(), notch, notch * .15);
    }
}

TEST("快速撥一格時距離會被放大，也還是只換一格") {
  for (const double notch : {12., 30., 80.}) {
    SmoothMouse mouse{notch};
    for (int i = 0; i < 6; i++) mouse.roll(1, .1), mouse.rest(.4);
    for (int i = 0; i < 10; i++) {
      CHECK_EQ(mouse.roll(1, .036, 2.6), 1);
      mouse.rest(.4);
    }
  }
}

TEST("一口氣連滾好幾格，換的格數也差不多") {
  for (const double notch : {12., 30., 80.})
    for (const double glide : {0., .06}) {
      SmoothMouse mouse{notch, glide};
      for (int i = 0; i < 6; i++) mouse.roll(1, .1), mouse.rest(.6);
      for (const int count : {2, 3, 5, 8}) {
        CHECK_NEAR(mouse.roll(count, .07), count, 1);
        mouse.rest(.6);
        CHECK_NEAR(mouse.roll(-count, .07), -count, 1);
        mouse.rest(.6);
      }
    }
}

TEST("輕輕碰到或放開時的回彈不會換格，真的往回滾就立刻反應") {
  SmoothMouse mouse{40};
  for (int i = 0; i < 6; i++) mouse.roll(1, .1), mouse.rest(.5);
  CHECK_EQ(mouse.wheel.feed(Source::Smooth, 2, mouse.now), 0);  // 手指擱上來
  mouse.rest(1);
  CHECK_EQ(mouse.roll(1, .1), 1);
  CHECK_EQ(mouse.wheel.feed(Source::Smooth, -3, mouse.now += .01), 0);  // 停下來時彈回一點點
  CHECK_EQ(mouse.wheel.feed(Source::Smooth, 3, mouse.now += .01), 0);
  mouse.rest(.02);
  CHECK_EQ(mouse.roll(-1, .1), -1);
  CHECK_NEAR(mouse.wheel.notchSize(), 40, 6);
}

TEST("滾輪放開自由轉的時候，也不會快到看不清楚") {
  SmoothMouse mouse{40};
  CHECK(mouse.roll(200, .005) <= 27);  // 一秒鐘轉了兩百格
  WheelNotches wheel;
  CHECK_EQ(wheel.feed(Source::Smooth, 0, 1), 0);
  CHECK_EQ(wheel.describe(), std::string("滾輪　還沒滾動過"));
}

TEST("觸控板滑過固定的距離才換一格") {
  WheelNotches pad;
  double now = 5;
  auto swipe = [&](double points) {
    int got = 0;
    for (int i = 0; i < 20; i++) got += pad.feed(Source::Touch, points / 20, now += .008);
    now += .5;
    return got;
  };
  CHECK_EQ(swipe(6), 0);
  CHECK_EQ(swipe(30), 1);
  CHECK_EQ(swipe(-30), -1);
  CHECK_EQ(swipe(120), 4);
  CHECK_EQ(swipe(-160), -5);
}
