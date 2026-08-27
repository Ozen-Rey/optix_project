#include <catch2/catch_test_macros.hpp>

#include "rtco/geometry/feasibility_oracle.hpp"

#if defined(RTCO_TEST_HAS_CUDA)
#include "rtco/cuda/cuda_feasibility_oracle.hpp"
#endif

#if defined(RTCO_TEST_HAS_OPTIX)
#include "rtco/optix/optix_feasibility_oracle.hpp"
#endif

#include <cstddef>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

using namespace rtco;

namespace {

AABBObstacle box(
    float min_x,
    float min_y,
    float min_z,
    float max_x,
    float max_y,
    float max_z,
    std::uint32_t id = 0) {
  return AABBObstacle{min_x, min_y, min_z, max_x, max_y, max_z, id};
}

GeometryScene manual_scene() {
  GeometryScene scene;
  scene.add_obstacle(box(4.0F, -1.0F, -1.0F, 6.0F, 1.0F, 1.0F, 1U));
  scene.add_obstacle(box(-2.0F, 3.0F, -1.0F, 2.0F, 5.0F, 1.0F, 2U));
  scene.add_obstacle(box(-1.0F, -1.0F, -1.0F, 1.0F, 1.0F, 1.0F, 3U));
  scene.add_obstacle(box(-0.5F, -0.5F, -0.5F, 1.5F, 1.5F, 1.5F, 4U));
  return scene;
}

SegmentQueryStorage manual_queries() {
  SegmentQueryStorage queries;
  queries.reserve(10);
  queries.push(Vec3f{0.0F, 0.0F, 0.0F}, Vec3f{10.0F, 0.0F, 0.0F});
  queries.push(Vec3f{0.0F, 2.0F, 0.0F}, Vec3f{10.0F, 2.0F, 0.0F});
  queries.push(Vec3f{4.5F, -10.0F, 0.0F}, Vec3f{4.5F, 10.0F, 0.0F});
  queries.push(Vec3f{20.0F, 20.0F, 0.0F}, Vec3f{30.0F, 20.0F, 0.0F});
  queries.push(Vec3f{0.0F, 0.0F, 0.0F}, Vec3f{0.0F, 0.0F, 0.0F});
  queries.push(Vec3f{8.0F, 8.0F, 0.0F}, Vec3f{8.0F, 8.0F, 0.0F});
  queries.push(Vec3f{6.0F, 0.0F, 0.0F}, Vec3f{7.0F, 0.0F, 0.0F});
  queries.push(Vec3f{6.001F, 0.0F, 0.0F}, Vec3f{7.0F, 0.0F, 0.0F});
  queries.push(Vec3f{-10.0F, 4.0F, 0.0F}, Vec3f{10.0F, 4.0F, 0.0F});
  queries.push(Vec3f{-10.0F, -4.0F, 0.0F}, Vec3f{10.0F, -4.0F, 0.0F});
  return queries;
}

GeometryScene random_scene(std::uint32_t obstacle_count, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> center_dist(-40.0F, 40.0F);
  std::uniform_real_distribution<float> extent_dist(0.25F, 4.0F);
  GeometryScene scene;
  for (std::uint32_t id = 0; id < obstacle_count; ++id) {
    const float cx = center_dist(rng);
    const float cy = center_dist(rng);
    const float cz = center_dist(rng) * 0.1F;
    const float ex = extent_dist(rng);
    const float ey = extent_dist(rng);
    const float ez = extent_dist(rng);
    scene.add_obstacle(box(cx - ex, cy - ey, cz - ez, cx + ex, cy + ey, cz + ez, id));
  }
  return scene;
}

SegmentQueryStorage random_queries(std::uint32_t query_count, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> dist(-60.0F, 60.0F);
  SegmentQueryStorage queries;
  queries.reserve(query_count);
  for (std::uint32_t i = 0; i < query_count; ++i) {
    queries.push(Vec3f{dist(rng), dist(rng), dist(rng) * 0.1F},
                 Vec3f{dist(rng), dist(rng), dist(rng) * 0.1F});
  }
  return queries;
}

std::vector<VisibilityResult> evaluate(FeasibilityOracle& oracle, const GeometryScene& scene, const SegmentQueryStorage& queries) {
  oracle.set_scene(scene);
  std::vector<VisibilityResult> results(queries.size(), 0U);
  oracle.evaluate(queries.view(), results.data());
  return results;
}

void compare_with_cpu(
    FeasibilityOracle& backend,
    const GeometryScene& scene,
    const SegmentQueryStorage& queries) {
  if (!backend.available()) {
    std::cout << "[skip] " << backend.name() << ": " << backend.unavailable_reason() << '\n';
    return;
  }

  CpuFeasibilityOracle cpu;
  const auto cpu_results = evaluate(cpu, scene, queries);
  const auto backend_results = evaluate(backend, scene, queries);
  for (std::size_t i = 0; i < queries.size(); ++i) {
    if (cpu_results[i] != backend_results[i]) {
      const auto origin = queries.origin(i);
      const auto destination = queries.destination(i);
      std::ostringstream message;
      message << backend.name() << " mismatch at query " << i
              << " origin=(" << origin.x << ',' << origin.y << ',' << origin.z << ')'
              << " destination=(" << destination.x << ',' << destination.y << ',' << destination.z << ')'
              << " cpu=" << static_cast<int>(cpu_results[i])
              << " backend=" << static_cast<int>(backend_results[i])
              << " obstacles=" << scene.obstacles().size();
      throw std::runtime_error(message.str());
    }
  }

  const auto repeated_results = evaluate(backend, scene, queries);
  for (std::size_t i = 0; i < queries.size(); ++i) {
    if (backend_results[i] != repeated_results[i]) {
      throw std::runtime_error(std::string(backend.name()) + " produced a different result on repeated evaluation.");
    }
  }
}

} // namespace

