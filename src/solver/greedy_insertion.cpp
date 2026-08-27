#include "rtco/solver/greedy_insertion.hpp"

#include <chrono>
#include <cstddef>
#include <limits>
#include <vector>

#include "rtco/solver/tour_utils.hpp"

namespace rtco {

HeuristicResult solve_greedy_insertion(const CostMatrix& costs, std::uint32_t start_node) {
  const auto begin = std::chrono::steady_clock::now();
  HeuristicResult result;
  const auto n = costs.size();
  if (n == 0U || start_node >= n) {
    result.best_cost = std::numeric_limits<float>::infinity();
    return result;
  }
  if (n == 1U) {
    result.path = {start_node, start_node};
    result.best_cost = 0.0F;
    result.feasible = true;
    return result;
  }

  std::vector<bool> inserted(n, false);
  inserted[start_node] = true;
  std::uint32_t nearest = n;
  float nearest_cost = std::numeric_limits<float>::infinity();
  for (std::uint32_t node = 0; node < n; ++node) {
    if (node == start_node) {
      continue;
    }
    ++result.evaluated_moves;
    if (costs.get(start_node, node) < nearest_cost) {
      nearest_cost = costs.get(start_node, node);
      nearest = node;
    }
  }
  result.path = {start_node, nearest, start_node};
  inserted[nearest] = true;
  ++result.accepted_moves;

  while (result.path.size() < static_cast<std::size_t>(n) + 1U) {
    float best_delta = std::numeric_limits<float>::infinity();
    std::uint32_t best_node = n;
    std::size_t best_pos = 1U;

    for (std::uint32_t node = 0; node < n; ++node) {
      if (inserted[node]) {
        continue;
      }
      for (std::size_t pos = 1; pos < result.path.size(); ++pos) {
        const auto prev = result.path[pos - 1U];
        const auto next = result.path[pos];
        const float delta = costs.get(prev, node) + costs.get(node, next) - costs.get(prev, next);
        ++result.evaluated_moves;
        if (delta < best_delta) {
          best_delta = delta;
          best_node = node;
          best_pos = pos;
        }
      }
    }

    if (best_node == n) {
      break;
    }
    result.path.insert(result.path.begin() + static_cast<std::ptrdiff_t>(best_pos), best_node);
    inserted[best_node] = true;
    ++result.accepted_moves;
    ++result.iterations;
  }

  result.feasible = is_valid_tour(result.path, n, start_node);
  result.best_cost = result.feasible ? tour_cost(costs, result.path) : std::numeric_limits<float>::infinity();
  const auto end = std::chrono::steady_clock::now();
  result.runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return result;
}

} // namespace rtco
