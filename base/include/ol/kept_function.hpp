#pragma once

#include "ol/types.hpp"

namespace ol::detail {

/* A function to run later. There is no memory to ask for, so a lambda is copied into this. */
class KeptFunction {
  public:
    static constexpr size_t mostBytes = 32;

    constexpr KeptFunction() = default;

    template <typename Function>
    explicit KeptFunction(const Function &function)
        : run_([](const void *kept) { (*static_cast<const Function *>(kept))(); }) {
        static_assert(sizeof(Function) <= mostBytes, "it can remember 32 bytes, such as two entities or two positions");
        static_assert(__is_trivially_copyable(Function), "it can only remember plain values, such as an entity");
        __builtin_memcpy(kept_, static_cast<const void *>(&function), sizeof function);
    }

    void operator()() const { run_(kept_); }

  private:
    alignas(16) uint8_t kept_[mostBytes] = {};
    void (*run_)(const void *kept) = nullptr;
};

} // namespace ol::detail
