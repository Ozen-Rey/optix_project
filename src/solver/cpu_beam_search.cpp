#include "rtco/solver/cpu_beam_search.hpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <utility>

#include "rtco/core/bitmask.hpp"
#include "rtco/core/state.hpp"

namespace rtco {

namespace {

struct BeamNode {
  SearchState state;
  std::vector<std::uint32_t> path;
};

} // namespace

BeamResult solve_with_cpu_beam_search(
    const CostMatrix& costs,
    const CandidateTable& candidates,
    const BitmaskCircuit& circuit,
    const GeometryScene* scene,
    std::uint32_t start_node,
    std::uint32_t beam_width) {
  assert(costs.size() == candidates.size());
  (void)candidates;
  if (costs.size() == 0U || start_node >= costs.size() || beam_width == 0U) {
    BeamResult invalid;
    invalid.best_cost = std::numeric_limits<float>::infinity();
    return invalid;
  }

  BeamResult result;
  result.best_cost = std::numeric_limits<float>::infinity();

  std::vector<BeamNode> beam;
  beam.push_back(BeamNode{SearchState{set_bit(0U, start_node), start_node, 0.0F, 0.0F, 0.0F},
                          {start_node}});

  while (!beam.empty()) {
    std::vector<BeamNode> next_beam;
    for (const auto& node : beam) {
      ++result.expanded_states;

      if (all_set(node.state.visited_mask, costs.size())) {
        const float closed_cost = node.state.total_cost + costs.get(node.state.current_node, start_node);
        if (closed_cost < result.best_cost) {
          result.best_cost = closed_cost;
          result.best_path = node.path;
          result.best_path.push_back(start_node);
          result.feasible = true;
        }
        continue;
      }

      const auto allowed_mask = circuit.allowed_edges_mask(node.state.current_node);
      const auto topk_mask = circuit.topk_edges_mask(node.state.current_node);
      const auto enabled_mask = circuit.evaluate(node.state);
      for (std::uint32_t next = 0; next < costs.size(); ++next) {
        ++result.generated_transitions;
        if (is_set(node.state.visited_mask, next)) {
          ++result.rejected_already_visited;
          continue;
        }
        if (!is_set(allowed_mask, next)) {
          ++result.rejected_by_allowed_edges;
          continue;
        }
        if (!is_set(topk_mask, next)) {
          ++result.rejected_by_topk;
          continue;
        }
        if (!is_set(enabled_mask, next)) {
          ++result.rejected_by_circuit_other;
          continue;
        }
        if (scene != nullptr && !cpu_visible(*scene, node.state.current_node, next)) {
          ++result.rejected_by_geometry;
          continue;
        }

        ++result.accepted_transitions;
        auto child = node;
        child.state.current_node = next;
        child.state.visited_mask = set_bit(child.state.visited_mask, next);
        child.state.total_cost += costs.get(node.state.current_node, next);
        child.path.push_back(next);
        next_beam.push_back(std::move(child));
      }
    }

    std::sort(next_beam.begin(), next_beam.end(), [](const BeamNode& lhs, const BeamNode& rhs) {
      return lhs.state.total_cost < rhs.state.total_cost;
    });
    if (next_beam.size() > beam_width) {
      next_beam.resize(beam_width);
    }
    beam = std::move(next_beam);
  }

  return result;
}

} // namespace rtco
