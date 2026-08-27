#include "rtco/cuda/cuda_feasibility_oracle.hpp"

#include <cuda_runtime.h>

#include "rtco/cuda/cuda_error.hpp"
#include "rtco/geometry/segment_aabb.hpp"

#include <chrono>
#include <sstream>
#include <stdexcept>

namespace rtco {

namespace {

std::uint64_t elapsed_us(std::chrono::steady_clock::time_point begin) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - begin).count());
}

__global__ void visibility_linear_kernel(
    const AABBObstacle* obstacles,
    std::size_t obstacle_count,
    const float* origin_x,
    const float* origin_y,
    const float* origin_z,
    const float* destination_x,
    const float* destination_y,
    const float* destination_z,
    std::size_t query_count,
    VisibilityResult* results) {
  const auto query = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (query >= query_count) {
    return;
  }

  const Vec3f origin{origin_x[query], origin_y[query], origin_z[query]};
  const Vec3f destination{destination_x[query], destination_y[query], destination_z[query]};
  bool visible = true;
  for (std::size_t obstacle_index = 0; obstacle_index < obstacle_count; ++obstacle_index) {
    if (segment_intersects_aabb(origin, destination, obstacles[obstacle_index])) {
      visible = false;
      break;
    }
  }
  results[query] = visible ? RTCO_VISIBLE : RTCO_OCCLUDED;
}

std::uint64_t event_elapsed_us(cudaEvent_t begin, cudaEvent_t end) {
  float ms = 0.0F;
  RTCO_CUDA_CHECK(cudaEventElapsedTime(&ms, begin, end));
  return static_cast<std::uint64_t>(ms * 1000.0F);
}

class ScopedCudaEvent {
public:
  ScopedCudaEvent() {
    RTCO_CUDA_CHECK(cudaEventCreate(&event_));
  }

  ~ScopedCudaEvent() {
    if (event_ != nullptr) {
      (void)cudaEventDestroy(event_);
    }
  }

  ScopedCudaEvent(const ScopedCudaEvent&) = delete;
  ScopedCudaEvent& operator=(const ScopedCudaEvent&) = delete;

  [[nodiscard]] cudaEvent_t get() const noexcept {
    return event_;
  }

private:
  cudaEvent_t event_ = nullptr;
};

} // namespace

CudaLinearFeasibilityOracle::CudaLinearFeasibilityOracle() {
  int device_count = 0;
  const auto status = cudaGetDeviceCount(&device_count);
  if (status == cudaSuccess && device_count > 0) {
    available_ = true;
    return;
  }

  available_ = false;
  std::ostringstream message;
  if (status == cudaSuccess) {
    message << "no CUDA devices are visible";
  } else {
    message << "cudaGetDeviceCount failed with " << cudaGetErrorName(status)
            << " (" << cudaGetErrorString(status) << ')';
  }
  unavailable_reason_ = message.str();
}

const char* CudaLinearFeasibilityOracle::name() const noexcept {
  return "cuda_linear";
}

bool CudaLinearFeasibilityOracle::available() const noexcept {
  return available_;
}

const char* CudaLinearFeasibilityOracle::unavailable_reason() const noexcept {
  return unavailable_reason_.c_str();
}

FeasibilityOracleStats CudaLinearFeasibilityOracle::last_stats() const noexcept {
  return stats_;
}

void CudaLinearFeasibilityOracle::ensure_available() const {
  if (!available_) {
    throw CudaError(std::string("CUDA linear feasibility oracle is unavailable: ") + unavailable_reason_);
  }
}

void CudaLinearFeasibilityOracle::set_scene(const GeometryScene& scene) {
  ensure_available();
  const auto begin = std::chrono::steady_clock::now();
  obstacles_ = scene.obstacles();
  const auto bytes = obstacles_.size() * sizeof(AABBObstacle);
  if (bytes > 0U) {
    if (obstacles_.size() > obstacle_capacity_) {
      device_obstacles_.reserve(bytes);
      obstacle_capacity_ = obstacles_.size();
    }
    RTCO_CUDA_CHECK(cudaMemcpy(device_obstacles_.data(), obstacles_.data(), bytes, cudaMemcpyHostToDevice));
  }
  stats_.scene_upload_us = elapsed_us(begin);
  stats_.gas_build_us = 0;
  stats_.allocated_bytes = device_obstacles_.size_bytes() + origin_x_.size_bytes() +
                           origin_y_.size_bytes() + origin_z_.size_bytes() +
                           destination_x_.size_bytes() + destination_y_.size_bytes() +
                           destination_z_.size_bytes() + visibility_results_.size_bytes();
}

