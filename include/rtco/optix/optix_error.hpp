#pragma once

#include <optix.h>

#include <sstream>
#include <stdexcept>
#include <string>

namespace rtco {

class OptixError final : public std::runtime_error {
public:
  explicit OptixError(const std::string& message) : std::runtime_error(message) {}
};

inline void check_optix(OptixResult status, const char* expression, const char* file, int line) {
  if (status == OPTIX_SUCCESS) {
    return;
  }

  std::ostringstream message;
  message << file << ':' << line << ": OptiX call failed: " << expression
          << " returned " << optixGetErrorName(status) << " ("
          << optixGetErrorString(status) << ')';
  throw OptixError(message.str());
}

} // namespace rtco

#define RTCO_OPTIX_CHECK(expression) \
  ::rtco::check_optix((expression), #expression, __FILE__, __LINE__)
