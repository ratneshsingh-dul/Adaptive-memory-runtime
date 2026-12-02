#include "amr/lifetime_model.hpp"

#include <chrono>
#include <mutex>
#include <stdexcept>

namespace amr {

LifetimeModel::LifetimeModel(
    double ema_alpha,
    std::uint64_t short_lifetime_threshold_ns,
    std::size_t minimum_samples)
    : ema_alpha_(ema_alpha),
      threshold_ns_(short_lifetime_threshold_ns),
      minimum_samples_(minimum_samples) {
    if (!(ema_alpha_ > 0.0 && ema_alpha_ <= 1.0)) {
        throw std::invalid_argument("EMA alpha must be in the range (0, 1]");
    }
    if (threshold_ns_ == 0 || minimum_samples_ == 0) {
        throw std::invalid_argument("threshold and minimum sample count must be positive");
    }
}

bool LifetimeModel::on_allocate(const void* address, ContextId context_id) {
    if (address == nullptr) {
        return false;
    }
    const ActiveAllocation sample{context_id, now_ns()};
    std::unique_lock lock(mutex_);
    return active_allocations_.try_emplace(address, sample).second;
}

bool LifetimeModel::on_deallocate(const void* address) {
    if (address == nullptr) {
        return false;
    }
    const std::uint64_t freed_at_ns = now_ns();
    std::unique_lock lock(mutex_);
    const auto active = active_allocations_.find(address);
    if (active == active_allocations_.end()) {
        return false;
    }

    const std::uint64_t start_ns = active->second.allocated_at_ns;
    const std::uint64_t lifetime_ns = freed_at_ns >= start_ns ? freed_at_ns - start_ns : 0;
    const ContextId context = active->second.context_id;
    active_allocations_.erase(active);
    LifetimeStats& stats = contexts_[context];
    if (stats.sample_count == 0) {
        stats.ema_lifetime_ns = static_cast<double>(lifetime_ns);
    } else {
        const double observed = static_cast<double>(lifetime_ns);
        stats.ema_lifetime_ns += ema_alpha_ * (observed - stats.ema_lifetime_ns);
    }
    ++stats.sample_count;
    return true;
}

LifetimePrediction LifetimeModel::predict(ContextId context_id) const {
    std::shared_lock lock(mutex_);
    const auto found = contexts_.find(context_id);
    if (found == contexts_.end()) {
        return {};
    }

    if (found->second.sample_count < minimum_samples_) {
        return {LifetimeClass::unknown, found->second.ema_lifetime_ns, found->second.sample_count};
    }

    const LifetimeClass classification =
        found->second.ema_lifetime_ns < static_cast<double>(threshold_ns_)
            ? LifetimeClass::short_lived
            : LifetimeClass::long_lived;
    return {classification, found->second.ema_lifetime_ns, found->second.sample_count};
}

bool LifetimeModel::stats_for(ContextId context_id, LifetimeStats& result) const {
    std::shared_lock lock(mutex_);
    const auto found = contexts_.find(context_id);
    if (found == contexts_.end()) {
        return false;
    }
    result = found->second;
    return true;
}

std::size_t LifetimeModel::active_allocation_count() const {
    std::shared_lock lock(mutex_);
    return active_allocations_.size();
}

std::size_t LifetimeModel::context_count() const {
    std::shared_lock lock(mutex_);
    return contexts_.size();
}

std::uint64_t LifetimeModel::now_ns() noexcept {
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
}

} // namespace amr
