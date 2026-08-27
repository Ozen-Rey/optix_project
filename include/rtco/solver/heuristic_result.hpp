#pragma once

#include <cstdint>
#include <vector>

namespace rtco {

struct HeuristicResult {
  float best_cost = 0.0F;
  std::vector<std::uint32_t> path;
  std::uint64_t iterations = 0;
  std::uint64_t evaluated_moves = 0;
  std::uint64_t accepted_moves = 0;
  std::uint64_t runtime_us = 0;
  bool feasible = false;
};

} // namespace rtco

