#include <catch2/catch_test_macros.hpp>

#include "rtco/core/candidate_table.hpp"

using namespace rtco;

TEST_CASE("candidate table top k excludes self and sorts") {
  CostMatrix costs(4);
  costs.set(0, 0, 0.0F);
  costs.set(0, 1, 3.0F);
  costs.set(0, 2, 1.0F);
  costs.set(0, 3, 2.0F);
  auto table = CandidateTable::from_cost_matrix_topk(costs, 2);
  REQUIRE(table.get(0, 0).node_id == 2U);
  REQUIRE(table.get(0, 1).node_id == 3U);
}

TEST_CASE("candidate table flat indexing") {
  CandidateTable table(2, 2);
  table.set(1, 1, Neighbor{42U, 9.0F, 7U, 0U});
  const auto nb = table.get(1, 1);
  REQUIRE(nb.node_id == 42U);
  REQUIRE(nb.cost == Catch::Approx(9.0));
  REQUIRE(nb.flags == 7U);
}

