#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <string>
#include <vector>

#include "rtco/benchmarks/heuristic_comparison_support.hpp"
#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/bitmask.hpp"
#include "rtco/core/candidate_table.hpp"
#include "rtco/core/instance_generator.hpp"
#include "rtco/solver/cpu_beam_search.hpp"
#include "rtco/solver/cpu_bruteforce_tsp.hpp"
#include "rtco/solver/greedy_insertion.hpp"
#include "rtco/solver/nearest_neighbor.hpp"
#include "rtco/solver/random_restart_two_opt.hpp"
#include "rtco/solver/simulated_annealing.hpp"
#include "rtco/solver/tour_utils.hpp"
#include "rtco/solver/two_opt.hpp"

#if !defined(RTCO_BENCHMARK_SOURCE_DIR)
#define RTCO_BENCHMARK_SOURCE_DIR "."
#endif

namespace {

struct Row {
  std::string instance_family;
  std::uint32_t seed = 0;
  std::uint32_t n = 0;
  std::uint32_t k = 0;
  std::uint32_t beam_width = 0;
  double obstacle_density = 0.0;
  std::string method;
  float best_cost = std::numeric_limits<float>::infinity();
  float best_known_cost = std::numeric_limits<float>::infinity();
  float optimal_cost = std::numeric_limits<float>::infinity();
  double gap_to_optimal = std::numeric_limits<double>::quiet_NaN();
  double gap_to_best_known = std::numeric_limits<double>::quiet_NaN();
  std::uint64_t runtime_us = 0;
  std::uint64_t iterations = 0;
  std::uint64_t evaluated_moves = 0;
  std::uint64_t accepted_moves = 0;
  std::uint64_t expanded_states = 0;
  std::uint64_t generated_transitions = 0;
  std::uint64_t accepted_transitions = 0;
  std::uint64_t rejected_already_visited = 0;
  std::uint64_t rejected_by_allowed_edges = 0;
  std::uint64_t rejected_by_topk = 0;
  std::uint64_t rejected_by_circuit_total = 0;
  std::uint64_t rejected_by_geometry = 0;
  double effective_branching_factor = 0.0;
  bool feasible = false;
  bool valid_tour = false;
  std::string validation_error;
};

struct BenchmarkConfig {
  std::vector<std::uint32_t> ns{8U, 10U, 12U, 16U, 32U, 64U, 128U};
  std::vector<std::uint32_t> beam_widths{16U, 64U, 256U};
  std::vector<std::uint32_t> seeds{0U, 1U, 2U, 3U, 4U};
  std::vector<double> obstacle_densities{0.0, 0.1, 0.25};
  bool classical_only = false;
  bool quick_k_values = false;
};

double gap(float value, float reference) {
  if (!std::isfinite(value) || !std::isfinite(reference) || reference == 0.0F) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return 100.0 * static_cast<double>(value - reference) / static_cast<double>(reference);
}

float exact_tsp_small(const rtco::CostMatrix& costs, std::uint32_t start_node = 0) {
  const auto n = costs.size();
  if (n == 0U || n > 12U || start_node >= n) {
    return std::numeric_limits<float>::infinity();
  }
  const std::uint32_t states = 1U << n;
  const auto index = [n](std::uint32_t mask, std::uint32_t node) {
    return static_cast<std::size_t>(mask) * n + node;
  };
  std::vector<float> dp(static_cast<std::size_t>(states) * n, std::numeric_limits<float>::infinity());
  dp[index(1U << start_node, start_node)] = 0.0F;

  for (std::uint32_t mask = 0; mask < states; ++mask) {
    if ((mask & (1U << start_node)) == 0U) {
      continue;
    }
    for (std::uint32_t last = 0; last < n; ++last) {
      const auto current = dp[index(mask, last)];
      if (!std::isfinite(current)) {
        continue;
      }
      for (std::uint32_t next = 0; next < n; ++next) {
        if ((mask & (1U << next)) != 0U) {
          continue;
        }
        const auto next_mask = mask | (1U << next);
        auto& slot = dp[index(next_mask, next)];
        slot = std::min(slot, current + costs.get(last, next));
      }
    }
  }

  const auto full = states - 1U;
  float best = std::numeric_limits<float>::infinity();
  for (std::uint32_t last = 0; last < n; ++last) {
    if (last == start_node) {
      continue;
    }
    best = std::min(best, dp[index(full, last)] + costs.get(last, start_node));
  }
  return n == 1U ? 0.0F : best;
}

std::uint32_t allowed_mask(std::uint32_t node, std::uint32_t n) {
  std::uint32_t mask = 0U;
  mask = rtco::set_bit(mask, (node + 1U) % n);
  mask = rtco::set_bit(mask, (node + n - 1U) % n);
  mask = rtco::set_bit(mask, (node + 2U) % n);
  mask = rtco::set_bit(mask, (node + std::max(2U, n / 4U)) % n);
  return mask;
}

rtco::CandidateTable candidate_table_with_ring_safety(const rtco::CostMatrix& costs, std::uint32_t k) {
  auto candidates = rtco::CandidateTable::from_cost_matrix_topk(costs, k);
  for (std::uint32_t node = 0; node < costs.size(); ++node) {
    const auto successor = (node + 1U) % costs.size();
    bool found = false;
    for (std::uint32_t local = 0; local < candidates.k(); ++local) {
      found = found || candidates.get(node, local).node_id == successor;
    }
    if (!found && candidates.k() > 0U) {
      candidates.set(node, candidates.k() - 1U, rtco::Neighbor{successor, costs.get(node, successor), 0U, 0U});
    }
  }
  return candidates;
}

rtco::BitmaskCircuit open_circuit(std::uint32_t n) {
  return rtco::BitmaskCircuit(n);
}

rtco::BitmaskCircuit pruning_circuit(const rtco::CandidateTable& candidates) {
  rtco::BitmaskCircuit circuit(candidates.size());
  for (std::uint32_t node = 0; node < candidates.size(); ++node) {
    circuit.set_allowed_edges(node, allowed_mask(node, candidates.size()));
  }
  rtco::set_topk_masks_from_candidates(circuit, candidates);
  return circuit;
}

double effective_branching_factor(const rtco::BeamResult& result) {
  if (result.expanded_states == 0U) {
    return 0.0;
  }
  return static_cast<double>(result.accepted_transitions) / static_cast<double>(result.expanded_states);
}

Row heuristic_row(
    const rtco::GeneratedInstance& instance,
    std::uint32_t k,
    std::uint32_t beam_width,
    const std::string& method,
    const rtco::HeuristicResult& result,
    float optimal_cost) {
  Row row;
  row.instance_family = instance.family;
  row.seed = instance.seed;
  row.n = instance.n;
  row.k = k;
  row.beam_width = beam_width;
  row.obstacle_density = instance.obstacle_density;
  row.method = method;
  row.best_cost = result.best_cost;
  row.optimal_cost = optimal_cost;
  row.runtime_us = result.runtime_us;
  row.iterations = result.iterations;
  row.evaluated_moves = result.evaluated_moves;
  row.accepted_moves = result.accepted_moves;
  row.valid_tour = rtco::is_valid_tour(result.path, instance.n);
  row.feasible = result.feasible && row.valid_tour;
  if (!row.valid_tour) {
    row.validation_error = "invalid tour";
  }
  return row;
}

Row beam_row(
    const rtco::GeneratedInstance& instance,
    std::uint32_t k,
    std::uint32_t beam_width,
    const std::string& method,
    const rtco::BeamResult& result,
    std::uint64_t runtime_us,
    float optimal_cost) {
  Row row;
  row.instance_family = instance.family;
  row.seed = instance.seed;
  row.n = instance.n;
  row.k = k;
  row.beam_width = beam_width;
  row.obstacle_density = instance.obstacle_density;
  row.method = method;
  row.best_cost = result.best_cost;
  row.optimal_cost = optimal_cost;
  row.runtime_us = runtime_us;
  row.expanded_states = result.expanded_states;
  row.generated_transitions = result.generated_transitions;
  row.accepted_transitions = result.accepted_transitions;
  row.rejected_already_visited = result.rejected_already_visited;
  row.rejected_by_allowed_edges = result.rejected_by_allowed_edges;
  row.rejected_by_topk = result.rejected_by_topk;
  row.rejected_by_circuit_total = result.rejected_by_circuit();
  row.rejected_by_geometry = result.rejected_by_geometry;
  row.effective_branching_factor = effective_branching_factor(result);
  row.valid_tour = rtco::is_valid_tour(result.best_path, instance.n);
  row.feasible = result.feasible && row.valid_tour;
  if (!row.valid_tour) {
    row.validation_error = "invalid tour";
  }
  return row;
}

Row skipped_beam_row(
    const rtco::GeneratedInstance& instance,
    std::uint32_t k,
    std::uint32_t beam_width,
    const std::string& method,
    float optimal_cost) {
  Row row;
  row.instance_family = instance.family;
  row.seed = instance.seed;
  row.n = instance.n;
  row.k = k;
  row.beam_width = beam_width;
  row.obstacle_density = instance.obstacle_density;
  row.method = method;
  row.best_cost = std::numeric_limits<float>::infinity();
  row.optimal_cost = optimal_cost;
  row.feasible = false;
  row.valid_tour = false;
  row.validation_error = rtco::benchmarks::BITMASK_BEAM_SKIP_REASON;
  return row;
}

template <typename Func>
Row run_beam(
    const rtco::GeneratedInstance& instance,
    const rtco::CandidateTable& candidates,
    const rtco::BitmaskCircuit& circuit,
    const rtco::GeometryScene* scene,
    std::uint32_t k,
    std::uint32_t beam_width,
    const std::string& method,
    float optimal_cost,
    Func&& solve) {
  const auto begin = std::chrono::steady_clock::now();
  const auto result = solve(instance.costs, candidates, circuit, scene, 0, beam_width);
  const auto end = std::chrono::steady_clock::now();
  const auto runtime_us = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count());
  return beam_row(instance, k, beam_width, method, result, runtime_us, optimal_cost);
}

