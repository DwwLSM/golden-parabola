#pragma once
// =============================================================================
// src/app/characters/kurenai_kunoichi.hpp — "Kurenai — Crimson Kunoichi"
//   Original Comic-Con Showcase Coser Built Natively on Universal
//   BodyProportionParams + Data-Driven Per-Character Custom Parameters!
// =============================================================================
// 1. State Invariants:
//    - Emits ONE flat POD `MeshData` grounded cleanly at y = 0.0 m, facing +Z,
//      with finite vertices, unit normals, and 100% outward-CCW winding.
//    - Real 3D Layered Cloth Geometry (ZERO body paint!):
//        * Sleeveless open-side crimson-and-white short kimono bodice with
//          traditional left-over-right V-neck overlap, layered white silk
//          collar lapels (`eri`), gold piping, and visible inner lining.
//        * Layered front & back hanging short-kimono skirt panels with crisp
//          open side slits, white/gold hem borders, and real wall thickness.
//        * Wide SDF-conforming obi waist sash with gold obijime cord/clasp
//          and a prominent sculpted 3D back ribbon bow + flowing tails.
//        * Dedicated rigged kunoichi arms, wrist guards (`kote`), sculpted
//          hands with individual 2-segment fingers, optional folding fan
//          (`sensu`), heeled kunoichi sandals with shin lacing, and a lush
//          12-strand high flowing ponytail with floral kanzashi hairpin.
//    - Natively wired to ALL 14 universal `BodyProportionParams` AND 8
//      character-specific custom sliders (`kimono_hem_length`, `cloth_thickness`,
//      `collar_depth`, `side_slit_width`, `obi_height`, `back_bow_scale`,
//      `ponytail_length`, `fan_scale`).
// 2. Ownership & Boundaries:
//    - Pure C++23 header included by `character_registry.hpp` AFTER
//      `CharacterBuildContext` is defined. Zero SDL/GL/audio dependencies.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app::kurenai {

struct KurenaiCustomParams {
    float kimono_hem_length{0.275f}; // Skirt panel drop below obi bottom (m) [0.16 .. 0.42]
    float cloth_thickness{0.0040f};  // Real double-sided kimono cloth thickness (m) [0.0018 .. 0.0080]
    float collar_depth{0.105f};      // V-neck collar plunge depth below collarbone (m) [0.040 .. 0.175]
    float side_slit_width{0.36f};    // Open side-slit angular width (rad) [0.18 .. 0.58]
    float obi_height{0.112f};        // Wide obi waist sash vertical height (m) [0.065 .. 0.165]
    float back_bow_scale{1.05f};     // Prominent sculpted 3D back ribbon bow scale [0.50 .. 1.65]
    float ponytail_length{1.00f};    // High flowing ponytail length multiplier [0.55 .. 1.45]
    float fan_scale{1.00f};          // Right-hand folding fan scale (0 = hidden) [0.00 .. 1.50]
};

namespace detail {

inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kCrimson{0.84f, 0.10f, 0.16f, 1.0f};
inline constexpr Vec4 kCrimsonDeep{0.54f, 0.05f, 0.10f, 1.0f};
inline constexpr Vec4 kWhiteSilk{0.97f, 0.96f, 0.94f, 1.0f};
inline constexpr Vec4 kGold{0.94f, 0.76f, 0.28f, 1.0f};
inline constexpr Vec4 kGoldHi{0.99f, 0.88f, 0.48f, 1.0f};
inline constexpr Vec4 kObiDark{0.14f, 0.09f, 0.14f, 1.0f};
inline constexpr Vec4 kUnderCloth{0.12f, 0.06f, 0.09f, 1.0f};
inline constexpr Vec4 kTabiBlack{0.11f, 0.10f, 0.13f, 1.0f};
inline constexpr Vec4 kHairRoot{0.17f, 0.10f, 0.10f, 1.0f};
inline constexpr Vec4 kHairTip{0.08f, 0.05f, 0.06f, 1.0f};

inline constexpr float kChSatin = 3.95f;

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

// Sample outermost radial distance from contrapposto spine to torso/bust/glute SDF
[[nodiscard]] inline float sample_torso_r(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.28f * std::fmax(1.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale));
    float r_lo = 0.015f;
    float r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.015f; r -= 0.0025f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.0025f);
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

// Push radius strictly clear of 3D torso SDF by at least min_clear meters
[[nodiscard]] inline float enforce_sdf_clear_r(
    float theta, float y, float r_init, float min_clear,
    const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const float sx = bunny_sdf::spine_x(y);
    const float sz = bunny_sdf::spine_z(y);
    const float st = std::sin(theta), ct = std::cos(theta);
    float r = r_init;
    for (int it = 0; it < 5; ++it) {
        const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * r, y, sz + ct * r}, gp);
        if (d >= min_clear) break;
        r += (min_clear + 0.0004f - d) * 1.15f;
    }
    return r;
}

// Double-sided thick cloth patch with outward-CCW outer face, shaded inner lining,
// and closed 4-edge thickness walls!
template <typename PosFn, typename ColFn>
inline void append_thick_cloth_patch(
    MeshData& m,
    int nu,
    int nv,
    float thick,
    PosFn&& pos_fn,
    ColFn&& col_fn,
    Vec2 uv_out,
    Vec2 uv_in,
    bool close_u0 = true,
    bool close_u1 = true,
    bool close_v0 = true,
    bool close_v1 = true)
{
    const int su = nu + 1;
    const int sv = nv + 1;
    const std::size_t total = static_cast<std::size_t>(su) * static_cast<std::size_t>(sv);
    std::vector<Vec3> P(total), N(total);
    std::vector<Vec4> C(total);

    auto at = [su](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(su) + static_cast<std::size_t>(iu);
    };

    const float eps = 1e-3f;
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(nu);
            const Vec3 p = pos_fn(u, v);
            const Vec3 du = pos_fn(std::fmin(1.0f, u + eps), v) - pos_fn(std::fmax(0.0f, u - eps), v);
            const Vec3 dv = pos_fn(u, std::fmin(1.0f, v + eps)) - pos_fn(u, std::fmax(0.0f, v - eps));
            const Vec3 n = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            const std::size_t idx = at(iu, iv);
            P[idx] = p;
            N[idx] = n;
            C[idx] = col_fn(u, v);
        }
    }

    const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i < total; ++i) {
        m.vertices.push_back({P[i], N[i], C[i], uv_out});
    }
    const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i < total; ++i) {
        m.vertices.push_back({P[i] - N[i] * thick, N[i] * -1.0f, darken(C[i], 0.72f), uv_in});
    }

    for (int iv = 0; iv < nv; ++iv) {
        for (int iu = 0; iu < nu; ++iu) {
            const uint32_t a = ob + static_cast<uint32_t>(at(iu, iv));
            const uint32_t b = ob + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t c = ob + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t d = ob + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);

            const uint32_t ia = ib + static_cast<uint32_t>(at(iu, iv));
            const uint32_t ib2 = ib + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t ic = ib + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t id = ib + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib2);
            m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
        }
    }

    auto emit_rim = [&](std::size_t ia, std::size_t ib2, bool flip_w) {
        const Vec3 pa = P[ia], pb = P[ib2];
        const Vec3 pai = pa - N[ia] * thick;
        const Vec3 pbi = pb - N[ib2] * thick;
        const Vec3 e1 = flip_w ? (pai - pa) : (pb - pa);
        const Vec3 e2 = flip_w ? (pb - pa) : (pai - pa);
        const Vec3 rn = normalize_safe(cross(e1, e2), N[ia]);
        const Vec4 rc = darken(C[ia], 0.92f);
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({pa,  rn, rc, uv_out});
        m.vertices.push_back({pb,  rn, rc, uv_out});
        m.vertices.push_back({pbi, rn, rc, uv_out});
        m.vertices.push_back({pai, rn, rc, uv_out});
        if (!flip_w) {
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
        } else {
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 3u); m.indices.push_back(bi + 2u);
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 1u);
        }
    };

    if (close_v0) { for (int iu = 0; iu < nu; ++iu) emit_rim(at(iu, 0), at(iu + 1, 0), true); }
    if (close_v1) { for (int iu = 0; iu < nu; ++iu) emit_rim(at(iu, nv), at(iu + 1, nv), false); }
    if (close_u0) { for (int iv = 0; iv < nv; ++iv) emit_rim(at(0, iv), at(0, iv + 1), false); }
    if (close_u1) { for (int iv = 0; iv < nv; ++iv) emit_rim(at(nu, iv), at(nu, iv + 1), true); }
}

