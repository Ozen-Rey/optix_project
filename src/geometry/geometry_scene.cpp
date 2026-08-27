#include "rtco/geometry/geometry_scene.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>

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
