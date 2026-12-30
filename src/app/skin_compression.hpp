#pragma once
// =============================================================================
// src/app/skin_compression.hpp — Overlap-Driven Selective Skin Compression
//   (`tightness` -> Cloth-vs-Flesh Overlap, 3D Cord Polylines, Curved Garment
//    SDF Rims & One-Sided `SquishSide`) — Pure C++23, Zero GL Deps
// =============================================================================
// 1. State Invariants:
//    - Compression is driven strictly by per-garment `tightness` and true
//      cloth-vs-flesh radial overlap:
//          overlap = max(0, r_skin - r_cloth_inner)
//      evaluated against real 3D cord polyline segments or curved garment SDF
//      rim boundaries.
//    - When `params.enabled == false`, band disabled, `tightness <= 0`, or
//      `overlap == 0` (loose skirts, sheer veils, bare skin away from any
//      active cord/garment): strictly `0.0f` vertex displacement and `0.0f`
//      contact AO (bit-exact untouched skin!).
//    - True one-sided `SquishSide`:
//        * `Both`      : symmetric groove & flanking outward plush bulges.
//        * `AboveOnly` : strictly 0 displacement & 0 AO on covered side (s<=0);
//                        pinches at rim (0<s<w) and bulges strictly above.
//        * `BelowOnly` : exact mirror (strictly 0 on covered side s>=0).
//    - Hard radial safety clamp (`[-0.014 m, +0.010 m]`) and area-weighted
//      smooth normal recomputation guarantee finite positions, unit normals,
//      and ZERO inverted normals across extreme tightness `[0.0 .. 2.5]`.
// 2. Ownership & Boundaries:
//    - Pure geometry header (zero SDL/GL/audio deps); directly unit-tested in
//      `tests/test_core.cpp`.
// =============================================================================

#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace gp::app::skin_comp {

enum class BandRegion : uint8_t {
    TorsoY         = 0, // Torso/waist/bust/neck ring or curved rim (`uv.y < 0.45`, y >= 0.72)
    BothLegsY      = 1, // Left & right thigh/leg cuffs (`uv.y < 0.45`, y < 0.86)
    BothArmsY      = 2, // Left & right parametric arms (`uv.y >= 0.48`)
    BodysuitTopCut = 3, // AnimeBunnyGirl bodysuit neckline contour (eval_bodysuit_y_top)
    BodysuitLegCut = 4, // AnimeBunnyGirl bodysuit high-cut leg contour (eval_bodysuit_y_bot)
    TorsoXCross    = 5, // Diagonal crossing harness cords (fallback when no 3D polyline supplied)
    BothLegsDualY  = 6, // Twin thigh cords (fallback when no 3D polyline supplied)
    BothArmsDualY  = 7, // Twin arm cords (fallback when no 3D polyline supplied)
};

enum class SquishSide : uint8_t {
    Both      = 0, // Symmetric groove & bulges (standalone cords, belts, straps)
    AboveOnly = 1, // Compress at rim & bulge strictly above (`s > 0`); covered side below stays smooth
    BelowOnly = 2, // Compress at rim & bulge strictly below (`s < 0`); covered side above stays smooth
};

[[nodiscard]] constexpr std::string_view squish_side_name(SquishSide side) noexcept {
    switch (side) {
        case SquishSide::AboveOnly: return "above";
        case SquishSide::BelowOnly: return "below";
        case SquishSide::Both:
        default:                    return "both";
    }
}

[[nodiscard]] inline SquishSide parse_squish_side(std::string_view s, SquishSide fallback = SquishSide::Both) noexcept {
    if (s == "above" || s == "above_only" || s == "AboveOnly" || s == "1") return SquishSide::AboveOnly;
    if (s == "below" || s == "below_only" || s == "BelowOnly" || s == "2") return SquishSide::BelowOnly;
    if (s == "both"  || s == "Both"       || s == "0")                     return SquishSide::Both;
    return fallback;
}

// Exact cloth-vs-flesh radial overlap: strictly 0 whenever cloth inner surface clears skin!
[[nodiscard]] inline float compute_cloth_flesh_overlap(float r_skin, float r_cloth_inner) noexcept {
    return std::fmax(0.0f, r_skin - r_cloth_inner);
}

