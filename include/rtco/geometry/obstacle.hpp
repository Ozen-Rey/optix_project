#pragma once

#include <cstdint>

namespace rtco {

struct AABBObstacle {
  float min_x = 0.0F;
  float min_y = 0.0F;
  float min_z = 0.0F;
  float max_x = 0.0F;
  float max_y = 0.0F;
  float max_z = 0.0F;
  std::uint32_t id = 0;
};

} // namespace rtco

