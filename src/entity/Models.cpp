#include "entity/Models.h"

namespace fy::models {

namespace {

using Boxes = std::vector<ModelBox>;

// 組合零散的方塊與左右對稱的方塊
class BoxList {
 public:
  BoxList(std::initializer_list<ModelBox> boxes) : boxes_(boxes) {}
  BoxList& add(const ModelBox& b) {
    boxes_.push_back(b);
    return *this;
  }
  // 以右半邊為準，自動補上鏡像的左半邊
  BoxList& pair(const ModelBox& right) {
    boxes_.push_back(right);
    ModelBox left = right;
    left.x = -left.x;
    left.ry = -left.ry;
    left.rz = -left.rz;
    boxes_.push_back(left);
    return *this;
  }
  operator Boxes() const { return boxes_; }  // NOLINT：讓定義讀起來像一般清單

 private:
  Boxes boxes_;
};

void addLegs(Model& m, double x, double y, double front, double back, const Boxes& boxes) {
  m.push_back({"fl", {-x, y, -front}, boxes});
  m.push_back({"fr", {x, y, -front}, boxes});
  m.push_back({"bl", {-x, y, back}, boxes});
  m.push_back({"br", {x, y, back}, boxes});
}

Model buildDeer() {
  BoxList body{{0, 0, 0, 7.2, 7, 14.5, 0xb06a34}, {0, -3.2, 0, 6, 1.4, 12, 0xecd9bd}, {0, .8, 7.3, 4.6, 4.4, .8, 0xf5ead6}, {0, 2.2, 8, 1.8, 3.2, 1.2, 0x7c4a26}, {0, 3.5, 0, 1.6, .5, 13, 0x8a4f26}};
  constexpr double kSpots[][2] = {{-4.6, 1.6}, {-2, 2.2}, {.6, 1.4}, {3.2, 2.2}, {5.4, 1.2}, {-3.2, -.6}, {-.4, -.4}, {2.2, -.8}, {4.6, -.6}};
  for (const auto& [z, y] : kSpots) body.pair({3.6, y, z, .4, 1.1, 1.1, 0xf7e6c8});
  Model m{{"body", {0, 12.4, 0}, body}};
  addLegs(m, 2.5, 9.4, 5.4, 5.6, {{0, -3.8, 0, 2, 8, 2.1, 0x9a5c2c}, {0, -8.6, 0, 1.9, 1.7, 2, 0x3a2a22}});
  BoxList head{{0, 3, -1.8, 3.4, 8.4, 3.8, 0xb06a34, 0, -.42}, {0, 7.8, -4.6, 4, 4, 5.4, 0xba753d}, {0, 7, -8, 2.6, 2.5, 2.6, 0x8d5a34}, {0, 7.6, -9.4, 1.6, 1.2, .5, 0x241a18}, {0, 5.9, -7.4, 2.2, .8, 3, 0xecd9bd}};
  head.pair({3, 9.6, -3, 2.8, 1.3, 1, 0xc98a58, 0, 0, 0, .4})  // 耳朵
      .pair({2.05, 8.4, -5.4, .3, 1.1, 1.1, 0x17120f})         // 眼睛
      .pair({1.4, 12, -3, .9, 5, .9, 0xe0cda6, 0, 0, 0, -.28}) // 鹿角
      .pair({2.9, 15.4, -3, .8, 4, .8, 0xe0cda6, 0, 0, 0, -.12})
      .pair({1.9, 12.8, -4.4, .7, .7, 2.8, 0xd3bd92});
  m.push_back({"head", {0, 14.6, -6}, head});
  return m;
}

Model buildBoar() {
  Model m{{"body", {0, 8.8, 0}, {{0, 0, 0, 9, 8.4, 15, 0x4f3e33}, {0, 4.7, -1.4, 2.4, 1.8, 12.5, 0x2c221d}, {0, -3.6, 0, 7.4, 1.6, 12, 0x6a5546}, {0, 1.4, 8.2, .9, 3.6, .9, 0x2c221d}}}};
  addLegs(m, 3, 5.2, 5, 5, {{0, -2, 0, 2.6, 5, 2.7, 0x3a2d26}, {0, -4.6, 0, 2.4, 1.2, 2.6, 0x1c1512}});
  BoxList head{{0, 0, -2.4, 7, 7, 6.4, 0x57453a}, {0, -1.4, -6.6, 4, 3.6, 3.4, 0x7a5e50}, {0, -1.2, -8.4, 4.2, 3.2, .6, 0xc08a80}, {0, 3.9, -1.6, 2, 1, 4, 0x2c221d}};
  head.pair({1.1, -1.2, -8.8, .8, 1, .3, 0x4a2c28})
      .pair({2.4, -1.6, -7.2, .8, 2.4, .8, 0xf3ead6, 0, 0, 0, -.3})  // 獠牙
      .pair({2.8, 4, -.8, 2.2, 2.6, 1, 0x3d3029, 0, 0, 0, -.3})
      .pair({3.55, 1, -3.8, .3, 1, 1, 0x120e0d});
  m.push_back({"head", {0, 9.4, -7.2}, head});
  return m;
}

Model buildBear() {
  BoxList body{{0, 0, 0, 13, 12, 19, 0x1f1f25}, {0, 5.4, -4, 10, 3.4, 9, 0x26262c}};
  body.pair({2.3, -1, -9.7, 1.8, 7, .6, 0xf4ead0, 0, 0, 0, -.58});  // 胸前的 V 字白斑
  Model m{{"body", {0, 12.6, 0}, body}};
  BoxList leg{{0, -3.4, 0, 4.8, 8, 5, 0x1a1a1f}, {0, -7, -.6, 5, 2, 6, 0x141418}};
  for (const double x : {-1.4, 0., 1.4}) leg.add({x, -7.6, -3.8, .6, .7, .8, 0xd8d0c0});
  addLegs(m, 4, 8, 6, 6.2, leg);
  BoxList head{{0, 0, -3, 9, 8, 8, 0x232329}, {0, -1.6, -7.8, 4.4, 3.6, 3, 0xa58a68}, {0, -.3, -9.5, 2, 1.4, .6, 0x0e0d10}};
  head.pair({3.8, 4.6, -1.8, 3, 3, 1.6, 0x19191d}).pair({3.8, 4.6, -2.7, 1.6, 1.6, .3, 0x6a4c3c}).pair({2.3, .9, -7.1, 1, 1, .3, 0xe8b45a});
  m.push_back({"head", {0, 16, -9}, head});
  return m;
}

Model buildMagpie() {
  BoxList legs{};
  legs.pair({.8, -1.4, .2, .5, 3, .5, 0xd8402c});
  BoxList head{{0, .1, -.5, 2.8, 2.8, 3, 0x15161d}, {0, -.3, -2.8, 1, 1, 2.2, 0xe0402c}, {0, 1.6, .2, 1.6, .5, 1.6, 0xeef3fb}};
  head.pair({1.45, .6, -1.1, .25, .8, .8, 0xf6d34a});
  return {{"body", {0, 4.8, 0}, {{0, 0, 0, 3.3, 3.2, 6, 0x2f63c4}, {0, -.8, -1, 3.4, 2, 4, 0x4a82e0}}},
          {"legs", {0, 3, 0}, legs},
          {"head", {0, 6.8, -2.6}, head},
          {"wl", {-1.6, 5.8, -.6}, {{-2.4, 0, 1, 4.8, .6, 4.8, 0x2a58b4}, {-5.6, 0, 1.6, 2, .5, 3.8, 0xeef3fb}}},
          {"wr", {1.6, 5.8, -.6}, {{2.4, 0, 1, 4.8, .6, 4.8, 0x2a58b4}, {5.6, 0, 1.6, 2, .5, 3.8, 0xeef3fb}}},
          {"tail", {0, 5.2, 2.8}, {{0, 0, 3.6, 2.2, .6, 7.4, 0x2f63c4}, {0, 0, 7.4, 2.4, .65, 1.2, 0x15161d}, {0, 0, 9, 2.6, .6, 2.2, 0xf3f6fb}}}};
}

Model buildTurtle() {
  BoxList body{{0, 0, 0, 10.5, 3, 12.5, 0x4a7346}, {0, 2, 0, 8, 1.6, 9.6, 0x5f8f55}, {0, 3, 0, 4.6, .8, 6, 0x77a866}, {0, -1.8, 0, 8.6, 1, 10.4, 0xd9cd9a}};
  for (const double z : {-3., 0., 3.}) body.pair({2.6, 2.7, z, 1.8, .5, 1.8, 0x3a5c39});
  BoxList head{{0, .2, -1.6, 3, 3, 4, 0x8fae76}};
  head.pair({1.55, .8, -2.4, .3, .9, .9, 0x15181a});
  return {{"body", {0, 3.4, 0}, body},
          {"head", {0, 3.6, -6.4}, head},
          {"fl", {-4.6, 2.4, -4}, {{-2.8, 0, -.4, 6, .9, 2.8, 0x7f9f68, 0, 0, .35}}},
          {"fr", {4.6, 2.4, -4}, {{2.8, 0, -.4, 6, .9, 2.8, 0x7f9f68, 0, 0, -.35}}},
          {"bl", {-3.8, 2.2, 5}, {{-1.4, 0, .8, 3, .9, 2.2, 0x7f9f68}}},
          {"br", {3.8, 2.2, 5}, {{1.4, 0, .8, 3, .9, 2.2, 0x7f9f68}}}};
}

Model buildFish(Color back, Color belly, Color fin) {
  BoxList body{{0, 0, 0, 1.6, 3.2, 6, back}, {0, -.9, -.2, 1.7, 1.3, 5, belly}, {0, 2, .4, .5, 1.4, 3, fin}};
  body.pair({.85, .4, -2, .2, .8, .8, 0x10161c}).pair({1.2, -.5, -.4, 1.2, .3, 1.4, fin});
  return {{"body", {0, 2, 0}, body}, {"tail", {0, 2, 3}, {{0, 0, 1.2, .5, 3.4, 2.2, fin}}}};
}

Model buildWraith() {
  BoxList hood{{0, 0, 0, 8.4, 8, 8.4, 0x8a90b6}, {0, -.7, -3.9, 5.8, 5.6, 1, 0x10111c}, {0, 4.6, 1.2, 5, 2.4, 5.4, 0x7a80a6}, {0, 5.6, 4, 2.6, 2, 3.4, 0x6b7096, 0, -.4}};
  hood.pair({1.5, -.2, -4.5, 1.4, .9, .3, 0x8ff5ff, 1.5, 0, 0, .25});  // 發亮的眼睛
  BoxList arm{{0, -4, 0, 2.8, 9, 3, 0x858bb1}, {0, -9.4, 0, 1.6, 2.6, 1.6, 0xd5dcf6}};
  arm.pair({.6, -11.2, 0, .5, 1.6, .5, 0xeef2ff});
  return {{"hood", {0, 25, 0}, hood},
          {"torso", {0, 20, 0}, {{0, -3, 0, 8.6, 7, 5, 0x969cc0}, {0, -8.4, 0, 7.4, 5, 4.4, 0x8086ac}, {0, -.4, -2.7, 1.6, 6, .5, 0x5f6488}}},
          {"w1", {-2.4, 10, 0}, {{0, -2.6, 0, 2.6, 6.4, 2.4, 0x747aa2}, {0, -7, .4, 1.6, 4, 1.6, 0x5f6690}}},
          {"w2", {0, 10, .8}, {{0, -3.4, 0, 2.6, 7.6, 2.4, 0x7f85ab}, {0, -8.8, .4, 1.6, 4.4, 1.6, 0x666d97}}},
          {"w3", {2.4, 10, 0}, {{0, -2.4, 0, 2.6, 6, 2.4, 0x747aa2}, {0, -6.6, .4, 1.6, 4, 1.6, 0x5f6690}}},
          {"al", {-5.4, 20.4, 0}, arm},
          {"ar", {5.4, 20.4, 0}, arm}};
}

Model buildCrab() {
  auto leg = [](int s) { return Boxes{{3. * s, -.6, 0, 5.4, 1.5, 1.5, 0x565f6a, 0, 0, 0, s * .3}, {5.8 * s, -2.4, 0, 1.3, 4.6, 1.3, 0x454d57}}; };
  auto claw = [](int s) { return Boxes{{1.4 * s, 0, -2.4, 3.6, 3.2, 4.8, 0x7d8792}, {1. * s, 1, -6, 2.8, 1.3, 3, 0x98a2ac}, {1.6 * s, -1.1, -5.8, 2.2, 1, 2.6, 0x6a737d}}; };
  BoxList eyes{};
  eyes.pair({2, 1, 0, .9, 3, .9, 0x565f6a}).pair({2, 3, 0, 1.6, 1.6, 1.6, 0xffb13d, 1});
  return {{"shell", {0, 6.2, 0}, {{0, 0, 0, 14, 5.6, 11, 0x6c7580}, {0, 3.4, .5, 10.4, 2.6, 8, 0x828c96}, {3.2, 5, -1, 2.6, 2.4, 2.6, 0xe39257, 0, 0, .5}, {-3, 4.8, 2, 2.2, 2, 2.2, 0xc9713f, 0, 0, .3}, {-1.4, 4.9, -2, 1.6, 1.6, 1.6, 0xf0b27c}, {0, -2.6, 0, 11, 1.2, 9, 0x4c545e}}},
          {"eyes", {0, 8.4, -5.4}, eyes},
          {"l1", {-6.4, 4.6, -3.2}, leg(-1)},
          {"l2", {-6.8, 4.6, 0}, leg(-1)},
          {"l3", {-6.4, 4.6, 3.2}, leg(-1)},
          {"r1", {6.4, 4.6, -3.2}, leg(1)},
          {"r2", {6.8, 4.6, 0}, leg(1)},
          {"r3", {6.4, 4.6, 3.2}, leg(1)},
          {"cl", {-5.4, 5.4, -5}, claw(-1)},
          {"cr", {5.4, 5.4, -5}, claw(1)}};
}

Model buildWisp() {
  BoxList core{{0, 0, 0, 5.4, 5.4, 5.4, 0x7dffe0, 1.7}, {0, 3.6, 0, 3.4, 2.4, 3.4, 0xb8fff0, 1.8}, {0, 5.6, 0, 1.6, 2.2, 1.6, 0xe6fffa, 2}};
  core.pair({1.2, .4, -2.8, .9, 1.5, .3, 0x0b3b3a});
  Boxes outer, inner;
  for (int i = 0; i < 4; i++) outer.push_back({std::cos(i * 1.571) * 6, std::sin(i * 2.2) * 1.6, std::sin(i * 1.571) * 6, 1.5, 3.8, 1.5, 0x35cdb6, .9});
  for (int i = 0; i < 3; i++) inner.push_back({std::cos(i * 2.094) * 4.6, 4.4 + i, std::sin(i * 2.094) * 4.6, .9, 2, .9, 0x9ffbe6, 1.2});
  return {{"core", {0, 8, 0}, core}, {"ring", {0, 8, 0}, outer}, {"ring2", {0, 8, 0}, inner}};
}

// 主角：戴斗笠、穿藍染衣、背竹簍的旅人
Model buildTraveler() {
  const Boxes leg = {{0, -4.6, 0, 3.6, 9.6, 3.8, 0x5b4636}, {0, -10, -.4, 3.8, 1.8, 4.8, 0xc9b36a}};
  BoxList torso{{0, 5.4, 0, 8, 10.8, 4.6, 0x2a4d8f}, {0, 10.4, -.3, 4.4, 1.4, 4.6, 0xf0ece0}, {0, .8, 0, 8.3, 1.7, 4.9, 0xb8432f}, {0, 5.6, 4.4, 6.6, 8.6, 4, 0xc9a75c}, {0, 10, 4.4, 7.2, 1, 4.6, 0x8a6a34}, {0, 3, 4.4, 7, .8, 4.4, 0x8a6a34}};
  torso.pair({2, 6, -2.4, 1.5, 1.5, .3, 0xdfe8f6}).pair({2.6, 6.4, -2.5, 1, 8, .4, 0x8a6a34});
  BoxList head{{0, 3.6, 0, 6.8, 6.8, 6.6, 0xe8b78e}, {0, 5.6, .7, 7.3, 3.4, 6.6, 0x2a211f}, {0, 1.8, -3.35, 1.8, .4, .2, 0xa8604a}, {0, 7.2, 0, 15, .9, 15, 0xd9bd72}, {0, 8.1, 0, 11.6, 1.1, 11.6, 0xcba858}, {0, 9.2, 0, 7.8, 1.2, 7.8, 0xd9bd72}, {0, 10.3, 0, 3.8, 1.3, 3.8, 0xcba858}};
  head.pair({1.6, 3.5, -3.35, 1, 1.4, .2, 0x2a211f}).pair({3.5, 3.2, -.4, .3, 6, .6, 0xb8432f});
  return {{"ll", {-2, 11, 0}, leg},
          {"lr", {2, 11, 0}, leg},
          {"torso", {0, 11, 0}, torso, {{"al", {-5.5, 9.8, 0}, arm()}, {"ar", {5.5, 9.8, 0}, arm()}, {"head", {0, 11, 0}, head}}}};
}

Boxes buildRaft() {
  Boxes m;
  constexpr double kX[] = {-9, -5.4, -1.8, 1.8, 5.4, 9};
  for (int i = 0; i < 6; i++) m.push_back({kX[i], 1.7, 0, 3.4, 3.2, 32 - (i % 2) * 2.4, i & 1 ? 0xa8bb58 : 0xc3cf78});
  for (const double z : {-10., 10.}) m.push_back({0, 3.6, z, 21, 1, 1.8, 0x7a4a2c});
  m.insert(m.end(), {{0, 7, -13.4, 1, 7, 1, 0x7a4a2c}, {0, 10.4, -13.4, 3, 3.4, 3, 0xe8553a, .5}, {8.4, 5, 3, 1, 1, 18, 0x8d6140, 0, -.12}, {8.4, 3.8, 13, 3, .8, 5, 0xa97c50, 0, -.12}});
  return m;
}

}  // namespace

const Model& deer() { static const Model m = buildDeer(); return m; }
const Model& boar() { static const Model m = buildBoar(); return m; }
const Model& bear() { static const Model m = buildBear(); return m; }
const Model& magpie() { static const Model m = buildMagpie(); return m; }
const Model& turtle() { static const Model m = buildTurtle(); return m; }
const Model& wraith() { static const Model m = buildWraith(); return m; }
const Model& crab() { static const Model m = buildCrab(); return m; }
const Model& wisp() { static const Model m = buildWisp(); return m; }
const Model& traveler() { static const Model m = buildTraveler(); return m; }

const Model& fish(int variant) {
  static const Model all[] = {buildFish(0xf0883a, 0xfff2dc, 0xc94f22), buildFish(0x3f8fe0, 0xd8efff, 0xf2cf45), buildFish(0xe8d14a, 0xfff7cf, 0x3a3f55)};
  return all[floorMod(variant, 3)];
}

const Boxes& arm() {
  static const Boxes m = {{0, -4.4, 0, 3, 9.4, 3.4, 0x2a4d8f}, {0, -7.8, 0, 3.3, 1.7, 3.7, 0xf0ece0}, {0, -10, 0, 2.6, 2.6, 2.8, 0xe2ae84}};
  return m;
}
const Boxes& raft() { static const Boxes m = buildRaft(); return m; }
const Boxes& basket() {
  static const Boxes m = {{0, 5, 0, 10, 9, 10, 0xc9a75c}, {0, 2.4, 0, 10.6, 1, 10.6, 0x8a6a34}, {0, 7, 0, 10.6, 1, 10.6, 0x8a6a34}, {0, 10, 0, 11, 1.4, 11, 0xd9bd72}, {0, 11.2, 0, 6, 1.4, 6, 0xcba858}, {0, 12.4, 0, 2, 1.6, 2, 0xb8432f}};
  return m;
}
const Boxes& arrow() {
  static const Boxes m = {{0, 0, 0, .9, .9, 12, 0xb5c766}, {0, 0, -6.6, 1.8, 1.8, 2.4, 0x7a838e}, {0, 0, 5.4, 3, .4, 3, 0x3167c9}, {0, 0, 5.4, .4, 3, 3, 0xeef3fb}};
  return m;
}
const Boxes& fireball() {
  static const Boxes m = {{0, 0, 0, 4, 4, 4, 0x7dffe0, 2}, {0, 0, 2.6, 2.6, 2.6, 3, 0x35cdb6, 1.4}};
  return m;
}
const Boxes& rocket() {
  static const Boxes m = {{0, 0, 0, 3, 7, 3, 0xc42a26}, {0, 4, 0, 2, 2, 2, 0xe9b949}, {1.6, -4, 0, .6, 8, .6, 0xb5c766}};
  return m;
}
const Boxes& bobber() {
  static const Boxes m = {{0, 1.2, 0, 2.4, 2, 2.4, 0xe0402c}, {0, -.4, 0, 2, 1.4, 2, 0xf6f3ea}};
  return m;
}

}  // namespace fy::models