// Closed smooth 3D piping tube along a loop of points
inline void append_piping_loop(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<Vec3>& out_nrms,
    float radius, Vec4 col, Vec2 uv, int radial_segs = 8)
{
    const std::size_t n = pts.size();
    if (n < 4u) return;
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i <= n; ++i) {
        const std::size_t idx = i % n;
        const std::size_t ip  = (idx + n - 1u) % n;
        const std::size_t in  = (idx + 1u) % n;
        const Vec3 tang = normalize_safe(pts[in] - pts[ip], {1.0f, 0.0f, 0.0f});
        const Vec3 e1 = normalize_safe(out_nrms[idx] - tang * dot(out_nrms[idx], tang), {0.0f, 0.0f, 1.0f});
        const Vec3 e2 = normalize_safe(cross(e1, tang), {0.0f, 1.0f, 0.0f});
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(radial_segs));
            const Vec3 nrm = normalize_safe(e1 * std::cos(ang) + e2 * std::sin(ang), e1);
            m.vertices.push_back({pts[idx] + nrm * radius, nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(radial_segs + 1);
    for (std::size_t i = 0; i < n; ++i) {
        for (int s = 0; s < radial_segs; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + stride, c = a + 1u, d = b + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }
}

// =============================================================================
// 1. Tailored High-Cut Under-Shorts (Clean 360-deg Coverage Under Open Sides)
// =============================================================================
inline void append_kunoichi_undershorts(
    MeshData& m, const MeshData& base_body, const bunny_sdf::CharacterGeomParams& gp)
{
    static constexpr float kOff = 0.0026f;
    const std::size_t ic = base_body.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const auto& v0 = base_body.vertices[base_body.indices[k + 0u]];
        const auto& v1 = base_body.vertices[base_body.indices[k + 1u]];
        const auto& v2 = base_body.vertices[base_body.indices[k + 2u]];
        if (v0.uv.x < 0.5f || v0.uv.y > 0.45f || v1.uv.y > 0.45f || v2.uv.y > 0.45f) continue;
        const float yc = (v0.pos.y + v1.pos.y + v2.pos.y) * (1.0f / 3.0f);
        if (yc < 0.72f || yc > 0.965f) continue;
        const float cx = (v0.pos.x + v1.pos.x + v2.pos.x) * (1.0f / 3.0f) - bunny_sdf::spine_x(yc);
        const float cz = (v0.pos.z + v1.pos.z + v2.pos.z) * (1.0f / 3.0f) - bunny_sdf::spine_z(yc);
        const float th = std::atan2(cx, cz + 1e-6f);
        const float y_bot = bunny_sdf::eval_bodysuit_y_bot(th) - 0.015f;
        if (yc < y_bot) continue;

        const uint32_t b = static_cast<uint32_t>(m.vertices.size());
        for (const auto* vp : {&v0, &v1, &v2}) {
            const Vec3 n = normalize_safe(vp->normal, {0.0f, 0.0f, 1.0f});
            m.vertices.push_back({vp->pos + n * kOff, n, kUnderCloth, {kChSatin, 0.40f}});
        }
        m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
    }
    const std::size_t sg = m.vertices.size();
    const float gx = bunny_sdf::spine_x(0.75f);
    const float gz = bunny_sdf::spine_z(0.75f);
    m.add_ellipsoid({gx, 0.742f, gz}, {0.045f * gp.body.hip_width_scale, 0.025f, 0.068f}, 6, 10, kUnderCloth);
    for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.40f};
}

// =============================================================================
// 2. Real 3D Sleeveless Open-Side Short-Kimono Bodice + White Collar Lapels (`Eri`)
//    Traditional left-over-right V-neck overlap with visible fabric thickness!
// =============================================================================
inline void append_kimono_bodice_and_collar(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp)
{
    const float thick = clamp_val(kp.cloth_thickness, 0.0018f, 0.0080f);
    const float base_off = std::fmax(0.0056f, thick + 0.0018f);
    const float y_v_apex = clamp_val(1.318f - kp.collar_depth, 1.115f, 1.290f);
    const float y_bot = 0.995f;
    const float y_top = 1.356f;

    // Helper: evaluate SDF surface point at (theta, y) with smooth fabric bridging + strict clearance
    auto eval_bodice_pt = [&](float theta, float y, float extra_off) noexcept -> Vec3 {
        float r0 = sample_torso_r(theta, y, gp);
        // Gentle fabric tension bridge across front cleavage & back spine groove
        const float r_l = sample_torso_r(theta - 0.24f, y, gp);
        const float r_r = sample_torso_r(theta + 0.24f, y, gp);
        const float r_bridge = std::fmax(r0, 0.5f * (r_l + r_r) * 0.975f);
        const float front_w = bunny_sdf::smoothstep_f(-0.20f, 0.35f, std::cos(theta));
        float r = lerp_f(r0, r_bridge, lerp_f(0.75f, 0.82f, front_w)) + base_off + extra_off;
        r = enforce_sdf_clear_r(theta, y, r, base_off + extra_off - 0.0004f, gp);
        return {bunny_sdf::spine_x(y) + std::sin(theta) * r, y, bunny_sdf::spine_z(y) + std::cos(theta) * r};
    };

    // --- 2a. Front Left-Over-Right Overlapping Kimono Bodice Panels (Sleeveless Open-Side!) ---
    // side = +1 (right torso / under-lapel, crosses toward -X), side = -1 (left torso / over-lapel, crosses over +X!)
    for (int pass = 0; pass < 2; ++pass) {
        const bool is_over = (pass == 1);
        const float sgn = is_over ? -1.0f : 1.0f; // Over-panel starts on -X (character's left) and crosses over +X!
        const float layer_off = is_over ? (thick + 0.0018f) : 0.0f;

        // u in [0, 1]: inner V-neck edge -> outer sleeveless side-cutout edge
        // v in [0, 1]: bottom tucked into obi (0.995) -> shoulder strap crest (1.356)
        auto panel_pos = [&](float u, float v) noexcept -> Vec3 {
            // Re-orient u so cross(du, dv) always points OUTWARD (+Z/+X)!
            const float u_ord = is_over ? (1.0f - u) : u;
            const float y = lerp_f(y_bot, y_top, v);

            // Inner V-neck slant: crosses past center below y_v_apex, opens out toward neck base at y_top!
            const float above_v = clamp_val((y - y_v_apex) / std::fmax(y_top - y_v_apex, 0.03f), 0.0f, 1.0f);
            const float below_v = clamp_val((y_v_apex - y) / std::fmax(y_v_apex - y_bot, 0.03f), 0.0f, 1.0f);
            const float th_inner = sgn * (0.44f * std::pow(above_v, 0.92f) - 0.34f * below_v);

            // Outer sleeveless open-side silhouette: broad over shoulder & bust, curved inward cutout at ribs!
            const float side_scoop = 0.24f * std::sin(clamp_val((v - 0.08f) / 0.72f, 0.0f, 1.0f) * kPi);
            const float th_outer = sgn * (1.16f - side_scoop - 0.14f * bunny_sdf::smoothstep_f(0.80f, 1.0f, v));

            const float th = lerp_f(th_inner, th_outer, u_ord);
            return eval_bodice_pt(th, y, layer_off);
        };

        auto panel_col = [&](float u, float) noexcept -> Vec4 {
            const float u_ord = is_over ? (1.0f - u) : u;
            // Crisp white silk border trim along outer sleeveless side-cutout edge!
            if (u_ord > 0.90f) return kWhiteSilk;
            if (u_ord > 0.86f) return kGold;
            return kCrimson;
        };

        append_thick_cloth_patch(
            m, 22, 24, thick, panel_pos, panel_col,
            {kChSatin, 0.78f}, {kChSatin, 0.30f},
            true, true, false, true);

        // --- Layered 3D White Silk Collar Lapel (`Eri`) standing proud along the V-neck edge! ---
        auto lapel_pos = [&](float u, float v) noexcept -> Vec3 {
            const float u_ord = is_over ? (1.0f - u) : u;
            const float y = lerp_f(y_bot + 0.02f, y_top + 0.006f, v);
            const float above_v = clamp_val((y - y_v_apex) / std::fmax(y_top - y_v_apex, 0.03f), 0.0f, 1.0f);
            const float below_v = clamp_val((y_v_apex - y) / std::fmax(y_v_apex - y_bot, 0.03f), 0.0f, 1.0f);
            const float th_inner = sgn * (0.44f * std::pow(above_v, 0.92f) - 0.34f * below_v);
            const float lapel_w = lerp_f(0.18f, 0.24f, v);
            const float th = th_inner + sgn * (u_ord * lapel_w - 0.04f);
            return eval_bodice_pt(th, y, layer_off + thick * 0.65f + 0.0018f);
        };
        auto lapel_col = [&](float u, float) noexcept -> Vec4 {
            const float u_ord = is_over ? (1.0f - u) : u;
            if (u_ord > 0.82f) return kGold;
            return kWhiteSilk;
        };
        append_thick_cloth_patch(
            m, 8, 22, thick * 0.85f, lapel_pos, lapel_col,
            {kChSatin, 0.84f}, {kChSatin, 0.36f},
            true, true, false, true);
    }

    // --- 2b. Back Sleeveless Kimono Bodice Panel + Back White Collar Band ---
    {
        auto back_pos = [&](float u, float v) noexcept -> Vec3 {
            // u in [0, 1] sweeps across back: (+pi - span) -> pi -> (+pi + span), du = -X at back, dv = +Y -> cross(du, dv) = -Z (OUTWARD!)
            const float y = lerp_f(y_bot, y_top, v);
            const float side_scoop = 0.24f * std::sin(clamp_val((v - 0.08f) / 0.72f, 0.0f, 1.0f) * kPi);
            const float half_back = 1.12f - side_scoop - 0.26f * bunny_sdf::smoothstep_f(0.80f, 1.0f, v);
            const float th = kPi + lerp_f(-half_back, half_back, u);
            return eval_bodice_pt(th, y, 0.0f);
        };
        auto back_col = [](float u, float v) noexcept -> Vec4 {
            if (v > 0.86f) return kWhiteSilk;
            if (v > 0.83f) return kGold;
            if (u < 0.08f || u > 0.92f) return kWhiteSilk;
            return kCrimson;
        };
        append_thick_cloth_patch(
            m, 26, 22, thick, back_pos, back_col,
            {kChSatin, 0.76f}, {kChSatin, 0.30f},
            true, true, false, true);
    }

    // --- 2c. Shoulder Caps Connecting Front & Back Kimono Straps Smoothly Over Collarbones ---
    for (float sgn : {-1.0f, 1.0f}) {
        auto sh_pos = [&](float u, float v) noexcept -> Vec3 {
            // u in [0, 1]: inner neck -> outer deltoid; v in [0, 1]: front -> back
            const float u_ord = (sgn > 0.0f) ? u : (1.0f - u);
            const float x_in  = bunny_sdf::spine_x(1.36f) + sgn * 0.048f;
            const float x_out = sgn * (0.128f * gp.body.shoulder_width_scale);
            const float x = lerp_f(x_in, x_out, u_ord);
            const float ang = lerp_f(-0.92f, 0.92f, v); // front (+Z) -> crown -> back (-Z)
            const float y_base = lerp_f(1.374f, 1.336f, u_ord);
            const float y = y_base + 0.016f * std::cos(ang);
            const float z = bunny_sdf::spine_z(y) + 0.056f * std::sin(-ang);
            Vec3 p{x, y, z};
            for (int it = 0; it < 4; ++it) {
                const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                if (d >= base_off + 0.002f) break;
                const Vec3 g = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), {0.0f, 1.0f, 0.0f});
                p = p + g * (base_off + 0.0025f - d);
            }
            return p;
        };
        auto sh_col = [&](float u, float) noexcept -> Vec4 {
            const float u_ord = (sgn > 0.0f) ? u : (1.0f - u);
            if (u_ord < 0.24f) return kWhiteSilk;
            if (u_ord > 0.86f) return kWhiteSilk;
            return kCrimson;
        };
        append_thick_cloth_patch(
            m, 10, 12, thick, sh_pos, sh_col,
            {kChSatin, 0.78f}, {kChSatin, 0.32f},
            true, true, false, false);
    }
}

