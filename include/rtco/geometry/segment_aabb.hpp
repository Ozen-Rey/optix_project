#pragma once

#include <cstdint>

#include "rtco/geometry/city.hpp"
#include "rtco/geometry/obstacle.hpp"

#if defined(__CUDACC__)
#define RTCO_HOST_DEVICE __host__ __device__
#else
#define RTCO_HOST_DEVICE
#endif

namespace rtco {

inline constexpr float RTCO_VISIBILITY_EPSILON = 1.0e-8F;

struct Vec3f {
  float x = 0.0F;
  float y = 0.0F;
  float z = 0.0F;
};

RTCO_HOST_DEVICE inline float rtco_abs(float value) noexcept {
  return value < 0.0F ? -value : value;
}

RTCO_HOST_DEVICE inline float rtco_min(float lhs, float rhs) noexcept {
  return lhs < rhs ? lhs : rhs;
}

RTCO_HOST_DEVICE inline float rtco_max(float lhs, float rhs) noexcept {
  return lhs > rhs ? lhs : rhs;
}

RTCO_HOST_DEVICE inline Vec3f city_position(const City& city) noexcept {
  return Vec3f{city.x, city.y, city.z};
}

RTCO_HOST_DEVICE inline bool point_inside_aabb(
    Vec3f point,
    const AABBObstacle& obstacle,
    float epsilon = RTCO_VISIBILITY_EPSILON) noexcept {
  return point.x >= obstacle.min_x - epsilon && point.x <= obstacle.max_x + epsilon &&
         point.y >= obstacle.min_y - epsilon && point.y <= obstacle.max_y + epsilon &&
         point.z >= obstacle.min_z - epsilon && point.z <= obstacle.max_z + epsilon;
}

RTCO_HOST_DEVICE inline bool segment_intersects_aabb(
    Vec3f origin,
    Vec3f destination,
    const AABBObstacle& obstacle,
    float epsilon = RTCO_VISIBILITY_EPSILON) noexcept {
  const float direction[3] = {
      destination.x - origin.x,
      destination.y - origin.y,
      destination.z - origin.z,
  };
  const float start[3] = {origin.x, origin.y, origin.z};
  const float minv[3] = {obstacle.min_x, obstacle.min_y, obstacle.min_z};
  const float maxv[3] = {obstacle.max_x, obstacle.max_y, obstacle.max_z};

  float tmin = 0.0F;
  float tmax = 1.0F;

  for (int axis = 0; axis < 3; ++axis) {
    if (rtco_abs(direction[axis]) < epsilon) {
      if (start[axis] < minv[axis] - epsilon || start[axis] > maxv[axis] + epsilon) {
        return false;
      }
      continue;
    }

    float t0 = (minv[axis] - start[axis]) / direction[axis];
    float t1 = (maxv[axis] - start[axis]) / direction[axis];
    if (t0 > t1) {
      const float tmp = t0;
      t0 = t1;
      t1 = tmp;
    }
    tmin = rtco_max(tmin, t0);
    tmax = rtco_min(tmax, t1);
    if (tmin > tmax + epsilon) {
      return false;
    }
  }

  return tmax >= -epsilon && tmin <= 1.0F + epsilon;
}

RTCO_HOST_DEVICE inline bool segment_intersects_aabb(
    const City& origin,
    const City& destination,
    const AABBObstacle& obstacle,
    float epsilon = RTCO_VISIBILITY_EPSILON) noexcept {
  return segment_intersects_aabb(city_position(origin), city_position(destination), obstacle, epsilon);
}

} // namespace rtco

#undef RTCO_HOST_DEVICE
