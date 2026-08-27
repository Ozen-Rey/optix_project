#pragma once

#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Catch {

using TestFunc = void (*)();

struct TestCase {
  std::string name;
  TestFunc func;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline bool register_test(std::string name, TestFunc func) {
  registry().push_back(TestCase{std::move(name), func});
  return true;
}

class Approx {
public:
  explicit Approx(double value) : value_(value) {}
  Approx& margin(double value) {
    margin_ = value;
    return *this;
  }

  [[nodiscard]] bool matches(double other) const {
    return std::fabs(other - value_) <= margin_;
  }

private:
  double value_;
  double margin_ = 1.0e-5;
};

inline bool operator==(double lhs, const Approx& rhs) {
  return rhs.matches(lhs);
}

inline bool operator==(const Approx& lhs, double rhs) {
  return lhs.matches(rhs);
}

inline int run_tests() {
  int failed = 0;
  for (const auto& test : registry()) {
    try {
      test.func();
      std::cout << "[pass] " << test.name << '\n';
    } catch (const std::exception& ex) {
      ++failed;
      std::cerr << "[fail] " << test.name << ": " << ex.what() << '\n';
    } catch (...) {
      ++failed;
      std::cerr << "[fail] " << test.name << ": unknown exception\n";
    }
  }
  return failed == 0 ? 0 : 1;
}

} // namespace Catch

#define RTCO_CATCH_CAT_IMPL(a, b) a##b
#define RTCO_CATCH_CAT(a, b) RTCO_CATCH_CAT_IMPL(a, b)

#define TEST_CASE(name)                                                                               \
  static void RTCO_CATCH_CAT(rtco_test_, __LINE__)();                                                  \
  namespace {                                                                                          \
  [[maybe_unused]] const bool RTCO_CATCH_CAT(rtco_registered_, __LINE__) =                             \
      ::Catch::register_test(name, &RTCO_CATCH_CAT(rtco_test_, __LINE__));                             \
  }                                                                                                    \
  static void RTCO_CATCH_CAT(rtco_test_, __LINE__)()

#define REQUIRE(expr)                                                                                  \
  do {                                                                                                 \
    if (!(expr)) {                                                                                     \
      throw std::runtime_error(std::string("REQUIRE failed: ") + #expr);                               \
    }                                                                                                  \
  } while (false)

#define REQUIRE_FALSE(expr) REQUIRE(!(expr))

#define REQUIRE_THROWS_AS(expr, exception_type)                                                        \
  do {                                                                                                 \
    bool rtco_caught = false;                                                                          \
    try {                                                                                              \
      expr;                                                                                            \
    } catch (const exception_type&) {                                                                  \
      rtco_caught = true;                                                                              \
    } catch (...) {                                                                                    \
    }                                                                                                  \
    if (!rtco_caught) {                                                                                \
      throw std::runtime_error(std::string("REQUIRE_THROWS_AS failed: ") + #expr);                     \
    }                                                                                                  \
  } while (false)

