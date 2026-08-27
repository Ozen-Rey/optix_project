#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/solver/cpu_bruteforce_tsp.hpp"

using namespace rtco;

TEST_CASE("bruteforce solves known four city square") {
  CostMatrix costs(4);
  for (std::uint32_t i = 0; i < 4; ++i) {
    for (std::uint32_t j = 0; j < 4; ++j) {
      costs.set(i, j, i == j ? 0.0F : 1.0F);
    }
  }
  costs.set(0, 2, 2.0F);
  costs.set(2, 0, 2.0F);
  costs.set(1, 3, 2.0F);
  costs.set(3, 1, 2.0F);
  REQUIRE(solve_tsp_bruteforce(costs, 0) == Catch::Approx(4.0));
}

TEST_CASE("bruteforce supports asymmetric matrix") {
  CostMatrix costs(3);
  costs.set(0, 1, 1.0F);
  costs.set(1, 2, 1.0F);
  costs.set(2, 0, 1.0F);
  costs.set(0, 2, 9.0F);
  costs.set(2, 1, 9.0F);
  costs.set(1, 0, 9.0F);
  REQUIRE(solve_tsp_bruteforce(costs, 0) == Catch::Approx(3.0));
}

TEST_CASE("bruteforce rejects n too large gracefully") {
  CostMatrix costs(11);
  REQUIRE(std::isinf(solve_tsp_bruteforce(costs, 0)));
}

