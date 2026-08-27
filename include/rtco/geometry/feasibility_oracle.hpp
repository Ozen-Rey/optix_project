#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "rtco/geometry/geometry_scene.hpp"
#include "rtco/geometry/segment_aabb.hpp"

namespace rtco {

using VisibilityResult = std::uint8_t;

inline constexpr VisibilityResult RTCO_VISIBLE = 1U;
inline constexpr VisibilityResult RTCO_OCCLUDED = 0U;

struct SegmentQueryBatch {
  const float* origin_x = nullptr;
  const float* origin_y = nullptr;
  const float* origin_z = nullptr;
  const float* destination_x = nullptr;
  const float* destination_y = nullptr;
  const float* destination_z = nullptr;
  std::size_t count = 0;

  [[nodiscard]] bool empty() const noexcept {
    return count == 0U;
  }
};

class SegmentQueryStorage {
public:
  void clear() noexcept;
  void reserve(std::size_t count);
  void push(Vec3f origin, Vec3f destination);

  [[nodiscard]] std::size_t size() const noexcept;
  [[nodiscard]] bool empty() const noexcept;
  [[nodiscard]] SegmentQueryBatch view() const noexcept;
  [[nodiscard]] Vec3f origin(std::size_t index) const;
  [[nodiscard]] Vec3f destination(std::size_t index) const;

private:
  std::vector<float> origin_x_;
  std::vector<float> origin_y_;
  std::vector<float> origin_z_;
  std::vector<float> destination_x_;
  std::vector<float> destination_y_;
  std::vector<float> destination_z_;
};

struct FeasibilityOracleStats {
  std::uint64_t scene_upload_us = 0;
  std::uint64_t gas_build_us = 0;
  std::uint64_t query_upload_us = 0;
  std::uint64_t device_us = 0;
  std::uint64_t result_download_us = 0;
  std::uint64_t end_to_end_us = 0;
  std::uint64_t allocated_bytes = 0;
};

class FeasibilityOracle {
public:
  virtual ~FeasibilityOracle() = default;

  [[nodiscard]] virtual const char* name() const noexcept = 0;
  [[nodiscard]] virtual bool available() const noexcept = 0;
  [[nodiscard]] virtual const char* unavailable_reason() const noexcept = 0;
  [[nodiscard]] virtual FeasibilityOracleStats last_stats() const noexcept = 0;

  virtual void set_scene(const GeometryScene& scene) = 0;
  virtual void evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) = 0;
};

class CpuFeasibilityOracle final : public FeasibilityOracle {
public:
  [[nodiscard]] const char* name() const noexcept override;
  [[nodiscard]] bool available() const noexcept override;
  [[nodiscard]] const char* unavailable_reason() const noexcept override;
  [[nodiscard]] FeasibilityOracleStats last_stats() const noexcept override;

  void set_scene(const GeometryScene& scene) override;
  void evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) override;

  [[nodiscard]] const std::vector<AABBObstacle>& obstacles() const noexcept;

private:
  std::vector<AABBObstacle> obstacles_;
  FeasibilityOracleStats stats_;
};

void validate_segment_query_batch(const SegmentQueryBatch& queries, const VisibilityResult* results);
void evaluate_visibility_cpu(
    const std::vector<AABBObstacle>& obstacles,
    const SegmentQueryBatch& queries,
    VisibilityResult* results);

} // namespace rtco