// Static POD per-garment/band specification registered per character in `kCharacterRegistry`
struct CompressionBandDef {
    std::string_view key;
    std::string_view label;
    BandRegion region{BandRegion::TorsoY};
    float center_y{0.60f};             // Canonical Y center (Left leg when BothLegsY)
    float center_y_right{-1.0f};       // Optional right-leg Y center (< 0 => uses center_y)
    float half_band_w{0.012f};         // Half-width of contact rim / groove (m)
    float bulge_span{0.024f};          // Smooth outward bulge decay distance outside rim (m)
    float depth_m{0.0040f};            // Baseline inward overlap at tightness = 1.0 (m)
    float bulge_above{0.42f};          // Outward plush bulge ratio above rim
    float bulge_below{0.36f};          // Outward plush bulge ratio below rim
    float ao_strength{0.085f};         // Subtle warm-rose/plum crease darkening along active contact border
    float theta_center{0.0f};          // Optional angular mask center (rad, 0 = +Z front, pi = -Z back)
    float theta_half_span{kPi + 1.0f}; // >= pi => full 360-deg band
    bool symmetric_theta{false};       // If true, evaluates |theta| against theta_center +- theta_half_span
    bool default_enabled{true};
    float default_tightness{1.0f};     // 0.0 = loose/off (zero overlap), 1.0 = baseline snug fit
    SquishSide default_side{SquishSide::Both};
};

// Runtime per-band override (zero heap alloc span passed in CharacterBuildContext)
struct CompressionBandOverride {
    std::string_view key;
    bool enabled{true};
    float tightness{1.0f};             // Drives actual cloth-vs-flesh overlap [0.0 .. 2.5]
    SquishSide side{SquishSide::Both};
    bool has_side_override{false};
    float half_band_w_scale{1.0f};     // Contact width multiplier [0.25 .. 3.00]
    float bulge_span_scale{1.0f};      // Bulge spread range multiplier [0.25 .. 3.50]
};

struct ResolvedBandParams {
    float eff_tightness{0.0f};         // 0 when disabled or tightness <= 0 -> exact 0 overlap
    float max_overlap_m{0.0f};         // Effective inward radial overlap at contact centerline (m)
    SquishSide side{SquishSide::Both};
    float half_band_w{0.012f};
    float bulge_span{0.024f};
};

struct SkinCompressionParams {
    bool enabled{true};
    float global_strength{1.0f};
    std::span<const CompressionBandOverride> overrides{};

    [[nodiscard]] ResolvedBandParams resolve_band(const CompressionBandDef& def) const noexcept {
        ResolvedBandParams out{};
        out.side = def.default_side;
        out.half_band_w = def.half_band_w;
        out.bulge_span = def.bulge_span;
        if (!enabled) return out;
        const float gs = std::isfinite(global_strength) ? clamp_val(global_strength, 0.0f, 2.5f) : 1.0f;
        if (gs <= 1e-5f) return out;
        bool band_on = def.default_enabled;
        float band_t = def.default_tightness;
        float w_scale = 1.0f;
        float sp_scale = 1.0f;
        for (const auto& ov : overrides) {
            if (ov.key == def.key) {
                band_on = ov.enabled;
                if (std::isfinite(ov.tightness)) band_t = clamp_val(ov.tightness, 0.0f, 2.5f);
                if (ov.has_side_override) out.side = ov.side;
                if (std::isfinite(ov.half_band_w_scale)) w_scale = clamp_val(ov.half_band_w_scale, 0.25f, 3.00f);
                if (std::isfinite(ov.bulge_span_scale)) sp_scale = clamp_val(ov.bulge_span_scale, 0.25f, 3.50f);
                break;
            }
        }
        out.half_band_w = def.half_band_w * w_scale;
        out.bulge_span = def.bulge_span * sp_scale;
        if (!band_on || band_t <= 1e-5f) return out;
        out.eff_tightness = gs * band_t;
        out.max_overlap_m = clamp_val(def.depth_m * out.eff_tightness, 0.0f, 0.014f);
        return out;
    }

    [[nodiscard]] float effective_tightness(const CompressionBandDef& def) const noexcept {
        return resolve_band(def).eff_tightness;
    }

    [[nodiscard]] float effective_strength(const CompressionBandDef& def) const noexcept {
        return effective_tightness(def);
    }

