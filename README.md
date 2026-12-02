# Adaptive Memory Runtime

A C++20 allocator project exploring specialized allocation paths and a small online model for learning object lifetimes.

The runtime currently includes OS-backed regions, a bounded bump arena, reusable size-class pools, and a fixed-capacity free-list allocator with splitting and coalescing. Shared metadata records allocation ownership and context IDs. Allocator snapshots expose live and reusable capacity, while `LifetimeModel` learns per-context lifetime classes with an EMA.

The adaptive runtime learns from allocations and frees, then uses the prediction to choose a general, temporary, or persistent allocation route. The temporary arena resets after its last live allocation is freed. Context IDs derived from caller addresses are local to each process. The optional Google Benchmark suite replays temporary, mixed, size churn, and session workloads. See the [workload benchmark guide](docs/workload-benchmarks.md) for build and run commands.

## Use with a standard container

```cpp
#include "amr/smart_allocator.hpp"
#include <vector>

amr::AdaptiveRuntime runtime;
amr::SmartAllocator<int> allocator(runtime, 42);
std::vector<int, amr::SmartAllocator<int>> values(64, 7, allocator);
```

The adapter groups observations by requested byte count and tag. Use a distinct
tag for each workload you want the model to learn separately. Keep the runtime
alive for as long as the container uses it. Allocators backed by the same
runtime compare equal because they can free each other's allocations.

See [runtime and routing notes](docs/runtime.md).

## Build and run

```sh
cmake -S . -B build
cmake --build build
./build/amr_demo
./build/amr_baseline 1000000
```

The demo exercises arena reset, size-class reuse, large-request fallback, free-list coalescing, accounting snapshots, and short/long lifetime observations. See [project architecture](docs/architecture.md), [allocator accounting](docs/accounting.md), [allocation contexts](docs/allocation-contexts.md), [lifetime model](docs/lifetime-model.md), and [concurrency policy](docs/concurrency.md).