rtco::GeneratedInstance make_instance(
    const std::string& family,
    std::uint32_t n,
    std::uint32_t seed,
    double obstacle_density) {
  if (family == "ring_tsp_sanity") {
    return rtco::ring_tsp_sanity(n, seed);
  }
  if (family == "random_euclidean_tsp") {
    return rtco::random_euclidean_tsp(n, seed);
  }
  if (family == "clustered_euclidean_tsp") {
    return rtco::clustered_euclidean_tsp(n, seed);
  }
  return rtco::obstacle_constrained_euclidean_tsp(n, seed, obstacle_density);
}

void update_best_known(std::vector<Row>& rows) {
  float best = std::numeric_limits<float>::infinity();
  for (const auto& row : rows) {
    if (row.feasible && row.best_cost < best) {
      best = row.best_cost;
    }
  }
  for (auto& row : rows) {
    row.best_known_cost = best;
    row.gap_to_optimal = gap(row.best_cost, row.optimal_cost);
    row.gap_to_best_known = gap(row.best_cost, row.best_known_cost);
  }
}

void write_header(std::ofstream& out) {
  out << "instance_family,seed,n,k,beam_width,obstacle_density,method,best_cost,"
         "best_known_cost,optimal_cost_if_available,gap_to_optimal,gap_to_best_known,"
         "runtime_us,iterations,evaluated_moves,accepted_moves,expanded_states,"
         "generated_transitions,accepted_transitions,rejected_already_visited,"
         "rejected_by_allowed_edges,rejected_by_topk,rejected_by_circuit_total,"
         "rejected_by_geometry,effective_branching_factor,feasible,valid_tour,validation_error\n";
}

