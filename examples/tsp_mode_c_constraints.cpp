#include <iostream>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/geometry/geometry_builder.hpp"
#include "rtco/solver/cpu_beam_search.hpp"

int main() {
  rtco::GeometryScene scene;
  scene.add_city(rtco::City{0, 0.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(rtco::City{1, 10.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(rtco::City{2, 10.0F, 10.0F, 0.0F, 0.0F});
  scene.add_city(rtco::City{3, 0.0F, 10.0F, 0.0F, 0.0F});
  scene.add_obstacle(rtco::AABBObstacle{4.0F, -1.0F, -1.0F, 6.0F, 6.0F, 1.0F, 0U});

  auto costs = rtco::build_euclidean_cost_matrix(scene);
  auto candidates = rtco::CandidateTable::from_cost_matrix_topk(costs, 3);
  rtco::BitmaskCircuit circuit(costs.size());
  const auto result = rtco::solve_with_cpu_beam_search(costs, candidates, circuit, &scene, 0, 8);

  std::cout << "Mode C cost=" << result.best_cost
            << " circuit_rejects=" << result.rejected_by_circuit()
            << " geometry_rejects=" << result.rejected_by_geometry << '\n';
}