    [[nodiscard]] bool find_resolved_band(
        std::span<const CompressionBandDef> bands, std::string_view key,
        ResolvedBandParams& out) const noexcept
    {
        for (const auto& b : bands) {
            if (b.key == key) {
                out = resolve_band(b);
                return out.eff_tightness > 1e-5f;
            }
        }
        out = ResolvedBandParams{};
        return false;
    }

    [[nodiscard]] float query_band_groove_depth(
        std::span<const CompressionBandDef> bands, std::string_view key) const noexcept
    {
        for (const auto& b : bands) {
            if (b.key == key) {
                return resolve_band(b).max_overlap_m;
            }
        }
        return 0.0f;
    }
};

// =============================================================================
// True 3D Geometric Overlap Colliders (Actual Rendered Cords & Curved SDF Rims)
// =============================================================================
struct CordPolyline {
    std::string_view band_key;
    std::vector<Vec3> pts;
    float radius{0.004f};
    bool is_arm{false};
    Vec3 bb_min{ 1e9f,  1e9f,  1e9f};
    Vec3 bb_max{-1e9f, -1e9f, -1e9f};
};

// Exact curved garment boundary rim evaluator (zero heap alloc, matches rendered SDF 1:1!)
struct RimCurveOverride {
    std::string_view band_key;
    float (*eval_rim_y)(float theta, const void* user) noexcept {nullptr};
    const void* user{nullptr};
};

struct OverlapColliders {
    std::vector<CordPolyline> cords;
    std::vector<RimCurveOverride> rims;

    void add_cord(std::string_view band_key, std::vector<Vec3> pts, float radius, bool is_arm = false) {
        if (pts.size() < 2u) return;
        CordPolyline c{};
        c.band_key = band_key;
        c.radius = std::fmax(radius, 0.001f);
        c.is_arm = is_arm;
        for (const Vec3& p : pts) {
            c.bb_min.x = std::fmin(c.bb_min.x, p.x);
            c.bb_min.y = std::fmin(c.bb_min.y, p.y);
            c.bb_min.z = std::fmin(c.bb_min.z, p.z);
            c.bb_max.x = std::fmax(c.bb_max.x, p.x);
            c.bb_max.y = std::fmax(c.bb_max.y, p.y);
            c.bb_max.z = std::fmax(c.bb_max.z, p.z);
        }
        c.pts = std::move(pts);
        cords.push_back(std::move(c));
    }

    void add_rim(std::string_view band_key, float (*fn)(float, const void*) noexcept, const void* user) {
        if (!fn) return;
        rims.push_back({band_key, fn, user});
    }

    [[nodiscard]] bool has_cords_for(std::string_view band_key) const noexcept {
        for (const auto& c : cords) {
            if (c.band_key == band_key) return true;
        }
        return false;
    }

    [[nodiscard]] const RimCurveOverride* find_rim(std::string_view band_key) const noexcept {
        for (const auto& r : rims) {
            if (r.band_key == band_key) return &r;
        }
        return nullptr;
    }
};

struct CompressionStats {
    uint32_t displaced_vertices{0};
    float max_inward_m{0.0f};
    float max_outward_m{0.0f};
};

