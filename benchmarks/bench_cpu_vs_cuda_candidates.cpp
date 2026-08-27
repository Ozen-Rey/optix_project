#include <chrono>
#include <iostream>
#include <random>
#include <vector>

#include "rtco/core/candidate_table.hpp"
#include "rtco/core/cost_matrix.hpp"

int main() {
  constexpr std::uint32_t n = 512;
  constexpr std::uint32_t k = 16;
  rtco::CostMatrix costs(n);
  std::mt19937 rng(7);
  std::uniform_real_distribution<float> dist(1.0F, 1000.0F);

  for (std::uint32_t i = 0; i < n; ++i) {
    for (std::uint32_t j = 0; j < n; ++j) {
      costs.set(i, j, i == j ? 0.0F : dist(rng));
    }
  }

  const auto begin = std::chrono::steady_clock::now();
  const auto candidates = rtco::CandidateTable::from_cost_matrix_topk(costs, k);
  const auto end = std::chrono::steady_clock::now();
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - begin).count();

  std::cout << "full_matrix_random_sampling vs topk_candidate_sampling\n";
  std::cout << "topk_build_runtime_ms=" << ms << " entries=" << candidates.data().size() << '\n';
  std::cout << "qualitative_memory_note=topK keeps per-node sampling compact and contiguous\n";
}

