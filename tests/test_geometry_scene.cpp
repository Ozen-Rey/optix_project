#include <catch2/catch_test_macros.hpp>

#include "rtco/geometry/geometry_scene.hpp"

using namespace rtco;

TEST_CASE("geometry scene stores cities and obstacles") {
  GeometryScene scene;
  scene.add_city(City{0, 0.0F, 0.0F, 0.0F, 0.0F});
  scene.add_obstacle(AABBObstacle{-1.0F, -1.0F, -1.0F, 1.0F, 1.0F, 1.0F, 0});
  REQUIRE(scene.cities().size() == 1U);
  REQUIRE(scene.obstacles().size() == 1U);
}

TEST_CASE("segment aabb and visibility") {
  const City a{0, 0.0F, 0.0F, 0.0F, 0.0F};
  const City b{1, 10.0F, 0.0F, 0.0F, 0.0F};
  const AABBObstacle obstacle{4.0F, -1.0F, -1.0F, 6.0F, 1.0F, 1.0F, 0};
  REQUIRE(segment_intersects_aabb(a, b, obstacle));

  GeometryScene clear_scene;
  clear_scene.add_city(a);
  clear_scene.add_city(b);
  REQUIRE(cpu_visible(clear_scene, 0, 1));

  clear_scene.add_obstacle(obstacle);
  REQUIRE_FALSE(cpu_visible(clear_scene, 0, 1));
}

