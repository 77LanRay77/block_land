#include "game/Settings.h"

#include <sstream>
#include <type_traits>

#include "platform/Files.h"

namespace fy {

// 按鍵設定的每一行都以此開頭，例如 key.jump=space none
constexpr std::string_view kKeyPrefix = "key.";

// 讀取與寫入共用同一份欄位清單，不會漏掉其中一邊
template <class F> void Settings::eachField(auto& s, F&& f) {
  f("view_distance", s.viewDistance, 4, 24);
  f("fov", s.fov, 55, 100);
  f("shadows", s.shadows, 0, 2);
  f("antialias", s.antialias, 0, 1);
  f("bloom", s.bloom, 0, 1);
  f("resolution", s.resolution, .5, 1);
  f("brightness", s.brightness, 0, 1);
  f("particles", s.particles, 0, 2);
  f("bobbing", s.bobbing, 0, 1);
  f("ui_scale", s.uiScale, .7, 1.4);
  f("show_fps", s.showFps, 0, 1);
  f("fullscreen", s.fullscreen, 0, 1);
  f("sensitivity", s.sensitivity, .1, 3);
  f("invert_y", s.invertY, 0, 1);
  f("invert_wheel", s.invertWheel, 0, 1);
  f("volume_master", s.volumes.master, 0, 1);
  f("volume_effects", s.volumes.effects, 0, 1);
  f("volume_music", s.volumes.music, 0, 1);
  f("volume_ambience", s.volumes.ambience, 0, 1);
}

void Settings::load(const std::filesystem::path& file) {
  const auto bytes = readFile(file);
  if (!bytes) return;
  std::istringstream in(std::string(bytes->begin(), bytes->end()));
  KeyBindings::Saved bindings;
  for (std::string line; std::getline(in, line);) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = line.substr(0, eq), text = line.substr(eq + 1);
    if (key.starts_with(kKeyPrefix)) {
      bindings.emplace_back(key.substr(kKeyPrefix.size()), text);
      continue;
    }
    double value = 0;
    if (!(std::istringstream(text) >> value)) continue;  // 看不懂的內容就用預設值
    eachField(*this, [&](const char* name, auto& field, double low, double high) {
      if (key == name) field = static_cast<std::remove_reference_t<decltype(field)>>(std::clamp(value, low, high));
    });
  }
  keys.load(bindings);
}

void Settings::save(const std::filesystem::path& file) const {
  std::ostringstream out;
  eachField(*this, [&](const char* name, const auto& field, double, double) { out << name << '=' << static_cast<double>(field) << '\n'; });
  for (const auto& [action, triggers] : keys.save()) out << kKeyPrefix << action << '=' << triggers << '\n';
  const std::string text = out.str();
  writeFile(file, {text.begin(), text.end()});
}

}  // namespace fy
