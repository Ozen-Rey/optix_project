#include "rtco/solver/cpu_bruteforce_tsp.hpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <numeric>
#include <vector>

namespace rtco {

float solve_tsp_bruteforce(const CostMatrix& costs, std::uint32_t start_node) {
  const auto n = costs.size();
  if (n == 0U || start_node >= n || n > 10U) {
    return std::numeric_limits<float>::infinity();
  }

  std::vector<std::uint32_t> nodes;
  nodes.reserve(n - 1U);
  for (std::uint32_t node = 0; node < n; ++node) {
    if (node != start_node) {
      nodes.push_back(node);
    }
  }

  float best = std::numeric_limits<float>::infinity();
  std::sort(nodes.begin(), nodes.end());
  do {
    float cost = 0.0F;
    std::uint32_t current = start_node;
    for (const auto next : nodes) {
      cost += costs.get(current, next);
      current = next;
    }
    cost += costs.get(current, start_node);
    best = std::min(best, cost);
  } while (std::next_permutation(nodes.begin(), nodes.end()));

  return best;
}

} // namespace rtco

