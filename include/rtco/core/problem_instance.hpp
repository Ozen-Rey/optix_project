#pragma once

#include "rtco/core/candidate_table.hpp"
#include "rtco/core/cost_matrix.hpp"

namespace rtco {

struct ProblemInstance {
  CostMatrix costs;
  CandidateTable candidates;
};

ProblemInstance make_problem_instance(const CostMatrix& costs, std::uint32_t k);

} // namespace rtco

