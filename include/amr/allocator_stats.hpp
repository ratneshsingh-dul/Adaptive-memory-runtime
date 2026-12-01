#pragma once

#include <cstddef>

namespace amr {

struct AllocatorStats final {
    std::size_t allocation_count = 0;
    std::size_t deallocation_count = 0;
    std::size_t live_allocations = 0;
    std::size_t requested_live_bytes = 0;
    std::size_t reserved_bytes = 0;
    std::size_t reusable_free_bytes = 0;
    std::size_t fallback_allocation_count = 0;
    std::size_t reset_count = 0;
};

} // namespace amr
