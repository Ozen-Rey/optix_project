#pragma once

#include <cuda_runtime.h>

#include <sstream>
#include <stdexcept>
#include <string>

namespace rtco {

class CudaError final : public std::runtime_error {
public:
  explicit CudaError(const std::string& message) : std::runtime_error(message) {}
};

inline void check_cuda(cudaError_t status, const char* expression, const char* file, int line) {
  if (status == cudaSuccess) {
    return;
  }

  std::ostringstream message;
  message << file << ':' << line << ": CUDA call failed: " << expression
          << " returned " << cudaGetErrorName(status) << " ("
          << cudaGetErrorString(status) << ')';
  throw CudaError(message.str());
}

inline void check_cuda_kernel_launch(const char* kernel_name, const char* file, int line) {
  check_cuda(cudaGetLastError(), kernel_name, file, line);
}

} // namespace rtco

#define RTCO_CUDA_CHECK(expression) \
  ::rtco::check_cuda((expression), #expression, __FILE__, __LINE__)

#define RTCO_CUDA_CHECK_KERNEL(kernel_name) \
  ::rtco::check_cuda_kernel_launch((kernel_name), __FILE__, __LINE__)
