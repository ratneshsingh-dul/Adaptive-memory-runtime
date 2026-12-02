#pragma once

#include "amr/bump_arena.hpp"
#include "amr/free_list_allocator.hpp"
#include "amr/routing_policy.hpp"
#include "amr/size_class_pool.hpp"

namespace amr {

struct RuntimeOptions {
    std::size_t temporary_bytes = 2 * 1024 * 1024;
    std::size_t persistent_bytes = 2 * 1024 * 1024;
    std::size_t pool_chunk_bytes = 64 * 1024;
    double ema_alpha = 0.2;
    std::uint64_t short_lifetime_threshold_ns = 1'000'000'000ULL;
    std::size_t minimum_samples = 4;
};

struct RuntimeAllocation {
    void* address;
    RoutingDecision decision;
    AllocationRoute actual_route;
};

// Keep the runtime alive while its allocations are in use. Sharing it across
// threads requires external synchronization, including for decision queries.
class AdaptiveRuntime final {
public:
    explicit AdaptiveRuntime(RuntimeOptions options = {});

    [[nodiscard]] RoutingDecision route_for(ContextId context) const;
    [[nodiscard]] RuntimeAllocation allocate_with_decision(
        std::size_t bytes, std::size_t alignment, ContextId context = 0);
    [[nodiscard]] void* allocate(
        std::size_t bytes, std::size_t alignment = alignof(std::max_align_t),
        ContextId context = 0);
    [[nodiscard]] void* allocate_with_context(
        std::size_t bytes, std::size_t alignment = alignof(std::max_align_t),
        std::uint32_t tag = 0);

    // address must be null or a live allocation owned by this runtime.
    void deallocate(void* address) noexcept;

    [[nodiscard]] std::size_t temporary_reset_count() const noexcept {
        return temporary_.stats().reset_count;
    }

private:
    [[nodiscard]] void* allocate_temporary(
        std::size_t bytes, std::size_t alignment, ContextId context);

    LifetimeModel model_;
    BumpArena temporary_;
    FreeListAllocator persistent_;
    SizeClassPool general_;
    std::size_t temporary_live_ = 0;
};

} // namespace amr
