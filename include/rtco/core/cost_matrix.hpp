#pragma once

#include <cstdint>
#include <vector>

namespace rtco {

class CostMatrix {
public:
  explicit CostMatrix(std::uint32_t n);

  [[nodiscard]] std::uint32_t size() const noexcept;

  [[nodiscard]] float get(std::uint32_t i, std::uint32_t j) const;
  void set(std::uint32_t i, std::uint32_t j, float value);

  [[nodiscard]] const std::vector<float>& data() const noexcept;

private:
  std::uint32_t n_ = 0;
  std::vector<float> data_;
};

} // namespace rtco

