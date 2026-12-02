#include "workload_trace.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

namespace amr::bench {
namespace {

class TraceBuilder {
public:
    TraceBuilder(std::string_view name, std::size_t slots)
        : workload_{name, {}, slots}, live_sizes_(slots) {}

    void allocate(std::size_t slot, std::size_t bytes, std::uint32_t tag) {
        if (bytes == 0 || live_sizes_.at(slot) != 0) {
            throw std::logic_error("trace allocation requires a free slot and nonzero size");
        }
        workload_.events.push_back({slot, bytes, make_context_id(0, bytes, tag)});
        live_sizes_[slot] = bytes;
        live_bytes_ += bytes;
        ++workload_.allocation_pairs;
        workload_.peak_requested_bytes = std::max(workload_.peak_requested_bytes, live_bytes_);
    }

    void release(std::size_t slot) {
        if (live_sizes_.at(slot) == 0) {
            throw std::logic_error("trace release requires a live slot");
        }
        workload_.events.push_back({slot, 0, 0});
        live_bytes_ -= std::exchange(live_sizes_[slot], 0);
    }

    Workload finish() {
        for (std::size_t slot = 0; slot < live_sizes_.size(); ++slot) {
            if (live_sizes_[slot] != 0) {
                release(slot);
            }
        }
        return std::move(workload_);
    }

private:
    Workload workload_;
    std::vector<std::size_t> live_sizes_;
    std::size_t live_bytes_ = 0;
};

constexpr std::size_t scratch_slots = 16;

void scratch_request(TraceBuilder& trace, std::size_t first_slot) {
    for (std::size_t offset = 0; offset < scratch_slots; ++offset) {
        trace.allocate(first_slot + offset, 48 + 16 * (offset % 4), 1);
    }
    for (std::size_t offset = scratch_slots; offset > 0; --offset) {
        trace.release(first_slot + offset - 1);
    }
}

Workload temporary_objects() {
    TraceBuilder trace("temporary", scratch_slots);
    for (std::size_t request = 0; request < 128; ++request) {
        scratch_request(trace, 0);
    }
    return trace.finish();
}

Workload mixed_lifetimes() {
    constexpr std::size_t sessions = 64;
    TraceBuilder trace("mixed", sessions + scratch_slots);
    for (std::size_t slot = 0; slot < sessions; ++slot) {
        trace.allocate(slot, 384, 2);
    }
    for (std::size_t request = 0; request < 256; ++request) {
        scratch_request(trace, sessions);
        const auto expired = request % sessions;
        trace.release(expired);
        trace.allocate(expired, 384, 2);
    }
    return trace.finish();
}

Workload size_churn() {
    constexpr std::array<std::size_t, 8> sizes{24, 63, 128, 257, 513, 1025, 4097, 16384};
    constexpr std::size_t slots = 97;
    TraceBuilder trace("size_churn", slots);
    for (std::size_t slot = 0; slot < slots; ++slot) {
        trace.allocate(slot, sizes[slot % sizes.size()], 3);
    }
    for (std::size_t change = 0; change < 2048; ++change) {
        const auto slot = (change * 37) % slots;
        trace.release(slot);
        trace.allocate(slot, sizes[change % sizes.size()], 3);
    }
    return trace.finish();
}

Workload long_lived_sessions() {
    constexpr std::size_t sessions = 256;
    TraceBuilder trace("sessions", sessions);
    const auto bytes_for = [](std::size_t slot) { return 256 + 256 * (slot % 4); };
    for (std::size_t slot = 0; slot < sessions; ++slot) {
        trace.allocate(slot, bytes_for(slot), 4);
    }
    for (std::size_t turnover = 0; turnover < 2048; ++turnover) {
        const auto slot = turnover % sessions;
        trace.release(slot);
        trace.allocate(slot, bytes_for(slot), 4);
    }
    return trace.finish();
}

} // namespace

std::vector<Workload> make_workloads() {
    std::vector<Workload> workloads;
    workloads.push_back(temporary_objects());
    workloads.push_back(mixed_lifetimes());
    workloads.push_back(size_churn());
    workloads.push_back(long_lived_sessions());
    return workloads;
}

} // namespace amr::bench