// =============================================================================
// 3. Wide Sculpted Obi Waist Sash + Front Obijime Cord + Prominent 3D Back Bow
// =============================================================================
struct ObiAnchors {
    float y_bot{0.960f};
    float y_top{1.072f};
    Vec3 back_bow_pos{0.0f, 1.015f, -0.085f};
    Vec3 back_bow_nrm{0.0f, 0.0f, -1.0f};
    std::array<float, 16> back_panel_y{};
    std::array<float, 16> back_panel_z{};

    [[nodiscard]] float eval_back_z(float y) const noexcept {
        if (y >= back_panel_y.front()) return back_panel_z.front();
        if (y <= back_panel_y.back()) return back_panel_z.back();
        for (std::size_t k = 0; k + 1u < back_panel_y.size(); ++k) {
            if (y <= back_panel_y[k] && y >= back_panel_y[k + 1u]) {
                const float sp = back_panel_y[k] - back_panel_y[k + 1u];
                const float t = (sp > 1e-6f) ? ((back_panel_y[k] - y) / sp) : 0.0f;
                return lerp_f(back_panel_z[k], back_panel_z[k + 1u], clamp_val(t, 0.0f, 1.0f));
            }
        }
        return back_panel_z.back();
    }
};

[[nodiscard]] inline ObiAnchors append_obi_and_skirt_panels(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp)
{
    ObiAnchors anc{};
    const float obi_h = clamp_val(kp.obi_height, 0.065f, 0.165f);
    const float obi_yc = 1.016f;
    anc.y_bot = obi_yc - 0.5f * obi_h;
    anc.y_top = obi_yc + 0.5f * obi_h;

    const float thick = clamp_val(kp.cloth_thickness, 0.0018f, 0.0080f);
    const float obi_off = std::fmax(0.0115f, thick * 2.2f + 0.0035f); // Proudly wraps over kimono bodice!
    const float obi_thick = thick + 0.0032f;

    // --- 3a. 360-deg Wide Sculpted Obi Waistband (White + Deep Plum/Gold Brocade + Crimson Piping) ---
    static constexpr int kOSegs = 96;
    static constexpr int kORings = 7;
    const float doth = kTwoPi / static_cast<float>(kOSegs);

    std::array<std::vector<Vec3>, kORings> oP_out{}, oP_in{}, oN_out{};
    std::array<float, kORings> oY{};
    for (int j = 0; j < kORings; ++j) {
        const float v = static_cast<float>(j) / static_cast<float>(kORings - 1);
        oY[j] = lerp_f(anc.y_bot, anc.y_top, v);
        const float sx = bunny_sdf::spine_x(oY[j]);
        const float sz = bunny_sdf::spine_z(oY[j]);
        oP_out[j].resize(static_cast<std::size_t>(kOSegs));
        oP_in[j].resize(static_cast<std::size_t>(kOSegs));
        oN_out[j].resize(static_cast<std::size_t>(kOSegs));

        std::vector<float> r_ring(static_cast<std::size_t>(kOSegs));
        for (int i = 0; i < kOSegs; ++i) {
            const float th = static_cast<float>(i) * doth;
            const float r0 = sample_torso_r(th, oY[j], gp);
            r_ring[static_cast<std::size_t>(i)] = enforce_sdf_clear_r(th, oY[j], r0 + obi_off, obi_off, gp);
        }
        // 3 periodic smoothing passes so obi reads as a crisp structured brocade belt
        std::vector<float> tmp(static_cast<std::size_t>(kOSegs));
        for (int p = 0; p < 3; ++p) {
            for (int i = 0; i < kOSegs; ++i) {
                const int im = (i + kOSegs - 1) % kOSegs;
                const int ip = (i + 1) % kOSegs;
                tmp[static_cast<std::size_t>(i)] = std::fmax(
                    r_ring[static_cast<std::size_t>(i)],
                    0.25f * r_ring[static_cast<std::size_t>(im)] + 0.50f * r_ring[static_cast<std::size_t>(i)] + 0.25f * r_ring[static_cast<std::size_t>(ip)]);
            }
            r_ring.swap(tmp);
        }
        for (int i = 0; i < kOSegs; ++i) {
            const float th = static_cast<float>(i) * doth;
            const float st = std::sin(th), ct = std::cos(th);
            const float ro = r_ring[static_cast<std::size_t>(i)];
            const float ri = std::fmax(0.03f, ro - obi_thick);
            oP_out[j][static_cast<std::size_t>(i)] = {sx + st * ro, oY[j], sz + ct * ro};
            oP_in[j][static_cast<std::size_t>(i)]  = {sx + st * ri, oY[j], sz + ct * ri};
        }
    }
    for (int j = 0; j < kORings; ++j) {
        const int jm = std::max(0, j - 1);
        const int jp = std::min(kORings - 1, j + 1);
        for (int i = 0; i < kOSegs; ++i) {
            const int im = (i + kOSegs - 1) % kOSegs;
            const int ip = (i + 1) % kOSegs;
            const float th = static_cast<float>(i) * doth;
            const Vec3 dt = oP_out[j][static_cast<std::size_t>(ip)] - oP_out[j][static_cast<std::size_t>(im)];
            const Vec3 dy = oP_out[jp][static_cast<std::size_t>(i)] - oP_out[jm][static_cast<std::size_t>(i)];
            oN_out[j][static_cast<std::size_t>(i)] = normalize_safe(cross(dt, dy), {std::sin(th), 0.0f, std::cos(th)});
        }
    }

    // Duplicated strip colors across obi height: White top trim -> Deep Plum-Black brocade -> White bottom trim
    const Vec4 obi_band_cols[kORings - 1] = {
        kWhiteSilk, kObiDark, kObiDark, kObiDark, kObiDark, kWhiteSilk
    };
    const uint32_t stride = static_cast<uint32_t>(kOSegs + 1);
    for (int j = 0; j < kORings - 1; ++j) {
        const Vec4 col = obi_band_cols[j];
        const Vec4 col_in = darken(col, 0.78f);
        const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
        for (int r : {j, j + 1}) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                m.vertices.push_back({oP_out[r][idx], oN_out[r][idx], col, {kChSatin, 0.80f}});
            }
        }
        const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
        for (int r : {j, j + 1}) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                m.vertices.push_back({oP_in[r][idx], oN_out[r][idx] * -1.0f, col_in, {kChSatin, 0.30f}});
            }
        }
        for (int i = 0; i < kOSegs; ++i) {
            const uint32_t a = ob + static_cast<uint32_t>(i);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);

            const uint32_t ia = ib + static_cast<uint32_t>(i);
            const uint32_t ib2 = ia + 1u, ic = ia + stride, id = ic + 1u;
            m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib2);
            m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
        }
    }
    // Top & bottom closed thickness rims + gold brocade piping + center gold obijime cord!
    auto emit_obi_cap = [&](int jr, bool is_top) {
        const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
        const Vec3 ydir = is_top ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{0.0f, -1.0f, 0.0f};
        for (int row = 0; row < 2; ++row) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                const Vec3 pos = (row == 0) ? oP_out[jr][idx] : oP_in[jr][idx];
                m.vertices.push_back({pos, ydir, kWhiteSilk, {kChSatin, 0.80f}});
            }
        }
        for (int i = 0; i < kOSegs; ++i) {
            const uint32_t a = cb + static_cast<uint32_t>(i);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            if (is_top) {
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            } else {
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            }
        }
    };
    emit_obi_cap(kORings - 1, true);
    emit_obi_cap(0, false);

    // Gold border piping + central crimson/gold obijime cord & front obidome clasp
    std::vector<Vec3> p_top(kOSegs), p_bot(kOSegs), p_mid(kOSegs);
    for (int i = 0; i < kOSegs; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        p_top[idx] = oP_out[kORings - 1][idx] + oN_out[kORings - 1][idx] * 0.0010f;
        p_bot[idx] = oP_out[0][idx] + oN_out[0][idx] * 0.0010f;
        p_mid[idx] = oP_out[kORings / 2][idx] + oN_out[kORings / 2][idx] * 0.0022f;
    }
    append_piping_loop(m, p_top, oN_out[kORings - 1], 0.0018f, kGold, {kChSatin, 0.90f}, 6);
    append_piping_loop(m, p_bot, oN_out[0],           0.0018f, kGold, {kChSatin, 0.90f}, 6);
    append_piping_loop(m, p_mid, oN_out[kORings / 2], 0.0036f, kCrimson, {kChSatin, 0.85f}, 8);

    // Front gold floral obidome clasp on the obijime cord (theta = 0)
    {
        const Vec3 fc = p_mid[0] + oN_out[kORings / 2][0] * 0.004f;
        const std::size_t s0 = m.vertices.size();
        m.add_ellipsoid(fc, {0.015f, 0.015f, 0.007f}, 6, 10, kGold);
        m.add_ellipsoid(fc + Vec3{0.0f, 0.0f, 0.005f}, {0.007f, 0.007f, 0.005f}, 5, 8, kCrimson);
        m.add_ellipsoid(fc + Vec3{0.0f, 0.0f, 0.008f}, {0.0035f, 0.0035f, 0.003f}, 4, 6, kGoldHi);
        bunny_sdf::tag_accessory_range(m, s0, 0.88f);
    }

    // Back center anchor (theta = pi -> index kOSegs / 2) for prominent 3D back ribbon bow!
    const std::size_t back_idx = static_cast<std::size_t>(kOSegs / 2);
    anc.back_bow_pos = oP_out[kORings / 2][back_idx];
    anc.back_bow_nrm = normalize_safe(oN_out[kORings / 2][back_idx], {0.0f, 0.0f, -1.0f});

    // --- 3b. Layered Front & Back Hanging Short-Kimono Skirt Panels (with Open Side Slits!) ---
    const float hem_len = clamp_val(kp.kimono_hem_length, 0.160f, 0.420f);
    const float y_sk_top = anc.y_bot + 0.014f;
    const float y_sk_bot = std::fmax(0.42f, anc.y_bot - hem_len);
    const float slit_rad = clamp_val(kp.side_slit_width, 0.18f, 0.58f);
    const float half_span = clamp_val((kPi * 0.5f) - 0.5f * slit_rad, 0.55f, 1.44f);
    const float sk_thick = clamp_val(thick * 0.92f, 0.0016f, 0.0072f);

    auto build_skirt_panel = [&](bool is_back) {
        static constexpr int kNU = 32;
        static constexpr int kNV = 18;
        const float th_center = is_back ? kPi : 0.0f;

        // Pre-sample & enforce monotonic outward hang over hips/glutes/thighs with zero skin poke-through!
        std::array<std::array<float, kNU + 1>, kNV + 1> r_grid{};
        for (int iv = 0; iv <= kNV; ++iv) {
            const float v = static_cast<float>(iv) / static_cast<float>(kNV); // 0 = top, 1 = bottom hem
            const float y = lerp_f(y_sk_top, y_sk_bot, v);
            for (int iu = 0; iu <= kNU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kNU);
                const float th = th_center + lerp_f(-half_span, half_span, u);
                const float r_sk = sample_torso_r(th, y, gp);
                // Graceful A-line flare + subtle vertical silk drape undulations
                const float drape = 0.0045f * std::sin((u * 4.0f - 2.0f) * kPi) * bunny_sdf::smoothstep_f(0.08f, 0.85f, v);
                const float r_obi_base = sample_torso_r(th, anc.y_bot, gp) + obi_off - 0.002f;
                const float flare = (is_back ? 0.088f : 0.072f) * std::pow(v, 1.08f);
                float r = std::fmax(r_obi_base + flare, r_sk + 0.012f + 0.014f * v) + drape;
                r = enforce_sdf_clear_r(th, y, r, 0.011f + 0.010f * v, gp);
                if (iv > 0) {
                    // Fabric hangs smoothly downward/outward under gravity
                    r = std::fmax(r, r_grid[static_cast<std::size_t>(iv - 1)][static_cast<std::size_t>(iu)] + 0.0015f);
                }
                r_grid[static_cast<std::size_t>(iv)][static_cast<std::size_t>(iu)] = r;
            }
        }

        auto panel_pos = [&](float u, float v) noexcept -> Vec3 {
            // Note: v = 0 at BOTTOM, v = 1 at TOP so cross(du, dv) = (+tang) x (+Y) = OUTWARD!
            const float v_down = 1.0f - v;
            const float y = lerp_f(y_sk_top, y_sk_bot, v_down);
            const float th = th_center + lerp_f(-half_span, half_span, u);
            const float fiv = clamp_val(v_down, 0.0f, 1.0f) * static_cast<float>(kNV);
            const float fiu = clamp_val(u, 0.0f, 1.0f) * static_cast<float>(kNU);
            const int iv0 = std::min(static_cast<int>(std::floor(fiv)), kNV - 1);
            const int iu0 = std::min(static_cast<int>(std::floor(fiu)), kNU - 1);
            const float fv = fiv - static_cast<float>(iv0);
            const float fu = fiu - static_cast<float>(iu0);
            const float r0 = lerp_f(r_grid[iv0][iu0], r_grid[iv0][iu0 + 1], fu);
            const float r1 = lerp_f(r_grid[iv0 + 1][iu0], r_grid[iv0 + 1][iu0 + 1], fu);
            const float r = lerp_f(r0, r1, fv);
            // Slight rounded corners at the bottom slit edges for authentic kimono silhouette
            const float edge_dist = std::fmin(u, 1.0f - u);
            const float corner_lift = 0.016f * std::pow(1.0f - clamp_val(edge_dist / 0.16f, 0.0f, 1.0f), 2.0f) * v_down;
            return {bunny_sdf::spine_x(y) + std::sin(th) * r, y + corner_lift, bunny_sdf::spine_z(y) + std::cos(th) * r};
        };

        auto panel_col = [](float u, float v) noexcept -> Vec4 {
            // Crisp white silk outer edge & bottom hem + thin gold brocade accent stripe!
            if (v < 0.08f || u < 0.055f || u > 0.945f) return kWhiteSilk;
            if (v < 0.135f || (u < 0.085f || u > 0.915f)) return kGold;
            return kCrimson;
        };

        append_thick_cloth_patch(
            m, kNU, kNV, sk_thick, panel_pos, panel_col,
            {kChSatin, 0.78f}, {kChSatin, 0.30f},
            true, true, true, false);

        if (is_back) {
            for (std::size_t k = 0; k < anc.back_panel_y.size(); ++k) {
                const float v_down = static_cast<float>(k) / static_cast<float>(anc.back_panel_y.size() - 1u);
                const float y = lerp_f(y_sk_top, y_sk_bot, v_down);
                anc.back_panel_y[k] = y;
                float min_z = bunny_sdf::spine_z(y) - 0.08f;
                for (int iu = kNU / 4; iu <= (3 * kNU) / 4; ++iu) {
                    const float u = static_cast<float>(iu) / static_cast<float>(kNU);
                    min_z = std::fmin(min_z, panel_pos(u, 1.0f - v_down).z);
                }
                anc.back_panel_z[k] = min_z;
            }
        }
    };

    build_skirt_panel(false);
    build_skirt_panel(true);
    return anc;
}

