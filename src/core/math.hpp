#pragma once
// =============================================================================
// src/core/math.hpp — Minimal 3D Math, Column-Major Mat4 & Parallel Transport
// =============================================================================
// 1. State Invariants:
//    - Right-handed Y-up coordinate system: +X right, +Y up, -Z forward toward
//      the urinal back wall.
//    - Mat4 is stored in OpenGL column-major order (`m[col * 4 + row]`).
//    - ParallelTransportFrame maintains orthonormal (tangent, normal, binormal)
//      without gimbal-flip twisting along golden fluid ribbons.
// 2. Ownership & Boundaries:
//    - Pure POD/value types. Zero external math library dependencies (no GLM).
// 3. Concurrency & Performance Contract:
//    - Zero heap allocations; all vector operations are constexpr or inline.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT normalize near-zero vectors without safe fallback.
//    - Do NOT use look-at Euler frames to extrude fluid ribbons (causes 180-deg
//      flip artifacts near vertical tangent); always use Parallel Transport.
// =============================================================================

#include "compat.hpp"

#include <cmath>
#include <cstdint>

namespace gp {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kHalfPi = 1.57079632679489661923f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

struct Vec2 {
    float x{0.0f};
    float y{0.0f};

    constexpr Vec2() noexcept = default;
    constexpr Vec2(float x_, float y_) noexcept : x(x_), y(y_) {}

    constexpr Vec2 operator+(Vec2 r) const noexcept { return {x + r.x, y + r.y}; }
    constexpr Vec2 operator-(Vec2 r) const noexcept { return {x - r.x, y - r.y}; }
    constexpr Vec2 operator*(float s) const noexcept { return {x * s, y * s}; }
};

struct Vec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    constexpr Vec3() noexcept = default;
    constexpr Vec3(float x_, float y_, float z_) noexcept : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(Vec3 r) const noexcept { return {x + r.x, y + r.y, z + r.z}; }
    constexpr Vec3 operator-(Vec3 r) const noexcept { return {x - r.x, y - r.y, z - r.z}; }
    constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float s) const noexcept { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(float s) const noexcept { return {x / s, y / s, z / s}; }
    constexpr Vec3& operator+=(Vec3 r) noexcept { x += r.x; y += r.y; z += r.z; return *this; }
    constexpr Vec3& operator-=(Vec3 r) noexcept { x -= r.x; y -= r.y; z -= r.z; return *this; }
    constexpr Vec3& operator*=(float s) noexcept { x *= s; y *= s; z *= s; return *this; }
};

struct Vec4 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float w{1.0f};

    constexpr Vec4() noexcept = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) noexcept : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(Vec3 v, float w_) noexcept : x(v.x), y(v.y), z(v.z), w(w_) {}
};

[[nodiscard]] constexpr Vec3 operator*(float s, Vec3 v) noexcept { return v * s; }
[[nodiscard]] constexpr float dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
[[nodiscard]] constexpr Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
[[nodiscard]] constexpr float length_sq(Vec3 v) noexcept { return dot(v, v); }
[[nodiscard]] inline float length(Vec3 v) noexcept { return std::sqrt(length_sq(v)); }
[[nodiscard]] inline float distance(Vec3 a, Vec3 b) noexcept { return length(a - b); }

[[nodiscard]] inline Vec3 normalize_safe(Vec3 v, Vec3 fallback = {0.0f, 1.0f, 0.0f}) noexcept {
    const float len_sq = length_sq(v);
    if (len_sq <= 1e-12f) return fallback;
    return v * (1.0f / std::sqrt(len_sq));
}

