// 方嶼 — 旅人手記：主線任務與旅人印記
#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/Math.h"

namespace fy {

class ByteReader;
class ByteWriter;

// 關卡裡發生的事；任務系統只看這些事件，不需要認識其他類別
struct GameEvent {
  enum class Type : u8 { Gathered, Crafted, Placed, Defeated, Fed, Born, Fished, Ate, Planted, Tilled, TeaPicked, Slept, Soaked, Rode, Climbed, ChestOpened, Ignited, Firework, LanternFlown, LighthouseFound, LighthouseLit, Powered, Count };
  Type type;
  std::string subject = {};
  int count = 1;
};

class QuestLog {
 public:
  // 每種事件累計了多少次；subject 為空時取總數
  class Tally {
   public:
    void add(const GameEvent& e);
    int of(GameEvent::Type type, const std::string& subject = {}) const;
    void save(ByteWriter& out) const;
    void load(ByteReader& in);

   private:
    static std::string keyOf(GameEvent::Type type, const std::string& subject) { return std::to_string(static_cast<int>(type)) + ":" + subject; }
    std::unordered_map<std::string, int> counts_;
  };

  struct Step {
    std::string title, detail, hint;  // hint 裡的 {use} 之類代號，由介面換成玩家設定的按鍵
    int goal;
    std::function<int(const Tally&)> progress;
  };
  struct Badge {
    std::string title, detail, icon;  // icon 為物品名稱
    int goal;
    std::function<int(const Tally&)> progress;
  };

  static const std::vector<Step>& steps();
  static const std::vector<Badge>& badges();

  struct Progress {  // 這次事件帶來的進展
    std::vector<const Step*> finished;
    std::vector<const Badge*> earned;
  };
  Progress record(const GameEvent& e);

  const Step* current() const { return step_ < static_cast<int>(steps().size()) ? &steps()[static_cast<std::size_t>(step_)] : nullptr; }
  int currentProgress() const { return current() ? std::min(current()->goal, current()->progress(tally_)) : 0; }
  int stepIndex() const { return step_; }
  bool has(const Badge& b) const { return b.progress(tally_) >= b.goal; }
  int progressOf(const Badge& b) const { return std::min(b.goal, b.progress(tally_)); }

  void save(ByteWriter& out) const;
  void load(ByteReader& in);

 private:
  Tally tally_;
  int step_ = 0;
};

}  // namespace fy
