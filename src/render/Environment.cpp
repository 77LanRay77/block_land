#include "render/Environment.h"

namespace fy {

namespace {
Vec3 blend(const Vec3& a, const Vec3& b, double t) { return a + (b - a) * t; }
}  // namespace

Environment Environment::at(double t, double rain) {
  Environment e;
  const double angle = t < kSunset ? t / kSunset * kPi : kPi + (t - kSunset) / (1 - kSunset) * kPi;
  e.sun = {std::cos(angle), std::sin(angle) * .88, std::sin(angle) * .475};
  e.elevation = e.sun.y;
  e.day = smooth(-.10, .24, e.elevation);
  e.night = 1 - smooth(-.17, .03, e.elevation);
  e.twilight = std::exp(-std::pow((e.elevation - .015) / .16, 2)) * (1 - rain * .7);

  e.zenith = blend(blend({.006, .011, .036}, {.085, .25, .62}, e.day), {.13, .13, .34}, e.twilight * .6);
  e.horizon = blend(blend({.020, .038, .085}, {.46, .67, .84}, e.day), {.72, .40, .30}, e.twilight * .78);
  const double grey = .30 * e.day + .012;
  e.zenith = blend(e.zenith, {grey * .8, grey * .9, grey}, rain * .85);
  e.horizon = blend(e.horizon, {grey * 1.25, grey * 1.35, grey * 1.45}, rain * .85);

  const bool sunUp = e.elevation > -.015;
  e.light = sunUp ? e.sun : -e.sun;
  e.sunColor = sunUp ? blend({1, .42, .14}, {1, .90, .72}, smooth(0, .34, e.elevation)) * (2.45 * smooth(-.015, .13, e.elevation) * (1 - rain * .85))
                     : Vec3{.34, .47, .84} * (.46 * smooth(.015, .17, -e.elevation) * (1 - rain * .8));
  e.skyAmbient = blend(blend({.050, .080, .165}, {.36, .49, .70}, e.day), {.42, .33, .42}, e.twilight * .5) * (1 - rain * .25);
  e.groundAmbient = blend({.018, .026, .05}, {.22, .20, .15}, e.day);
  e.glow = blend({1, .80, .52}, {1.35, .46, .13}, e.twilight);
  e.glowStrength = (.30 * e.day + .95 * e.twilight) * (1 - rain * .9);

  // 清晨的低窪處會起霧海
  const double morning = std::max(0.0, 1 - std::min(std::abs(t - .015), std::abs(t - 1.015)) / .085);
  e.mist = .0011 + .0085 * morning + rain * .004;
  e.haze = .0011 + rain * .004;
  e.cloudThreshold = .50 - rain * .26 - e.twilight * .02;
  e.stars = e.night * (1 - rain);
  return e;
}

}  // namespace fy
