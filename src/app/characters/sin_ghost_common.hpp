#pragma once
// =============================================================================
// src/app/characters/sin_ghost_common.hpp — Shared High-Craft SDF/Parametric
//   Building Blocks for the Seven Deadly Sins Urban Anomaly Ghost Girls
// =============================================================================
// Provides fast SDF sampling, parallel-transport tubes, double-sided ribbons,
// smooth hair crown domes, curved-spline bare arms & articulated 5-finger hands,
// footwear / barefoot builders, translucent hover ripple pools & sparkle VFX.
// Zero heap bloat in render loop; strictly -fno-exceptions / -Werror clean!
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"
#include "app/skin_compression.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app::sin_ghost {

inline constexpr float kChSatin    = 3.92f;
inline constexpr float kChTulle    = 4.75f;
inline constexpr float kChMetal    = 6.00f;
inline constexpr float kChStocking = 7.00f;

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

[[nodiscard]] inline Vec4 mix_v4(Vec4 a, Vec4 b, float t) noexcept {
    const float c = clamp_val(t, 0.0f, 1.0f);
    return {
        lerp_f(a.x, b.x, c),
        lerp_f(a.y, b.y, c),
        lerp_f(a.z, b.z, c),
        lerp_f(a.w, b.w, c)
    };
}

// Fast outward radial sampler on torso shell SDF (coarse 0.010 m + 10 bisection steps -> <0.02 mm!)
[[nodiscard]] inline float sample_torso_r(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x_for(y, gp), y, bunny_sdf::spine_z_for(y, gp)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.28f * std::fmax(1.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale));
    float r_lo = 0.014f, r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.014f; r -= 0.010f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.010f);
            hit = true;
            break;
        }
    }
    if (!hit) return 0.055f;
    for (int it = 0; it < 10; ++it) {
        const float rm = 0.5f * (r_lo + r_hi);
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * rm, gp) <= 0.0f) r_lo = rm;
        else r_hi = rm;
    }
    return 0.5f * (r_lo + r_hi);
}

[[nodiscard]] inline Vec3 sample_torso_pt(
    float theta, float y, float offset, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const float sx = bunny_sdf::spine_x_for(y, gp);
    const float sz = bunny_sdf::spine_z_for(y, gp);
    const float st = std::sin(theta), ct = std::cos(theta);
    float r = sample_torso_r(theta, y, gp) + offset;
    for (int it = 0; it < 3; ++it) {
        const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * r, y, sz + ct * r}, gp);
        if (d >= offset - 0.0004f) break;
        r += (offset + 0.0005f - d) * 1.10f;
    }
    return {sx + st * r, y, sz + ct * r};
}

// Upper-body full SDF sampler (includes deltoid arm sockets so shoulder garments never clip!)
[[nodiscard]] inline Vec3 sample_upper_body_pt(
    float theta, float y, float offset, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const float sx = bunny_sdf::spine_x_for(y, gp);
    const float sz = bunny_sdf::spine_z_for(y, gp);
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.30f * std::fmax(1.0f, gp.body.shoulder_width_scale);
    float r_lo = 0.014f, r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.014f; r -= 0.010f) {
        if (bunny_sdf::evaluate_body_sdf({sx + dir.x * r, y, sz + dir.z * r}, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.010f);
            hit = true;
            break;
        }
    }
    float r = hit ? 0.5f * (r_lo + r_hi) : 0.055f;
    if (hit) {
        for (int it = 0; it < 10; ++it) {
            const float rm = 0.5f * (r_lo + r_hi);
            if (bunny_sdf::evaluate_body_sdf({sx + dir.x * rm, y, sz + dir.z * rm}, gp) <= 0.0f) r_lo = rm;
            else r_hi = rm;
        }
        r = 0.5f * (r_lo + r_hi);
    }
    Vec3 p{sx + dir.x * (r + offset), y, sz + dir.z * (r + offset)};
    for (int it = 0; it < 4; ++it) {
        const float d = bunny_sdf::evaluate_body_sdf(p, gp);
        if (d >= offset - 0.0004f) break;
        const Vec3 g = normalize_safe(bunny_sdf::evaluate_body_grad(p, gp), dir);
        p = p + g * (offset + 0.0006f - d);
    }
    return p;
}