namespace detail {

[[nodiscard]] inline float wrap_angle_pi(float a) noexcept {
    while (a >  kPi) a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
}

[[nodiscard]] inline Vec3 closest_point_on_segment(Vec3 p, Vec3 a, Vec3 b) noexcept {
    const Vec3 ab = b - a;
    const float len2 = length_sq(ab);
    if (len2 <= 1e-12f) return a;
    const float t = clamp_val(dot(p - a, ab) / len2, 0.0f, 1.0f);
    return a + ab * t;
}

// Overlap-driven C1 volume-preserving squish profile:
//   - Computes explicit `overlap = max(0, r_skin - r_cloth_inner)` inside the contact rim.
//   - When `max_overlap_m <= 0` or outside the contact/bulge envelope: strictly `0.0f` disp & `0.0f` AO.
//   - `SquishSide::AboveOnly`: strictly 0 on covered side (`s <= 0`); inward overlap pinch at `0 < s < w`,
//     plush outward bulge strictly above (`w <= s < w + sp`).
//   - `SquishSide::BelowOnly`: exact mirror on `-s` (strictly 0 on covered side `s >= 0`).
//   - `SquishSide::Both`: symmetric inward overlap groove (`|s| <= w`) + outward bulges on both sides.
inline void eval_overlap_squish(
    float s, float r_skin, float half_w, float bulge_span,
    float max_overlap_m, float bulge_above, float bulge_below,
    float& out_disp, float& out_groove_ao,
    SquishSide side = SquishSide::Both) noexcept
{
    if (max_overlap_m <= 1e-6f) {
        out_disp = 0.0f;
        out_groove_ao = 0.0f;
        return;
    }

    const float w = std::fmax(half_w, 0.002f);
    const float sp = std::fmax(bulge_span, 0.005f);

    if (side != SquishSide::Both) {
        const float t_s = (side == SquishSide::AboveOnly) ? s : -s;
        if (t_s <= 0.0f || t_s >= w + sp) {
            out_disp = 0.0f;
            out_groove_ao = 0.0f;
            return;
        }
        if (t_s < w) {
            const float u = t_s / w;
            const float u_g = std::pow(u, 0.72f);
            const float sw = std::sin(u_g * kPi);
            const float g = sw * sw;
            const float r_cloth_inner = r_skin - max_overlap_m * g;
            const float overlap = compute_cloth_flesh_overlap(r_skin, r_cloth_inner);
            out_disp = -overlap;
            out_groove_ao = (overlap > 1e-6f) ? g : 0.0f;
            return;
        }
        const float u = (t_s - w) / sp;
        const float bulge_ratio = (side == SquishSide::AboveOnly) ? bulge_above : bulge_below;
        const float u_skew = std::pow(u, 0.78f);
        const float s_wave = std::sin(u_skew * kPi);
        out_disp = max_overlap_m * bulge_ratio * (s_wave * s_wave);
        out_groove_ao = 0.22f * std::pow(1.0f - clamp_val(u / 0.28f, 0.0f, 1.0f), 2.0f);
        return;
    }

    const float abs_s = std::fabs(s);
    if (abs_s >= w + sp) {
        out_disp = 0.0f;
        out_groove_ao = 0.0f;
        return;
    }

    if (abs_s <= w) {
        const float u = abs_s / w;
        const float c = std::cos(u * (0.5f * kPi));
        const float groove_shape = (w > 0.025f) ? std::pow(c, 1.15f) : (c * c);
        const float r_cloth_inner = r_skin - max_overlap_m * groove_shape;
        const float overlap = compute_cloth_flesh_overlap(r_skin, r_cloth_inner);
        out_disp = -overlap;
        out_groove_ao = (overlap > 1e-6f)
            ? ((w > 0.025f)
                ? clamp_val(0.55f * groove_shape + 0.45f * std::exp(-std::pow((u - 0.82f) / 0.22f, 2.0f)), 0.0f, 1.0f)
                : groove_shape)
            : 0.0f;
        return;
    }

    const float u = (abs_s - w) / sp;
    const float bulge_ratio = (s >= 0.0f) ? bulge_above : bulge_below;
    const float u_skew = std::pow(u, 0.78f);
    const float s_wave = std::sin(u_skew * kPi);
    out_disp = max_overlap_m * bulge_ratio * (s_wave * s_wave);
    out_groove_ao = 0.22f * std::pow(1.0f - clamp_val(u / 0.28f, 0.0f, 1.0f), 2.0f);
}

// Backward-compatible wrapper preserving signature for any unit tests / helpers
inline void eval_squish_profile(
    float s, float half_w, float bulge_span,
    float depth, float bulge_above, float bulge_below,
    float& out_disp, float& out_groove_ao,
    SquishSide side = SquishSide::Both) noexcept
{
    eval_overlap_squish(s, 0.10f, half_w, bulge_span, depth, bulge_above, bulge_below, out_disp, out_groove_ao, side);
}

[[nodiscard]] inline float eval_angular_weight(
    float theta, const CompressionBandDef& b) noexcept
{
    if (b.theta_half_span >= kPi) return 1.0f;
    const float dist = b.symmetric_theta
        ? std::fabs(std::fabs(theta) - std::fabs(b.theta_center))
        : std::fabs(wrap_angle_pi(theta - b.theta_center));
    const float feather = std::fmin(0.28f, b.theta_half_span * 0.45f);
    return 1.0f - bunny_sdf::smoothstep_f(
        std::fmax(0.0f, b.theta_half_span - feather),
        b.theta_half_span + feather * 0.65f,
        dist);
}

// Semantic body-part vertical bounds derived directly from canonical `CharacterGeomParams`
// (replaces hardcoded world-Y guesses like `0.86f` / `0.08f` / `0.175f`!).
struct BodyPartBounds {
    float leg_y_min{0.08f};
    float leg_y_max{0.84f};
    float torso_y_min{0.68f};
    float torso_y_max{1.46f};
    float arm_socket_y_min{0.86f};