// =============================================================================
// 4. Prominent Sculpted 3D Back Obi Ribbon Bow + Long Flowing Tails
// =============================================================================
inline void append_back_obi_bow(
    MeshData& m, const ObiAnchors& anc, const KurenaiCustomParams& kp)
{
    const float s = clamp_val(kp.back_bow_scale, 0.50f, 1.65f);
    const Vec3 W = normalize_safe(anc.back_bow_nrm, {0.0f, 0.0f, -1.0f}); // Points toward -Z (outward back!)
    const Vec3 U = normalize_safe(cross({0.0f, 1.0f, 0.0f}, W), {-1.0f, 0.0f, 0.0f});
    const Vec3 V = normalize_safe(cross(W, U), {0.0f, 1.0f, 0.0f});
    const Vec3 C = anc.back_bow_pos + W * 0.004f;

    const float bow_thick = clamp_val(kp.cloth_thickness * 0.90f, 0.0020f, 0.0065f);
    const Vec2 uv_out{kChSatin, 0.82f};
    const Vec2 uv_in{kChSatin, 0.34f};

    // 1. Two Prominent Dramatic Crimson & White Sculpted Bow Loops!
    for (float side : {-1.0f, 1.0f}) {
        auto loop_pos = [&](float u, float v) noexcept -> Vec3 {
            const float sp = (side > 0.0f) ? u : (1.0f - u);
            const float ang = sp * kPi;
            const float sa = std::fmax(0.0f, std::sin(ang));
            const float ca = std::cos(ang);

            const float reach = (0.125f * std::pow(sa, 0.72f) + 0.015f * sa) * s;
            const float depth = (0.032f + 0.028f * ca * std::pow(sa, 0.40f) - 0.006f * (1.0f - sa)) * s;
            const float lift  = (0.016f * std::pow(sa, 0.80f) + 0.008f * ca * sa) * s;

            const float vv = v * 2.0f - 1.0f;
            const float half_h = lerp_f(0.018f, 0.048f, std::pow(sa, 0.60f)) * s;
            const float pinch = (-0.005f * std::exp(-(vv * vv) / 0.18f) * (1.0f - 0.55f * sa)
                                + 0.004f * (1.0f - vv * vv) * sa) * s;
            return C + U * (side * reach) + V * (lift + vv * half_h) + W * (depth + pinch * (ca >= 0.0f ? 1.0f : -0.4f));
        };
        auto loop_col = [](float, float v) noexcept -> Vec4 {
            if (v < 0.10f || v > 0.90f) return kWhiteSilk;
            if (v < 0.15f || v > 0.85f) return kGold;
            return kCrimson;
        };
        append_thick_cloth_patch(m, 26, 10, bow_thick, loop_pos, loop_col, uv_out, uv_in, false, false, true, true);
    }

    // 2. Sculpted Wrapped Center Knot + Gold Brocade Emblem
    {
        auto knot_pos = [&](float u, float v) noexcept -> Vec3 {
            const float uu = u * 2.0f - 1.0f;
            const float th = (v - 0.5f) * (kPi * 1.15f);
            const float ct = std::cos(th), st = std::sin(th);
            const float cinch = 1.0f - 0.12f * (ct * ct);
            const float hw = 0.022f * cinch * s;
            const float rv = 0.028f * (1.0f + 0.08f * (1.0f - uu * uu)) * s;
            const float rw = 0.030f * (1.0f + 0.14f * (1.0f - uu * uu)) * s;
            return C + U * (uu * hw) + V * (st * rv) + W * ((0.020f * s) + ct * rw);
        };
        auto knot_col = [](float u, float) noexcept -> Vec4 {
            if (u < 0.14f || u > 0.86f) return kGold;
            return kWhiteSilk;
        };
        append_thick_cloth_patch(m, 10, 14, bow_thick, knot_pos, knot_col, {kChSatin, 0.86f}, uv_in, true, true, false, false);
    }

    // 3. Two Long Sweeping Swallowtail Back Ribbon Tails (strictly clear behind back kimono skirt!)
    for (float side : {-1.0f, 1.0f}) {
        const float tail_len = ((side < 0.0f) ? 0.34f : 0.31f) * s;
        const float y_start = C.y - 0.015f * s;
        const float y_end = std::fmax(0.28f, y_start - tail_len);

        auto tail_pos = [&](float u, float v) noexcept -> Vec3 {
            // u in [0,1] top -> bottom (du = -Y), v in [0,1] along +U (-X): cross(-Y, -X) = -Z (OUTWARD BACK!)
            const float vv = v * 2.0f - 1.0f;
            const float notch = 0.026f * s * (1.0f - std::fabs(vv)) * bunny_sdf::smoothstep_f(0.78f, 1.0f, u);
            const float y = lerp_f(y_start, y_end, u) + notch;
            const float x_ctr = C.x + side * (0.024f + 0.095f * std::pow(u, 1.15f)) * s;
            const float hw = lerp_f(0.018f, 0.034f, std::pow(u, 0.78f)) * s;
            const float z_back = anc.eval_back_z(y);
            const float z_knot = C.z - 0.032f * s;
            const float z_base = std::fmin(lerp_f(z_knot, z_back - 0.022f, bunny_sdf::smoothstep_f(0.0f, 0.32f, u)),
                                           z_back - 0.016f);
            const float z_wave = -0.010f * std::sin(u * kPi * 1.6f) * u + 0.004f * (vv * vv);
            return {x_ctr - vv * hw, y, z_base + z_wave};
        };
        auto tail_col = [](float u, float v) noexcept -> Vec4 {
            if (u > 0.80f && u < 0.86f) return kGold;
            if (v < 0.12f || v > 0.88f) return kWhiteSilk;
            return kCrimson;
        };
        append_thick_cloth_patch(m, 20, 8, bow_thick * 0.85f, tail_pos, tail_col, uv_out, uv_in, false, true, true, true);
    }
}

