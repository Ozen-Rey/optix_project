#pragma once

namespace rtco {

class OptixPipeline {
public:
  OptixPipeline() = default;
  [[nodiscard]] bool valid() const noexcept;
};

} // namespace rtco

