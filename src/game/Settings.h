// 方嶼 — 玩家的偏好設定，存成一行一項的純文字
#pragma once

#include <filesystem>

#include "audio/AudioEngine.h"
#include "game/KeyBindings.h"

namespace fy {

struct Settings {
  // 畫面
  int viewDistance = 14;      // 區塊
  double fov = 72;
  int shadows = 1;            // 0 關閉、1 標準、2 精細
  bool antialias = true, bloom = true;
  double resolution = 1;      // 解析度倍率
  double brightness = .5;
  int particles = 2;          // 0 少量、1 適中、2 豐富
  double bobbing = 1;
  double uiScale = 1;
  bool showFps = false, fullscreen = false;
  // 操作
  double sensitivity = 1;
  bool invertY = false, invertWheel = false;
  KeyBindings keys;
  // 聲音
  AudioVolumes volumes;

  void load(const std::filesystem::path& file);
  void save(const std::filesystem::path& file) const;

 private:
  template <class F> static void eachField(auto& self, F&& f);
};

}  // namespace fy