// Strip legacy SDF tray arms, apply ghostly porcelain skin tone & disable bunny fishnets
inline std::size_t prepare_ghost_base_body(
    MeshData& m, Vec4 skin_col, bool disable_fishnets = true)
{
    if (m.vertices.size() > bunny_sdf::kParametricArmVertCount) {
        const std::size_t keep = m.vertices.size() - bunny_sdf::kParametricArmVertCount;
        const auto& probe = m.vertices[keep];
        if (probe.uv.x > 0.9f && probe.uv.x < 1.1f && probe.uv.y > 0.9f) {
            std::vector<uint32_t> filtered;
            filtered.reserve(m.indices.size());
            for (std::size_t k = 0; k + 2u < m.indices.size(); k += 3u) {
                const uint32_t a = m.indices[k], b = m.indices[k + 1u], c = m.indices[k + 2u];
                if (a < keep && b < keep && c < keep) {
                    filtered.push_back(a); filtered.push_back(b); filtered.push_back(c);
                }
            }
            m.indices.swap(filtered);
            m.vertices.resize(keep);
        }
    }
    const std::size_t body_skin_end = m.vertices.size();
    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            v.color = skin_col;
            if (disable_fishnets && v.pos.y < 0.985f) {
                v.uv = {1.0f, 0.95f};
            }
        }
    }
    return body_skin_end;
}

