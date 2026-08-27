#pragma once

#include <cstdint>
#include <vector>

#include "rtco/core/cost_matrix.hpp"

namespace rtco {

[[nodiscard]] float tour_cost(const CostMatrix& costs, const std::vector<std::uint32_t>& path);
[[nodiscard]] bool is_valid_tour(
    const std::vector<std::uint32_t>& path,
    std::uint32_t n,
    std::uint32_t start_node = 0);
[[nodiscard]] std::vector<std::uint32_t> canonical_ring_tour(
    std::uint32_t n,
    std::uint32_t start_node = 0);

} // namespace rtco