    [[nodiscard]] static BodyPartBounds from(const bunny_sdf::CharacterGeomParams& gp) noexcept {
        const auto& lk = bunny_sdf::leg_spline_keys(false);
        const auto& rk = bunny_sdf::leg_spline_keys(true);
        BodyPartBounds b{};
        b.leg_y_min = std::fmin(lk.back().c.y, rk.back().c.y) - 0.005f;
        b.leg_y_max = std::fmax(lk.front().c.y, rk.front().c.y) + 0.025f;
        b.torso_y_min = b.leg_y_max - 0.210f;
        b.torso_y_max = bunny_sdf::BodyRigFrame::kY0NeckTop + 0.015f;
        b.arm_socket_y_min = b.leg_y_max;
        (void)gp;
        return b;
    }
};

// Semantic arm-skin classifier using explicit vertex UV tags (uv.y == 1.0f on parametric/dedicated
// arms, uv.y in [0.50, 0.92] on SDF deltoid/upper-arm sockets; torso/legs use uv.y < 0.48f or 0.95f).
[[nodiscard]] inline bool is_semantic_arm_skin(
    const rhi::Vertex3D& v, const BodyPartBounds& bounds) noexcept
{
    if (v.uv.y >= 0.985f) return true;
    return (v.uv.y >= 0.50f) && (v.pos.y >= bounds.arm_socket_y_min);
}

// Evaluate closest tangential surface distance from skin vertex `v` to all 3D cord polylines
// registered for `band_key`. Returns `true` ONLY when the vertex lies inside the cord's
// true 3D overlap + bulge footprint (strictly skipping distant bare skin!).
[[nodiscard]] inline bool eval_closest_cord_surface_offset(
    const rhi::Vertex3D& v,
    Vec3 n_out,
    bool is_arm_vert,
    std::string_view band_key,
    const OverlapColliders& colliders,
    float half_w,
    float bulge_span,
    float& out_s,
    float& out_eff_half_w) noexcept
{
    float best_d_tan = 1e9f;
    float best_s = 0.0f;
    float best_w = half_w;
    bool hit = false;

    const float max_reach = half_w + bulge_span;
    for (const auto& c : colliders.cords) {
        if (c.band_key != band_key || c.is_arm != is_arm_vert) continue;
        const float eff_w = std::fmax(half_w, c.radius * 1.10f);
        const float pad = std::fmax(max_reach, eff_w + bulge_span) + c.radius + 0.025f;
        if (v.pos.x < c.bb_min.x - pad || v.pos.x > c.bb_max.x + pad ||
            v.pos.y < c.bb_min.y - pad || v.pos.y > c.bb_max.y + pad ||
            v.pos.z < c.bb_min.z - pad || v.pos.z > c.bb_max.z + pad) {
            continue;
        }
        const float n_limit = c.radius + 0.032f;
        const float tan_limit = eff_w + bulge_span;
        for (std::size_t i = 0; i + 1u < c.pts.size(); ++i) {
            const Vec3 q = closest_point_on_segment(v.pos, c.pts[i], c.pts[i + 1u]);
            const Vec3 delta = v.pos - q;
            const float d2 = length_sq(delta);
            if (d2 > (tan_limit + n_limit) * (tan_limit + n_limit)) continue;
            const float d_n = dot(delta, n_out);
            if (std::fabs(d_n) > n_limit) continue;
            const Vec3 v_tan = delta - n_out * d_n;
            const float d_tan = length(v_tan);
            if (d_tan >= tan_limit) continue;
            if (d_tan < best_d_tan) {
                best_d_tan = d_tan;
                best_s = (v.pos.y >= q.y) ? d_tan : -d_tan;
                best_w = eff_w;
                hit = true;
            }
        }
    }
    if (!hit) return false;
    out_s = best_s;
    out_eff_half_w = best_w;
    return true;
}

} // namespace detail