// Smooth swept tube along arbitrary 3D polyline with parallel-transport frame
inline void append_tube(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<float>& rads,
    int radial_segs, Vec4 col_start, Vec4 col_end, Vec2 uv,
    bool cap_start = true, bool cap_end = true)
{
    const std::size_t n = pts.size();
    if (n < 2u || rads.size() != n) return;
    radial_segs = std::max(5, radial_segs);

    Vec3 prev_t = normalize_safe(pts[1] - pts[0], {0.0f, 1.0f, 0.0f});
    const Vec3 ref = (std::fabs(prev_t.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    Vec3 fu = normalize_safe(cross(ref, prev_t), {1.0f, 0.0f, 0.0f});
    Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});

    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n - 1u);
        const std::size_t ip = (i > 0u) ? (i - 1u) : 0u;
        const std::size_t in = (i + 1u < n) ? (i + 1u) : (n - 1u);
        const Vec3 tang = normalize_safe(pts[in] - pts[ip], prev_t);
        fu = normalize_safe(fu - tang * dot(fu, tang), fu);
        fv = normalize_safe(cross(tang, fu), fv);
        prev_t = tang;
        const float r = std::fmax(rads[i], 0.0005f);
        const Vec4 col = mix_v4(col_start, col_end, t);
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(radial_segs));
            const Vec3 dir = normalize_safe(fu * std::cos(ang) + fv * std::sin(ang), fu);
            m.vertices.push_back({pts[i] + dir * r, dir, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(radial_segs + 1);
    for (std::size_t i = 0; i + 1u < n; ++i) {
        for (int s = 0; s < radial_segs; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
    auto emit_cap = [&](std::size_t idx, bool at_end) {
        const Vec3 tang = normalize_safe(at_end ? (pts[idx] - pts[idx - 1u]) : (pts[idx] - pts[idx + 1u]),
                                         {0.0f, at_end ? 1.0f : -1.0f, 0.0f});
        const Vec4 cc = at_end ? col_end : col_start;
        const uint32_t ci = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({pts[idx] + tang * (rads[idx] * 0.45f), tang, cc, uv});
        const uint32_t rb = base + static_cast<uint32_t>(idx) * stride;
        for (int s = 0; s < radial_segs; ++s) {
            if (at_end) {
                m.indices.push_back(rb + static_cast<uint32_t>(s));
                m.indices.push_back(ci);
                m.indices.push_back(rb + static_cast<uint32_t>(s + 1));
            } else {
                m.indices.push_back(rb + static_cast<uint32_t>(s + 1));
                m.indices.push_back(ci);
                m.indices.push_back(rb + static_cast<uint32_t>(s));
            }
        }
    };
    if (cap_start) emit_cap(0u, false);
    if (cap_end)   emit_cap(n - 1u, true);
}

// Closed torus/ring tube around arbitrary center & normal axis
inline void append_ring(
    MeshData& m, Vec3 center, Vec3 axis, float major_r, float minor_r,
    int major_segs, int minor_segs, Vec4 col, Vec2 uv)
{
    const Vec3 ax = normalize_safe(axis, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(ax.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u1 = normalize_safe(cross(ref, ax), {1.0f, 0.0f, 0.0f});
    const Vec3 u2 = normalize_safe(cross(ax, u1), {0.0f, 1.0f, 0.0f});
    std::vector<Vec3> pts;
    pts.reserve(static_cast<std::size_t>(major_segs + 1));
    for (int i = 0; i <= major_segs; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(major_segs));
        pts.push_back(center + (u1 * std::cos(a) + u2 * std::sin(a)) * major_r);
    }
    append_tube(m, pts, std::vector<float>(pts.size(), minor_r), minor_segs, col, col, uv, false, false);
}

// Crisp faceted 3D diamond / crystal shard
inline void append_diamond_shard(
    MeshData& m, Vec3 center, Vec3 up_axis, Vec3 right_axis,
    float half_h, float half_w, float half_d, Vec4 col_top, Vec4 col_bot, Vec2 uv)
{
    const Vec3 ua = normalize_safe(up_axis, {0.0f, 1.0f, 0.0f});
    const Vec3 ra = normalize_safe(right_axis - ua * dot(right_axis, ua), {1.0f, 0.0f, 0.0f});
    const Vec3 fa = normalize_safe(cross(ra, ua), {0.0f, 0.0f, 1.0f});

    const Vec3 top = center + ua * half_h;
    const Vec3 bot = center - ua * half_h;
    const Vec3 ring[4] = {
        center + ra * half_w,
        center + fa * half_d,
        center - ra * half_w,
        center - fa * half_d
    };
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c, Vec4 col) {
        const Vec3 fn = normalize_safe(cross(b - a, c - a), ua);
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({a, fn, col, uv});
        m.vertices.push_back({b, fn, col, uv});
        m.vertices.push_back({c, fn, col, uv});
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
    };
    for (int k = 0; k < 4; ++k) {
        const Vec3& p0 = ring[k];
        const Vec3& p1 = ring[(k + 1) % 4];
        tri(top, p0, p1, col_top);
        tri(bot, p1, p0, col_bot);
    }
}

// Double-sided flat polygon quad (for shards, feathers, mirrors, banners, glowing petals)
inline void append_quad_2sided(
    MeshData& m, Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, Vec4 col, Vec2 uv)
{
    const Vec3 fn = normalize_safe(cross(p1 - p0, p2 - p0), {0.0f, 0.0f, 1.0f});
    const uint32_t b0 = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({p0, fn, col, uv});
    m.vertices.push_back({p1, fn, col, uv});
    m.vertices.push_back({p2, fn, col, uv});
    m.vertices.push_back({p3, fn, col, uv});
    m.indices.push_back(b0 + 0u); m.indices.push_back(b0 + 1u); m.indices.push_back(b0 + 2u);
    m.indices.push_back(b0 + 0u); m.indices.push_back(b0 + 2u); m.indices.push_back(b0 + 3u);

    const Vec3 bn = fn * -1.0f;
    const uint32_t b1 = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({p0, bn, col, uv});
    m.vertices.push_back({p1, bn, col, uv});
    m.vertices.push_back({p2, bn, col, uv});
    m.vertices.push_back({p3, bn, col, uv});
    m.indices.push_back(b1 + 0u); m.indices.push_back(b1 + 2u); m.indices.push_back(b1 + 1u);
    m.indices.push_back(b1 + 0u); m.indices.push_back(b1 + 3u); m.indices.push_back(b1 + 2u);
}

// Smooth volumetric hair crown dome (18x26, zero NaN poles, clean Angel Ring hair UVs!)
inline void append_hair_crown_dome(
    MeshData& m, Vec3 head_c, Vec4 col_root, Vec4 col_mid,
    float rx = 0.112f, float ry = 0.112f, float rz = 0.116f)
{
    static constexpr int kLat = 16;
    static constexpr int kLon = 24;
    const Vec3 c{head_c.x, head_c.y + 0.028f, head_c.z - 0.015f};
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int il = 0; il <= kLat; ++il) {
        const float u = static_cast<float>(il) / static_cast<float>(kLat); // 0=top crown, 1=lower nape
        const float phi = lerp_f(0.06f, 2.08f, u);
        const float sp = std::sin(phi), cp = std::cos(phi);
        const Vec4 col = mix_v4(col_root, col_mid, u * 0.65f);
        for (int j = 0; j <= kLon; ++j) {
            const float th = kTwoPi * (static_cast<float>(j) / static_cast<float>(kLon));
            const float st = std::sin(th), ct = std::cos(th);
            // Pull lower front edge upward behind forehead so dome never masks the face texture!
            const float front_w = bunny_sdf::smoothstep_f(0.15f, 0.85f, ct);
            const float y_lift = front_w * 0.055f * u * u;
            const Vec3 loc{st * sp * rx, cp * ry + y_lift, ct * sp * rz};
            const Vec3 nrm = normalize_safe({loc.x / rx, loc.y / ry, loc.z / rz}, {0.0f, 1.0f, 0.0f});
            m.vertices.push_back({c + loc, nrm, col, {2.0f, clamp_val(u * 0.72f, 0.02f, 0.96f)}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kLon + 1);
    for (int il = 0; il < kLat; ++il) {
        for (int j = 0; j < kLon; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(il) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u, cc = a + stride, d = cc + 1u;
            m.indices.push_back(a); m.indices.push_back(cc); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d);  m.indices.push_back(b);
        }
    }
}

// Translucent ghostly floor water-ripple & swirling mist pool (`CHANNEL F2`)
inline void append_hover_mist_pool(
    MeshData& sheer, float hover_h, Vec4 core_col, Vec4 rim_col, float radius_scale = 1.0f)
{
    if (hover_h < 0.004f) return;
    const float rs = clamp_val(radius_scale, 0.4f, 2.2f);
    // Concentric glowing ripple rings hovering 8-14 mm above y = 0
    for (int ri = 0; ri < 3; ++ri) {
        const float r0 = (0.16f + static_cast<float>(ri) * 0.11f) * rs;
        const float r1 = r0 + 0.024f * rs;
        const float y  = 0.008f + static_cast<float>(ri) * 0.003f;
        const float a_mul = 1.0f - static_cast<float>(ri) * 0.28f;
        const Vec4 col_in{core_col.x, core_col.y, core_col.z, clamp_val(core_col.w * a_mul, 0.05f, 0.85f)};
        const Vec4 col_out{rim_col.x, rim_col.y, rim_col.z, clamp_val(rim_col.w * a_mul * 0.55f, 0.03f, 0.70f)};
        static constexpr int kSegs = 36;
        const uint32_t base = static_cast<uint32_t>(sheer.vertices.size());
        for (int s = 0; s <= kSegs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSegs));
            const float ca = std::cos(ang), sa = std::sin(ang);
            sheer.vertices.push_back({{ca * r0, y, sa * r0}, {0.0f, 1.0f, 0.0f}, col_in,  {kChTulle, 0.82f}});
            sheer.vertices.push_back({{ca * r1, y, sa * r1}, {0.0f, 1.0f, 0.0f}, col_out, {kChTulle, 0.82f}});
        }
        for (int s = 0; s < kSegs; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(s * 2);
            sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
            sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
        }
    }
    // 4 soft swirling floor mist ribbons rising gently around the feet
    for (int wi = 0; wi < 4; ++wi) {
        const float ang0 = kHalfPi * static_cast<float>(wi) + 0.35f;
        const float r_base = (0.22f + 0.04f * static_cast<float>(wi % 2)) * rs;
        static constexpr int kMS = 12;
        const uint32_t mb = static_cast<uint32_t>(sheer.vertices.size());
        for (int i = 0; i <= kMS; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kMS);
            const float ang = ang0 + t * 1.45f;
            const float r = r_base + 0.055f * std::sin(t * kPi) * rs;
            const float y = 0.025f + t * (0.095f + hover_h * 0.6f);
            const float env = std::fmax(0.0f, std::sin(t * kPi));
            const float hw = 0.022f * env * rs;
            const Vec3 c{std::cos(ang) * r, y, std::sin(ang) * r};
            const Vec3 n = normalize_safe({std::cos(ang), 0.35f, std::sin(ang)}, {0.0f, 1.0f, 0.0f});
            const Vec4 mc{rim_col.x, rim_col.y, rim_col.z, clamp_val(rim_col.w * 0.52f * env, 0.02f, 0.45f)};
            sheer.vertices.push_back({c + Vec3{0.0f, -hw, 0.0f}, n, mc, {kChTulle, 0.55f}});
            sheer.vertices.push_back({c + Vec3{0.0f,  hw, 0.0f}, n, mc, {kChTulle, 0.55f}});
        }
        for (int i = 0; i < kMS; ++i) {
            const uint32_t a = mb + static_cast<uint32_t>(i * 2);
            sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
            sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
        }
    }
}

// Arm curve sampling helper & articulated bare arms + 5-finger hands
struct ArmChain {
    static constexpr int kRings = 24;
    std::array<Vec3, kRings + 1> centers{};
    std::array<float, kRings + 1> rads{};
    std::array<Vec3, kRings + 1> fu{};
    std::array<Vec3, kRings + 1> fv{};
};

struct ArmSpec {
    Vec3 k_l[6] = {
        {-0.154f, 1.306f, -0.006f},
        {-0.174f, 1.258f, -0.006f},
        {-0.198f, 1.192f, -0.004f},
        {-0.214f, 1.104f,  0.008f},
        {-0.208f, 1.022f,  0.032f},
        {-0.194f, 0.946f,  0.056f}
    };
    Vec3 k_r[6] = {
        { 0.154f, 1.306f, -0.006f},
        { 0.174f, 1.258f, -0.006f},
        { 0.198f, 1.192f, -0.004f},
        { 0.214f, 1.104f,  0.008f},
        { 0.208f, 1.022f,  0.032f},
        { 0.194f, 0.946f,  0.056f}
    };
    float rads[6] = {0.0335f, 0.0305f, 0.0272f, 0.0242f, 0.0218f, 0.0176f};
    Vec4 nail_color{0.85f, 0.52f, 0.58f, 1.0f};
    float nail_guard_scale{0.0f}; // > 0 adds elongated golden nail guards (Greed / Aurea!)
    Vec4 nail_guard_color{0.96f, 0.78f, 0.30f, 1.0f};
    float bjd_joint_vis{0.0f};    // > 0 adds subtle sculpted BJD elbow/wrist joint rings (Envy!)
};

[[nodiscard]] inline ArmChain build_arm_chain(
    int side, const ArmSpec& spec, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float sgn = (side == 0) ? -1.0f : 1.0f;
    const Vec3* src = (side == 0) ? spec.k_l : spec.k_r;

    std::array<Vec3, 6> kpos{};
    for (int i = 0; i < 6; ++i) kpos[i] = src[i];
    if (!gp.body.is_default()) {
        const Vec3 sh0 = src[0];
        const Vec3 sh_rig{sh0.x * sw, rig.map_y(sh0.y), sh0.z};
        const Vec3 el0 = src[3];
        const Vec3 el_rig = sh_rig + (el0 - sh0) * ua;
        kpos[0] = sh_rig;
        kpos[1] = sh_rig + (src[1] - sh0) * lerp_f(1.0f, ua, 0.55f);
        kpos[2] = sh_rig + (src[2] - sh0) * ua;
        kpos[3] = el_rig;
        kpos[4] = el_rig + (src[4] - el0) * la;
        kpos[5] = el_rig + (src[5] - el0) * la;
    }

    ArmChain ch{};
    for (int r = 0; r <= ArmChain::kRings; ++r) {
        const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(ArmChain::kRings));
        const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
        const float t = u - static_cast<float>(i1);
        const int i0 = std::max(0, i1 - 1);
        const int i2 = std::min(5, i1 + 1);
        const int i3 = std::min(5, i1 + 2);
        ch.centers[r] = bunny_sdf::catmull_rom(kpos[i0], kpos[i1], kpos[i2], kpos[i3], t);
        ch.rads[r]    = bunny_sdf::catmull_rom_f(spec.rads[i0], spec.rads[i1], spec.rads[i2], spec.rads[i3], t);
    }

    Vec3 prev_t = normalize_safe(ch.centers[1] - ch.centers[0], {0.0f, -1.0f, 0.0f});
    Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {sgn, 0.0f, 0.0f});
    if (dot(fu, {sgn, 0.0f, 0.0f}) < 0.0f) fu = fu * -1.0f;
    Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});
    for (int r = 0; r <= ArmChain::kRings; ++r) {
        const Vec3 tang = normalize_safe(
            ch.centers[std::min(ArmChain::kRings, r + 1)] - ch.centers[std::max(0, r - 1)], prev_t);
        fu = normalize_safe(fu - tang * dot(fu, tang), fu);
        fv = normalize_safe(cross(tang, fu), fv);
        prev_t = tang;
        ch.fu[r] = fu;
        ch.fv[r] = fv;
    }
    return ch;
}

