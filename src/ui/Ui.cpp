#include "ui/Ui.h"

namespace fy {

using theme::deep, theme::gold, theme::ink, theme::jade, theme::muted, theme::paper, theme::red;

namespace {

// UTF-8 的字元邊界
std::size_t nextChar(const std::string& s, std::size_t i) {
  if (i < s.size()) i++;
  while (i < s.size() && (static_cast<u8>(s[i]) & 0xC0) == 0x80) i++;
  return i;
}
std::size_t previousChar(const std::string& s, std::size_t i) {
  if (i > 0) i--;
  while (i > 0 && (static_cast<u8>(s[i]) & 0xC0) == 0x80) i--;
  return i;
}
int countChars(const std::string& s) {
  return static_cast<int>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<u8>(c) & 0xC0) != 0x80; }));
}

constexpr double kTipCell = 31, kTipGap = 3;  // 提示框裡的配方小格

std::string secondsText(double s) { return std::to_string(static_cast<int>(std::round(s))) + " 秒"; }

}  // namespace

void Ui::begin(const Window& window, const Input& input, double dt, double userScale) {
  draw_.begin(window, userScale);
  input_ = &input;
  window_ = &window;
  dt_ = dt;
  time_ += dt;
  blink_ += dt;
  const double k = window.pixelRatio() / draw_.scale();
  mouse_ = {input.mouse().x * k, input.mouse().y * k};
  wheel_ = input.wheel() * k;
  clips_ = {draw_.screen()};
  clip_ = clips_.back();
  active_ = true;
  caret_.reset();
  tip_.clear();
  cursor_ = {};
  if (!input.held(MouseButton::Left)) dragging_.clear();
  if (!focusDrawn_) focused_.clear();
  focusDrawn_ = false;
}

void Ui::end() {
  drawTip();
  if (cursor_) stack(Rect::centered(mouse_.x, mouse_.y, 50, 50), cursor_);
  draw_.end();
}

bool Ui::shortcut(GameAction a, bool (Trigger::*test)(const Input&) const) const {
  if (!active_ || typing()) return false;
  const auto& triggers = keys_.of(a);
  return std::any_of(triggers.begin(), triggers.end(), [&](const Trigger& t) { return !t.pointing() && (t.*test)(*input_); });
}

double Ui::ease(const std::string& id, bool on, double speed) {
  double& v = eased_[id];
  v += ((on ? 1 : 0) - v) * approach(speed, dt_);
  return v;
}

// ───────────────────────── 面板與文字 ─────────────────────────

void Ui::panel(const Rect& r) {
  draw_.glow(r.shifted(0, 5), Color(0, .02, .03, .5), 18);
  draw_.gradient(r, Color(0x143336, .95), Color(0x0a1f22, .97), 7);
  draw_.border(r, paper.withAlpha(.2), 1.5, 7);
  draw_.border(r.inset(6), paper.withAlpha(.07), 1, 5);
  // 四角的朱紅小方塊
  for (const double x : {r.x + 10, r.right() - 15})
    for (const double y : {r.y + 10, r.bottom() - 15}) draw_.fill({x, y, 5, 5}, red.withAlpha(.9));
}

void Ui::heading(const std::string& s, const Rect& r) {
  draw_.fill({r.x, r.cy() - 11, 5, 22}, red);
  text(s, r.x + 16, r.cy(), {.size = 22, .weight = FontWeight::Bold, .spacing = 2});
}

void Ui::label(const std::string& s, double x, double y) { text(s, x, y, {.size = 13, .color = muted, .spacing = 1}); }

// ───────────────────────── 按鈕 ─────────────────────────

