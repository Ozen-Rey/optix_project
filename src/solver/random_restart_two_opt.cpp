#include "rtco/solver/random_restart_two_opt.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

#include "rtco/solver/tour_utils.hpp"
#include "rtco/solver/two_opt.hpp"

namespace rtco {

HeuristicResult solve_random_restart_two_opt(
    const CostMatrix& costs,
    std::uint32_t restarts,
    std::uint32_t seed,
    std::uint32_t start_node) {
  const auto begin = std::chrono::steady_clock::now();
  HeuristicResult best_result;
  best_result.best_cost = std::numeric_limits<float>::infinity();
  const auto n = costs.size();
  if (n == 0U || start_node >= n || restarts == 0U) {
    return best_result;
  }

  std::vector<std::uint32_t> middle;
  for (std::uint32_t node = 0; node < n; ++node) {
    if (node != start_node) {
      middle.push_back(node);
    }
  }

  std::mt19937 rng(seed);
  for (std::uint32_t restart = 0; restart < restarts; ++restart) {
    std::shuffle(middle.begin(), middle.end(), rng);
    std::vector<std::uint32_t> path;
    path.reserve(static_cast<std::size_t>(n) + 1U);
    path.push_back(start_node);
    path.insert(path.end(), middle.begin(), middle.end());
    path.push_back(start_node);

    auto improved = improve_two_opt(costs, path);
    best_result.iterations += improved.iterations;
    best_result.evaluated_moves += improved.evaluated_moves;
    best_result.accepted_moves += improved.accepted_moves;
    if (improved.feasible && improved.best_cost < best_result.best_cost) {
      best_result.best_cost = improved.best_cost;
      best_result.path = std::move(improved.path);
      best_result.feasible = true;
    }
  }

  const auto end = std::chrono::steady_clock::now();
  best_result.runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return best_result;
}

} // namespace rtco
