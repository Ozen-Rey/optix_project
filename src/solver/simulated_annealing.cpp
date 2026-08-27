#include "rtco/solver/simulated_annealing.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cmath>
#include <limits>
#include <random>
#include <utility>

#include "rtco/solver/nearest_neighbor.hpp"
#include "rtco/solver/tour_utils.hpp"

namespace rtco {

HeuristicResult solve_simulated_annealing(
    const CostMatrix& costs,
    std::uint64_t iterations,
    std::uint32_t seed,
    std::uint32_t start_node) {
  const auto begin = std::chrono::steady_clock::now();
  auto current = solve_nearest_neighbor(costs, start_node);
  current.iterations = 0;
  current.evaluated_moves = 0;
  current.accepted_moves = 0;
  current.runtime_us = 0;
  if (!current.feasible) {
    return current;
  }
  if (costs.size() <= 2U) {
    const auto end = std::chrono::steady_clock::now();
    current.runtime_us = static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
    return current;
  }

  auto best = current;
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  std::uniform_int_distribution<std::uint32_t> index_dist(1U, costs.size() - 1U);
  const double initial_temp = 50.0;
  const double final_temp = 0.01;

  for (std::uint64_t iter = 0; iter < iterations; ++iter) {
    ++current.iterations;
    ++current.evaluated_moves;
    auto candidate_path = current.path;
    auto a = index_dist(rng);
    auto b = index_dist(rng);
    if (a > b) {
      std::swap(a, b);
    }
    if (a == b) {
      continue;
    }
    std::reverse(candidate_path.begin() + static_cast<std::ptrdiff_t>(a),
                 candidate_path.begin() + static_cast<std::ptrdiff_t>(b + 1U));
    const auto candidate_cost = tour_cost(costs, candidate_path);
    const double progress = static_cast<double>(iter) / static_cast<double>(std::max<std::uint64_t>(1U, iterations));
    const double temp = initial_temp * std::pow(final_temp / initial_temp, progress);
    const double delta = static_cast<double>(candidate_cost - current.best_cost);
    if (delta < 0.0 || unit(rng) < std::exp(-delta / temp)) {
      current.path = std::move(candidate_path);
      current.best_cost = candidate_cost;
      ++current.accepted_moves;
      if (candidate_cost < best.best_cost) {
        best.path = current.path;
        best.best_cost = candidate_cost;
        best.feasible = true;
      }
    }
  }

  best.iterations = current.iterations;
  best.evaluated_moves = current.evaluated_moves;
  best.accepted_moves = current.accepted_moves;
  const auto end = std::chrono::steady_clock::now();
  best.runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return best;
}

} // namespace rtco