inline std::array<ArmChain, 2> append_curved_arms_and_hands(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    Vec4 skin_col, const ArmSpec& spec)
{
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;
    static constexpr int kRadialSegs = 18;
    std::array<ArmChain, 2> chains{};

    for (int side = 0; side < 2; ++side) {
        chains[side] = build_arm_chain(side, spec, gp);
        const auto& ch = chains[side];

        // Smooth porcelain parametric arm skin (uv = {1.0f, 1.0f} -> Pose Rig exact arm mask!)
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= ArmChain::kRings; ++r) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(ch.fu[r] * std::cos(ang) + ch.fv[r] * std::sin(ang), ch.fu[r]);
                m.vertices.push_back({ch.centers[r] + nrm * ch.rads[r], nrm, skin_col, {1.0f, 1.0f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int r = 0; r < ArmChain::kRings; ++r) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }

        // Optional BJD Porcelain Ball-Joint Seams on elbow & wrist (Envy / Cangtong!)
        if (spec.bjd_joint_vis > 0.04f) {
            const float jv = clamp_val(spec.bjd_joint_vis, 0.0f, 1.5f);
            const Vec4 seam_c{0.26f, 0.34f, 0.30f, 1.0f};
            for (int jr : {12, 23}) {
                const Vec3 tang = normalize_safe(
                    ch.centers[std::min(ArmChain::kRings, jr + 1)] - ch.centers[std::max(0, jr - 1)],
                    {0.0f, -1.0f, 0.0f});
                append_ring(m, ch.centers[jr] + tang * 0.008f, tang, ch.rads[jr] + 0.0012f * jv,
                            0.0016f * jv, 16, 6, seam_c, {0.0f, 0.45f});
                append_ring(m, ch.centers[jr] - tang * 0.008f, tang, ch.rads[jr] + 0.0012f * jv,
                            0.0016f * jv, 16, 6, seam_c, {0.0f, 0.45f});
                // Subtle sculpted porcelain ball inside joint socket
                const std::size_t sb = m.vertices.size();
                m.add_ellipsoid(ch.centers[jr], {ch.rads[jr] * (1.03f + 0.03f * jv),
                                                 ch.rads[jr] * (1.03f + 0.03f * jv),
                                                 ch.rads[jr] * (1.03f + 0.03f * jv)}, 6, 8, darken(skin_col, 0.96f));
                bunny_sdf::tag_accessory_range(m, sb, 0.50f);
            }
        }

        // Articulated 5-finger hand + optional elongated golden nail guards
        const Vec3 wrist = ch.centers[ArmChain::kRings];
        const Vec3 h_dir = normalize_safe(ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 2], {0.0f, -0.85f, 0.52f});
        const Vec3 h_out = ch.fu[ArmChain::kRings];
        const Vec3 h_lat = normalize_safe(cross(h_dir, h_out), {0.0f, 0.0f, 1.0f});
        const Vec3 palm_c = wrist + h_dir * (0.035f * hs);

        const std::size_t sh = m.vertices.size();
        m.add_tapered_limb(wrist, palm_c + h_dir * (0.022f * hs), 0.0162f * hs, 0.0205f * hs, 10, skin_col, true);
        m.add_ellipsoid(palm_c, {0.0155f * hs, 0.027f * hs, 0.0175f * hs}, 6, 8, skin_col);

        static constexpr float kFOff[4] = {-0.0160f, -0.0052f, 0.0058f, 0.0160f};
        static constexpr float kFLen[4] = {0.050f, 0.056f, 0.052f, 0.042f};
        static constexpr float kFRad[4] = {0.0046f, 0.0048f, 0.0045f, 0.0040f};
        static constexpr float kCurl[4] = {0.14f, 0.20f, 0.26f, 0.34f};
        for (int f = 0; f < 4; ++f) {
            const float lat_s = (side == 0 ? 1.0f : -1.0f) * kFOff[f] * hs;
            const float f_len = kFLen[f] * hs * fl;
            const float fr    = kFRad[f] * hs;
            const Vec3 p0 = palm_c + h_dir * (0.026f * hs) + h_lat * lat_s;
            const Vec3 d1 = normalize_safe(h_dir + h_lat * (lat_s * 3.6f) - h_out * (0.14f + kCurl[f] * 0.42f), h_dir);
            const Vec3 p1 = p0 + d1 * (f_len * 0.56f);
            const Vec3 d2 = normalize_safe(d1 - h_out * (0.26f + kCurl[f] * 0.65f), d1);
            const Vec3 p2 = p1 + d2 * (f_len * 0.44f);
            m.add_tapered_limb(p0, p1, fr, fr * 0.84f, 7, skin_col, true);
            m.add_tapered_limb(p1, p2, fr * 0.84f, fr * 0.56f, 7, skin_col, true);
            m.add_ellipsoid(p2 + d2 * (fr * 0.35f), {fr * 0.52f, fr * 0.60f, fr * 0.52f}, 4, 6, spec.nail_color);

            if (spec.nail_guard_scale > 0.04f && (f == 2 || f == 3 || f == 1)) {
                const float ng = clamp_val(spec.nail_guard_scale, 0.0f, 1.8f);
                const float gl = (0.036f + 0.010f * static_cast<float>(f == 3 ? 1 : 0)) * ng * hs;
                const Vec3 g1 = p2 + d2 * (gl * 0.55f) + h_out * (0.004f * ng);
                const Vec3 g2 = g1 + normalize_safe(d2 + h_out * 0.22f, d2) * (gl * 0.60f);
                append_tube(m, {p1 + d2 * (f_len * 0.22f), p2, g1, g2},
                            {fr * 0.92f, fr * 0.72f, fr * 0.42f, 0.0010f}, 6,
                            spec.nail_guard_color, {1.0f, 0.92f, 0.58f, 1.0f}, {kChMetal, 0.95f});
            }
        }
        {
            const float t_lat = (side == 0 ? -1.0f : 1.0f) * 0.021f * hs;
            const Vec3 t0 = wrist + h_dir * (0.021f * hs) + h_lat * t_lat - h_out * (0.008f * hs);
            const Vec3 t1 = t0 + normalize_safe(h_dir * 0.75f + h_lat * (t_lat * 28.0f) - h_out * 0.25f, h_dir) * (0.025f * hs * fl);
            const Vec3 t2 = t1 + normalize_safe(h_dir * 0.85f - h_out * 0.35f, h_dir) * (0.021f * hs * fl);
            m.add_tapered_limb(t0, t1, 0.0054f * hs, 0.0046f * hs, 7, skin_col, true);
            m.add_tapered_limb(t1, t2, 0.0046f * hs, 0.0033f * hs, 7, skin_col, true);
        }
        bunny_sdf::tag_accessory_range(m, sh, 0.16f);
    }
    return chains;
}

