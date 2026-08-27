#include "rtco/core/bitmask.hpp"

#include <bit>

namespace rtco {

bool is_set(std::uint32_t mask, std::uint32_t bit) noexcept {
  return bit < RTCO_MAX_BITMASK_NODES && ((mask & (1U << bit)) != 0U);
}

std::uint32_t set_bit(std::uint32_t mask, std::uint32_t bit) noexcept {
  return bit < RTCO_MAX_BITMASK_NODES ? (mask | (1U << bit)) : mask;
}

std::uint32_t clear_bit(std::uint32_t mask, std::uint32_t bit) noexcept {
  return bit < RTCO_MAX_BITMASK_NODES ? (mask & ~(1U << bit)) : mask;
}

std::uint32_t full_mask(std::uint32_t n) noexcept {
  if (n == 0U) {
    return 0U;
  }
  if (n >= RTCO_MAX_BITMASK_NODES) {
    return 0xFFFF'FFFFU;
  }
  return (1U << n) - 1U;
}

bool all_set(std::uint32_t mask, std::uint32_t n) noexcept {
  const auto expected = full_mask(n);
  return (mask & expected) == expected;
}

std::uint32_t count_bits(std::uint32_t mask) noexcept {
  return std::popcount(mask);
}

int first_set(std::uint32_t mask) noexcept {
  if (mask == 0U) {
    return -1;
  }
  return static_cast<int>(std::countr_zero(mask));
}

bool supports_bitmask_search(std::uint32_t n) noexcept {
  return n <= RTCO_MAX_BITMASK_NODES;
}

} // namespace rtco
