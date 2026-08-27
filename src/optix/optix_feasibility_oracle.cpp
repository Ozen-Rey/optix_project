#include "rtco/optix/optix_feasibility_oracle.hpp"

#include <stdexcept>

#if defined(RTCO_HAS_OPTIX)
#include <cuda_runtime.h>
#include <optix.h>
#include <optix_stack_size.h>
#include <optix_stubs.h>

#include "rtco/cuda/cuda_error.hpp"
#include "rtco/cuda/device_buffer.hpp"
#include "rtco/optix/optix_context.hpp"
#include "rtco/optix/optix_error.hpp"
#include "rtco/optix/optix_params.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>
#endif

namespace rtco {

#if defined(RTCO_HAS_OPTIX)
namespace {

#if !defined(RTCO_OPTIX_VISIBILITY_RAYGEN_PATH)
#define RTCO_OPTIX_VISIBILITY_RAYGEN_PATH ""
#endif
#if !defined(RTCO_OPTIX_VISIBILITY_MISS_PATH)
#define RTCO_OPTIX_VISIBILITY_MISS_PATH ""
#endif
#if !defined(RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH)
#define RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH ""
#endif
#if !defined(RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH)
#define RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH ""
#endif

std::uint64_t elapsed_us(std::chrono::steady_clock::time_point begin) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - begin).count());
}

std::vector<char> read_program_file(const char* path) {
  if (path == nullptr || path[0] == '\0') {
    throw OptixError("OptiX device program path was not configured.");
  }

  std::ifstream in(path, std::ios::binary);
  if (!in) {
    throw OptixError(std::string("Failed to open OptiX device program: ") + path);
  }
  return std::vector<char>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

template <typename T>
struct alignas(OPTIX_SBT_RECORD_ALIGNMENT) SbtRecord {
  char header[OPTIX_SBT_RECORD_HEADER_SIZE]{};
  T data{};
};

struct EmptySbtData {};

using EmptySbtRecord = SbtRecord<EmptySbtData>;

static_assert(sizeof(EmptySbtRecord) % OPTIX_SBT_RECORD_ALIGNMENT == 0U);

std::uint64_t event_elapsed_us(cudaEvent_t begin, cudaEvent_t end) {
  float ms = 0.0F;
  RTCO_CUDA_CHECK(cudaEventElapsedTime(&ms, begin, end));
  return static_cast<std::uint64_t>(ms * 1000.0F);
}

class ScopedCudaEvent {
public:
  ScopedCudaEvent() {
    RTCO_CUDA_CHECK(cudaEventCreate(&event_));
  }

  ~ScopedCudaEvent() {
    if (event_ != nullptr) {
      (void)cudaEventDestroy(event_);
    }
  }

  ScopedCudaEvent(const ScopedCudaEvent&) = delete;
  ScopedCudaEvent& operator=(const ScopedCudaEvent&) = delete;

  [[nodiscard]] cudaEvent_t get() const noexcept {
    return event_;
  }

private:
  cudaEvent_t event_ = nullptr;
};

} // namespace

struct OptixFeasibilityOracle::Impl {
  Impl() {
    if (!context.initialized()) {
      unavailable_reason = context.error();
      return;
    }

    try {
      create_pipeline();
      create_sbt();
      available = true;
    } catch (const std::exception& ex) {
      unavailable_reason = ex.what();
      cleanup_pipeline();
      available = false;
    }
  }

  ~Impl() {
    cleanup_pipeline();
  }

  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;

  void ensure_available() const {
    if (!available) {
      throw OptixError(std::string("OptiX feasibility oracle is unavailable: ") + unavailable_reason);
    }
  }

  void cleanup_pipeline() noexcept {
    if (pipeline != nullptr) {
      (void)optixPipelineDestroy(pipeline);
      pipeline = nullptr;
    }
    for (auto& group : program_groups) {
      if (group != nullptr) {
        (void)optixProgramGroupDestroy(group);
        group = nullptr;
      }
    }
    for (auto& module : modules) {
      if (module != nullptr) {
        (void)optixModuleDestroy(module);
        module = nullptr;
      }
    }
  }

