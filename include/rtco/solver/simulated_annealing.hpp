#pragma once

#include <cstdint>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/solver/heuristic_result.hpp"

namespace rtco {

HeuristicResult solve_simulated_annealing(
    const CostMatrix& costs,
    std::uint64_t iterations = 10000,
    std::uint32_t seed = 0,
    std::uint32_t start_node = 0);

} // namespace rtco

