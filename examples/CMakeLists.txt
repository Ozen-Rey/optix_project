foreach(example
  tsp_mode_a_euclidean
  tsp_mode_b_embedded
  tsp_mode_c_constraints
  circuit_gated_visibility)
  add_executable(${example} ${example}.cpp)
  target_link_libraries(${example} PRIVATE rtco::core)
endforeach()

