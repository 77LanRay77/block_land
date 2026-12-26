// 方嶼 — 物件池：讓背景執行緒輪流借用昂貴的物件（各自帶有快取，不能同時共用）
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace fy {

template <class T>
class ObjectPool {
 public:
  using Factory = std::function<std::unique_ptr<T>()>;

  // 借出期間獨占，離開作用域時自動歸還
  class Lease {
   public:
    Lease(ObjectPool& pool, std::unique_ptr<T> object) : pool_(pool), object_(std::move(object)) {}
    ~Lease() { pool_.giveBack(std::move(object_)); }
    Lease(const Lease&) = delete;
    Lease& operator=(const Lease&) = delete;
    T* operator->() const { return object_.get(); }
    T& operator*() const { return *object_; }

   private:
    ObjectPool& pool_;
    std::unique_ptr<T> object_;
  };

  explicit ObjectPool(Factory make) : make_(std::move(make)) {}

  Lease borrow() {
    {
      std::lock_guard lock(mutex_);
      if (!free_.empty()) {
        auto object = std::move(free_.back());
        free_.pop_back();
        return Lease(*this, std::move(object));
      }
    }
    return Lease(*this, make_());
  }

 private:
  void giveBack(std::unique_ptr<T> object) {
    std::lock_guard lock(mutex_);
    free_.push_back(std::move(object));
  }

  Factory make_;
  std::mutex mutex_;
  std::vector<std::unique_ptr<T>> free_;
};

}  // namespace fy
