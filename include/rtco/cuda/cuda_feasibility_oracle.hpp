#pragma once

#include <string>
#include <vector>

#include "rtco/cuda/device_buffer.hpp"
#include "rtco/geometry/feasibility_oracle.hpp"

namespace rtco {

class CudaLinearFeasibilityOracle final : public FeasibilityOracle {
public:
  CudaLinearFeasibilityOracle();

  [[nodiscard]] const char* name() const noexcept override;
  [[nodiscard]] bool available() const noexcept override;
  [[nodiscard]] const char* unavailable_reason() const noexcept override;
  [[nodiscard]] FeasibilityOracleStats last_stats() const noexcept override;

  void set_scene(const GeometryScene& scene) override;
  void evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) override;

private:
  void ensure_available() const;
  void ensure_query_capacity(std::size_t count);

  bool available_ = false;
  std::string unavailable_reason_;
  std::vector<AABBObstacle> obstacles_;
  DeviceBuffer device_obstacles_;
  DeviceBuffer origin_x_;
  DeviceBuffer origin_y_;
  DeviceBuffer origin_z_;
  DeviceBuffer destination_x_;
  DeviceBuffer destination_y_;
  DeviceBuffer destination_z_;
  DeviceBuffer visibility_results_;
  std::size_t obstacle_capacity_ = 0;
  std::size_t query_capacity_ = 0;
  FeasibilityOracleStats stats_;
};

} // namespace rtco
