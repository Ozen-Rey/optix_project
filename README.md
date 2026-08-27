# rt_constraint_optimizer

Experimental C++20 / CUDA / OptiX research scaffold for testing whether RTX ray tracing hardware can act as a geometric constraint oracle inside combinatorial optimization heuristics.

This project does not claim that RT cores solve NP-hard problems. The hypothesis is narrower: structured problems may benefit when logical gates, BVH-backed visibility/collision checks, soft costs, and heuristic search are separated and measured independently.

## Architecture

```text
logical constraints        -> BitmaskCircuit
geometric batch oracle     -> FeasibilityOracle: CPU linear, CUDA linear, OptiX AABB GAS
soft costs                 -> CostMatrix / CandidateTable
search                     -> CPU beam search now, CUDA heuristic stages later
```

The key measurements are branching factor reduction, expanded states, transitions rejected by circuit, transitions rejected by geometry, best solution quality, runtime, CUDA reduction correctness, and CPU/CUDA/OptiX visibility correctness.

## Modes

Mode A, Pure Euclidean: city coordinates define Euclidean costs and optional simple obstacles.

Mode B, Embedded Cost Matrix: geometry approximates an abstract matrix through an `Embedding` interface, while the real objective remains in `CostMatrix` or `CandidateTable`.

Mode C, Constraint Geometry: geometry represents hard constraints such as visibility and forbidden regions. This is the primary research mode.

## Design Notes

OptiX is not used as a monolithic solver. CUDA or CPU code generates candidate transitions, OptiX verifies geometric visibility, and CPU/CUDA search evaluates cost and state evolution.

The M2 visibility oracle is intentionally isolated from beam search. `FeasibilityOracle` accepts a batch of segment origins and destinations in SoA layout and writes one byte per query: `1` means visible/feasible, `0` means occluded. Backends copy the scene into their own storage on `set_scene`, so callers do not need to keep a `GeometryScene` alive after scene upload. CPU semantics remain the correctness oracle: a segment is occluded when it intersects or touches any AABB, including endpoints on a surface; degenerate segments are occluded only when the point is inside or on an AABB.

M2 backend roles:

```text
CPU linear   -> correctness oracle, O(queries * obstacles)
CUDA linear  -> one thread per query, same AABB slab test, no BVH
OptiX AABB   -> custom primitive AABB GAS, intersection program, first-hit visibility launch
```

CUDA reduction is separate from OptiX because candidate scoring and min/select operations are ordinary data-parallel reductions, not ray traversal work.

Constant memory is not automatically beneficial for divergent accesses. Candidate tables and enabled masks may be read with different indices per lane, so profiling should decide whether constant, global, texture, or shared memory is appropriate.

Top-K candidate tables are preferred for GPU sampling because they bound branching, improve locality, and make per-state work predictable.

Custom PTX is deferred until profiling. Future low-level targets include bitmask circuit evaluation, enabled-mask sampling, warp-level compaction, and candidate reduction.

## Build

Linux:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Windows PowerShell:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

CUDA and OptiX are optional. If CUDA or the OptiX SDK is missing, CPU-only tests still build and run.

Useful options:

```cmake
RTCO_BUILD_TESTS=ON
RTCO_BUILD_EXAMPLES=ON
RTCO_BUILD_BENCHMARKS=ON
RTCO_ENABLE_CUDA=ON
RTCO_ENABLE_OPTIX=ON
```

CUDA builds require `nvcc` and the CUDA Toolkit. OptiX builds require CUDA plus OptiX SDK headers; `OPTIX_ROOT`, `OptiX_ROOT`, and `OPTIX_SDK_PATH` are supported hints. CMake reports whether CUDA and OptiX are requested, enabled, or disabled, and why.

Release verification examples:

```bash
cmake -S . -B build-cpu -DCMAKE_BUILD_TYPE=Release -DRTCO_ENABLE_CUDA=OFF -DRTCO_ENABLE_OPTIX=OFF
cmake --build build-cpu -j
ctest --test-dir build-cpu --output-on-failure

cmake -S . -B build-cuda -DCMAKE_BUILD_TYPE=Release -DRTCO_ENABLE_CUDA=ON -DRTCO_ENABLE_OPTIX=OFF
cmake --build build-cuda -j
ctest --test-dir build-cuda --output-on-failure

cmake -S . -B build-optix -DCMAKE_BUILD_TYPE=Release -DRTCO_ENABLE_CUDA=ON -DRTCO_ENABLE_OPTIX=ON
cmake --build build-optix -j
ctest --test-dir build-optix --output-on-failure
```

Windows generators are multi-config, so add `--config Release` to build and CTest commands.

Quick visibility benchmark:

```bash
./build/benchmarks/bench_cuda_vs_optix_visibility --quick
```

The benchmark writes `benchmarks/results/visibility_oracle_comparison.csv` with backend availability, obstacle/query counts, requested and measured occlusion rates, setup/build timings, query upload, device/launch time, result download, end-to-end time, throughput, allocated bytes, and correctness status. Backends that are not compiled or not available at runtime are reported as unavailable instead of being treated as successful measurements.
