#include <optix.h>
#include <optix_device.h>

#include "rtco/geometry/segment_aabb.hpp"
#include "rtco/optix/optix_params.hpp"

extern "C" {
__constant__ rtco::OptixParams params;
}

extern "C" __global__ void __intersection__visibility() {
  const unsigned int primitive_index = optixGetPrimitiveIndex();
  if (primitive_index >= params.obstacle_count) {
    return;
  }

  const float3 origin3 = optixGetObjectRayOrigin();
  const float3 direction3 = optixGetObjectRayDirection();
  const float tmax = optixGetRayTmax();
  const rtco::Vec3f origin{origin3.x, origin3.y, origin3.z};
  const rtco::Vec3f destination{
      origin3.x + direction3.x * tmax,
      origin3.y + direction3.y * tmax,
      origin3.z + direction3.z * tmax};

  if (rtco::segment_intersects_aabb(origin, destination, params.obstacles[primitive_index], params.epsilon)) {
    optixReportIntersection(0.0F, 0U);
  }
}
