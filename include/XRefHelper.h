#pragma once
#include <cstdint>

#include "beatsaber-hook/utils.hpp"
#include "beatsaber-hook/capstone.hpp"

// Thin stateful wrapper around the beatsaber-hook capstone helpers for walking
// ARM64 code: follow branches with b()/bl(), then read PC-relative data with
// pcRelData(). cs::find_through_hooks transparently looks through flamingo
// hooks, so no HookTracker::GetOrig dance is needed anymore.
class XRefHelper {
public:
    void Init(const uint32_t *addr) { this->addr = addr; }

    // Easy init for a plain function pointer
    void Init(const void *addr) {
        this->addr = static_cast<const uint32_t *>(addr);
    }

    template <uint32_t n = 1, uint32_t rets = 0>
    const uint32_t *b() {
        auto found =
            cs::find_nth_b<n, false, rets == 0 ? -1 : static_cast<int>(rets)>(
                addr);
        if (!found.has_value()) {
            SAFE_ABORT("XRefHelper: could not find {}th b at {}", n,
                       fmt::ptr(addr));
        }
        addr = *found;
        return addr;
    }

    template <uint32_t n = 1, uint32_t rets = 0>
    const uint32_t *bl() {
        auto found =
            cs::find_nth_bl<n, false, rets == 0 ? -1 : static_cast<int>(rets)>(
                addr);
        if (!found.has_value()) {
            SAFE_ABORT("XRefHelper: could not find {}th bl at {}", n,
                       fmt::ptr(addr));
        }
        addr = *found;
        return addr;
    }

    template <uint32_t n = 1>
    void *pcRelData() {
        auto found = cs::getpcaddr<n, 1>(addr);
        if (!found.has_value()) {
            SAFE_ABORT("XRefHelper: could not find {}th pc relative data at {}",
                       n, fmt::ptr(addr));
        }
        return std::get<2>(*found);
    }

    template <typename T, uint32_t n = 1>
    T *pcRelData() {
        return reinterpret_cast<T *>(pcRelData<n>());
    }

    // The address to hand to INSTALL_HOOK for a direct hook. flamingo resolves
    // through existing hooks itself.
    void *hookable() const { return const_cast<uint32_t *>(addr); }

private:
    const uint32_t *addr;
};
