#include "ui/Hud.h"

namespace fy {

using theme::deep, theme::gold, theme::ink, theme::jade, theme::muted, theme::paper, theme::red;

namespace {

constexpr double kSlot = 56, kGap = 5;

// 淡入、停留、淡出
double visibility(double age, double hold, double in = .25, double out = .5) {
  if (age < in) return smooth(0, in, age);
  if (age > hold) return smooth(hold + out, hold, age);
  return 1;
}

}  // namespace

const char* partOfDay(double t) {
  constexpr std::pair<double, const char*> kNames[] = {{.07, "清晨"}, {.25, "上午"}, {.4, "正午"}, {.56, "午後"}, {.655, "黃昏"}, {.73, "入夜"}, {.93, "深夜"}, {1.1, "破曉"}};
  for (const auto& [until, name] : kNames)
    if (t < until) return name;
  return "";
}

// ───────────────────────── 消息 ─────────────────────────

void Hud::toast(const std::string& title, const std::string& detail, const Item* icon) {
  if (toasts_.size() >= 4) toasts_.pop_front();
  toasts_.push_back({title, detail, icon});
}

void Hud::hint(const std::string& text) {
  hint_ = text;
  hintAge_ = 0;
}

void Hud::banner(const std::string& title, const std::string& detail) {
  bannerTitle_ = title;
  bannerDetail_ = detail;
  bannerAge_ = 0;
}

void Hud::gained(const Item& item, int count) {
  for (Gain& g : gains_)
    if (g.item == &item && g.age < 3) {
      g.count += count;
      g.age = std::min(g.age, .3);
      return;
    }
  gains_.push_back({&item, count});
  if (gains_.size() > 6) gains_.erase(gains_.begin());
}

void Hud::update(const Level& level, double dt) {
  time_ += dt;
  hintAge_ += dt;
  bannerAge_ += dt;
  lessonAge_ += dt;
  nameAge_ += dt;
  questAge_ += dt;
  for (Toast& t : toasts_) t.age += dt;
  while (!toasts_.empty() && toasts_.front().age > 6) toasts_.pop_front();
  for (Gain& g : gains_) g.age += dt;
  std::erase_if(gains_, [](const Gain& g) { return g.age > 3.6; });
  const Player& p = level.player();
  health_ += (p.health() - health_) * approach(9, dt);
  satiety_ += (p.satiety() - satiety_) * approach(9, dt);
  slide_ += (p.selected() - slide_) * approach(22, dt);
  if (p.held().item != lastHeld_ || p.selected() != lastSlot_) {
    lastHeld_ = p.held().item;
    lastSlot_ = p.selected();
    nameAge_ = 0;
  }
}

void Hud::draw(Ui& ui, Level& level, bool firstPerson) {
  const Player& p = level.player();
  if (firstPerson) drawCrosshair(ui, p);
  drawHotbar(ui, p);
  drawCompass(ui, level);
  drawClock(ui, level);
  drawQuest(ui, level);
  drawGains(ui);
  drawBanner(ui);
  drawLesson(ui, p.building());
}

// ───────────────────────── 準心與快捷欄 ─────────────────────────

void Hud::drawLesson(Ui& ui, bool building) const {
  constexpr double kHold = 18;
  if (lessonAge_ > kHold + .5) return;
  struct Lesson {
    std::string keys;
    const char* what;
  };
  const KeyBindings& keys = ui.keys();
  auto label = [&](GameAction a) { return keys.shortLabel(a); };
  const std::vector<Lesson> list = {{keys.movement(), "移動"},
                                    {label(GameAction::Jump) + (building ? " ×2" : ""), building ? "飛行" : "跳躍"},
                                    {label(GameAction::Attack), building ? "拆除" : "挖掘"},
                                    {label(GameAction::Use), building ? "放置" : "使用"},
                                    {label(GameAction::Inventory), building ? "方塊庫" : "背包"},
                                    {"Esc", "選單"}};
  UiRenderer& d = ui.draw();
  const TextStyle word{.size = 14.5, .weight = FontWeight::Medium, .shadow = .85};
  constexpr double kGapInside = 8, kGapBetween = 20;
  double width = -kGapBetween;
  for (const Lesson& k : list) width += ui.keyCapWidth(k.keys) + kGapInside + d.textWidth(k.what, word) + kGapBetween;
  double x = (d.width() - width) / 2;
  const double y = d.height() - 168;
  d.pushAlpha(visibility(lessonAge_, kHold, .8));
  d.fill({x - 18, y - 24, width + 36, 48}, Color(0x0c2224, .55), 6);
  for (const Lesson& k : list) {
    x += ui.keyCap(k.keys, x, y) + kGapInside;
    ui.text(k.what, x, y, word);
    x += d.textWidth(k.what, word) + kGapBetween;
  }
  d.popAlpha();
}

void Hud::drawCrosshair(Ui& ui, const Player& p) const {
  UiRenderer& d = ui.draw();
  const double x = d.width() / 2, y = d.height() / 2;
  const Color c = p.targetEntity() ? Color(0xffb08c) : Color(1, 1, 1, .92);
  const Color shade(0, 0, 0, .4);
  for (const Rect& r : {Rect::centered(x, y, 15, 2.2), Rect::centered(x, y, 2.2, 15)}) {
    d.fill(r.inset(-1), shade);
  }
  d.fill(Rect::centered(x, y, 15, 2.2), c);
  d.fill(Rect::centered(x, y, 2.2, 15), c);
  const double action = std::max(p.eatingProgress(), p.bowPull());
  if (action > 0) {
    d.ring(x, y, 19, 4, Color(0, 0, 0, .35));
    d.ring(x, y, 18.5, 3, p.eatingProgress() > 0 ? gold : jade, 0, action);
  } else if (const double ready = p.attackReadiness(); ready < 1) {
    ui.bar({x - 14, y + 15, 28, 4}, ready, paper);
  }
}

void Hud::drawHotbar(Ui& ui, const Player& p) {
  UiRenderer& d = ui.draw();
  constexpr int n = Player::kHotbar;
  const double w = n * kSlot + (n - 1) * kGap;
  const Rect bar{(d.width() - w) / 2, d.height() - kSlot - 18, w, kSlot};
  d.glow(bar.inset(-6), Color(.02, .07, .08, .5), 12);
  d.fill(bar.inset(-7), Color(0x0c2224, .62), 6);
  d.border(bar.inset(-7), paper.withAlpha(.14), 1.2, 6);
  for (int i = 0; i < n; i++) {
    const Rect r{bar.x + i * (kSlot + kGap), bar.y, kSlot, kSlot};
    d.fill(r, Color(0x061416, .5), 4);
    d.border(r, paper.withAlpha(.1), 1, 4);
    if (ui.keys().bound(slotAction(i))) ui.text(ui.keys().shortLabel(slotAction(i)), r.x + 5, r.y + 9, {.size = 10.5, .color = paper.withAlpha(.4)});
    ui.stack(i == p.selected() ? r.inset(-1) : r.inset(3), p.inventory()[i]);
  }
  if (const ItemStack& off = p.held(Hand::Off)) {  // 副手有東西時，排在快捷欄左邊
    const Rect r{bar.x - 7 - 18 - kSlot, bar.y, kSlot, kSlot};
    d.glow(r.inset(-6), Color(.02, .07, .08, .5), 12);
    d.fill(r.inset(-7), Color(0x0c2224, .62), 6);
    d.border(r.inset(-7), paper.withAlpha(.14), 1.2, 6);
    d.fill(r, Color(0x061416, .5), 4);
    d.border(r, jade.withAlpha(.45), 1.2, 4);
    ui.stack(r.inset(3), off);
    if (ui.keys().bound(GameAction::SwapHands)) ui.text(ui.keys().shortLabel(GameAction::SwapHands), r.x + 5, r.y + 9, {.size = 10.5, .color = paper.withAlpha(.5)});
  }
  const Rect pick{bar.x + slide_ * (kSlot + kGap), bar.y, kSlot, kSlot};
  d.glow(pick, red.withAlpha(.25), 8);
  d.border(pick.inset(-3), Color(0xf0654a), 3, 5);

  if (!p.building()) drawVitals(ui, p, bar);
  const double above = bar.y - (p.building() ? 28 : 56);
  if (hintAge_ < 4) {
    ui.text(hint_, d.width() / 2, above, {.size = 17, .color = paper.withAlpha(visibility(hintAge_, 3)), .weight = FontWeight::Medium, .align = Align::Center, .spacing = 1, .shadow = .85});
  } else if (p.held() && nameAge_ < 2.4) {
    ui.text(p.held().item->name(), d.width() / 2, above, {.size = 17, .color = paper.withAlpha(visibility(nameAge_, 1.7, .1)), .weight = FontWeight::Medium, .align = Align::Center, .spacing = 1, .shadow = .85});
  }
}

void Hud::drawVitals(Ui& ui, const Player& p, const Rect& bar) {
  UiRenderer& d = ui.draw();
  const double y = bar.y - 27, w = bar.w / 2 - 14;
  auto gauge = [&](Symbol symbol, double x, double shown, double value, double most, const Color& color, bool warn) {
    const double pulse = warn ? .5 + .5 * std::sin(time_ * 7) : 0;
    const Rect track{x + 24, y - 6, w - 24, 12};
    d.fill(track, Color(0x061416, .72), 3);
    // 先畫剛失去的部分，再畫目前的量
    d.fill({track.x + 2, track.y + 2, (track.w - 4) * saturate(shown / most), 8}, Color(1, 1, 1, .55), 1);
    const double now = (track.w - 4) * saturate(std::min(shown, value) / most);
    d.gradient({track.x + 2, track.y + 2, now, 8}, mix(mix(color, Color(1, 1, 1), .22), Color(1, 1, 1), pulse * .5), color, 1);
    for (int i = 1; i < 10; i++) d.fill({track.x + track.w * i / 10 - .5, track.y + 2, 1.4, 8}, Color(0x061416, .55));
    d.border(track, paper.withAlpha(.25 + pulse * .5), 1.2, 3);
    d.symbol(symbol, Rect::centered(x + 11, y + (warn ? std::sin(time_ * 14) : 0), 24 + pulse * 3, 24 + pulse * 3));
  };
  gauge(Symbol::Heart, bar.x, health_, p.health(), p.maxHealth(), Color(0xd8452f), p.health() <= 6);
  gauge(Symbol::Bowl, bar.x + w + 28, satiety_, p.satiety(), Player::kMaxSatiety, Color(0xe0a63c), p.satiety() <= 4);

  double x = bar.x + w + 28;
  if (p.air() < .995) {
    const Rect track{x + 24, y - 27, w - 24, 9};
    ui.bar(track, p.air(), Color(0x4fb0d8));
    d.symbol(Symbol::Bubble, Rect::centered(x + 11, track.cy(), 21, 21));
  }
  x = bar.x;
  auto badge = [&](Symbol s, const std::string& words) {
    d.symbol(s, Rect::centered(x + 11, y - 23, 20, 20));
    ui.text(words, x + 25, y - 23, {.size = 13, .weight = FontWeight::Medium, .shadow = .8});
    x += 36 + d.textWidth(words, {.size = 13, .weight = FontWeight::Medium});
  };
  if (p.protection() > 0) badge(Symbol::Shield, "−" + std::to_string(static_cast<int>(std::round(p.protection() * 100))) + "%");
  if (p.swiftness() > 0) badge(Symbol::Swift, std::to_string(static_cast<int>(std::ceil(p.swiftness()))) + " 秒");
}

// ───────────────────────── 羅盤與時刻 ─────────────────────────

void Hud::drawCompass(Ui& ui, Level& level) const {
  UiRenderer& d = ui.draw();
  const Player& p = level.player();
  const double w = 460, cx = d.width() / 2, y = 32, span = 1.35;  // span：左右各看得到多少弧度
  d.gradient({cx - w / 2 - 20, 14, w + 40, 36}, Color(0x0c2224, .55), Color(0x0c2224, .35), 6);
  auto place = [&](double yaw) { return -wrapAngle(yaw - p.yaw()) / span; };  // −1 到 1 之間才在範圍內
  for (int i = 0; i < 24; i++) {
    const double k = place(-i * kPi / 12);
    if (std::abs(k) > 1 || i % 6 == 0) continue;
    const double fade = 1 - k * k;
    const double length = i % 3 == 0 ? 12 : 7;
    d.fill({cx + k * w / 2 - .7, y - length / 2, 1.4, length}, paper.withAlpha(.5 * fade));
  }
  constexpr const char* kNames[] = {"北", "東", "南", "西"};
  for (int i = 0; i < 4; i++) {
    const double k = place(-i * kPi / 2);
    if (std::abs(k) <= 1) ui.text(kNames[i], cx + k * w / 2, y, {.size = 18, .color = (i ? paper : Color(0xf0826a)).withAlpha(1 - k * k * .8), .weight = FontWeight::Bold, .align = Align::Center});
  }
  d.fill(Rect::centered(cx, 14, 9, 4), red);

  // 目標：超出範圍時貼在邊緣，提示該往哪邊轉
  auto marker = [&](Symbol s, const Vec3& at, const Color& color) {
    const Vec3 to = at - p.pos();
    const double k = place(yawToward(to.x, to.z)), x = cx + std::clamp(k, -1.0, 1.0) * w / 2;
    d.symbol(s, Rect::centered(x, y, 26, 26), std::abs(k) > 1 ? .65 : 1);
    ui.text(std::to_string(static_cast<int>(to.horizontalLength())) + " 格", x, 60, {.size = 12, .color = color, .weight = FontWeight::Medium, .align = Align::Center, .shadow = .85});
  };
  if (const auto& mat = p.spawnPoint(); mat && p.horizontalDistanceTo(mat->center()) > 12) marker(Symbol::Home, mat->center(), jade);
  if (const auto lamp = level.lighthouses().nearestUnlit(p.pos())) marker(Symbol::Beacon, lamp->center(), gold);
  level.entities().each<Basket>([&](const Basket& b) { marker(Symbol::Bag, b.pos(), Color(0xf0a07c)); });
}

void Hud::drawClock(Ui& ui, const Level& level) const {
  UiRenderer& d = ui.draw();
  const double right = d.width() - 24, y = 32;
  const std::string words = "第 " + std::to_string(level.clock().day()) + " 天　" + partOfDay(level.clock().time());
  const TextStyle style{.size = 16, .weight = FontWeight::Medium, .align = Align::Right, .spacing = 1, .shadow = .85};
  ui.text(words, right, y, style);
  double x = right - d.textWidth(words, style) - 24;
  d.symbol(level.environment().night > .5 ? Symbol::Moon : Symbol::Sun, Rect::centered(x, y, 28, 28));
  if (level.rain() > .3) d.symbol(Symbol::Rain, Rect::centered(x - 32, y, 26, 26));
  if (level.config().building) ui.text("建造模式", right, y + 25, {.size = 13, .color = jade, .weight = FontWeight::Medium, .align = Align::Right, .spacing = 1, .shadow = .85});
  else if (level.sanctuaryAt(level.player().pos())) ui.text("燈塔守護著這裡", right, y + 25, {.size = 13, .color = gold, .weight = FontWeight::Medium, .align = Align::Right, .spacing = 1, .shadow = .85});
}

// ───────────────────────── 旅人手記 ─────────────────────────

void Hud::drawQuest(Ui& ui, Level& level) {
  const auto* step = level.quests().current();
  if (!step || level.config().building) return;
  if (questStep_ != level.quests().stepIndex()) {
    questStep_ = level.quests().stepIndex();
    questAge_ = 0;
  }
  UiRenderer& d = ui.draw();
  const double in = smooth(0, .6, questAge_);
  const TextStyle title{.size = 17, .weight = FontWeight::Bold, .spacing = 1, .shadow = .7}, detail{.size = 14.5, .shadow = .7}, small{.size = 13, .color = muted, .shadow = .6};
  const std::string hint = ui.explain(step->hint);
  const double hintHeight = d.paragraph(hint, {0, 0, 236, 0}, small, 1.45, true);
  const Rect r{20 - (1 - in) * 40, 18, 270, 78 + hintHeight + (step->goal > 1 ? 12 : 0)};
  d.pushAlpha(in);
  d.gradient(r, Color(0x0c2224, .66), Color(0x0c2224, .42), 6);
  d.fill({r.x, r.y + 8, 4, r.h - 16}, red);
  ui.text("旅人手記", r.x + 17, r.y + 17, {.size = 12, .color = Color(0xf0826a), .weight = FontWeight::Medium, .spacing = 2, .shadow = .6});
  ui.text(step->title, r.x + 17, r.y + 38, title);
  ui.text(step->detail, r.x + 17, r.y + 59, detail);
  double y = r.y + 72;
  if (step->goal > 1) {
    const int now = level.quests().currentProgress();
    ui.bar({r.x + 17, y + 1, 190, 7}, static_cast<double>(now) / step->goal, jade);
    ui.text(std::to_string(now) + " / " + std::to_string(step->goal), r.right() - 14, y + 4, {.size = 13, .color = jade, .weight = FontWeight::Medium, .align = Align::Right, .shadow = .6});
    y += 12;
  }
  d.paragraph(hint, {r.x + 17, y, 236, 0}, small, 1.45);
  d.popAlpha();
}

// ───────────────────────── 通知 ─────────────────────────

void Hud::drawGains(Ui& ui) const {
  UiRenderer& d = ui.draw();
  double y = d.height() - 40;
  for (auto it = gains_.rbegin(); it != gains_.rend(); ++it) {
    const double a = visibility(it->age, 3, .15);
    const std::string words = it->item->name() + "　+" + std::to_string(it->count);
    const TextStyle style{.size = 15, .color = paper.withAlpha(a), .weight = FontWeight::Medium, .align = Align::Right, .shadow = .85};
    ui.text(words, d.width() - 24, y, style);
    d.item(*it->item, Rect::centered(d.width() - 24 - d.textWidth(words, style) - 20, y, 28, 28), a);
    y -= 31 * smooth(0, .2, it->age);
  }
}

void Hud::drawToasts(Ui& ui, bool inMenu) {
  UiRenderer& d = ui.draw();
  double y = inMenu ? 18 : 78;
  for (const Toast& t : toasts_) {
    const double a = visibility(t.age, 5.2, .3), left = t.icon ? 60 : 24;
    const TextStyle title{.size = 16, .weight = FontWeight::Bold, .spacing = 1}, detail{.size = 14, .color = muted};
    const double w = std::max(d.textWidth(t.title, title), d.textWidth(t.detail, detail)) + left + 22;
    const double slide = 1 - smooth(0, .3, t.age);
    const Rect r = inMenu ? Rect{(d.width() - w) / 2, y - slide * 40, w, 58} : Rect{d.width() - 20 - w + slide * 60, y, w, 58};
    d.pushAlpha(a);
    d.glow(r, Color(0, 0, 0, .35), 8);
    d.gradient(r, Color(0x17393c, .95), Color(0x0c2224, .95), 6);
    d.border(r, gold.withAlpha(.45), 1.3, 6);
    d.fill({r.x, r.y + 9, 4, r.h - 18}, gold);
    if (t.icon) d.item(*t.icon, {r.x + 13, r.y + 10, 38, 38});
    ui.text(t.title, r.x + left, r.y + 20, title);
    ui.text(t.detail, r.x + left, r.y + 41, detail);
    d.popAlpha();
    y += 66;
  }
}

// 踏進新地方時，畫面中央的大字
void Hud::drawBanner(Ui& ui) const {
  if (bannerAge_ >= 4.6) return;
  UiRenderer& d = ui.draw();
  const double a = visibility(bannerAge_, 3.4, .7, 1.2), cx = d.width() / 2, cy = d.height() * .27;
  const TextStyle big{.size = 46, .color = paper.withAlpha(a), .weight = FontWeight::Bold, .align = Align::Center, .spacing = 12, .shadow = .75};
  ui.text(bannerTitle_, cx, cy, big);
  const double w = (d.textWidth(bannerTitle_, big) / 2 + 36) * a;
  d.fill({cx - w, cy + 38, w * 2, 1.5}, paper.withAlpha(.4 * a));
  d.fill(Rect::centered(cx, cy + 38.7, 8, 8), red.withAlpha(a), 1);
  if (!bannerDetail_.empty()) ui.text(bannerDetail_, cx, cy + 62, {.size = 18, .color = paper.withAlpha(a * .9), .align = Align::Center, .spacing = 3, .shadow = .75});
}

}  // namespace fy
