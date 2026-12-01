# Allocation contexts

`make_context_id` mixes the caller instruction address, exact requested byte count, and a caller-supplied 32-bit tag into a 64-bit key. `SizeClassPool::allocate_with_context` and `FreeListAllocator::allocate_with_context` capture the return address at a no-inline out-of-line entry point and store the resulting key in common allocation metadata. The explicit `allocate(..., context_id)` overload lets callers reuse a previously derived key.

A context ID is process-local. ASLR, compiler optimization, and binary changes can change it. Unsupported compilers use address zero, leaving request size and tag as the available features. Hash collisions are possible. The bump arena does not have per-object free metadata, so the current context-aware allocator calls apply to the pool and free-list allocator.