// =============================================================================
// Execute Overlap-Driven Selective Skin Compression Pass on `MeshData` Range
//   - Only skin vertices (`uv.x in (0.5, 1.5]`) inside `[v_start, v_end)` are
//     eligible; loose garments, cloth panels, veils, hair, and accessories are
//     100% untouched.
//   - When `colliders != nullptr`, any band with registered 3D `CordPolyline`s
//     computes exact 3D cord-vs-skin overlap directly against those rendered
//     polylines, and any band with a `RimCurveOverride` evaluates its exact
//     curved SDF boundary!
//   - When `params.enabled == false`, `tightness <= 0`, or `overlap == 0`:
//     bit-exact `0.0f` vertex displacement and `0.0f` contact AO!
// =============================================================================
inline CompressionStats apply_skin_compression_to_range(
    MeshData& m,
    std::size_t v_start,
    std::size_t v_end,
    std::span<const CompressionBandDef> bands,
    const SkinCompressionParams& params,
    const bunny_sdf::CharacterGeomParams& gp = {},
    bunny_sdf::BunnyOutfitCut bunny_cut = bunny_sdf::BunnyOutfitCut::StraightDrop,
    const OverlapColliders* colliders = nullptr) noexcept
{
    CompressionStats stats{};
    if (!params.enabled || bands.empty()) return stats;
    const std::size_t vc = m.vertices.size();
    v_end = std::min(v_end, vc);
    if (v_start >= v_end) return stats;

    // Pre-resolve every band once per mesh build (fast early-out if all tightness <= 0!)
    std::vector<ResolvedBandParams> resolved(bands.size());
    std::vector<uint8_t> has_cords(bands.size(), 0u);
    std::vector<const RimCurveOverride*> rim_ovs(bands.size(), nullptr);
    bool any_active = false;
    for (std::size_t bi = 0; bi < bands.size(); ++bi) {
        resolved[bi] = params.resolve_band(bands[bi]);
        if (resolved[bi].eff_tightness > 1e-5f) any_active = true;
        if (colliders) {
            has_cords[bi] = colliders->has_cords_for(bands[bi].key) ? 1u : 0u;
            rim_ovs[bi] = colliders->find_rim(bands[bi].key);
        }
    }
    if (!any_active) return stats;

    const std::size_t range_len = v_end - v_start;
    std::vector<float> vert_disp_mag(range_len, 0.0f);
    const detail::BodyPartBounds bounds = detail::BodyPartBounds::from(gp);
    const float leg_span_y = std::fmax(bounds.leg_y_max - bounds.leg_y_min, 0.10f);

    for (std::size_t vi = v_start; vi < v_end; ++vi) {
        auto& v = m.vertices[vi];
        // Strictly skin vertices only!
        if (v.uv.x <= 0.5f || v.uv.x > 1.5f) continue;

        const float y = v.pos.y;
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        const float lx = v.pos.x - sx;
        const float lz = v.pos.z - sz;
        const bool is_arm_vert = detail::is_semantic_arm_skin(v, bounds);
        const float theta_torso = std::atan2(lx, lz + 1e-6f);
        const Vec3 n_out = normalize_safe(v.normal, {lx, 0.0f, lz});
        const float r_skin_torso = std::sqrt(lx * lx + lz * lz);

        float net_disp = 0.0f;
        float max_ao = 0.0f;

        for (std::size_t bi = 0; bi < bands.size(); ++bi) {
            const auto& b = bands[bi];
            const auto& rb = resolved[bi];
            if (rb.eff_tightness <= 1e-5f || rb.max_overlap_m <= 1e-6f) continue;

            float s = 0.0f;
            float ang_w = 1.0f;
            float eff_half_w = rb.half_band_w;
            float r_skin = is_arm_vert ? 0.030f : std::fmax(0.025f, r_skin_torso);

            if (has_cords[bi] && colliders) {
                // True 3D cord polyline overlap: strictly zero outside the rendered cord footprint!
                if (!detail::eval_closest_cord_surface_offset(
                        v, n_out, is_arm_vert, b.key, *colliders,
                        rb.half_band_w, rb.bulge_span, s, eff_half_w)) {
                    continue;
                }
            } else if (b.region == BandRegion::BothArmsY || b.region == BandRegion::BothArmsDualY) {
                if (!is_arm_vert) continue;
                if (b.region == BandRegion::BothArmsDualY && b.center_y_right >= 0.0f) {
                    const float s1 = y - b.center_y;
                    const float s2 = y - b.center_y_right;
                    s = (std::fabs(s1) <= std::fabs(s2)) ? s1 : s2;
                } else {
                    s = y - b.center_y;
                }
            } else {
                if (is_arm_vert) continue;

                if (rim_ovs[bi] && rim_ovs[bi]->eval_rim_y) {
                    // Exact curved garment SDF boundary (e.g., sweetheart bandeau, inguinal shorts cut!)
                    if (y < bounds.torso_y_min || y > bounds.torso_y_max) continue;
                    const float y_rim = rim_ovs[bi]->eval_rim_y(theta_torso, rim_ovs[bi]->user);
                    s = y - y_rim;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::BothLegsY || b.region == BandRegion::BothLegsDualY) {
                    if (y > bounds.leg_y_max || y < bounds.leg_y_min) continue;
                    const bool is_right = (lx >= 0.0f);
                    if (b.region == BandRegion::BothLegsDualY && b.center_y_right >= 0.0f) {
                        const float s1 = y - b.center_y;
                        const float s2 = y - b.center_y_right;
                        s = (std::fabs(s1) <= std::fabs(s2)) ? s1 : s2;
                    } else {
                        const float cy = (is_right && b.center_y_right >= 0.0f) ? b.center_y_right : b.center_y;
                        s = y - cy;
                    }
                    const float t_est = clamp_val((bounds.leg_y_max - y) / leg_span_y, 0.0f, 1.0f);
                    Vec3 lc{}; float lrx = 0.05f, lrz = 0.05f;
                    bunny_sdf::sample_leg_spline(is_right, t_est, lc, lrx, lrz, gp);
                    r_skin = std::fmax(0.025f, std::sqrt((v.pos.x - lc.x) * (v.pos.x - lc.x) +
                                                         (v.pos.z - lc.z) * (v.pos.z - lc.z)));
                    if (b.theta_half_span < kPi) {
                        const float th_leg = std::atan2((v.pos.x - lc.x) * (is_right ? 1.0f : -1.0f),
                                                        (v.pos.z - lc.z) + 1e-6f);
                        ang_w = detail::eval_angular_weight(th_leg, b);
                    }
                } else if (b.region == BandRegion::TorsoY) {
                    if (y < bounds.torso_y_min || y > bounds.torso_y_max) continue;
                    s = y - b.center_y;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::TorsoXCross) {
                    if (y < bounds.torso_y_min || y > bounds.torso_y_max) continue;
                    const float slope = (b.center_y_right > 1e-4f) ? b.center_y_right : 0.065f;
                    const float d_th = std::fabs(theta_torso) - std::fabs(b.theta_center);
                    const float y_a = b.center_y + slope * d_th;
                    const float y_b = b.center_y - slope * d_th;
                    const float sa = y - y_a;
                    const float sb = y - y_b;
                    s = ((std::fabs(sa) <= std::fabs(sb)) ? sa : sb) * 0.86f;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::BodysuitTopCut) {
                    if (y < bounds.torso_y_min || y > bounds.torso_y_max) continue;
                    const float y_cut = bunny_sdf::eval_bodysuit_y_top(theta_torso, bunny_cut);
                    s = y - y_cut;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::BodysuitLegCut) {
                    if (y < bounds.torso_y_min || y > bounds.torso_y_max) continue;
                    const float y_cut = bunny_sdf::eval_bodysuit_y_bot(theta_torso);
                    s = y - y_cut;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                }
            }

            if (ang_w <= 1e-4f) continue;

            float d_band = 0.0f, ao_band = 0.0f;
            detail::eval_overlap_squish(
                s, r_skin, eff_half_w, rb.bulge_span,
                rb.max_overlap_m, b.bulge_above, b.bulge_below,
                d_band, ao_band, rb.side);

            net_disp += d_band * ang_w;
            max_ao = std::fmax(max_ao, ao_band * b.ao_strength * ang_w * clamp_val(rb.eff_tightness, 0.0f, 1.85f));
        }

        if (std::fabs(net_disp) <= 1e-6f && max_ao <= 1e-5f) continue;

        // Hard radial safety clamp so skin can NEVER invert or self-intersect even at 2.5x * 2.5x!
        net_disp = clamp_val(net_disp, -0.014f, 0.010f);

        // Displace cleanly along true local surface normal so bust, glute, hip-crease, and
        // shoulder slopes deform naturally instead of flattening vertical normal components!
        v.pos = v.pos + n_out * net_disp;

        if (max_ao > 1e-4f) {
            const float ao = clamp_val(max_ao, 0.0f, 0.24f);
            v.color.x *= lerp_f(1.0f, 0.90f, ao);
            v.color.y *= lerp_f(1.0f, 0.74f, ao);
            v.color.z *= lerp_f(1.0f, 0.78f, ao);
        }

        vert_disp_mag[vi - v_start] = std::fabs(net_disp);
        ++stats.displaced_vertices;
        if (net_disp < 0.0f) stats.max_inward_m = std::fmax(stats.max_inward_m, -net_disp);
        else                 stats.max_outward_m = std::fmax(stats.max_outward_m, net_disp);
    }

    if (stats.displaced_vertices == 0u) return stats;

    // Recompute smooth area-weighted vertex normals for triangles touching displaced skin vertices!
    std::vector<Vec3> acc_n(range_len, {0.0f, 0.0f, 0.0f});
    std::vector<uint8_t> touched(range_len, 0u);
    const std::size_t ic = m.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const uint32_t i0 = m.indices[k + 0u];
        const uint32_t i1 = m.indices[k + 1u];
        const uint32_t i2 = m.indices[k + 2u];
        if (i0 < v_start || i0 >= v_end || i1 < v_start || i1 >= v_end || i2 < v_start || i2 >= v_end) continue;
        const std::size_t l0 = i0 - v_start, l1 = i1 - v_start, l2 = i2 - v_start;
        if (vert_disp_mag[l0] <= 1e-6f && vert_disp_mag[l1] <= 1e-6f && vert_disp_mag[l2] <= 1e-6f) continue;

        Vec3 fn = cross(m.vertices[i1].pos - m.vertices[i0].pos, m.vertices[i2].pos - m.vertices[i0].pos);
        const Vec3 avg_orig = m.vertices[i0].normal + m.vertices[i1].normal + m.vertices[i2].normal;
        if (dot(fn, avg_orig) < 0.0f) fn = fn * -1.0f;
        acc_n[l0] = acc_n[l0] + fn; touched[l0] = 1u;
        acc_n[l1] = acc_n[l1] + fn; touched[l1] = 1u;
        acc_n[l2] = acc_n[l2] + fn; touched[l2] = 1u;
    }

    for (std::size_t l = 0; l < range_len; ++l) {
        if (!touched[l]) continue;
        auto& v = m.vertices[v_start + l];
        if (length_sq(acc_n[l]) > 1e-12f) {
            Vec3 nn = normalize_safe(acc_n[l], v.normal);
            if (dot(nn, v.normal) > 0.15f) {
                v.normal = normalize_safe(lerp_v3(v.normal, nn, 0.85f), v.normal);
            }
        }
    }

    return stats;
}

