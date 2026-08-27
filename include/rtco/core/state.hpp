#pragma once

#include <cstdint>

namespace rtco {

struct SearchState {
  std::uint32_t visited_mask = 0;
  std::uint32_t current_node = 0;
  float total_cost = 0.0F;
  float time = 0.0F;
  float load = 0.0F;
};

} // namespace rtco

