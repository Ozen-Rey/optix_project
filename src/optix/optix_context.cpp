#include "rtco/optix/optix_context.hpp"

#if defined(RTCO_HAS_OPTIX)
#include <cuda_runtime.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>

#include "rtco/cuda/cuda_error.hpp"
#include "rtco/optix/optix_error.hpp"

#include <utility>
#endif

namespace rtco {

OptixContext::OptixContext() {
#if defined(RTCO_HAS_OPTIX)
  try {
    RTCO_CUDA_CHECK(cudaFree(nullptr));
    RTCO_OPTIX_CHECK(optixInit());

    OptixDeviceContextOptions options{};
    options.logCallbackLevel = 2;
    RTCO_OPTIX_CHECK(optixDeviceContextCreate(nullptr, &options, &context_));
    initialized_ = context_ != nullptr;
  } catch (const std::exception& ex) {
    error_ = ex.what();
    initialized_ = false;
    context_ = nullptr;
  }
#else
  initialized_ = false;
  error_ = "OptiX support was not compiled into this build.";
#endif
}

OptixContext::~OptixContext() {
#if defined(RTCO_HAS_OPTIX)
  if (context_ != nullptr) {
    (void)optixDeviceContextDestroy(context_);
    context_ = nullptr;
  }
#endif
}

OptixContext::OptixContext(OptixContext&& other) noexcept
    :
#if defined(RTCO_HAS_OPTIX)
      context_(std::exchange(other.context_, nullptr)),
#endif
      error_(std::move(other.error_)),
      initialized_(std::exchange(other.initialized_, false)) {
}

OptixContext& OptixContext::operator=(OptixContext&& other) noexcept {
  if (this != &other) {
#if defined(RTCO_HAS_OPTIX)
    if (context_ != nullptr) {
      (void)optixDeviceContextDestroy(context_);
    }
    context_ = std::exchange(other.context_, nullptr);
#endif
    error_ = std::move(other.error_);
    initialized_ = std::exchange(other.initialized_, false);
  }
  return *this;
}

bool OptixContext::initialized() const noexcept {
  return initialized_;
}

const char* OptixContext::error() const noexcept {
  return error_.c_str();
}

#if defined(RTCO_HAS_OPTIX)
OptixDeviceContext OptixContext::handle() const noexcept {
  return context_;
}
#endif

} // namespace rtco
