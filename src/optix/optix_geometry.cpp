#include "rtco/optix/optix_geometry.hpp"

namespace rtco {

std::uint32_t OptixGeometry::primitive_count() const noexcept {
  return primitive_count_;
}

void OptixGeometry::set_primitive_count(std::uint32_t count) noexcept {
  primitive_count_ = count;
}

} // namespace rtco