// Sculpted graceful barefoot hovering feet (with delicately pointed toes for Lust & Sloth!)
inline void append_bare_hover_feet(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, Vec4 skin_col, Vec4 nail_col)
{
    const std::size_t s0 = m.vertices.size();
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.026f, arz = 0.026f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const float yaw = is_right ? 0.10f : -0.08f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {ac.x + l.x * cy + l.z * sy, l.y, ac.z - l.x * sy + l.z * cy};
        };
        // Smooth ankle -> instep -> gracefully pointed floating forefoot
        m.add_tapered_limb(tf({0.0f, 0.090f, -0.004f}), tf({0.0f, 0.044f, 0.020f}),
                           arx * 0.96f, 0.025f, 12, skin_col, true);
        m.add_tapered_limb(tf({0.0f, 0.044f, 0.018f}), tf({0.0f, 0.014f, 0.094f}),
                           0.026f, 0.020f, 12, skin_col, true);
        m.add_ellipsoid(tf({0.0f, 0.040f, -0.016f}), {0.021f, 0.020f, 0.022f}, 6, 8, skin_col, 0.0f, yaw, 0.0f);
        // 5 sculpted toes along forefront
        static constexpr float kTx[5] = {-0.016f, -0.007f, 0.001f, 0.008f, 0.014f};
        static constexpr float kTz[5] = { 0.104f,  0.106f, 0.102f, 0.096f, 0.088f};
        static constexpr float kTr[5] = { 0.0062f, 0.0048f, 0.0044f, 0.0040f, 0.0036f};
        for (int ti = 0; ti < 5; ++ti) {
            const float sx_t = is_right ? kTx[ti] : -kTx[ti];
            m.add_ellipsoid(tf({sx_t, 0.010f, kTz[ti]}), {kTr[ti], kTr[ti] * 0.78f, kTr[ti] * 1.45f},
                            5, 6, skin_col, 0.0f, yaw, 0.0f);
            m.add_ellipsoid(tf({sx_t, 0.014f, kTz[ti] + kTr[ti] * 0.65f}),
                            {kTr[ti] * 0.55f, kTr[ti] * 0.25f, kTr[ti] * 0.55f}, 3, 5, nail_col, 0.0f, yaw, 0.0f);
        }
    }
    for (std::size_t i = s0; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {1.0f, 0.95f}; // Match matte porcelain skin channel!
    }
}

