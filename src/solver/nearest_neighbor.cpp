#include "rtco/solver/nearest_neighbor.hpp"

#include <chrono>
#include <limits>
#include <vector>

#include "rtco/solver/tour_utils.hpp"

namespace rtco {

HeuristicResult solve_nearest_neighbor(const CostMatrix& costs, std::uint32_t start_node) {
  const auto begin = std::chrono::steady_clock::now();
  HeuristicResult result;
  const auto n = costs.size();
  if (n == 0U || start_node >= n) {
    result.best_cost = std::numeric_limits<float>::infinity();
    return result;
  }

  std::vector<bool> visited(n, false);
  result.path.reserve(static_cast<std::size_t>(n) + 1U);
  result.path.push_back(start_node);
  visited[start_node] = true;

  auto current = start_node;
  for (std::uint32_t step = 1; step < n; ++step) {
    float best = std::numeric_limits<float>::infinity();
    std::uint32_t best_node = n;
    for (std::uint32_t next = 0; next < n; ++next) {
      if (visited[next]) {
        continue;
      }
      ++result.evaluated_moves;
      const auto cost = costs.get(current, next);
      if (cost < best) {
        best = cost;
        best_node = next;
      }
    }
    if (best_node == n) {
      break;
    }
    visited[best_node] = true;
    result.path.push_back(best_node);
    current = best_node;
    ++result.accepted_moves;
    ++result.iterations;
  }
  result.path.push_back(start_node);
  result.feasible = is_valid_tour(result.path, n, start_node);
  result.best_cost = result.feasible ? tour_cost(costs, result.path) : std::numeric_limits<float>::infinity();

  const auto end = std::chrono::steady_clock::now();
  result.runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return result;
}

} // namespace rtco

