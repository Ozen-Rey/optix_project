#pragma once

#include <memory>
#include <string>

#include "rtco/geometry/feasibility_oracle.hpp"

namespace rtco {

class OptixFeasibilityOracle final : public FeasibilityOracle {
public:
  OptixFeasibilityOracle();
  ~OptixFeasibilityOracle() override;

  OptixFeasibilityOracle(const OptixFeasibilityOracle&) = delete;
  OptixFeasibilityOracle& operator=(const OptixFeasibilityOracle&) = delete;
  OptixFeasibilityOracle(OptixFeasibilityOracle&&) noexcept;
  OptixFeasibilityOracle& operator=(OptixFeasibilityOracle&&) noexcept;

  [[nodiscard]] const char* name() const noexcept override;
  [[nodiscard]] bool available() const noexcept override;
  [[nodiscard]] const char* unavailable_reason() const noexcept override;
  [[nodiscard]] FeasibilityOracleStats last_stats() const noexcept override;

  void set_scene(const GeometryScene& scene) override;
  void evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) override;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace rtco
