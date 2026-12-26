// 方嶼 — 極簡的測試框架
//
//   TEST("說明") { CHECK(條件); CHECK_EQ(實際, 預期); }
//
// 每個 TEST 在程式啟動時自動登記到 Runner，不需要另外維護清單。
#pragma once

#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace fy::test {

class Runner {
 public:
  static Runner& get();

  void add(const char* name, void (*body)()) { tests_.push_back({name, body}); }
  void fail(const char* file, int line, const std::string& message);
  int run(const std::string& filter);  // 回傳失敗的測試數

 private:
  struct Test {
    std::string name;
    void (*body)();
  };
  std::vector<Test> tests_;
  std::vector<std::string> failures_;  // 目前這個測試的錯誤
};

struct Registration {
  Registration(const char* name, void (*body)()) { Runner::get().add(name, body); }
};

template <class A, class B> std::string difference(const char* what, const A& actual, const B& expected) {
  std::ostringstream out;
  out << what << "：得到 " << actual << "，預期 " << expected;
  return out.str();
}

}  // namespace fy::test

#define FY_JOIN2(a, b) a##b
#define FY_JOIN(a, b) FY_JOIN2(a, b)
#define TEST(name)                                                                                  \
  static void FY_JOIN(test, __LINE__)();                                                            \
  static const ::fy::test::Registration FY_JOIN(registration, __LINE__)(name, FY_JOIN(test, __LINE__)); \
  static void FY_JOIN(test, __LINE__)()

#define CHECK(condition)                                                             \
  do {                                                                               \
    if (!(condition)) ::fy::test::Runner::get().fail(__FILE__, __LINE__, #condition); \
  } while (false)
#define CHECK_EQ(actual, expected)                                                                                        \
  do {                                                                                                                    \
    const auto& fyActual = (actual);                                                                                      \
    const auto& fyExpected = (expected);                                                                                  \
    if (!(fyActual == fyExpected)) ::fy::test::Runner::get().fail(__FILE__, __LINE__, ::fy::test::difference(#actual, fyActual, fyExpected)); \
  } while (false)
#define CHECK_NEAR(actual, expected, tolerance)                                                                           \
  do {                                                                                                                    \
    const double fyActual = (actual), fyExpected = (expected);                                                            \
    if (!(std::abs(fyActual - fyExpected) <= (tolerance))) ::fy::test::Runner::get().fail(__FILE__, __LINE__, ::fy::test::difference(#actual, fyActual, fyExpected)); \
  } while (false)
