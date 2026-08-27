function(_rtco_optix_device_arch_flags out_var)
  set(_rtco_numeric_arches "")
  foreach(_rtco_arch IN LISTS CMAKE_CUDA_ARCHITECTURES)
    string(REGEX REPLACE "-.*$" "" _rtco_arch_base "${_rtco_arch}")
    if(_rtco_arch_base MATCHES "^[0-9]+$")
      list(APPEND _rtco_numeric_arches "${_rtco_arch_base}")
    endif()
  endforeach()

  if(_rtco_numeric_arches)
    list(REMOVE_DUPLICATES _rtco_numeric_arches)
    list(SORT _rtco_numeric_arches COMPARE NATURAL ORDER DESCENDING)
    list(GET _rtco_numeric_arches 0 _rtco_device_arch)
    set(${out_var} "--gpu-architecture=compute_${_rtco_device_arch}" PARENT_SCOPE)
  else()
    set(${out_var} "" PARENT_SCOPE)
  endif()
endfunction()

function(_rtco_probe_optix_ir out_var)
  set(_rtco_probe_dir "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/rtco_optix_probe")
  file(MAKE_DIRECTORY "${_rtco_probe_dir}")
  set(_rtco_probe_source "${_rtco_probe_dir}/probe.cu")
  set(_rtco_probe_output "${_rtco_probe_dir}/probe.optixir")
  set(_rtco_probe_stdout "${_rtco_probe_dir}/probe.stdout.log")
  set(_rtco_probe_stderr "${_rtco_probe_dir}/probe.stderr.log")
  file(WRITE "${_rtco_probe_source}"
    "#include <optix.h>\n"
    "#include <optix_device.h>\n"
    "extern \"C\" __global__ void __raygen__probe() {}\n")

  set(_rtco_include_flags "")
  foreach(_rtco_include_dir IN LISTS OptiX_INCLUDE_DIRS)
    list(APPEND _rtco_include_flags "-I${_rtco_include_dir}")
  endforeach()
  _rtco_optix_device_arch_flags(_rtco_arch_flags)

  execute_process(
    COMMAND "${CMAKE_CUDA_COMPILER}" --optix-ir --std=c++17
            ${_rtco_arch_flags}
            ${_rtco_include_flags}
            -c "${_rtco_probe_source}" -o "${_rtco_probe_output}"
    RESULT_VARIABLE _rtco_probe_result
    OUTPUT_VARIABLE _rtco_probe_out
    ERROR_VARIABLE _rtco_probe_err)
  file(WRITE "${_rtco_probe_stdout}" "${_rtco_probe_out}")
  file(WRITE "${_rtco_probe_stderr}" "${_rtco_probe_err}")

  if(_rtco_probe_result EQUAL 0)
    set(${out_var} ON PARENT_SCOPE)
  else()
    set(_rtco_combined_probe_output "${_rtco_probe_out}\n${_rtco_probe_err}")
    if(_rtco_combined_probe_output MATCHES "(unknown|Unknown|unrecognized|Unrecognized|unsupported|Unsupported).*optix-ir|optix-ir.*(unknown|Unknown|unrecognized|Unrecognized|unsupported|Unsupported)")
      message(STATUS "nvcc --optix-ir is not supported by this toolchain; probe stderr saved to ${_rtco_probe_stderr}")
      set(${out_var} OFF PARENT_SCOPE)
    else()
      message(FATAL_ERROR
        "nvcc --optix-ir probe failed for a real compile/configuration error.\n"
        "stdout: ${_rtco_probe_stdout}\n"
        "stderr: ${_rtco_probe_stderr}\n"
        "${_rtco_probe_err}")
    endif()
  endif()
endfunction()

function(rtco_add_optix_device_programs target out_var)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "Target ${target} must exist before adding OptiX device programs.")
  endif()
  if(NOT CMAKE_CUDA_COMPILER)
    message(FATAL_ERROR "A CUDA compiler is required to build OptiX device programs.")
  endif()

  _rtco_probe_optix_ir(_rtco_optix_ir_supported)
  if(_rtco_optix_ir_supported)
    set(_rtco_device_flag --optix-ir)
    set(_rtco_device_extension optixir)
    set(_rtco_device_format "OptiX-IR")
  else()
    set(_rtco_device_flag --ptx)
    set(_rtco_device_extension ptx)
    set(_rtco_device_format "PTX")
    message(WARNING "OptiX device programs will be generated as PTX because nvcc --optix-ir is unsupported.")
  endif()

  set(_rtco_device_dir "${CMAKE_CURRENT_BINARY_DIR}/optix_kernels")
  set(_rtco_include_flags
    "-I${CMAKE_CURRENT_SOURCE_DIR}/include")
  foreach(_rtco_include_dir IN LISTS OptiX_INCLUDE_DIRS)
    list(APPEND _rtco_include_flags "-I${_rtco_include_dir}")
  endforeach()
  _rtco_optix_device_arch_flags(_rtco_arch_flags)

  set(_rtco_outputs "")
  foreach(_rtco_source IN LISTS ARGN)
    get_filename_component(_rtco_name "${_rtco_source}" NAME_WE)
    set(_rtco_output "${_rtco_device_dir}/${_rtco_name}.${_rtco_device_extension}")
    add_custom_command(
      OUTPUT "${_rtco_output}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${_rtco_device_dir}"
      COMMAND "${CMAKE_CUDA_COMPILER}" ${_rtco_device_flag} --std=c++17
              ${_rtco_arch_flags}
              -DRTCO_HAS_CUDA=1 -DRTCO_HAS_OPTIX=1
              ${_rtco_include_flags}
              -c "${_rtco_source}" -o "${_rtco_output}"
      DEPENDS
        "${_rtco_source}"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/rtco/optix/optix_params.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/rtco/geometry/city.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/rtco/geometry/obstacle.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/include/rtco/geometry/segment_aabb.hpp"
      COMMENT "Compiling ${_rtco_device_format} ${_rtco_source} -> ${_rtco_output}"
      VERBATIM
      COMMAND_EXPAND_LISTS)
    list(APPEND _rtco_outputs "${_rtco_output}")
    message(STATUS "RTCO OptiX device program (${_rtco_device_format}): ${_rtco_output}")
  endforeach()

  add_custom_target(rtco_optix_device_programs DEPENDS ${_rtco_outputs})
  add_dependencies(${target} rtco_optix_device_programs)
  target_sources(${target} PRIVATE ${_rtco_outputs})

  set(RTCO_OPTIX_DEVICE_PROGRAM_FORMAT "${_rtco_device_format}" PARENT_SCOPE)
  set(RTCO_OPTIX_DEVICE_PROGRAM_OUTPUTS "${_rtco_outputs}" PARENT_SCOPE)
  set(${out_var} "${_rtco_outputs}" PARENT_SCOPE)
endfunction()
