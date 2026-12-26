// 方嶼 — 按鍵設定：每個動作要用哪個鍵，玩家可以自己改
//
// 遊戲的其他部分只問「玩家想不想跳」，不直接問「空白鍵有沒有按下」，
// 所以改了按鍵之後，規則、選單與畫面上的說明都會一起跟著變。
#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "platform/Input.h"

namespace fy {

enum class GameAction : u8 {
  Forward, Back, StrafeLeft, StrafeRight, Jump, Sprint, Crouch,
  Attack, Use, Pick, Drop, SwapHands,
  LookUp, LookDown, LookLeft, LookRight,
  Inventory, Journal, Perspective, HideHud, Screenshot, Debug, Fullscreen,
  Slot1, Slot2, Slot3, Slot4, Slot5, Slot6, Slot7, Slot8,
  Count
};

// 把兩段文字接起來；中文和英文、箭頭相鄰時補一個空格
std::string joinText(std::string left, std::string_view right);

constexpr GameAction slotAction(int slot) { return static_cast<GameAction>(static_cast<int>(GameAction::Slot1) + slot); }

// 一顆可以按的鍵，在鍵盤上或在滑鼠上
class Trigger {
 public:
  Trigger() = default;  // 沒有設定
  Trigger(Key k) : source_(k) {}
  Trigger(MouseButton b) : source_(b) {}

  bool empty() const { return std::holds_alternative<std::monostate>(source_); }
  explicit operator bool() const { return !empty(); }
  bool operator==(const Trigger&) const = default;

  bool held(const Input& in) const;
  bool pressed(const Input& in) const;
  bool pressedOrRepeated(const Input& in) const;
  bool pointing() const { return *this == Trigger(MouseButton::Left) || *this == Trigger(MouseButton::Right); }  // 在選單裡有固定用途

  std::string name() const;       // 說明文字用：「空白鍵」「滑鼠右鍵」
  std::string shortName() const;  // 鍵帽用：「右鍵」
  std::string id() const;         // 存檔用：space、mouse_right
  static std::optional<Trigger> fromId(std::string_view id);
  static Trigger justPressed(const Input& in);  // 這一幀剛按下的鍵；沒有的話是空的

 private:
  std::variant<std::monostate, Key, MouseButton> source_;
};

class KeyBindings {
 public:
  static constexpr int kPerAction = 2;  // 主要與備用
  using Triggers = std::array<Trigger, kPerAction>;

  enum class Group : u8 { Move, Act, Look, Menu, Hotbar };
  struct Info {
    GameAction action;
    Group group;
    const char* id;    // 存檔與說明文字裡的代號，例如 {jump}
    const char* name;
    Triggers defaults;
  };
  static const std::vector<Info>& actions();  // 順序與 GameAction 相同
  static const Info& info(GameAction a) { return actions()[static_cast<std::size_t>(a)]; }

  // Esc 固定用來開選單、Command 是系統的快速鍵，都不能拿來設定
  static bool allowed(const Trigger& t) { return t && t != Trigger(Key::Escape) && t != Trigger(Key::Command) && t != Trigger(Key::None); }

  KeyBindings() { reset(); }

  const Triggers& of(GameAction a) const { return map_[static_cast<std::size_t>(a)]; }
  bool bound(GameAction a) const { return of(a)[0] || of(a)[1]; }
  bool held(const Input& in, GameAction a) const;
  bool pressed(const Input& in, GameAction a) const;
  bool pressedOrRepeated(const Input& in, GameAction a) const;
  double axis(const Input& in, GameAction plus, GameAction minus) const { return (held(in, plus) ? 1. : 0.) - (held(in, minus) ? 1. : 0.); }

  // ── 修改：同一顆鍵永遠只對應一個動作 ──
  // 換上新的鍵。這顆鍵原本屬於別的動作時，兩邊互相交換，並回傳那個動作
  std::optional<GameAction> assign(GameAction a, int which, const Trigger& t);
  void clear(GameAction a, int which) { at(a)[static_cast<std::size_t>(which)] = {}; }
  void reset();              // 全部恢復預設
  void reset(GameAction a);  // 只恢復一個動作
  bool isDefault() const;
  bool isDefault(GameAction a) const { return of(a) == info(a).defaults; }

  // ── 說明文字 ──
  std::string label(GameAction a) const;       // 主要的鍵；沒有設定時為「未設定」
  std::string shortLabel(GameAction a) const;
  std::string movement() const;                // 四個方向合在一起，例如「W A S D」
  std::string hotbar() const;                  // 例如「1 – 8」
  // 把文字裡的 {jump} 換成目前的按鍵，並在中英文之間補上空格
  std::string explain(const std::string& text) const;

  // ── 存檔 ──
  using Saved = std::vector<std::pair<std::string, std::string>>;  // 動作代號、按鍵代號
  Saved save() const;
  void load(const Saved& saved);  // 沒有提到或看不懂的動作維持預設

 private:
  Triggers& at(GameAction a) { return map_[static_cast<std::size_t>(a)]; }

  std::array<Triggers, static_cast<std::size_t>(GameAction::Count)> map_;
};

}  // namespace fy
