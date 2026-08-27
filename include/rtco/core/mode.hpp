#pragma once

#include <cstdint>

namespace rtco {

enum class Mode : std::uint32_t {
  PureEuclidean = 0,
  EmbeddedCostMatrix = 1,
  ConstraintGeometry = 2,
};

} // namespace rtco