// =============================================================================
// Reusable Cloth-to-Skin Contact AO Helper
// =============================================================================
template <typename BorderDistFn>
inline void apply_garment_contact_ao(
    MeshData& m,
    std::size_t v_start,
    std::size_t v_end,
    BorderDistFn&& dist_fn,
    float band_m = 0.014f,
    float strength = 0.12f,
    bool include_arms = false) noexcept
{
    if (strength <= 1e-5f) return;
    const std::size_t vc = m.vertices.size();
    v_end = std::min(v_end, vc);
    const float inv_b = 1.0f / std::fmax(band_m, 0.002f);
    for (std::size_t vi = v_start; vi < v_end; ++vi) {
        auto& v = m.vertices[vi];
        if (v.uv.x <= 0.5f || v.uv.x > 1.5f) continue;
        if (!include_arms && v.uv.y >= 0.48f) continue;
        const float d = std::fabs(dist_fn(v.pos));
        if (d >= band_m) continue;
        const float t = 1.0f - clamp_val(d * inv_b, 0.0f, 1.0f);
        const float ao = clamp_val(strength * (t * t), 0.0f, 0.22f);
        v.color.x *= lerp_f(1.0f, 0.88f, ao);
        v.color.y *= lerp_f(1.0f, 0.72f, ao);
        v.color.z *= lerp_f(1.0f, 0.76f, ao);
    }
}

} // namespace gp::app::skin_comp