void write_row(std::ofstream& out, const Row& row) {
  out << row.instance_family << ','
      << row.seed << ','
      << row.n << ','
      << row.k << ','
      << row.beam_width << ','
      << row.obstacle_density << ','
      << row.method << ','
      << row.best_cost << ','
      << row.best_known_cost << ','
      << row.optimal_cost << ','
      << row.gap_to_optimal << ','
      << row.gap_to_best_known << ','
      << row.runtime_us << ','
      << row.iterations << ','
      << row.evaluated_moves << ','
      << row.accepted_moves << ','
      << row.expanded_states << ','
      << row.generated_transitions << ','
      << row.accepted_transitions << ','
      << row.rejected_already_visited << ','
      << row.rejected_by_allowed_edges << ','
      << row.rejected_by_topk << ','
      << row.rejected_by_circuit_total << ','
      << row.rejected_by_geometry << ','
      << row.effective_branching_factor << ','
      << (row.feasible ? 1 : 0) << ','
      << (row.valid_tour ? 1 : 0) << ','
      << row.validation_error << '\n';
}

double median(std::vector<double> values) {
  if (values.empty()) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  std::sort(values.begin(), values.end());
  return values[values.size() / 2U];
}

void print_summary(const std::vector<Row>& rows) {
  struct SummaryValues {
    std::vector<double> gaps;
    std::vector<double> runtimes;
    std::uint32_t feasible = 0;
    std::uint32_t total = 0;
  };
  std::map<std::string, SummaryValues> groups;
  for (const auto& row : rows) {
    const auto key = row.instance_family + "," + std::to_string(row.n) + "," + row.method;
    auto& group = groups[key];
    if (std::isfinite(row.gap_to_best_known)) {
      group.gaps.push_back(row.gap_to_best_known);
    }
    group.runtimes.push_back(static_cast<double>(row.runtime_us));
    group.feasible += row.feasible ? 1U : 0U;
    ++group.total;
  }

  std::cout << "\nSummary: median gap to best known, median runtime, feasible rate\n";
  std::cout << "instance_family,n,method,median_gap_to_best_known,median_runtime_us,feasible_rate\n";
  for (const auto& [key, group] : groups) {
    std::cout << key << ','
              << median(group.gaps) << ','
              << median(group.runtimes) << ','
              << static_cast<double>(group.feasible) / static_cast<double>(group.total) << '\n';
  }
}

