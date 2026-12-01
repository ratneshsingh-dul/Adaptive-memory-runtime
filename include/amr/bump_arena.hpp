#pragma once

#include "amr/allocator_stats.hpp"
#include "amr/os_memory.hpp"

#include <cstddef>

namespace amr {

class BumpArena final {
public:
    explicit BumpArena(std::size_t capacity_bytes);
    explicit BumpArena(MemoryRegion region) noexcept;

    BumpArena(const BumpArena&) = delete;
    BumpArena& operator=(const BumpArena&) = delete;
    BumpArena(BumpArena&&) noexcept = default;
    BumpArena& operator=(BumpArena&&) noexcept = delete;

    [[nodiscard]] void* allocate(
        std::size_t bytes,
        std::size_t alignment = alignof(std::max_align_t));

    // Reclaims all allocations at once. Object destructors are not run.
    void reset() noexcept {
        offset_ = 0;
        live_allocations_ = 0;
        requested_live_bytes_ = 0;
        ++reset_count_;
    }

    [[nodiscard]] std::size_t capacity() const noexcept { return region_.size(); }
    [[nodiscard]] std::size_t used() const noexcept { return offset_; }
    [[nodiscard]] std::size_t remaining() const noexcept {
        return capacity() - offset_;
    }
    [[nodiscard]] AllocatorStats stats() const noexcept {
        AllocatorStats result;
        result.allocation_count = allocation_count_;
        result.live_allocations = live_allocations_;
        result.requested_live_bytes = requested_live_bytes_;
        result.reserved_bytes = capacity();
        result.reusable_free_bytes = remaining();
        result.reset_count = reset_count_;
        return result;
    }

private:
    static bool is_power_of_two(std::size_t value) noexcept;

    MemoryRegion region_;
    std::size_t offset_ = 0;
    std::size_t allocation_count_ = 0;
    std::size_t live_allocations_ = 0;
    std::size_t requested_live_bytes_ = 0;
    std::size_t reset_count_ = 0;
};

} // namespace amr
