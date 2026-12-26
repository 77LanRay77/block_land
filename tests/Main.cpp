// 方嶼 — 測試程式的進入點
//
// 用法：fangyu_tests [名稱片段]   只執行名稱裡含有這段文字的測試
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>

#include "Test.h"

namespace fy::test {

Runner& Runner::get() {
  static Runner runner;
  return runner;
}

void Runner::fail(const char* file, int line, const std::string& message) { failures_.push_back(std::filesystem::path(file).filename().string() + ":" + std::to_string(line) + "  " + message); }

int Runner::run(const std::string& filter) {
  int passed = 0, failed = 0;
  for (const Test& t : tests_) {
    if (t.name.find(filter) == std::string::npos) continue;
    failures_.clear();
    const auto start = std::chrono::steady_clock::now();
    try {
      t.body();
    } catch (const std::exception& e) {
      failures_.push_back(std::string("丟出例外：") + e.what());
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("%s %s（%.0f 毫秒）\n", failures_.empty() ? "✓" : "✗", t.name.c_str(), ms);
    for (const std::string& f : failures_) std::printf("    %s\n", f.c_str());
    std::fflush(stdout);
    failures_.empty() ? passed++ : failed++;
  }
  std::printf("\n%d 項通過，%d 項失敗\n", passed, failed);
  return failed;
}

}  // namespace fy::test

int main(int argc, char** argv) { return fy::test::Runner::get().run(argc > 1 ? argv[1] : "") ? 1 : 0; }