bool Ui::button(const std::string& label, const Rect& r, ButtonStyle style, bool enabled) {
  const bool over = enabled && hovered(r), down = over && input_->held(MouseButton::Left);
  const double k = ease("b" + label + std::to_string(static_cast<int>(r.x * 7 + r.y * 131)), over);
  Color top, bottom, edge, words = paper;
  switch (style) {
    case ButtonStyle::Primary:
      top = mix(Color(0xc8412b), Color(0xe0573c), k);
      bottom = mix(Color(0x9f2d1c), Color(0xbb3b26), k);
      edge = Color(0xffb59a, .55 + k * .4);
      break;
    case ButtonStyle::Danger:
      top = mix(Color(0x4a2422, .9), Color(0xb63a28), k);
      bottom = mix(Color(0x371a19, .9), Color(0x8d2719), k);
      edge = Color(0xff9d83, .3 + k * .5);
      break;
    default:
      top = mix(Color(0x24484a, style == ButtonStyle::Quiet ? .35 : .85), Color(0x2f8c70, .95), k);
      bottom = mix(Color(0x173437, style == ButtonStyle::Quiet ? .35 : .85), Color(0x1f6a57, .95), k);
      edge = paper.withAlpha(.18 + k * .5);
  }
  const Rect at = down ? r.shifted(0, 1.5) : r;
  draw_.pushAlpha(enabled ? 1 : .4);
  if (k > .02) draw_.glow(at, (style == ButtonStyle::Normal || style == ButtonStyle::Quiet ? jade : red).withAlpha(.28 * k), 9);
  draw_.gradient(at, top, bottom, 5);
  draw_.border(at, edge, 1.5, 5);
  text(label, at.cx(), at.cy(), {.size = std::min(18., at.h * .42), .color = words, .weight = FontWeight::Medium, .align = Align::Center, .spacing = 1.5});
  draw_.popAlpha();
  if (enabled && clicked(r)) {
    click();
    return true;
  }
  return false;
}

double Ui::keyCapWidth(const std::string& keys) const { return std::max(40.0, draw_.textWidth(keys, {.size = 14, .weight = FontWeight::Medium}) + 22); }

double Ui::keyCap(const std::string& keys, double x, double cy) {
  const TextStyle style{.size = 14, .weight = FontWeight::Medium, .align = Align::Center};
  const Rect cap{x, cy - 13.5, keyCapWidth(keys), 27};
  draw_.fill(cap, Color(0x2a5255, .9), 4);
  draw_.border(cap, theme::paper.withAlpha(.3), 1, 4);
  text(keys, cap.cx(), cap.cy(), style);
  return cap.w;
}

bool Ui::symbolButton(Symbol s, const Rect& r, const std::string& tipText, bool enabled) {
  const bool over = enabled && hovered(r);
  const double k = ease("s" + tipText + std::to_string(static_cast<int>(r.x)), over);
  draw_.pushAlpha(enabled ? 1 : .4);
  draw_.fill(r, mix(Color(0x24484a, .85), Color(0x2f8c70, .95), k), 4);
  draw_.border(r, paper.withAlpha(.18 + k * .5), 1.5, 4);
  draw_.symbol(s, r.inset(r.w * .16));
  draw_.popAlpha();
  if (over) tip(tipText);
  if (enabled && clicked(r)) {
    click();
    return true;
  }
  return false;
}

bool Ui::tab(const std::string& label, const Rect& r, bool selected) {
  const double k = ease("t" + label + std::to_string(static_cast<int>(r.y)), selected || hovered(r));
  draw_.fill(r, selected ? red.withAlpha(.9) : Color(0x24484a, .4 + k * .5), 4);
  if (!selected) draw_.border(r, paper.withAlpha(.1 + k * .25), 1, 4);
  text(label, r.cx(), r.cy(), {.size = 14, .color = selected ? paper : mix(muted, paper, k), .weight = selected ? FontWeight::Bold : FontWeight::Medium, .align = Align::Center, .spacing = 1});
  if (!selected && clicked(r)) {
    click();
    return true;
  }
  return false;
}

// ───────────────────────── 設定用的控制項 ─────────────────────────

