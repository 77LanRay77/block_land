// 方嶼 — 進入點：打開視窗，然後一幀接著一幀地跑
#include <chrono>

#include "game/Game.h"
#include "platform/Files.h"

int main() {
  using Clock = std::chrono::steady_clock;
  try {
    const auto window = fy::Window::openNative("方嶼", {1280, 800});
    fy::Game game(*window, fy::supportDirectory(), fy::AudioEngine::Output::Device);
    fy::Input input;
    auto last = Clock::now();
    auto step = [&] {
      const auto now = Clock::now();
      const double dt = std::chrono::duration<double>(now - last).count();
      last = now;
      const bool going = game.frame(input, dt);
      window->present();
      return going;
    };
    // 拖曳視窗邊緣時系統會佔住主迴圈，由視窗回頭呼叫，畫面才不會停住
    window->onLiveResize = [&] {
      input.beginFrame();
      step();
    };
    while (window->poll(input) && step()) {
    }
    game.prepareToQuit();
  } catch (const std::exception& e) {
    fy::Window::showError("方嶼沒辦法啟動", e.what());
    return 1;
  }
}
