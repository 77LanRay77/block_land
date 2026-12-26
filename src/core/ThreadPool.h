// 方嶼 — 執行緒池：在背景計算地形與網格，完成後回到主執行緒收件
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace fy {

class ThreadPool {
 public:
  explicit ThreadPool(int threads = 0);  // 0 = 依核心數決定
  ~ThreadPool();
  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;

  void submit(std::function<void()> job);
  int size() const { return static_cast<int>(workers_.size()); }
  int pending() const;  // 尚未完成的工作數
  void waitIdle();

 private:
  void run();

  std::vector<std::thread> workers_;
  std::deque<std::function<void()>> jobs_;
  mutable std::mutex mutex_;
  std::condition_variable wake_, idle_;
  int active_ = 0;
  bool stopping_ = false;
};

}  // namespace fy
