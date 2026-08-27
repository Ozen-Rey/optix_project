#pragma once

#include <cstdint>

namespace rtco {

class OptixGeometry {
public:
  OptixGeometry() = default;
  [[nodiscard]] std::uint32_t primitive_count() const noexcept;
  void set_primitive_count(std::uint32_t count) noexcept;

private:
  std::uint32_t primitive_count_ = 0;
};

} // namespace rtco

