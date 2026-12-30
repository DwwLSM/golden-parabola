#pragma once
// =============================================================================
// src/app/skin_compression.hpp — Selective Per-Garment Skin Compression /
//   "Squish" Pipeline & Garment-to-Skin Contact AO (Pure C++23, Zero GL Deps)
// =============================================================================
// 1. State Invariants:
//    - Opt-in per character and per band: ONLY explicitly registered tight
//      garment bands (stocking cuffs, garter straps, corset/obi rims, armbands,
//      bodysuit rims) compress skin; loose draping garments (kimono skirts,
//      sheer tulle veils, sleeves) are never affected.
//    - When `params.enabled == false` or `effective_strength <= 0`, ZERO
//      vertices are moved (bit-exact 0.0 delta!).
//    - Volume-preserving squish profile: inward groove directly beneath the
//      tight band (`~2.5–5.5 mm` at 1.0x) flanked by smooth C1-continuous
//      outward plush bulges (`~35–45%` of groove depth) above/below edges,
//      plus subtle warm-rose/plum crease AO (`~6–10%`) in the groove floor.
//    - Hard radial safety clamp (`[-0.014 m, +0.010 m]`) and area-weighted
//      smooth normal recomputation guarantee finite positions, unit normals,
//      and ZERO inverted normals across extreme strengths `[0.0 .. 2.5]`.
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
    TorsoY         = 0, // Torso/waist/bust/neck horizontal ring (`uv.y < 0.45`, y >= 0.72)
    BothLegsY      = 1, // Left & right thigh/leg horizontal cuffs (`uv.y < 0.45`, y < 0.86)
    BothArmsY      = 2, // Left & right parametric arms (`uv.y >= 0.50`)
    BodysuitTopCut = 3, // AnimeBunnyGirl bodysuit neckline contour (eval_bodysuit_y_top)
    BodysuitLegCut = 4, // AnimeBunnyGirl bodysuit high-cut leg contour (eval_bodysuit_y_bot)
    TorsoXCross    = 5, // Diagonal X/diamond crossing harness cords (`center_y` + slope `center_y_right`)
    BothLegsDualY  = 6, // Twin thigh cords at `center_y` AND `center_y_right` on both legs
    BothArmsDualY  = 7, // Twin arm cords at `center_y` (upper) AND `center_y_right` (forearm)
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

// Static POD per-band specification registered per character in `kCharacterRegistry`
struct CompressionBandDef {
    std::string_view key;
    std::string_view label;
    BandRegion region{BandRegion::TorsoY};
    float center_y{0.60f};           // Canonical Y center (Left leg when BothLegsY)
    float center_y_right{-1.0f};     // Optional right-leg Y center (< 0 => uses center_y)
    float half_band_w{0.012f};       // Half-width of compressed groove band (m)
    float bulge_span{0.024f};        // Smooth outward bulge decay distance outside band edge (m)
    float depth_m{0.0040f};          // Baseline inward groove depth at 1.0x strength (m)
    float bulge_above{0.42f};        // Outward plush bulge ratio above band edge
    float bulge_below{0.36f};        // Outward plush bulge ratio below band edge
    float ao_strength{0.085f};       // Subtle warm-rose/plum crease darkening along groove floor
    float theta_center{0.0f};        // Optional angular mask center (rad, 0 = +Z front, pi = -Z back)
    float theta_half_span{kPi + 1.0f}; // >= pi => full 360-deg band
    bool symmetric_theta{false};     // If true, evaluates |theta| against theta_center +- theta_half_span
    bool default_enabled{true};
    float default_strength{1.0f};
    SquishSide default_side{SquishSide::Both};
};

// Runtime per-band override (zero heap alloc span passed in CharacterBuildContext)
struct CompressionBandOverride {
    std::string_view key;
    bool enabled{true};
    float strength{1.0f};
    SquishSide side{SquishSide::Both};
    bool has_side_override{false};
    float half_band_w_scale{1.0f};   // Groove width multiplier [0.25 .. 3.00]
    float bulge_span_scale{1.0f};    // Bulge spread range multiplier [0.25 .. 3.50]
};

