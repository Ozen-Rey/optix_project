function(rtco_configure_cuda_architectures)
  if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
    set(CMAKE_CUDA_ARCHITECTURES 75 86 89 CACHE STRING "CUDA architectures" FORCE)
  endif()
endfunction()

