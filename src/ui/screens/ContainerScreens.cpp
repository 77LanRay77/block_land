#include "ui/screens/ContainerScreens.h"

#include "game/Game.h"
#include "item/ItemRegistry.h"
#include "world/SignalBlocks.h"

namespace fy {

using theme::deep, theme::gold, theme::ink, theme::jade, theme::muted, theme::paper, theme::red;

// ───────────────────────── 共用 ─────────────────────────

Level& ContainerScreen::level() const { return *game_.level(); }
Player& ContainerScreen::player() const { return level().player(); }

bool ContainerScreen::within(BlockPos p) const { return (p.center() - player().eye()).length() < 8; }

void ContainerScreen::draw(Ui& ui) {
  if (!game_.level() || !player().alive() || !stillValid()) return close();
  if (ui.pressed(GameAction::Inventory)) return close();
  if (spread_ && !ui.input().held(spread_->button)) spread_.reset();
  overPanel_ = false;
  drawContents(ui);
  if (cursor_ && !overPanel_ && ui.active()) {  // 在面板外面放開，就丟到地上
    if (ui.input().pressed(MouseButton::Left)) throwAway(cursor_, true);
    else if (ui.input().pressed(MouseButton::Right)) throwAway(cursor_, false);
  }
  lastMouse_ = ui.mouse();
  ui.setCursorStack(cursor_);
}

void ContainerScreen::onClosed() {
  if (game_.level()) player().putBack(cursor_);
  cursor_ = {};
}

void ContainerScreen::panel(Ui& ui, const Rect& r) {
  overPanel_ = overPanel_ || r.contains(ui.mouse());
  ui.panel(r);
}

void ContainerScreen::throwAway(ItemStack& s, bool all) {
  ItemStack out = s;
  out.count = all ? s.count : 1;
  s.count -= out.count;
  if (s.count <= 0) s = {};
  player().throwItem(out);
}

void ContainerScreen::moveInto(Inventory& from, int index, Inventory& to, int first, int last) {
  ItemStack s = from[index];
  from[index] = {};
  s.count = to.add(s, first, last);
  if (s) from[index] = s;
}

void ContainerScreen::moveWithinBackpack(int index) {
  Inventory& bag = player().inventory();
  if (index < Player::kHotbar) moveInto(bag, index, bag, Player::kHotbar, Player::kSlots);
  else moveInto(bag, index, bag, 0, Player::kHotbar);
}

void ContainerScreen::slot(Ui& ui, const Rect& r, Inventory& items, int index, const SlotRules& rules) {
  ItemStack& s = items[index];
  const bool inHand = &items == &player().inventory() && index == player().selected();
  if (spread_ && ui.active() && crossed(ui.mouse(), r)) spreadInto(ui, items, index, rules);
  if (!ui.slot(r, s, {.selected = inHand, .wrong = rules.wrong, .ghost = rules.ghost, .placeholder = rules.placeholder})) return;
  if (s && !cursor_) ui.itemTip(*s.item, &s);
  const Input& in = ui.input();
  if (in.pressed(MouseButton::Left)) {
    const std::pair<const Inventory*, int> here{&items, index};
    const bool twice = ui.time() - clickTime_ < .3 && lastClick_ == here;
    clickTime_ = ui.time();
    lastClick_ = here;
    const ItemStack hand = cursor_;
    const int had = s ? s.count : 0;
    spread_.reset();
    if (ui.shift() && s && !cursor_) {
      quickMove(items, index);
    } else if (twice && cursor_ && !s) {
      gather(items);
    } else {
      leftClick(s, rules);
      const bool poured = hand && !rules.takeOnly && s.item == hand.item && (!cursor_ || cursor_.item == hand.item);
      if (poured) spread_ = Spread{MouseButton::Left, hand.item, {{&items, index, s.count - had}}};
    }
    ui.audio().play(Sound::Pop, {.35, cursor_ ? 1.25 : .95});
  } else if (in.pressed(MouseButton::Right) || ui.pressed(GameAction::Use)) {  // 觸控板不好按右鍵，用鍵盤也可以
    const ItemStack hand = cursor_;
    lastClick_ = {};  // 中間做了別的事，就不算連按兩下
    spread_.reset();
    rightClick(s, rules);
    if (hand && cursor_.count < hand.count) spread_ = Spread{MouseButton::Right, hand.item, {{&items, index, 1}}};
    ui.audio().play(Sound::Pop, {.35, 1.4});
  }
  for (int i = 0; i < Player::kHotbar; i++)
    if (ui.pressed(slotAction(i))) swapWith(s, player().inventory()[i], rules);
  if (ui.pressed(GameAction::SwapHands)) swapWith(s, player().offhand()[0], rules);
  if (s && ui.pressedOrRepeated(GameAction::Drop)) throwAway(s, ui.shift());
}

// 滑鼠移動得很快時一幀會跳過好幾格，所以要沿著路徑檢查
bool ContainerScreen::crossed(const Vec2& mouse, const Rect& r) const {
  const double dx = mouse.x - lastMouse_.x, dy = mouse.y - lastMouse_.y;
  const int steps = 1 + static_cast<int>(std::hypot(dx, dy) / 10);
  for (int i = 1; i <= steps; i++)
    if (r.contains({lastMouse_.x + dx * i / steps, lastMouse_.y + dy * i / steps})) return true;
  return false;
}

void ContainerScreen::spreadInto(Ui& ui, Inventory& items, int index, const SlotRules& rules) {
  Spread& s = *spread_;
  if (cursor_ && cursor_.item != s.item) return;  // 中途換了手上的東西
  if (std::any_of(s.shares.begin(), s.shares.end(), [&](const Spread::Share& x) { return x.items == &items && x.index == index; })) return;
  if (rules.takeOnly || (rules.accepts && !rules.accepts(*s.item))) return;
  ItemStack& cell = items[index];
  if (cell && (cell.item != s.item || cell.count >= s.item->maxStack())) return;
  if (s.button == MouseButton::Right) {
    if (!cursor_) return;
    cell = {s.item, cell ? cell.count + 1 : 1};
    if (--cursor_.count <= 0) cursor_ = {};
    s.shares.push_back({&items, index, 1});
  } else {
    int total = cursor_ ? cursor_.count : 0;
    for (const Spread::Share& x : s.shares) total += x.given;
    if (total <= static_cast<int>(s.shares.size())) return;  // 不夠再多分一格
    s.shares.push_back({&items, index, 0});
    shareEvenly();
  }
  lastClick_ = {};
  ui.audio().play(Sound::Pop, {.25, 1.4});
}

void ContainerScreen::shareEvenly() {
  Spread& s = *spread_;
  int total = cursor_ ? cursor_.count : 0;
  for (Spread::Share& x : s.shares) {  // 先收回這次放進去的，格子裡原本就有的不動
    ItemStack& cell = (*x.items)[x.index];
    const int n = cell && cell.item == s.item ? std::min(x.given, cell.count) : 0;
    total += n;
    cell.count -= n;
    if (cell.count <= 0) cell = {};
    x.given = 0;
  }
  const int each = total / static_cast<int>(s.shares.size());
  for (Spread::Share& x : s.shares) {
    ItemStack& cell = (*x.items)[x.index];
    if (cell && cell.item != s.item) continue;
    const int had = cell ? cell.count : 0, n = std::min(each, s.item->maxStack() - had);
    if (n <= 0) continue;
    cell = {s.item, had + n};
    x.given = n;
    total -= n;
  }
  cursor_ = total > 0 ? ItemStack{s.item, total} : ItemStack{};
}

void ContainerScreen::leftClick(ItemStack& s, const SlotRules& rules) {
  auto pour = [](ItemStack& from, ItemStack& to) {  // 盡量倒過去
    const int n = std::min(from.count, to.item->maxStack() - to.count);
    to.count += n;
    from.count -= n;
    if (from.count <= 0) from = {};
  };
  if (!cursor_) {
    std::swap(cursor_, s);
  } else if (rules.takeOnly) {
    if (stacksWith(cursor_, s)) pour(s, cursor_);
  } else if (rules.accepts && !rules.accepts(*cursor_.item)) {
    return;
  } else if (stacksWith(cursor_, s)) {
    pour(cursor_, s);
  } else {
    std::swap(cursor_, s);
  }
}

void ContainerScreen::rightClick(ItemStack& s, const SlotRules& rules) {
  if (!cursor_) {  // 拿一半
    if (!s) return;
    cursor_ = s;
    cursor_.count = (s.count + 1) / 2;
    s.count -= cursor_.count;
    if (s.count <= 0) s = {};
    return;
  }
  if (rules.takeOnly || (rules.accepts && !rules.accepts(*cursor_.item))) return;
  if (!s) {
    s = cursor_;
    s.count = 1;
  } else if (stacksWith(cursor_, s) && s.count < s.item->maxStack()) {
    s.count++;
  } else {
    return;
  }
  if (--cursor_.count <= 0) cursor_ = {};
}

void ContainerScreen::swapWith(ItemStack& s, ItemStack& other, const SlotRules& rules) {
  if (&other == &s) return;
  if (other && (rules.takeOnly || (rules.accepts && !rules.accepts(*other.item)))) return;
  std::swap(s, other);
}

void ContainerScreen::gather(Inventory& items) {
  auto collect = [&](Inventory& from) {
    for (int i = 0; i < from.size() && cursor_.count < cursor_.item->maxStack(); i++)
      if (stacksWith(from[i], cursor_)) {
        const int n = std::min(from[i].count, cursor_.item->maxStack() - cursor_.count);
        cursor_.count += n;
        from[i].count -= n;
        if (from[i].count <= 0) from[i] = {};
      }
  };
  collect(items);
  if (&items != &player().inventory()) collect(player().inventory());
}

void ContainerScreen::grid(Ui& ui, double x, double y, Inventory& items, int first, int last, int columns) {
  for (int i = first; i < last; i++) {
    const int column = (i - first) % columns, row = (i - first) / columns;
    slot(ui, {x + column * (kCell + kGap), y + row * (kCell + kGap), kCell, kCell}, items, i);
  }
}

void ContainerScreen::drawBackpack(Ui& ui, const Rect& at) {
  Inventory& bag = player().inventory();
  const Rect hotbar{at.x, at.y + gridHeight(3) + 14, gridWidth(), kCell};
  grid(ui, at.x, at.y, bag, Player::kHotbar, Player::kSlots);
  grid(ui, hotbar.x, hotbar.y, bag, 0, Player::kHotbar);
  drawOffhand(ui, hotbar);
}

// 副手只有一格，掛在面板左側，和快捷欄排在同一列
void ContainerScreen::drawOffhand(Ui& ui, const Rect& hotbar) {
  constexpr double kPanelEdge = 32, kPad = 11, kTitle = 26;  // kPanelEdge：格子到面板邊緣的距離
  const Rect side{hotbar.x - kPanelEdge - 8 - kCell - kPad * 2, hotbar.y - kTitle, kCell + kPad * 2, kTitle + kCell + kPad};
  const Rect cell{side.x + kPad, hotbar.y, kCell, kCell};
  overPanel_ = overPanel_ || side.contains(ui.mouse());
  UiRenderer& d = ui.draw();
  d.glow(side.shifted(0, 4), Color(0, .02, .03, .45), 12);
  d.gradient(side, Color(0x143336, .95), Color(0x0a1f22, .97), 7);
  d.border(side, paper.withAlpha(.2), 1.5, 7);
  ui.text("副手", side.cx(), side.y + kTitle / 2 + 1, {.size = 13, .color = muted, .align = Align::Center, .spacing = 1});
  slot(ui, cell, player().offhand(), 0);
  if (ui.hovered(cell) && !player().offhand()[0] && !cursor_) ui.tip("副手", ui.explain("放火把、食物或方塊，主手沒事做時就會用它。指著任何一格按{swap_hands}可以對調"));
}

void ContainerScreen::sortButton(Ui& ui, const Rect& r, Inventory& items, int first, int last) {
  if (ui.button("整理", r, ButtonStyle::Quiet)) items.sort(first, last);
}

// ───────────────────────── 木箱與發射器 ─────────────────────────

void StorageScreen::quickMove(Inventory& from, int index) {
  Inventory &bag = player().inventory(), &box = storage();
  if (&from == &box) moveInto(box, index, bag, 0, bag.size());
  else moveInto(from, index, box, 0, box.size());
}

StorageScreen::Areas StorageScreen::drawFrame(Ui& ui, const std::string& title) {
  Inventory &bag = player().inventory(), &box = storage();
  const Rect all = Rect::centered(ui.draw().width() / 2, ui.draw().height() / 2, gridWidth() + 64, 596);
  panel(ui, all);
  Rect r = all.inset(32, 28);
  Rect head = r.cutTop(34, 14);
  ui.heading(title, head);
  sortButton(ui, head.cutRight(70, 8), box, 0, box.size());
  const Rect slots = r.cutTop(gridHeight(3), 24);
  Rect second = r.cutTop(34, 14);
  ui.heading("背包", second);
  sortButton(ui, second.cutRight(70), bag, Player::kHotbar, bag.size());
  drawBackpack(ui, r);
  return {head, slots};
}

bool ChestScreen::stillValid() const { return within(pos_) && dynamic_cast<const ChestBlock*>(&level().world().blockAt(pos_)); }

void ChestScreen::onClosed() {
  ContainerScreen::onClosed();
  if (game_.level()) level().audio().playAt(Sound::ChestClose, pos_.center());
}

void ChestScreen::drawContents(Ui& ui) {
  Inventory &bag = player().inventory(), &box = storage();
  auto [head, slots] = drawFrame(ui, "木箱");
  if (ui.button("全部拿取", head.cutRight(100, 8), ButtonStyle::Quiet))
    for (int i = 0; i < box.size(); i++)
      if (box[i]) moveInto(box, i, bag, 0, bag.size());
  if (ui.button("放入同類", head.cutRight(100), ButtonStyle::Quiet))
    for (int i = Player::kHotbar; i < bag.size(); i++)
      if (bag[i] && box.has(*bag[i].item)) moveInto(bag, i, box, 0, box.size());
  grid(ui, slots.x, slots.y, box, 0, box.size());
}

bool DispenserScreen::stillValid() const { return within(pos_) && dynamic_cast<const DispenserBlock*>(&level().world().blockAt(pos_)); }

void DispenserScreen::drawContents(Ui& ui) {
  constexpr int kAcross = 3;
  Inventory& box = storage();
  const Rect slots = drawFrame(ui, "發射器").slots;
  ui.draw().fill(slots.inset(0, -8), Color(0, 0, 0, .22), 5);
  grid(ui, slots.x + 16, slots.y, box, 0, box.size(), kAcross);
  // 說明寫在右邊空著的地方
  const double x = slots.x + 16 + gridWidth(kAcross) + 28;
  double y = slots.y + 18;
  ui.text("每收到一次訊號，隨機送出一樣", x, y, {.size = 15});
  y += 8;
  for (const char* line : {"竹箭射出、爆竹點燃、煙火天燈升空", "裝水的竹筒倒水，空竹筒把水收回來", "其他東西丟到地上；前面有木箱、", "陶窯或發射器的話，就直接放進去"}) ui.text(line, x, y += 25, {.size = 13.5, .color = muted});
}

// ───────────────────────── 陶窯 ─────────────────────────

bool KilnScreen::stillValid() const { return within(pos_) && dynamic_cast<const KilnBlock*>(&level().world().blockAt(pos_)); }

void KilnScreen::quickMove(Inventory& from, int index) {
  Inventory &bag = player().inventory(), &kiln = level().kilnAt(pos_).items();
  if (&from == &kiln) return moveInto(kiln, index, bag, 0, bag.size());
  const Item& item = *from[index].item;
  auto open = [&](int slot) { return !kiln[slot] || (stacksWith(kiln[slot], from[index]) && kiln[slot].count < item.maxStack()); };
  if (RecipeBook::get().smelt(item) && open(KilnEntity::Input)) moveInto(from, index, kiln, KilnEntity::Input, KilnEntity::Input + 1);
  else if (item.fuelSeconds() > 0 && open(KilnEntity::Fuel)) moveInto(from, index, kiln, KilnEntity::Fuel, KilnEntity::Fuel + 1);
  else if (&from == &bag) moveWithinBackpack(index);
  else moveInto(from, index, bag, 0, bag.size());
}

void KilnScreen::drawContents(Ui& ui) {
  UiRenderer& d = ui.draw();
  KilnEntity& kiln = level().kilnAt(pos_);
  Inventory& items = kiln.items();
  const Rect all = Rect::centered(d.width() / 2, d.height() / 2, gridWidth() + 64, 566);
  panel(ui, all);
  Rect r = all.inset(32, 28);
  ui.heading("陶窯", r.cutTop(34, 14));

  const Rect work = r.cutTop(146, 22);
  d.fill(work, Color(0, 0, 0, .22), 5);
  const Rect input{work.x + 78, work.y + 12, kCell, kCell}, fuel{input.x, work.bottom() - 12 - kCell, kCell, kCell};
  ui.text("材料", input.x - 14, input.cy(), {.size = 14, .color = muted, .align = Align::Right});
  ui.text("燃料", fuel.x - 14, fuel.cy(), {.size = 14, .color = muted, .align = Align::Right});
  slot(ui, input, items, KilnEntity::Input, {.accepts = [](const Item& i) { return RecipeBook::get().smelt(i).has_value(); }});
  slot(ui, fuel, items, KilnEntity::Fuel, {.accepts = [](const Item& i) { return i.fuelSeconds() > 0; }});
  ui.bar({input.x, work.cy() - 3, kCell, 6}, kiln.flame(), Color(0xf08a3c));

  const Rect track{input.right() + 28, work.cy() - 7, 150, 14}, output{track.right() + 28, work.cy() - 34, 68, 68};
  ui.bar(track, kiln.progress(), gold);
  slot(ui, output, items, KilnEntity::Output, {.takeOnly = true});
  std::string status = "放進材料與燃料";
  if (const auto result = items[KilnEntity::Input] ? RecipeBook::get().smelt(*items[KilnEntity::Input].item) : std::nullopt) {
    status = kiln.burning() ? "正在燒製　" + result->item->name() : items[KilnEntity::Output] && items[KilnEntity::Output].item != result->item ? "先把成品拿走" : "還需要燃料";
  }
  ui.text(status, track.cx(), track.y - 20, {.size = 14, .color = kiln.burning() ? gold : muted, .align = Align::Center});
  if (kiln.burning())  // 窯火的搖曳
    for (int i = 0; i < 3; i++) {
      const double flicker = 6 + 5 * std::abs(std::sin(ui.time() * (7 + i * 2) + i));
      d.fill({track.cx() - 13 + i * 10., track.bottom() + 26 - flicker, 6, flicker}, mix(Color(0xf0682c), gold, i / 2.), 1);
    }

  Rect head = r.cutTop(34, 14);
  ui.heading("背包", head);
  sortButton(ui, head.cutRight(70), player().inventory(), Player::kHotbar, Player::kSlots);
  drawBackpack(ui, r);
}

}  // namespace fy
