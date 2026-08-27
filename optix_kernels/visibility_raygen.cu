#include <optix.h>
#include <optix_device.h>

#include "rtco/optix/optix_params.hpp"

extern "C" {
__constant__ rtco::OptixParams params;
}

extern "C" __global__ void __raygen__visibility() {
  const unsigned int launch_id = optixGetLaunchIndex().x;
  const unsigned int from = launch_id / params.k_neighbors;
  const unsigned int local = launch_id % params.k_neighbors;
  const rtco::Neighbor nb = params.topk_neighbors[launch_id];

  if (from >= params.num_cities || nb.node_id >= params.num_cities) {
    params.visibility_results[launch_id] = 0U;
    return;
  }

  const float4 a = params.city_pos[from];
  const float4 b = params.city_pos[nb.node_id];
  const float3 origin = make_float3(a.x, a.y, a.z);
  const float3 delta = make_float3(b.x - a.x, b.y - a.y, b.z - a.z);
  const float distance = length(delta);
  const float3 direction = delta / distance;

  unsigned int visible = 1U;
  optixTrace(params.traversable,
             origin,
             direction,
             0.0F,
             distance,
             0.0F,
             OptixVisibilityMask(255),
             OPTIX_RAY_FLAG_DISABLE_ANYHIT,
             0,
             1,
             0,
             visible);
  params.visibility_results[from * params.k_neighbors + local] = visible;
}

