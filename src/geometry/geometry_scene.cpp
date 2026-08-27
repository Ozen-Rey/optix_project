#include "rtco/geometry/geometry_scene.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace rtco {

void GeometryScene::add_city(const City& city) {
  cities_.push_back(city);
}

void GeometryScene::add_obstacle(const AABBObstacle& obstacle) {
  obstacles_.push_back(obstacle);
}

const std::vector<City>& GeometryScene::cities() const noexcept {
  return cities_;
}

const std::vector<AABBObstacle>& GeometryScene::obstacles() const noexcept {
  return obstacles_;
}

float euclidean_distance(const City& a, const City& b) {
  const float dx = b.x - a.x;
  const float dy = b.y - a.y;
  const float dz = b.z - a.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool segment_intersects_aabb(const City& a, const City& b, const AABBObstacle& obstacle) {
  const float origin[3] = {a.x, a.y, a.z};
  const float direction[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
  const float minv[3] = {obstacle.min_x, obstacle.min_y, obstacle.min_z};
  const float maxv[3] = {obstacle.max_x, obstacle.max_y, obstacle.max_z};

  float tmin = 0.0F;
  float tmax = 1.0F;
  constexpr float eps = 1.0e-8F;

  for (int axis = 0; axis < 3; ++axis) {
    if (std::fabs(direction[axis]) < eps) {
      if (origin[axis] < minv[axis] || origin[axis] > maxv[axis]) {
        return false;
      }
      continue;
    }

    float t0 = (minv[axis] - origin[axis]) / direction[axis];
    float t1 = (maxv[axis] - origin[axis]) / direction[axis];
    if (t0 > t1) {
      std::swap(t0, t1);
    }
    tmin = std::max(tmin, t0);
    tmax = std::min(tmax, t1);
    if (tmin > tmax) {
      return false;
    }
  }

  return tmax >= 0.0F && tmin <= 1.0F;
}

bool cpu_visible(const GeometryScene& scene, std::uint32_t from_city, std::uint32_t to_city) {
  assert(from_city < scene.cities().size());
  assert(to_city < scene.cities().size());
  const auto& from = scene.cities()[from_city];
  const auto& to = scene.cities()[to_city];
  return std::none_of(scene.obstacles().begin(), scene.obstacles().end(), [&](const AABBObstacle& obstacle) {
    return segment_intersects_aabb(from, to, obstacle);
  });
}

} // namespace rtco

