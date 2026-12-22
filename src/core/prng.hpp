#pragma once
// =============================================================================
// src/core/prng.hpp — Cross-Platform Bit-Exact PCG32 + SplitMix64 PRNG
// =============================================================================
// 1. State Invariants:
//    - PCG32 stream increment `inc_` is ALWAYS odd (`(seq << 1u) | 1u`).
//    - Given identical seed and sequence, next_u32() / next_bounded() /
//      next_float01() produce 100% bit-exact identical outputs across MSVC,
//      GCC, AppleClang, and Emscripten Wasm.
// 2. Ownership & Boundaries:
//    - Pure value type; owns 16 bytes of state. Zero external dependencies.
// 3. Concurrency & Performance Contract:
//    - Hot-path safe: O(1), zero heap allocation, constexpr-capable, no global
//      mutable state (pass RNG explicitly by reference).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::uniform_int_distribution, std::uniform_real_distribution,
//      std::rand, or std::mt19937 anywhere in Golden Parabola.
//    - Do NOT share a single PRNG instance across threads without external sync.
// =============================================================================

#include "compat.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace gp {

[[nodiscard]] constexpr uint64_t splitmix64(uint64_t x) noexcept {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27U)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31U);
}

// Deterministic FNV-1a 64-bit hash for semantic IDs and Daily Seed strings
[[nodiscard]] constexpr uint64_t fnv1a_64(std::string_view text, uint64_t seed = 14695981039346656037ULL) noexcept {
    uint64_t h = seed;
    for (const char c : text) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= 1099511628211ULL;
    }
    return h;
}

class Pcg32 {
public:
    constexpr explicit Pcg32(uint64_t seed = 0x853c49e6748fea9bULL, uint64_t stream_seq = 0xda3e39cb94b95bdbULL) noexcept {
        reseed(seed, stream_seq);
    }

    constexpr void reseed(uint64_t seed, uint64_t stream_seq = 1ULL) noexcept {
        const uint64_t mixed_seed = splitmix64(seed);
        const uint64_t mixed_seq = splitmix64(stream_seq ^ 0xA5A5A5A5A5A5A5A5ULL);
        state_ = 0ULL;
        inc_ = (mixed_seq << 1U) | 1ULL;
        (void)next_u32();
        state_ += mixed_seed;
        (void)next_u32();
    }

    [[nodiscard]] constexpr uint32_t next_u32() noexcept {
        const uint64_t oldstate = state_;
        state_ = oldstate * 6364136223846793005ULL + inc_;
        const uint32_t xorshifted = static_cast<uint32_t>(((oldstate >> 18U) ^ oldstate) >> 27U);
        const uint32_t rot = static_cast<uint32_t>(oldstate >> 59U);
        return (xorshifted >> rot) | (xorshifted << ((0U - rot) & 31U));
    }

    [[nodiscard]] constexpr uint64_t next_u64() noexcept {
        const uint64_t hi = static_cast<uint64_t>(next_u32());
        const uint64_t lo = static_cast<uint64_t>(next_u32());
        return (hi << 32U) | lo;
    }

    // Unbiased Lemire-style fixed integer mapping in [0, bound)
    [[nodiscard]] constexpr uint32_t next_bounded(uint32_t bound) noexcept {
        if (bound <= 1U) return 0U;
        const uint32_t threshold = (0U - bound) % bound;
        for (;;) {
            const uint32_t r = next_u32();
            if (r >= threshold) {
                return r % bound;
            }
        }
    }

    [[nodiscard]] constexpr int32_t next_range_i32(int32_t min_inclusive, int32_t max_inclusive) noexcept {
        if (max_inclusive <= min_inclusive) return min_inclusive;
        const uint32_t span = static_cast<uint32_t>(
            static_cast<int64_t>(max_inclusive) - static_cast<int64_t>(min_inclusive) + 1LL);
        return static_cast<int32_t>(static_cast<int64_t>(min_inclusive) + static_cast<int64_t>(next_bounded(span)));
    }

    // Exact 24-bit mantissa float in [0.0f, 1.0f) — identical across all IEEE-754 platforms
    [[nodiscard]] constexpr float next_float01() noexcept {
        return static_cast<float>(next_u32() >> 8U) * (1.0f / 16777216.0f);
    }

    [[nodiscard]] constexpr float next_range_f(float lo, float hi) noexcept {
        return lo + (hi - lo) * next_float01();
    }

    [[nodiscard]] constexpr bool next_bool(float probability = 0.5f) noexcept {
        return next_float01() < probability;
    }

    // Fisher-Yates deterministic shuffle using fixed integer mapping
    template <typename T>
    constexpr void shuffle(std::span<T> items) noexcept {
        if (items.size() < 2U) return;
        for (std::size_t i = items.size() - 1U; i > 0U; --i) {
            const std::size_t j = static_cast<std::size_t>(next_bounded(static_cast<uint32_t>(i + 1U)));
            std::swap(items[i], items[j]);
        }
    }

    [[nodiscard]] constexpr uint64_t raw_state() const noexcept { return state_; }
    [[nodiscard]] constexpr uint64_t raw_inc() const noexcept { return inc_; }

private:
    uint64_t state_{0ULL};
    uint64_t inc_{1ULL};
};

// Compile-time verification that PCG32 is constexpr and deterministic
static_assert([]() constexpr {
    Pcg32 a(12345ULL, 67890ULL);
    Pcg32 b(12345ULL, 67890ULL);
    return a.next_u32() == b.next_u32() && a.next_bounded(15) < 15U;
}(), "Pcg32 must be constexpr deterministic");

} // namespace gp
