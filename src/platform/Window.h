// 方嶼 — 視窗的抽象介面：遊戲本體不直接碰作業系統
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "platform/Input.h"

namespace fy {

struct Size {
  int width = 0, height = 0;
  bool operator==(const Size&) const = default;
};

class Window {
 public:
  virtual ~Window() = default;

  virtual bool poll(Input& input) = 0;  // 收集這一幀的輸入；false 代表要關閉遊戲
  virtual void present() = 0;           // 顯示畫好的畫面
  virtual Size pixels() const = 0;      // 畫面的實際像素
  virtual double pixelRatio() const = 0;  // 每點幾個像素（Retina 為 2）
  virtual unsigned framebuffer() const { return 0; }
  virtual bool focused() const { return true; }
  virtual void captureMouse(bool) {}    // 鎖定並隱藏游標，用於第一人稱視角
  virtual void setFullscreen(bool) {}
  virtual bool isFullscreen() const { return false; }
  virtual void setTextInput(bool /*active*/, double /*x*/ = 0, double /*y*/ = 0) {}  // 開啟輸入法，座標為組字視窗位置
  virtual std::string clipboard() const { return {}; }

  std::function<void()> onLiveResize;  // 拖曳視窗邊緣時持續重畫

  static std::unique_ptr<Window> openNative(const std::string& title, Size points);
  static std::unique_ptr<Window> openHeadless(Size pixels, double pixelRatio = 1);
  static void showError(const std::string& title, const std::string& detail);  // 無法啟動時的訊息視窗
};

}  // namespace fy
