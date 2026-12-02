# Concurrency policy

The bump arena, size-class pool, and free-list allocator are single-threaded components. Their allocation, deallocation, reset, and statistics operations require external synchronization when shared across threads. The current API does not implement thread-local caches or remote-free queues, so callers must return an allocation to its owning allocator under the same synchronization policy.

`LifetimeModel` protects its active-allocation and context maps with a `std::shared_mutex`; this makes telemetry calls safe to use concurrently. AdaptiveRuntime also requires external synchronization because its arenas and ownership counters are shared within the instance. Prediction takes a shared lock and a lifetime update takes a unique lock, so the latency goal must be measured under the intended contention pattern. No sub-20-nanosecond guarantee is made by the implementation.
