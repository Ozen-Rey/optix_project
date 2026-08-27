#include <catch2/catch_test_macros.hpp>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/bitmask.hpp"
#include "rtco/core/candidate_table.hpp"

using namespace rtco;

TEST_CASE("bitmask circuit combines visited allowed and top k masks") {
  BitmaskCircuit circuit(5);
  circuit.set_allowed_edges(0, set_bit(set_bit(0U, 1U), 2U));
  circuit.set_topk_mask(0, set_bit(set_bit(0U, 2U), 3U));
  const SearchState state{set_bit(0U, 2U), 0U, 0.0F, 0.0F, 0.0F};
  REQUIRE(circuit.evaluate(state) == 0U);

  const SearchState unvisited_state{0U, 0U, 0.0F, 0.0F, 0.0F};
  REQUIRE(circuit.evaluate(unvisited_state) == set_bit(0U, 2U));
}

TEST_CASE("bitmask circuit only removes current node when it is marked visited") {
  BitmaskCircuit circuit(4);
  circuit.set_allowed_edges(2, set_bit(0U, 2U));
  circuit.set_topk_mask(2, set_bit(0U, 2U));

  const SearchState current_not_visited{0U, 2U, 0.0F, 0.0F, 0.0F};
  REQUIRE(circuit.evaluate(current_not_visited) == set_bit(0U, 2U));

  const SearchState current_visited{set_bit(0U, 2U), 2U, 0.0F, 0.0F, 0.0F};
  REQUIRE(circuit.evaluate(current_visited) == 0U);
}

TEST_CASE("top k masks are generated from candidate table neighbors") {
  CostMatrix costs(4);
  costs.set(0, 1, 3.0F);
  costs.set(0, 2, 1.0F);
  costs.set(0, 3, 2.0F);
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 2);

  REQUIRE(topk_mask_for_node(candidates, 0) == set_bit(set_bit(0U, 2U), 3U));

  BitmaskCircuit circuit(4);
  set_topk_masks_from_candidates(circuit, candidates);
  const SearchState state{set_bit(0U, 0U), 0U, 0.0F, 0.0F, 0.0F};
  REQUIRE(circuit.evaluate(state) == set_bit(set_bit(0U, 2U), 3U));
}

TEST_CASE("allowed edge masks can preserve an expected outgoing transition") {
  BitmaskCircuit circuit(4);
  circuit.set_allowed_edges(1, set_bit(0U, 2U));
  const SearchState state{set_bit(set_bit(0U, 0U), 1U), 1U, 0.0F, 0.0F, 0.0F};
  REQUIRE(is_set(circuit.evaluate(state), 2U));
}
