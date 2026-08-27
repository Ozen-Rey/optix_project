# rt_constraint_optimizer

Experimental C++20 / CUDA / OptiX research scaffold for testing whether RTX ray tracing hardware can act as a geometric constraint oracle inside combinatorial optimization heuristics.

This project does not claim that RT cores solve NP-hard problems. The hypothesis is narrower: structured problems may benefit when logical gates, BVH-backed visibility/collision checks, soft costs, and heuristic search are separated and measured independently.

## Architecture

```text
logical constraints  -> BitmaskCircuit
geometric constraints -> CPU visibility baseline, later OptiX / BVH oracle
soft costs            -> CostMatrix / CandidateTable
search                -> CPU beam search now, CUDA heuristic stages later
```

The key measurements are branching factor reduction, expanded states, transitions rejected by circuit, transitions rejected by geometry, best solution quality, runtime, CUDA reduction correctness, and OptiX visibility correctness.

## Modes

Mode A, Pure Euclidean: city coordinates define Euclidean costs and optional simple obstacles.

Mode B, Embedded Cost Matrix: geometry approximates an abstract matrix through an `Embedding` interface, while the real objective remains in `CostMatrix` or `CandidateTable`.

Mode C, Constraint Geometry: geometry represents hard constraints such as visibility and forbidden regions. This is the primary research mode.

## Design Notes

OptiX is not used as a monolithic solver. CUDA or CPU code generates candidate transitions, OptiX verifies geometric visibility, and CPU/CUDA search evaluates cost and state evolution.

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

