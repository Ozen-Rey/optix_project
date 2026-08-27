#pragma once

#include <cstdint>
#include <vector>

#include "rtco/core/cost_matrix.hpp"

namespace rtco {

struct alignas(16) Neighbor {
  std::uint32_t node_id = 0;
  float cost = 0.0F;
  std::uint32_t flags = 0;
  std::uint32_t padding = 0;
};

class CandidateTable {
public:
  CandidateTable(std::uint32_t n, std::uint32_t k);

  [[nodiscard]] std::uint32_t size() const noexcept;
  [[nodiscard]] std::uint32_t k() const noexcept;

  [[nodiscard]] Neighbor get(std::uint32_t i, std::uint32_t local_k) const;
  void set(std::uint32_t i, std::uint32_t local_k, Neighbor nb);

  [[nodiscard]] const std::vector<Neighbor>& data() const noexcept;

  static CandidateTable from_cost_matrix_topk(
      const CostMatrix& costs,
      std::uint32_t k,
      bool exclude_self = true);

private:
  std::uint32_t n_ = 0;
  std::uint32_t k_ = 0;
  std::vector<Neighbor> data_;
};

} // namespace rtco

