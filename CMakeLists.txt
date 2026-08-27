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

set(RTCO_HAS_CUDA OFF)
if(RTCO_ENABLE_CUDA)
  include(CheckLanguage)
  check_language(CUDA)
  if(CMAKE_CUDA_COMPILER)
    enable_language(CUDA)
    find_package(CUDAToolkit QUIET)
    if(CUDAToolkit_FOUND)
      set(RTCO_HAS_CUDA ON)
      rtco_configure_cuda_architectures()
    else()
      message(WARNING "CUDA compiler found but CUDAToolkit was not found; CUDA targets are disabled.")
    endif()
  else()
    message(STATUS "CUDA compiler not found; building CPU-only scaffold.")
  endif()
endif()

set(RTCO_HAS_OPTIX OFF)
if(RTCO_ENABLE_OPTIX AND RTCO_HAS_CUDA)
  find_package(OptiX QUIET)
  if(OptiX_FOUND)
    set(RTCO_HAS_OPTIX ON)
  else()
    message(STATUS "OptiX SDK not found; OptiX targets are disabled.")
  endif()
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
  )
  add_library(rtco::optix ALIAS rtco_optix)
  target_include_directories(rtco_optix PUBLIC include ${OptiX_INCLUDE_DIR})
  target_link_libraries(rtco_optix PUBLIC rtco::core)
  target_compile_definitions(rtco_optix PUBLIC RTCO_HAS_OPTIX=1)
  rtco_apply_warnings(rtco_optix)
endif()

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
