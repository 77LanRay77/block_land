// 方嶼 — 音效輸出裝置（CoreAudio）
#pragma once

#include <functional>
#include <memory>

namespace fy {

class AudioDevice {
 public:
  using Callback = std::function<void(float* interleavedStereo, int frames)>;

  // 打不開裝置時不會丟例外，只是沒有聲音
  explicit AudioDevice(Callback callback);
  ~AudioDevice();
  AudioDevice(const AudioDevice&) = delete;
  AudioDevice& operator=(const AudioDevice&) = delete;

  bool running() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace fy
