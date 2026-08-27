#pragma once

#include <cstdint>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/solver/heuristic_result.hpp"

namespace rtco {

HeuristicResult solve_random_restart_two_opt(
    const CostMatrix& costs,
    std::uint32_t restarts = 32,
    std::uint32_t seed = 0,
    std::uint32_t start_node = 0);

} // namespace rtco

