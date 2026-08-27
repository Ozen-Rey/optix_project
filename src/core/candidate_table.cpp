#include "rtco/core/candidate_table.hpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <vector>

namespace rtco {

CandidateTable::CandidateTable(std::uint32_t n, std::uint32_t k)
    : n_(n), k_(k), data_(static_cast<std::size_t>(n) * k) {}

std::uint32_t CandidateTable::size() const noexcept {
  return n_;
}

std::uint32_t CandidateTable::k() const noexcept {
  return k_;
}

Neighbor CandidateTable::get(std::uint32_t i, std::uint32_t local_k) const {
  assert(i < n_);
  assert(local_k < k_);
  return data_[static_cast<std::size_t>(i) * k_ + local_k];
}

void CandidateTable::set(std::uint32_t i, std::uint32_t local_k, Neighbor nb) {
  assert(i < n_);
  assert(local_k < k_);
  data_[static_cast<std::size_t>(i) * k_ + local_k] = nb;
}

const std::vector<Neighbor>& CandidateTable::data() const noexcept {
  return data_;
}

CandidateTable CandidateTable::from_cost_matrix_topk(
    const CostMatrix& costs,
    std::uint32_t k,
    bool exclude_self) {
  CandidateTable table(costs.size(), k);
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    std::vector<Neighbor> row;
    row.reserve(costs.size());
    for (std::uint32_t j = 0; j < costs.size(); ++j) {
      if (exclude_self && i == j) {
        continue;
      }
      row.push_back(Neighbor{j, costs.get(i, j), 0U, 0U});
    }
    std::sort(row.begin(), row.end(), [](const Neighbor& lhs, const Neighbor& rhs) {
      if (lhs.cost == rhs.cost) {
        return lhs.node_id < rhs.node_id;
      }
      return lhs.cost < rhs.cost;
    });
    for (std::uint32_t local = 0; local < k; ++local) {
      const Neighbor nb = local < row.size()
          ? row[local]
          : Neighbor{std::numeric_limits<std::uint32_t>::max(),
                     std::numeric_limits<float>::infinity(),
                     0U,
                     0U};
      table.set(i, local, nb);
    }
  }
  return table;
}

} // namespace rtco

