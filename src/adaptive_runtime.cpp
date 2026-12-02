#include "amr/adaptive_runtime.hpp"

#include <limits>
#include <memory>
#include <new>
#include <stdexcept>

namespace amr {

AdaptiveRuntime::AdaptiveRuntime(RuntimeOptions options)
    : model_(options.ema_alpha, options.short_lifetime_threshold_ns, options.minimum_samples),
      temporary_(options.temporary_bytes),
      persistent_(options.persistent_bytes),
      general_(options.pool_chunk_bytes) {}

RoutingDecision AdaptiveRuntime::route_for(ContextId context) const {
    return choose_route(context, context == 0 ? LifetimePrediction{} : model_.predict(context));
}

RuntimeAllocation AdaptiveRuntime::allocate_with_decision(
    std::size_t bytes, std::size_t alignment, ContextId context) {
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) {
        throw std::invalid_argument("alignment must be a non-zero power of two");
    }
    const auto decision = route_for(context);
    RuntimeAllocation result{nullptr, decision, AllocationRoute::general};
    if (bytes == 0) {
        return result;
    }

    try {
        if (decision.preferred == AllocationRoute::temporary) {
            result.address = allocate_temporary(bytes, alignment, context);
        } else if (decision.preferred == AllocationRoute::persistent) {
            result.address = persistent_.allocate(bytes, alignment, context);
        }
    } catch (const std::bad_alloc&) {
        // An exhausted specialized arena can still be served by the general pool.
    }
    if (result.address == nullptr) {
        result.address = general_.allocate(bytes, alignment, context);
    } else {
        result.actual_route = decision.preferred;
    }

    if (context != 0) {
        try {
            (void)model_.on_allocate(result.address, context);
        } catch (...) {
            // Telemetry may be dropped without losing a successful allocation.
        }
    }
    return result;
}

void* AdaptiveRuntime::allocate(std::size_t bytes, std::size_t alignment, ContextId context) {
    return allocate_with_decision(bytes, alignment, context).address;
}

AMR_NOINLINE void* AdaptiveRuntime::allocate_with_context(
    std::size_t bytes, std::size_t alignment, std::uint32_t tag) {
    return allocate(bytes, alignment, make_context_id(AMR_CAPTURE_CALLER_IP(), bytes, tag));
}

void* AdaptiveRuntime::allocate_temporary(
    std::size_t bytes, std::size_t alignment, ContextId context) {
    constexpr std::size_t prefix = sizeof(AllocationMetadata) + sizeof(AllocationMetadata*);
    constexpr auto max = std::numeric_limits<std::size_t>::max();
    if (alignment - 1 > max - prefix || bytes > max - prefix - (alignment - 1)) {
        throw std::bad_alloc{};
    }
    std::size_t space = bytes + alignment - 1;
    auto* block = static_cast<std::byte*>(
        temporary_.allocate(prefix + space, alignof(AllocationMetadata)));
    auto* metadata = ::new (block) AllocationMetadata{
        AllocationMetadata::expected_magic, this, bytes, alignment,
        AllocationSource::temporary_bump, context};
    void* payload = block + prefix;
    (void)std::align(alignment, bytes, payload, space);
    store_allocation_metadata(payload, metadata);
    ++temporary_live_;
    return payload;
}

void AdaptiveRuntime::deallocate(void* address) noexcept {
    if (address == nullptr) {
        return;
    }
    auto* metadata = load_allocation_metadata(address);
    if (!is_valid_metadata(metadata)) {
        return;
    }
    const void* owner = metadata->owner;
    if (owner != this && owner != &general_ && owner != &persistent_) {
        return;
    }
    if (metadata->context_id != 0) {
        try {
            (void)model_.on_deallocate(address);
        } catch (...) {
            // Optional observations must never prevent storage from being freed.
        }
    }
    if (owner == this) {
        metadata->magic = 0;
        if (--temporary_live_ == 0) {
            temporary_.reset();
        }
    } else if (owner == &persistent_) {
        persistent_.deallocate(address);
    } else {
        general_.deallocate(address);
    }
}

} // namespace amr
