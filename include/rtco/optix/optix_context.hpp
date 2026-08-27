#pragma once

#include <string>

#if defined(RTCO_HAS_OPTIX)
#include <optix.h>
#endif

namespace rtco {

class OptixContext {
public:
  OptixContext();
  ~OptixContext();

  OptixContext(const OptixContext&) = delete;
  OptixContext& operator=(const OptixContext&) = delete;
  OptixContext(OptixContext&& other) noexcept;
  OptixContext& operator=(OptixContext&& other) noexcept;

  [[nodiscard]] bool initialized() const noexcept;
  [[nodiscard]] const char* error() const noexcept;

#if defined(RTCO_HAS_OPTIX)
  [[nodiscard]] OptixDeviceContext handle() const noexcept;
#endif

private:
#if defined(RTCO_HAS_OPTIX)
  OptixDeviceContext context_ = nullptr;
#endif
  std::string error_;
  bool initialized_ = false;
};

} // namespace rtco