struct ResolvedBandParams {
    float eff_strength{0.0f};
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
        float band_s = def.default_strength;
        float w_scale = 1.0f;
        float sp_scale = 1.0f;
        for (const auto& ov : overrides) {
            if (ov.key == def.key) {
                band_on = ov.enabled;
                if (std::isfinite(ov.strength)) band_s = clamp_val(ov.strength, 0.0f, 2.5f);
                if (ov.has_side_override) out.side = ov.side;
                if (std::isfinite(ov.half_band_w_scale)) w_scale = clamp_val(ov.half_band_w_scale, 0.25f, 3.00f);
                if (std::isfinite(ov.bulge_span_scale)) sp_scale = clamp_val(ov.bulge_span_scale, 0.25f, 3.50f);
                break;
            }
        }
        out.half_band_w = def.half_band_w * w_scale;
        out.bulge_span = def.bulge_span * sp_scale;
        if (!band_on || band_s <= 1e-5f) return out;
        out.eff_strength = gs * band_s;
        return out;
    }

    [[nodiscard]] float effective_strength(const CompressionBandDef& def) const noexcept {
        return resolve_band(def).eff_strength;
    }

    [[nodiscard]] bool find_resolved_band(
        std::span<const CompressionBandDef> bands, std::string_view key,
        ResolvedBandParams& out) const noexcept
    {
        for (const auto& b : bands) {
            if (b.key == key) {
                out = resolve_band(b);
                return out.eff_strength > 1e-5f;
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
                const float eff = effective_strength(b);
                return clamp_val(b.depth_m * eff, 0.0f, 0.014f);
            }
        }
        return 0.0f;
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

// Smooth C1 volume-preserving squish profile as a function of signed offset `s = y - center_y`:
//   - `SquishSide::Both`: symmetric inward groove (`|s| <= w`) + smooth outward bulges on both sides
//   - `SquishSide::AboveOnly`: strictly zero displacement & zero AO for `s <= 0` (covered side below);
//     clean C1 inward pinch along rim `0 < s < w`, then smooth plush outward bulge strictly above `w <= s < w + sp`
//   - `SquishSide::BelowOnly`: exact mirror on `-s` (strictly zero displacement & zero AO for `s >= 0`)
inline void eval_squish_profile(
    float s, float half_w, float bulge_span,
    float depth, float bulge_above, float bulge_below,
    float& out_disp, float& out_groove_ao,
    SquishSide side = SquishSide::Both) noexcept
{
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
            // Smooth C1 one-sided inward tuck right at the garment edge (zero at t_s=0 & t_s=w, peak near t_s=0.38*w)
            const float u = t_s / w;
            const float u_g = std::pow(u, 0.72f);
            const float sw = std::sin(u_g * kPi);
            const float g = sw * sw;
            out_disp = -depth * g;
            out_groove_ao = g;
            return;
        }
        // Strictly one-sided outward plush bulge immediately outside the rim (w <= t_s < w + sp)
        const float u = (t_s - w) / sp;
        const float bulge_ratio = (side == SquishSide::AboveOnly) ? bulge_above : bulge_below;
        const float u_skew = std::pow(u, 0.78f);
        const float s_wave = std::sin(u_skew * kPi);
        out_disp = depth * bulge_ratio * (s_wave * s_wave);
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
        // Smooth cosine-bell inward pinch (for wider bands like obi/corset, subtly broader plateau)
        const float u = abs_s / w; // [0..1]
        const float c = std::cos(u * (0.5f * kPi));
        const float groove_shape = (w > 0.025f) ? std::pow(c, 1.15f) : (c * c);
        out_disp = -depth * groove_shape;
        // Crease AO concentrates cleanly along the deepest compression rim/floor
        out_groove_ao = (w > 0.025f)
            ? clamp_val(0.55f * groove_shape + 0.45f * std::exp(-std::pow((u - 0.82f) / 0.22f, 2.0f)), 0.0f, 1.0f)
            : groove_shape;
        return;
    }

    // Outside tight band edge: smooth sin^2 outward plush bulge (C1 zero at both u=0 and u=1!)
    const float u = (abs_s - w) / sp; // (0..1)
    const float bulge_ratio = (s >= 0.0f) ? bulge_above : bulge_below;
    // Skew peak slightly closer to the tight band edge (u ~ 0.38) for natural elastic flesh roll!
    const float u_skew = std::pow(u, 0.78f);
    const float s_wave = std::sin(u_skew * kPi);
    out_disp = depth * bulge_ratio * (s_wave * s_wave);
    // Faint contact shadow lingering right at the very lip of the bulge (u < 0.25)
    out_groove_ao = 0.22f * std::pow(1.0f - clamp_val(u / 0.28f, 0.0f, 1.0f), 2.0f);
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

} // namespace detail

