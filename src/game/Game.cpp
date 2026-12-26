#include "game/Game.h"

#include <ctime>

#include "render/Canvas.h"
#include "ui/screens/ContainerScreens.h"
#include "ui/screens/CraftingScreens.h"
#include "ui/screens/MenuScreens.h"
#include "ui/screens/WorldScreens.h"

namespace fy {

namespace {

constexpr double kStep = 1 / 40.0;  // 模擬的最大步長，低更新率時會切成好幾步

struct Pixels {
  Size size;
  std::vector<u8> rgba;  // 由上而下
};

Pixels readScreen(const Window& window) {
  Pixels p{window.pixels(), {}};
  const std::size_t row = static_cast<std::size_t>(p.size.width) * 4;
  std::vector<u8> raw(row * static_cast<std::size_t>(p.size.height));
  glBindFramebuffer(GL_FRAMEBUFFER, window.framebuffer());
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, p.size.width, p.size.height, GL_RGBA, GL_UNSIGNED_BYTE, raw.data());
  p.rgba.resize(raw.size());
  for (int y = 0; y < p.size.height; y++) std::copy_n(raw.begin() + static_cast<std::ptrdiff_t>(row * static_cast<std::size_t>(p.size.height - 1 - y)), row, p.rgba.begin() + static_cast<std::ptrdiff_t>(row * static_cast<std::size_t>(y)));
  for (std::size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
  return p;
}

}  // namespace

Game::Game(Window& window, std::filesystem::path root, AudioEngine::Output output)
    : window_(window), root_(std::move(root)), saves_(root_ / "worlds"), audio_(pool_, output), renderer_(pool_), icons_(renderer_), uiRenderer_(font_, icons_), ui_(uiRenderer_, audio_, settings_.keys), view_(renderer_) {
  settings_.load(root_ / "settings.txt");
  applySettings();
  if (settings_.fullscreen) window_.setFullscreen(true);
  title_ = std::make_unique<TitleScene>(pool_, &renderer_.terrain(), audio_);
  audio_.setMusic(MusicMood::Title);
  open<TitleScreen>();
}

Game::~Game() {
  incoming_.clear();
  screens_.clear();
}

void Game::applySettings() {
  RenderSettings& r = renderer_.settings;
  r.shadows = settings_.shadows > 0;
  r.shadowSize = settings_.shadows > 1 ? 4096 : 2048;
  r.samples = settings_.antialias ? 4 : 1;
  r.bloom = settings_.bloom;
  r.resolution = settings_.resolution;
  r.brightness = settings_.brightness;
  audio_.setVolumes(settings_.volumes);
  if (level_) level_->particles().density = settings_.particles == 0 ? .3 : settings_.particles == 1 ? .65 : 1;
}

// ───────────────────────── 每幀流程 ─────────────────────────

bool Game::frame(const Input& input, double dt) {
  frameMs_ += (dt * 1000 - frameMs_) * .05;
  fpsTime_ += dt;
  fpsFrames_++;
  if (fpsTime_ >= .5) {
    fps_ = static_cast<int>(std::round(fpsFrames_ / fpsTime_));
    fpsTime_ = fpsFrames_ = 0;
  }
  dt = std::min(dt, .1);

  handleKeys(input);
  freshScreen_ = !incoming_.empty();
  settleScreens();
  updateWorld(input, dt);
  renderWorld();
  drawInterface(input, dt);
  settleScreens();
  if (leaving_) leaveWorld();

  window_.captureMouse(playing() && window_.focused());
  const auto& caret = ui_.caret();
  const double k = ui_.draw().scale() / window_.pixelRatio();
  window_.setTextInput(caret.has_value(), caret ? caret->x * k : 0, caret ? caret->y * k : 0);
  return !quitting_;
}

void Game::handleKeys(const Input& in) {
  const KeyBindings& keys = settings_.keys;
  auto pressed = [&](GameAction a) { return keys.pressed(in, a); };
  // 正在打字或選按鍵時，按下的鍵是要輸入的內容
  const bool busy = ui_.typing() || (!screens_.empty() && screens_.back()->grabsKeys());
  if ((!busy && pressed(GameAction::Fullscreen)) || (in.held(Key::Command) && in.pressed(Key::Enter))) {
    settings_.fullscreen = !window_.isFullscreen();
    window_.setFullscreen(settings_.fullscreen);
    storeSettings();
  }
  if (!busy && pressed(GameAction::Screenshot)) screenshot_ = true;
  if (!screens_.empty()) {
    if (in.pressed(Key::Escape)) screens_.back()->onEscape();
    return;
  }
  if (!playing()) return;
  if (in.pressed(Key::Escape) || !window_.focused()) {
    open<PauseScreen>();
    saveWorld();
  } else if (pressed(GameAction::Inventory)) {
    open<InventoryScreen>();
  } else if (pressed(GameAction::Journal)) {
    open<JournalScreen>();
  }
  if (pressed(GameAction::Perspective)) view_.player().nextPerspective();
  if (pressed(GameAction::HideHud)) showHud_ = !showHud_;
  if (pressed(GameAction::Debug)) showDebug_ = !showDebug_;
}

PlayerInput Game::playerInput(const Input& in) {
  PlayerInput p;
  if (!screens_.empty() || !incoming_.empty()) {
    handGuard_ = true;
    return p;
  }
  using enum GameAction;
  const KeyBindings& keys = settings_.keys;
  auto held = [&](GameAction a) { return keys.held(in, a); };
  auto pressed = [&](GameAction a) { return keys.pressed(in, a); };
  if (!held(Attack) && !held(Use)) handGuard_ = false;
  p.forward = keys.axis(in, Forward, Back);
  p.strafe = keys.axis(in, StrafeRight, StrafeLeft);
  const double k = .0023 * settings_.sensitivity, up = settings_.invertY ? 1 : -1;
  p.turn = -in.mouseDelta().x * k;
  p.tilt = in.mouseDelta().y * k * up;
  p.jump = held(Jump);
  p.jumpPressed = pressed(Jump);
  p.sprint = held(Sprint);
  p.crouch = held(Crouch);
  p.attack = held(Attack) && !handGuard_;
  p.attackPressed = pressed(Attack) && !handGuard_;
  p.use = held(Use) && !handGuard_;
  p.usePressed = pressed(Use) && !handGuard_;
  p.pick = pressed(Pick);
  const bool dropping = keys.pressedOrRepeated(in, Drop);
  p.dropAll = dropping && in.held(Key::Shift);
  p.drop = dropping && !p.dropAll;
  p.swapHands = pressed(SwapHands);
  for (int i = 0; i < Player::kHotbar; i++)
    if (pressed(slotAction(i))) p.slot = i;
  p.scroll = settings_.invertWheel ? in.notches() : -in.notches();  // 往下滾一格，就往右一格
  return p;
}

void Game::updateWorld(const Input& in, double dt) {
  const Screen* top = screens_.empty() ? nullptr : screens_.back().get();
  if (title_) title_->update(dt, 5);
  if (!level_) return;
  level_->stream(fadeIn_ > 0 ? 5 : 30, settings_.viewDistance);  // 載入畫面可以全力趕工，玩的時候不能卡
  if (!level_->ready()) fadeIn_ = 0;  // 剛進入世界或正要重生
  const bool loading = !level_->ready() || (fadeIn_ <= 0 && level_->loading(loadingRadius()) < .999);
  const bool paused = loading || (top && top->pausesLevel());
  audio_.setPaused(paused);
  if (!loading) entered_ = true;
  if (paused) return;
  fadeIn_ = std::min(1.0, fadeIn_ + dt / .9);

  PlayerInput input = playerInput(in);
  // 用鍵盤也能轉動視角
  if (screens_.empty()) {
    const double look = 2.1 * dt;
    input.turn += look * settings_.keys.axis(in, GameAction::LookLeft, GameAction::LookRight);
    input.tilt += look * settings_.keys.axis(in, GameAction::LookUp, GameAction::LookDown);
  }
  const int steps = std::max(1, static_cast<int>(std::ceil(dt / kStep)));
  for (int i = 0; i < steps; i++) {
    level_->update(dt / steps, input);
    input.turn = input.tilt = 0;
    input.jumpPressed = input.attackPressed = input.usePressed = input.pick = input.drop = input.dropAll = input.swapHands = false;
    input.slot = -1;
    input.scroll = 0;
  }
  view_.update(*level_, dt);
  hud_.update(*level_, dt);
  autosave_ += dt;
  // 開著背包時，手上和合成格裡的東西還沒歸位，等關掉再存
  if (autosave_ > 60 && screens_.empty()) saveWorld();
}

void Game::renderWorld() {
  const Screen* top = screens_.empty() ? nullptr : screens_.back().get();
  const double dt = frameMs_ / 1000;
  blur_ += ((top ? top->blur() : 0) - blur_) * approach(11, dt);
  dim_ += ((top ? top->dim() : 0) - dim_) * approach(11, dt);
  LevelView::Options o;
  o.player = {settings_.fov, settings_.bobbing, showHud_};
  o.blur = blur_ < .01 ? 0 : blur_;
  if (level_) {
    o.viewDistance = settings_.viewDistance;
    o.showTarget = showHud_ && !top;
    o.fade = 1 - fadeIn_;
    view_.render(*level_, o, window_);
  } else if (title_) {
    o.viewDistance = TitleScene::kViewDistance;
    o.camera = title_->camera(settings_.fov * .8);
    o.fade = 1 - title_->visibility();
    view_.render(title_->level(), o, window_);
  }
}

void Game::drawInterface(const Input& in, double dt) {
  Screen* top = screens_.empty() ? nullptr : screens_.back().get();
  // 拖動「介面大小」滑桿時先不變，放開才套用；選單有固定的版面，放大有上限
  if (uiScale_ <= 0 || !in.held(MouseButton::Left)) uiScale_ = settings_.uiScale;
  ui_.begin(window_, in, dt, top ? std::min(uiScale_, 1.1) : uiScale_);
  ui_.setActive(!freshScreen_);
  if (screenshot_ && !top && !showHud_) takeScreenshot();
  if (dim_ > .01) ui_.draw().fill(ui_.draw().screen(), Color(0x04100f, dim_));
  if (level_ && fadeIn_ > 0 && level_->player().alive() && showHud_ && (!top || top->showsHud())) hud_.draw(ui_, *level_, view_.player().perspective() == PlayerView::Perspective::First && !top);
  if (top) top->draw(ui_);
  if (level_ && showHud_) hud_.drawToasts(ui_, top != nullptr);
  if (level_ && fadeIn_ <= 0 && !top) drawLoading(ui_, *level_, loadingRadius());
  if (settings_.showFps || showDebug_) drawDebug();
  ui_.end();
  if (screenshot_) takeScreenshot();
}

void Game::settleScreens() {
  // 關閉中的畫面可能又開了新畫面，所以先移除再加入
  for (std::size_t i = 0; i < screens_.size(); i++)
    if (screens_[i]->closed()) {
      const auto gone = std::move(screens_[i]);
      screens_.erase(screens_.begin() + static_cast<std::ptrdiff_t>(i--));
      gone->onClosed();
    }
  for (auto& s : incoming_) screens_.push_back(std::move(s));
  incoming_.clear();
}

void Game::closeAllScreens() {
  incoming_.clear();
  for (auto& s : screens_) s->close();
}

void Game::drawDebug() {
  const TextStyle style{.size = 13, .color = theme::paper, .shadow = .9};
  std::vector<std::string> lines = {std::to_string(fps_) + " FPS　" + std::to_string(frameMs_).substr(0, 4) + " ms"};
  if (showDebug_ && level_) {
    const Player& p = level_->player();
    const BlockPos at = BlockPos::of(p.pos());
    char text[160];
    std::snprintf(text, sizeof text, "座標 %.1f  %.1f  %.1f　種子 %u", p.pos().x, p.pos().y, p.pos().z, level_->config().seed);
    lines.push_back(text);
    const int light = level_->world().light(at);
    std::snprintf(text, sizeof text, "%s　天光 %d　火光 %d　時刻 %.3f", biomeName(level_->world().biome(at.x, at.z)), light >> 4, light & 15, level_->clock().time());
    lines.push_back(text);
    const auto& s = renderer_.stats();
    std::snprintf(text, sizeof text, "區段 %d　四邊形 %.0f 萬　實體 %zu", s.sections, s.quads / 1e4, level_->entities().all().size());
    lines.push_back(text);
    lines.push_back(ui_.input().wheelGauge().describe());
  }
  double y = ui_.draw().height() - 20 - 19 * static_cast<double>(lines.size() - 1);
  for (const std::string& l : lines) {
    ui_.text(l, 20, y, style);
    y += 19;
  }
}

// ───────────────────────── 世界的進出 ─────────────────────────

void Game::enter(std::unique_ptr<Level> level, std::string id) {
  title_.reset();
  level_ = std::move(level);
  worldId_ = std::move(id);
  hud_.reset();
  view_ = LevelView(renderer_);
  fadeIn_ = autosave_ = 0;
  entered_ = false;
  applySettings();
  closeAllScreens();
  audio_.setMusic(MusicMood::Day);
}

void Game::createWorld(const LevelConfig& config) {
  const std::string id = saves_.newId();
  title_.reset();
  enter(std::make_unique<Level>(config, pool_, &renderer_.terrain(), audio_, *this), id);
  hud_.teachControls();
}

void Game::openWorld(const std::string& id) {
  title_.reset();  // 地形渲染器一次只服務一個關卡
  try {
    enter(saves_.open(id, [this](const LevelConfig& c) { return std::make_unique<Level>(c, pool_, &renderer_.terrain(), audio_, *this); }), id);
  } catch (const std::exception& e) {
    title_ = std::make_unique<TitleScene>(pool_, &renderer_.terrain(), audio_);
    open<MessageScreen>("這個世界打不開", e.what());
  }
}

void Game::leaveWorld() {
  leaving_ = false;
  if (!level_) return;
  prepareToQuit();
  level_.reset();
  title_ = std::make_unique<TitleScene>(pool_, &renderer_.terrain(), audio_);
  audio_.setPaused(false);
  audio_.setAmbience({});
  audio_.setMusic(MusicMood::Title);
  open<TitleScreen>();
}

void Game::saveWorld() {
  autosave_ = 0;
  if (!level_ || !entered_) return;  // 還沒載入完就離開，保留原本的存檔
  try {
    saves_.save(worldId_, *level_);
  } catch (const std::exception& e) {
    hud_.toast("存檔失敗", e.what(), nullptr);
  }
}

void Game::prepareToQuit() {
  if (!level_) return;
  // 先關掉所有畫面，抓在滑鼠上的物品才會回到背包
  closeAllScreens();
  settleScreens();
  if (!level_->player().alive()) level_->respawn();
  saveWorld();
  savePreview();
}

// 重畫一張沒有介面的畫面，縮小後當作世界列表的縮圖
void Game::savePreview() {
  if (!entered_ || !level_->ready()) return;
  constexpr int kWidth = 480, kHeight = 270;
  LevelView::Options o;
  o.player = {settings_.fov, 0, false};
  o.viewDistance = settings_.viewDistance;
  o.showTarget = false;
  view_.render(*level_, o, window_);
  const Pixels full = readScreen(window_);
  std::vector<u8> small(static_cast<std::size_t>(kWidth) * kHeight * 4);
  // 置中裁切成 16:9，再以平均值縮小
  const double k = std::min(full.size.width / double(kWidth), full.size.height / double(kHeight)), ox = (full.size.width - kWidth * k) / 2, oy = (full.size.height - kHeight * k) / 2;
  for (int y = 0; y < kHeight; y++)
    for (int x = 0; x < kWidth; x++) {
      const int x0 = static_cast<int>(ox + x * k), x1 = std::max(x0 + 1, static_cast<int>(ox + (x + 1) * k)), y0 = static_cast<int>(oy + y * k), y1 = std::max(y0 + 1, static_cast<int>(oy + (y + 1) * k));
      std::array<int, 3> sum{};
      for (int v = y0; v < y1; v++)
        for (int u = x0; u < x1; u++)
          for (std::size_t c = 0; c < 3; c++) sum[c] += full.rgba[(static_cast<std::size_t>(v) * static_cast<std::size_t>(full.size.width) + static_cast<std::size_t>(u)) * 4 + c];
      u8* out = &small[(static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4];
      for (std::size_t c = 0; c < 3; c++) out[c] = static_cast<u8>(sum[c] / ((x1 - x0) * (y1 - y0)));
      out[3] = 255;
    }
  savePng(saves_.previewPath(worldId_).string(), kWidth, kHeight, small);
}

void Game::takeScreenshot() {
  screenshot_ = false;
  const Pixels p = readScreen(window_);
  const std::time_t t = std::time(nullptr);
  char name[64];
  std::strftime(name, sizeof name, "fangyu-%Y%m%d-%H%M%S.png", std::localtime(&t));
  const std::filesystem::path folder = root_ / "screenshots";
  std::error_code ignored;
  std::filesystem::create_directories(folder, ignored);
  if (savePng((folder / name).string(), p.size.width, p.size.height, p.rgba)) hud_.toast("已儲存畫面", name, nullptr);
}

// ───────────────────────── 關卡通知 ─────────────────────────

void Game::openWorkbench(BlockPos p) { open<WorkbenchScreen>(p); }
void Game::openKiln(BlockPos p) { open<KilnScreen>(p); }
void Game::openChest(BlockPos p) { open<ChestScreen>(p); }
void Game::openDispenser(BlockPos p) { open<DispenserScreen>(p); }
void Game::playerDied() { open<DeathScreen>(); }

}  // namespace fy
