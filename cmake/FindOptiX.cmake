find_path(OptiX_INCLUDE_DIR
  NAMES optix.h
  HINTS
    "$ENV{OPTIX_ROOT}/include"
    "$ENV{OptiX_ROOT}/include"
    "$ENV{OPTIX_SDK_PATH}/include"
    "C:/ProgramData/NVIDIA Corporation/OptiX SDK 8.0.0/include"
    "C:/ProgramData/NVIDIA Corporation/OptiX SDK 7.7.0/include"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(OptiX DEFAULT_MSG OptiX_INCLUDE_DIR)

if(OptiX_FOUND)
  set(OptiX_INCLUDE_DIRS "${OptiX_INCLUDE_DIR}")
endif()

