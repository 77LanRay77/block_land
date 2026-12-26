#include "ui/screens/WorldScreens.h"

#include <ctime>
#include <random>

#include "game/Game.h"
#include "render/Canvas.h"

namespace fy {

using theme::deep, theme::gold, theme::jade, theme::muted, theme::paper, theme::red;

namespace {

GlTexture upload(const Picture& p) {
  GlTexture t = GlTexture::make();
  glBindTexture(GL_TEXTURE_2D, t.id());
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p.width, p.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.rgba.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return t;
}

std::string dateText(i64 when) {
  const std::time_t t = static_cast<std::time_t>(when), now = std::time(nullptr);
  const std::tm then = *std::localtime(&t), today = *std::localtime(&now);
  char text[64];
  const bool sameDay = then.tm_year == today.tm_year && then.tm_yday == today.tm_yday;
  std::strftime(text, sizeof text, sameDay ? "今天 %H:%M" : "%Y/%m/%d %H:%M", &then);
  return text;
}

std::string durationText(double seconds) {
  const int minutes = static_cast<int>(seconds / 60);
  if (minutes < 1) return "不到 1 分鐘";
  if (minutes < 60) return std::to_string(minutes) + " 分鐘";
  return std::to_string(minutes / 60) + " 小時 " + std::to_string(minutes % 60) + " 分";
}

u32 randomSeed() { return std::random_device{}(); }

std::string randomName() {
  constexpr const char* kFirst[] = {"雲", "月", "潮", "松", "霧", "星", "鯨", "霞", "櫻", "竹", "燈", "風", "珊瑚", "鹿"};
  constexpr const char* kSecond[] = {"湧", "津", "門", "棲", "渡", "浦", "汐", "見", "落", "歸"};
  Random r(randomSeed());
  const int first = r.below(static_cast<int>(std::size(kFirst))), second = r.below(static_cast<int>(std::size(kSecond)));
  return std::string(kFirst[first]) + kSecond[second] + "嶼";
}

}  // namespace

// ───────────────────────── 選擇世界 ─────────────────────────

WorldSelectScreen::WorldSelectScreen(Game& game) : Screen(game) { reload(); }

void WorldSelectScreen::reload() {
  entries_.clear();
  for (const WorldInfo& info : game_.saves().list()) {
    Entry e{info, {}};
    if (const auto picture = loadPicture(game_.saves().previewPath(info.id).string())) e.preview = upload(*picture);
    entries_.push_back(std::move(e));
  }
}

void WorldSelectScreen::drawCard(Ui& ui, const Rect& r, const Entry& e) {
  UiRenderer& d = ui.draw();
  const bool over = ui.hovered(r);
  d.fill(r, over ? Color(0x24504f, .8) : Color(0, 0, 0, .3), 6);
  d.border(r, paper.withAlpha(over ? .4 : .12), 1.2, 6);
  const Rect picture{r.x + 9, r.y + 9, 160, 90};
  if (e.preview) d.picture(e.preview.id(), picture);
  else d.gradient(picture, Color(0x3c7a86), Color(0x1c4a48), 3);
  d.border(picture, Color(0, 0, 0, .5), 1.2, 0);
  const double x = picture.right() + 20;
  ui.text(e.info.config.name, x, r.y + 26, {.size = 20, .weight = FontWeight::Bold, .spacing = 1});
  ui.text(std::string(e.info.config.building ? "建造" : "生存") + "　第 " + std::to_string(e.info.day) + " 天　玩了 " + durationText(e.info.seconds), x, r.y + 55, {.size = 14.5, .color = gold});
  ui.text("上次　" + dateText(e.info.lastPlayed) + "　　種子 " + std::to_string(e.info.config.seed), x, r.y + 81, {.size = 13, .color = muted});
  if (ui.symbolButton(Symbol::Trash, {r.right() - 54, r.cy() - 20, 40, 40}, "丟到垃圾桶")) {
    doomed_ = e.info.id;
    return;
  }
  if (ui.button("進入", {r.right() - 172, r.cy() - 22, 104, 44}, ButtonStyle::Primary)) game_.openWorld(e.info.id);
}

void WorldSelectScreen::draw(Ui& ui) {
  UiRenderer& d = ui.draw();
  const bool active = ui.active();
  ui.setActive(active && doomed_.empty());
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 860, 640);
  ui.panel(panel);
  Rect r = panel.inset(38, 32);
  ui.heading("選擇世界", r.cutTop(36, 16));
  Rect foot = r.cutBottom(48, 16);
  Rect list = ui.beginScroll("worlds", r, static_cast<double>(entries_.size()) * 118 - 10);
  for (const Entry& e : entries_) drawCard(ui, list.cutTop(108, 10), e);
  ui.endScroll();
  if (entries_.empty()) ui.text("還沒有任何世界", r.cx(), r.cy(), {.size = 18, .color = muted, .align = Align::Center, .spacing = 2});
  if (ui.button("建立新世界", foot.cutRight(210), ButtonStyle::Primary)) game_.open<CreateWorldScreen>();
  if (ui.button("返回", foot.cutLeft(140), ButtonStyle::Quiet)) close();
  ui.setActive(active);
  if (doomed_.empty()) return;

