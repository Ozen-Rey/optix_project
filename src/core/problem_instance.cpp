#include "rtco/core/problem_instance.hpp"

namespace rtco {

ProblemInstance make_problem_instance(const CostMatrix& costs, std::uint32_t k) {
  return ProblemInstance{costs, CandidateTable::from_cost_matrix_topk(costs, k)};
}

} // namespace rtco

