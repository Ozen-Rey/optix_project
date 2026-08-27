#include "rtco/geometry/geometry_builder.hpp"

namespace rtco {

CostMatrix build_euclidean_cost_matrix(const GeometryScene& scene) {
  CostMatrix costs(static_cast<std::uint32_t>(scene.cities().size()));
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    for (std::uint32_t j = 0; j < costs.size(); ++j) {
      costs.set(i, j, i == j ? 0.0F : euclidean_distance(scene.cities()[i], scene.cities()[j]));
    }
  }
  return costs;
}

} // namespace rtco

