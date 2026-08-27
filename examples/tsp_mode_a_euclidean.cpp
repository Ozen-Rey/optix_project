#include <iostream>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/geometry/geometry_builder.hpp"
#include "rtco/solver/cpu_beam_search.hpp"
#include "rtco/solver/cpu_bruteforce_tsp.hpp"

int main() {
  rtco::GeometryScene scene;
  for (std::uint32_t i = 0; i < 8; ++i) {
    scene.add_city(rtco::City{i, static_cast<float>(i % 4) * 10.0F, static_cast<float>(i / 4) * 10.0F, 0.0F, 0.0F});
  }

  auto costs = rtco::build_euclidean_cost_matrix(scene);
  auto candidates = rtco::CandidateTable::from_cost_matrix_topk(costs, 4);
  rtco::BitmaskCircuit circuit(costs.size());

  const float brute = rtco::solve_tsp_bruteforce(costs, 0);
  const auto beam = rtco::solve_with_cpu_beam_search(costs, candidates, circuit, nullptr, 0, 16);

  std::cout << "Mode A brute_force=" << brute << " beam=" << beam.best_cost
            << " expanded=" << beam.expanded_states << '\n';
}