void CudaLinearFeasibilityOracle::ensure_query_capacity(std::size_t count) {
  if (count <= query_capacity_) {
    return;
  }

  const auto float_bytes = count * sizeof(float);
  origin_x_.reserve(float_bytes);
  origin_y_.reserve(float_bytes);
  origin_z_.reserve(float_bytes);
  destination_x_.reserve(float_bytes);
  destination_y_.reserve(float_bytes);
  destination_z_.reserve(float_bytes);
  visibility_results_.reserve(count * sizeof(VisibilityResult));
  query_capacity_ = count;
}

void CudaLinearFeasibilityOracle::evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) {
  ensure_available();
  validate_segment_query_batch(queries, results);
  if (queries.empty()) {
    stats_.query_upload_us = 0;
    stats_.device_us = 0;
    stats_.result_download_us = 0;
    stats_.end_to_end_us = 0;
    return;
  }

  const auto end_to_end_begin = std::chrono::steady_clock::now();
  ensure_query_capacity(queries.count);

  const auto upload_begin = std::chrono::steady_clock::now();
  const auto float_bytes = queries.count * sizeof(float);
  RTCO_CUDA_CHECK(cudaMemcpy(origin_x_.data(), queries.origin_x, float_bytes, cudaMemcpyHostToDevice));
  RTCO_CUDA_CHECK(cudaMemcpy(origin_y_.data(), queries.origin_y, float_bytes, cudaMemcpyHostToDevice));
  RTCO_CUDA_CHECK(cudaMemcpy(origin_z_.data(), queries.origin_z, float_bytes, cudaMemcpyHostToDevice));
  RTCO_CUDA_CHECK(cudaMemcpy(destination_x_.data(), queries.destination_x, float_bytes, cudaMemcpyHostToDevice));
  RTCO_CUDA_CHECK(cudaMemcpy(destination_y_.data(), queries.destination_y, float_bytes, cudaMemcpyHostToDevice));
  RTCO_CUDA_CHECK(cudaMemcpy(destination_z_.data(), queries.destination_z, float_bytes, cudaMemcpyHostToDevice));
  stats_.query_upload_us = elapsed_us(upload_begin);

  ScopedCudaEvent device_begin;
  ScopedCudaEvent device_end;
  RTCO_CUDA_CHECK(cudaEventRecord(device_begin.get()));
  constexpr int threads = 256;
  const auto blocks = static_cast<int>((queries.count + threads - 1U) / threads);
  visibility_linear_kernel<<<blocks, threads>>>(
      static_cast<const AABBObstacle*>(device_obstacles_.data()),
      obstacles_.size(),
      static_cast<const float*>(origin_x_.data()),
      static_cast<const float*>(origin_y_.data()),
      static_cast<const float*>(origin_z_.data()),
      static_cast<const float*>(destination_x_.data()),
      static_cast<const float*>(destination_y_.data()),
      static_cast<const float*>(destination_z_.data()),
      queries.count,
      static_cast<VisibilityResult*>(visibility_results_.data()));
  RTCO_CUDA_CHECK_KERNEL("visibility_linear_kernel");
  RTCO_CUDA_CHECK(cudaEventRecord(device_end.get()));
  RTCO_CUDA_CHECK(cudaEventSynchronize(device_end.get()));
  stats_.device_us = event_elapsed_us(device_begin.get(), device_end.get());

  const auto download_begin = std::chrono::steady_clock::now();
  RTCO_CUDA_CHECK(cudaMemcpy(
      results, visibility_results_.data(), queries.count * sizeof(VisibilityResult), cudaMemcpyDeviceToHost));
  stats_.result_download_us = elapsed_us(download_begin);
  stats_.end_to_end_us = elapsed_us(end_to_end_begin);
  stats_.allocated_bytes = device_obstacles_.size_bytes() + origin_x_.size_bytes() +
                           origin_y_.size_bytes() + origin_z_.size_bytes() +
                           destination_x_.size_bytes() + destination_y_.size_bytes() +
                           destination_z_.size_bytes() + visibility_results_.size_bytes();
}

} // namespace rtco
