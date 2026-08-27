#pragma once

#include <cstdint>
#include <vector>

#include "rtco/core/candidate_table.hpp"
#include "rtco/circuit/transition_circuit.hpp"

namespace rtco {

class BitmaskCircuit final : public TransitionCircuit {
public:
  explicit BitmaskCircuit(std::uint32_t n = 32);

  void set_allowed_edges(std::uint32_t node, std::uint32_t allowed_mask);
  void set_topk_mask(std::uint32_t node, std::uint32_t topk_mask);

  [[nodiscard]] std::uint32_t evaluate(const SearchState& state) const override;
  [[nodiscard]] std::uint32_t size() const noexcept;
  [[nodiscard]] std::uint32_t allowed_edges_mask(std::uint32_t node) const;
  [[nodiscard]] std::uint32_t topk_edges_mask(std::uint32_t node) const;

private:
  std::uint32_t n_ = 0;
  std::vector<std::uint32_t> allowed_edges_;
  std::vector<std::uint32_t> topk_masks_;
};

[[nodiscard]] std::uint32_t topk_mask_for_node(const CandidateTable& candidates, std::uint32_t node);
void set_topk_masks_from_candidates(BitmaskCircuit& circuit, const CandidateTable& candidates);

} // namespace rtco
