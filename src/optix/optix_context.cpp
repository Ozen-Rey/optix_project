#include "rtco/optix/optix_context.hpp"

namespace rtco {

OptixContext::OptixContext() {
  // Checkpoint 1 only verifies build-time CUDA/OptiX plumbing. A real OptiX
  // device context is intentionally left unimplemented.
  initialized_ = false;
}

bool OptixContext::initialized() const noexcept {
  return initialized_;
}

} // namespace rtco
