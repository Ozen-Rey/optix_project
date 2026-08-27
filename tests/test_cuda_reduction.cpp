#include <catch2/catch_test_macros.hpp>

#if defined(RTCO_TEST_HAS_CUDA)
#include <cuda_runtime.h>

#include <cmath>
#include <limits>
#include <vector>

#include "rtco/cuda/reduction.hpp"

namespace {

float reduce_case(const std::vector<float>& input) {
  float* d_input = nullptr;
  float* d_output = nullptr;
  cudaMalloc(&d_output, sizeof(float));
  if (!input.empty()) {
    cudaMalloc(&d_input, input.size() * sizeof(float));
    cudaMemcpy(d_input, input.data(), input.size() * sizeof(float), cudaMemcpyHostToDevice);
  }
  rtco::reduce_min_distance_cuda(d_input, d_output, input.size());
  cudaDeviceSynchronize();
  float output = 0.0F;
  cudaMemcpy(&output, d_output, sizeof(float), cudaMemcpyDeviceToHost);
  cudaFree(d_input);
  cudaFree(d_output);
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
#endif

