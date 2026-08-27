#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/bitmask.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/geometry_scene.hpp"
#include "rtco/solver/cpu_beam_search.hpp"
#include "rtco/solver/cpu_bruteforce_tsp.hpp"

#if !defined(RTCO_BENCHMARK_SOURCE_DIR)
#define RTCO_BENCHMARK_SOURCE_DIR "."
#endif

namespace {

constexpr int repetitions = 20;

struct Scenario {
  rtco::CostMatrix costs;
  rtco::GeometryScene scene;
};

struct TimingStats {
  long long min_us = 0;
  long long median_us = 0;
  double mean_us = 0.0;
  long long max_us = 0;
};

struct RunRow {
  std::string mode;
  std::uint32_t n = 0;
  std::uint32_t k = 0;
  double obstacle_density = 0.0;
  std::uint32_t obstacle_count = 0;
  std::uint64_t blocked_edge_count_precomputed = 0;
  std::uint32_t beam_width = 0;
  float best_cost = std::numeric_limits<float>::infinity();
  float optimal_cost = std::numeric_limits<float>::infinity();
  std::uint64_t expanded_states = 0;
  std::uint64_t generated_transitions = 0;
  std::uint64_t accepted_transitions = 0;
  std::uint64_t rejected_already_visited = 0;
  std::uint64_t rejected_by_allowed_edges = 0;
  std::uint64_t rejected_by_topk = 0;
  std::uint64_t rejected_by_circuit_other = 0;
  std::uint64_t rejected_by_circuit_total = 0;
  std::uint64_t rejected_by_geometry = 0;
  double effective_branching_factor = 0.0;
  TimingStats timing;
  bool feasible = false;
  std::vector<std::uint32_t> path;
};

float ring_distance(std::uint32_t a, std::uint32_t b, std::uint32_t n) {
  const auto forward = (b + n - a) % n;
  const auto backward = (a + n - b) % n;
  return static_cast<float>(std::min(forward, backward));
}

rtco::AABBObstacle box_at(float x, float y, float half_extent, std::uint32_t id) {
  return rtco::AABBObstacle{x - half_extent,
                            y - half_extent,
                            -10.0F,
                            x + half_extent,
                            y + half_extent,
                            10.0F,
                            id};
}

Scenario make_scenario(std::uint32_t n, double obstacle_density) {
  constexpr float radius = 100.0F;
  Scenario scenario{rtco::CostMatrix(n), rtco::GeometryScene{}};

  for (std::uint32_t i = 0; i < n; ++i) {
    const float theta = 2.0F * 3.14159265358979323846F * static_cast<float>(i) / static_cast<float>(n);
    scenario.scene.add_city(rtco::City{i, radius * std::cos(theta), radius * std::sin(theta), 0.0F, 0.0F});
  }

  for (std::uint32_t i = 0; i < n; ++i) {
    for (std::uint32_t j = 0; j < n; ++j) {
      if (i == j) {
        scenario.costs.set(i, j, 0.0F);
        continue;
      }
      const auto successor = (i + 1U) % n;
      const auto predecessor = (i + n - 1U) % n;
      const auto second_successor = (i + 2U) % n;
      const auto shortcut = (i + n / 2U) % n;
      const auto quarter = (i + std::max(2U, n / 4U)) % n;

      float cost = 20.0F + ring_distance(i, j, n) * 3.0F;
      if (j == successor) {
        cost = 1.0F;
      } else if (j == predecessor) {
        cost = 1.2F;
      } else if (j == shortcut) {
        cost = 1.5F;
      } else if (j == second_successor) {
        cost = 2.0F;
      } else if (j == quarter) {
        cost = 2.2F;
      }
      scenario.costs.set(i, j, cost);
    }
  }

  if (obstacle_density > 0.0) {
    const auto obstacle_count = std::max<std::uint32_t>(
        1U, static_cast<std::uint32_t>(std::ceil(static_cast<double>(n) * obstacle_density)));
    const float base_half_extent = static_cast<float>(3.0 + obstacle_density * 10.0);

    scenario.scene.add_obstacle(box_at(0.0F, 0.0F, base_half_extent, 0U));
    for (std::uint32_t id = 1; id < obstacle_count; ++id) {
      const auto from = (id * 3U) % n;
      const auto skip = std::max(2U, n / 4U);
      const auto to = (from + skip) % n;
      const auto& a = scenario.scene.cities()[from];
      const auto& b = scenario.scene.cities()[to];
      const float t = 0.45F + 0.1F * static_cast<float>(id % 3U);
      const float x = a.x + (b.x - a.x) * t;
      const float y = a.y + (b.y - a.y) * t;
      scenario.scene.add_obstacle(box_at(x, y, base_half_extent * 0.75F, id));
    }
  }

  return scenario;
}

std::uint32_t feasibility_preserving_allowed_mask(std::uint32_t node, std::uint32_t n) {
  std::uint32_t mask = 0U;
  mask = rtco::set_bit(mask, (node + 1U) % n);
  mask = rtco::set_bit(mask, (node + n - 1U) % n);
  mask = rtco::set_bit(mask, (node + 2U) % n);
  mask = rtco::set_bit(mask, (node + n / 2U) % n);
  mask = rtco::set_bit(mask, (node + std::max(2U, n / 4U)) % n);
  return mask;
}

rtco::BitmaskCircuit make_open_circuit(std::uint32_t n) {
  return rtco::BitmaskCircuit(n);
}

rtco::BitmaskCircuit make_pruning_circuit(const rtco::CandidateTable& candidates) {
  rtco::BitmaskCircuit circuit(candidates.size());
  for (std::uint32_t node = 0; node < candidates.size(); ++node) {
    circuit.set_allowed_edges(node, feasibility_preserving_allowed_mask(node, candidates.size()));
  }
  rtco::set_topk_masks_from_candidates(circuit, candidates);
  return circuit;
}

std::string format_path(const std::vector<std::uint32_t>& path) {
  std::ostringstream out;
  for (std::size_t i = 0; i < path.size(); ++i) {
    if (i != 0U) {
      out << '-';
    }
    out << path[i];
  }
  return out.str();
}

double effective_branching_factor(const rtco::BeamResult& result) {
  if (result.expanded_states == 0U) {
    return 0.0;
  }
  return static_cast<double>(result.accepted_transitions) / static_cast<double>(result.expanded_states);
}

TimingStats summarize_timings(std::vector<long long> timings) {
  std::sort(timings.begin(), timings.end());
  TimingStats stats;
  stats.min_us = timings.front();
  stats.median_us = timings[timings.size() / 2U];
  stats.max_us = timings.back();
  stats.mean_us = static_cast<double>(std::accumulate(timings.begin(), timings.end(), 0LL)) /
                  static_cast<double>(timings.size());
  return stats;
}

std::uint64_t count_blocked_candidate_edges(
    const rtco::GeometryScene& scene,
    const rtco::CandidateTable& candidates) {
  std::uint64_t blocked = 0;
  for (std::uint32_t from = 0; from < candidates.size(); ++from) {
    for (std::uint32_t local = 0; local < candidates.k(); ++local) {
      const auto nb = candidates.get(from, local);
      if (nb.node_id < candidates.size() && !rtco::cpu_visible(scene, from, nb.node_id)) {
        ++blocked;
      }
    }
  }
  return blocked;
}

RunRow run_mode(
    const std::string& mode,
    const rtco::CostMatrix& costs,
    const rtco::CandidateTable& candidates,
    const rtco::BitmaskCircuit& circuit,
    const rtco::GeometryScene* scene,
    std::uint32_t k,
    double obstacle_density,
    std::uint32_t obstacle_count,
    std::uint64_t blocked_edge_count_precomputed,
    std::uint32_t beam_width,
    float optimal_cost) {
  std::vector<long long> timings;
  timings.reserve(repetitions);
  rtco::BeamResult reference_result;

  for (int rep = 0; rep < repetitions; ++rep) {
    const auto begin = std::chrono::steady_clock::now();
    const auto result = rtco::solve_with_cpu_beam_search(costs, candidates, circuit, scene, 0, beam_width);
    const auto end = std::chrono::steady_clock::now();
    timings.push_back(std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
    if (rep == 0) {
      reference_result = result;
    }
  }

  RunRow row;
  row.mode = mode;
  row.n = costs.size();
  row.k = k;
  row.obstacle_density = obstacle_density;
  row.obstacle_count = obstacle_count;
  row.blocked_edge_count_precomputed = blocked_edge_count_precomputed;
  row.beam_width = beam_width;
  row.best_cost = reference_result.best_cost;
  row.optimal_cost = optimal_cost;
  row.expanded_states = reference_result.expanded_states;
  row.generated_transitions = reference_result.generated_transitions;
  row.accepted_transitions = reference_result.accepted_transitions;
  row.rejected_already_visited = reference_result.rejected_already_visited;
  row.rejected_by_allowed_edges = reference_result.rejected_by_allowed_edges;
  row.rejected_by_topk = reference_result.rejected_by_topk;
  row.rejected_by_circuit_other = reference_result.rejected_by_circuit_other;
  row.rejected_by_circuit_total = reference_result.rejected_by_circuit();
  row.rejected_by_geometry = reference_result.rejected_by_geometry;
  row.effective_branching_factor = effective_branching_factor(reference_result);
  row.timing = summarize_timings(std::move(timings));
  row.feasible = reference_result.feasible;
  row.path = reference_result.best_path;
  return row;
}

void print_row(const RunRow& row) {
  std::cout << row.mode
            << " n=" << row.n
            << " k=" << row.k
            << " obstacle_density=" << row.obstacle_density
            << " obstacles=" << row.obstacle_count
            << " blocked_candidate_edges=" << row.blocked_edge_count_precomputed
            << " beam_width=" << row.beam_width
            << " best_cost=" << row.best_cost
            << " path=" << format_path(row.path)
            << " expanded_states=" << row.expanded_states
            << " generated_transitions=" << row.generated_transitions
            << " accepted_transitions=" << row.accepted_transitions
            << " rejected_already_visited=" << row.rejected_already_visited
            << " rejected_by_allowed_edges=" << row.rejected_by_allowed_edges
            << " rejected_by_topk=" << row.rejected_by_topk
            << " rejected_by_circuit_other=" << row.rejected_by_circuit_other
            << " rejected_by_circuit_total=" << row.rejected_by_circuit_total
            << " rejected_by_geometry=" << row.rejected_by_geometry
            << " effective_branching_factor=" << std::fixed << std::setprecision(3)
            << row.effective_branching_factor
            << " runtime_us_median=" << row.timing.median_us
            << " feasible=" << (row.feasible ? 1 : 0)
            << '\n';

  if (!row.feasible || !std::isfinite(row.best_cost)) {
    std::cout << "WARNING: pruning removed all feasible tours; benchmark invalid\n";
  }
}

void write_csv_header(std::ofstream& out) {
  out << "mode,n,k,obstacle_density,obstacle_count,blocked_edge_count_precomputed,beam_width,"
         "best_cost,optimal_cost_if_available,expanded_states,generated_transitions,"
         "accepted_transitions,rejected_already_visited,rejected_by_allowed_edges,"
         "rejected_by_topk,rejected_by_circuit_other,rejected_by_circuit_total,"
         "rejected_by_geometry,effective_branching_factor,runtime_us,runtime_us_min,"
         "runtime_us_median,runtime_us_mean,runtime_us_max,feasible\n";
}

void write_csv_row(std::ofstream& out, const RunRow& row) {
  out << row.mode << ','
      << row.n << ','
      << row.k << ','
      << row.obstacle_density << ','
      << row.obstacle_count << ','
      << row.blocked_edge_count_precomputed << ','
      << row.beam_width << ','
      << row.best_cost << ','
      << row.optimal_cost << ','
      << row.expanded_states << ','
      << row.generated_transitions << ','
      << row.accepted_transitions << ','
      << row.rejected_already_visited << ','
      << row.rejected_by_allowed_edges << ','
      << row.rejected_by_topk << ','
      << row.rejected_by_circuit_other << ','
      << row.rejected_by_circuit_total << ','
      << row.rejected_by_geometry << ','
      << row.effective_branching_factor << ','
      << row.timing.median_us << ','
      << row.timing.min_us << ','
      << row.timing.median_us << ','
      << row.timing.mean_us << ','
      << row.timing.max_us << ','
      << (row.feasible ? 1 : 0) << '\n';
}

std::vector<std::uint32_t> k_values_for(std::uint32_t n) {
  std::vector<std::uint32_t> values;
  values.push_back(n - 1U);
  if (n == 8U) {
    values.push_back(6U);
  }
  if (n > 8U) {
    values.push_back(8U);
  }
  values.push_back(4U);
  return values;
}

const RunRow* find_summary_row(
    const std::vector<RunRow>& rows,
    const std::string& mode,
    std::uint32_t n,
    std::uint32_t beam_width) {
  const auto it = std::find_if(rows.begin(), rows.end(), [&](const RunRow& row) {
    return row.mode == mode && row.n == n && row.k == n - 1U &&
           row.beam_width == beam_width && row.obstacle_density == 0.25;
  });
  return it == rows.end() ? nullptr : &*it;
}

void print_summary(const std::vector<RunRow>& rows) {
  const std::vector<std::uint32_t> ns{8U, 10U, 12U, 16U, 24U, 32U};
  const std::vector<std::uint32_t> beam_widths{16U, 64U, 256U};

  std::cout << "\nSummary table: k=N-1, obstacle_density=0.25\n";
  std::cout << "n beam baseline_exp circuit_exp geometry_exp baseline_us circuit_us geometry_us feasible\n";
  for (const auto n : ns) {
    for (const auto beam_width : beam_widths) {
      const auto* baseline = find_summary_row(rows, "baseline_no_pruning", n, beam_width);
      const auto* circuit = find_summary_row(rows, "circuit_pruning_only", n, beam_width);
      const auto* geometry = find_summary_row(rows, "circuit_plus_geometry_pruning", n, beam_width);
      if (baseline == nullptr || circuit == nullptr || geometry == nullptr) {
        continue;
      }
      const bool feasible = baseline->feasible && circuit->feasible && geometry->feasible;
      std::cout << n << ' '
                << beam_width << ' '
                << baseline->expanded_states << ' '
                << circuit->expanded_states << ' '
                << geometry->expanded_states << ' '
                << baseline->timing.median_us << ' '
                << circuit->timing.median_us << ' '
                << geometry->timing.median_us << ' '
                << (feasible ? "yes" : "no") << '\n';
    }
  }
}

} // namespace

int main() {
  const std::filesystem::path results_dir =
      std::filesystem::path(RTCO_BENCHMARK_SOURCE_DIR) / "benchmarks" / "results";
  std::filesystem::create_directories(results_dir);
  const auto csv_path = results_dir / "pruning_sweep.csv";

  std::ofstream csv(csv_path);
  write_csv_header(csv);

  const std::vector<std::uint32_t> ns{8U, 10U, 12U, 16U, 24U, 32U};
  const std::vector<std::uint32_t> beam_widths{16U, 64U, 256U};
  const std::vector<double> obstacle_densities{0.0, 0.1, 0.25};
  std::vector<RunRow> rows;

  for (const auto n : ns) {
    for (const auto k : k_values_for(n)) {
      if (k == 0U || k >= n) {
        continue;
      }
      for (const auto beam_width : beam_widths) {
        for (const auto obstacle_density : obstacle_densities) {
          auto scenario = make_scenario(n, obstacle_density);
          auto candidates = rtco::CandidateTable::from_cost_matrix_topk(scenario.costs, k);
          const auto open_circuit = make_open_circuit(n);
          const auto pruning_circuit = make_pruning_circuit(candidates);
          const auto obstacle_count = static_cast<std::uint32_t>(scenario.scene.obstacles().size());
          const auto blocked_edge_count = count_blocked_candidate_edges(scenario.scene, candidates);
          const float optimal = n <= 10U
              ? rtco::solve_tsp_bruteforce(scenario.costs, 0)
              : std::numeric_limits<float>::infinity();

          rows.push_back(run_mode("baseline_no_pruning",
                                  scenario.costs,
                                  candidates,
                                  open_circuit,
                                  nullptr,
                                  k,
                                  obstacle_density,
                                  obstacle_count,
                                  blocked_edge_count,
                                  beam_width,
                                  optimal));
          print_row(rows.back());
          write_csv_row(csv, rows.back());

          rows.push_back(run_mode("circuit_pruning_only",
                                  scenario.costs,
                                  candidates,
                                  pruning_circuit,
                                  nullptr,
                                  k,
                                  obstacle_density,
                                  obstacle_count,
                                  blocked_edge_count,
                                  beam_width,
                                  optimal));
          print_row(rows.back());
          write_csv_row(csv, rows.back());

          rows.push_back(run_mode("circuit_plus_geometry_pruning",
                                  scenario.costs,
                                  candidates,
                                  pruning_circuit,
                                  &scenario.scene,
                                  k,
                                  obstacle_density,
                                  obstacle_count,
                                  blocked_edge_count,
                                  beam_width,
                                  optimal));
          print_row(rows.back());
          write_csv_row(csv, rows.back());
        }
      }
    }
  }

  print_summary(rows);
  std::cout << "csv=" << csv_path.string() << '\n';
}
