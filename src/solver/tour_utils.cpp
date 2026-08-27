#include "rtco/solver/tour_utils.hpp"

#include <limits>
#include <vector>

namespace rtco {

float tour_cost(const CostMatrix& costs, const std::vector<std::uint32_t>& path) {
  if (!is_valid_tour(path, costs.size(), path.empty() ? 0U : path.front())) {
    return std::numeric_limits<float>::infinity();
  }
  float total = 0.0F;
  for (std::size_t i = 1; i < path.size(); ++i) {
    total += costs.get(path[i - 1U], path[i]);
  }
  return total;
}

bool is_valid_tour(
    const std::vector<std::uint32_t>& path,
    std::uint32_t n,
    std::uint32_t start_node) {
  if (n == 0U || start_node >= n || path.size() != static_cast<std::size_t>(n) + 1U) {
    return false;
  }
  if (path.front() != start_node || path.back() != start_node) {
    return false;
  }
  std::vector<bool> seen(n, false);
  for (std::size_t i = 0; i + 1U < path.size(); ++i) {
    const auto node = path[i];
    if (node >= n || seen[node]) {
      return false;
    }
    seen[node] = true;
  }
  return true;
}

std::vector<std::uint32_t> canonical_ring_tour(std::uint32_t n, std::uint32_t start_node) {
  std::vector<std::uint32_t> path;
  if (n == 0U || start_node >= n) {
    return path;
  }
  path.reserve(static_cast<std::size_t>(n) + 1U);
  for (std::uint32_t offset = 0; offset < n; ++offset) {
    path.push_back((start_node + offset) % n);
  }
  path.push_back(start_node);
  return path;
}

} // namespace rtco

