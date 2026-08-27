#include "rtco/cuda/reduction.hpp"

#include <cuda_runtime.h>

#include "rtco/cuda/cuda_error.hpp"
#include "rtco/cuda/device_buffer.hpp"

#include <limits>
#include <utility>

namespace rtco {
namespace {

__global__ void reduce_min_kernel(const float* values, float* block_best, std::size_t count) {
  extern __shared__ float shared[];
  const auto tid = threadIdx.x;
  const auto global = static_cast<std::size_t>(blockIdx.x) * blockDim.x * 2U + threadIdx.x;

  float best = std::numeric_limits<float>::infinity();
  if (global < count) {
    best = values[global];
  }
  if (global + blockDim.x < count) {
    best = fminf(best, values[global + blockDim.x]);
  }

  shared[tid] = best;
  __syncthreads();

  for (unsigned int stride = blockDim.x / 2U; stride > 0U; stride >>= 1U) {
    if (tid < stride) {
      shared[tid] = fminf(shared[tid], shared[tid + stride]);
    }
    __syncthreads();
  }

  if (tid == 0U) {
    block_best[blockIdx.x] = shared[0];
  }
}

} // namespace

void reduce_min_distance_cuda(const float* device_candidates, float* device_output, std::size_t count) {
  if (count == 0U) {
    const float inf = std::numeric_limits<float>::infinity();
    RTCO_CUDA_CHECK(cudaMemcpy(device_output, &inf, sizeof(float), cudaMemcpyHostToDevice));
    return;
  }

  constexpr int threads = 256;
  auto blocks = static_cast<int>((count + (threads * 2U - 1U)) / (threads * 2U));

  DeviceBuffer ping(static_cast<std::size_t>(blocks) * sizeof(float));
  DeviceBuffer pong(static_cast<std::size_t>(blocks) * sizeof(float));
  auto* input = static_cast<float*>(ping.data());
  auto* output = static_cast<float*>(pong.data());

  // Future PTX optimization point: candidate reduction can be specialized after
  // profiler evidence shows this generic block reduction is a bottleneck.
  reduce_min_kernel<<<blocks, threads, threads * sizeof(float)>>>(device_candidates, input, count);
  RTCO_CUDA_CHECK_KERNEL("reduce_min_kernel initial pass");

  std::size_t remaining = static_cast<std::size_t>(blocks);
  while (remaining > 1U) {
    blocks = static_cast<int>((remaining + (threads * 2U - 1U)) / (threads * 2U));
    reduce_min_kernel<<<blocks, threads, threads * sizeof(float)>>>(input, output, remaining);
    RTCO_CUDA_CHECK_KERNEL("reduce_min_kernel reduction pass");
    remaining = static_cast<std::size_t>(blocks);
    std::swap(input, output);
  }

  RTCO_CUDA_CHECK(cudaMemcpy(device_output, input, sizeof(float), cudaMemcpyDeviceToDevice));
}

} // namespace rtco
