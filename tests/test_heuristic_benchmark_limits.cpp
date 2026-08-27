#include <catch2/catch_test_macros.hpp>

#include "rtco/benchmarks/heuristic_comparison_support.hpp"

TEST_CASE("heuristic benchmark skips beam methods above bitmask limit") {
  REQUIRE(rtco::benchmarks::should_run_bitmask_beam_method(32U));
  REQUIRE_FALSE(rtco::benchmarks::should_run_bitmask_beam_method(33U));
  REQUIRE_FALSE(rtco::benchmarks::should_run_bitmask_beam_method(128U));
}

TEST_CASE("heuristic benchmark exposes beam skip reason") {
  REQUIRE(rtco::benchmarks::BITMASK_BEAM_SKIP_REASON[0] != '\0');
}

