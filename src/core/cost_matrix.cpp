#include "rtco/core/cost_matrix.hpp"

#include <cassert>

namespace rtco {

CostMatrix::CostMatrix(std::uint32_t n) : n_(n), data_(static_cast<std::size_t>(n) * n, 0.0F) {}

std::uint32_t CostMatrix::size() const noexcept {
  return n_;
}

float CostMatrix::get(std::uint32_t i, std::uint32_t j) const {
  assert(i < n_);
  assert(j < n_);
  return data_[static_cast<std::size_t>(i) * n_ + j];
}

void CostMatrix::set(std::uint32_t i, std::uint32_t j, float value) {
  assert(i < n_);
  assert(j < n_);
  data_[static_cast<std::size_t>(i) * n_ + j] = value;
}

const std::vector<float>& CostMatrix::data() const noexcept {
  return data_;
}

} // namespace rtco

