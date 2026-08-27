#include <iostream>

#include "rtco/circuit/bitmask_circuit.hpp"
#include "rtco/core/bitmask.hpp"
#include "rtco/core/state.hpp"
#include "rtco/geometry/geometry_scene.hpp"

int main() {
  rtco::GeometryScene scene;
  scene.add_city(rtco::City{0, 0.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(rtco::City{1, 10.0F, 0.0F, 0.0F, 0.0F});
  scene.add_city(rtco::City{2, 0.0F, 10.0F, 0.0F, 0.0F});
  scene.add_obstacle(rtco::AABBObstacle{4.0F, -1.0F, -1.0F, 6.0F, 1.0F, 1.0F, 0U});

  rtco::BitmaskCircuit circuit(3);
  circuit.set_allowed_edges(0, rtco::set_bit(rtco::set_bit(0U, 1U), 2U));

  const rtco::SearchState state{rtco::set_bit(0U, 0U), 0U, 0.0F, 0.0F, 0.0F};
  const auto enabled = circuit.evaluate(state);

  for (std::uint32_t node = 0; node < 3; ++node) {
    if (rtco::is_set(enabled, node)) {
      std::cout << "transition 0 -> " << node
                << " visible=" << rtco::cpu_visible(scene, 0, node) << '\n';
    }
  }
}

