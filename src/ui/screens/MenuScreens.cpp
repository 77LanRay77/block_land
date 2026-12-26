#include "ui/screens/MenuScreens.h"

#include "game/Game.h"
#include "item/ItemRegistry.h"
#include "platform/Files.h"
#include "ui/screens/KeyBindingScreen.h"
#include "ui/screens/WorldScreens.h"

namespace fy {

using theme::deep, theme::gold, theme::ink, theme::jade, theme::muted, theme::paper, theme::red;

// ───────────────────────── 標題 ─────────────────────────

// 用一塊一塊的方塊拼出「方嶼」兩個字
void TitleScreen::drawLogo(Ui& ui, double x, double y) {
  constexpr int kSize = 40;
  constexpr double kCell = 4.1;
  static const std::array<std::vector<unsigned char>, 2> glyphs = {Font::rasterize("方", kSize), Font::rasterize("嶼", kSize)};
  UiRenderer& d = ui.draw();
  auto noise = [](int x, int y, u32 seed) { return hash2(x, y, seed) / 4294967296.0; };
  for (int pass = 0; pass < 2; pass++)  // 先畫陰影，再畫方塊
    for (int g = 0; g < 2; g++)
      for (int row = 0; row < kSize; row++)
        for (int col = 0; col < kSize; col++) {
          if (glyphs[static_cast<std::size_t>(g)][static_cast<std::size_t>(row * kSize + col)] < 128) continue;
          // 開場時方塊由上往下依序落定
          const double order = (kSize - row) * .009 + noise(col, row, 7) * .25 + g * .18, t = saturate((age_ - .5 - order) / .5);
          if (t <= 0) continue;
          const double drop = (1 - t) * (1 - t) * -70, px = x + (g * (kSize + 3) + col) * kCell, py = y + row * kCell + drop;
          if (pass == 0) {
            d.fill({px + 3, py + 4, kCell, kCell}, Color(0, .02, .03, .45 * t));
            continue;
          }
          const double shade = noise(col, row, static_cast<u32>(g) + 3) * .09, down = static_cast<double>(row) / kSize;
          const Color base = mix(mix(Color(0xfff6e2), Color(0xf2c988), down), Color(.2, .1, .05), shade).withAlpha(t);
          d.fill({px, py, kCell + .3, kCell + .3}, base);
          d.fill({px, py, kCell, 1.1}, Color(1, 1, 1, .5 * t));
          d.fill({px, py + kCell - 1, kCell, 1}, Color(.45, .22, .08, .4 * t));
        }
}

void TitleScreen::draw(Ui& ui) {
  age_ += ui.dt();
  UiRenderer& d = ui.draw();
  const double h = d.height();
  // 左側稍微壓暗，讓選單更清楚
  d.fade({0, 0, 640, h}, Color(.01, .06, .07, .7), Color(.01, .06, .07, 0));

  const double x = 92, y = std::max(70.0, h * .5 - 262);
  drawLogo(ui, x, y);
  const double a = smooth(1.1, 1.9, age_);
  d.pushAlpha(a);
  d.fill({x, y + 184, 5, 20}, red);
  ui.text("島嶼、方塊，與等著被點亮的燈塔", x + 17, y + 194, {.size = 17, .color = paper.withAlpha(.92), .spacing = 3, .shadow = .5});

  Rect menu{x, y + 240, 290, 400};
  const auto worlds = game_.saves().list();
  const bool any = !worlds.empty();
  if (any) {
    if (ui.button("繼續旅程", menu.cutTop(54, 12), ButtonStyle::Primary)) game_.openWorld(worlds.front().id);
    if (ui.button("選擇世界", menu.cutTop(48, 12))) game_.open<WorldSelectScreen>();
  } else if (ui.button("開始旅程", menu.cutTop(54, 12), ButtonStyle::Primary)) {
    game_.open<CreateWorldScreen>();
  }
  if (ui.button("設定", menu.cutTop(48, 12))) game_.open<SettingsScreen>();
  if (ui.button("操作說明", menu.cutTop(48, 12))) game_.open<HelpScreen>();
  if (ui.button("離開遊戲", menu.cutTop(48, 12), ButtonStyle::Quiet)) game_.quit();
  if (any) ui.text("上次：" + worlds.front().config.name + "　第 " + std::to_string(worlds.front().day) + " 天", x + 306, y + 267, {.size = 14, .color = paper.withAlpha(.8), .shadow = .8});
  d.popAlpha();
  ui.text("版本 " FANGYU_VERSION, d.width() - 22, h - 22, {.size = 12.5, .color = paper.withAlpha(.55), .align = Align::Right, .shadow = .6});
}

// ───────────────────────── 暫停 ─────────────────────────

void PauseScreen::draw(Ui& ui) {
  UiRenderer& d = ui.draw();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 400, 406);
  ui.panel(panel);
  Rect r = panel.inset(38, 34);
  const Rect head = r.cutTop(34, 22);
  ui.text("歇一會兒", head.cx(), head.cy(), {.size = 25, .weight = FontWeight::Bold, .align = Align::Center, .spacing = 6});
  if (ui.button("繼續旅程", r.cutTop(50, 12), ButtonStyle::Primary)) close();
  if (ui.button("旅人手記", r.cutTop(46, 12))) game_.open<JournalScreen>();
  if (ui.button("設定", r.cutTop(46, 12))) game_.open<SettingsScreen>();
  if (ui.button("操作說明", r.cutTop(46, 12))) game_.open<HelpScreen>();
  if (ui.button("存檔並回到標題", r.cutTop(46, 12), ButtonStyle::Quiet)) game_.requestLeave();
}

