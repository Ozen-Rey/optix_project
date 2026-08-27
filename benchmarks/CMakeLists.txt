foreach(bench
  bench_cpu_vs_cuda_candidates
  bench_cuda_vs_optix_visibility
  bench_heuristic_comparison
  bench_constraint_pruning)
  add_executable(${bench} ${bench}.cpp)
  target_link_libraries(${bench} PRIVATE rtco::core)
endforeach()

target_compile_definitions(bench_constraint_pruning
  PRIVATE RTCO_BENCHMARK_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_compile_definitions(bench_heuristic_comparison
  PRIVATE RTCO_BENCHMARK_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_compile_definitions(bench_cuda_vs_optix_visibility
  PRIVATE RTCO_BENCHMARK_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

if(TARGET rtco::cuda)
  target_link_libraries(bench_cpu_vs_cuda_candidates PRIVATE rtco::cuda)
  target_link_libraries(bench_cuda_vs_optix_visibility PRIVATE rtco::cuda)
  target_compile_definitions(bench_cuda_vs_optix_visibility PRIVATE RTCO_HAS_CUDA=1)
endif()

if(TARGET rtco::optix)
  target_link_libraries(bench_cuda_vs_optix_visibility PRIVATE rtco::optix)
  target_compile_definitions(bench_cuda_vs_optix_visibility PRIVATE RTCO_HAS_OPTIX=1)
  if(TARGET rtco_optix_device_programs)
    add_dependencies(bench_cuda_vs_optix_visibility rtco_optix_device_programs)
  endif()
endif()
