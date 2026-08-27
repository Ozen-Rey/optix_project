#include "rtco/core/instance_generator.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

#include "rtco/geometry/geometry_builder.hpp"

namespace rtco {
namespace {

constexpr float pi = 3.14159265358979323846F;

float distance(const City& a, const City& b) {
  return euclidean_distance(a, b);
}

GeneratedInstance make_with_scene(
    std::string family,
    std::uint32_t n,
    std::uint32_t seed,
    double obstacle_density,
    GeometryScene scene) {
  return GeneratedInstance{std::move(family), seed, n, obstacle_density, build_euclidean_cost_matrix(scene), scene};
}

void add_ring_cities(GeometryScene& scene, std::uint32_t n, float radius) {
  for (std::uint32_t i = 0; i < n; ++i) {
    const float theta = 2.0F * pi * static_cast<float>(i) / static_cast<float>(n);
    scene.add_city(City{i, radius * std::cos(theta), radius * std::sin(theta), 0.0F, 0.0F});
  }
}

AABBObstacle box_at(float x, float y, float half_extent, std::uint32_t id) {
  return AABBObstacle{x - half_extent, y - half_extent, -10.0F, x + half_extent, y + half_extent, 10.0F, id};
}

} // namespace

GeneratedInstance ring_tsp_sanity(std::uint32_t n, std::uint32_t seed) {
  GeometryScene scene;
  add_ring_cities(scene, n, 100.0F);
  auto instance = make_with_scene("ring_tsp_sanity", n, seed, 0.0, scene);
  for (std::uint32_t i = 0; i < n; ++i) {
    for (std::uint32_t j = 0; j < n; ++j) {
      if (i == j) {
        instance.costs.set(i, j, 0.0F);
        continue;
      }
      const auto forward = (j + n - i) % n;
      const auto backward = (i + n - j) % n;
      const auto ring_steps = std::min(forward, backward);
      instance.costs.set(i, j, ring_steps == 1U ? 1.0F : 10.0F + static_cast<float>(ring_steps));
    }
  }
  return instance;
}

GeneratedInstance random_euclidean_tsp(std::uint32_t n, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> dist(-100.0F, 100.0F);
  GeometryScene scene;
  for (std::uint32_t i = 0; i < n; ++i) {
    scene.add_city(City{i, dist(rng), dist(rng), 0.0F, 0.0F});
  }
  return make_with_scene("random_euclidean_tsp", n, seed, 0.0, scene);
}

GeneratedInstance clustered_euclidean_tsp(std::uint32_t n, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> center_dist(-90.0F, 90.0F);
  std::normal_distribution<float> point_dist(0.0F, 12.0F);
  std::vector<City> centers;
  for (std::uint32_t c = 0; c < 4U; ++c) {
    centers.push_back(City{c, center_dist(rng), center_dist(rng), 0.0F, 0.0F});
  }

  GeometryScene scene;
  for (std::uint32_t i = 0; i < n; ++i) {
    const auto& center = centers[i % centers.size()];
    scene.add_city(City{i, center.x + point_dist(rng), center.y + point_dist(rng), 0.0F, 0.0F});
  }
  return make_with_scene("clustered_euclidean_tsp", n, seed, 0.0, scene);
}

GeneratedInstance asymmetric_random_cost_tsp(std::uint32_t n, std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::uniform_real_distribution<float> dist(1.0F, 100.0F);
  GeometryScene scene;
  add_ring_cities(scene, n, 100.0F);
  GeneratedInstance instance{"asymmetric_random_cost_tsp", seed, n, 0.0, CostMatrix(n), scene};
  for (std::uint32_t i = 0; i < n; ++i) {
    for (std::uint32_t j = 0; j < n; ++j) {
      instance.costs.set(i, j, i == j ? 0.0F : dist(rng));
    }
  }
  return instance;
}

GeneratedInstance obstacle_constrained_euclidean_tsp(
    std::uint32_t n,
    std::uint32_t seed,
    double obstacle_density) {
  auto base = random_euclidean_tsp(n, seed);
  base.family = "obstacle_constrained_euclidean_tsp";
  base.obstacle_density = obstacle_density;

  if (obstacle_density <= 0.0 || n < 4U) {
    return base;
  }

  const auto obstacle_count = std::max<std::uint32_t>(
      1U, static_cast<std::uint32_t>(std::ceil(static_cast<double>(n) * obstacle_density)));
  const float half_extent = static_cast<float>(4.0 + obstacle_density * 10.0);
  base.scene.add_obstacle(box_at(0.0F, 0.0F, half_extent, 0U));

  for (std::uint32_t id = 1; id < obstacle_count; ++id) {
    const auto from = (id * 5U + seed) % n;
    const auto to = (from + std::max(2U, n / 3U)) % n;
    const auto& a = base.scene.cities()[from];
    const auto& b = base.scene.cities()[to];
    const float t = 0.35F + 0.1F * static_cast<float>(id % 4U);
    base.scene.add_obstacle(box_at(a.x + (b.x - a.x) * t,
                                   a.y + (b.y - a.y) * t,
                                   half_extent,
                                   id));
  }
  return base;
}

} // namespace rtco