// ───────────────────────── 設定 ─────────────────────────

void SettingsScreen::draw(Ui& ui) {
  UiRenderer& d = ui.draw();
  Settings& s = game_.settings();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 720, 620);
  ui.panel(panel);
  Rect r = panel.inset(40, 32);
  Rect head = r.cutTop(36, 16);
  ui.heading("設定", head);
  constexpr const char* kTabs[] = {"畫面", "操作", "聲音"};
  for (int i = 2; i >= 0; i--)
    if (ui.tab(kTabs[i], head.cutRight(84, 8), tab_ == i)) tab_ = i;
  Rect foot = r.cutBottom(46);

  bool changed = false;
  auto percent = [](double v) { return std::to_string(static_cast<int>(std::round(v * 100))) + "%"; };
  auto row = [&] { return r.cutTop(40, 0); };
  if (tab_ == 0) {
    double distance = s.viewDistance;
    if (ui.slider("視野距離", row(), distance, 4, 24, 1, [](double v) { return std::to_string(static_cast<int>(v)) + " 區塊"; })) s.viewDistance = static_cast<int>(distance), changed = true;
    changed |= ui.slider("視角廣度", row(), s.fov, 55, 100, 1, [](double v) { return std::to_string(static_cast<int>(v)) + "°"; });
    changed |= ui.choice("陰影", row(), s.shadows, {"關閉", "標準", "精細"});
    changed |= ui.choice("粒子效果", row(), s.particles, {"少量", "適中", "豐富"});
    changed |= ui.slider("解析度", row(), s.resolution, .5, 1, .05, percent);
    changed |= ui.slider("暗處亮度", row(), s.brightness, 0, 1, .05, percent);
    changed |= ui.slider("走路晃動", row(), s.bobbing, 0, 1, .1, percent);
    changed |= ui.slider("介面大小", row(), s.uiScale, .7, 1.4, .05, percent);
    changed |= ui.toggle("邊緣平滑（反鋸齒）", row(), s.antialias);
    changed |= ui.toggle("光暈", row(), s.bloom);
    changed |= ui.toggle("顯示更新率", row(), s.showFps);
  } else if (tab_ == 1) {
    changed |= ui.slider("滑鼠靈敏度", row(), s.sensitivity, .1, 3, .05, percent);
    changed |= ui.toggle("上下反轉", row(), s.invertY);
    changed |= ui.toggle("滾輪反轉", row(), s.invertWheel);
    Rect line = row();
    ui.text("鍵盤與滑鼠按鍵", line.x, line.cy(), {.size = 16});
    if (ui.button("更改按鍵", line.cutRight(150).inset(0, 3))) game_.open<KeyBindingScreen>();
    r.cutTop(16);
    d.paragraph(ui.explain("只有觸控板也能玩：用到滑鼠的動作都可以另外設一顆鍵盤按鍵，視角也能用{look_up} {look_down} {look_left} {look_right}轉動。"), r, {.size = 14.5, .color = muted}, 1.7);
  } else {
    changed |= ui.slider("總音量", row(), s.volumes.master, 0, 1, .05, percent);
    changed |= ui.slider("音效", row(), s.volumes.effects, 0, 1, .05, percent);
    changed |= ui.slider("音樂", row(), s.volumes.music, 0, 1, .05, percent);
    changed |= ui.slider("環境聲", row(), s.volumes.ambience, 0, 1, .05, percent);
  }
  if (changed) game_.applySettings();
  if (ui.button("完成", Rect::centered(foot.cx(), foot.cy(), 220, 46), ButtonStyle::Primary)) close();
}