bool Ui::toggle(const std::string& label, const Rect& r, bool& value) {
  const bool over = hovered(r);
  const double k = ease("g" + label, value), h = ease("gh" + label, over);
  text(label, r.x, r.cy(), {.size = 16});
  const Rect track{r.right() - 58, r.cy() - 13, 58, 26};
  draw_.fill(track, mix(Color(0, 0, 0, .45), jade.withAlpha(.9), k), 5);
  draw_.border(track, paper.withAlpha(.2 + h * .4), 1.5, 5);
  draw_.fill({track.x + 4 + k * 30, track.y + 4, 20, 18}, paper, 3);
  if (!clicked(r)) return false;
  value = !value;
  click();
  return true;
}

bool Ui::slider(const std::string& label, const Rect& r, double& value, double low, double high, double step, const std::function<std::string(double)>& format) {
  const std::string id = "l" + label;
  const Rect track{r.right() - 300, r.cy() - 4, 212, 8}, grab = track.inset(-10, -12);
  if (clicked(grab)) dragging_ = id;
  const bool active = dragging_ == id;
  const double k = ease(id, active || hovered(grab)), before = value;
  if (active) {
    const double t = saturate((mouse_.x - track.x) / track.w);
    value = std::clamp(low + std::round((high - low) * t / step) * step, low, high);
  }
  const double t = saturate((value - low) / (high - low));
  text(label, r.x, r.cy(), {.size = 16});
  draw_.fill(track, Color(0, 0, 0, .45), 2);
  draw_.fill({track.x, track.y, track.w * t, track.h}, jade, 2);
  draw_.border(track, paper.withAlpha(.16), 1, 2);
  const Rect knob = Rect::centered(track.x + track.w * t, track.cy(), 14 + k * 3, 24 + k * 3);
  draw_.fill(knob, mix(paper, Color(1, 1, 1), k), 3);
  draw_.border(knob, deep.withAlpha(.6), 1, 3);
  text(format(value), r.right(), r.cy(), {.size = 15, .color = gold, .weight = FontWeight::Medium, .align = Align::Right});
  return value != before;
}

bool Ui::choice(const std::string& label, const Rect& r, int& index, const std::vector<std::string>& options) {
  text(label, r.x, r.cy(), {.size = 16});
  const double total = 300, w = total / static_cast<double>(options.size());
  bool changed = false;
  for (std::size_t i = 0; i < options.size(); i++) {
    const Rect cell{r.right() - total + w * static_cast<double>(i) + 2, r.cy() - 15, w - 4, 30};
    const bool on = index == static_cast<int>(i);
    const double k = ease("c" + label + options[i], hovered(cell));
    draw_.fill(cell, on ? jade.withAlpha(.9) : Color(0, 0, 0, .35 + k * .1), 4);
    draw_.border(cell, paper.withAlpha(on ? .5 : .14 + k * .4), 1, 4);
    text(options[i], cell.cx(), cell.cy(), {.size = 14, .color = on ? deep : paper, .weight = on ? FontWeight::Bold : FontWeight::Regular, .align = Align::Center});
    if (!on && clicked(cell)) {
      index = static_cast<int>(i);
      changed = true;
      click();
    }
  }
  return changed;
}

void Ui::bar(const Rect& r, double portion, const Color& color, const Color& back) {
  draw_.fill(r, back, 2);
  if (portion > 0) draw_.gradient({r.x, r.y, r.w * saturate(portion), r.h}, mix(color, Color(1, 1, 1), .18), color, 2);
  draw_.border(r, Color(0, 0, 0, .45), 1, 2);
}

// ───────────────────────── 文字輸入 ─────────────────────────

