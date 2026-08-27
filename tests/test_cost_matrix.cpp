#include <catch2/catch_test_macros.hpp>

#include "rtco/core/cost_matrix.hpp"

using namespace rtco;

TEST_CASE("cost matrix set get asymmetric") {
  CostMatrix costs(3);
  costs.set(0, 1, 2.0F);
  costs.set(1, 0, 7.0F);
  REQUIRE(costs.size() == 3U);
  REQUIRE(costs.get(0, 1) == Catch::Approx(2.0));
  REQUIRE(costs.get(1, 0) == Catch::Approx(7.0));
}

TEST_CASE("cost matrix row major layout") {
  CostMatrix costs(2);
  costs.set(0, 0, 1.0F);
  costs.set(0, 1, 2.0F);
  costs.set(1, 0, 3.0F);
  costs.set(1, 1, 4.0F);
  REQUIRE(costs.data()[0] == Catch::Approx(1.0));
  REQUIRE(costs.data()[1] == Catch::Approx(2.0));
  REQUIRE(costs.data()[2] == Catch::Approx(3.0));
  REQUIRE(costs.data()[3] == Catch::Approx(4.0));
}