void SettingsScreen::onClosed() { game_.storeSettings(); }

// ───────────────────────── 操作說明 ─────────────────────────

void HelpScreen::draw(Ui& ui) {
  const Rect panel = Rect::centered(ui.draw().width() / 2, ui.draw().height() / 2, 940, 684);
  ui.panel(panel);
  Rect r = panel.inset(42, 32);
  Rect head = r.cutTop(36, 16);
  ui.heading("操作說明", head);
  constexpr const char* kTabs[] = {"操作", "機關"};
  for (int i = 1; i >= 0; i--)
    if (ui.tab(kTabs[i], head.cutRight(84, 8), tab_ == i)) tab_ = i;
  Rect foot = r.cutBottom(46, 10);
  if (tab_ == 0) drawControls(ui, r);
  else drawMachines(ui, r);
  if (ui.button("更改按鍵", foot.cutLeft(170))) game_.open<KeyBindingScreen>();
  if (ui.button("知道了", foot.cutRight(200), ButtonStyle::Primary)) close();
}

void HelpScreen::drawControls(Ui& ui, Rect r) {
  using enum GameAction;
  UiRenderer& d = ui.draw();
  struct Row {
    std::vector<std::string> keys;
    const char* what;
  };
  const KeyBindings& keys = ui.keys();
  auto of = [&](GameAction a) {
    std::vector<std::string> names;
    for (const Trigger& t : keys.of(a))
      if (t) names.push_back(t.name());
    if (names.empty()) names.push_back(keys.label(a));
    return names;
  };
  const std::vector<Row> left = {{{keys.movement()}, "移動"}, {{"滑鼠"}, "轉動視角"}, {of(Jump), "跳躍；水裡往上游"}, {of(Sprint), "奔跑（或連按兩下前進）"}, {of(Crouch), "蹲下，不會掉下邊緣"}, {of(Attack), "挖掘、攻擊（按住）"}, {of(Use), "放置、使用、進食、拉弓"}, {of(Pick), "選取指著的方塊"}, {{keys.hotbar(), "滾輪"}, "切換手上的物品"}};
  const std::vector<Row> right = {{of(Inventory), "背包與合成"}, {of(Journal), "旅人手記"}, {of(Drop), "丟出物品（加 Shift 整疊）"}, {of(SwapHands), "和副手的東西交換"}, {of(Perspective), "切換第一、第三人稱"}, {of(HideHud), "隱藏介面"}, {of(Screenshot), "把畫面存成圖片"}, {of(Debug), "座標與效能資訊"}, {of(Fullscreen), "全螢幕"}, {{keys.label(Jump) + " ×2"}, "建造模式：起飛或降落"}};
  auto column = [&](Rect area, const std::vector<Row>& rows) {
    constexpr double kGap = 5;
    double widest = 0;  // 說明文字對齊在最寬的鍵帽後面
    for (const Row& row : rows) {
      double w = -kGap;
      for (const std::string& k : row.keys) w += ui.keyCapWidth(k) + kGap;
      widest = std::max(widest, w);
    }
    for (const Row& row : rows) {
      const Rect line = area.cutTop(32, 3);
      double x = line.x;
      for (const std::string& k : row.keys) x += ui.keyCap(k, x, line.cy()) + kGap;
      ui.text(row.what, line.x + widest + 16, line.cy(), {.size = 15});
    }
  };
  Rect body = r.cutTop(static_cast<double>(std::max(left.size(), right.size())) * 35, 8);
  column(body.cutLeft(body.w / 2), left);
  column(body, right);

  d.line(r.x, r.y, r.right(), r.y, paper.withAlpha(.15), 1);
  const TextStyle note{.size = 14.5, .color = muted};
  double y = r.y + 12;
  y += d.paragraph(ui.explain("合成：背包裡有 2×2 的格子，對木工台按{use}會有 3×3。點一下配方就會自動鋪好材料，也可以自己擺：左鍵放整疊、拖曳會平均分開，右鍵一次放一個。"), {r.x, y, r.w, 0}, note, 1.6) + 4;
  d.paragraph(ui.explain("只有觸控板也能玩：視角可以用{look_up} {look_down} {look_left} {look_right}轉動，其他動作都能改成順手的鍵。夜裡的霧魅怕光，隨身帶著火把，或躺上草蓆把黑夜睡過去。"), {r.x, y, r.w, 0}, note, 1.6);
}