// =============================================================================
// 5. Dedicated Rigged Kunoichi Arms, Wrist Guards (`Kote`), Sculpted Slender
//    Hands & Fingers (`hand_scale`, `finger_length_scale`) + Folding Fan (`Sensu`)!
// =============================================================================
inline void append_kunoichi_arms_hands_and_fan(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;

    struct AKey { Vec3 c; float r; };
    // Graceful kunoichi martial stance:
    // Left arm poised gently down & slightly forward near hip; Right arm gracefully raised holding folding fan!
    const std::array<AKey, 6> kBaseL = {{
        {{-0.154f, 1.306f, -0.008f}, 0.034f},
        {{-0.172f, 1.262f, -0.010f}, 0.031f},
        {{-0.194f, 1.202f, -0.012f}, 0.0280f},
        {{-0.214f, 1.114f, -0.006f}, 0.0250f},
        {{-0.198f, 1.032f,  0.018f}, 0.0230f},
        {{-0.174f, 0.958f,  0.044f}, 0.0190f}
    }};
    const std::array<AKey, 6> kBaseR = {{
        {{ 0.158f, 1.308f, -0.004f}, 0.034f},
        {{ 0.176f, 1.266f,  0.006f}, 0.031f},
        {{ 0.200f, 1.210f,  0.024f}, 0.0280f},
        {{ 0.222f, 1.148f,  0.070f}, 0.0250f},
        {{ 0.214f, 1.206f,  0.146f}, 0.0230f},
        {{ 0.196f, 1.262f,  0.206f}, 0.0190f}
    }};

    auto rig_arm = [&](const std::array<AKey, 6>& src) noexcept -> std::array<AKey, 6> {
        std::array<AKey, 6> dst = src;
        if (gp.body.is_default()) return dst;
        const Vec3 sh0 = src[0].c;
        const Vec3 sh_rig{sh0.x * sw, rig.map_y(sh0.y), sh0.z};
        const Vec3 el0 = src[3].c;
        const Vec3 el_rig = sh_rig + (el0 - sh0) * ua;
        dst[0] = {sh_rig, src[0].r};
        dst[1] = {sh_rig + (src[1].c - sh0) * lerp_f(1.0f, ua, 0.55f), src[1].r};
        dst[2] = {sh_rig + (src[2].c - sh0) * ua, src[2].r};
        dst[3] = {el_rig, src[3].r};
        dst[4] = {el_rig + (src[4].c - el0) * la, src[4].r};
        dst[5] = {el_rig + (src[5].c - el0) * la, src[5].r};
        return dst;
    };

    const auto arm_l = rig_arm(kBaseL);
    const auto arm_r = rig_arm(kBaseR);

    // 1. Sleek 20-segment smooth parametric arms (zero voxel stepping!)
    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = 26;
    for (int side = 0; side < 2; ++side) {
        const auto& keys = (side == 0) ? arm_l : arm_r;
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        for (int r = 0; r <= kRings; ++r) {
            const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            centers[r] = bunny_sdf::catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            rads[r]    = bunny_sdf::catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
        }
        Vec3 prev_t = normalize_safe(centers[1] - centers[0], {0.0f, -1.0f, 0.0f});
        Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
        if (length_sq(fu) < 0.01f) fu = {1.0f, 0.0f, 0.0f};
        Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});
        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
            fu = normalize_safe(fu - tang * dot(fu, tang), fu);
            fv = normalize_safe(cross(tang, fu), fv);
            prev_t = tang;
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                const Vec3 nrm = normalize_safe(fu * std::cos(ang) + fv * std::sin(ang), fu);
                m.vertices.push_back({centers[r] + nrm * rads[r], nrm, kSkin, {1.0f, 1.0f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int r = 0; r < kRings; ++r) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    }

    // 2. Crimson Silk Armbands (concealing deltoid-to-arm seam) & White/Crimson Kunoichi Forearm Guards (`Kote`)
    {
        const std::size_t sb = m.vertices.size();
        m.add_tapered_limb(lerp_v3(arm_l[0].c, arm_l[2].c, 0.36f), lerp_v3(arm_l[0].c, arm_l[2].c, 0.56f), 0.037f, 0.0355f, 18, kCrimson, true);
        m.add_tapered_limb(lerp_v3(arm_r[0].c, arm_r[2].c, 0.36f), lerp_v3(arm_r[0].c, arm_r[2].c, 0.56f), 0.037f, 0.0355f, 18, kCrimson, true);
        for (std::size_t i = sb; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.78f};

        for (int side = 0; side < 2; ++side) {
            const auto& keys = (side == 0) ? arm_l : arm_r;
            const Vec3 g0 = lerp_v3(keys[3].c, keys[5].c, 0.36f);
            const Vec3 g1 = lerp_v3(keys[3].c, keys[5].c, 0.96f);
            const std::size_t sk = m.vertices.size();
            m.add_tapered_limb(g0, g1, 0.0285f, 0.0245f, 16, kCrimson, true);
            m.add_tapered_limb(g0, lerp_v3(g0, g1, 0.16f), 0.0305f, 0.0298f, 16, kWhiteSilk, true);
            m.add_tapered_limb(lerp_v3(g0, g1, 0.84f), g1, 0.0262f, 0.0268f, 16, kWhiteSilk, true);
            for (std::size_t i = sk; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.76f};
        }
    }

    // 3. Sculpted Slender Kunoichi Hands & 2-Segment Fingers (`hand_scale`, `finger_length_scale`)
    const Vec3 l_wr = arm_l[5].c;
    const Vec3 r_wr = arm_r[5].c;
    const Vec3 rp_mid = r_wr + Vec3{-0.012f, 0.018f, 0.028f} * hs;
    {
        const std::size_t sh = m.vertices.size();
        // Left relaxed martial hand
        const Vec3 lp_mid = l_wr + Vec3{0.012f, -0.038f, 0.018f} * hs;
        m.add_tapered_limb(l_wr, lp_mid, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(lp_mid, {0.014f * hs, 0.032f * hs, 0.024f * hs}, 6, 8, kSkin, 0.25f, -0.26f, 0.28f);
        const float lf_dz[4]  = {0.016f, 0.006f, -0.005f, -0.016f};
        const float lf_len[4] = {0.052f, 0.058f,  0.053f,  0.042f};
        const float lf_rad[4] = {0.0060f, 0.0062f, 0.0058f, 0.0050f};
        for (int fi = 0; fi < 4; ++fi) {
            const Vec3 k0 = lp_mid + Vec3{0.006f, -0.026f, lf_dz[fi]} * hs;
            const Vec3 k1 = k0 + Vec3{0.012f, -lf_len[fi] * 0.56f, 0.005f} * (hs * fl);
            const Vec3 k2 = k0 + Vec3{0.021f, -lf_len[fi],         0.001f} * (hs * fl);
            m.add_tapered_limb(k0, k1, lf_rad[fi] * hs,         lf_rad[fi] * 0.80f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, lf_rad[fi] * 0.80f * hs, lf_rad[fi] * 0.50f * hs, 6, kSkin, true);
        }
        {
            const Vec3 t0 = lp_mid + Vec3{0.002f, 0.006f, 0.014f} * hs;
            const Vec3 t1 = t0 + Vec3{0.010f, -0.022f, 0.018f} * (hs * fl);
            const Vec3 t2 = t0 + Vec3{0.018f, -0.036f, 0.024f} * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0070f * hs, 0.0054f * hs, 6, kSkin, true);
            m.add_tapered_limb(t1, t2, 0.0054f * hs, 0.0040f * hs, 6, kSkin, true);
        }

        // Right fan-holding hand
        m.add_tapered_limb(r_wr, rp_mid, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(rp_mid, {0.022f * hs, 0.024f * hs, 0.018f * hs}, 6, 8, kSkin, -0.15f, -0.25f, 0.15f);
        for (int fi = 0; fi < 4; ++fi) {
            const float fy = (0.015f - 0.010f * static_cast<float>(fi)) * hs;
            const float flen = (0.048f - 0.003f * std::fabs(static_cast<float>(fi) - 1.3f)) * hs * fl;
            const Vec3 k0 = rp_mid + Vec3{-0.010f * hs, fy, 0.012f * hs};
            const Vec3 k1 = k0 + Vec3{-flen * 0.48f, 0.004f * hs, flen * 0.34f};
            const Vec3 k2 = k0 + Vec3{-flen * 0.68f, 0.002f * hs, -flen * 0.06f};
            m.add_tapered_limb(k0, k1, 0.0058f * hs, 0.0048f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, 0.0048f * hs, 0.0034f * hs, 6, kSkin, true);
        }
        {
            const Vec3 t0 = rp_mid + Vec3{0.010f, 0.014f, 0.012f} * hs;
            const Vec3 t1 = t0 + Vec3{-0.016f, 0.016f, 0.014f} * (hs * fl);
            const Vec3 t2 = t0 + Vec3{-0.028f, 0.020f, 0.008f} * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0068f * hs, 0.0052f * hs, 6, kSkin, true);
            m.add_tapered_limb(t1, t2, 0.0052f * hs, 0.0038f * hs, 6, kSkin, true);
        }
        bunny_sdf::tag_accessory_range(m, sh, 0.16f);
    }

    // 4. Optional Sculpted Japanese Folding Fan (`Sensu`) held in Right Hand (`fan_scale`, 0 hides!)
    const float fs = clamp_val(kp.fan_scale, 0.0f, 1.50f);
    if (fs > 0.04f) {
        const Vec3 pivot = rp_mid + Vec3{-0.016f, 0.008f, 0.016f} * hs;
        // Fan plane oriented gracefully facing 3/4 forward-left so front & 3/4 studio views showcase it!
        const Vec3 fan_up = normalize_safe({0.18f, 0.96f, 0.22f}, {0.0f, 1.0f, 0.0f});
        const Vec3 fan_rt = normalize_safe(cross(fan_up, {-0.26f, -0.18f, 0.95f}), {1.0f, 0.0f, 0.0f});
        const Vec3 fan_n  = normalize_safe(cross(fan_rt, fan_up), {0.0f, 0.0f, 1.0f});

        const float r_inner = 0.070f * fs;
        const float r_outer = 0.215f * fs;
        const float arc_half = 1.05f; // 120-deg open fan sweep!

        // Gold bamboo ribs (11 ribs) + pivot pin + crimson tassel
        const std::size_t sf_acc = m.vertices.size();
        m.add_ellipsoid(pivot, {0.007f * fs, 0.007f * fs, 0.007f * fs}, 5, 8, kGoldHi);
        for (int ri = 0; ri <= 10; ++ri) {
            const float a = lerp_f(-arc_half, arc_half, static_cast<float>(ri) / 10.0f);
            const Vec3 dir = fan_up * std::cos(a) + fan_rt * std::sin(a);
            const float rib_len = (ri == 0 || ri == 10) ? r_outer : (r_outer * 0.96f);
            const float rib_r = (ri == 0 || ri == 10) ? (0.0036f * fs) : (0.0020f * fs);
            m.add_tapered_limb(pivot, pivot + dir * rib_len, rib_r, rib_r * 0.72f, 5, kGold, true);
        }
        // Hanging crimson silk tassel from fan pivot
        const Vec3 t_top = pivot + Vec3{0.0f, -0.014f * fs, 0.0f};
        m.add_tapered_limb(pivot, t_top, 0.0022f * fs, 0.0022f * fs, 5, kGold, true);
        m.add_tapered_limb(t_top, t_top + Vec3{0.004f * fs, -0.062f * fs, 0.004f * fs},
                           0.0045f * fs, 0.0095f * fs, 8, kCrimson, true);
        bunny_sdf::tag_accessory_range(m, sf_acc, 0.84f);

        // Pleated Double-Sided Silk Fan Leaf (White silk with Crimson outer arc & Gold sunburst trim!)
        auto fan_pos = [&](float u, float v) noexcept -> Vec3 {
            const float a = lerp_f(-arc_half, arc_half, u);
            const float r = lerp_f(r_inner, r_outer, v);
            const float pleat = 0.0048f * fs * std::sin(u * 10.0f * kPi) * (0.4f + 0.6f * v);
            const Vec3 dir = fan_up * std::cos(a) + fan_rt * std::sin(a);
            return pivot + dir * r + fan_n * pleat;
        };
        auto fan_col = [](float u, float v) noexcept -> Vec4 {
            // Crimson outer band + gold inner stripe + crimson rising-sun medallion at center!
            if (v > 0.76f) return kCrimson;
            if (v > 0.71f) return kGold;
            const float dx = (u - 0.50f) * 2.1f;
            const float dy = (v - 0.36f) * 2.4f;
            if (dx * dx + dy * dy < 0.22f) return kCrimson;
            return kWhiteSilk;
        };
        append_thick_cloth_patch(
            m, 24, 8, 0.0020f * fs, fan_pos, fan_col,
            {kChSatin, 0.80f}, {kChSatin, 0.45f},
            true, true, true, true);
    }
}

