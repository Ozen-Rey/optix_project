#pragma once

#include <cstdint>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/solver/heuristic_result.hpp"

namespace rtco {

HeuristicResult solve_greedy_insertion(const CostMatrix& costs, std::uint32_t start_node = 0);

} // namespace rtco

