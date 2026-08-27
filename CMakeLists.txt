cmake_minimum_required(VERSION 3.24)

project(rt_constraint_optimizer LANGUAGES CXX)

option(RTCO_BUILD_TESTS "Build unit tests" ON)
option(RTCO_BUILD_EXAMPLES "Build example programs" ON)
option(RTCO_BUILD_BENCHMARKS "Build benchmark programs" ON)
option(RTCO_ENABLE_CUDA "Enable CUDA components when a CUDA compiler is available" ON)
option(RTCO_ENABLE_OPTIX "Enable OptiX components when the OptiX SDK is available" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(compiler_warnings)
include(cuda_arch)
include(optix_device_programs)

set(RTCO_CUDA_ARCHITECTURES_USER_PROVIDED OFF)
if(DEFINED CMAKE_CUDA_ARCHITECTURES)
  set(RTCO_CUDA_ARCHITECTURES_USER_PROVIDED ON)
endif()

set(RTCO_CUDA_DISABLE_REASON "")
set(RTCO_OPTIX_DISABLE_REASON "")
set(RTCO_SELECTED_CUDA_ARCHITECTURES "")
set(RTCO_SELECTED_CUDA_ARCHITECTURES_SOURCE "")
set(RTCO_OPTIX_DEVICE_PROGRAM_FORMAT "")
set(RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS "")

set(RTCO_HAS_CUDA OFF)
if(RTCO_ENABLE_CUDA)
  include(CheckLanguage)
  check_language(CUDA)
  if(CMAKE_CUDA_COMPILER)
    enable_language(CUDA)
    set(CMAKE_CUDA_STANDARD 20)
    set(CMAKE_CUDA_STANDARD_REQUIRED ON)
    set(CMAKE_CUDA_EXTENSIONS OFF)
    find_package(CUDAToolkit QUIET)
    if(CUDAToolkit_FOUND)
      set(RTCO_HAS_CUDA ON)
      rtco_configure_cuda_architectures(${RTCO_CUDA_ARCHITECTURES_USER_PROVIDED})
    else()
      set(RTCO_CUDA_DISABLE_REASON "CUDAToolkit was not found")
      message(WARNING "CUDA compiler found but CUDAToolkit was not found; CUDA targets are disabled.")
    endif()
  else()
    set(RTCO_CUDA_DISABLE_REASON "CUDA compiler was not found")
    message(STATUS "CUDA compiler not found; building CPU-only scaffold.")
  endif()
else()
  set(RTCO_CUDA_DISABLE_REASON "RTCO_ENABLE_CUDA=OFF")
endif()

set(RTCO_HAS_OPTIX OFF)
if(RTCO_ENABLE_OPTIX AND RTCO_HAS_CUDA)
  find_package(OptiX QUIET)
  if(OptiX_FOUND)
    set(RTCO_HAS_OPTIX ON)
  else()
    set(RTCO_OPTIX_DISABLE_REASON "OptiX SDK was not found")
    message(STATUS "OptiX SDK not found; OptiX targets are disabled.")
  endif()
elseif(NOT RTCO_ENABLE_OPTIX)
  set(RTCO_OPTIX_DISABLE_REASON "RTCO_ENABLE_OPTIX=OFF")
else()
  set(RTCO_OPTIX_DISABLE_REASON "CUDA targets are disabled")
endif()

add_library(rtco_core
  src/core/bitmask.cpp
  src/core/cost_matrix.cpp
  src/core/candidate_table.cpp
  src/core/problem_instance.cpp
  src/core/instance_generator.cpp
  src/circuit/transition_circuit.cpp
  src/circuit/bitmask_circuit.cpp
  src/geometry/geometry_scene.cpp
  src/geometry/geometry_builder.cpp
  src/geometry/embedding.cpp
  src/geometry/feasibility_oracle.cpp
  src/solver/cpu_bruteforce_tsp.cpp
  src/solver/cpu_beam_search.cpp
  src/solver/tour_utils.cpp
  src/solver/nearest_neighbor.cpp
  src/solver/greedy_insertion.cpp
  src/solver/two_opt.cpp
  src/solver/random_restart_two_opt.cpp
  src/solver/simulated_annealing.cpp
)
add_library(rtco::core ALIAS rtco_core)
target_include_directories(rtco_core PUBLIC include)
rtco_apply_warnings(rtco_core)

if(RTCO_HAS_CUDA)
  add_library(rtco_cuda
    src/cuda/reduction.cu
    src/cuda/gpu_candidates.cu
    src/cuda/device_buffer.cu
    src/cuda/cuda_feasibility_oracle.cu
    src/solver/gpu_search_stub.cu
  )
  add_library(rtco::cuda ALIAS rtco_cuda)
  target_include_directories(rtco_cuda PUBLIC include)
  target_link_libraries(rtco_cuda PUBLIC rtco::core CUDA::cudart)
  target_compile_definitions(rtco_cuda PUBLIC RTCO_HAS_CUDA=1)
  rtco_apply_warnings(rtco_cuda)
endif()

if(RTCO_HAS_OPTIX)
  add_library(rtco_optix
    src/optix/optix_context.cpp
    src/optix/optix_pipeline.cpp
    src/optix/optix_sbt.cpp
    src/optix/optix_geometry.cpp
    src/optix/optix_feasibility_oracle.cpp
  )
  add_library(rtco::optix ALIAS rtco_optix)
  target_include_directories(rtco_optix PUBLIC include)
  target_link_libraries(rtco_optix PUBLIC rtco::core CUDA::cudart OptiX::OptiX)
  target_compile_definitions(rtco_optix PUBLIC RTCO_HAS_CUDA=1 RTCO_HAS_OPTIX=1)
  rtco_apply_warnings(rtco_optix)
  rtco_add_optix_device_programs(rtco_optix RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS
    "${CMAKE_CURRENT_SOURCE_DIR}/optix_kernels/visibility_raygen.cu"
    "${CMAKE_CURRENT_SOURCE_DIR}/optix_kernels/visibility_miss.cu"
    "${CMAKE_CURRENT_SOURCE_DIR}/optix_kernels/visibility_closesthit.cu"
    "${CMAKE_CURRENT_SOURCE_DIR}/optix_kernels/visibility_intersection.cu")
  list(GET RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS 0 RTCO_OPTIX_VISIBILITY_RAYGEN_PATH)
  list(GET RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS 1 RTCO_OPTIX_VISIBILITY_MISS_PATH)
  list(GET RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS 2 RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH)
  list(GET RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS 3 RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH)
  target_compile_definitions(rtco_optix PRIVATE
    RTCO_OPTIX_VISIBILITY_RAYGEN_PATH="${RTCO_OPTIX_VISIBILITY_RAYGEN_PATH}"
    RTCO_OPTIX_VISIBILITY_MISS_PATH="${RTCO_OPTIX_VISIBILITY_MISS_PATH}"
    RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH="${RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH}"
    RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH="${RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH}")
endif()

message(STATUS "")
message(STATUS "rt_constraint_optimizer configuration summary:")
message(STATUS "  CUDA requested: ${RTCO_ENABLE_CUDA}")
message(STATUS "  CUDA enabled: ${RTCO_HAS_CUDA}")
if(RTCO_HAS_CUDA)
  message(STATUS "  CUDA compiler: ${CMAKE_CUDA_COMPILER}")
  message(STATUS "  CUDA compiler version: ${CMAKE_CUDA_COMPILER_VERSION}")
  message(STATUS "  CUDA toolkit include dirs: ${CUDAToolkit_INCLUDE_DIRS}")
  message(STATUS "  CUDA architectures: ${RTCO_SELECTED_CUDA_ARCHITECTURES} (${RTCO_SELECTED_CUDA_ARCHITECTURES_SOURCE})")
else()
  message(STATUS "  CUDA disabled reason: ${RTCO_CUDA_DISABLE_REASON}")
endif()
message(STATUS "  OptiX requested: ${RTCO_ENABLE_OPTIX}")
message(STATUS "  OptiX enabled: ${RTCO_HAS_OPTIX}")
if(RTCO_HAS_OPTIX)
  message(STATUS "  OptiX include dir: ${OptiX_INCLUDE_DIR}")
  message(STATUS "  OptiX version: ${OptiX_VERSION}")
  message(STATUS "  OptiX device program format: ${RTCO_OPTIX_DEVICE_PROGRAM_FORMAT}")
  foreach(_rtco_optix_output IN LISTS RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS)
    message(STATUS "  OptiX device program output: ${_rtco_optix_output}")
  endforeach()
else()
  message(STATUS "  OptiX disabled reason: ${RTCO_OPTIX_DISABLE_REASON}")
endif()
message(STATUS "")

if(RTCO_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(RTCO_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

if(RTCO_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()