// 機關的用法直接取自物品說明，新增的機關會自動出現在這裡
void HelpScreen::drawMachines(Ui& ui, Rect r) {
  UiRenderer& d = ui.draw();
  const double used = d.paragraph("地底深處的紅色礦脈是硃砂，撒在地上會連成線。拉桿、按鈕、壓力板送出訊號，沿著線傳給燈、門和活塞；每走一格弱一級，最遠 15 格，接上延遲器又會補滿。訊號也能穿過一塊實心方塊，所以線可以藏在牆裡或地板下。", r.cutTop(0), {.size = 14.5, .color = muted}, 1.6);
  r.cutTop(used, 14);

  std::vector<const Item*> items;
  for (const auto& i : ItemRegistry::get().all())
    if (i->category() == ItemCategory::Signal) items.push_back(i.get());
  std::ranges::stable_partition(items, [](const Item* i) { return !i->block(); });  // 硃砂是一切的起點，排在最前面
  constexpr int kColumns = 2;
  constexpr double kGap = 24, kRow = 47;
  const std::size_t rows = (items.size() + kColumns - 1) / kColumns;
  const Rect grid = ui.beginScroll("machines", r, static_cast<double>(rows) * kRow);
  const double w = (grid.w - kGap * (kColumns - 1)) / kColumns;
  for (std::size_t i = 0; i < items.size(); i++) {
    const double x = grid.x + static_cast<double>(i / rows) * (w + kGap), y = grid.y + static_cast<double>(i % rows) * kRow;
    d.item(*items[i], {x, y, 40, 40});
    ui.text(items[i]->name(), x + 52, y + 12, {.size = 15, .weight = FontWeight::Medium});
    ui.text(ui.explain(items[i]->description()), x + 52, y + 32, {.size = 13, .color = muted});
  }
  ui.endScroll();
}

// ───────────────────────── 旅人手記 ─────────────────────────

