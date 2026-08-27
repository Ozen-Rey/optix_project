#pragma once

#include <cstdint>

#include "rtco/core/types.hpp"

namespace rtco {

bool is_set(std::uint32_t mask, std::uint32_t bit) noexcept;
std::uint32_t set_bit(std::uint32_t mask, std::uint32_t bit) noexcept;
std::uint32_t clear_bit(std::uint32_t mask, std::uint32_t bit) noexcept;
std::uint32_t full_mask(std::uint32_t n) noexcept;
bool all_set(std::uint32_t mask, std::uint32_t n) noexcept;
std::uint32_t count_bits(std::uint32_t mask) noexcept;
int first_set(std::uint32_t mask) noexcept;
bool supports_bitmask_search(std::uint32_t n) noexcept;

} // namespace rtco
