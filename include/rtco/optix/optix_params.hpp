#pragma once

#include <cstdint>

#include "rtco/geometry/obstacle.hpp"

#if defined(RTCO_HAS_CUDA)
#include <vector_types.h>
#else
struct float4 {
  float x;
  float y;
  float z;
  float w;
};
#endif

#if defined(RTCO_HAS_OPTIX)
#include <optix.h>
#else
using OptixTraversableHandle = std::uint64_t;
#endif

namespace rtco {

struct OptixParams {
  OptixTraversableHandle traversable = 0;

  const AABBObstacle* obstacles = nullptr;
  std::uint32_t obstacle_count = 0;

  const float* origin_x = nullptr;
  const float* origin_y = nullptr;
  const float* origin_z = nullptr;
  const float* destination_x = nullptr;
  const float* destination_y = nullptr;
  const float* destination_z = nullptr;

  std::uint32_t query_count = 0;
  std::uint8_t* visibility_results = nullptr;
  float epsilon = 1.0e-8F;
};

} // namespace rtco
