#pragma once

#include <cstdint>

#include "rtco/core/bitmask.hpp"

namespace rtco::benchmarks {

inline constexpr const char* BITMASK_BEAM_SKIP_REASON =
    "skipped: bitmask beam search supports only N<=32";

inline bool should_run_bitmask_beam_method(std::uint32_t n) noexcept {
  return rtco::supports_bitmask_search(n);
}

} // namespace rtco::benchmarks