bool Ui::textField(const std::string& id, const Rect& r, std::string& value, const std::string& placeholder, int maxChars) {
  if (active_ && input_->pressed(MouseButton::Left)) {
    if (hovered(r)) {
      if (focused_ != id) click();
      focused_ = id;
      caretAt_ = value.size();
      blink_ = 0;
    } else if (focused_ == id) {
      focused_.clear();
    }
  }
  if (focused_ == id) focusDrawn_ = true;
  const bool focus = focused_ == id && active_;
  caretAt_ = focus ? std::min(caretAt_, value.size()) : caretAt_;
  bool entered = false;
  if (focus) {
    const Input& in = *input_;
    const std::size_t before = caretAt_;
    std::string typed = in.text();
    if (in.held(Key::Command)) typed = in.pressed(Key::V) ? window_->clipboard() : "";
    for (const char c : typed)
      if (static_cast<u8>(c) >= 0x20) {
        if (countChars(value) >= maxChars && (static_cast<u8>(c) & 0xC0) != 0x80) break;
        value.insert(value.begin() + static_cast<std::ptrdiff_t>(caretAt_++), c);
      }
    if (in.composition().empty()) {
      if (in.pressedOrRepeated(Key::Backspace) && caretAt_ > 0) {
        const std::size_t from = in.held(Key::Command) ? 0 : previousChar(value, caretAt_);
        value.erase(from, caretAt_ - from);
        caretAt_ = from;
      }
      if (in.pressedOrRepeated(Key::Delete)) value.erase(caretAt_, nextChar(value, caretAt_) - caretAt_);
      if (in.pressedOrRepeated(Key::Left)) caretAt_ = previousChar(value, caretAt_);
      if (in.pressedOrRepeated(Key::Right)) caretAt_ = nextChar(value, caretAt_);
      if (in.pressed(Key::Home) || in.pressed(Key::Up)) caretAt_ = 0;
      if (in.pressed(Key::End) || in.pressed(Key::Down)) caretAt_ = value.size();
      entered = in.pressed(Key::Enter);
    }
    if (before != caretAt_ || !typed.empty()) blink_ = 0;
  }
  const double k = ease("f" + id, focus || hovered(r));
  draw_.fill(r, Color(0, 0, 0, .42), 5);
  draw_.border(r, focus ? jade : paper.withAlpha(.18 + k * .25), 1.5, 5);
  const TextStyle style{.size = 17};
  const std::string composing = focus ? input_->composition() : "";
  const double left = r.x + 14;
  if (value.empty() && composing.empty()) text(placeholder, left, r.cy(), {.size = 17, .color = muted.withAlpha(.55)});
  const std::string head = value.substr(0, focus ? caretAt_ : value.size()), tail = focus ? value.substr(caretAt_) : "";
  const double headWidth = draw_.textWidth(head, style), composeWidth = draw_.textWidth(composing, style);
  text(head, left, r.cy(), style);
  if (!composing.empty()) {
    text(composing, left + headWidth, r.cy(), {.size = 17, .color = gold});
    draw_.line(left + headWidth, r.cy() + 13, left + headWidth + composeWidth, r.cy() + 13, gold, 1);
  }
  text(tail, left + headWidth + composeWidth, r.cy(), style);
  if (focus) {
    const double x = left + headWidth + composeWidth + 1;
    if (std::fmod(blink_, 1.06) < .55) draw_.fill({x, r.cy() - 11, 2, 22}, jade);
    caret_ = Vec2{x, r.bottom()};
  }
  return entered;
}

// ───────────────────────── 捲動區 ─────────────────────────

Rect Ui::beginScroll(const std::string& id, const Rect& area, double contentHeight) {
  const double limit = std::max(0.0, contentHeight - area.h);
  double &target = scrollTarget_[id], &at = scroll_[id];
  if (hovered(area)) target -= wheel_;
  target = std::clamp(target, 0.0, limit);
  if (limit > 0) {  // 捲軸
    const Rect track{area.right() - 6, area.y, 6, area.h};
    const double length = std::max(28.0, area.h * area.h / contentHeight);
    if (clicked(track.inset(-6, 0))) dragging_ = "scroll" + id;
    if (dragging_ == "scroll" + id) target = std::clamp((mouse_.y - area.y - length / 2) / std::max(1.0, area.h - length) * limit, 0.0, limit);
    draw_.fill(track, Color(0, 0, 0, .3), 2);
    draw_.fill({track.x, area.y + (area.h - length) * (at / limit), 6, length}, paper.withAlpha(.45), 2);
  }
  at += (target - at) * approach(20, dt_);
  if (std::abs(target - at) < .3) at = target;
  draw_.pushClip(area);
  clips_.push_back(area);
  clip_ = area;
  return {area.x, area.y - at, area.w - (limit > 0 ? 14 : 0), contentHeight};
}

