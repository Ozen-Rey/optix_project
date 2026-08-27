#pragma once

#include <cstdint>

namespace rtco {

using NodeId = std::uint32_t;
using Mask32 = std::uint32_t;

constexpr std::uint32_t RTCO_MAX_BITMASK_NODES = 32U;

} // namespace rtco
