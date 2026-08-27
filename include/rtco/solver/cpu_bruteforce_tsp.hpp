#pragma once

#include <cstdint>

#include "rtco/core/cost_matrix.hpp"

namespace rtco {

float solve_tsp_bruteforce(const CostMatrix& costs, std::uint32_t start_node);

} // namespace rtco

