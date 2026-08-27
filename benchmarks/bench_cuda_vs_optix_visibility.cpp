#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "rtco/geometry/feasibility_oracle.hpp"

#if defined(RTCO_HAS_CUDA)
#include "rtco/cuda/cuda_feasibility_oracle.hpp"
#endif

#if defined(RTCO_HAS_OPTIX)
#include "rtco/optix/optix_feasibility_oracle.hpp"
#endif

#if !defined(RTCO_BENCHMARK_SOURCE_DIR)
#define RTCO_BENCHMARK_SOURCE_DIR "."
#endif

namespace {

struct Config {
  std::vector<std::uint32_t> obstacles{0U, 8U, 64U};
  std::vector<std::uint32_t> queries{128U, 1024U};
  std::vector<double> occlusion_rates{0.25, 0.75};
  std::vector<std::string> locality{"random", "coherent"};
  std::vector<std::string> lengths{"short", "long"};
  std::uint32_t repetitions = 9U;
  std::uint32_t seed = 1234U;
};

struct TimingSummary {
  std::uint64_t median = 0;
};

struct CaseData {
  rtco::GeometryScene scene;
  rtco::SegmentQueryStorage queries;
};

struct Row {
  std::string backend;
  bool available = false;
  std::string unavailable_reason;
  std::uint32_t obstacle_count = 0;
  std::uint32_t query_count = 0;
  double requested_occlusion_rate = 0.0;
  double measured_occlusion_rate = 0.0;
  std::string locality;
  std::string length;
  std::uint64_t scene_upload_us = 0;
  std::uint64_t gas_build_us = 0;
  std::uint64_t query_upload_us = 0;
  std::uint64_t device_us = 0;
  std::uint64_t result_download_us = 0;
  std::uint64_t end_to_end_us = 0;
  double throughput_qps = 0.0;
  std::uint64_t allocated_bytes = 0;
  bool correct = false;
};

rtco::AABBObstacle make_box(float x, float y, float z, float half_extent, std::uint32_t id) {
  return rtco::AABBObstacle{x - half_extent,
                            y - half_extent,
                            z - half_extent,
                            x + half_extent,
                            y + half_extent,
                            z + half_extent,
                            id};
}

double measured_occlusion_rate(const std::vector<rtco::VisibilityResult>& results) {
  const auto occluded = std::count(results.begin(), results.end(), rtco::RTCO_OCCLUDED);
  return results.empty() ? 0.0 : static_cast<double>(occluded) / static_cast<double>(results.size());
}

Config parse_config(int argc, char** argv) {
  Config config;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--quick") {
      config.obstacles = {8U, 64U};
      config.queries = {128U, 1024U};
      config.occlusion_rates = {0.25, 0.75};
      config.locality = {"random"};
      config.lengths = {"short", "long"};
      config.repetitions = 5U;
    } else if (arg.rfind("--queries=", 0) == 0) {
      config.queries = {static_cast<std::uint32_t>(std::stoul(arg.substr(10)))};
    } else if (arg.rfind("--obstacles=", 0) == 0) {
      config.obstacles = {static_cast<std::uint32_t>(std::stoul(arg.substr(12)))};
    } else if (arg.rfind("--repetitions=", 0) == 0) {
      config.repetitions = static_cast<std::uint32_t>(std::stoul(arg.substr(14)));
    } else if (arg.rfind("--seed=", 0) == 0) {
      config.seed = static_cast<std::uint32_t>(std::stoul(arg.substr(7)));
    }
  }
  return config;
}

TimingSummary summarize(std::vector<std::uint64_t> values) {
  if (values.empty()) {
    return TimingSummary{};
  }
  std::sort(values.begin(), values.end());
  return TimingSummary{values[values.size() / 2U]};
}

CaseData make_case(
    std::uint32_t obstacle_count,
    std::uint32_t query_count,
    double occlusion_rate,
    const std::string& locality,
    const std::string& length,
    std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> center_dist(-40.0F, 40.0F);
  std::uniform_real_distribution<float> extent_dist(0.5F, 3.0F);
  CaseData data;
  std::vector<rtco::Vec3f> centers;
  centers.reserve(obstacle_count);

  for (std::uint32_t id = 0; id < obstacle_count; ++id) {
    const rtco::Vec3f center{center_dist(rng), center_dist(rng), 0.0F};
    centers.push_back(center);
    data.scene.add_obstacle(make_box(center.x, center.y, center.z, extent_dist(rng), id));
  }

  std::uniform_real_distribution<float> random_dist(-60.0F, 60.0F);
  data.queries.reserve(query_count);
  for (std::uint32_t query = 0; query < query_count; ++query) {
    const bool should_occlude =
        obstacle_count > 0U && static_cast<double>(query % 100U) < occlusion_rate * 100.0;
    const float z = should_occlude ? 0.0F : 25.0F;
    const float span = length == "short" ? 6.0F : 140.0F;
    rtco::Vec3f center{random_dist(rng), random_dist(rng), z};
    if (should_occlude) {
      center = centers[query % centers.size()];
    } else if (locality == "coherent") {
      center = rtco::Vec3f{-55.0F + static_cast<float>(query % 17U), 55.0F, z};
    }

    if (locality == "coherent" && should_occlude) {
      center.x += static_cast<float>(query % 5U) * 0.05F;
      center.y += static_cast<float>(query % 7U) * 0.05F;
    }

    data.queries.push(rtco::Vec3f{center.x - span * 0.5F, center.y, z},
                      rtco::Vec3f{center.x + span * 0.5F, center.y, z});
  }
  return data;
}

