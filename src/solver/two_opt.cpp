#include "rtco/solver/two_opt.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <utility>

#include "rtco/solver/tour_utils.hpp"

namespace rtco {

HeuristicResult improve_two_opt(
    const CostMatrix& costs,
    const std::vector<std::uint32_t>& initial_path,
    std::uint64_t max_iterations) {
  const auto begin = std::chrono::steady_clock::now();
  HeuristicResult result;
  const auto n = costs.size();
  if (!is_valid_tour(initial_path, n, initial_path.empty() ? 0U : initial_path.front())) {
    result.best_cost = std::numeric_limits<float>::infinity();
    return result;
  }

  result.path = initial_path;
  result.best_cost = tour_cost(costs, result.path);
  result.feasible = true;

  bool improved = true;
  while (improved && result.iterations < max_iterations) {
    improved = false;
    ++result.iterations;
    for (std::size_t i = 1; i + 2U < result.path.size(); ++i) {
      for (std::size_t j = i + 1U; j + 1U < result.path.size(); ++j) {
        ++result.evaluated_moves;
        auto candidate = result.path;
        std::reverse(candidate.begin() + static_cast<std::ptrdiff_t>(i),
                     candidate.begin() + static_cast<std::ptrdiff_t>(j + 1U));
        const auto candidate_cost = tour_cost(costs, candidate);
        if (candidate_cost + 1.0e-6F < result.best_cost) {
          result.path = std::move(candidate);
          result.best_cost = candidate_cost;
          ++result.accepted_moves;
          improved = true;
        }
      }
    }
  }

  const auto end = std::chrono::steady_clock::now();
  result.runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return result;
}

} // namespace rtco