void JournalScreen::draw(Ui& ui) {
  Level* level = game_.level();
  if (!level) return close();
  if (ui.pressed(GameAction::Journal)) return close();
  UiRenderer& d = ui.draw();
  QuestLog& log = level->quests();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 1080, 650);
  ui.panel(panel);
  Rect r = panel.inset(40, 32);
  Rect left = r.cutLeft(400, 36);

  // 左頁：主線
  ui.heading("旅途", left.cutTop(36, 14));
  const auto& steps = QuestLog::steps();
  const Rect stepsArea = left;
  Rect at = ui.beginScroll("steps", stepsArea, static_cast<double>(steps.size()) * 56);
  for (int i = 0; i < static_cast<int>(steps.size()); i++) {
    const auto& s = steps[static_cast<std::size_t>(i)];
    const Rect row = at.cutTop(50, 6);
    const bool done = i < log.stepIndex(), now = i == log.stepIndex();
    if (now) {
      d.fill(row, Color(0x2a5255, .7), 5);
      d.fill({row.x, row.y + 7, 4, row.h - 14}, red);
    }
    if (done) d.symbol(Symbol::Check, {row.x + 14, row.y + 13, 24, 24});
    else d.border({row.x + 18, row.y + 17, 16, 16}, now ? gold : paper.withAlpha(.25), 1.5, 3);
    const bool hidden = i > log.stepIndex() + 1;  // 太後面的先保持神祕
    ui.text(hidden ? "？？？" : s.title, row.x + 52, row.y + (hidden ? 25 : 16), {.size = 16, .color = done ? muted : hidden ? muted.withAlpha(.5) : paper, .weight = FontWeight::Medium, .spacing = 1});
    if (!hidden) ui.text(s.detail + (now && s.goal > 1 ? "　" + std::to_string(log.currentProgress()) + " / " + std::to_string(s.goal) : ""), row.x + 52, row.y + 36, {.size = 13.5, .color = now ? gold : muted.withAlpha(done ? .6 : .8)});
  }
  ui.endScroll();

  // 右頁：旅人印記
  Rect head = r.cutTop(36, 14);
  const auto& badges = QuestLog::badges();
  int earned = 0;
  for (const auto& b : badges) earned += log.has(b);
  ui.heading("旅人印記", head);
  ui.text(std::to_string(earned) + " / " + std::to_string(badges.size()), head.right(), head.cy(), {.size = 17, .color = gold, .weight = FontWeight::Medium, .align = Align::Right});
  const Rect foot = r.cutBottom(46, 8);
  constexpr int kColumns = 3;
  const double w = (r.w - 14 - (kColumns - 1) * 8) / kColumns, h = 74;
  const Rect grid = ui.beginScroll("badges", r, std::ceil(static_cast<double>(badges.size()) / kColumns) * (h + 8) - 8);
  for (std::size_t i = 0; i < badges.size(); i++) {
    const auto& b = badges[i];
    const bool has = log.has(b);
    const Rect cell{grid.x + static_cast<double>(i % kColumns) * (w + 8), grid.y + static_cast<double>(i / kColumns) * (h + 8), w, h};
    d.fill(cell, has ? Color(0x3a4a2e, .8) : Color(0, 0, 0, .28), 5);
    d.border(cell, has ? gold.withAlpha(.7) : paper.withAlpha(.1), 1.2, 5);
    if (const Item* icon = ItemRegistry::get().find(b.icon)) d.item(*icon, {cell.x + 6, cell.y + 14, 44, 44}, has ? 1 : .3, has ? 0 : 1);
    ui.text(b.title, cell.x + 56, cell.y + 20, {.size = 14.5, .color = has ? paper : muted, .weight = FontWeight::Bold});
    d.paragraph(b.detail, {cell.x + 56, cell.y + 30, w - 62, 0}, {.size = 12, .color = muted.withAlpha(has ? 1 : .7)}, 1.35);
    if (!has && b.goal > 1) ui.bar({cell.x + 56, cell.bottom() - 9, w - 66, 4}, static_cast<double>(log.progressOf(b)) / b.goal, jade);
  }
  ui.endScroll();
  if (ui.button("闔上手記", {foot.right() - 180, foot.y, 180, 46}, ButtonStyle::Primary)) close();
}

// ───────────────────────── 倒下 ─────────────────────────

void DeathScreen::draw(Ui& ui) {
  Level* level = game_.level();
  if (!level) return close();
  age_ += ui.dt();
  constexpr const char* kCauses[] = {"被擊倒了", "被擊倒了", "被箭射中", "從高處摔落", "在水裡喘不過氣", "碰到了岩漿", "餓到走不動", "被爆竹炸飛", "在光裡散去", "被霧魅奪走了溫度", "被岩蟹夾傷", "被燐火灼傷", "被山豬撞倒", "被黑熊擊倒", "中了機關的箭", "落入世界的縫隙"};
  UiRenderer& d = ui.draw();
  const double cx = d.width() / 2, cy = d.height() / 2 - 60, a = smooth(.3, 1.4, age_);
  d.fill(d.screen(), Color(.25, .03, .02, .3 * a));
  ui.text("你倒下了", cx, cy - 40, {.size = 58, .color = paper.withAlpha(a), .weight = FontWeight::Bold, .align = Align::Center, .spacing = 16, .shadow = .7});
  ui.text(kCauses[static_cast<int>(level->player().causeOfDeath())], cx, cy + 22, {.size = 19, .color = Color(0xf0a58c, a), .align = Align::Center, .spacing = 3, .shadow = .7});
  ui.text("背簍留在原地，跟著羅盤上的記號就能拿回來", cx, cy + 56, {.size = 15, .color = paper.withAlpha(.75 * a), .align = Align::Center, .spacing = 1, .shadow = .7});
  if (age_ < 1.1) return;
  d.pushAlpha(smooth(1.1, 1.6, age_));
  if (ui.button(level->player().spawnPoint() ? "在草蓆上醒來" : "回到出生的地方", Rect::centered(cx, cy + 124, 270, 52), ButtonStyle::Primary)) {
    level->respawn();
    close();
  }
  if (ui.button("存檔並回到標題", Rect::centered(cx, cy + 186, 270, 46), ButtonStyle::Quiet)) {
    level->respawn();
    game_.requestLeave();
  }
  d.popAlpha();
}

