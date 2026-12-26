// 方嶼 — 遊戲本體：把視窗、渲染、聲音、關卡與介面接在一起
#pragma once

#include "game/LevelView.h"
#include "game/SaveManager.h"
#include "game/Settings.h"
#include "game/TitleScene.h"
#include "ui/Hud.h"
#include "ui/Screen.h"

namespace fy {

class Game final : public LevelObserver {
 public:
  Game(Window& window, std::filesystem::path root, AudioEngine::Output output);
  ~Game() override;

  // 推進並畫出一幀；回傳 false 代表玩家選擇離開
  bool frame(const Input& input, double dt);
  void prepareToQuit();  // 視窗要關閉前存檔

  // ── 供各個畫面使用 ──
  Settings& settings() { return settings_; }
  void applySettings();  // 設定改變後立刻生效
  void storeSettings() const { settings_.save(root_ / "settings.txt"); }
  SaveManager& saves() { return saves_; }
  AudioEngine& audio() { return audio_; }
  Level* level() { return level_.get(); }
  Hud& hud() { return hud_; }

  template <class T, class... Args> T& open(Args&&... args) {
    auto screen = std::make_unique<T>(*this, std::forward<Args>(args)...);
    T& ref = *screen;
    incoming_.push_back(std::move(screen));
    return ref;
  }
  void closeAllScreens();
  bool playing() const { return level_ && entered_ && screens_.empty(); }  // 正在操作旅人，沒有開著選單

  void createWorld(const LevelConfig& config);
  void openWorld(const std::string& id);
  void requestLeave() { leaving_ = true; }  // 這一幀結束後存檔並回到開始畫面
  void saveWorld();
  void quit() { quitting_ = true; }

  // ── 關卡通知（LevelObserver） ──
  void openWorkbench(BlockPos p) override;
  void openKiln(BlockPos p) override;
  void openChest(BlockPos p) override;
  void openDispenser(BlockPos p) override;
  void showToast(const std::string& title, const std::string& detail, const Item* icon) override { hud_.toast(title, detail, icon); }
  void showHint(const std::string& text) override { hud_.hint(settings_.keys.explain(text)); }
  void showBanner(const std::string& title, const std::string& detail) override { hud_.banner(title, detail); }
  void showItemGained(const Item& item, int count) override { hud_.gained(item, count); }
  void playerDied() override;

 private:
  void enter(std::unique_ptr<Level> level, std::string id);
  void leaveWorld();
  int loadingRadius() const { return std::min(5, settings_.viewDistance - 1); }  // 至少要載入多遠才開始玩
  PlayerInput playerInput(const Input& in);
  void handleKeys(const Input& in);
  void updateWorld(const Input& in, double dt);
  void renderWorld();
  void drawInterface(const Input& in, double dt);
  void settleScreens();     // 套用這一幀開啟與關閉的畫面
  void drawDebug();
  void savePreview();
  void takeScreenshot();

  Window& window_;
  std::filesystem::path root_;
  Settings settings_;
  SaveManager saves_;
  ThreadPool pool_;
  AudioEngine audio_;
  Renderer renderer_;
  IconAtlas icons_;
  Font font_;
  UiRenderer uiRenderer_;
  Ui ui_;
  Hud hud_;
  LevelView view_;

  // 關卡必須比渲染器先銷毀，所以宣告在後面
  std::unique_ptr<TitleScene> title_;
  std::unique_ptr<Level> level_;
  std::string worldId_;
  std::vector<std::unique_ptr<Screen>> screens_, incoming_;

  bool quitting_ = false, leaving_ = false, showHud_ = true, showDebug_ = false, screenshot_ = false;
  bool entered_ = false;     // 地形載入完成，真正開始玩了
  bool freshScreen_ = false;  // 剛打開的畫面先不反應，避免吃到打開它的那一下按鍵
  bool handGuard_ = false;    // 關掉選單後，要先放開攻擊與使用的按鍵才會重新作用
  double blur_ = 0, dim_ = 0, autosave_ = 0;
  double fadeIn_ = 0;  // 進入世界時從黑幕淡入
  double uiScale_ = 0;
  double frameMs_ = 16, fpsTime_ = 0;
  int fpsFrames_ = 0, fps_ = 0;
};

}  // namespace fy