  OptixModule create_module(const char* path) {
    const auto program = read_program_file(path);
    OptixModuleCompileOptions module_options{};
    module_options.optLevel = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
    module_options.debugLevel = OPTIX_COMPILE_DEBUG_LEVEL_NONE;

    char log[4096]{};
    std::size_t log_size = sizeof(log);
    OptixModule module = nullptr;
    const auto status = optixModuleCreate(context.handle(),
                                          &module_options,
                                          &pipeline_options,
                                          program.data(),
                                          program.size(),
                                          log,
                                          &log_size,
                                          &module);
    if (status != OPTIX_SUCCESS) {
      std::ostringstream message;
      message << "optixModuleCreate failed for " << path << ": "
              << optixGetErrorName(status) << " (" << optixGetErrorString(status) << ")";
      if (log_size > 1U) {
        message << "\n" << log;
      }
      throw OptixError(message.str());
    }
    return module;
  }

  OptixProgramGroup create_program_group(const OptixProgramGroupDesc& desc) {
    OptixProgramGroupOptions options{};
    char log[4096]{};
    std::size_t log_size = sizeof(log);
    OptixProgramGroup group = nullptr;
    const auto status = optixProgramGroupCreate(context.handle(), &desc, 1, &options, log, &log_size, &group);
    if (status != OPTIX_SUCCESS) {
      std::ostringstream message;
      message << "optixProgramGroupCreate failed: " << optixGetErrorName(status)
              << " (" << optixGetErrorString(status) << ")";
      if (log_size > 1U) {
        message << "\n" << log;
      }
      throw OptixError(message.str());
    }
    return group;
  }

  void create_pipeline() {
    pipeline_options.usesMotionBlur = 0;
    pipeline_options.traversableGraphFlags = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_GAS;
    pipeline_options.numPayloadValues = 1;
    pipeline_options.numAttributeValues = 0;
    pipeline_options.exceptionFlags = OPTIX_EXCEPTION_FLAG_NONE;
    pipeline_options.pipelineLaunchParamsVariableName = "params";

    modules[0] = create_module(RTCO_OPTIX_VISIBILITY_RAYGEN_PATH);
    modules[1] = create_module(RTCO_OPTIX_VISIBILITY_MISS_PATH);
    modules[2] = create_module(RTCO_OPTIX_VISIBILITY_CLOSESTHIT_PATH);
    modules[3] = create_module(RTCO_OPTIX_VISIBILITY_INTERSECTION_PATH);

    OptixProgramGroupDesc raygen_desc{};
    raygen_desc.kind = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
    raygen_desc.raygen.module = modules[0];
    raygen_desc.raygen.entryFunctionName = "__raygen__visibility";
    program_groups[0] = create_program_group(raygen_desc);

    OptixProgramGroupDesc miss_desc{};
    miss_desc.kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
    miss_desc.miss.module = modules[1];
    miss_desc.miss.entryFunctionName = "__miss__visibility";
    program_groups[1] = create_program_group(miss_desc);

    OptixProgramGroupDesc hitgroup_desc{};
    hitgroup_desc.kind = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
    hitgroup_desc.hitgroup.moduleCH = modules[2];
    hitgroup_desc.hitgroup.entryFunctionNameCH = "__closesthit__visibility";
    hitgroup_desc.hitgroup.moduleIS = modules[3];
    hitgroup_desc.hitgroup.entryFunctionNameIS = "__intersection__visibility";
    program_groups[2] = create_program_group(hitgroup_desc);

    OptixPipelineLinkOptions link_options{};
    link_options.maxTraceDepth = 1;
    char log[4096]{};
    std::size_t log_size = sizeof(log);
    RTCO_OPTIX_CHECK(optixPipelineCreate(context.handle(),
                                         &pipeline_options,
                                         &link_options,
                                         program_groups.data(),
                                         static_cast<unsigned int>(program_groups.size()),
                                         log,
                                         &log_size,
                                         &pipeline));

    OptixStackSizes stack_sizes{};
    for (const auto group : program_groups) {
      RTCO_OPTIX_CHECK(optixUtilAccumulateStackSizes(group, &stack_sizes, pipeline));
    }

    unsigned int direct_callable_from_traversal = 0;
    unsigned int direct_callable_from_state = 0;
    unsigned int continuation_stack = 0;
    RTCO_OPTIX_CHECK(optixUtilComputeStackSizes(&stack_sizes,
                                                1,
                                                0,
                                                0,
                                                &direct_callable_from_traversal,
                                                &direct_callable_from_state,
                                                &continuation_stack));
    RTCO_OPTIX_CHECK(optixPipelineSetStackSize(pipeline,
                                               direct_callable_from_traversal,
                                               direct_callable_from_state,
                                               continuation_stack,
                                               1));
  }

