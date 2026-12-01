#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_MSC_VER)
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#define AMR_CAPTURE_CALLER_IP() reinterpret_cast<std::uintptr_t>(_ReturnAddress())
#define AMR_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define AMR_CAPTURE_CALLER_IP() reinterpret_cast<std::uintptr_t>(__builtin_extract_return_addr(__builtin_return_address(0)))
#define AMR_NOINLINE __attribute__((noinline))
#else
#define AMR_CAPTURE_CALLER_IP() std::uintptr_t{0}
#define AMR_NOINLINE
#endif

namespace amr {

using ContextId = std::uint64_t;

// Mixes caller address, exact request size, and an optional caller tag into a
// process-local key. Use AMR_CAPTURE_CALLER_IP() at a non-inlined allocator entry.
[[nodiscard]] inline ContextId make_context_id(
    std::uintptr_t caller_ip,
    std::size_t requested_bytes,
    std::uint32_t tag = 0) noexcept {
    std::uint64_t value = static_cast<std::uint64_t>(caller_ip);
    value ^= static_cast<std::uint64_t>(requested_bytes) + 0x9E3779B97F4A7C15ULL +
             (value << 6) + (value >> 2);
    value ^= static_cast<std::uint64_t>(tag) * 0xD6E8FEB86659FD93ULL;
    value ^= value >> 30;
    value *= 0xBF58476D1CE4E5B9ULL;
    value ^= value >> 27;
    value *= 0x94D049BB133111EBULL;
    value ^= value >> 31;
    return value;
}

} // namespace amr
