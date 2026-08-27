#pragma once

#include <cstdint>
#include <string>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/geometry_scene.hpp"

namespace rtco {

struct GeneratedInstance {
  std::string family;
  std::uint32_t seed = 0;
  std::uint32_t n = 0;
  double obstacle_density = 0.0;
  CostMatrix costs;
  GeometryScene scene;
};

GeneratedInstance ring_tsp_sanity(std::uint32_t n, std::uint32_t seed = 0);
GeneratedInstance random_euclidean_tsp(std::uint32_t n, std::uint32_t seed);
GeneratedInstance clustered_euclidean_tsp(std::uint32_t n, std::uint32_t seed);
GeneratedInstance asymmetric_random_cost_tsp(std::uint32_t n, std::uint32_t seed);
GeneratedInstance obstacle_constrained_euclidean_tsp(
    std::uint32_t n,
    std::uint32_t seed,
    double obstacle_density);

} // namespace rtco

