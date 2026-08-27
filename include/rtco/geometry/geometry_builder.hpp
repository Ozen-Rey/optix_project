#pragma once

#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/geometry_scene.hpp"

namespace rtco {

CostMatrix build_euclidean_cost_matrix(const GeometryScene& scene);

} // namespace rtco

