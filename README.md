# Adaptive Memory Runtime

A C++20 allocator project exploring specialized allocation paths and a small online model for learning object lifetimes.

The runtime currently includes OS-backed regions, a bounded bump arena, reusable size-class pools, and a fixed-capacity free-list allocator with splitting and coalescing. Shared metadata records allocation ownership and context IDs. Allocator snapshots expose live and reusable capacity, while `LifetimeModel` learns per-context lifetime classes with an EMA.

The current predictor is telemetry infrastructure: callers report allocation and deallocation events explicitly. Automatic arena routing, bounded model storage, and contention/performance characterization are upcoming work. Context IDs combine caller IP, request size, and an optional tag; they are process-local and can vary with ASLR/build settings.

## Build and run

```sh
cmake -S . -B build
cmake --build build
./build/amr_demo
./build/amr_baseline 1000000
```

The demo exercises arena reset, size-class reuse, large-request fallback, free-list coalescing, accounting snapshots, and short/long lifetime observations. See [project architecture](docs/architecture.md), [allocator accounting](docs/accounting.md), [allocation contexts](docs/allocation-contexts.md), [lifetime model](docs/lifetime-model.md), and [concurrency policy](docs/concurrency.md).
