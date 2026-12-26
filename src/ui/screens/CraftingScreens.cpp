#include "ui/screens/CraftingScreens.h"

#include "game/Game.h"
#include "item/ItemRegistry.h"

namespace fy {

using theme::gold, theme::muted, theme::paper, theme::red;

namespace {

// 物品清單：右側留給捲軸，所以一列少放一點
constexpr int kAcross = 7;
constexpr double kTile = 59, kSpace = 5;

double listHeight(std::size_t count) { return std::ceil(static_cast<double>(count) / kAcross) * (kTile + kSpace) - kSpace; }
Rect tileAt(const Rect& list, std::size_t i) { return {list.x + static_cast<double>(i % kAcross) * (kTile + kSpace), list.y + static_cast<double>(i / kAcross) * (kTile + kSpace), kTile, kTile}; }

bool fitsInto(const ItemStack& stack, const ItemStack& more) { return !stack || (stacksWith(stack, more) && stack.count + more.count <= more.item->maxStack()); }

}  // namespace

// ───────────────────────── 共用 ─────────────────────────

void CraftingScreen::onClosed() {
  ContainerScreen::onClosed();
  if (!game_.level()) return;
  for (int i = 0; i < grid_.cells().size(); i++) player().putBack(std::exchange(grid_.cells()[i], ItemStack{}));
}

void CraftingScreen::quickMove(Inventory& from, int index) {
  if (&from == &player().inventory()) moveWithinBackpack(index);
  else moveInto(from, index, player().inventory(), 0, Player::kSlots);  // 合成格與副手
}

void CraftingScreen::collect() {
  for (int i = 0; i < grid_.cells().size(); i++)
    if (grid_.cells()[i]) moveInto(grid_.cells(), i, player().inventory(), 0, Player::kSlots);
  demo_ = nullptr;
}

void CraftingScreen::choose(Ui& ui, const Recipe& recipe) {
  if (!recipe.fits(grid_.size())) {
    ui.audio().play(Sound::Refuse, {.6});
    return;
  }
  Inventory& bag = player().inventory();
  if (cursor_ && canCraft(recipe)) {  // 手上抓著的也算材料，先放回背包
    cursor_.count = bag.add(cursor_);
    if (!cursor_) cursor_ = {};
  }
  bool laid = false;
  while (grid_.layOut(recipe, bag)) {
    laid = true;
    if (!ui.shift()) break;  // 按著 Shift 就一直鋪到材料用完
  }
  if (laid) demo_ = nullptr;
  else if (grid_.recipe() != &recipe) demo_ = demo_ == &recipe ? nullptr : &recipe;
  else return ui.audio().play(Sound::Refuse, {.6});  // 已經鋪好了，但是沒有材料再多鋪一份
  ui.click();
}

std::string CraftingScreen::recipeNote(const Recipe& recipe) const {
  if (!recipe.fits(grid_.size())) return "要到木工台，用 3×3 的格子才擺得下";
  if (grid_.recipe() == &recipe) return "已經鋪好了。再點一下會多鋪一份";
  if (canCraft(recipe)) return "點一下就鋪好材料，按住 Shift 點會全部鋪上";
  return demo_ == &recipe ? "再點一下就不再示範" : "材料還不夠，點一下先看擺法";
}

int CraftingScreen::have(const Ingredient& need) const { return player().inventory().count(need) + grid_.cells().count(need) + (cursor_ && need.accepts(*cursor_.item) ? cursor_.count : 0); }

bool CraftingScreen::canCraft(const Recipe& r) const {
  return r.fits(grid_.size()) && std::all_of(r.needs().begin(), r.needs().end(), [this](const Recipe::Need& n) { return have(n.ingredient) >= n.count; });
}

const Item& CraftingScreen::hint(const Ui& ui, const Ingredient& need) const {
  for (const Item* option : need.options())
    if (player().inventory().has(*option) || (cursor_ && cursor_.item == option)) return *option;
  return ui.sample(need);
}

bool CraftingScreen::shows(const Item& item) const { return tab_ == 0 || static_cast<int>(item.category()) == tab_ - 1; }

void CraftingScreen::drawTabs(Ui& ui, const Rect& area) {
  constexpr const char* kTabs[] = {"全部", "自然", "建材", "設施", "機關", "工具", "食物", "材料"};
  constexpr int n = static_cast<int>(std::size(kTabs));
  const double w = (area.w - 5 * (n - 1)) / n;
  for (int i = 0; i < n; i++)
    if (ui.tab(kTabs[i], {area.x + i * (w + 5), area.y, w, area.h}, tab_ == i)) tab_ = i;
}

void CraftingScreen::drawContents(Ui& ui) {
  UiRenderer& d = ui.draw();
  constexpr double kPad = 28, kHeight = 620, kSide = gridWidth() + kPad * 2;
  const double x = d.width() / 2 - kSide - 7, y = (d.height() - kHeight) / 2;
  const Rect left{x, y, kSide, kHeight}, right{x + kSide + 14, y, kSide, kHeight};
  panel(ui, left);
  panel(ui, right);

  Rect r = left.inset(kPad, 26);
  Rect head = r.cutTop(34, 14);
  ui.heading("背包", head);
  sortButton(ui, head.cutRight(76), player().inventory(), Player::kHotbar, Player::kSlots);
  drawBackpack(ui, r.cutBottom(kBackpackHeight, 20));
  drawTraveler(ui, r);
  drawRight(ui, right.inset(kPad, 26));
}

void CraftingScreen::drawTraveler(Ui& ui, Rect area) {
  UiRenderer& d = ui.draw();
  if (level().config().building) {
    d.paragraph(ui.explain(buildingNote()), area, {.size = 15, .color = muted}, 1.7);
    return;
  }
  const Player& p = player();
  Rect row = area.cutTop(42, 14);
  auto chip = [&](Symbol s, const std::string& name, const std::string& value) {
    const Rect c = row.cutLeft((gridWidth() - 16) / 3, 8);
    d.fill(c, Color(0, 0, 0, .28), 4);
    d.symbol(s, {c.x + 8, c.cy() - 13, 26, 26});
    ui.text(name, c.x + 41, c.cy(), {.size = 13, .color = muted});
    ui.text(value, c.right() - 11, c.cy(), {.size = 15, .weight = FontWeight::Medium, .align = Align::Right});
  };
  const auto whole = [](double v) { return std::to_string(static_cast<int>(std::ceil(v))); };
  chip(Symbol::Heart, "生命", whole(p.health()) + " / " + whole(p.maxHealth()));
  chip(Symbol::Bowl, "飽足", whole(p.satiety()) + " / " + whole(Player::kMaxSatiety));
  chip(Symbol::Shield, "防護", whole(p.protection() * 100) + "%");

  const auto* step = level().quests().current();
  d.fill(area, Color(0, 0, 0, .2), 5);
  d.fill({area.x, area.y + 10, 4, area.h - 20}, red);
  const Rect text = area.inset(20, 14);
  if (!step) {
    ui.text("旅途圓滿", text.x, text.y + 12, {.size = 18, .weight = FontWeight::Bold, .spacing = 1});
    d.paragraph("所有的目標都完成了。這座島接下來要長成什麼樣子，由你決定。", {text.x, text.y + 32, text.w, 0}, {.size = 15, .color = muted}, 1.6);
    return;
  }
  ui.text("目前的目標", text.x, text.y + 4, {.size = 12.5, .color = Color(0xf0826a), .weight = FontWeight::Medium, .spacing = 2});
  ui.text(step->title, text.x, text.y + 29, {.size = 19, .weight = FontWeight::Bold, .spacing = 1});
  const std::string count = step->goal > 1 ? "　" + std::to_string(level().quests().currentProgress()) + " / " + std::to_string(step->goal) : "";
  ui.text(step->detail + count, text.x, text.y + 55, {.size = 15.5, .color = gold});
  d.paragraph(ui.explain(step->hint), {text.x, text.y + 70, text.w, 0}, {.size = 14.5, .color = muted}, 1.6);
}

// ───────────────────────── 合成格 ─────────────────────────

void CraftingScreen::drawCrafting(Ui& ui, Rect r) {
  Rect head = r.cutTop(34, 12);
  ui.heading(title_, head);
  if (ui.button("收回材料", head.cutRight(100), ButtonStyle::Quiet, !grid_.empty() || demo_)) collect();
  drawBench(ui, r.cutTop(gridWidth(grid_.size()) + 28, 14));
  drawGuide(ui, r);
}

void CraftingScreen::drawBench(Ui& ui, const Rect& area) {
  UiRenderer& d = ui.draw();
  d.fill(area, Color(0, 0, 0, .22), 5);
  const int n = grid_.size();
  const double side = gridWidth(n);
  const Rect board{area.x + 24, area.cy() - side / 2, side, side};
  d.fill(board.inset(-7), Color(0x6b4a30, .4), 6);
  d.border(board.inset(-7), Color(0xc98a4a, .35), 1.2, 6);

  const Recipe* recipe = grid_.recipe();
  const Recipe::Cells plan = demo_ && !recipe ? demo_->compare(grid_) : Recipe::Cells{};
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) {
      const int i = grid_.indexOf(x, y);
      const Recipe::Cell& cell = plan[static_cast<std::size_t>(i)];
      slot(ui, {board.x + x * (kCell + kGap), board.y + y * (kCell + kGap), kCell, kCell}, grid_.cells(), i, {.ghost = cell.missing ? &hint(ui, *cell.missing) : nullptr, .wrong = cell.wrong});
    }

