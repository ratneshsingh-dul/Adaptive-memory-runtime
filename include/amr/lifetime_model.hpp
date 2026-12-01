#pragma once

#include "amr/allocation_context.hpp"

#include <cstddef>
#include <cstdint>
#include <shared_mutex>
#include <unordered_map>

namespace amr {

enum class LifetimeClass : std::uint8_t {
    unknown,
    short_lived,
    long_lived
};

struct LifetimeStats final {
    double ema_lifetime_ns = 0.0;
    std::size_t sample_count = 0;
};

struct LifetimePrediction final {
    LifetimeClass classification = LifetimeClass::unknown;
    double ema_lifetime_ns = 0.0;
    std::size_t sample_count = 0;
};

// Records active allocation times and learns a per-context EMA from completed
// lifetimes. The maps are synchronized for concurrent telemetry calls.
class LifetimeModel final {
public:
    explicit LifetimeModel(
        double ema_alpha = 0.2,
        std::uint64_t short_lifetime_threshold_ns = 1'000'000'000ULL,
        std::size_t minimum_samples = 4);

    LifetimeModel(const LifetimeModel&) = delete;
    LifetimeModel& operator=(const LifetimeModel&) = delete;

    [[nodiscard]] bool on_allocate(const void* address, ContextId context_id);
    [[nodiscard]] bool on_deallocate(const void* address);
    [[nodiscard]] LifetimePrediction predict(ContextId context_id) const;
    [[nodiscard]] bool stats_for(ContextId context_id, LifetimeStats& result) const;
    [[nodiscard]] std::size_t active_allocation_count() const;
    [[nodiscard]] std::size_t context_count() const;

private:
    struct ActiveAllocation {
        ContextId context_id;
        std::uint64_t allocated_at_ns;
    };

    [[nodiscard]] static std::uint64_t now_ns() noexcept;

    double ema_alpha_;
    std::uint64_t threshold_ns_;
    std::size_t minimum_samples_;
    mutable std::shared_mutex mutex_;
    std::unordered_map<const void*, ActiveAllocation> active_allocations_;
    std::unordered_map<ContextId, LifetimeStats> contexts_;
};

} // namespace amr
