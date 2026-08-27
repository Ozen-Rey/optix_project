#pragma once

#include <vector>

#include "rtco/geometry/city.hpp"
#include "rtco/geometry/obstacle.hpp"

namespace rtco {

class GeometryScene {
public:
  void add_city(const City& city);
  void add_obstacle(const AABBObstacle& obstacle);

  [[nodiscard]] const std::vector<City>& cities() const noexcept;
  [[nodiscard]] const std::vector<AABBObstacle>& obstacles() const noexcept;

private:
  std::vector<City> cities_;
  std::vector<AABBObstacle> obstacles_;
};

bool segment_intersects_aabb(const City& a, const City& b, const AABBObstacle& obstacle);
bool cpu_visible(const GeometryScene& scene, std::uint32_t from_city, std::uint32_t to_city);
float euclidean_distance(const City& a, const City& b);

} // namespace rtco

