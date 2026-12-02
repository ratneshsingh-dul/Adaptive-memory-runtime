#pragma once

#include "amr/allocation_context.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace amr::bench {

struct Event {
    std::size_t slot;
    std::size_t bytes; // Zero releases the allocation in this slot.
    ContextId context;
};

struct Workload {
    std::string_view name;
    std::vector<Event> events;
    std::size_t slot_count;
    std::size_t allocation_pairs = 0;
    std::size_t peak_requested_bytes = 0;
};

[[nodiscard]] std::vector<Workload> make_workloads();

} // namespace amr::bench