// =============================================================================
// 6. Grounded Kunoichi Sandals (`Waraji` / Heeled Ninja Boots) + White Tabi +
//    Crimson Criss-Cross Shin Lacing (Planted Squarely at y = 0.0 m!)
// =============================================================================
inline void append_kunoichi_footwear(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float shoe_yaws[2] = {-0.05f, 0.16f};

    for (int fi = 0; fi < 2; ++fi) {
        const bool is_right = (fi == 1);
        Vec3 ac{}, kc{};
        float arx = 0.0f, arz = 0.0f, krx = 0.0f, krz = 0.0f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        bunny_sdf::sample_leg_spline(is_right, 0.72f, kc, krx, krz, gp);
        const Vec3 base{ac.x, 0.0f, ac.z};
        const float yaw = shoe_yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };

        // Grounded black lacquer sandal sole + sleek low kunoichi heel (y = 0.0!)
        const std::size_t s_sole = m.vertices.size();
        m.add_box(tf({0.0f, 0.011f, 0.044f}), {0.036f, 0.011f, 0.090f}, kTabiBlack);
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.026f}), tf({0.0f, 0.068f, -0.014f}), 0.010f, 0.016f, 8, kTabiBlack, true);
        m.add_ellipsoid(tf({0.0f, 0.036f, 0.064f}), {0.032f, 0.024f, 0.064f}, 6, 10, kWhiteSilk, 0.12f, yaw, 0.0f); // White tabi toe!
        m.add_ellipsoid(tf({0.0f, 0.072f, -0.010f}), {0.029f, 0.028f, 0.030f}, 6, 8, kWhiteSilk, 0.0f, yaw, 0.0f);
        bunny_sdf::tag_accessory_range(m, s_sole, 0.55f);

        // White tabi ankle-to-midcalf shin wrap + crimson shin guard armor plate & criss-cross lacing!
        const Vec3 ankle_rig{ac.x, rig.map_y(ac.y), ac.z};
        const Vec3 midcalf_rig{kc.x, rig.map_y(kc.y), kc.z};
        const std::size_t s_wrap = m.vertices.size();
        m.add_tapered_limb(ankle_rig, lerp_v3(ankle_rig, midcalf_rig, 0.92f),
                           std::fmax(arx, arz) + 0.0045f, std::fmax(krx, krz) + 0.0045f, 20, kTabiBlack, false);
        // Crimson & gold sandal straps & criss-cross shin cord bands
        m.add_tapered_limb(tf({-0.028f, 0.022f, 0.068f}), tf({0.000f, 0.046f, 0.095f}), 0.0055f, 0.0055f, 6, kCrimson, true);
        m.add_tapered_limb(tf({ 0.028f, 0.022f, 0.068f}), tf({0.000f, 0.046f, 0.095f}), 0.0055f, 0.0055f, 6, kCrimson, true);
        for (int b = 0; b < 4; ++b) {
            const float t0 = 0.08f + 0.24f * static_cast<float>(b);
            const float t1 = t0 + 0.055f;
            const float rb = lerp_f(std::fmax(arx, arz), std::fmax(krx, krz), t0) + 0.0068f;
            m.add_tapered_limb(lerp_v3(ankle_rig, midcalf_rig, t0),
                               lerp_v3(ankle_rig, midcalf_rig, t1),
                               rb, rb + 0.0008f, 18, (b == 3) ? kGold : kCrimson, true);
        }
        for (std::size_t i = s_wrap; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.62f};
    }
}

