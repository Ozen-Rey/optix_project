#include <catch2/catch_test_macros.hpp>

#if defined(RTCO_TEST_HAS_CUDA)
#include <cuda_runtime.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "rtco/cuda/cuda_error.hpp"
#include "rtco/cuda/device_buffer.hpp"
#include "rtco/cuda/reduction.hpp"

namespace {

float reduce_case(const std::vector<float>& input) {
  rtco::DeviceBuffer d_input(input.size() * sizeof(float));
  rtco::DeviceBuffer d_output(sizeof(float));
  if (!input.empty()) {
    RTCO_CUDA_CHECK(cudaMemcpy(d_input.data(), input.data(), input.size() * sizeof(float), cudaMemcpyHostToDevice));
  }

  rtco::reduce_min_distance_cuda(static_cast<const float*>(d_input.data()),
                                 static_cast<float*>(d_output.data()),
                                 input.size());
  RTCO_CUDA_CHECK(cudaDeviceSynchronize());

  float output = 0.0F;
  RTCO_CUDA_CHECK(cudaMemcpy(&output, d_output.data(), sizeof(float), cudaMemcpyDeviceToHost));
  return output;
}

} // namespace

TEST_CASE("cuda reduction handles finite infinity non power of two single and empty") {
  const auto inf = std::numeric_limits<float>::infinity();
  REQUIRE(reduce_case({4.0F, 2.0F, 9.0F}) == Catch::Approx(2.0));
  REQUIRE(reduce_case({inf, 7.0F, inf, 3.0F, 4.0F}) == Catch::Approx(3.0));
  REQUIRE(std::isinf(reduce_case({inf, inf})));
  REQUIRE(reduce_case({5.0F}) == Catch::Approx(5.0));
  REQUIRE(std::isinf(reduce_case({})));
}

TEST_CASE("cuda reduction is race free across multiple reduction passes") {
  constexpr std::size_t count = 300113U;
  constexpr std::size_t known_min_index = 271003U;
  constexpr float known_min = -17.5F;
  std::vector<float> input(count, std::numeric_limits<float>::infinity());

  for (std::size_t i = 0; i < input.size(); ++i) {
    input[i] = 10000.0F + static_cast<float>((i * 37U) % 8191U);
  }
  input[known_min_index] = known_min;

  for (int repeat = 0; repeat < 12; ++repeat) {
    REQUIRE(reduce_case(input) == Catch::Approx(known_min));
  }
}
#endif