[[nodiscard]] constexpr Vec3 lerp_v3(Vec3 a, Vec3 b, float t) noexcept {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// Column-major 4x4 matrix (OpenGL / WebGL2 compatible)
struct Mat4 {
    float m[16]{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    [[nodiscard]] static constexpr Mat4 identity() noexcept { return Mat4{}; }

    [[nodiscard]] static constexpr Mat4 translate(Vec3 t) noexcept {
        Mat4 r{};
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    [[nodiscard]] static constexpr Mat4 scale(Vec3 s) noexcept {
        Mat4 r{};
        r.m[0] = s.x;
        r.m[5] = s.y;
        r.m[10] = s.z;
        return r;
    }

    [[nodiscard]] static inline Mat4 rotate_y(float rad) noexcept {
        Mat4 r{};
        const float c = std::cos(rad);
        const float s = std::sin(rad);
        r.m[0] = c;  r.m[8] = s;
        r.m[2] = -s; r.m[10] = c;
        return r;
    }

    [[nodiscard]] static inline Mat4 rotate_x(float rad) noexcept {
        Mat4 r{};
        const float c = std::cos(rad);
        const float s = std::sin(rad);
        r.m[5] = c;  r.m[9] = -s;
        r.m[6] = s;  r.m[10] = c;
        return r;
    }

    [[nodiscard]] static inline Mat4 rotate_z(float rad) noexcept {
        Mat4 r{};
        const float c = std::cos(rad);
        const float s = std::sin(rad);
        r.m[0] = c;  r.m[4] = -s;
        r.m[1] = s;  r.m[5] = c;
        return r;
    }

    [[nodiscard]] static inline Mat4 perspective(float fov_y_rad, float aspect, float z_near, float z_far) noexcept {
        Mat4 r{};
        for (float& v : r.m) v = 0.0f;
        const float f = 1.0f / std::tan(fov_y_rad * 0.5f);
        const float safe_aspect = aspect > 0.01f ? aspect : 1.0f;
        r.m[0] = f / safe_aspect;
        r.m[5] = f;
        r.m[10] = (z_far + z_near) / (z_near - z_far);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * z_far * z_near) / (z_near - z_far);
        return r;
    }

    [[nodiscard]] static inline Mat4 ortho(float l, float r_val, float b, float t, float n, float f) noexcept {
        Mat4 res{};
        res.m[0] = 2.0f / (r_val - l);
        res.m[5] = 2.0f / (t - b);
        res.m[10] = -2.0f / (f - n);
        res.m[12] = -(r_val + l) / (r_val - l);
        res.m[13] = -(t + b) / (t - b);
        res.m[14] = -(f + n) / (f - n);
        return res;
    }

    [[nodiscard]] static inline Mat4 look_at(Vec3 eye, Vec3 center, Vec3 up) noexcept {
        const Vec3 f = normalize_safe(center - eye, {0.0f, 0.0f, -1.0f});
        const Vec3 s = normalize_safe(cross(f, up), {1.0f, 0.0f, 0.0f});
        const Vec3 u = cross(s, f);

        Mat4 r{};
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -dot(s, eye);
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -dot(u, eye);
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot(f, eye);
        r.m[3] = 0.0f; r.m[7] = 0.0f; r.m[11] = 0.0f; r.m[15] = 1.0f;
        return r;
    }
};

[[nodiscard]] constexpr Mat4 operator*(const Mat4& a, const Mat4& b) noexcept {
    Mat4 r{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r.m[col * 4 + row] =
                a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    return r;
}

// Parallel Transport Frame for twist-free golden fluid ribbon extrusion
struct ParallelTransportFrame {
    Vec3 tangent{0.0f, 0.0f, -1.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    Vec3 binormal{1.0f, 0.0f, 0.0f};

    static ParallelTransportFrame init(Vec3 t0) noexcept {
        ParallelTransportFrame f{};
        f.tangent = normalize_safe(t0, {0.0f, 0.0f, -1.0f});
        const Vec3 ref = (std::fabs(f.tangent.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        f.binormal = normalize_safe(cross(f.tangent, ref), {1.0f, 0.0f, 0.0f});
        f.normal = normalize_safe(cross(f.binormal, f.tangent), {0.0f, 1.0f, 0.0f});
        return f;
    }

    void advance(Vec3 next_tangent) noexcept {
        const Vec3 t_new = normalize_safe(next_tangent, tangent);
        const Vec3 axis = cross(tangent, t_new);
        const float sin_a = length(axis);
        const float cos_a = clamp_val(dot(tangent, t_new), -1.0f, 1.0f);

        if (sin_a > 1e-5f) {
            const Vec3 k = axis * (1.0f / sin_a);
            // Rodrigues rotation of normal around k by angle acos(cos_a)
            normal = normal * cos_a + cross(k, normal) * sin_a + k * (dot(k, normal) * (1.0f - cos_a));
        }
        // Re-orthonormalize to prevent drift
        normal = normalize_safe(normal - t_new * dot(normal, t_new), normal);
        binormal = normalize_safe(cross(t_new, normal), binormal);
        tangent = t_new;
    }
};

// 2D-in-XZ rigid transform matching Mat4::translate(pos) * Mat4::rotate_y(yaw)
struct Pose2D {
    Vec3 pos{};
    float yaw{0.0f};

    [[nodiscard]] inline Vec3 dir_to_world(Vec3 local_dir) const noexcept {
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        return {local_dir.x * c + local_dir.z * s, local_dir.y, -local_dir.x * s + local_dir.z * c};
    }

    [[nodiscard]] inline Vec3 dir_to_local(Vec3 world_dir) const noexcept {
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        return {world_dir.x * c - world_dir.z * s, world_dir.y, world_dir.x * s + world_dir.z * c};
    }

    [[nodiscard]] inline Vec3 to_world(Vec3 local_pt) const noexcept {
        return pos + dir_to_world(local_pt);
    }

    [[nodiscard]] inline Vec3 to_local(Vec3 world_pt) const noexcept {
        return dir_to_local(world_pt - pos);
    }

    [[nodiscard]] inline Mat4 to_mat4() const noexcept {
        return Mat4::translate(pos) * Mat4::rotate_y(yaw);
    }
};

static_assert(sizeof(Vec3) == 12, "Vec3 must remain tightly packed for GPU VBO upload");
static_assert(sizeof(Mat4) == 64, "Mat4 must remain tightly packed for GL uniforms");

} // namespace gp
