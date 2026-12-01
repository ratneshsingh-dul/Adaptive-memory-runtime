# Allocator accounting

The demo prints one snapshot from each arena. Counters only include successful operations.

- `allocation_count` and `deallocation_count` are cumulative successful calls.
- `live_allocations` and `requested_live_bytes` describe outstanding user requests. A bump reset clears both live values at once; it does not add one free per object.
- `reserved_bytes` reports the memory currently retained by the allocator. For the size-class pool this includes mapped chunks plus live system-fallback blocks.
- `reusable_free_bytes` describes capacity available for another request. It means the unused tail for the bump arena, whole free slots for the size-class pool, and free block spans (including headers) for the free-list allocator.
- `fallback_allocation_count` is cumulative and counts large requests sent through the system allocator.
- `reset_count` applies to the bump arena.

These numbers describe different layouts and should not be compared as if every free byte could serve every request. In particular, size-class free bytes do not include unusable chunk tails, and free-list spans include allocator metadata. Requested live bytes exclude alignment padding and headers.
