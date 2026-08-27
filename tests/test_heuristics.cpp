#include <catch2/catch_test_macros.hpp>

#include "rtco/core/instance_generator.hpp"
#include "rtco/solver/greedy_insertion.hpp"
#include "rtco/solver/nearest_neighbor.hpp"
#include "rtco/solver/random_restart_two_opt.hpp"
#include "rtco/solver/simulated_annealing.hpp"
#include "rtco/solver/tour_utils.hpp"
#include "rtco/solver/two_opt.hpp"

using namespace rtco;

namespace {

void require_valid_result(const HeuristicResult& result, std::uint32_t n) {
  REQUIRE(result.feasible);
  REQUIRE(is_valid_tour(result.path, n));
}

CostMatrix asymmetric_costs() {
  CostMatrix costs(5);
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    for (std::uint32_t j = 0; j < costs.size(); ++j) {
      costs.set(i, j, i == j ? 0.0F : static_cast<float>((i * 11U + j * 7U) % 23U + 1U));
    }
  }
  return costs;
}

} // namespace

TEST_CASE("nearest neighbor returns valid tour") {
  const auto instance = random_euclidean_tsp(8, 1);
  require_valid_result(solve_nearest_neighbor(instance.costs), instance.n);
}

TEST_CASE("greedy insertion returns valid tour") {
  const auto instance = clustered_euclidean_tsp(8, 2);
  require_valid_result(solve_greedy_insertion(instance.costs), instance.n);
}

TEST_CASE("two opt never worsens a valid tour") {
  const auto instance = random_euclidean_tsp(8, 3);
  const auto initial = solve_nearest_neighbor(instance.costs);
  const auto improved = improve_two_opt(instance.costs, initial.path);
  require_valid_result(improved, instance.n);
  REQUIRE(improved.best_cost <= initial.best_cost);
}

TEST_CASE("random restart two opt returns valid tour") {
  const auto instance = random_euclidean_tsp(8, 4);
  require_valid_result(solve_random_restart_two_opt(instance.costs, 4, 4), instance.n);
}

TEST_CASE("simulated annealing returns valid tour") {
  const auto instance = random_euclidean_tsp(8, 5);
  require_valid_result(solve_simulated_annealing(instance.costs, 200, 5), instance.n);
}

TEST_CASE("all heuristic methods handle asymmetric cost matrices") {
  const auto costs = asymmetric_costs();
  require_valid_result(solve_nearest_neighbor(costs), costs.size());
  require_valid_result(solve_greedy_insertion(costs), costs.size());
  require_valid_result(solve_random_restart_two_opt(costs, 4, 7), costs.size());
  require_valid_result(solve_simulated_annealing(costs, 200, 9), costs.size());
}

TEST_CASE("benchmark result validator checks tour validity") {
  REQUIRE(is_valid_tour({0U, 1U, 2U, 3U, 0U}, 4));
  REQUIRE_FALSE(is_valid_tour({0U, 1U, 1U, 3U, 0U}, 4));
  REQUIRE_FALSE(is_valid_tour({0U, 1U, 2U, 3U}, 4));
  REQUIRE_FALSE(is_valid_tour({1U, 0U, 2U, 3U, 1U}, 4, 0));
}