// Sleek pointed stiletto heels (for Greed / Aurea & Pride / Narcissa)
inline void append_pointed_stiletto_heels(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    Vec4 upper_col, Vec4 sole_col, Vec4 accent_col)
{
    const std::size_t s0 = m.vertices.size();
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.028f, arz = 0.028f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const float yaw = is_right ? 0.09f : -0.06f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {ac.x + l.x * cy + l.z * sy, l.y, ac.z - l.x * sy + l.z * cy};
        };
        // Heel cup + low-cut vamp + pointed toe + slender stiletto heel
        m.add_tapered_limb(tf({0.0f, 0.056f, -0.014f}), tf({0.0f, 0.094f, -0.016f}),
                           arx + 0.004f, arx + 0.002f, 12, upper_col, true);
        m.add_tapered_limb(tf({0.0f, 0.048f, 0.010f}), tf({0.0f, 0.016f, 0.114f}),
                           0.030f, 0.014f, 12, upper_col, true);
        m.add_ellipsoid(tf({0.0f, 0.014f, 0.120f}), {0.015f, 0.012f, 0.024f}, 6, 10, upper_col, 0.0f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.005f, 0.084f}), {0.026f, 0.005f, 0.054f}, 5, 8, sole_col, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.062f, -0.022f}), tf({0.0f, 0.004f, -0.030f}),
                           0.0095f, 0.0046f, 8, upper_col, true);
        m.add_ellipsoid(tf({0.0f, 0.004f, -0.030f}), {0.0054f, 0.004f, 0.0054f}, 4, 6, accent_col);
        // Delicate ankle strap + buckle
        m.add_tapered_limb(tf({0.0f, 0.102f, -0.004f}), tf({0.0f, 0.110f, -0.004f}),
                           arx + 0.006f, arx + 0.006f, 14, accent_col, true);
    }
    bunny_sdf::tag_accessory_range(m, s0, 0.88f);
}

