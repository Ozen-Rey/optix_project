#pragma once

#include <cstdint>
#include <vector>

#include "rtco/core/cost_matrix.hpp"
#include "rtco/geometry/city.hpp"

namespace rtco {

class Embedding {
public:
  virtual std::vector<City> embed(const CostMatrix& costs) = 0;
  virtual ~Embedding() = default;
};

class RandomEmbedding final : public Embedding {
public:
  explicit RandomEmbedding(std::uint32_t seed = 1, float extent = 100.0F);
  std::vector<City> embed(const CostMatrix& costs) override;

private:
  std::uint32_t seed_ = 1;
  float extent_ = 100.0F;
};

class CircleEmbedding final : public Embedding {
public:
  explicit CircleEmbedding(float radius = 50.0F);
  std::vector<City> embed(const CostMatrix& costs) override;

private:
  float radius_ = 50.0F;
};

} // namespace rtco