  // 刪除前再確認一次
  const auto at = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.info.id == doomed_; });
  if (at == entries_.end()) return doomed_.clear();
  d.fill(d.screen(), Color(0, .03, .03, .55));
  const Rect box = Rect::centered(d.width() / 2, d.height() / 2, 500, 250);
  ui.panel(box);
  Rect b = box.inset(40, 34);
  ui.heading("丟掉這個世界？", b.cutTop(34, 14));
  d.paragraph("「" + at->info.config.name + "」會移到系統的垃圾桶。改變心意的話，清空垃圾桶之前都還救得回來。", b, {.size = 15.5, .color = muted}, 1.6);
  Rect buttons = box.inset(40, 32).cutBottom(46);
  if (ui.button("丟掉", buttons.cutRight(140), ButtonStyle::Danger)) {
    game_.saves().remove(doomed_);
    doomed_.clear();
    reload();
  }
  buttons.cutRight(12);
  if (ui.button("留著", buttons.cutRight(140))) doomed_.clear();
}

void WorldSelectScreen::onEscape() {
  if (doomed_.empty()) close();
  else doomed_.clear();
}

// ───────────────────────── 建立世界 ─────────────────────────

CreateWorldScreen::CreateWorldScreen(Game& game) : Screen(game), name_(randomName()) {}

void CreateWorldScreen::draw(Ui& ui) {
  UiRenderer& d = ui.draw();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 660, 600);
  ui.panel(panel);
  Rect r = panel.inset(42, 32);
  ui.heading("建立新世界", r.cutTop(36, 20));
  Rect foot = r.cutBottom(48);

  ui.label("世界的名字", r.x, r.cutTop(18, 6).cy());
  Rect row = r.cutTop(46, 20);
  if (ui.symbolButton(Symbol::Dice, row.cutRight(46, 10), "換一個名字")) name_ = randomName();
  bool go = ui.textField("world-name", row, name_, "替這座島取個名字", 16);

  ui.label("玩法", r.x, r.cutTop(18, 6).cy());
  Rect modes = r.cutTop(112, 14);
  auto mode = [&](const Rect& card, Symbol icon, const char* title, const char* detail, bool value) {
    const bool on = building_ == value, over = ui.hovered(card);
    d.fill(card, on ? Color(0x24605a, .85) : Color(0, 0, 0, over ? .4 : .28), 6);
    d.border(card, on ? jade : paper.withAlpha(over ? .4 : .14), on ? 2 : 1.2, 6);
    d.symbol(icon, {card.x + 14, card.y + 14, 34, 34}, on ? 1 : .6);
    ui.text(title, card.x + 58, card.y + 31, {.size = 18, .weight = FontWeight::Bold, .spacing = 2});
    d.paragraph(detail, {card.x + 18, card.y + 56, card.w - 32, 0}, {.size = 13.5, .color = muted}, 1.5);
    if (!on && ui.clicked(card)) {
      building_ = value;
      ui.click();
    }
  };
  mode(modes.cutLeft((modes.w - 12) / 2, 12), Symbol::Heart, "生存", "採集、製作、撐過夜晚，把熄滅的燈塔一座座點亮。", false);
  mode(modes, Symbol::Gear, "建造", "材料無限、可以飛行，專心蓋出想像中的樣子。", true);

  const Rect monsters = r.cutTop(34, 14);
  if (!building_) ui.toggle("夜裡會有怪物出沒", monsters, monsters_);
  else ui.text("建造模式裡不會受傷，怪物也不會靠近", monsters.x, monsters.cy(), {.size = 15, .color = muted});

  ui.label("種子（同樣的種子會長出同樣的島）", r.x, r.cutTop(18, 6).cy());
  go |= ui.textField("world-seed", r.cutTop(46), seed_, "留空就隨機產生一座新的島", 24);

  if (ui.button("啟程", foot.cutRight(210), ButtonStyle::Primary) || go) {
    LevelConfig c;
    c.name = name_.empty() ? randomName() : name_;
    c.seed = seed_.empty() ? randomSeed() : seedFromText(seed_);
    c.building = building_;
    c.monsters = monsters_ && !building_;
    game_.createWorld(c);
  }
  if (ui.button("返回", foot.cutLeft(140), ButtonStyle::Quiet)) close();
}

}  // namespace fy
