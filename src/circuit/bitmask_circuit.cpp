#include "rtco/circuit/bitmask_circuit.hpp"

#include <cassert>

#include "rtco/core/bitmask.hpp"

namespace rtco {

BitmaskCircuit::BitmaskCircuit(std::uint32_t n)
    : n_(n > 32U ? 32U : n),
      allowed_edges_(n_, full_mask(n_)),
      topk_masks_(n_, full_mask(n_)) {}

void BitmaskCircuit::set_allowed_edges(std::uint32_t node, std::uint32_t allowed_mask) {
  assert(node < n_);
  allowed_edges_[node] = allowed_mask & full_mask(n_);
}

void BitmaskCircuit::set_topk_mask(std::uint32_t node, std::uint32_t topk_mask) {
  assert(node < n_);
  topk_masks_[node] = topk_mask & full_mask(n_);
}

std::uint32_t BitmaskCircuit::evaluate(const SearchState& state) const {
  assert(state.current_node < n_);
  const auto unvisited_mask = full_mask(n_) & ~state.visited_mask;

  // First version of circuit-gated ray activation: logical filters shrink the
  // candidate set before a geometric visibility oracle is asked to do work.
  return unvisited_mask & allowed_edges_[state.current_node] & topk_masks_[state.current_node];
}

std::uint32_t BitmaskCircuit::size() const noexcept {
  return n_;
}

std::uint32_t BitmaskCircuit::allowed_edges_mask(std::uint32_t node) const {
  assert(node < n_);
  return allowed_edges_[node];
}

std::uint32_t BitmaskCircuit::topk_edges_mask(std::uint32_t node) const {
  assert(node < n_);
  return topk_masks_[node];
}

std::uint32_t topk_mask_for_node(const CandidateTable& candidates, std::uint32_t node) {
  assert(node < candidates.size());
  std::uint32_t mask = 0U;
  for (std::uint32_t local = 0; local < candidates.k(); ++local) {
    const auto nb = candidates.get(node, local);
    if (nb.node_id < 32U) {
      mask = set_bit(mask, nb.node_id);
    }
  }
  return mask;
}

void set_topk_masks_from_candidates(BitmaskCircuit& circuit, const CandidateTable& candidates) {
  assert(circuit.size() == candidates.size());
  for (std::uint32_t node = 0; node < candidates.size(); ++node) {
    circuit.set_topk_mask(node, topk_mask_for_node(candidates, node));
  }
}

} // namespace rtco