// =============================================================================
// 7. Anime Head + Dark Chestnut High Flowing Kunoichi Ponytail (`ponytail_length`)
//    + White/Crimson Hair Tie + Sculpted Floral Kanzashi Hairpin!
// =============================================================================
inline void append_kunoichi_head_and_hair(
    MeshData& m, const KurenaiCustomParams& kp)
{
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::BunnyHeadRecipe hr{};
    hr.face_style = BunnyFaceStyle::ProceduralAnime;
    hr.skin_color = kSkin;
    hr.hair_root  = kHairRoot;
    hr.hair_tip   = kHairTip;
    bunny_head::append_sculpted_anime_head(m, head_c, hr);

    // Sleek dark chestnut hair crown cap
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.008f}, {0.109f, 0.107f, 0.111f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.535f, hz - 0.038f}, {0.103f, 0.089f, 0.089f}, 8, 12, kHairTip);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {2.0f, clamp_val((1.68f - m.vertices[i].pos.y) / 0.24f, 0.0f, 1.0f)};
        }
    }

    // Staggered side-swept anime bangs (cleanly framing amber eyes with zero occlusion!)
    {
        struct Bang { float x0,y0,z0, x1,y1,z1, x2,y2,z2, x3,y3,z3, wr,wm,wt,th; };
        const Bang bangs[9] = {
            {-0.006f, 1.662f, 0.036f,  0.004f, 1.644f, 0.098f,  0.012f, 1.594f, 0.115f,  0.018f, 1.536f, 0.112f, 0.012f, 0.010f, 0.0014f, 0.0046f},
            {-0.024f, 1.660f, 0.034f, -0.026f, 1.640f, 0.095f, -0.018f, 1.592f, 0.112f, -0.008f, 1.544f, 0.110f, 0.016f, 0.014f, 0.0018f, 0.0052f},
            { 0.022f, 1.660f, 0.034f,  0.034f, 1.642f, 0.095f,  0.042f, 1.596f, 0.111f,  0.044f, 1.552f, 0.108f, 0.016f, 0.014f, 0.0018f, 0.0052f},
            {-0.044f, 1.655f, 0.028f, -0.060f, 1.632f, 0.086f, -0.064f, 1.586f, 0.102f, -0.056f, 1.548f, 0.098f, 0.020f, 0.018f, 0.0024f, 0.0058f},
            { 0.044f, 1.655f, 0.028f,  0.064f, 1.632f, 0.086f,  0.070f, 1.586f, 0.102f,  0.066f, 1.544f, 0.098f, 0.020f, 0.018f, 0.0024f, 0.0058f},
            {-0.066f, 1.642f, 0.018f, -0.090f, 1.612f, 0.072f, -0.096f, 1.556f, 0.088f, -0.086f, 1.498f, 0.085f, 0.022f, 0.019f, 0.0026f, 0.0060f},
            { 0.066f, 1.642f, 0.018f,  0.090f, 1.612f, 0.072f,  0.096f, 1.556f, 0.088f,  0.086f, 1.498f, 0.085f, 0.022f, 0.019f, 0.0026f, 0.0060f},
            {-0.084f, 1.618f, 0.014f, -0.114f, 1.536f, 0.048f, -0.106f, 1.436f, 0.066f, -0.084f, 1.335f, 0.062f, 0.022f, 0.020f, 0.0028f, 0.0064f},
            { 0.084f, 1.618f, 0.014f,  0.114f, 1.536f, 0.048f,  0.106f, 1.436f, 0.066f,  0.084f, 1.335f, 0.062f, 0.022f, 0.020f, 0.0028f, 0.0064f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.x2 * 1.4f, 0.22f, 1.0f}, {0.0f, 0.0f, 1.0f});
            bunny_head::add_hair_ribbon(m,
                {hx + b.x0, b.y0, hz + b.z0}, {hx + b.x1, b.y1, hz + b.z1},
                {hx + b.x2, b.y2, hz + b.z2}, {hx + b.x3, b.y3, hz + b.z3},
                out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip);
        }
    }

    // White & Crimson Hair Tie + Sculpted Floral Kanzashi Hairpin + Gold Ornament at High Crown!
    const Vec3 tie_c{hx, 1.644f, hz - 0.102f};
    {
        const std::size_t st = m.vertices.size();
        m.add_ellipsoid(tie_c, {0.045f, 0.036f, 0.030f}, 7, 10, kWhiteSilk);
        m.add_ellipsoid(tie_c + Vec3{-0.036f, -0.004f, -0.018f}, {0.026f, 0.015f, 0.011f}, 6, 8, kCrimson, 0.0f, 0.0f, 0.36f);
        m.add_ellipsoid(tie_c + Vec3{ 0.036f, -0.004f, -0.018f}, {0.026f, 0.015f, 0.011f}, 6, 8, kCrimson, 0.0f, 0.0f, -0.36f);
        // Sculpted crimson-and-gold floral kanzashi blossom perched on the right-side crown!
        const Vec3 fl_c{hx + 0.068f, 1.658f, hz - 0.068f};
        m.add_ellipsoid(fl_c, {0.010f, 0.010f, 0.010f}, 5, 8, kGoldHi);
        for (int p = 0; p < 5; ++p) {
            const float ang = kTwoPi * (static_cast<float>(p) / 5.0f);
            const Vec3 off{std::cos(ang) * 0.016f, std::sin(ang) * 0.016f, -0.003f};
            m.add_ellipsoid(fl_c + off, {0.011f, 0.011f, 0.007f}, 5, 8, (p % 2 == 0) ? kCrimson : kWhiteSilk);
        }
        // Long gold hairpin stick piercing diagonally through the high knot
        m.add_tapered_limb(tie_c + Vec3{-0.095f, -0.032f, -0.012f}, tie_c + Vec3{0.105f, 0.044f, -0.012f}, 0.0038f, 0.0026f, 6, kGold, true);
        m.add_ellipsoid(tie_c + Vec3{0.108f, 0.046f, -0.012f}, {0.009f, 0.009f, 0.009f}, 5, 8, kCrimson);
        bunny_sdf::tag_accessory_range(m, st, 0.78f);
    }

    // Lush 12-Strand High Flowing Kunoichi Ponytail (scales cleanly via ponytail_length!)
    // Sweeps proudly back & slightly aside (-Z <= -0.25) so the prominent back obi bow stays 100% unobstructed!
    {
        const float pl = clamp_val(kp.ponytail_length, 0.55f, 1.45f);
        struct TStrand { Vec3 d1, d2, d3; float wr, wm, wt, th, ox, oz; };
        const TStrand strands[12] = {
            {{-0.018f, 0.022f, -0.105f}, {-0.072f, -0.220f, -0.175f}, {-0.068f, -0.580f, -0.165f}, 0.026f, 0.044f, 0.004f, 0.012f, -0.10f, -1.0f},
            {{ 0.020f, 0.020f, -0.105f}, { 0.062f, -0.225f, -0.175f}, { 0.056f, -0.575f, -0.162f}, 0.026f, 0.044f, 0.004f, 0.012f,  0.15f, -1.0f},
            {{-0.048f, 0.008f, -0.098f}, {-0.128f, -0.245f, -0.162f}, {-0.122f, -0.560f, -0.148f}, 0.024f, 0.038f, 0.004f, 0.010f, -0.45f, -0.88f},
            {{ 0.048f, 0.008f, -0.098f}, { 0.124f, -0.245f, -0.162f}, { 0.118f, -0.555f, -0.148f}, 0.024f, 0.038f, 0.004f, 0.010f,  0.45f, -0.88f},
            {{ 0.000f, 0.042f, -0.112f}, {-0.010f, -0.185f, -0.192f}, {-0.014f, -0.530f, -0.185f}, 0.022f, 0.036f, 0.003f, 0.010f,  0.00f, -1.0f},
            {{-0.030f, 0.038f, -0.110f}, {-0.095f, -0.195f, -0.188f}, {-0.102f, -0.510f, -0.176f}, 0.018f, 0.028f, 0.003f, 0.008f, -0.30f, -0.95f},
            {{ 0.030f, 0.038f, -0.110f}, { 0.092f, -0.195f, -0.188f}, { 0.096f, -0.505f, -0.176f}, 0.018f, 0.028f, 0.003f, 0.008f,  0.30f, -0.95f},
            {{-0.072f, -0.012f,-0.090f}, {-0.165f, -0.265f, -0.148f}, {-0.175f, -0.520f, -0.132f}, 0.016f, 0.024f, 0.002f, 0.007f, -0.70f, -0.70f},
            {{ 0.072f, -0.012f,-0.090f}, { 0.162f, -0.265f, -0.148f}, { 0.168f, -0.515f, -0.132f}, 0.016f, 0.024f, 0.002f, 0.007f,  0.70f, -0.70f},
            {{-0.016f, -0.024f,-0.092f}, {-0.052f, -0.280f, -0.156f}, {-0.048f, -0.595f, -0.155f}, 0.020f, 0.030f, 0.003f, 0.009f, -0.15f, -0.98f},
            {{ 0.016f, -0.024f,-0.092f}, { 0.048f, -0.280f, -0.156f}, { 0.044f, -0.590f, -0.155f}, 0.020f, 0.030f, 0.003f, 0.009f,  0.15f, -0.98f},
            {{ 0.000f, 0.056f, -0.118f}, { 0.012f, -0.145f, -0.205f}, { 0.024f, -0.455f, -0.195f}, 0.014f, 0.022f, 0.002f, 0.006f,  0.08f, -1.0f}
        };
        const Vec3 p0 = tie_c + Vec3{0.0f, 0.004f, -0.008f};
        for (const auto& s : strands) {
            const Vec3 p1 = p0 + Vec3{s.d1.x, s.d1.y, s.d1.z};
            const Vec3 p2 = p0 + Vec3{s.d2.x * lerp_f(0.85f, 1.10f, pl - 0.5f), s.d2.y * pl, s.d2.z};
            const Vec3 p3 = p0 + Vec3{s.d3.x * lerp_f(0.82f, 1.12f, pl - 0.5f), s.d3.y * pl, s.d3.z};
            const Vec3 out_h = normalize_safe({s.ox, 0.14f, s.oz}, {0.0f, 0.0f, -1.0f});
            bunny_head::add_hair_ribbon(m, p0, p1, p2, p3, out_h, s.wr, s.wm, s.wt, s.th, 14, kHairRoot, kHairTip);
        }
    }
}

} // namespace detail