std::vector<rtco::VisibilityResult> evaluate(
    rtco::FeasibilityOracle& backend,
    const rtco::GeometryScene& scene,
    const rtco::SegmentQueryStorage& queries) {
  backend.set_scene(scene);
  std::vector<rtco::VisibilityResult> results(queries.size(), 0U);
  backend.evaluate(queries.view(), results.data());
  return results;
}

void verify_against_cpu(
    const std::vector<rtco::VisibilityResult>& cpu_results,
    const std::vector<rtco::VisibilityResult>& backend_results,
    const rtco::SegmentQueryStorage& queries,
    const rtco::GeometryScene& scene,
    const std::string& backend_name) {
  for (std::size_t i = 0; i < cpu_results.size(); ++i) {
    if (cpu_results[i] != backend_results[i]) {
      const auto origin = queries.origin(i);
      const auto destination = queries.destination(i);
      std::ostringstream message;
      message << backend_name << " mismatch at query " << i
              << " origin=(" << origin.x << ',' << origin.y << ',' << origin.z << ')'
              << " destination=(" << destination.x << ',' << destination.y << ',' << destination.z << ')'
              << " cpu=" << static_cast<int>(cpu_results[i])
              << " backend=" << static_cast<int>(backend_results[i])
              << " obstacles=" << scene.obstacles().size();
      throw std::runtime_error(message.str());
    }
  }
}

Row run_backend(
    rtco::FeasibilityOracle& backend,
    const CaseData& data,
    const std::vector<rtco::VisibilityResult>& cpu_results,
    std::uint32_t repetitions,
    double requested_occlusion_rate,
    const std::string& locality,
    const std::string& length) {
  Row row;
  row.backend = backend.name();
  row.available = backend.available();
  row.obstacle_count = static_cast<std::uint32_t>(data.scene.obstacles().size());
  row.query_count = static_cast<std::uint32_t>(data.queries.size());
  row.requested_occlusion_rate = requested_occlusion_rate;
  row.locality = locality;
  row.length = length;
  row.measured_occlusion_rate = measured_occlusion_rate(cpu_results);

  if (!backend.available()) {
    row.unavailable_reason = backend.unavailable_reason();
    return row;
  }

  backend.set_scene(data.scene);
  auto backend_results = std::vector<rtco::VisibilityResult>(data.queries.size(), 0U);
  backend.evaluate(data.queries.view(), backend_results.data());
  verify_against_cpu(cpu_results, backend_results, data.queries, data.scene, backend.name());

  std::vector<std::uint64_t> upload_times;
  std::vector<std::uint64_t> device_times;
  std::vector<std::uint64_t> download_times;
  std::vector<std::uint64_t> end_to_end_times;
  upload_times.reserve(repetitions);
  device_times.reserve(repetitions);
  download_times.reserve(repetitions);
  end_to_end_times.reserve(repetitions);

  for (std::uint32_t rep = 0; rep < repetitions; ++rep) {
    backend.evaluate(data.queries.view(), backend_results.data());
    verify_against_cpu(cpu_results, backend_results, data.queries, data.scene, backend.name());
    const auto stats = backend.last_stats();
    upload_times.push_back(stats.query_upload_us);
    device_times.push_back(stats.device_us);
    download_times.push_back(stats.result_download_us);
    end_to_end_times.push_back(stats.end_to_end_us);
    row.scene_upload_us = stats.scene_upload_us;
    row.gas_build_us = stats.gas_build_us;
    row.allocated_bytes = stats.allocated_bytes;
  }

  row.query_upload_us = summarize(std::move(upload_times)).median;
  row.device_us = summarize(std::move(device_times)).median;
  row.result_download_us = summarize(std::move(download_times)).median;
  row.end_to_end_us = summarize(std::move(end_to_end_times)).median;
  row.throughput_qps = row.end_to_end_us == 0U
      ? 0.0
      : static_cast<double>(row.query_count) * 1'000'000.0 / static_cast<double>(row.end_to_end_us);
  row.correct = true;
  return row;
}

