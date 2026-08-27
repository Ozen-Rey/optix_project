#pragma once

#include <cstdint>

namespace rtco {

struct City {
  std::uint32_t id = 0;
  float x = 0.0F;
  float y = 0.0F;
  float z = 0.0F;
  float radius = 0.0F;
};

} // namespace rtco

