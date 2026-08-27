#include "rtco/optix/optix_context.hpp"

#if defined(RTCO_HAS_OPTIX)
#include <optix.h>
#endif

namespace rtco {

OptixContext::OptixContext() {
#if defined(RTCO_HAS_OPTIX)
  initialized_ = optixInit() == OPTIX_SUCCESS;
#else
  initialized_ = false;
#endif
}

bool OptixContext::initialized() const noexcept {
  return initialized_;
}

} // namespace rtco

