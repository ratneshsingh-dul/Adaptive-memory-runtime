#pragma once

#include "amr/lifetime_model.hpp"

namespace amr {

enum class AllocationRoute {
    general,
    temporary,
    persistent
};

enum class RoutingReason {
    no_context,
    insufficient_samples,
    predicted_short,
    predicted_long
};

struct RoutingDecision {
    AllocationRoute preferred;
    RoutingReason reason;
    LifetimePrediction prediction;
};

[[nodiscard]] inline RoutingDecision choose_route(
    ContextId context, LifetimePrediction prediction) noexcept {
    if (context == 0) {
        return {AllocationRoute::general, RoutingReason::no_context, {}};
    }
    switch (prediction.classification) {
    case LifetimeClass::short_lived:
        return {AllocationRoute::temporary, RoutingReason::predicted_short, prediction};
    case LifetimeClass::long_lived:
        return {AllocationRoute::persistent, RoutingReason::predicted_long, prediction};
    default:
        return {AllocationRoute::general, RoutingReason::insufficient_samples, prediction};
    }
}

} // namespace amr
