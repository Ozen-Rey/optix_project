#include <catch2/catch_test_macros.hpp>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/bitmask.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/solver/cpu_beam_search.hpp"

using namespace rtco;

namespace {

CostMatrix small_costs() {
  CostMatrix costs(4);
  for (std::uint32_t i = 0; i < 4; ++i) {
    for (std::uint32_t j = 0; j < 4; ++j) {
      costs.set(i, j, i == j ? 0.0F : static_cast<float>(1 + i + j));
    }
  }
  return costs;
}

} // namespace

TEST_CASE("beam search finds valid path and counts circuit rejections") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 3);
  BitmaskCircuit circuit(4);
  circuit.set_allowed_edges(0, set_bit(0U, 1U));
  const auto result = solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 4);
  REQUIRE(result.expanded_states > 0U);
  REQUIRE(result.rejected_by_circuit() > 0U);
  REQUIRE(result.accepted_transitions > 0U);
}

TEST_CASE("beam search counts geometry rejections") {
  CostMatrix costs(3);
  costs.set(0, 1, 1.0F);
  costs.set(0, 2, 2.0F);
  costs.set(1, 0, 1.0F);
  costs.set(1, 2, 1.0F);
  costs.set(2, 0, 1.0F);
  costs.set(2, 1, 1.0F);
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 2);
  BitmaskCircuit circuit(3);

  GeometryScene scene;
  scene.add_city(City{0, 0.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(City{1, 10.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(City{2, 0.0F, 10.0F, 0.0F, 0.0F});
  scene.add_obstacle(AABBObstacle{4.0F, -1.0F, -1.0F, 6.0F, 1.0F, 1.0F, 0U});

  const auto result = solve_with_cpu_beam_search(costs, candidates, circuit, &scene, 0, 4);
  REQUIRE(result.rejected_by_geometry > 0U);
}

TEST_CASE("beam search quality improves or stays equal with wider beam") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 3);
  BitmaskCircuit circuit(4);
  const auto narrow = solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 1);
  const auto wide = solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 8);
  REQUIRE(wide.best_cost <= narrow.best_cost);
  REQUIRE(wide.feasible);
}

TEST_CASE("beam search explicitly reports infeasibility") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 3);
  BitmaskCircuit circuit(4);
  for (std::uint32_t node = 0; node < 4; ++node) {
    circuit.set_allowed_edges(node, 0U);
  }

  const auto result = solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 4);
  REQUIRE_FALSE(result.feasible);
  REQUIRE(result.best_path.empty());
}

TEST_CASE("baseline no pruning does not increment top k or allowed edge counters") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 1);
  BitmaskCircuit baseline(4);

  const auto result = solve_with_cpu_beam_search(costs, candidates, baseline, nullptr, 0, 4);
  REQUIRE(result.generated_transitions > 0U);
  REQUIRE(result.rejected_already_visited > 0U);
  REQUIRE(result.rejected_by_allowed_edges == 0U);
  REQUIRE(result.rejected_by_topk == 0U);
  REQUIRE(result.rejected_by_circuit_other == 0U);
  REQUIRE(result.rejected_by_circuit() == 0U);
  REQUIRE(result.rejected_by_geometry == 0U);
}

TEST_CASE("circuit pruning reports allowed edge and top k rejection reasons") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 1);

  BitmaskCircuit allowed_pruning(4);
  allowed_pruning.set_allowed_edges(0, set_bit(0U, 1U));
  const auto allowed_result = solve_with_cpu_beam_search(costs, candidates, allowed_pruning, nullptr, 0, 4);
  REQUIRE(allowed_result.rejected_by_allowed_edges > 0U);

  BitmaskCircuit topk_pruning(4);
  topk_pruning.set_allowed_edges(0, full_mask(4));
  topk_pruning.set_topk_mask(0, set_bit(0U, 1U));
  const auto topk_result = solve_with_cpu_beam_search(costs, candidates, topk_pruning, nullptr, 0, 4);
  REQUIRE(topk_result.rejected_by_topk > 0U);
}

TEST_CASE("geometry pruning is counted separately from circuit pruning") {
  CostMatrix costs(3);
  costs.set(0, 1, 1.0F);
  costs.set(0, 2, 1.0F);
  costs.set(1, 0, 1.0F);
  costs.set(1, 2, 1.0F);
  costs.set(2, 0, 1.0F);
  costs.set(2, 1, 1.0F);
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 2);
  BitmaskCircuit circuit(3);

  GeometryScene scene;
  scene.add_city(City{0, 0.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(City{1, 10.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(City{2, 0.0F, 10.0F, 0.0F, 0.0F});
  scene.add_obstacle(AABBObstacle{4.0F, -1.0F, -1.0F, 6.0F, 1.0F, 1.0F, 0U});

  const auto result = solve_with_cpu_beam_search(costs, candidates, circuit, &scene, 0, 4);
  REQUIRE(result.rejected_by_geometry > 0U);
  REQUIRE(result.rejected_by_allowed_edges == 0U);
  REQUIRE(result.rejected_by_topk == 0U);
  REQUIRE(result.rejected_by_circuit_other == 0U);
}

TEST_CASE("already visited nodes are counted separately") {
  const auto costs = small_costs();
  auto candidates = CandidateTable::from_cost_matrix_topk(costs, 3);
  BitmaskCircuit circuit(4);

  const auto result = solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 4);
  REQUIRE(result.rejected_already_visited > 0U);
  REQUIRE(result.rejected_by_circuit() == 0U);
}
