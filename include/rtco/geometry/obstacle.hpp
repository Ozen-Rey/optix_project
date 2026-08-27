#pragma once

#include <cstdint>
#include <type_traits>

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

static_assert(std::is_trivially_copyable_v<AABBObstacle>);

} // namespace rtco
