#pragma once

#include "rtco/core/state.hpp"

namespace rtco {

class TransitionCircuit {
public:
  virtual ~TransitionCircuit() = default;
  [[nodiscard]] virtual std::uint32_t evaluate(const SearchState& state) const = 0;
};

} // namespace rtco