// ───────────────────────── 訊息與載入 ─────────────────────────

void MessageScreen::draw(Ui& ui) {
  UiRenderer& d = ui.draw();
  const Rect panel = Rect::centered(d.width() / 2, d.height() / 2, 480, 250);
  ui.panel(panel);
  Rect r = panel.inset(40, 34);
  ui.heading(title_, r.cutTop(34, 14));
  d.paragraph(detail_, r, {.size = 16, .color = muted}, 1.6);
  if (ui.button("好", Rect::centered(panel.cx(), panel.bottom() - 52, 180, 46), ButtonStyle::Primary)) close();
}

void drawLoading(Ui& ui, const Level& level, int radius) {
  constexpr const char* kTips[] = {"霧魅怕光。手裡拿著竹火把，牠們就不敢靠近。", "按{swap_hands}把火把換到副手，另一隻手就能空出來挖礦。", "把地瓜放進陶窯，烤過之後更能填飽肚子。", "找不到煤層也沒關係，原木放進陶窯會燒成木炭。", "割草會得到草纖維，可以搓成繩、織成布。", "藍鵲有時會掉下羽毛，那是做竹箭的好材料。", "點亮燈塔後，附近的夜晚就安全了。", "蹲下（{crouch}）走在邊緣，不會掉下去。", "合成時按住 Shift 點配方，會一次把材料全部鋪上。", "地底的紅色礦脈是硃砂，撒在地上就能把訊號傳到遠處。", "在鐵門前後各放一塊壓力板，走過去門就會自己打開。", "機關怎麼接？操作說明裡有一頁專門介紹。", "覺得哪個按鍵不順手，可以在設定裡換掉。", "拿著地瓜接近梅花鹿，牠會慢慢信任你。", "樟樹葉裡偶爾藏著愛玉子。", "岩蟹對腳步聲很敏感，蹲著走就不會吵醒牠。", "在溫泉裡泡一會兒，傷口會好得比較快。"};
  UiRenderer& d = ui.draw();
  d.gradient(d.screen(), Color(0x12393b), Color(0x071a1c));
  const double cx = d.width() / 2, cy = d.height() / 2, done = level.loading(radius);
  // 一排方塊依進度亮起
  constexpr int kBlocks = 16;
  for (int i = 0; i < kBlocks; i++) {
    const double lit = saturate(done * kBlocks - i), hop = lit > 0 && lit < 1 ? std::sin(ui.time() * 9) * 3 : 0;
    const Rect r = Rect::centered(cx + (i - (kBlocks - 1) / 2.) * 27, cy + 6 + hop, 21, 21);
    d.fill(r, mix(Color(0x1d4447), mix(jade, gold, i / 15.), lit), 3);
    d.fill({r.x + 2, r.y, r.w - 4, 3}, Color(1, 1, 1, .08 + .2 * lit));
  }
  ui.text(level.config().name, cx, cy - 74, {.size = 36, .weight = FontWeight::Bold, .align = Align::Center, .spacing = 8});
  ui.text("島嶼正從海霧中浮現", cx, cy - 32, {.size = 16, .color = muted, .align = Align::Center, .spacing = 4});
  const auto tip = static_cast<std::size_t>(level.config().seed + static_cast<u32>(ui.time() / 6)) % std::size(kTips);
  ui.text(ui.explain(kTips[tip]), cx, cy + 66, {.size = 15.5, .color = paper.withAlpha(.85), .align = Align::Center, .spacing = 1});
}

}  // namespace fy