// =============================================================================
// Top-Level Builder Registered in CharacterRegistry (`kurenai_kunoichi`)
// =============================================================================
[[nodiscard]] inline MeshData build_kurenai_kunoichi(const CharacterBuildContext& ctx) {
    using namespace detail;
    const bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    KurenaiCustomParams kp{};
    kp.kimono_hem_length = ctx.custom_param("kimono_hem_length", 0.275f);
    kp.cloth_thickness   = ctx.custom_param("cloth_thickness",   0.0040f);
    kp.collar_depth      = ctx.custom_param("collar_depth",      0.105f);
    kp.side_slit_width   = ctx.custom_param("side_slit_width",   0.36f);
    kp.obi_height        = ctx.custom_param("obi_height",        0.112f);
    kp.back_bow_scale    = ctx.custom_param("back_bow_scale",    1.05f);
    kp.ponytail_length   = ctx.custom_param("ponytail_length",   1.00f);
    kp.fan_scale         = ctx.custom_param("fan_scale",         1.00f);

    // 1. Shared SDF base body (strip legacy bunny tray arms -> Kurenai builds her own rigged fan-holding arms!)
    const MeshData base_body = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base_body;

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

    // Pure porcelain skin everywhere (disable bunny fishnet stockings cleanly!)
    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            v.color = kSkin;
            if (v.pos.y < 0.985f) {
                v.uv = {1.0f, 0.95f};
            }
        }
    }

    // 2. Real 3D Layered Kimono Outfit (built in canonical Y against canonical SDF!)
    append_kunoichi_undershorts(m, base_body, gp);
    append_kimono_bodice_and_collar(m, gp, kp);
    const ObiAnchors obi_anc = append_obi_and_skirt_panels(m, gp, kp);
    append_back_obi_bow(m, obi_anc, kp);

    // Apply piecewise-monotonic vertical rig to body + canonical 3D kimono outfit!
    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
    }

    // 3. Dedicated Rigged Kunoichi Arms, Wrist Guards, Slender Hands/Fingers & Folding Fan
    append_kunoichi_arms_hands_and_fan(m, gp, kp);

    // 4. Grounded Kunoichi Footwear + Shin Wraps (y = 0.0 m!)
    append_kunoichi_footwear(m, gp);

    // 5. Sculpted Anime Head + High Flowing Ponytail + Kanzashi (isotropically rigged to neck seat!)
    const std::size_t head_start = m.vertices.size();
    append_kunoichi_head_and_hair(m, kp);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x(1.44f), 1.545f, bunny_sdf::spine_z(1.44f) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }

    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::kurenai