// =============================================================================
// Execute Selective Skin Compression Pass on a Vertex Range of `MeshData`
//   - Only skin vertices (`uv.x in (0.5, 1.5]`) inside `[v_start, v_end)` are
//     eligible; loose garments, cloth panels, veils, hair, and accessories are
//     100% untouched.
//   - Safe to run once on canonical SDF body + legs (`TorsoY`, `BothLegsY`,
//     `Bodysuit*`) and optionally on dedicated curved-spline arms (`BothArmsY`).
// =============================================================================
inline CompressionStats apply_skin_compression_to_range(
    MeshData& m,
    std::size_t v_start,
    std::size_t v_end,
    std::span<const CompressionBandDef> bands,
    const SkinCompressionParams& params,
    const bunny_sdf::CharacterGeomParams& gp = {},
    bunny_sdf::BunnyOutfitCut bunny_cut = bunny_sdf::BunnyOutfitCut::StraightDrop) noexcept
{
    CompressionStats stats{};
    if (!params.enabled || bands.empty()) return stats;
    const std::size_t vc = m.vertices.size();
    v_end = std::min(v_end, vc);
    if (v_start >= v_end) return stats;

    // Fast pre-check: if all bands have 0 effective strength, exit immediately with bit-exact 0 delta!
    bool any_active = false;
    for (const auto& b : bands) {
        if (params.effective_strength(b) > 1e-5f) {
            any_active = true;
            break;
        }
    }
    if (!any_active) return stats;

    const std::size_t range_len = v_end - v_start;
    std::vector<float> vert_disp_mag(range_len, 0.0f);

    for (std::size_t vi = v_start; vi < v_end; ++vi) {
        auto& v = m.vertices[vi];
        // Strictly skin vertices only!
        if (v.uv.x <= 0.5f || v.uv.x > 1.5f) continue;

        const float y = v.pos.y;
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        const float lx = v.pos.x - sx;
        const float lz = v.pos.z - sz;
        const bool is_arm_vert = (v.uv.y >= 0.48f) && (y >= 0.86f || std::fabs(lx) > 0.175f);
        const float theta_torso = std::atan2(lx, lz + 1e-6f);

        float net_disp = 0.0f;
        float max_ao = 0.0f;

        for (const auto& b : bands) {
            const ResolvedBandParams rb = params.resolve_band(b);
            const float eff = rb.eff_strength;
            if (eff <= 1e-5f) continue;

            float s = 0.0f;
            float ang_w = 1.0f;

            if (b.region == BandRegion::BothArmsY || b.region == BandRegion::BothArmsDualY) {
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

                if (b.region == BandRegion::BothLegsY || b.region == BandRegion::BothLegsDualY) {
                    if (y > 0.86f || y < 0.08f) continue;
                    const bool is_right = (lx >= 0.0f);
                    if (b.region == BandRegion::BothLegsDualY && b.center_y_right >= 0.0f) {
                        const float s1 = y - b.center_y;
                        const float s2 = y - b.center_y_right;
                        s = (std::fabs(s1) <= std::fabs(s2)) ? s1 : s2;
                    } else {
                        const float cy = (is_right && b.center_y_right >= 0.0f) ? b.center_y_right : b.center_y;
                        s = y - cy;
                    }
                    if (b.theta_half_span < kPi) {
                        // Compute local angle around leg centerline
                        const float t_est = clamp_val((0.83f - y) / 0.74f, 0.0f, 1.0f);
                        Vec3 lc{}; float lrx = 0.05f, lrz = 0.05f;
                        bunny_sdf::sample_leg_spline(is_right, t_est, lc, lrx, lrz, gp);
                        const float th_leg = std::atan2((v.pos.x - lc.x) * (is_right ? 1.0f : -1.0f),
                                                        (v.pos.z - lc.z) + 1e-6f);
                        ang_w = detail::eval_angular_weight(th_leg, b);
                    }
                } else if (b.region == BandRegion::TorsoY) {
                    if (y < 0.72f || y > 1.46f) continue;
                    s = y - b.center_y;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::TorsoXCross) {
                    if (y < 0.76f || y > 1.42f) continue;
                    const float slope = (b.center_y_right > 1e-4f) ? b.center_y_right : 0.065f;
                    const float d_th = std::fabs(theta_torso) - std::fabs(b.theta_center);
                    const float y_a = b.center_y + slope * d_th;
                    const float y_b = b.center_y - slope * d_th;
                    const float sa = y - y_a;
                    const float sb = y - y_b;
                    s = ((std::fabs(sa) <= std::fabs(sb)) ? sa : sb) * 0.86f;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::BodysuitTopCut) {
                    if (y < 0.85f || y > 1.40f) continue;
                    const float y_cut = bunny_sdf::eval_bodysuit_y_top(theta_torso, bunny_cut);
                    s = y - y_cut;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                } else if (b.region == BandRegion::BodysuitLegCut) {
                    if (y < 0.65f || y > 1.05f) continue;
                    const float y_cut = bunny_sdf::eval_bodysuit_y_bot(theta_torso);
                    s = y - y_cut;
                    ang_w = detail::eval_angular_weight(theta_torso, b);
                }
            }

            if (ang_w <= 1e-4f) continue;

            float d_band = 0.0f, ao_band = 0.0f;
            detail::eval_squish_profile(
                s, rb.half_band_w, rb.bulge_span,
                b.depth_m * eff, b.bulge_above, b.bulge_below,
                d_band, ao_band, rb.side);

            net_disp += d_band * ang_w;
            max_ao = std::fmax(max_ao, ao_band * b.ao_strength * ang_w * clamp_val(eff, 0.0f, 1.85f));
        }

        if (std::fabs(net_disp) <= 1e-6f && max_ao <= 1e-5f) continue;

        // Hard radial safety clamp so skin can NEVER invert or self-intersect even at 2.5x * 2.5x!
        net_disp = clamp_val(net_disp, -0.014f, 0.010f);

        // Displace predominantly along horizontal outward normal on torso/legs, or full cylinder normal on arms!
        Vec3 n_out = normalize_safe(v.normal, {lx, 0.0f, lz});
        Vec3 radial_dir = is_arm_vert ? n_out : normalize_safe({n_out.x, n_out.y * 0.25f, n_out.z}, n_out);
        v.pos = v.pos + radial_dir * net_disp;

        if (max_ao > 1e-4f) {
            const float ao = clamp_val(max_ao, 0.0f, 0.24f);
            // Warm-rose/plum crease darkening (reads crisply under cel lighting without muddy gray!)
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

    // Recompute smooth area-weighted vertex normals for all triangles touching displaced skin vertices!
    // Keeps unaffected vertices bit-exact while giving grooves & bulges crisp cel-shading highlights.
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
            // Guarantee unit outward normal never flips backward relative to original SDF normal
            if (dot(nn, v.normal) > 0.15f) {
                v.normal = normalize_safe(lerp_v3(v.normal, nn, 0.85f), v.normal);
            }
        }
    }

    return stats;
}

// =============================================================================
// Reusable Cloth-to-Skin Contact AO Helper (Phase 2 Grounding)
//   Darkens skin vertices softly (`~8-14%` warm rose-plum) within `band_m`
//   of a garment border evaluator `dist_fn(pos) -> signed distance to border`
//   so necklines, obi/corset edges, cuffs, and straps read as genuinely worn!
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