TEST_CASE("cpu feasibility oracle handles empty scene and empty batch") {
  GeometryScene scene;
  SegmentQueryStorage empty_queries;
  CpuFeasibilityOracle cpu;
  cpu.set_scene(scene);
  cpu.evaluate(empty_queries.view(), nullptr);

  SegmentQueryStorage queries;
  queries.push(Vec3f{0.0F, 0.0F, 0.0F}, Vec3f{1.0F, 0.0F, 0.0F});
  std::vector<VisibilityResult> results(queries.size(), 0U);
  cpu.evaluate(queries.view(), results.data());
  REQUIRE(results[0] == RTCO_VISIBLE);
}

TEST_CASE("cpu feasibility oracle matches defined segment aabb policy") {
  const auto scene = manual_scene();
  const auto queries = manual_queries();
  CpuFeasibilityOracle cpu;
  const auto results = evaluate(cpu, scene, queries);

  REQUIRE(results[0] == RTCO_OCCLUDED);
  REQUIRE(results[1] == RTCO_VISIBLE);
  REQUIRE(results[2] == RTCO_OCCLUDED);
  REQUIRE(results[3] == RTCO_VISIBLE);
  REQUIRE(results[4] == RTCO_OCCLUDED);
  REQUIRE(results[5] == RTCO_VISIBLE);
  REQUIRE(results[6] == RTCO_OCCLUDED);
  REQUIRE(results[7] == RTCO_VISIBLE);
  REQUIRE(results[8] == RTCO_OCCLUDED);
  REQUIRE(results[9] == RTCO_VISIBLE);
}

TEST_CASE("cpu feasibility oracle handles many deterministic obstacles and non warp sized batches") {
  const auto scene = random_scene(41U, 123U);
  const auto queries = random_queries(257U, 456U);
  CpuFeasibilityOracle cpu;
  const auto first = evaluate(cpu, scene, queries);
  const auto second = evaluate(cpu, scene, queries);
  REQUIRE(first.size() == queries.size());
  REQUIRE(second.size() == queries.size());
  for (std::size_t i = 0; i < first.size(); ++i) {
    REQUIRE(first[i] == second[i]);
  }
}

#if defined(RTCO_TEST_HAS_CUDA)
TEST_CASE("cuda linear feasibility oracle matches cpu") {
  const auto scene = manual_scene();
  const auto queries = manual_queries();
  CudaLinearFeasibilityOracle cuda;
  compare_with_cpu(cuda, scene, queries);
}

TEST_CASE("cuda linear feasibility oracle matches cpu on larger deterministic batches") {
  const auto scene = random_scene(64U, 7U);
  const auto queries = random_queries(4097U, 9U);
  CudaLinearFeasibilityOracle cuda;
  compare_with_cpu(cuda, scene, queries);
}
#endif

#if defined(RTCO_TEST_HAS_OPTIX)
TEST_CASE("optix aabb feasibility oracle matches cpu") {
  const auto scene = manual_scene();
  const auto queries = manual_queries();
  OptixFeasibilityOracle optix;
  compare_with_cpu(optix, scene, queries);
}

TEST_CASE("optix aabb feasibility oracle matches cpu on larger deterministic batches") {
  const auto scene = random_scene(64U, 13U);
  const auto queries = random_queries(4097U, 17U);
  OptixFeasibilityOracle optix;
  compare_with_cpu(optix, scene, queries);
}
#endif