void write_header(std::ostream& out) {
  out << "backend,available,unavailable_reason,obstacles,queries,requested_occlusion_rate,"
         "measured_occlusion_rate,locality,length,scene_upload_us,gas_build_us,query_upload_us,"
         "device_us,result_download_us,end_to_end_us,throughput_qps,allocated_bytes,correct\n";
}

void write_row(std::ostream& out, const Row& row) {
  const auto original_flags = out.flags();
  const auto original_precision = out.precision();
  out << row.backend << ','
      << (row.available ? 1 : 0) << ','
      << row.unavailable_reason << ','
      << row.obstacle_count << ','
      << row.query_count << ','
      << row.requested_occlusion_rate << ','
      << row.measured_occlusion_rate << ','
      << row.locality << ','
      << row.length << ','
      << row.scene_upload_us << ','
      << row.gas_build_us << ','
      << row.query_upload_us << ','
      << row.device_us << ','
      << row.result_download_us << ','
      << row.end_to_end_us << ','
      << std::fixed << std::setprecision(2) << row.throughput_qps << ',';
  out.flags(original_flags);
  out.precision(original_precision);
  out << row.allocated_bytes << ','
      << (row.correct ? 1 : 0) << '\n';
}

} // namespace

int main(int argc, char** argv) {
  const auto config = parse_config(argc, argv);
  const std::filesystem::path results_dir =
      std::filesystem::path(RTCO_BENCHMARK_SOURCE_DIR) / "benchmarks" / "results";
  std::filesystem::create_directories(results_dir);
  const auto csv_path = results_dir / "visibility_oracle_comparison.csv";

  std::ofstream csv(csv_path);
  write_header(csv);
  write_header(std::cout);

  rtco::CpuFeasibilityOracle cpu;
#if defined(RTCO_HAS_CUDA)
  rtco::CudaLinearFeasibilityOracle cuda;
#endif
#if defined(RTCO_HAS_OPTIX)
  rtco::OptixFeasibilityOracle optix;
#endif

  for (const auto obstacle_count : config.obstacles) {
    for (const auto query_count : config.queries) {
      for (const auto occlusion_rate : config.occlusion_rates) {
        for (const auto& locality : config.locality) {
          for (const auto& length : config.lengths) {
            auto data = make_case(obstacle_count,
                                  query_count,
                                  occlusion_rate,
                                  locality,
                                  length,
                                  config.seed + obstacle_count * 17U + query_count);
            const auto cpu_results = evaluate(cpu, data.scene, data.queries);
            const auto case_measured_occlusion_rate = measured_occlusion_rate(cpu_results);
            std::vector<Row> rows;
            rows.push_back(run_backend(cpu,
                                       data,
                                       cpu_results,
                                       config.repetitions,
                                       occlusion_rate,
                                       locality,
                                       length));
#if defined(RTCO_HAS_CUDA)
            rows.push_back(run_backend(cuda,
                                       data,
                                       cpu_results,
                                       config.repetitions,
                                       occlusion_rate,
                                       locality,
                                       length));
#else
            Row cuda_row;
            cuda_row.backend = "cuda_linear";
            cuda_row.available = false;
            cuda_row.unavailable_reason = "CUDA support was not compiled into this build.";
            cuda_row.obstacle_count = obstacle_count;
            cuda_row.query_count = query_count;
            cuda_row.requested_occlusion_rate = occlusion_rate;
            cuda_row.measured_occlusion_rate = case_measured_occlusion_rate;
            cuda_row.locality = locality;
            cuda_row.length = length;
            rows.push_back(cuda_row);
#endif
#if defined(RTCO_HAS_OPTIX)
            rows.push_back(run_backend(optix,
                                       data,
                                       cpu_results,
                                       config.repetitions,
                                       occlusion_rate,
                                       locality,
                                       length));
#else
            Row optix_row;
            optix_row.backend = "optix_aabb";
            optix_row.available = false;
            optix_row.unavailable_reason = "OptiX support was not compiled into this build.";
            optix_row.obstacle_count = obstacle_count;
            optix_row.query_count = query_count;
            optix_row.requested_occlusion_rate = occlusion_rate;
            optix_row.measured_occlusion_rate = case_measured_occlusion_rate;
            optix_row.locality = locality;
            optix_row.length = length;
            rows.push_back(optix_row);
#endif
            for (const auto& row : rows) {
              write_row(csv, row);
              write_row(std::cout, row);
            }
          }
        }
      }
    }
  }

  std::cout << "csv=" << csv_path.string() << '\n';
}
