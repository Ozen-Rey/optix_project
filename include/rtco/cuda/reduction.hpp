#pragma once

#include <cstddef>

namespace rtco {

void reduce_min_distance_cuda(const float* device_candidates, float* device_output, std::size_t count);

} // namespace rtco

