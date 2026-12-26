#include "core/ThreadPool.h"

#include <algorithm>

namespace fy {

ThreadPool::ThreadPool(int threads) {
  if (threads <= 0) threads = std::clamp(static_cast<int>(std::thread::hardware_concurrency()) - 3, 2, 8);
  for (int i = 0; i < threads; i++) workers_.emplace_back([this] { run(); });
}

ThreadPool::~ThreadPool() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
    jobs_.clear();
  }
  wake_.notify_all();
  for (auto& w : workers_) w.join();
}

void ThreadPool::submit(std::function<void()> job) {
  {
    std::lock_guard lock(mutex_);
    jobs_.push_back(std::move(job));
  }
  wake_.notify_one();
}

int ThreadPool::pending() const {
  std::lock_guard lock(mutex_);
  return static_cast<int>(jobs_.size()) + active_;
}

void ThreadPool::waitIdle() {
  std::unique_lock lock(mutex_);
  idle_.wait(lock, [this] { return jobs_.empty() && active_ == 0; });
}

void ThreadPool::run() {
  for (;;) {
    std::function<void()> job;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
      if (stopping_) return;
      job = std::move(jobs_.front());
      jobs_.pop_front();
      active_++;
    }
    job();
    {
      std::lock_guard lock(mutex_);
      active_--;
      if (jobs_.empty() && active_ == 0) idle_.notify_all();
    }
  }
}

}  // namespace fy