  const Rect product = Rect::centered((board.right() + area.right()) / 2 + 28, area.cy() - 13, 74, 74);
  drawProduct(ui, product);
  recipe = grid_.recipe();
  ui.text("→", (board.right() + 7 + product.x) / 2, product.cy(), {.size = 36, .color = recipe ? gold : muted.withAlpha(.35), .weight = FontWeight::Bold, .align = Align::Center});
  std::string caption;
  if (recipe) caption = recipe->output().item->name() + (recipe->output().count > 1 ? " ×" + std::to_string(recipe->output().count) : "");
  else if (std::any_of(plan.begin(), plan.end(), [](const Recipe::Cell& c) { return c.wrong; })) caption = "紅框的格子放錯了";
  else if (demo_) caption = "材料還不夠，先看擺法";
  else caption = grid_.empty() ? "點配方，或自己擺" : "這樣還做不出東西";
  ui.text(caption, product.cx(), product.bottom() + 19, {.size = 15, .color = recipe ? gold : muted, .weight = recipe ? FontWeight::Bold : FontWeight::Regular, .align = Align::Center});
}

void CraftingScreen::drawProduct(Ui& ui, const Rect& r) {
  const Recipe* recipe = grid_.recipe();
  const ItemStack product = recipe ? recipe->output() : ItemStack{};
  if (!ui.slot(r, product, {.ready = recipe != nullptr}) || !recipe) return;
  if (!cursor_) ui.itemTip(*product.item, &product);
  const Input& in = ui.input();
  if (in.pressed(MouseButton::Left) || in.pressed(MouseButton::Right)) {
    bool made = true;
    if (ui.shift()) {
      made = craftAll(*recipe) > 0;
    } else if (fitsInto(cursor_, product)) {  // 拿在手上；手上有別的東西時先不做，才不會浪費材料
      const int held = cursor_ ? cursor_.count : 0;
      cursor_ = level().craft(grid_);
      cursor_.count += held;
    } else {
      made = false;
    }
    ui.audio().play(made ? Sound::Craft : Sound::Refuse, {made ? .8 : .6});
    return;
  }
  Inventory& bag = player().inventory();
  for (int i = 0; i < Player::kHotbar; i++) {
    if (!ui.pressed(slotAction(i)) || !fitsInto(bag[i], product)) continue;
    ItemStack made = level().craft(grid_);
    made.count = bag.add(made, i, i + 1);
    player().putBack(made);
    ui.audio().play(Sound::Craft, {.8});
    return;
  }
  if (ui.pressedOrRepeated(GameAction::Drop)) player().throwItem(level().craft(grid_));
}

