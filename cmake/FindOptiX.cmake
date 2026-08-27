set(_OptiX_ROOT_HINTS "")
foreach(_OptiX_ROOT_VAR OPTIX_ROOT OptiX_ROOT OPTIX_SDK_PATH)
  if(DEFINED ${_OptiX_ROOT_VAR})
    list(APPEND _OptiX_ROOT_HINTS "${${_OptiX_ROOT_VAR}}")
  endif()
  if(DEFINED ENV{${_OptiX_ROOT_VAR}})
    list(APPEND _OptiX_ROOT_HINTS "$ENV{${_OptiX_ROOT_VAR}}")
  endif()
endforeach()

list(APPEND _OptiX_ROOT_HINTS
  "C:/ProgramData/NVIDIA Corporation/OptiX SDK 9.1.0"
  "C:/ProgramData/NVIDIA Corporation/OptiX SDK 9.0.0"
  "C:/ProgramData/NVIDIA Corporation/OptiX SDK 8.0.0"
  "C:/ProgramData/NVIDIA Corporation/OptiX SDK 7.7.0"
  "C:/Program Files/NVIDIA Corporation/OptiX SDK 9.1.0"
  "C:/Program Files/NVIDIA Corporation/OptiX SDK 9.0.0"
  "C:/Program Files/NVIDIA Corporation/OptiX SDK 8.0.0"
  "C:/Program Files/NVIDIA Corporation/OptiX SDK 7.7.0")

find_path(OptiX_INCLUDE_DIR
  NAMES optix.h
  HINTS ${_OptiX_ROOT_HINTS}
  PATH_SUFFIXES include)

if(OptiX_INCLUDE_DIR AND EXISTS "${OptiX_INCLUDE_DIR}/optix.h")
  file(STRINGS "${OptiX_INCLUDE_DIR}/optix.h" _OptiX_VERSION_LINE
    REGEX "^[ \t]*#define[ \t]+OPTIX_VERSION[ \t]+[0-9]+")
  if(_OptiX_VERSION_LINE MATCHES "OPTIX_VERSION[ \t]+([0-9]+)")
    set(_OptiX_VERSION_NUMBER "${CMAKE_MATCH_1}")
    math(EXPR _OptiX_VERSION_MAJOR "${_OptiX_VERSION_NUMBER} / 10000")
    math(EXPR _OptiX_VERSION_MINOR "(${_OptiX_VERSION_NUMBER} / 100) % 100")
    math(EXPR _OptiX_VERSION_PATCH "${_OptiX_VERSION_NUMBER} % 100")
    set(OptiX_VERSION "${_OptiX_VERSION_MAJOR}.${_OptiX_VERSION_MINOR}.${_OptiX_VERSION_PATCH}")
  endif()
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(OptiX
  REQUIRED_VARS OptiX_INCLUDE_DIR
  VERSION_VAR OptiX_VERSION)

if(OptiX_FOUND)
  set(OptiX_INCLUDE_DIRS "${OptiX_INCLUDE_DIR}")
  if(NOT TARGET OptiX::OptiX)
    add_library(OptiX::OptiX INTERFACE IMPORTED)
    set_target_properties(OptiX::OptiX PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${OptiX_INCLUDE_DIR}")
  endif()
endif()

mark_as_advanced(OptiX_INCLUDE_DIR)
unset(_OptiX_ROOT_HINTS)
