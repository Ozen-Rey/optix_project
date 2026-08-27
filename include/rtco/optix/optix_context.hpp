#pragma once

namespace rtco {

class OptixContext {
public:
  OptixContext();
  [[nodiscard]] bool initialized() const noexcept;

private:
  bool initialized_ = false;
};

} // namespace rtco