int CraftingScreen::craftAll(const Recipe& recipe) {
  int times = 0;
  while (grid_.recipe() == &recipe && player().inventory().roomFor(*recipe.output().item) >= recipe.output().count) {
    player().putBack(level().craft(grid_));
    times++;
  }
  return times;
}

// ───────────────────────── 配方清單 ─────────────────────────

void CraftingScreen::drawGuide(Ui& ui, Rect r) {
  Rect tabs = r.cutTop(30, 10);
  const Rect ready = tabs.cutRight(84, 10);
  const bool filtering = onlyReady_;
  if (ui.tab("做得出來", ready, filtering)) onlyReady_ = true;
  else if (filtering && ui.clicked(ready)) onlyReady_ = false, ui.click();
  if (ui.hovered(ready)) ui.tip("只列出材料足夠的配方");
  drawTabs(ui, tabs);
  const Rect foot = r.cutBottom(20, 8);
  ui.text(ui.explain(guideNote()), foot.x, foot.cy(), {.size = 13.5, .color = muted});

  std::vector<const Recipe*> shown;
  for (const auto& recipe : RecipeBook::get().crafting())
    if (shows(*recipe->output().item) && (!onlyReady_ || canCraft(*recipe))) shown.push_back(recipe.get());
  std::stable_partition(shown.begin(), shown.end(), [this](const Recipe* p) { return p->fits(grid_.size()); });  // 這裡擺得下的排前面
  if (shown.empty()) ui.draw().paragraph("手邊的材料還做不出東西。去砍樹、割草、挖石頭吧。", {r.x, r.y + 24, r.w, 0}, {.size = 15, .color = muted}, 1.6);

  const Recipe* laid = grid_.recipe();
  const Rect list = ui.beginScroll("recipes", r, listHeight(shown.size()));
  for (std::size_t i = 0; i < shown.size(); i++) {
    const Recipe& recipe = *shown[i];
    const Rect tile = tileAt(list, i);
    if (tile.bottom() < r.y || tile.y > r.bottom()) continue;
    const bool possible = canCraft(recipe);
    if (!ui.slot(tile, recipe.output(), {.selected = demo_ == &recipe || laid == &recipe, .dimmed = !possible, .ready = possible})) continue;
    if (!cursor_) ui.recipeTip(recipe, [this](const Ingredient& need) { return have(need); }, recipeNote(recipe));
    if (ui.clicked(tile)) choose(ui, recipe);
  }
  ui.endScroll();
}

