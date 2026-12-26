// 方嶼 — 二進位讀寫，供存檔使用（一律小端序）
#pragma once

#include <bit>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/Math.h"

namespace fy {

static_assert(std::endian::native == std::endian::little);

class ByteWriter {
 public:
  template <class T> void put(T value) {
    static_assert(std::is_trivially_copyable_v<T>);
    const auto* p = reinterpret_cast<const u8*>(&value);
    bytes_.insert(bytes_.end(), p, p + sizeof(T));
  }
  void put(const std::string& s) {
    put(static_cast<u32>(s.size()));
    bytes_.insert(bytes_.end(), s.begin(), s.end());
  }
  void put(const Vec3& v) {
    put(v.x);
    put(v.y);
    put(v.z);
  }
  void put(const BlockPos& p) {
    put(p.x);
    put(p.y);
    put(p.z);
  }
  const std::vector<u8>& bytes() const { return bytes_; }

 private:
  std::vector<u8> bytes_;
};

// 資料不足時丟出例外，讓呼叫端知道存檔已損毀
class ByteReader {
 public:
  explicit ByteReader(std::vector<u8> bytes) : bytes_(std::move(bytes)) {}

  template <class T> T get() {
    static_assert(std::is_trivially_copyable_v<T>);
    need(sizeof(T));
    T value;
    std::memcpy(&value, bytes_.data() + at_, sizeof(T));
    at_ += sizeof(T);
    return value;
  }
  std::string text() {
    const u32 n = get<u32>();
    need(n);
    std::string s(reinterpret_cast<const char*>(bytes_.data() + at_), n);
    at_ += n;
    return s;
  }
  Vec3 vec3() {
    const double x = get<double>(), y = get<double>(), z = get<double>();
    return {x, y, z};
  }
  BlockPos blockPos() {
    const int x = get<int>(), y = get<int>(), z = get<int>();
    return {x, y, z};
  }
  // 讀取元素個數，並檢查剩餘資料是否可能容納，避免損毀的檔案要求巨量記憶體
  u32 count(std::size_t minimumBytesEach = 1) {
    const u32 n = get<u32>();
    need(n * minimumBytesEach);
    return n;
  }
  bool done() const { return at_ == bytes_.size(); }

 private:
  void need(std::size_t n) const {
    if (n > bytes_.size() - at_) throw std::runtime_error("存檔資料不完整");
  }
  std::vector<u8> bytes_;
  std::size_t at_ = 0;
};

}  // namespace fy
