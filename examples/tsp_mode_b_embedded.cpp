#include <iostream>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/embedding.hpp"
#include "rtco/solver/cpu_beam_search.hpp"

int main() {
  rtco::CostMatrix costs(6);
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    for (std::uint32_t j = 0; j < costs.size(); ++j) {
      costs.set(i, j, i == j ? 0.0F : static_cast<float>((i * 7U + j * 3U) % 11U + 1U));
    }
  }

  rtco::CircleEmbedding embedding;
  const auto cities = embedding.embed(costs);
  rtco::GeometryScene scene;
  for (const auto& city : cities) {
    scene.add_city(city);
  }

  auto candidates = rtco::CandidateTable::from_cost_matrix_topk(costs, 3);
  rtco::BitmaskCircuit circuit(costs.size());
  const auto beam = rtco::solve_with_cpu_beam_search(costs, candidates, circuit, &scene, 0, 8);

  std::cout << "Mode B embedded real_cost=" << beam.best_cost
            << " expanded=" << beam.expanded_states << '\n';
}