BenchmarkConfig parse_config(int argc, char** argv) {
  BenchmarkConfig config;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--quick") {
      config.ns = {8U, 10U, 16U, 32U};
      config.seeds = {0U};
      config.beam_widths = {16U};
      config.obstacle_densities = {0.0, 0.25};
      config.quick_k_values = true;
    } else if (arg == "--small") {
      config.ns = {8U, 10U, 12U, 16U, 24U, 32U};
    } else if (arg == "--large-classical-only") {
      config.ns = {64U, 128U, 256U};
      config.beam_widths = {0U};
      config.obstacle_densities = {0.0};
      config.classical_only = true;
    }
  }
  return config;
}

std::vector<std::uint32_t> k_values_for(std::uint32_t n, const BenchmarkConfig& config) {
  if (config.classical_only) {
    return {0U};
  }
  if (config.quick_k_values) {
    return {n - 1U, 4U};
  }
  return {n - 1U, 8U, 4U};
}

} // namespace

int main(int argc, char** argv) {
  const auto config = parse_config(argc, argv);
  const std::filesystem::path results_dir =
      std::filesystem::path(RTCO_BENCHMARK_SOURCE_DIR) / "benchmarks" / "results";
  std::filesystem::create_directories(results_dir);
  const auto csv_path = results_dir / "heuristic_comparison.csv";
  std::ofstream csv(csv_path);
  write_header(csv);

  const std::vector<std::string> families{
      "ring_tsp_sanity",
      "random_euclidean_tsp",
      "clustered_euclidean_tsp",
      "obstacle_constrained_euclidean_tsp"};
  std::vector<Row> all_rows;

  for (const auto& family : families) {
    const std::vector<double> densities = family == "obstacle_constrained_euclidean_tsp"
        ? config.obstacle_densities
        : std::vector<double>{0.0};
    for (const auto n : config.ns) {
      for (const auto seed : config.seeds) {
        for (const auto density : densities) {
          auto instance = make_instance(family, n, seed, density);
          const float optimal = n <= 12U
              ? exact_tsp_small(instance.costs, 0)
              : std::numeric_limits<float>::infinity();
          for (const auto beam_width : config.beam_widths) {
            for (const auto k_raw : k_values_for(n, config)) {
              if (k_raw == 0U || k_raw >= n) {
                if (!config.classical_only) {
                  continue;
                }
              }
              const auto k = k_raw;
              std::vector<Row> rows;
              const auto nn = rtco::solve_nearest_neighbor(instance.costs);
              rows.push_back(heuristic_row(instance, k, beam_width, "nearest_neighbor", nn, optimal));
              const auto gi = rtco::solve_greedy_insertion(instance.costs);
              rows.push_back(heuristic_row(instance, k, beam_width, "greedy_insertion", gi, optimal));
              rows.push_back(heuristic_row(
                  instance, k, beam_width, "nearest_neighbor_2opt", rtco::improve_two_opt(instance.costs, nn.path), optimal));
              rows.push_back(heuristic_row(
                  instance, k, beam_width, "greedy_insertion_2opt", rtco::improve_two_opt(instance.costs, gi.path), optimal));
              rows.push_back(heuristic_row(
                  instance, k, beam_width, "random_restart_2opt", rtco::solve_random_restart_two_opt(instance.costs, 16, seed), optimal));
              rows.push_back(heuristic_row(
                  instance, k, beam_width, "simulated_annealing", rtco::solve_simulated_annealing(instance.costs, 2000, seed), optimal));

              if (!config.classical_only) {
                if (!rtco::benchmarks::should_run_bitmask_beam_method(n)) {
                  rows.push_back(skipped_beam_row(instance, k, beam_width, "beam_baseline_no_pruning", optimal));
                  rows.push_back(skipped_beam_row(instance, k, beam_width, "beam_circuit_pruning", optimal));
                  rows.push_back(skipped_beam_row(instance, k, beam_width, "beam_circuit_plus_geometry", optimal));
                } else {
                  auto candidates = candidate_table_with_ring_safety(instance.costs, k);
                  const auto baseline_circuit = open_circuit(n);
                  const auto circuit = pruning_circuit(candidates);
                  const auto* geometry = family == "obstacle_constrained_euclidean_tsp" ? &instance.scene : nullptr;
                  rows.push_back(run_beam(instance,
                                          candidates,
                                          baseline_circuit,
                                          nullptr,
                                          k,
                                          beam_width,
                                          "beam_baseline_no_pruning",
                                          optimal,
                                          rtco::solve_with_cpu_beam_search));
                  rows.push_back(run_beam(instance,
                                          candidates,
                                          circuit,
                                          nullptr,
                                          k,
                                          beam_width,
                                          "beam_circuit_pruning",
                                          optimal,
                                          rtco::solve_with_cpu_beam_search));
                  rows.push_back(run_beam(instance,
                                          candidates,
                                          circuit,
                                          geometry,
                                          k,
                                          beam_width,
                                          "beam_circuit_plus_geometry",
                                          optimal,
                                          rtco::solve_with_cpu_beam_search));
                }
              }

              update_best_known(rows);
              for (const auto& row : rows) {
                write_row(csv, row);
                all_rows.push_back(row);
              }
            }
          }
        }
      }
    }
  }

  print_summary(all_rows);
  std::cout << "csv=" << csv_path.string() << '\n';
}
