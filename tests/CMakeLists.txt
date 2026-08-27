include(FetchContent)

FetchContent_Declare(
  Catch2
  SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/catch2_stub"
)
FetchContent_MakeAvailable(Catch2)

set(RTCO_TEST_SOURCES
  test_bitmask.cpp
  test_cost_matrix.cpp
  test_candidate_table.cpp
  test_bitmask_circuit.cpp
  test_geometry_scene.cpp
  test_cpu_bruteforce_tsp.cpp
  test_cpu_beam_search.cpp
  test_heuristics.cpp
  test_heuristic_benchmark_limits.cpp
  test_feasibility_oracle.cpp
)

if(TARGET rtco::cuda)
  list(APPEND RTCO_TEST_SOURCES test_cuda_reduction.cpp)
endif()

add_executable(rtco_tests ${RTCO_TEST_SOURCES})
target_link_libraries(rtco_tests PRIVATE rtco::core Catch2::Catch2WithMain)

if(TARGET rtco::cuda)
  target_link_libraries(rtco_tests PRIVATE rtco::cuda CUDA::cudart)
  target_compile_definitions(rtco_tests PRIVATE RTCO_TEST_HAS_CUDA=1)
endif()

if(TARGET rtco::optix)
  target_link_libraries(rtco_tests PRIVATE rtco::optix)
  target_compile_definitions(rtco_tests PRIVATE RTCO_TEST_HAS_OPTIX=1)
endif()

add_test(NAME rtco_tests COMMAND rtco_tests)