// Smooth thigh-high or knee-high sculpted stocking sleeves (`CHANNEL S`, denier in [0..1])
inline void append_sculpted_stockings(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    float t_top_l, float t_top_r, float t_bot,
    Vec4 col_stock, float denier, Vec4 cuff_col, Vec4 trim_col, bool add_cuff = true)
{
    if (denier < 0.02f) return;
    static constexpr int kLRings = 20;
    static constexpr int kLSegs  = 22;
    const float den = clamp_val(denier, 0.0f, 1.0f);
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        const float t_top = is_right ? t_top_r : t_top_l;
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kLRings; ++r) {
            const float v_t = static_cast<float>(r) / static_cast<float>(kLRings);
            const float leg_t = lerp_f(t_top, t_bot, v_t);
            Vec3 c{}; float rx = 0.05f, rz = 0.05f;
            bunny_sdf::sample_leg_spline(is_right, leg_t, c, rx, rz, gp);
            const float off = 0.0022f;
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 pos{c.x + ca * (rx + off), c.y, c.z + sa * (rz + off)};
                const Vec3 nrm = normalize_safe({ca / (rx + off), 0.0f, sa / (rz + off)}, {ca, 0.0f, sa});
                m.vertices.push_back({pos, nrm, col_stock, {kChStocking, den}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kLSegs + 1);
        for (int r = 0; r < kLRings; ++r) {
            for (int s = 0; s < kLSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, cc = a + stride, d = cc + 1u;
                m.indices.push_back(a); m.indices.push_back(cc); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d);  m.indices.push_back(b);
            }
        }
        if (add_cuff) {
            Vec3 cc{}; float rx = 0.06f, rz = 0.06f;
            bunny_sdf::sample_leg_spline(is_right, t_top, cc, rx, rz, gp);
            std::vector<Vec3> cb, ct;
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                const float ca = std::cos(ang), sa = std::sin(ang);
                cb.push_back({cc.x + ca * (rx + 0.0040f), cc.y, cc.z + sa * (rz + 0.0040f)});
                ct.push_back({cc.x + ca * (rx + 0.0048f), cc.y + 0.008f + 0.003f * std::sin(ang * 8.0f), cc.z + sa * (rz + 0.0048f)});
            }
            append_tube(m, cb, std::vector<float>(cb.size(), 0.0068f), 7, cuff_col, cuff_col, {kChSatin, 0.72f}, false, false);
            append_tube(m, ct, std::vector<float>(ct.size(), 0.0020f), 6, trim_col, trim_col, {kChMetal, 0.90f}, false, false);
        }
    }
}

// Lift character mesh cleanly by `hover_h` (applied before appending floor mist pool!)
inline void apply_hover_lift(MeshData& m, float hover_h) noexcept {
    if (std::fabs(hover_h) < 1e-5f) return;
    for (auto& v : m.vertices) {
        v.pos.y += hover_h;
    }
}

// Append `sheer_pass` strictly at the end of `dst` for clean 360-deg CHANNEL F2 draw order!
inline void append_mesh_last(MeshData& dst, const MeshData& sheer_pass) {
    if (sheer_pass.vertices.empty()) return;
    const uint32_t voff = static_cast<uint32_t>(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(), sheer_pass.vertices.begin(), sheer_pass.vertices.end());
    dst.indices.reserve(dst.indices.size() + sheer_pass.indices.size());
    for (uint32_t idx : sheer_pass.indices) {
        dst.indices.push_back(voff + idx);
    }
}

} // namespace gp::app::sin_ghost
