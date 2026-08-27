#pragma once

#include <cstdint>
#include <vector>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/geometry_scene.hpp"

namespace rtco {

struct BeamResult {
  float best_cost = 0.0F;
  std::vector<std::uint32_t> best_path;
  std::uint64_t generated_transitions = 0;
  std::uint64_t rejected_already_visited = 0;
  std::uint64_t rejected_by_allowed_edges = 0;
  std::uint64_t rejected_by_topk = 0;
  std::uint64_t rejected_by_circuit_other = 0;
  std::uint64_t rejected_by_geometry = 0;
  std::uint64_t accepted_transitions = 0;
  std::uint64_t expanded_states = 0;
  bool feasible = false;

  [[nodiscard]] std::uint64_t rejected_by_circuit() const noexcept {
    return rejected_by_allowed_edges + rejected_by_topk + rejected_by_circuit_other;
  }
};

BeamResult solve_with_cpu_beam_search(
    const CostMatrix& costs,
    const CandidateTable& candidates,
    const BitmaskCircuit& circuit,
    const GeometryScene* scene,
    std::uint32_t start_node,
    std::uint32_t beam_width);

} // namespace rtco
