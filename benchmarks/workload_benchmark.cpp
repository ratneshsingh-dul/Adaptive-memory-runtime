#include "workload_trace.hpp"

#include "amr/adaptive_runtime.hpp"
#include "amr/malloc_resource.hpp"

#include <benchmark/benchmark.h>

#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace {

enum class Mode { system, general, adaptive };

template<Mode mode>
struct Backend {
    amr::AdaptiveRuntime runtime{amr::RuntimeOptions{
        .short_lifetime_threshold_ns = 10'000
    }};

    void* allocate(const amr::bench::Event& event) {
        const auto context = mode == Mode::adaptive ? event.context : amr::ContextId{0};
        return runtime.allocate(event.bytes, alignof(std::max_align_t), context);
    }
    void deallocate(void* address) noexcept { runtime.deallocate(address); }
};

template<>
struct Backend<Mode::system> {
    amr::MallocResource resource;

    void* allocate(const amr::bench::Event& event) { return resource.allocate(event.bytes); }
    void deallocate(void* address) noexcept { resource.deallocate(address); }
};

template<Mode mode>
void replay(const amr::bench::Workload& workload, Backend<mode>& backend,
            std::vector<void*>& slots) {
    for (const auto& event : workload.events) {
        auto& address = slots[event.slot];
        if (event.bytes != 0) {
            address = backend.allocate(event);
            benchmark::DoNotOptimize(address);
            // Scratch buffers and session records both touch one payload byte.
            *static_cast<unsigned char*>(address) = 1;
            benchmark::ClobberMemory();
        } else {
            backend.deallocate(std::exchange(address, nullptr));
        }
    }
}

template<Mode mode>
void run_workload(benchmark::State& state, const amr::bench::Workload& workload) {
    Backend<mode> backend;
    std::vector<void*> slots(workload.slot_count);

    try {
        // Train the model and warm allocator state before timing. Each replay
        // ends without any of its payload allocations still live.
        for (int warmup = 0; warmup < 2; ++warmup) {
            replay(workload, backend, slots);
        }
        for (auto _ : state) {
            replay(workload, backend, slots);
        }
    } catch (const std::exception& error) {
        state.SkipWithError(error.what());
        for (auto* address : slots) {
            backend.deallocate(address);
        }
        return;
    }

    const auto pairs = static_cast<std::int64_t>(workload.allocation_pairs);
    state.SetItemsProcessed(state.iterations() * pairs);
    state.counters["pairs_per_trace"] = static_cast<double>(pairs);
    state.counters["peak_requested_bytes"] = static_cast<double>(workload.peak_requested_bytes);
}

template<Mode mode>
void register_workload(const amr::bench::Workload& workload, const char* mode_name) {
    const auto name = std::string("workload/") + std::string(workload.name) + "/" + mode_name;
    benchmark::RegisterBenchmark(name, [trace = &workload](benchmark::State& state) {
        run_workload<mode>(state, *trace);
    })->UseRealTime()->Unit(benchmark::kMicrosecond);
}

} // namespace

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }

    const auto workloads = amr::bench::make_workloads();
    for (const auto& workload : workloads) {
        register_workload<Mode::system>(workload, "malloc");
        register_workload<Mode::general>(workload, "general");
        register_workload<Mode::adaptive>(workload, "adaptive");
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::ClearRegisteredBenchmarks();
    benchmark::Shutdown();
}