// ───────────────────────── 背包 ─────────────────────────

void InventoryScreen::drawRight(Ui& ui, const Rect& area) {
  if (level().config().building) drawPalette(ui, area);
  else CraftingScreen::drawRight(ui, area);
}

void InventoryScreen::drawPalette(Ui& ui, Rect r) {
  Rect head = r.cutTop(34, 12);
  ui.heading("所有物品", head);
  ui.textField("palette", head.cutRight(220), search_, "搜尋", 12);
  drawTabs(ui, r.cutTop(30, 12));
  const Rect foot = r.cutBottom(22, 8);

  std::vector<const Item*> shown;
  for (const auto& item : ItemRegistry::get().all())
    if (shows(*item) && (search_.empty() || item->name().find(search_) != std::string::npos || item->key().find(search_) != std::string::npos)) shown.push_back(item.get());
  const Rect list = ui.beginScroll("palette", r, listHeight(shown.size()));
  for (std::size_t i = 0; i < shown.size(); i++) {
    const Item& item = *shown[i];
    const Rect tile = tileAt(list, i);
    if (tile.bottom() < r.y || tile.y > r.bottom()) continue;
    if (!ui.slot(tile, {&item, 1})) continue;
    if (!cursor_) ui.itemTip(item);
    const ItemStack full{&item, item.maxStack()};
    const Input& in = ui.input();
    if (in.pressed(MouseButton::Left)) {
      if (ui.shift()) player().inventory().add(full);
      else cursor_ = cursor_ ? ItemStack{} : full;  // 抓著東西時點這裡，就把它放回去
      ui.click();
    } else if (in.pressed(MouseButton::Right)) {
      cursor_ = {&item, cursor_.item == &item ? std::min(item.maxStack(), cursor_.count + 1) : 1};
      ui.click();
    }
    for (int k = 0; k < Player::kHotbar; k++)
      if (ui.pressed(slotAction(k))) player().inventory()[k] = full;
    if (ui.pressed(GameAction::SwapHands)) player().offhand()[0] = full;
  }
  ui.endScroll();
  ui.text("點一下拿起整疊，加 Shift 直接放進背包，按快捷欄的鍵放進那一格", foot.x, foot.cy(), {.size = 13.5, .color = muted});
}

// ───────────────────────── 木工台 ─────────────────────────

bool WorkbenchScreen::stillValid() const { return within(pos_) && dynamic_cast<const WorkbenchBlock*>(&level().world().blockAt(pos_)); }

}  // namespace fy
