#pragma once
// =============================================================================
// src/core/urinal_sdf.hpp — Parametric Analytic Urinal SDF & Segment Bisection
// =============================================================================
// 1. State Invariants:
//    - Urinal geometry sits in local space centered on X=0, floor at Y=0,
//      porcelain back wall near Z=-0.50m, standing player around Z=+0.22..+0.48m.
//    - Positive SDF = open air; negative SDF = solid porcelain/wall/water/floor.
//    - Continuous segment bisection guarantees zero tunneling for fluid speeds
//      up to 15 m/s at dt = 1/120 s.
// 2. Ownership & Boundaries:
//    - Stateless analytic evaluator parameterized by UrinalSdfParams (loaded
//      from urinal_sdf.json). Zero rendering or audio dependencies.
// 3. Concurrency & Performance Contract:
//    - Hot-path safe: pure math, O(1) per query, zero heap allocations,
//      completely thread-safe when params are read-only.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT perform discrete single-point-only collision tests (causes fast
//      high-pressure streams to tunnel through porcelain back walls).
//    - Do NOT hardcode urinal dimensions inside fluid_sim.hpp; read UrinalSdfParams.
// =============================================================================

#include "compat.hpp"
#include "math.hpp"

#include <cmath>
#include <cstdint>

namespace gp {

enum class HitZone : uint8_t {
    None = 0,
    SilentSide,
    WaterPit,
    TargetFly,
    BonusRing,
    RimLip,
    FloorOut
};

struct UrinalSdfParams {
    uint32_t schema_version{1};
    Vec3 bowl_center{0.0f, 0.78f, -0.40f};
    Vec3 bowl_half_extents{0.22f, 0.35f, 0.24f};
    Vec3 inner_cavity_center{0.0f, 0.77f, -0.32f};
    Vec3 inner_cavity_radii{0.175f, 0.30f, 0.225f};
    float back_wall_z{-0.54f};
    float water_pit_y{0.49f};
    Vec3 water_pit_center{0.0f, 0.49f, -0.35f};
    float water_pit_radius{0.11f};
    float rim_y_min{0.45f};
    float rim_y_max{1.10f};
    float rim_thickness{0.032f};
    Vec3 fly_center{0.0f, 0.69f, -0.492f};
    float fly_radius{0.028f};
    Vec3 bonus_ring_center{0.0f, 0.50f, -0.37f};
    float bonus_ring_radius{0.085f};
    float floor_y{0.0f};
};

// Pure analytic SDF transform for procedural UrinalStyle + PorcelainSizeVariant + vertical mount offset + CloggedOverflow water rise
// Style indices: 0=StandardPorcelain, 1=VintageTrough, 2=TallOrLowMount, 3=StainlessSteel
// Porcelain size indices: 0=Classic, 1=Compact, 2=Oversized
[[nodiscard]] inline UrinalSdfParams make_styled_urinal_sdf(
    const UrinalSdfParams& base,
    uint8_t style_index,
    float mount_y_offset,
    float clogged_water_level,
    uint8_t porcelain_size_index = 0u) noexcept
{
    UrinalSdfParams u = base;
    if (style_index == 0u) {
        if (porcelain_size_index == 1u) {
            // Compact / Narrow StandardPorcelain: tighter aim corridor, narrower & shallower basin
            u.bowl_center = {0.0f, 0.79f, -0.42f};
            u.bowl_half_extents = {0.155f, 0.31f, 0.195f};
            u.inner_cavity_center = {0.0f, 0.78f, -0.355f};
            u.inner_cavity_radii = {0.122f, 0.255f, 0.180f};
            u.water_pit_y = 0.52f;
            u.water_pit_center = {0.0f, 0.52f, -0.38f};
            u.water_pit_radius = 0.078f;
            u.rim_y_min = 0.48f;
            u.rim_y_max = 1.08f;
            u.fly_center = {0.0f, 0.71f, -0.492f};
            u.bonus_ring_center = {0.0f, 0.53f, -0.39f};
            u.bonus_ring_radius = 0.064f;
        } else if (porcelain_size_index == 2u) {
            // Oversized / Wide-Deep StandardPorcelain: roomier basin, broader pit & forgiving side walls
            u.bowl_center = {0.0f, 0.76f, -0.39f};
            u.bowl_half_extents = {0.285f, 0.38f, 0.275f};
            u.inner_cavity_center = {0.0f, 0.75f, -0.30f};
            u.inner_cavity_radii = {0.238f, 0.33f, 0.260f};
            u.water_pit_y = 0.46f;
            u.water_pit_center = {0.0f, 0.46f, -0.33f};
            u.water_pit_radius = 0.145f;
            u.rim_y_min = 0.42f;
            u.rim_y_max = 1.12f;
            u.fly_center = {0.0f, 0.67f, -0.492f};
            u.bonus_ring_center = {0.0f, 0.47f, -0.34f};
            u.bonus_ring_radius = 0.102f;
        }
    } else if (style_index == 1u) {
        // VintageTrough: wider communal school basin & broader target water channel
        u.bowl_center.y = 0.74f;
        u.bowl_half_extents = {0.38f, 0.36f, 0.24f};
        u.inner_cavity_center.y = 0.73f;
        u.inner_cavity_radii = {0.32f, 0.31f, 0.225f};
        u.water_pit_y = 0.43f;
        u.water_pit_center = {0.0f, 0.43f, -0.35f};
        u.water_pit_radius = 0.19f;
        u.rim_y_min = 0.39f;
        u.rim_y_max = 1.08f;
        u.fly_center.y = 0.66f;
        u.bonus_ring_center = {0.0f, 0.44f, -0.37f};
        u.bonus_ring_radius = 0.115f;
    } else if (style_index == 2u) {
        // TallOrLowMount: authentic vertical offset requiring genuine pitch adjustment
        const float dy = clamp_val(mount_y_offset, -0.20f, 0.20f);
        u.bowl_center.y += dy;
        u.inner_cavity_center.y += dy;
        u.water_pit_y += dy;
        u.water_pit_center.y += dy;
        u.rim_y_min += dy;
        u.rim_y_max += dy;
        u.fly_center.y += dy;
        u.bonus_ring_center.y += dy;
    }

    // CloggedOverflow brimming amber-yellow pool fills the full interior basin up to right beneath the front lip
    if (clogged_water_level > 0.001f) {
        const float lvl = clamp_val(clogged_water_level, 0.0f, 1.0f);
        const float max_rise = (style_index == 1u) ? 0.082f : 0.086f;
        const float rise = 0.008f + lvl * max_rise;
        u.water_pit_y += rise;
        u.water_pit_center.y = u.water_pit_y;
        // Full-basin pool expands across the interior basin so hitting anywhere in the brimming pool splashes!
        const float full_basin_r = std::fmax(u.water_pit_radius, u.inner_cavity_radii.x * 0.96f);
        u.water_pit_radius = lerp_f(u.water_pit_radius + 0.025f, full_basin_r, clamp_val(lvl * 1.15f, 0.0f, 1.0f));
        u.bonus_ring_center.y = u.water_pit_y + 0.01f;
    }
    return u;
}

struct SdfHitResult {
    bool hit{false};
    float t{1.0f}; // Fraction along segment [p0, p1]
    Vec3 point{};
    Vec3 normal{0.0f, 0.0f, 1.0f};
    HitZone zone{HitZone::None};
    float incidence_cos{1.0f}; // |dot(v_hat, n_hat)| in [0, 1]
    float incidence_deg{90.0f}; // Angle from grazing tangent plane: 0=grazing, 90=head-on
};

namespace sdf {

[[nodiscard]] inline float sd_box(Vec3 p, Vec3 b) noexcept {
    const Vec3 q{std::fabs(p.x) - b.x, std::fabs(p.y) - b.y, std::fabs(p.z) - b.z};
    const Vec3 q_pos{q.x > 0.0f ? q.x : 0.0f, q.y > 0.0f ? q.y : 0.0f, q.z > 0.0f ? q.z : 0.0f};
    const float max_q = q.x > q.y ? (q.x > q.z ? q.x : q.z) : (q.y > q.z ? q.y : q.z);
    return length(q_pos) + (max_q < 0.0f ? max_q : 0.0f);
}

[[nodiscard]] inline float sd_ellipsoid(Vec3 p, Vec3 r) noexcept {
    const Vec3 p_over_r{p.x / r.x, p.y / r.y, p.z / r.z};
    const float k0 = length(p_over_r);
    if (k0 < 1e-6f) return -std::fmin(r.x, std::fmin(r.y, r.z));
    const Vec3 p_over_r2{p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)};
    const float k1 = length(p_over_r2);
    return k0 * (k0 - 1.0f) / (k1 > 1e-6f ? k1 : 1.0f);
}

// Signed distance to the combined porcelain bowl + back wall + water pit + floor.
// Positive = air; negative = solid/water.
[[nodiscard]] inline float evaluate_urinal_sdf(const UrinalSdfParams& u, Vec3 p) noexcept {
    // 1. Floor plane
    const float d_floor = p.y - u.floor_y;

    // 2. Restroom tiled wall behind urinal
    const float d_room_wall = p.z - (u.back_wall_z - 0.04f);

    // 3. Porcelain urinal shell: outer rounded box minus inner open-front ellipsoid cavity
    const float d_outer = sd_box(p - u.bowl_center, u.bowl_half_extents) - 0.025f;

    // Open cavity carves out front & center of the bowl so stream enters smoothly
    Vec3 cav_p = p - u.inner_cavity_center;
    if (cav_p.z > 0.0f) {
        // Stretch open toward front (+Z) so front entrance is open
        cav_p.z *= 0.25f;
    }
    const float d_cavity = sd_ellipsoid(cav_p, u.inner_cavity_radii);
    // Porcelain solid = intersection(outer, -cavity)
    const float d_porcelain = std::fmax(d_outer, -d_cavity);

    // 4. Standing water pit at the bottom of the bowl cavity
    float d_water = 10.0f;
    const float dx = p.x - u.water_pit_center.x;
    const float dz = p.z - u.water_pit_center.z;
    const float radial = std::sqrt(dx * dx + dz * dz) - u.water_pit_radius;
    const float dy = p.y - u.water_pit_y;
    // Water surface is a horizontal disk at y = water_pit_y inside the lower bowl
    if (radial <= 0.03f) {
        d_water = std::fmax(dy, radial);
    } else {
        d_water = std::sqrt(radial * radial + (dy > 0.0f ? dy * dy : 0.0f));
    }

    return std::fmin(std::fmin(d_floor, d_room_wall), std::fmin(d_porcelain, d_water));
}

[[nodiscard]] inline Vec3 estimate_normal(const UrinalSdfParams& u, Vec3 p) noexcept {
    constexpr float e = 0.002f;
    const float gx = evaluate_urinal_sdf(u, {p.x + e, p.y, p.z}) - evaluate_urinal_sdf(u, {p.x - e, p.y, p.z});
    const float gy = evaluate_urinal_sdf(u, {p.x, p.y + e, p.z}) - evaluate_urinal_sdf(u, {p.x, p.y - e, p.z});
    const float gz = evaluate_urinal_sdf(u, {p.x, p.y, p.z + e}) - evaluate_urinal_sdf(u, {p.x, p.y, p.z - e});
    return normalize_safe({gx, gy, gz}, {0.0f, 1.0f, 0.0f});
}

[[nodiscard]] inline HitZone classify_hit_zone(
    const UrinalSdfParams& u,
    Vec3 hit_point,
    Vec3 hit_normal,
    Vec3 fly_pos,
    float effective_fly_radius,
    bool masking_bonus_ring_active) noexcept
{
    // 1. Floor spill check
    if (hit_point.y <= u.floor_y + 0.035f) {
        return HitZone::FloorOut;
    }

    // 2. Outside urinal outer bounds (wall splatter outside porcelain)
    const bool inside_x = std::fabs(hit_point.x - u.bowl_center.x) <= (u.bowl_half_extents.x + 0.03f);
    const bool inside_y = (hit_point.y >= u.rim_y_min - 0.02f) && (hit_point.y <= u.rim_y_max + 0.04f);
    if (!inside_x || !inside_y) {
        return HitZone::FloorOut;
    }

    // 3. Fly sticker target (works for both static and awakened figure-8 fly)
    if (distance(hit_point, fly_pos) <= effective_fly_radius) {
        return HitZone::TargetFly;
    }

    // 4. Water pit & Acoustic Masking Golden Bonus Ring (horizontal water plane only)
    const float dx_w = hit_point.x - u.water_pit_center.x;
    const float dz_w = hit_point.z - u.water_pit_center.z;
    const float r_pit = std::sqrt(dx_w * dx_w + dz_w * dz_w);
    if (hit_point.y <= u.water_pit_y + 0.025f && r_pit <= u.water_pit_radius + 0.015f && hit_normal.y > 0.72f) {
        if (masking_bonus_ring_active && r_pit <= u.bonus_ring_radius) {
            return HitZone::BonusRing;
        }
        return HitZone::WaterPit;
    }

    // 5. Front porcelain rim lip (outer frontmost edge — risky ricochet zone)
    const float front_rim_z = u.bowl_center.z + u.bowl_half_extents.z - 0.028f;
    const bool near_front_rim = hit_point.z >= front_rim_z;
    if (near_front_rim) {
        return HitZone::RimLip;
    }

    // 6. Curved interior porcelain walls (optimal silent zone when hit at grazing angle)
    return HitZone::SilentSide;
}

// Continuous swept segment intersection via sub-stepping + 8-step binary refinement
[[nodiscard]] inline SdfHitResult intersect_segment(
    const UrinalSdfParams& u,
    Vec3 p0,
    Vec3 p1,
    Vec3 velocity_dir,
    Vec3 fly_pos,
    float effective_fly_radius,
    bool masking_bonus_ring_active) noexcept
{
    SdfHitResult out{};
    const float d0 = evaluate_urinal_sdf(u, p0);
    if (d0 <= 0.0f) {
        out.hit = true;
        out.t = 0.0f;
        out.point = p0;
        out.normal = estimate_normal(u, p0);
    } else {
        // Sub-sample along segment to prevent tunneling through thin porcelain rim
        constexpr int kSteps = 6;
        float prev_t = 0.0f;
        float hit_hi = -1.0f;
        for (int i = 1; i <= kSteps; ++i) {
            const float cur_t = static_cast<float>(i) / static_cast<float>(kSteps);
            const Vec3 p = lerp_v3(p0, p1, cur_t);
            if (evaluate_urinal_sdf(u, p) <= 0.0f) {
                hit_hi = cur_t;
                break;
            }
            prev_t = cur_t;
        }
        if (hit_hi < 0.0f) {
            return out;
        }
        float lo = prev_t;
        float hi = hit_hi;
        for (int iter = 0; iter < 8; ++iter) {
            const float mid = 0.5f * (lo + hi);
            if (evaluate_urinal_sdf(u, lerp_v3(p0, p1, mid)) <= 0.0f) {
                hi = mid;
            } else {
                lo = mid;
            }
        }
        out.hit = true;
        out.t = hi;
        out.point = lerp_v3(p0, p1, hi);
        out.normal = estimate_normal(u, out.point);
    }

    const Vec3 v_hat = normalize_safe(velocity_dir, {0.0f, -1.0f, 0.0f});
    out.incidence_cos = clamp_val(std::fabs(dot(v_hat, out.normal)), 0.0f, 1.0f);
    // Grazing angle relative to surface plane: asin(|v . n|) in degrees (0=tangent, 90=perpendicular)
    out.incidence_deg = std::asin(out.incidence_cos) * kRadToDeg;
    out.zone = classify_hit_zone(
        u, out.point, out.normal, fly_pos, effective_fly_radius, masking_bonus_ring_active);
    return out;
}

} // namespace sdf
} // namespace gp