void Ui::endScroll() {
  draw_.popClip();
  clips_.pop_back();
  clip_ = clips_.back();
}

// ───────────────────────── 物品 ─────────────────────────

void Ui::stack(const Rect& r, const ItemStack& s, bool dimmed) {
  if (!s) return;
  draw_.item(*s.item, r.inset(r.w * .06), dimmed ? .45 : 1, dimmed ? .7 : 0);
  if (s.count > 1) text(std::to_string(s.count), r.right() - 4, r.bottom() - r.h * .17, {.size = std::max(12., r.h * .29), .weight = FontWeight::Bold, .align = Align::Right, .shadow = .95});
  if (const int most = s.item->durability(); most > 0 && s.wear > 0) {
    const double left = saturate(1 - static_cast<double>(s.wear) / most);
    bar({r.x + 5, r.bottom() - 7, r.w - 10, 4}, left, left > .5 ? mix(gold, jade, left * 2 - 1) : mix(red, gold, left * 2));
  }
}

bool Ui::slot(const Rect& r, const ItemStack& s, const SlotLook& look) {
  const bool over = hovered(r);
  draw_.fill(r, over ? Color(0x3a6a63, .75) : look.ready ? Color(0x1f5a4c, .7) : Color(0x061416, .62), 4);
  draw_.border(r, look.wrong ? Color(0xf0654a) : look.selected ? gold : look.ready ? jade.withAlpha(over ? 1 : .6) : paper.withAlpha(over ? .55 : .13), look.wrong || look.selected ? 2.5 : 1.2, 4);
  if (s) stack(r, s, look.dimmed);
  else if (look.ghost) draw_.item(*look.ghost, r.inset(r.w * .1), .42, .5);
  else if (look.placeholder) draw_.symbol(*look.placeholder, r.inset(r.w * .24), .25, .8);
  return over;
}

void Ui::tip(const std::string& title, const std::string& detail) {
  tip_ = {{title, paper, 15, FontWeight::Medium}};
  if (!detail.empty()) tip_.push_back({detail, muted, 13.5});
}

void Ui::itemTip(const Item& item, const ItemStack* s) {
  constexpr const char* kCategories[] = {"自然", "建材", "設施", "機關", "工具", "食物", "材料"};
  tip_ = {{item.name(), paper, 17, FontWeight::Bold}, {kCategories[static_cast<int>(item.category())], jade, 12.5}};
  if (!item.description().empty()) tip_.push_back({explain(item.description()), muted, 14});
  auto number = [](double v) {
    std::string t = std::to_string(std::round(v * 10) / 10);
    t.erase(t.find('.') + 2);
    return t.ends_with(".0") ? t.substr(0, t.size() - 2) : t;
  };
  if (const ToolInfo* t = item.tool()) {
    tip_.push_back({"攻擊 " + number(item.attackDamage()) + "　挖掘速度 " + number(t->speed), paper, 13.5});
  }
  if (const Nutrition* n = item.nutrition()) {
    std::string line = "飽足 +" + number(n->satiety);
    if (n->healing > 0) line += "　生命 +" + number(n->healing);
    if (n->swiftSeconds > 0) line += "　腳步輕快 " + secondsText(n->swiftSeconds);
    tip_.push_back({line, gold, 13.5});
  }
  if (item.fuelSeconds() > 0) tip_.push_back({"可當燃料 " + secondsText(item.fuelSeconds()), Color(0xf0a060), 13.5});
  if (s && item.durability() > 0) tip_.push_back({"耐久 " + std::to_string(item.durability() - s->wear) + " / " + std::to_string(item.durability()), paper, 13.5});
}

