# Adaptive runtime

Pass a stable context to `AdaptiveRuntime::allocate` or use `allocate_with_context`
to capture the caller address and hash it with the request size and tag. Context
zero disables learning. `route_for` exposes the policy and its evidence.
`allocate_with_decision` returns that decision alongside the route that actually
served the request. The general route includes the pool's system allocation path.

The general pool serves requests until the model has enough completed samples.
A short prediction prefers the bump arena and a long prediction prefers the
coalescing free list. If the preferred arena cannot fit the request, the runtime
tries the general pool. Deallocation follows the recorded owner, even if the
prediction later changes.

The bump arena reuses its space when all of its routed allocations have been
freed. A single surviving object can pin the used portion. The arena's capacity
bounds this cost, and later requests can fall back to the pool. Callers still
destroy their objects before freeing their storage.

A runtime must outlive its allocations and needs external synchronization if
shared between threads. Lifetime observations are best effort if telemetry runs
out of memory. The model's maps still grow with active observations and distinct
contexts. Its latency and the effect of the routing policy need workload data.
