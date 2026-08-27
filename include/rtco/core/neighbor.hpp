#pragma once

#include <cstdint>
#include <type_traits>

namespace rtco {

struct alignas(16) Neighbor {
  std::uint32_t node_id = 0;
  float cost = 0.0F;
  std::uint32_t flags = 0;
  std::uint32_t padding = 0;
};

static_assert(sizeof(Neighbor) == 16U);
static_assert(alignof(Neighbor) == 16U);
static_assert(std::is_trivially_copyable_v<Neighbor>);

} // namespace rtco
