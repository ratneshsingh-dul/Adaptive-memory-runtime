# Allocation workload benchmarks

The suite replays fixed sequences of allocations and frees on one thread. Each
allocation writes one byte through the returned pointer to represent a small
amount of payload work. Trace construction, slot table setup, and two warmup
replays happen before timing. Every timed replay includes its initial
allocations and final drain.

| Case | Pattern | Allocation/free pairs per replay |
| --- | --- | ---: |
| `temporary` | 128 requests with 16 scratch buffers each, freed before the next request | 2,048 |
| `mixed` | 256 scratch requests interleaved with turnover in a 64-session table | 4,416 |
| `size_churn` | 2,048 replacements across 97 slots, cycling through sizes from 24 bytes to 16 KiB | 2,145 |
| `sessions` | 2,048 round-robin replacements in a table of 256 live session records | 2,304 |

Sessions stay live across intervening operations. There are no artificial
sleeps, so the elapsed lifetimes depend on the allocator, machine, and load.
The payloads represent raw scratch-buffer and session storage. The suite
measures allocation behavior without string processing or application logic.

## Build and run

```sh
cmake -S . -B build/workloads -DCMAKE_BUILD_TYPE=Release -DAMR_BUILD_WORKLOAD_BENCHMARKS=ON
cmake --build build/workloads --config Release --target amr_workloads
./build/workloads/amr_workloads --benchmark_dry_run
./build/workloads/amr_workloads --benchmark_repetitions=5 --benchmark_out=workloads.json
```

On Windows with Ninja, use `build\workloads\amr_workloads.exe`. With a
multi-config generator, use the executable under the `Release` subdirectory.
CMake uses an installed Google Benchmark package when available and otherwise
fetches the pinned v1.9.4 revision. The default allocator build stays
dependency free.

## Reading the output

Each trace runs in three modes:

- `malloc` uses the system allocator through `MallocResource`.
- `general` uses the adaptive runtime with context zero, so all requests use
  the general pool and its fallback path.
- `adaptive` supplies precomputed context IDs and enables lifetime learning.
  The benchmark uses a 10 µs threshold and the runtime's default four
  completed samples before classification.

Google Benchmark's Time column is wall time per full replay. Its
`items_per_second` counter counts allocation/free pairs per second. Divide
the displayed Time by `pairs_per_trace` for amortized time per pair,
including replay bookkeeping and the payload write.
`peak_requested_bytes` is calculated from the trace and is identical for all
three backends. It excludes headers and unused capacity.

The difference between `general` and `adaptive` includes telemetry and the
effect of routing. It does not isolate the predictor or include call-site
capture. The next measurement step covers those costs and retained memory.
See the [Google Benchmark user guide](https://google.github.io/benchmark/user_guide.html)
for filtering, repetition, and output options.