  void create_sbt() {
    EmptySbtRecord raygen_record{};
    EmptySbtRecord miss_record{};
    EmptySbtRecord hitgroup_record{};
    RTCO_OPTIX_CHECK(optixSbtRecordPackHeader(program_groups[0], &raygen_record));
    RTCO_OPTIX_CHECK(optixSbtRecordPackHeader(program_groups[1], &miss_record));
    RTCO_OPTIX_CHECK(optixSbtRecordPackHeader(program_groups[2], &hitgroup_record));

    raygen_record_buffer.reserve(sizeof(raygen_record));
    miss_record_buffer.reserve(sizeof(miss_record));
    hitgroup_record_buffer.reserve(sizeof(hitgroup_record));
    RTCO_CUDA_CHECK(cudaMemcpy(raygen_record_buffer.data(), &raygen_record, sizeof(raygen_record), cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(miss_record_buffer.data(), &miss_record, sizeof(miss_record), cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(
        hitgroup_record_buffer.data(), &hitgroup_record, sizeof(hitgroup_record), cudaMemcpyHostToDevice));

    sbt.raygenRecord = reinterpret_cast<CUdeviceptr>(raygen_record_buffer.data());
    sbt.missRecordBase = reinterpret_cast<CUdeviceptr>(miss_record_buffer.data());
    sbt.missRecordStrideInBytes = sizeof(EmptySbtRecord);
    sbt.missRecordCount = 1;
    sbt.hitgroupRecordBase = reinterpret_cast<CUdeviceptr>(hitgroup_record_buffer.data());
    sbt.hitgroupRecordStrideInBytes = sizeof(EmptySbtRecord);
    sbt.hitgroupRecordCount = 1;
  }

  void set_scene(const GeometryScene& scene) {
    ensure_available();
    const auto scene_begin = std::chrono::steady_clock::now();
    obstacles = scene.obstacles();
    const auto obstacle_bytes = obstacles.size() * sizeof(AABBObstacle);
    if (obstacle_bytes > 0U) {
      device_obstacles.reserve(obstacle_bytes);
      RTCO_CUDA_CHECK(cudaMemcpy(device_obstacles.data(), obstacles.data(), obstacle_bytes, cudaMemcpyHostToDevice));
    }
    stats.scene_upload_us = elapsed_us(scene_begin);

    const auto gas_begin = std::chrono::steady_clock::now();
    build_gas();
    stats.gas_build_us = elapsed_us(gas_begin);
    update_allocated_bytes();
  }

  void build_gas() {
    traversable = 0;
    gas_output.reset();
    gas_temp.reset();
    aabb_buffer.reset();
    if (obstacles.empty()) {
      return;
    }

    std::vector<OptixAabb> aabbs;
    aabbs.reserve(obstacles.size());
    for (const auto& obstacle : obstacles) {
      aabbs.push_back(OptixAabb{
          obstacle.min_x,
          obstacle.min_y,
          obstacle.min_z,
          obstacle.max_x,
          obstacle.max_y,
          obstacle.max_z,
      });
    }

    aabb_buffer.reserve(aabbs.size() * sizeof(OptixAabb));
    RTCO_CUDA_CHECK(cudaMemcpy(aabb_buffer.data(), aabbs.data(), aabbs.size() * sizeof(OptixAabb), cudaMemcpyHostToDevice));

    const CUdeviceptr aabb_ptr = reinterpret_cast<CUdeviceptr>(aabb_buffer.data());
    const unsigned int flags = OPTIX_GEOMETRY_FLAG_DISABLE_ANYHIT;
    OptixBuildInput build_input{};
    build_input.type = OPTIX_BUILD_INPUT_TYPE_CUSTOM_PRIMITIVES;
    build_input.customPrimitiveArray.aabbBuffers = &aabb_ptr;
    build_input.customPrimitiveArray.numPrimitives = static_cast<unsigned int>(aabbs.size());
    build_input.customPrimitiveArray.flags = &flags;
    build_input.customPrimitiveArray.numSbtRecords = 1;

    OptixAccelBuildOptions accel_options{};
    accel_options.buildFlags = OPTIX_BUILD_FLAG_NONE;
    accel_options.operation = OPTIX_BUILD_OPERATION_BUILD;

    OptixAccelBufferSizes buffer_sizes{};
    RTCO_OPTIX_CHECK(optixAccelComputeMemoryUsage(
        context.handle(), &accel_options, &build_input, 1, &buffer_sizes));

    gas_temp.reserve(buffer_sizes.tempSizeInBytes);
    gas_output.reserve(buffer_sizes.outputSizeInBytes);
    RTCO_OPTIX_CHECK(optixAccelBuild(context.handle(),
                                     0,
                                     &accel_options,
                                     &build_input,
                                     1,
                                     reinterpret_cast<CUdeviceptr>(gas_temp.data()),
                                     buffer_sizes.tempSizeInBytes,
                                     reinterpret_cast<CUdeviceptr>(gas_output.data()),
                                     buffer_sizes.outputSizeInBytes,
                                     &traversable,
                                     nullptr,
                                     0));
    RTCO_CUDA_CHECK(cudaDeviceSynchronize());
  }

  void ensure_query_capacity(std::size_t count) {
    if (count <= query_capacity) {
      return;
    }

    const auto float_bytes = count * sizeof(float);
    origin_x.reserve(float_bytes);
    origin_y.reserve(float_bytes);
    origin_z.reserve(float_bytes);
    destination_x.reserve(float_bytes);
    destination_y.reserve(float_bytes);
    destination_z.reserve(float_bytes);
    visibility_results.reserve(count * sizeof(VisibilityResult));
    params_buffer.reserve(sizeof(OptixParams));
    query_capacity = count;
  }

  void evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) {
    ensure_available();
    validate_segment_query_batch(queries, results);
    if (queries.empty()) {
      stats.query_upload_us = 0;
      stats.device_us = 0;
      stats.result_download_us = 0;
      stats.end_to_end_us = 0;
      return;
    }

    if (obstacles.empty()) {
      std::fill(results, results + queries.count, RTCO_VISIBLE);
      stats.query_upload_us = 0;
      stats.device_us = 0;
      stats.result_download_us = 0;
      stats.end_to_end_us = 0;
      return;
    }

    const auto end_to_end_begin = std::chrono::steady_clock::now();
    ensure_query_capacity(queries.count);

    const auto upload_begin = std::chrono::steady_clock::now();
    const auto float_bytes = queries.count * sizeof(float);
    RTCO_CUDA_CHECK(cudaMemcpy(origin_x.data(), queries.origin_x, float_bytes, cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(origin_y.data(), queries.origin_y, float_bytes, cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(origin_z.data(), queries.origin_z, float_bytes, cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(destination_x.data(), queries.destination_x, float_bytes, cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(destination_y.data(), queries.destination_y, float_bytes, cudaMemcpyHostToDevice));
    RTCO_CUDA_CHECK(cudaMemcpy(destination_z.data(), queries.destination_z, float_bytes, cudaMemcpyHostToDevice));

    OptixParams launch_params{};
    launch_params.traversable = traversable;
    launch_params.obstacles = static_cast<const AABBObstacle*>(device_obstacles.data());
    launch_params.obstacle_count = static_cast<std::uint32_t>(obstacles.size());
    launch_params.origin_x = static_cast<const float*>(origin_x.data());
    launch_params.origin_y = static_cast<const float*>(origin_y.data());
    launch_params.origin_z = static_cast<const float*>(origin_z.data());
    launch_params.destination_x = static_cast<const float*>(destination_x.data());
    launch_params.destination_y = static_cast<const float*>(destination_y.data());
    launch_params.destination_z = static_cast<const float*>(destination_z.data());
    launch_params.query_count = static_cast<std::uint32_t>(queries.count);
    launch_params.visibility_results = static_cast<VisibilityResult*>(visibility_results.data());
    launch_params.epsilon = RTCO_VISIBILITY_EPSILON;
    RTCO_CUDA_CHECK(cudaMemcpy(params_buffer.data(), &launch_params, sizeof(launch_params), cudaMemcpyHostToDevice));
    stats.query_upload_us = elapsed_us(upload_begin);

    ScopedCudaEvent device_begin;
    ScopedCudaEvent device_end;
    RTCO_CUDA_CHECK(cudaEventRecord(device_begin.get()));
    RTCO_OPTIX_CHECK(optixLaunch(pipeline,
                                 0,
                                 reinterpret_cast<CUdeviceptr>(params_buffer.data()),
                                 sizeof(OptixParams),
                                 &sbt,
                                 static_cast<unsigned int>(queries.count),
                                 1,
                                 1));
    RTCO_CUDA_CHECK(cudaEventRecord(device_end.get()));
    RTCO_CUDA_CHECK(cudaEventSynchronize(device_end.get()));
    stats.device_us = event_elapsed_us(device_begin.get(), device_end.get());

    const auto download_begin = std::chrono::steady_clock::now();
    RTCO_CUDA_CHECK(cudaMemcpy(
        results, visibility_results.data(), queries.count * sizeof(VisibilityResult), cudaMemcpyDeviceToHost));
    stats.result_download_us = elapsed_us(download_begin);
    stats.end_to_end_us = elapsed_us(end_to_end_begin);
    update_allocated_bytes();
  }

  void update_allocated_bytes() {
    stats.allocated_bytes = device_obstacles.size_bytes() + aabb_buffer.size_bytes() +
                            gas_temp.size_bytes() + gas_output.size_bytes() +
                            raygen_record_buffer.size_bytes() + miss_record_buffer.size_bytes() +
                            hitgroup_record_buffer.size_bytes() + origin_x.size_bytes() +
                            origin_y.size_bytes() + origin_z.size_bytes() +
                            destination_x.size_bytes() + destination_y.size_bytes() +
                            destination_z.size_bytes() + visibility_results.size_bytes() +
                            params_buffer.size_bytes();
  }

  OptixContext context;
  bool available = false;
  std::string unavailable_reason;
  std::vector<AABBObstacle> obstacles;
  DeviceBuffer device_obstacles;
  DeviceBuffer aabb_buffer;
  DeviceBuffer gas_temp;
  DeviceBuffer gas_output;
  DeviceBuffer raygen_record_buffer;
  DeviceBuffer miss_record_buffer;
  DeviceBuffer hitgroup_record_buffer;
  DeviceBuffer origin_x;
  DeviceBuffer origin_y;
  DeviceBuffer origin_z;
  DeviceBuffer destination_x;
  DeviceBuffer destination_y;
  DeviceBuffer destination_z;
  DeviceBuffer visibility_results;
  DeviceBuffer params_buffer;
  std::size_t query_capacity = 0;
  OptixTraversableHandle traversable = 0;
  OptixPipelineCompileOptions pipeline_options{};
  std::array<OptixModule, 4> modules{};
  std::array<OptixProgramGroup, 3> program_groups{};
  OptixPipeline pipeline = nullptr;
  OptixShaderBindingTable sbt{};
  FeasibilityOracleStats stats{};
};

#else

struct OptixFeasibilityOracle::Impl {
  bool available = false;
  const char* reason = "OptiX support was not compiled into this build.";
  FeasibilityOracleStats stats{};
};

#endif

OptixFeasibilityOracle::OptixFeasibilityOracle() : impl_(std::make_unique<Impl>()) {}

OptixFeasibilityOracle::~OptixFeasibilityOracle() = default;

OptixFeasibilityOracle::OptixFeasibilityOracle(OptixFeasibilityOracle&&) noexcept = default;

OptixFeasibilityOracle& OptixFeasibilityOracle::operator=(OptixFeasibilityOracle&&) noexcept = default;

const char* OptixFeasibilityOracle::name() const noexcept {
  return "optix_aabb";
}

bool OptixFeasibilityOracle::available() const noexcept {
  return impl_->available;
}

const char* OptixFeasibilityOracle::unavailable_reason() const noexcept {
#if defined(RTCO_HAS_OPTIX)
  return impl_->unavailable_reason.c_str();
#else
  return impl_->reason;
#endif
}

FeasibilityOracleStats OptixFeasibilityOracle::last_stats() const noexcept {
  return impl_->stats;
}

void OptixFeasibilityOracle::set_scene(const GeometryScene& scene) {
#if defined(RTCO_HAS_OPTIX)
  impl_->set_scene(scene);
#else
  (void)scene;
  throw std::runtime_error("OptiX support was not compiled into this build.");
#endif
}

void OptixFeasibilityOracle::evaluate(const SegmentQueryBatch& queries, VisibilityResult* results) {
#if defined(RTCO_HAS_OPTIX)
  impl_->evaluate(queries, results);
#else
  (void)queries;
  (void)results;
  throw std::runtime_error("OptiX support was not compiled into this build.");
#endif
}

} // namespace rtco