const Item& Ui::sample(const Ingredient& ingredient) const {
  const auto& options = ingredient.options();
  return *options[static_cast<std::size_t>(time_ * .8) % options.size()];
}

void Ui::recipeTip(const Recipe& recipe, const std::function<int(const Ingredient&)>& have, const std::string& note) {
  itemTip(*recipe.output().item);
  tip_.push_back({recipe.shapeless() ? "擺法（位置不拘）" : "擺法", muted, 12.5});
  tip_.push_back({.layout = &recipe});
  for (const Recipe::Need& need : recipe.needs()) {
    const int n = have(need.ingredient);
    tip_.push_back({need.ingredient.name() + "　" + std::to_string(std::min(n, 999)) + " / " + std::to_string(need.count), n >= need.count ? jade : Color(0xf08a70), 14, FontWeight::Medium, &sample(need.ingredient)});
  }
  if (!note.empty()) tip_.push_back({note, gold, 13.5});
}

void Ui::drawLayout(const Recipe& recipe, double x, double y) {
  for (int row = 0; row < recipe.height(); row++)
    for (int column = 0; column < recipe.width(); column++) {
      const Rect cell{x + column * (kTipCell + kTipGap), y + row * (kTipCell + kTipGap), kTipCell, kTipCell};
      draw_.fill(cell, Color(0x1d3f42, .8), 3);
      draw_.border(cell, paper.withAlpha(.14), 1, 3);
      if (const Ingredient* i = recipe.at(column, row)) draw_.item(sample(*i), cell.inset(2));
    }
}

void Ui::drawTip() {
  if (tip_.empty() || cursor_) return;
  constexpr double kMaxWidth = 280, kPad = 13;
  double w = 60, h = kPad * 2 - 4;
  for (const TipLine& l : tip_) {
    if (l.layout) {
      w = std::max(w, l.layout->width() * (kTipCell + kTipGap));
      h += l.layout->height() * (kTipCell + kTipGap) + 9;
      continue;
    }
    const TextStyle style{.size = l.size, .weight = l.weight};
    w = std::max(w, std::min(kMaxWidth, draw_.textWidth(l.text, style) + (l.icon ? 32 : 0)));
    h += l.icon ? 28 : draw_.paragraph(l.text, {0, 0, kMaxWidth, 0}, style, 1.45, true);
  }
  Rect r{mouse_.x + 18, mouse_.y + 14, w + kPad * 2, h};
  if (r.right() > draw_.width() - 8) r.x = mouse_.x - r.w - 12;
  r.y = std::clamp(r.y, 8.0, std::max(8.0, draw_.height() - r.h - 8));
  draw_.glow(r.shifted(0, 3), Color(0, 0, 0, .55), 12);
  draw_.fill(r, Color(0x081a1c, .97), 5);
  draw_.border(r, paper.withAlpha(.32), 1.2, 5);
  double y = r.y + kPad - 2;
  for (const TipLine& l : tip_) {
    const TextStyle style{.size = l.size, .color = l.color, .weight = l.weight};
    if (l.layout) {
      drawLayout(*l.layout, r.x + kPad, y + 3);
      y += l.layout->height() * (kTipCell + kTipGap) + 9;
    } else if (l.icon) {
      draw_.item(*l.icon, {r.x + kPad - 2, y + 1, 26, 26});
      text(l.text, r.x + kPad + 31, y + 14, style);
      y += 28;
    } else {
      y += draw_.paragraph(l.text, {r.x + kPad, y, kMaxWidth, 0}, style, 1.45);
    }
  }
}

}  // namespace fy
