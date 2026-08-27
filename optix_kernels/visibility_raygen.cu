#include <optix.h>
#include <optix_device.h>

#include "rtco/optix/optix_params.hpp"
#include "rtco/geometry/segment_aabb.hpp"

extern "C" {
__constant__ rtco::OptixParams params;
}

extern "C" __global__ void __raygen__visibility() {
  const unsigned int launch_id = optixGetLaunchIndex().x;
  if (launch_id >= params.query_count) {
    return;
  }

  const rtco::Vec3f origin{params.origin_x[launch_id], params.origin_y[launch_id], params.origin_z[launch_id]};
  const rtco::Vec3f destination{
      params.destination_x[launch_id], params.destination_y[launch_id], params.destination_z[launch_id]};
  const float3 ray_origin = make_float3(origin.x, origin.y, origin.z);
  const float3 delta = make_float3(destination.x - origin.x,
                                   destination.y - origin.y,
                                   destination.z - origin.z);
  const float distance = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);

  if (params.obstacle_count == 0U) {
    params.visibility_results[launch_id] = 1U;
    return;
  }

  if (distance < params.epsilon) {
    unsigned int visible = 1U;
    for (unsigned int obstacle = 0; obstacle < params.obstacle_count; ++obstacle) {
      if (rtco::point_inside_aabb(origin, params.obstacles[obstacle], params.epsilon)) {
        visible = 0U;
        break;
      }
    }
    params.visibility_results[launch_id] = static_cast<unsigned char>(visible);
    return;
  }

  const float inv_distance = 1.0F / distance;
  const float3 ray_direction = make_float3(delta.x * inv_distance, delta.y * inv_distance, delta.z * inv_distance);

  unsigned int visible = 1U;
  optixTrace(params.traversable,
             ray_origin,
             ray_direction,
             0.0F,
             distance,
             0.0F,
             OptixVisibilityMask(255),
             OPTIX_RAY_FLAG_DISABLE_ANYHIT | OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT,
             0,
             1,
             0,
             visible);
  params.visibility_results[launch_id] = static_cast<unsigned char>(visible);
}
