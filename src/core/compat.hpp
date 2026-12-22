#pragma once
// =============================================================================
// src/core/compat.hpp — C++23 / Optional C++26 Shim & No-Exception Result Type
// =============================================================================
// 1. State Invariants:
//    - Result<T, E> is always in exactly one state: holding a valid value T or
//      an error E; accessing value() when !ok() triggers GP_ASSERT.
//    - All compile-time feature macros resolve deterministically on MSVC, GCC,
//      AppleClang, and Emscripten.
// 2. Ownership & Boundaries:
//    - Value-semantic, header-only compatibility shim. Zero OS, SDL, GL, or
//      audio library dependencies.
// 3. Concurrency & Performance Contract:
//    - All helpers are thread-safe, lock-free, and constexpr where possible.
//    - Never throws C++ exceptions; designed for -fno-exceptions & JSON_NOEXCEPTION.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT include <iostream>, <regex>, or platform headers here.
//    - Do NOT throw exceptions or assume std::expected exists on every target
//      without feature-test verification.
// =============================================================================

#include <cassert>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
#include <expected>
#define GP_HAS_STD_EXPECTED 1
#else
#define GP_HAS_STD_EXPECTED 0
#endif

#if defined(GP_CPP26_REQUESTED) && defined(__cpp_static_assert) && __cpp_static_assert >= 202306L
#define GP_HAS_CPP26_STATIC_ASSERT_MSG 1
#else
#define GP_HAS_CPP26_STATIC_ASSERT_MSG 0
#endif

#if defined(_MSC_VER)
#define GP_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define GP_FORCE_INLINE inline __attribute__((always_inline))
#else
#define GP_FORCE_INLINE inline
#endif

namespace gp {

inline void assert_fail(const char* expr, const char* reason, const char* file, int line) noexcept {
    std::fprintf(stderr, "[GP_ASSERT FAILED] %s:%d\n  Expression: %s\n  Reason: %s\n",
                 file, line, expr, reason);
    std::fflush(stderr);
    std::abort();
}

#define GP_ASSERT(expr, reason)                                                        \
    do {                                                                               \
        if (!(expr)) [[unlikely]] {                                                    \
            ::gp::assert_fail(#expr, (reason), __FILE__, __LINE__);                    \
        }                                                                              \
    } while (false)

// Lightweight zero-exception Result<T, E> compatible across MSVC/GCC/Clang/Emscripten
template <typename T, typename E = std::string>
class Result {
public:
    static constexpr Result ok(T value) noexcept(std::is_nothrow_move_constructible_v<T>) {
        return Result(std::in_place_index<0>, std::move(value));
    }

    static constexpr Result err(E error) noexcept(std::is_nothrow_move_constructible_v<E>) {
        return Result(std::in_place_index<1>, std::move(error));
    }

    [[nodiscard]] constexpr bool has_value() const noexcept { return storage_.index() == 0; }
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return has_value(); }

    [[nodiscard]] constexpr T& value() noexcept {
        GP_ASSERT(has_value(), "Attempted to read value() from an error Result");
        return std::get<0>(storage_);
    }

    [[nodiscard]] constexpr const T& value() const noexcept {
        GP_ASSERT(has_value(), "Attempted to read value() from an error Result");
        return std::get<0>(storage_);
    }

    [[nodiscard]] constexpr E& error() noexcept {
        GP_ASSERT(!has_value(), "Attempted to read error() from an ok Result");
        return std::get<1>(storage_);
    }

    [[nodiscard]] constexpr const E& error() const noexcept {
        GP_ASSERT(!has_value(), "Attempted to read error() from an ok Result");
        return std::get<1>(storage_);
    }

    [[nodiscard]] constexpr T value_or(T fallback) const {
        return has_value() ? std::get<0>(storage_) : std::move(fallback);
    }

private:
    template <std::size_t I, typename... Args>
    explicit constexpr Result(std::in_place_index_t<I> idx, Args&&... args)
        : storage_(idx, std::forward<Args>(args)...) {}

    std::variant<T, E> storage_;
};

template <typename E>
class Result<void, E> {
public:
    static Result ok() noexcept { return Result(); }
    static Result err(E error) { return Result(std::move(error)); }

    [[nodiscard]] bool has_value() const noexcept { return ok_; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok_; }
    [[nodiscard]] const E& error() const noexcept {
        GP_ASSERT(!ok_, "Attempted to read error() from ok Result<void>");
        return error_;
    }

private:
    Result() noexcept : ok_(true) {}
    explicit Result(E e) : ok_(false), error_(std::move(e)) {}
    bool ok_{true};
    E error_{};
};

template <typename T>
concept Arithmetic = std::is_arithmetic_v<T>;

template <Arithmetic T>
[[nodiscard]] constexpr T clamp_val(T v, T lo, T hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

[[nodiscard]] constexpr float lerp_f(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

[[nodiscard]] constexpr float smoothstep_f(float edge0, float edge1, float x) noexcept {
    if (edge1 <= edge0) return x >= edge1 ? 1.0f : 0.0f;
    const float t = clamp_val((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace gp
