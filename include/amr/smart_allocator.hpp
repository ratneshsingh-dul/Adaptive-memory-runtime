#pragma once

#include "amr/adaptive_runtime.hpp"

#include <limits>
#include <new>
#include <type_traits>

namespace amr {

// The runtime must outlive every container that uses this allocator.
template<class T>
class SmartAllocator {
public:
    using value_type = T;
    using is_always_equal = std::false_type;

    explicit SmartAllocator(AdaptiveRuntime& runtime, std::uint32_t tag = 0) noexcept
        : runtime_(&runtime), tag_(tag) {}

    template<class U>
    SmartAllocator(const SmartAllocator<U>& other) noexcept
        : runtime_(other.runtime_), tag_(other.tag_) {}

    [[nodiscard]] T* allocate(std::size_t count) {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            throw std::bad_array_new_length{};
        }
        const std::size_t bytes = count * sizeof(T);
        const auto context = make_context_id(0, bytes, tag_);
        return static_cast<T*>(runtime_->allocate(bytes, alignof(T), context));
    }

    void deallocate(T* address, std::size_t) noexcept {
        runtime_->deallocate(address);
    }

    template<class U>
    [[nodiscard]] bool operator==(const SmartAllocator<U>& other) const noexcept {
        return runtime_ == other.runtime_;
    }

private:
    template<class>
    friend class SmartAllocator;

    AdaptiveRuntime* runtime_;
    std::uint32_t tag_;
};

} // namespace amr
