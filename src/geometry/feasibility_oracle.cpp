#include "rtco/geometry/feasibility_oracle.hpp"

#include <cassert>
#include <chrono>
#include <stdexcept>

namespace rtco {

namespace {

std::uint64_t elapsed_us(std::chrono::steady_clock::time_point begin) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - begin).count());
}

} // namespace

void SegmentQueryStorage::clear() noexcept {
  origin_x_.clear();
  origin_y_.clear();
  origin_z_.clear();
  destination_x_.clear();
  destination_y_.clear();
  destination_z_.clear();
}

void SegmentQueryStorage::reserve(std::size_t count) {
  origin_x_.reserve(count);
  origin_y_.reserve(count);
  origin_z_.reserve(count);
  destination_x_.reserve(count);
  destination_y_.reserve(count);
  destination_z_.reserve(count);
}

void SegmentQueryStorage::push(Vec3f origin, Vec3f destination) {
  origin_x_.push_back(origin.x);
  origin_y_.push_back(origin.y);
  origin_z_.push_back(origin.z);
  destination_x_.push_back(destination.x);
  destination_y_.push_back(destination.y);
  destination_z_.push_back(destination.z);
}

std::size_t SegmentQueryStorage::size() const noexcept {
  return origin_x_.size();
}

bool SegmentQueryStorage::empty() const noexcept {
  return origin_x_.empty();
}

SegmentQueryBatch SegmentQueryStorage::view() const noexcept {
  return SegmentQueryBatch{origin_x_.data(),
                           origin_y_.data(),
                           origin_z_.data(),
                           destination_x_.data(),
                           destination_y_.data(),
                           destination_z_.data(),
                           origin_x_.size()};
}

Vec3f SegmentQueryStorage::origin(std::size_t index) const {
  assert(index < size());
  return Vec3f{origin_x_[index], origin_y_[index], origin_z_[index]};
}

Vec3f SegmentQueryStorage::destination(std::size_t index) const {
  assert(index < size());
  return Vec3f{destination_x_[index], destination_y_[index], destination_z_[index]};
}

void validate_segment_query_batch(const SegmentQueryBatch& queries, const VisibilityResult* results) {
  if (queries.empty()) {
    return;
  }
  if (results == nullptr || queries.origin_x == nullptr || queries.origin_y == nullptr ||
      queries.origin_z == nullptr || queries.destination_x == nullptr || queries.destination_y == nullptr ||
      queries.destination_z == nullptr) {
    throw std::invalid_argument("SegmentQueryBatch contains null buffers for a non-empty batch.");
  }
}

void evaluate_visibility_cpu(
    const std::vector<AABBObstacle>& obstacles,
    const SegmentQueryBatch& queries,
    VisibilityResult* results) {
  validate_segment_query_batch(queries, results);
  for (std::size_t query = 0; query < queries.count; ++query) {
    const Vec3f origin{queries.origin_x[query], queries.origin_y[query], queries.origin_z[query]};
    const Vec3f destination{
        queries.destination_x[query], queries.destination_y[query], queries.destination_z[query]};
    bool visible = true;
    for (const auto& obstacle : obstacles) {
      if (segment_intersects_aabb(origin, destination, obstacle)) {
        visible = false;
        break;
      }
    }
    results[query] = visible ? RTCO_VISIBLE : RTCO_OCCLUDED;
  }
}

const char* CpuFeasibilityOracle::name() const noexcept {
  return "cpu_linear";
}

bool CpuFeasibilityOracle::available() const noexcept {
  return true;
}

const char* CpuFeasibilityOracle::unavailable_reason() const noexcept {
  return "";
}

FeasibilityOracleStats CpuFeasibilityOracle::last_stats() const noexcept {
  return stats_;
}

void CpuFeasibilityOracle::set_scene(const GeometryScene& scene) {
  const auto begin = std::chrono::steady_clock::now();
  obstacles_ = scene.obstacles();
  stats_.scene_upload_us = elapsed_us(begin);
  stats_.gas_build_us = 0;
  stats_.allocated_bytes = obstacles_.size() * sizeof(AABBObstacle);
}

void CpuFeasibilityOracle::evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) {
  const auto begin = std::chrono::steady_clock::now();
  evaluate_visibility_cpu(obstacles_, queries, results);
  stats_.query_upload_us = 0;
  stats_.device_us = 0;
  stats_.result_download_us = 0;
  stats_.end_to_end_us = elapsed_us(begin);
}

const std::vector<AABBObstacle>& CpuFeasibilityOracle::obstacles() const noexcept {
  return obstacles_;
}

} // namespace rtco
