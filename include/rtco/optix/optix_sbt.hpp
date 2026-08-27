#pragma once

namespace rtco {

class OptixShaderBindingTable {
public:
  OptixShaderBindingTable() = default;
  [[nodiscard]] bool valid() const noexcept;
};

} // namespace rtco

