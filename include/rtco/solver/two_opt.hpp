#pragma once

#include <cstdint>
#include <vector>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/solver/heuristic_result.hpp"

namespace rtco {

HeuristicResult improve_two_opt(
    const CostMatrix& costs,
    const std::vector<std::uint32_t>& initial_path,
    std::uint64_t max_iterations = 1000);

} // namespace rtco

