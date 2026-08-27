#pragma once

#include <cstdint>

#include "rtco/core/candidate_table.hpp"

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

  const float4* city_pos = nullptr;
  const Neighbor* topk_neighbors = nullptr;

  std::uint32_t num_cities = 0;
  std::uint32_t k_neighbors = 0;
  std::uint32_t mode = 0;

  const std::uint32_t* enabled_masks = nullptr;

  float* candidate_distances = nullptr;
  std::uint32_t* visibility_results = nullptr;

  std::uint32_t seed = 0;
};

} // namespace rtco

