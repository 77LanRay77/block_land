#include "game/QuestLog.h"

#include "core/Bytes.h"

namespace fy {

using Type = GameEvent::Type;
using Tally = QuestLog::Tally;

void QuestLog::Tally::add(const GameEvent& e) {
  if (e.count <= 0) return;
  counts_[keyOf(e.type, {})] += e.count;
  if (!e.subject.empty()) counts_[keyOf(e.type, e.subject)] += e.count;
}

int QuestLog::Tally::of(Type type, const std::string& subject) const {
  const auto it = counts_.find(keyOf(type, subject));
  return it == counts_.end() ? 0 : it->second;
}

const std::vector<QuestLog::Step>& QuestLog::steps() {
  auto crafted = [](std::string key) { return [key = std::move(key)](const Tally& t) { return t.of(Type::Crafted, key); }; };
  static const std::vector<Step> list = {
      {"上岸", "蒐集 4 段原木", "對準樹幹，按住{attack}", 4, [](const Tally& t) { return t.of(Type::Gathered, "cypress_log") + t.of(Type::Gathered, "camphor_log") + t.of(Type::Gathered, "cherry_log") + t.of(Type::Gathered, "palm_log"); }},
      {"第一張工作桌", "製作木工台", "按{inventory}打開背包。把原木放進格子做成木板，再用木板擺滿 2×2", 1, crafted("workbench")},
      {"趁手的工具", "製作木鎬", "放下木工台，對它按{use}。點一下配方就會鋪好材料", 1, crafted("wood_pick")},
      {"往石頭裡去", "製作石鎬", "用木鎬挖 3 塊石材，再回木工台", 1, crafted("stone_pick")},
      {"黑夜將近", "製作竹火把", "霧魅怕光。木枝上面放煤炭、木炭或草纖維，就是火把", 1, crafted("torch")},
      {"一夜好眠", "製作草蓆", "割草可以得到草纖維，在木工台擺滿 9 格；睡著就能跳過黑夜", 1, crafted("mat")},
      {"熄滅的燈塔", "找到一座燈塔", "跟著羅盤上的燈塔記號走", 1, [](const Tally& t) { return t.of(Type::LighthouseFound); }},
      {"窯火", "製作陶窯", "在木工台把 8 塊石材圍成一圈", 1, crafted("kiln")},
      {"銅色的光", "製作銅鎬", "用石鎬挖銅礦，放進陶窯煉成銅錠", 1, crafted("copper_pick")},
      {"地底的晨光", "取得 5 顆曦晶", "帶著銅鎬或更好的鎬子，往洞穴深處找", 5, [](const Tally& t) { return t.of(Type::Gathered, "dawn"); }},
      {"重新點亮", "點亮燈塔", "爬上塔頂，把曦晶放進燈芯", 1, [](const Tally& t) { return t.of(Type::LighthouseLit); }},
      {"守燈人", "點亮 3 座燈塔", "每座燈塔周圍都是霧魅不敢靠近的地方", 3, [](const Tally& t) { return t.of(Type::LighthouseLit); }},
  };
  return list;
}

const std::vector<QuestLog::Badge>& QuestLog::badges() {
  auto any = [](Type type) { return [type](const Tally& t) { return t.of(type); }; };
  auto one = [](Type type, std::string subject) { return [type, subject = std::move(subject)](const Tally& t) { return t.of(type, subject); }; };
  static const std::vector<Badge> list = {
      {"許願的人", "放飛一盞天燈", "sky_lantern", 1, any(Type::LanternFlown)},
      {"煙火師", "發射 10 發煙火", "firework", 10, any(Type::Firework)},
      {"除舊布新", "點燃爆竹筒", "cracker", 1, any(Type::Ignited)},
      {"山林之友", "餵食野生動物", "yam", 1, any(Type::Fed)},
      {"新生命", "看著動物寶寶誕生", "rice", 1, any(Type::Born)},
      {"釣客", "釣起 5 樣東西", "rod", 5, any(Type::Fished)},
      {"茶農", "採收茶菁 8 次", "tealeaf", 8, any(Type::TeaPicked)},
      {"歸園田居", "種下 12 株作物", "wood_hoe", 12, any(Type::Planted)},
      {"山產店常客", "吃一碗山產鍋", "stew", 1, one(Type::Ate, "stew")},
      {"夏日滋味", "吃一碗愛玉凍", "aiyu_jelly", 1, one(Type::Ate, "aiyu_jelly")},
      {"泡湯", "在溫泉裡泡一會兒", "tube_water", 1, any(Type::Soaked)},
      {"擺渡人", "乘上竹筏", "raft", 1, any(Type::Rode)},
      {"登高望遠", "爬到海拔 118 以上", "ladder", 1, any(Type::Climbed)},
      {"尋寶", "打開 3 個遺跡裡的木箱", "chest", 3, any(Type::ChestOpened)},
      {"驅霧者", "打散 8 隻霧魅", "mist", 8, one(Type::Defeated, "wraith")},
      {"硬碰硬", "打倒 3 隻岩蟹", "crab", 3, one(Type::Defeated, "crab")},
      {"玉匠", "做出玉製工具", "jade_pick", 1, [](const Tally& t) { return t.of(Type::Crafted, "jade_pick") + t.of(Type::Crafted, "jade_axe") + t.of(Type::Crafted, "jade_blade") + t.of(Type::Crafted, "jade_shovel") + t.of(Type::Crafted, "jade_hoe"); }},
      {"安居", "放下 300 塊建材", "red_bricks", 300, any(Type::Placed)},
      {"接通", "用訊號讓機關動起來", "lever", 1, any(Type::Powered)},
      {"機關師", "啟動過 6 種不同的機關", "piston", 6, [](const Tally& t) {
         int kinds = 0;
         for (const char* machine : {"signal_lamp", "door", "iron_door", "piston", "sticky_piston", "dispenser", "note", "cracker"}) kinds += t.of(Type::Powered, machine) > 0;
         return kinds;
       }},
  };
  return list;
}

QuestLog::Progress QuestLog::record(const GameEvent& e) {
  std::vector<bool> before;
  for (const Badge& b : badges()) before.push_back(has(b));
  tally_.add(e);
  Progress p;
  for (std::size_t i = 0; i < badges().size(); i++)
    if (!before[i] && has(badges()[i])) p.earned.push_back(&badges()[i]);
  while (const Step* s = current()) {  // 之前就達成的步驟會直接跳過
    if (s->progress(tally_) < s->goal) break;
    p.finished.push_back(s);
    step_++;
  }
  return p;
}

void QuestLog::Tally::save(ByteWriter& out) const {
  out.put(static_cast<u32>(counts_.size()));
  for (const auto& [key, n] : counts_) {
    out.put(key);
    out.put(static_cast<i32>(n));
  }
}

void QuestLog::Tally::load(ByteReader& in) {
  counts_.clear();
  for (u32 n = in.count(8); n > 0; n--) {
    const std::string key = in.text();
    counts_[key] = std::max(0, in.get<i32>());
  }
}

void QuestLog::save(ByteWriter& out) const {
  out.put(static_cast<i32>(step_));
  tally_.save(out);
}

void QuestLog::load(ByteReader& in) {
  step_ = std::clamp(in.get<i32>(), 0, static_cast<int>(steps().size()));
  tally_.load(in);
}

}  // namespace fy
