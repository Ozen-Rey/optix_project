#include "rtco/geometry/embedding.hpp"

#include <cmath>
#include <numbers>
#include <random>

namespace rtco {

RandomEmbedding::RandomEmbedding(std::uint32_t seed, float extent) : seed_(seed), extent_(extent) {}

std::vector<City> RandomEmbedding::embed(const CostMatrix& costs) {
  std::mt19937 rng(seed_);
  std::uniform_real_distribution<float> dist(-extent_, extent_);
  std::vector<City> cities;
  cities.reserve(costs.size());
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    cities.push_back(City{i, dist(rng), dist(rng), 0.0F, 0.0F});
  }
  return cities;
}

CircleEmbedding::CircleEmbedding(float radius) : radius_(radius) {}

std::vector<City> CircleEmbedding::embed(const CostMatrix& costs) {
  std::vector<City> cities;
  cities.reserve(costs.size());
  if (costs.size() == 0U) {
    return cities;
  }
  for (std::uint32_t i = 0; i < costs.size(); ++i) {
    const float theta = 2.0F * std::numbers::pi_v<float> * static_cast<float>(i) /
                        static_cast<float>(costs.size());
    cities.push_back(City{i, radius_ * std::cos(theta), radius_ * std::sin(theta), 0.0F, 0.0F});
  }
  return cities;
}

} // namespace rtco

