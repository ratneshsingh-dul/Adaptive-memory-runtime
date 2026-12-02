#include "amr/bump_arena.hpp"
#include "amr/free_list_allocator.hpp"
#include "amr/lifetime_model.hpp"
#include "amr/malloc_resource.hpp"
#include "amr/size_class_pool.hpp"
#include "amr/smart_allocator.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <thread>
#include <vector>

namespace {

void print_stats(std::string_view name, const amr::AllocatorStats& stats) {
    std::cout << name << ": allocations=" << stats.allocation_count
              << ", frees=" << stats.deallocation_count
              << ", live=" << stats.live_allocations
              << ", requested-live-bytes=" << stats.requested_live_bytes
              << ", reserved-bytes=" << stats.reserved_bytes
              << ", reusable-free-bytes=" << stats.reusable_free_bytes
              << ", fallbacks=" << stats.fallback_allocation_count
              << ", resets=" << stats.reset_count << ".\n";
}

const char* class_name(amr::LifetimeClass classification) {
    switch (classification) {
    case amr::LifetimeClass::short_lived: return "short-lived";
    case amr::LifetimeClass::long_lived: return "long-lived";
    default: return "unknown";
    }
}

} // namespace

int main() {
    amr::BumpArena arena(64 * 1024);
    auto* first = static_cast<std::byte*>(arena.allocate(73, 64));
    auto* second = static_cast<std::byte*>(arena.allocate(128));
    if (reinterpret_cast<std::uintptr_t>(first) % 64 != 0 || second == nullptr) {
        std::cerr << "BumpArena returned an invalid allocation.\n";
        return 1;
    }
    first[0] = std::byte{0x2A};
    second[0] = std::byte{0x2B};
    arena.reset();
    print_stats("BumpArena", arena.stats());

    amr::SizeClassPool pool;
    void* small = pool.allocate(48, 64);
    if (reinterpret_cast<std::uintptr_t>(small) % 64 != 0) {
        std::cerr << "SizeClassPool returned a misaligned small object.\n";
        return 1;
    }
    pool.deallocate(small);
    void* reused = pool.allocate(48, 64);
    pool.deallocate(reused);
    void* large = pool.allocate(20 * 1024, 64);
    if (reinterpret_cast<std::uintptr_t>(large) % 64 != 0) {
        std::cerr << "SizeClassPool returned a misaligned large object.\n";
        return 1;
    }
    pool.deallocate(large);
    print_stats("SizeClassPool", pool.stats());

    amr::FreeListAllocator persistent(64 * 1024);
    void* first_block = persistent.allocate(256, 64);
    void* second_block = persistent.allocate(512, 64);
    if (reinterpret_cast<std::uintptr_t>(first_block) % 64 != 0 ||
        reinterpret_cast<std::uintptr_t>(second_block) % 64 != 0) {
        std::cerr << "FreeListAllocator returned a misaligned block.\n";
        return 1;
    }
    persistent.deallocate(first_block);
    persistent.deallocate(second_block);
    if (persistent.free_bytes() != persistent.capacity()) {
        std::cerr << "FreeListAllocator did not coalesce adjacent free blocks.\n";
        return 1;
    }
    void* merged_block = persistent.allocate(32 * 1024, 64);
    persistent.deallocate(merged_block);
    print_stats("FreeListAllocator", persistent.stats());

    amr::LifetimeModel model(0.2, 20'000'000ULL, 3);
    const auto short_context = amr::make_context_id(0xA11CE, 48, 1);
    const auto long_context = amr::make_context_id(0xB0B, 128, 2);
    std::cout << "LifetimeModel: short context initially "
              << class_name(model.predict(short_context).classification) << ".\n";
    for (int sample = 0; sample < 3; ++sample) {
        void* object = pool.allocate(48, alignof(std::max_align_t), short_context);
        (void)model.on_allocate(object, short_context);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        (void)model.on_deallocate(object);
        pool.deallocate(object);

        object = pool.allocate(128, alignof(std::max_align_t), long_context);
        (void)model.on_allocate(object, long_context);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        (void)model.on_deallocate(object);
        pool.deallocate(object);
    }
    const auto short_prediction = model.predict(short_context);
    const auto long_prediction = model.predict(long_context);
    std::cout << "LifetimeModel: short context "
              << class_name(short_prediction.classification)
              << " after " << short_prediction.sample_count << " samples; long context "
              << class_name(long_prediction.classification)
              << " after " << long_prediction.sample_count << " samples.\n";

    amr::AdaptiveRuntime runtime;
    const amr::SmartAllocator<int> allocator(runtime, 42);
    using IntVector = std::vector<int, amr::SmartAllocator<int>>;
    amr::ContextId vector_context = 0;
    for (int request = 0; request < 4; ++request) {
        IntVector values(64, request, allocator);
        vector_context = amr::allocation_context_id(values.data());
        if (request == 0) {
            const auto cold = runtime.route_for(vector_context);
            std::cout << "SmartAllocator: cold context "
                      << class_name(cold.prediction.classification) << ".\n";
        }
    }
    {
        IntVector values(64, 7, allocator);
        const auto trained = runtime.route_for(vector_context);
        const auto* metadata = amr::load_allocation_metadata(values.data());
        std::cout << "SmartAllocator: " << class_name(trained.prediction.classification)
                  << " after " << trained.prediction.sample_count << " samples, "
                  << (metadata->source == amr::AllocationSource::temporary_bump
                          ? "bump arena" : "general pool")
                  << ", first value " << values.front() << ".\n";
    }
    std::cout << "SmartAllocator: bump resets after vector destruction = "
              << runtime.temporary_reset_count() << ".\n";

    amr::MallocResource system_memory;
    auto* buffer = static_cast<char*>(system_memory.allocate(64));
    buffer[0] = 'A';
    std::cout << "MallocResource: allocated 64 bytes; first byte is "
              << buffer[0] << ".\n";
    system_memory.deallocate(buffer);
    return 0;
}
