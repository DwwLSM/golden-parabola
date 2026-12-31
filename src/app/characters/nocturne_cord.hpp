#pragma once
// =============================================================================
// src/app/characters/nocturne_cord.hpp — "Vespera — Black-Cord Succubus"
//   Primary Showcase & Stress-Test Character for Selective SkinCompressionPass,
//   CHANNEL D Living Porcelain Skin SSS, and CHANNEL M Gold/Silver Hardware!
// =============================================================================
// 1. Visual & Structural Spec:
//    - Mostly bare moonlit-porcelain skin (`kMoonSkin`, NextGenAnime face)
//      framed by sleek matte-black woven/leather crossing cords & harness
//      straps, with tasteful minimal solid matte-black bandeau & shorts
//      coverage cleanly seated beneath the cord layout.
//    - 7 independent opt-in `SkinCompressionPass` bands:
//        `neck_cord`, `upper_chest_cord`, `rib_harness_cord`, `waist_cord`,
//        `hip_cord`, `thigh_garter_cords`, and `arm_cords`.
//      Every black cord seats directly into its active compressed groove so
//      toggling OFF -> 1.0x -> 1.8x/2.0x visibly carves clean inward grooves,
//      plush flanking skin bulges, and warm-rose AO crease tint along the cords!
//    - Crisp gold & silver metal O-rings and clasps (`CHANNEL M`) at every
//      cord intersection (neck, upper chest, rib diamond, waist, hip, thighs,
//      and wrapped upper/forearm cords).
//    - Curved obsidian horns with gold cuff rings, articulated foldable bat
//      wings mounted to bare upper back (translucent membranes emitted LAST in
//      `CHANNEL F2`), slender S-curved heart-tipped tail, and flowing dark hair
//      with Angel Ring highlights and hair-over-eyebrow translucent bangs.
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

namespace gp::app::nocturne_cord {

struct NocturneCordCustomParams {
    float cord_thickness{1.00f};     // Black harness cord radius multiplier [0.40 .. 2.60]
    float bandeau_top_y{1.210f};     // Strapless bandeau top edge Y [1.060 .. 1.340]
    float bandeau_bot_y{1.150f};     // Strapless bandeau bottom edge Y [0.980 .. 1.260]
    float shorts_top_y{0.862f};      // High-cut shorts waistline Y [0.810 .. 0.920]
    float shorts_front_cut{0.006f};  // Front leg-opening offset vs inguinal crease [-0.035 .. 0.045]
    float shorts_front_arch{0.026f}; // Front diagonal inward-arch scoop curvature [-0.030 .. 0.040]
    float shorts_back_cut{0.023f};   // Back leg-opening height/coverage offset [-0.045 .. 0.050]
    float horn_scale{1.00f};         // Curved obsidian horn scale [0.00 .. 4.00]
    float wing_scale{1.00f};         // Foldable bat-wing scale [0.00 .. 4.00]
    float wing_spread{1.00f};        // Wing fold/unfurl spread [0.00 .. 2.20]
    float tail_length{1.00f};        // S-curved heart-tipped tail scale [0.00 .. 3.50]
    float hair_length{1.00f};        // Flowing dark hair length [0.30 .. 2.60]
};

namespace detail {

inline constexpr Vec4 kMoonSkin{0.968f, 0.908f, 0.922f, 1.0f};
inline constexpr Vec4 kMatteBlack{0.064f, 0.056f, 0.076f, 1.0f};
inline constexpr Vec4 kCordBlack{0.048f, 0.042f, 0.060f, 1.0f};
inline constexpr Vec4 kCordDeep{0.032f, 0.028f, 0.044f, 1.0f};
inline constexpr Vec4 kGold{0.935f, 0.760f, 0.315f, 1.0f};
inline constexpr Vec4 kSilver{0.875f, 0.895f, 0.955f, 1.0f};
inline constexpr Vec4 kWineNail{0.620f, 0.070f, 0.165f, 1.0f};
inline constexpr Vec4 kHornRoot{0.092f, 0.062f, 0.108f, 1.0f};
inline constexpr Vec4 kHornTip{0.340f, 0.075f, 0.165f, 1.0f};
inline constexpr Vec4 kWingBone{0.075f, 0.054f, 0.092f, 1.0f};
inline constexpr Vec4 kHairRoot{0.088f, 0.064f, 0.128f, 1.0f};
inline constexpr Vec4 kHairTip{0.215f, 0.082f, 0.255f, 1.0f};

inline constexpr float kChCloth = 3.90f;
inline constexpr float kChTulle = 4.75f;
inline constexpr float kChMetal = 6.00f;

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

[[nodiscard]] inline float sample_torso_r(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x_for(y, gp), y, bunny_sdf::spine_z_for(y, gp)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.28f * std::fmax(1.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale));
    float r_lo = 0.012f, r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.012f; r -= 0.0025f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.0025f);
            hit = true;
            break;
        }
    }
    if (!hit) return 0.050f;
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
    float r = std::fmax(0.012f, sample_torso_r(theta, y, gp) + offset);
    if (offset >= 0.0f) {
        for (int it = 0; it < 4; ++it) {
            const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * r, y, sz + ct * r}, gp);
            if (d >= offset - 0.0003f) break;
            r += (offset + 0.0004f - d) * 1.10f;
        }
    }
    return {sx + st * r, y, sz + ct * r};
}

inline void append_tube(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<float>& rads,
    int radial_segs, Vec4 col_start, Vec4 col_end, Vec2 uv, bool cap_start = true, bool cap_end = true)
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
        const Vec4 col{
            lerp_f(col_start.x, col_end.x, t),
            lerp_f(col_start.y, col_end.y, t),
            lerp_f(col_start.z, col_end.z, t),
            lerp_f(col_start.w, col_end.w, t)
        };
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
        m.vertices.push_back({pts[idx] + tang * (rads[idx] * 0.42f), tang, cc, uv});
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

// Crisp metallic O-ring torus (`CHANNEL M`) oriented tangentially to outward normal `n_out`
inline void append_metal_oring(
    MeshData& m, Vec3 center, Vec3 n_out, float major_r, float minor_r,
    Vec4 col = kGold, int seg_u = 16, int seg_v = 8)
{
    const Vec3 n = normalize_safe(n_out, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize_safe(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = normalize_safe(cross(n, u), {0.0f, 1.0f, 0.0f});
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= seg_u; ++i) {
        const float au = kTwoPi * (static_cast<float>(i) / static_cast<float>(seg_u));
        const Vec3 radial = u * std::cos(au) + v * std::sin(au);
        const Vec3 ring_c = center + radial * major_r;
        for (int j = 0; j <= seg_v; ++j) {
            const float av = kTwoPi * (static_cast<float>(j) / static_cast<float>(seg_v));
            const Vec3 tn = normalize_safe(radial * std::cos(av) + n * std::sin(av), radial);
            m.vertices.push_back({ring_c + tn * minor_r, tn, col, {kChMetal, 0.92f}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(seg_v + 1);
    for (int i = 0; i < seg_u; ++i) {
        for (int j = 0; j < seg_v; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

// Crisp metallic hardware clasp / bead (`CHANNEL M`)
inline void append_metal_clasp(MeshData& m, Vec3 pos, Vec3 radii, Vec4 col = kSilver) {
    const std::size_t s0 = m.vertices.size();
    m.add_ellipsoid(pos, radii, 5, 8, col);
    for (std::size_t i = s0; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {kChMetal, 0.90f};
    }
}

// =============================================================================
// 1. Minimal Solid Matte-Black Bandeau & Micro-Shorts (Clean SDF-Clipped Shell)
// =============================================================================
template <typename KeepSdfFn>
inline void append_minimal_matte_shell(
    MeshData& m, const MeshData& base_ref, const MeshData& compressed_ref,
    float y_lo, float y_hi, float offset, float thick,
    KeepSdfFn&& keep_sdf)
{
    auto make_v = [&](Vec3 pos, Vec3 nrm, bool inner) noexcept -> rhi::Vertex3D {
        const Vec3 n = normalize_safe(nrm, {0.0f, 0.0f, 1.0f});
        const Vec4 col = inner ? darken(kMatteBlack, 0.72f) : kMatteBlack;
        const Vec2 uv{kChCloth, inner ? 0.14f : 0.24f};
        if (inner) return {pos + n * std::fmax(0.0008f, offset - thick), n * -1.0f, col, uv};
        return {pos + n * offset, n, col, uv};
    };
    // Clip factor `t` evaluated strictly on canonical `base_ref` (100% identical topology across
    // all compression strengths!), while output pos/normal interpolate `compressed_ref` so the
    // bandeau & shorts ride smoothly over compressed skin bulges with ZERO poke-through!
    auto interp_edge = [&](const rhi::Vertex3D& va_ref, float da, const rhi::Vertex3D& vb_ref, float db,
                           const rhi::Vertex3D& va_out, const rhi::Vertex3D& vb_out, bool inner) noexcept -> rhi::Vertex3D {
        float t0 = 0.0f, t1 = 1.0f, f0 = da;
        for (int it = 0; it < 6; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const float fm = keep_sdf(lerp_v3(va_ref.pos, vb_ref.pos, tm));
            if ((fm <= 0.0f) == (f0 <= 0.0f)) { t0 = tm; f0 = fm; }
            else { t1 = tm; }
        }
        const float t = (std::fabs(db - da) > 1e-7f) ? (0.5f * (t0 + t1)) : 0.5f;
        const Vec3 pos = lerp_v3(va_out.pos, vb_out.pos, t);
        const Vec3 nrm = normalize_safe(lerp_v3(va_out.normal, vb_out.normal, t), va_out.normal);
        return make_v(pos, nrm, inner);
    };
    auto push_double_tri = [&](const rhi::Vertex3D& ao, const rhi::Vertex3D& bo, const rhi::Vertex3D& co,
                               const rhi::Vertex3D& ai, const rhi::Vertex3D& bi, const rhi::Vertex3D& ci) {
        const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(ao); m.vertices.push_back(bo); m.vertices.push_back(co);
        m.indices.push_back(ob + 0u); m.indices.push_back(ob + 1u); m.indices.push_back(ob + 2u);
        const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(ai); m.vertices.push_back(bi); m.vertices.push_back(ci);
        m.indices.push_back(ib + 0u); m.indices.push_back(ib + 2u); m.indices.push_back(ib + 1u);
    };
    auto push_rim = [&](const rhi::Vertex3D& ea_o, const rhi::Vertex3D& eb_o,
                        const rhi::Vertex3D& ea_i, const rhi::Vertex3D& eb_i) {
        const Vec3 rn = normalize_safe(cross(eb_o.pos - ea_o.pos, ea_i.pos - ea_o.pos), ea_o.normal);
        const uint32_t b = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({ea_o.pos, rn, kCordBlack, {kChCloth, 0.30f}});
        m.vertices.push_back({eb_o.pos, rn, kCordBlack, {kChCloth, 0.30f}});
        m.vertices.push_back({eb_i.pos, rn, kCordBlack, {kChCloth, 0.30f}});
        m.vertices.push_back({ea_i.pos, rn, kCordBlack, {kChCloth, 0.30f}});
        m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
        m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
    };

    const std::size_t ic = compressed_ref.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const uint32_t idx0 = compressed_ref.indices[k + 0u];
        const uint32_t idx1 = compressed_ref.indices[k + 1u];
        const uint32_t idx2 = compressed_ref.indices[k + 2u];
        if (idx0 >= base_ref.vertices.size() || idx1 >= base_ref.vertices.size() || idx2 >= base_ref.vertices.size()) continue;
        const auto& v0r = base_ref.vertices[idx0];
        const auto& v1r = base_ref.vertices[idx1];
        const auto& v2r = base_ref.vertices[idx2];
        const auto& v0  = compressed_ref.vertices[idx0];
        const auto& v1  = compressed_ref.vertices[idx1];
        const auto& v2  = compressed_ref.vertices[idx2];
        if (v0r.uv.x < 0.5f || v0r.uv.x > 1.5f || v0r.uv.y > 0.45f) continue;
        if (v1r.uv.x < 0.5f || v1r.uv.x > 1.5f || v1r.uv.y > 0.45f) continue;
        if (v2r.uv.x < 0.5f || v2r.uv.x > 1.5f || v2r.uv.y > 0.45f) continue;
        const float ymax = std::fmax(v0r.pos.y, std::fmax(v1r.pos.y, v2r.pos.y));
        const float ymin = std::fmin(v0r.pos.y, std::fmin(v1r.pos.y, v2r.pos.y));
        if (ymax < y_lo || ymin > y_hi) continue;

        const float d[3] = {keep_sdf(v0r.pos), keep_sdf(v1r.pos), keep_sdf(v2r.pos)};
        const bool in[3] = {d[0] <= 0.0f, d[1] <= 0.0f, d[2] <= 0.0f};
        const int cnt = (in[0] ? 1 : 0) + (in[1] ? 1 : 0) + (in[2] ? 1 : 0);
        if (cnt == 0) continue;

        const rhi::Vertex3D* vsr[3] = {&v0r, &v1r, &v2r};
        const rhi::Vertex3D* vso[3] = {&v0,  &v1,  &v2};
        if (cnt == 3) {
            push_double_tri(
                make_v(v0.pos, v0.normal, false), make_v(v1.pos, v1.normal, false), make_v(v2.pos, v2.normal, false),
                make_v(v0.pos, v0.normal, true),  make_v(v1.pos, v1.normal, true),  make_v(v2.pos, v2.normal, true));
        } else if (cnt == 1) {
            int i0 = in[0] ? 0 : (in[1] ? 1 : 2);
            int i1 = (i0 + 1) % 3, i2 = (i0 + 2) % 3;
            auto a_o = make_v(vso[i0]->pos, vso[i0]->normal, false);
            auto b_o = interp_edge(*vsr[i0], d[i0], *vsr[i1], d[i1], *vso[i0], *vso[i1], false);
            auto c_o = interp_edge(*vsr[i0], d[i0], *vsr[i2], d[i2], *vso[i0], *vso[i2], false);
            auto a_i = make_v(vso[i0]->pos, vso[i0]->normal, true);
            auto b_i = interp_edge(*vsr[i0], d[i0], *vsr[i1], d[i1], *vso[i0], *vso[i1], true);
            auto c_i = interp_edge(*vsr[i0], d[i0], *vsr[i2], d[i2], *vso[i0], *vso[i2], true);
            push_double_tri(a_o, b_o, c_o, a_i, b_i, c_i);
            push_rim(b_o, c_o, b_i, c_i);
        } else {
            int o0 = !in[0] ? 0 : (!in[1] ? 1 : 2);
            int i1 = (o0 + 1) % 3, i2 = (o0 + 2) % 3;
            auto a_o = make_v(vso[i1]->pos, vso[i1]->normal, false);
            auto b_o = make_v(vso[i2]->pos, vso[i2]->normal, false);
            auto c_o = interp_edge(*vsr[i2], d[i2], *vsr[o0], d[o0], *vso[i2], *vso[o0], false);
            auto e_o = interp_edge(*vsr[i1], d[i1], *vsr[o0], d[o0], *vso[i1], *vso[o0], false);
            auto a_i = make_v(vso[i1]->pos, vso[i1]->normal, true);
            auto b_i = make_v(vso[i2]->pos, vso[i2]->normal, true);
            auto c_i = interp_edge(*vsr[i2], d[i2], *vsr[o0], d[o0], *vso[i2], *vso[o0], true);
            auto e_i = interp_edge(*vsr[i1], d[i1], *vsr[o0], d[o0], *vso[i1], *vso[o0], true);
            push_double_tri(a_o, b_o, c_o, a_i, b_i, c_i);
            push_double_tri(a_o, c_o, e_o, a_i, c_i, e_i);
            push_rim(c_o, e_o, c_i, e_i);
        }
    }
}

struct BandeauCurveParams {
    float b_bot{1.148f};
    float b_top{1.232f};
    float back_top{1.198f};
    float back_bot{1.164f};
    float sw_dip{0.012f};

    [[nodiscard]] static BandeauCurveParams from(float bot_y, float top_y) noexcept {
        BandeauCurveParams p{};
        p.b_bot = clamp_val(bot_y, 0.980f, 1.260f);
        p.b_top = clamp_val(top_y, std::fmax(1.060f, p.b_bot + 0.024f), 1.340f);
        const float span = p.b_top - p.b_bot;
        p.back_top = p.b_top - std::fmin(0.034f, span * 0.4048f);
        p.back_bot = p.b_bot + std::fmin(0.016f, span * 0.1905f);
        p.sw_dip   = std::fmin(0.012f, span * 0.18f);
        return p;
    }

    [[nodiscard]] float y_top_at(float theta) const noexcept {
        const float abs_th = std::fabs(theta);
        const float back_w = bunny_sdf::smoothstep_f(1.20f, 2.15f, abs_th);
        const float sweetheart = -sw_dip * std::exp(-std::pow(abs_th / 0.24f, 2.0f));
        return lerp_f(b_top + sweetheart, back_top, back_w);
    }

    [[nodiscard]] float y_bot_at(float theta) const noexcept {
        const float abs_th = std::fabs(theta);
        const float back_w = bunny_sdf::smoothstep_f(1.20f, 2.15f, abs_th);
        return lerp_f(b_bot, back_bot, back_w);
    }

    static float eval_top_cb(float theta, const void* user) noexcept {
        return static_cast<const BandeauCurveParams*>(user)->y_top_at(theta);
    }
    static float eval_bot_cb(float theta, const void* user) noexcept {
        return static_cast<const BandeauCurveParams*>(user)->y_bot_at(theta);
    }
};

// Single-Source High-Cut Shorts Leg-Cut Anchored Directly to `bunny_sdf::eval_inguinal_crease_y`!
// Pulls front & side leg openings cleanly inside the anatomical inguinal fold while exposing live
// waistline, front cut, diagonal inward-arch scoop, and back coverage sliders (1:1 synced with compression).
struct ShortsCurveParams {
    const bunny_sdf::CharacterGeomParams* gp{nullptr};
    float top_y{0.862f};
    float front_cut{0.006f};
    float front_arch{0.000f};
    float back_cut{0.000f};

    [[nodiscard]] static ShortsCurveParams from(
        const bunny_sdf::CharacterGeomParams* gp,
        const NocturneCordCustomParams& cp) noexcept
    {
        ShortsCurveParams p{};
        p.gp         = gp;
        p.top_y      = clamp_val(cp.shorts_top_y,       0.810f, 0.920f);
        p.front_cut  = clamp_val(cp.shorts_front_cut,  -0.035f, 0.045f);
        p.front_arch = clamp_val(cp.shorts_front_arch, -0.030f, 0.040f);
        p.back_cut   = clamp_val(cp.shorts_back_cut,   -0.045f, 0.050f);
        return p;
    }

    [[nodiscard]] float y_top_at(float theta) const noexcept {
        const float abs_th = std::fabs(theta);
        const float side_w = std::sin(clamp_val(abs_th, 0.0f, kPi));
        return top_y + 0.004f * side_w;
    }

    [[nodiscard]] float y_bot_at(float theta) const noexcept {
        const float y_ing = gp ? bunny_sdf::eval_inguinal_crease_y(theta, *gp)
                               : bunny_sdf::eval_inguinal_crease_y(theta);
        const float abs_th = std::fabs(theta);
        const float back_w = bunny_sdf::smoothstep_f(1.35f, 2.05f, abs_th);
        const float front_arc = 1.0f - back_w;
        const float arch_w = bunny_sdf::smoothstep_f(0.0f, 0.65f, abs_th)
                           * (1.0f - bunny_sdf::smoothstep_f(0.65f, 1.55f, abs_th));
        const float y_cut = y_ing + front_cut * front_arc + front_arch * arch_w + back_cut * back_w;
        return std::fmin(y_cut, y_top_at(theta) - 0.014f);
    }

    static float eval_bot_cb(float theta, const void* user) noexcept {
        return static_cast<const ShortsCurveParams*>(user)->y_bot_at(theta);
    }
};

[[nodiscard]] inline float find_leg_t_for_y(
    bool is_right, float target_y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    float lo = 0.0f, hi = 1.0f;
    for (int it = 0; it < 14; ++it) {
        const float mid = 0.5f * (lo + hi);
        Vec3 c{}; float rx = 0.0f, rz = 0.0f;
        bunny_sdf::sample_leg_spline(is_right, mid, c, rx, rz, gp);
        if (c.y > target_y) lo = mid;
        else hi = mid;
    }
    return 0.5f * (lo + hi);
}

inline constexpr float kMinimalShellOuterOff = 0.0046f;
inline constexpr float kMinimalShellThick    = 0.0028f;
inline constexpr float kMinimalShellInnerClr = kMinimalShellOuterOff - kMinimalShellThick; // +0.0018 m

inline void append_minimal_base_coverage(
    MeshData& m, const MeshData& base_ref, const MeshData& compressed_ref,
    const bunny_sdf::CharacterGeomParams& gp,
    const BandeauCurveParams& bcp, const ShortsCurveParams& scp,
    float bandeau_ov = 0.0f, float shorts_ov = 0.0f)
{
    // 1a. Tasteful Minimal Solid Matte-Black Strapless Bandeau (exact single-source curve!)
    auto bandeau_sdf = [&](Vec3 p) noexcept -> float {
        const float sx = bunny_sdf::spine_x_for(p.y, gp);
        const float sz = bunny_sdf::spine_z_for(p.y, gp);
        const float th = std::atan2(p.x - sx, (p.z - sz) + 1e-6f);
        const float y_top = bcp.y_top_at(th);
        const float y_bot = bcp.y_bot_at(th);
        return std::fmax(p.y - y_top, y_bot - p.y);
    };
    const float b_inner = std::fmax(0.0005f, kMinimalShellInnerClr - std::fmax(0.0f, bandeau_ov));
    append_minimal_matte_shell(m, base_ref, compressed_ref, bcp.b_bot - 0.02f, bcp.b_top + 0.02f,
                               b_inner + kMinimalShellThick, kMinimalShellThick, bandeau_sdf);

    // 1b. Tasteful Minimal Solid Matte-Black High-Cut Shorts (seated cleanly inside the inguinal crease,
    //     closed underneath by a crisp 1 cm total-width connecting strip with zero bulky overhang!)
    const float y_bot_front = scp.y_bot_at(0.0f);
    const float y_bot_back  = scp.y_bot_at(kPi);
    auto shorts_sdf = [&](Vec3 p) noexcept -> float {
        const float sx = bunny_sdf::spine_x_for(p.y, gp);
        const float sz = bunny_sdf::spine_z_for(p.y, gp);
        const float lx = p.x - sx;
        const float lz = p.z - sz;
        const float th = std::atan2(lx, lz + 1e-6f);
        const float y_top = scp.y_top_at(th);
        const float y_bot = scp.y_bot_at(th);
        return std::fmax(p.y - y_top, y_bot - p.y);
    };
    const float s_inner = std::fmax(0.0005f, kMinimalShellInnerClr - std::fmax(0.0f, shorts_ov));
    const float s_outer = s_inner + kMinimalShellThick;
    append_minimal_matte_shell(m, base_ref, compressed_ref, 0.66f, scp.top_y + 0.025f,
                               s_outer, kMinimalShellThick, shorts_sdf);

    // Slim 1 cm total-width (half-width = 0.005 m) double-sided SDF-hugging connecting strip bridging
    // front & back bottom edges smoothly underneath (tight 2.5 mm end flare, zero bulky blob or voxel gap!)
    {
        static constexpr int kSU = 14;
        static constexpr int kSV = 4;
        static constexpr float kStripHalfW = 0.0050f; // 1.0 cm total width
        const float yf = y_bot_front + 0.008f;
        const float yb = y_bot_back  + 0.008f;
        const float rf = sample_torso_r(0.0f, yf, gp) + s_outer;
        const float rb = sample_torso_r(kPi,  yb, gp) + s_outer;
        const Vec3 pf{bunny_sdf::spine_x_for(yf, gp), yf, bunny_sdf::spine_z_for(yf, gp) + rf};
        const Vec3 pb{bunny_sdf::spine_x_for(yb, gp), yb, bunny_sdf::spine_z_for(yb, gp) - rb};
        const Vec3 pm{bunny_sdf::spine_x_for(0.736f, gp), 0.716f, bunny_sdf::spine_z_for(0.736f, gp)};

        std::vector<Vec3> p_out(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        std::vector<Vec3> p_in (static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        std::vector<Vec3> n_out(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        auto gidx = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iu) * static_cast<std::size_t>(kSV + 1) + static_cast<std::size_t>(iv);
        };

        for (int iu = 0; iu <= kSU; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(kSU);
            const float omu = 1.0f - u;
            const Vec3 pc = pf * (omu * omu) + pm * (2.0f * omu * u) + pb * (u * u);
            // Tight crisp 2.5 mm blend strictly at the front/back hem attachment ends; pure 1 cm across underside
            const float end_blend = 0.0025f * (std::exp(-std::pow(u / 0.14f, 2.0f))
                                             + std::exp(-std::pow(omu / 0.14f, 2.0f)));
            const float hw = kStripHalfW + end_blend;
            // Tuck 0.4 mm inward right at the front/back overlap tips to prevent coplanar Z-fighting
            const float tip_inset = 0.0004f * (1.0f - bunny_sdf::smoothstep_f(0.0f, 0.14f, u)
                                                    * bunny_sdf::smoothstep_f(0.0f, 0.14f, omu));
            const float off_o = s_outer - tip_inset;
            const float off_i = std::fmax(0.0003f, s_inner - tip_inset);

            for (int iv = 0; iv <= kSV; ++iv) {
                const float v = -1.0f + 2.0f * (static_cast<float>(iv) / static_cast<float>(kSV));
                Vec3 p = pc + Vec3{v * hw, 0.0f, 0.0f};
                Vec3 n{0.0f, -1.0f, 0.0f};
                for (int it = 0; it < 6; ++it) {
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                    n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), n);
                    p = p - n * clamp_val(d - off_o, -0.015f, 0.015f);
                    if (std::fabs(d - off_o) < 0.0002f) break;
                }
                n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), {0.0f, -1.0f, 0.0f});
                p_out[gidx(iu, iv)] = p;
                p_in [gidx(iu, iv)] = p - n * (off_o - off_i);
                n_out[gidx(iu, iv)] = n;
            }
        }

        const uint32_t obase = static_cast<uint32_t>(m.vertices.size());
        for (std::size_t i = 0; i < p_out.size(); ++i) {
            m.vertices.push_back({p_out[i], n_out[i], kMatteBlack, {kChCloth, 0.34f}});
        }
        const uint32_t ibase = static_cast<uint32_t>(m.vertices.size());
        for (std::size_t i = 0; i < p_in.size(); ++i) {
            m.vertices.push_back({p_in[i], n_out[i] * -1.0f, kCordDeep, {kChCloth, 0.16f}});
        }
        const uint32_t stride = static_cast<uint32_t>(kSV + 1);
        for (int iu = 0; iu < kSU; ++iu) {
            for (int iv = 0; iv < kSV; ++iv) {
                const uint32_t ao = obase + static_cast<uint32_t>(iu) * stride + static_cast<uint32_t>(iv);
                const uint32_t bo = ao + 1u, co = ao + stride, do_ = co + 1u;
                m.indices.push_back(ao); m.indices.push_back(co); m.indices.push_back(do_);
                m.indices.push_back(ao); m.indices.push_back(do_); m.indices.push_back(bo);

                const uint32_t ai = ibase + static_cast<uint32_t>(iu) * stride + static_cast<uint32_t>(iv);
                const uint32_t bi = ai + 1u, ci = ai + stride, di = ci + 1u;
                m.indices.push_back(ai); m.indices.push_back(di); m.indices.push_back(ci);
                m.indices.push_back(ai); m.indices.push_back(bi); m.indices.push_back(di);
            }
        }
        // Crisp 2.8 mm physical side-rim walls along both edges of the 1 cm strip
        auto emit_strip_edge = [&](int iv_edge, float sgn_x) {
            for (int iu = 0; iu < kSU; ++iu) {
                const Vec3& o0 = p_out[gidx(iu,     iv_edge)];
                const Vec3& o1 = p_out[gidx(iu + 1, iv_edge)];
                const Vec3& i0 = p_in [gidx(iu,     iv_edge)];
                const Vec3& i1 = p_in [gidx(iu + 1, iv_edge)];
                const Vec3 rn = normalize_safe(
                    (sgn_x > 0.0f) ? cross(o1 - o0, i0 - o0) : cross(i0 - o0, o1 - o0),
                    {sgn_x, 0.0f, 0.0f});
                const uint32_t eb = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({o0, rn, kCordBlack, {kChCloth, 0.30f}});
                m.vertices.push_back({o1, rn, kCordBlack, {kChCloth, 0.30f}});
                m.vertices.push_back({i1, rn, kCordBlack, {kChCloth, 0.30f}});
                m.vertices.push_back({i0, rn, kCordBlack, {kChCloth, 0.30f}});
                if (sgn_x > 0.0f) {
                    m.indices.push_back(eb + 0u); m.indices.push_back(eb + 1u); m.indices.push_back(eb + 2u);
                    m.indices.push_back(eb + 0u); m.indices.push_back(eb + 2u); m.indices.push_back(eb + 3u);
                } else {
                    m.indices.push_back(eb + 0u); m.indices.push_back(eb + 2u); m.indices.push_back(eb + 1u);
                    m.indices.push_back(eb + 0u); m.indices.push_back(eb + 3u); m.indices.push_back(eb + 2u);
                }
            }
        };
        emit_strip_edge(0,   -1.0f);
        emit_strip_edge(kSV,  1.0f);
    }
}

[[nodiscard]] inline Vec3 sample_torso_pt_and_normal(
    float theta, float y, float offset, const bunny_sdf::CharacterGeomParams& gp,
    Vec3& out_normal) noexcept
{
    const float sx = bunny_sdf::spine_x_for(y, gp);
    const float sz = bunny_sdf::spine_z_for(y, gp);
    const float st = std::sin(theta), ct = std::cos(theta);
    const float r0 = std::fmax(0.012f, sample_torso_r(theta, y, gp));
    const Vec3 p_surf{sx + st * r0, y, sz + ct * r0};
    out_normal = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p_surf, gp), {st, 0.0f, ct});
    return p_surf + out_normal * offset;
}

[[nodiscard]] inline float cord_surface_offset(float cord_r, float groove_d) noexcept {
    // When cinched (groove_d > 0), cord tube's inner wall sits at exact -groove_d inside uncompressed
    // skin so overlap = r_skin - r_cloth_inner == groove_d 1:1 with the rendered cord mesh!
    return (groove_d > 1e-6f) ? (cord_r - groove_d) : (cord_r * 0.90f);
}

// Shared 3D SDF-projected over-the-collarbone halter cord: connects front chest O-ring (0, 1.288)
// smoothly over the collarbone & trapezius crest directly into the back neck clasp (pi, 1.386)
// with zero mid-air floating ends, zero arm clipping, and 1:1 collider/mesh parity!
inline void build_upper_halter_cord_points(
    float sgn, float groove_d, float cord_r, const bunny_sdf::CharacterGeomParams& gp,
    int segs, std::vector<Vec3>& out_pts, std::vector<Vec3>& out_nrms)
{
    out_pts.clear();
    out_nrms.clear();
    out_pts.reserve(static_cast<std::size_t>(segs + 1));
    out_nrms.reserve(static_cast<std::size_t>(segs + 1));

    const float off = cord_surface_offset(cord_r, groove_d);
    const float sw = gp.body.shoulder_width_scale;
    const float sx_u = bunny_sdf::spine_x_for(1.36f, gp);
    const float sz_u = bunny_sdf::spine_z_for(1.36f, gp);

    Vec3 n0{}, n3{};
    const Vec3 p0 = sample_torso_pt_and_normal(0.0f,      1.288f, off, gp, n0);
    const Vec3 p3 = sample_torso_pt_and_normal(sgn * kPi, 1.386f, off, gp, n3);
    const Vec3 p1{sx_u + sgn * (0.064f * sw), 1.345f, sz_u + 0.062f};
    const Vec3 p2{sx_u + sgn * (0.072f * sw), 1.384f, sz_u + 0.004f};

    for (int s = 0; s <= segs; ++s) {
        const float t = static_cast<float>(s) / static_cast<float>(segs);
        const float omt = 1.0f - t;
        Vec3 p = p0 * (omt * omt * omt)
               + p1 * (3.0f * omt * omt * t)
               + p2 * (3.0f * omt * t * t)
               + p3 * (t * t * t);
        Vec3 n = normalize_safe(lerp_v3(n0, n3, t), {sgn * 0.5f, 0.5f, 0.0f});
        if (s == 0) {
            p = p0; n = n0;
        } else if (s == segs) {
            p = p3; n = n3;
        } else {
            for (int it = 0; it < 6; ++it) {
                const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), n);
                p = p - n * clamp_val(d - off, -0.025f, 0.025f);
                if (std::fabs(d - off) < 0.0002f) break;
            }
            n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), n);
        }
        out_pts.push_back(p);
        out_nrms.push_back(n);
    }
}

struct CordGrooveDepths {
    float neck{0.0f};
    float upper_chest{0.0f};
    float rib{0.0f};
    float waist{0.0f};
    float hip{0.0f};
    float thigh{0.0f};
    float arm{0.0f};
};

// Populate exact 3D cord polylines (with true cinched centerlines & outward normals!) & curved
// bandeau/shorts rims into OverlapColliders so skin compression derives 1:1 from actual rendered geometry!
inline void populate_vespera_body_colliders(
    skin_comp::OverlapColliders& col,
    const bunny_sdf::CharacterGeomParams& gp,
    const NocturneCordCustomParams& cp,
    const BandeauCurveParams& bcp,
    const ShortsCurveParams& scp,
    const CordGrooveDepths& gd)
{
    const float ct = clamp_val(cp.cord_thickness, 0.40f, 2.60f);
    const float r_main = 0.0042f * ct;
    const float r_sub  = 0.0034f * ct;

    auto add_torso_ring_col = [&](std::string_view key, float y_ring, float groove_d, float cord_r, int segs = 36) {
        std::vector<Vec3> pts, nrms;
        pts.reserve(static_cast<std::size_t>(segs + 1));
        nrms.reserve(static_cast<std::size_t>(segs + 1));
        const float off = cord_surface_offset(cord_r, groove_d);
        for (int s = 0; s <= segs; ++s) {
            const float th = -kPi + kTwoPi * (static_cast<float>(s) / static_cast<float>(segs));
            Vec3 n{};
            pts.push_back(sample_torso_pt_and_normal(th, y_ring, off, gp, n));
            nrms.push_back(n);
        }
        col.add_cord(key, std::move(pts), cord_r, false, std::move(nrms));
    };
    auto add_torso_curve_col = [&](std::string_view key, float th0, float y0, float th1, float y1,
                                   float groove_d, float cord_r, int segs = 18) {
        std::vector<Vec3> pts, nrms;
        pts.reserve(static_cast<std::size_t>(segs + 1));
        nrms.reserve(static_cast<std::size_t>(segs + 1));
        const float off = cord_surface_offset(cord_r, groove_d);
        for (int s = 0; s <= segs; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(segs);
            Vec3 n{};
            pts.push_back(sample_torso_pt_and_normal(lerp_f(th0, th1, t), lerp_f(y0, y1, t), off, gp, n));
            nrms.push_back(n);
        }
        col.add_cord(key, std::move(pts), cord_r, false, std::move(nrms));
    };

    // Exact curved sweetheart bandeau & inguinal shorts rims with ACTUAL inner shell clearance (+0.0018 m!)
    col.add_rim("bandeau_top",    &BandeauCurveParams::eval_top_cb, &bcp, kMinimalShellInnerClr);
    col.add_rim("bandeau_bot",    &BandeauCurveParams::eval_bot_cb, &bcp, kMinimalShellInnerClr);
    col.add_rim("shorts_leg_rim", &ShortsCurveParams::eval_bot_cb,  &scp, kMinimalShellInnerClr);

    // 1. Neck Choker Cord
    add_torso_ring_col("neck_cord", 1.386f, gd.neck, r_main * 0.96f, 28);

    // 2. Upper-Chest Crossing Cords (exact rendered rays + continuous over-collarbone halter!)
    add_torso_curve_col("upper_chest_cord", 0.0f, 1.376f, 0.0f, 1.296f, gd.upper_chest * 0.35f, r_sub, 8);
    for (float sgn : {-1.0f, 1.0f}) {
        std::vector<Vec3> hpts, hnrms;
        build_upper_halter_cord_points(sgn, gd.upper_chest, r_sub, gp, 24, hpts, hnrms);
        col.add_cord("upper_chest_cord", std::move(hpts), r_sub, false, std::move(hnrms));
        add_torso_curve_col("upper_chest_cord", 0.0f, 1.288f, sgn * 1.45f, 1.288f - 0.055f * 1.45f, gd.upper_chest, r_sub, 18);
        add_torso_curve_col("upper_chest_cord", sgn * 1.45f, 1.288f - 0.055f * 1.45f, sgn * kPi, 1.215f, gd.upper_chest * 0.75f, r_sub, 16);
    }

    // 3. Ribcage Diamond Crossing Cords
    for (float sgn : {-1.0f, 1.0f}) {
        add_torso_curve_col("rib_harness_cord", 0.0f, 1.110f, sgn * 1.55f, 1.110f + 0.068f * 1.55f, gd.rib, r_sub, 16);
        add_torso_curve_col("rib_harness_cord", 0.0f, 1.110f, sgn * 1.50f, 1.110f - 0.068f * 1.50f, gd.rib, r_sub, 16);
        add_torso_curve_col("rib_harness_cord", sgn * 1.55f, 1.110f + 0.068f * 1.55f, sgn * kPi, 1.110f, gd.rib, r_sub, 16);
        add_torso_curve_col("rib_harness_cord", sgn * 1.50f, 1.110f - 0.068f * 1.50f, sgn * kPi, 1.110f, gd.rib, r_sub, 16);
    }

    // 4. Waist Cinch Cord & Hip Strap Cord
    add_torso_ring_col("waist_cord", 1.008f, gd.waist, r_main * 1.05f, 36);
    add_torso_ring_col("hip_cord",   0.888f, gd.hip,   r_main * 1.02f, 36);

    // 5. Twin Thigh Garter Cords (exact bisected leg spline rings + outward normals!)
    static constexpr float kThighYs[2] = {0.655f, 0.585f};
    const float thigh_r = r_main * 1.04f;
    const float thigh_off = cord_surface_offset(thigh_r, gd.thigh);
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        for (int ri = 0; ri < 2; ++ri) {
            const float ty = kThighYs[ri];
            const float t_leg = find_leg_t_for_y(is_right, ty, gp);
            Vec3 lc{}; float lrx = 0.06f, lrz = 0.06f;
            bunny_sdf::sample_leg_spline(is_right, t_leg, lc, lrx, lrz, gp);
            std::vector<Vec3> rpts, rnrms;
            rpts.reserve(25u);
            rnrms.reserve(25u);
            for (int s = 0; s <= 24; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / 24.0f);
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 nrm = normalize_safe({ca / std::fmax(lrx, 0.01f), 0.0f, sa / std::fmax(lrz, 0.01f)}, {ca, 0.0f, sa});
                rpts.push_back({lc.x + ca * lrx + nrm.x * thigh_off, ty,
                                lc.z + sa * lrz + nrm.z * thigh_off});
                rnrms.push_back(nrm);
            }
            col.add_cord("thigh_garter_cords", std::move(rpts), thigh_r, false, std::move(rnrms));
        }
    }
}

// =============================================================================
// 2. Signature Matte-Black Crossing Cord Harness + Crisp Gold/Silver O-Rings
//    (Every cord renders at the EXACT same 3D centerline as its overlap collider!)
// =============================================================================
inline void append_black_cord_harness_and_hardware(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const NocturneCordCustomParams& cp, const CordGrooveDepths& gd)
{
    const float ct = clamp_val(cp.cord_thickness, 0.40f, 2.60f);
    const float r_main = 0.0042f * ct;
    const float r_sub  = 0.0034f * ct;
    const Vec2 uv_cord{kChCloth, 0.34f}; // Sleek matte-leather cord (zero harsh plastic glare)

    auto emit_torso_ring = [&](float y_ring, float groove_d, float cord_r, int segs = 44) {
        std::vector<Vec3> pts;
        pts.reserve(static_cast<std::size_t>(segs + 1));
        const float off = cord_surface_offset(cord_r, groove_d);
        for (int s = 0; s <= segs; ++s) {
            const float th = -kPi + kTwoPi * (static_cast<float>(s) / static_cast<float>(segs));
            Vec3 n{};
            pts.push_back(sample_torso_pt_and_normal(th, y_ring, off, gp, n));
        }
        append_tube(m, pts, std::vector<float>(pts.size(), cord_r), 8, kCordBlack, kCordBlack, uv_cord, false, false);
    };

    auto emit_torso_curve = [&](float th0, float y0, float th1, float y1,
                                float groove_d, float cord_r, int segs = 22) {
        std::vector<Vec3> pts;
        pts.reserve(static_cast<std::size_t>(segs + 1));
        const float off = cord_surface_offset(cord_r, groove_d);
        for (int s = 0; s <= segs; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(segs);
            const float th = lerp_f(th0, th1, t);
            const float y  = lerp_f(y0,  y1,  t);
            Vec3 n{};
            pts.push_back(sample_torso_pt_and_normal(th, y, off, gp, n));
        }
        append_tube(m, pts, std::vector<float>(pts.size(), cord_r), 7, kCordBlack, kCordBlack, uv_cord);
    };

    // --- 2a. Neck Choker Cord (`neck_cord` @ y = 1.386) + Front Gold O-Ring ---
    emit_torso_ring(1.386f, gd.neck, r_main * 0.96f, 36);
    {
        const Vec3 p_nk = sample_torso_pt(0.0f, 1.386f, r_main * 0.75f - gd.neck * 0.55f, gp);
        append_metal_oring(m, p_nk + Vec3{0.0f, 0.0f, 0.0028f}, {0.0f, 0.0f, 1.0f},
                           0.0115f * lerp_f(1.0f, ct, 0.35f), 0.0026f * lerp_f(1.0f, ct, 0.35f), kGold);
        // Back neck silver clasp
        const Vec3 p_nkb = sample_torso_pt(kPi, 1.386f, r_main * 0.75f - gd.neck * 0.55f, gp);
        append_metal_clasp(m, p_nkb, {0.0065f, 0.0050f, 0.0045f}, kSilver);
    }

    // --- 2b. Upper-Chest Diamond Crossing Cord Harness (`upper_chest_cord` @ y = 1.288, slope = 0.055) ---
    //     Vertical front sternum cord from neck O-ring to upper-chest O-ring, then 4 diagonal rays
    //     sweeping cleanly across bare upper chest & back shoulder slopes!
    emit_torso_curve(0.0f, 1.376f, 0.0f, 1.296f, gd.upper_chest * 0.35f, r_sub, 10);
    {
        const Vec3 p_uc = sample_torso_pt(0.0f, 1.288f, r_main * 0.78f - gd.upper_chest * 0.55f, gp);
        append_metal_oring(m, p_uc + Vec3{0.0f, 0.0f, 0.0030f}, {0.0f, 0.12f, 1.0f},
                           0.0135f * lerp_f(1.0f, ct, 0.35f), 0.0028f * lerp_f(1.0f, ct, 0.35f), kGold);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        // Upper branch: center chest O-ring -> over collarbone/trapezius crest -> back neck clasp (pi, 1.386)
        std::vector<Vec3> hpts, hnrms;
        build_upper_halter_cord_points(sgn, gd.upper_chest, r_sub, gp, 28, hpts, hnrms);
        append_tube(m, hpts, std::vector<float>(hpts.size(), r_sub), 7, kCordBlack, kCordBlack, uv_cord);
        // Lower branch: center chest O-ring -> diagonally down around bust perimeter -> side rib
        emit_torso_curve(0.0f, 1.288f, sgn * 1.45f, 1.288f - 0.055f * 1.45f, gd.upper_chest, r_sub, 22);
        // Back crossing cord continuing cleanly around bare upper back below wing roots!
        emit_torso_curve(sgn * 1.45f, 1.288f - 0.055f * 1.45f, sgn * kPi, 1.215f, gd.upper_chest * 0.75f, r_sub, 18);
    }
    {
        const Vec3 p_ub = sample_torso_pt(kPi, 1.215f, r_main * 0.72f - gd.upper_chest * 0.50f, gp);
        append_metal_oring(m, p_ub + Vec3{0.0f, 0.0f, -0.0028f}, {0.0f, 0.0f, -1.0f},
                           0.0125f * lerp_f(1.0f, ct, 0.35f), 0.0026f * lerp_f(1.0f, ct, 0.35f), kGold);
    }

    // --- 2c. Ribcage Diamond Crossing Cord Harness (`rib_harness_cord` @ y = 1.110, slope = 0.068) ---
    {
        const Vec3 p_rb = sample_torso_pt(0.0f, 1.110f, r_main * 0.78f - gd.rib * 0.60f, gp);
        append_metal_oring(m, p_rb + Vec3{0.0f, 0.0f, 0.0028f}, {0.0f, 0.0f, 1.0f},
                           0.0145f * lerp_f(1.0f, ct, 0.35f), 0.0028f * lerp_f(1.0f, ct, 0.35f), kGold);
        const Vec3 p_rbb = sample_torso_pt(kPi, 1.110f, r_main * 0.78f - gd.rib * 0.60f, gp);
        append_metal_oring(m, p_rbb + Vec3{0.0f, 0.0f, -0.0028f}, {0.0f, 0.0f, -1.0f},
                           0.0135f * lerp_f(1.0f, ct, 0.35f), 0.0026f * lerp_f(1.0f, ct, 0.35f), kSilver);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        // Front diamond upward & downward crossing cords right across bare ribs/midriff
        emit_torso_curve(0.0f, 1.110f, sgn * 1.55f, 1.110f + 0.068f * 1.55f, gd.rib, r_sub, 20);
        emit_torso_curve(0.0f, 1.110f, sgn * 1.50f, 1.110f - 0.068f * 1.50f, gd.rib, r_sub, 20);
        // Back diamond crossing cords across bare lower back!
        emit_torso_curve(sgn * 1.55f, 1.110f + 0.068f * 1.55f, sgn * kPi, 1.110f, gd.rib, r_sub, 20);
        emit_torso_curve(sgn * 1.50f, 1.110f - 0.068f * 1.50f, sgn * kPi, 1.110f, gd.rib, r_sub, 20);
        // Crisp side-rib silver clasp at the diamond vertex
        const Vec3 p_sr = sample_torso_pt(sgn * 1.52f, 1.110f, r_main * 0.65f - gd.rib * 0.55f, gp);
        append_metal_clasp(m, p_sr, {0.0048f, 0.0068f, 0.0068f}, kSilver);
    }

    // --- 2d. Waist Cinch Cord (`waist_cord` @ y = 1.008) + Front/Back Gold O-Rings & Side Clasps ---
    emit_torso_ring(1.008f, gd.waist, r_main * 1.05f, 44);
    emit_torso_curve(0.0f, 1.100f, 0.0f, 1.016f, gd.waist * 0.5f, r_sub, 10);
    {
        const Vec3 p_wf = sample_torso_pt(0.0f, 1.008f, r_main * 0.80f - gd.waist * 0.62f, gp);
        append_metal_oring(m, p_wf + Vec3{0.0f, 0.0f, 0.0028f}, {0.0f, 0.0f, 1.0f},
                           0.0145f * lerp_f(1.0f, ct, 0.35f), 0.0030f * lerp_f(1.0f, ct, 0.35f), kGold);
        const Vec3 p_wb = sample_torso_pt(kPi, 1.008f, r_main * 0.80f - gd.waist * 0.62f, gp);
        append_metal_oring(m, p_wb + Vec3{0.0f, 0.0f, -0.0028f}, {0.0f, 0.0f, -1.0f},
                           0.0135f * lerp_f(1.0f, ct, 0.35f), 0.0028f * lerp_f(1.0f, ct, 0.35f), kGold);
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 p_ws = sample_torso_pt(sgn * 1.56f, 1.008f, r_main * 0.70f - gd.waist * 0.62f, gp);
            append_metal_clasp(m, p_ws, {0.0050f, 0.0072f, 0.0072f}, kSilver);
            // Vertical front-flank connector from waist cord down to hip cord
            emit_torso_curve(sgn * 0.78f, 1.008f, sgn * 0.86f, 0.888f, gd.waist * 0.45f, r_sub, 12);
        }
    }

    // --- 2e. Hip Harness Cord (`hip_cord` @ y = 0.888) + Gold/Silver Hardware ---
    emit_torso_ring(0.888f, gd.hip, r_main * 1.02f, 48);
    {
        const Vec3 p_hf = sample_torso_pt(0.0f, 0.888f, r_main * 0.78f - gd.hip * 0.62f, gp);
        append_metal_oring(m, p_hf + Vec3{0.0f, 0.0f, 0.0028f}, {0.0f, 0.0f, 1.0f},
                           0.0135f * lerp_f(1.0f, ct, 0.35f), 0.0028f * lerp_f(1.0f, ct, 0.35f), kGold);
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 p_hs = sample_torso_pt(sgn * 1.52f, 0.888f, r_main * 0.72f - gd.hip * 0.62f, gp);
            append_metal_oring(m, p_hs + Vec3{sgn * 0.0028f, 0.0f, 0.0f}, {sgn, 0.0f, 0.0f},
                               0.0125f * lerp_f(1.0f, ct, 0.35f), 0.0026f * lerp_f(1.0f, ct, 0.35f), kSilver);
        }
    }

    // --- 2f. Twin Thigh Garter Cords (`thigh_garter_cords` @ y1 = 0.655, y2 = 0.585) + Gold O-Rings! ---
    static constexpr float kThighYs[2] = {0.655f, 0.585f};
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        const float sgn = is_right ? 1.0f : -1.0f;
        const float thigh_r = r_main * 1.04f;
        const float off_leg = cord_surface_offset(thigh_r, gd.thigh);

        Vec3 ring_outer_pts[2]{};
        for (int ri = 0; ri < 2; ++ri) {
            const float ty = kThighYs[ri];
            const float t_leg = find_leg_t_for_y(is_right, ty, gp);
            Vec3 lc{}; float lrx = 0.06f, lrz = 0.06f;
            bunny_sdf::sample_leg_spline(is_right, t_leg, lc, lrx, lrz, gp);

            static constexpr int kLSegs = 28;
            std::vector<Vec3> rpts;
            rpts.reserve(static_cast<std::size_t>(kLSegs + 1));
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 nrm = normalize_safe({ca / std::fmax(lrx, 0.01f), 0.0f, sa / std::fmax(lrz, 0.01f)}, {ca, 0.0f, sa});
                rpts.push_back({lc.x + ca * lrx + nrm.x * off_leg, ty,
                                lc.z + sa * lrz + nrm.z * off_leg});
            }
            append_tube(m, rpts, std::vector<float>(rpts.size(), thigh_r), 8,
                        kCordBlack, kCordBlack, uv_cord, false, false);

            // Outer-thigh gold O-ring bridging the garter strap
            const float ang_out = is_right ? 0.25f : (kPi - 0.25f);
            const Vec3 p_out{lc.x + std::cos(ang_out) * (lrx + off_leg + 0.0025f), ty,
                             lc.z + std::sin(ang_out) * (lrz + off_leg + 0.0025f)};
            ring_outer_pts[ri] = p_out;
            append_metal_oring(m, p_out, {std::cos(ang_out), 0.0f, std::sin(ang_out)},
                               0.0120f * lerp_f(1.0f, ct, 0.35f), 0.0026f * lerp_f(1.0f, ct, 0.35f),
                               (ri == 0) ? kGold : kSilver);
        }

        // Front & back vertical garter suspenders connecting hip_cord (y = 0.888) down to upper thigh garter!
        for (float z_bias : {0.55f, -0.55f}) {
            const float t_top = find_leg_t_for_y(is_right, kThighYs[0], gp);
            Vec3 lc{}; float lrx = 0.06f, lrz = 0.06f;
            bunny_sdf::sample_leg_spline(is_right, t_top, lc, lrx, lrz, gp);
            const float ang_g = std::atan2(z_bias, sgn * 0.78f);
            const Vec3 p_bot{lc.x + std::cos(ang_g) * (lrx + off_leg + 0.0018f), kThighYs[0] + 0.006f,
                             lc.z + std::sin(ang_g) * (lrz + off_leg + 0.0018f)};
            const float th_hip = sgn * (z_bias > 0.0f ? 0.86f : 2.28f);
            const Vec3 p_top = sample_torso_pt(th_hip, 0.888f, r_sub * 0.65f - gd.hip * 0.50f, gp);
            std::vector<Vec3> gpts;
            for (int k = 0; k <= 10; ++k) {
                const float tk = static_cast<float>(k) / 10.0f;
                Vec3 pt = lerp_v3(p_bot, p_top, tk);
                const float d = bunny_sdf::evaluate_torso_shell_sdf(pt, gp);
                if (d < 0.0038f) {
                    const Vec3 gr = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(pt, gp), {sgn, 0.0f, z_bias});
                    pt = pt + gr * (0.0044f - d);
                }
                gpts.push_back(pt);
            }
            append_tube(m, gpts, std::vector<float>(gpts.size(), r_sub * 0.88f), 6, kCordBlack, kCordBlack, uv_cord);
            append_metal_clasp(m, p_bot, {0.0048f, 0.0060f, 0.0048f}, kGold);
        }

        // Diagonal accent strap connecting upper & lower outer-thigh O-rings
        append_tube(m, {ring_outer_pts[0], ring_outer_pts[1]}, {r_sub * 0.85f, r_sub * 0.85f}, 6,
                    kCordBlack, kCordBlack, uv_cord);
    }
}

// =============================================================================
// 3. Dedicated Bare Curved-Spline Arms + Compressed Upper/Forearm Wrap Cords
//    + Gold Clasps + Articulated 5-Finger Bare Hands
// =============================================================================
inline void append_bare_arms_and_wrapped_cords(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const NocturneCordCustomParams& cp,
    std::span<const skin_comp::CompressionBandDef> bands,
    const skin_comp::SkinCompressionParams& comp_params,
    float arm_groove_d)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;
    const float ct = clamp_val(cp.cord_thickness, 0.40f, 2.60f);
    const float r_cord = 0.0034f * ct;

    struct AKey { Vec3 c; float r; };
    const std::array<AKey, 6> kBaseL = {{
        {{-0.154f, 1.306f, -0.008f}, 0.0335f},
        {{-0.173f, 1.261f, -0.010f}, 0.0298f},
        {{-0.198f, 1.196f, -0.006f}, 0.0272f},
        {{-0.218f, 1.106f,  0.006f}, 0.0242f},
        {{-0.212f, 1.022f,  0.032f}, 0.0218f},
        {{-0.196f, 0.946f,  0.062f}, 0.0178f}
    }};
    const std::array<AKey, 6> kBaseR = {{
        {{ 0.158f, 1.308f, -0.004f}, 0.0335f},
        {{ 0.177f, 1.264f,  0.005f}, 0.0298f},
        {{ 0.198f, 1.196f,  0.004f}, 0.0272f},
        {{ 0.218f, 1.106f,  0.006f}, 0.0242f},
        {{ 0.212f, 1.022f,  0.032f}, 0.0218f},
        {{ 0.196f, 0.946f,  0.062f}, 0.0178f}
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

    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = 32;
    static constexpr float kArmUStart = 0.40f; // Tucked deep inside the SDF deltoid interior
    const std::size_t arm_skin_start = m.vertices.size();

    struct ArmCache {
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        std::array<float, kRings + 1> u_vals{};
        std::array<Vec3, kRings + 1> fu{}, fv{};
        uint32_t base_v = 0u;
    };
    ArmCache caches[2]{};

    for (int side = 0; side < 2; ++side) {
        const float sgn = (side == 0) ? -1.0f : 1.0f;
        const auto& keys = (side == 0) ? arm_l : arm_r;
        auto& ac = caches[side];

        for (int r = 0; r <= kRings; ++r) {
            const float u = lerp_f(kArmUStart, 5.0f, static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            ac.centers[r] = bunny_sdf::catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            const float raw_r = bunny_sdf::catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
            // Gently taper the top tucked rings inward so the open cylinder rim stays safely inside the SDF deltoid!
            const float top_taper = lerp_f(0.76f, 1.0f, bunny_sdf::smoothstep_f(kArmUStart, 1.05f, u));
            ac.rads[r]   = raw_r * top_taper;
            ac.u_vals[r] = u;
        }

        Vec3 prev_t = normalize_safe(ac.centers[1] - ac.centers[0], {0.0f, -1.0f, 0.0f});
        Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {sgn, 0.0f, 0.0f});
        if (dot(fu, {sgn, 0.0f, 0.0f}) < 0.0f) fu = fu * -1.0f;
        Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});
        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(ac.centers[std::min(kRings, r + 1)] - ac.centers[std::max(0, r - 1)], prev_t);
            fu = normalize_safe(fu - tang * dot(fu, tang), fu);
            fv = normalize_safe(cross(tang, fu), fv);
            prev_t = tang;
            ac.fu[r] = fu;
            ac.fv[r] = fv;
        }

        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        ac.base_v = base_v;
        for (int r = 0; r <= kRings; ++r) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                m.vertices.push_back({ac.centers[r] + nrm * ac.rads[r], nrm, kMoonSkin, {1.0f, 1.0f}});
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

    // Build exact 3D arm wrap ring colliders (same cinched centerline + outward normals!) so `arm_cords`
    // compression derives 1:1 from the rendered arm cords!
    const std::size_t arm_skin_end = m.vertices.size();
    const float cord_off = cord_surface_offset(r_cord, arm_groove_d);
    if (!bands.empty() && comp_params.enabled) {
        std::vector<Vec3> orig_arm_pos;
        std::vector<Vec3> orig_arm_nrm;
        orig_arm_pos.reserve(arm_skin_end - arm_skin_start);
        orig_arm_nrm.reserve(arm_skin_end - arm_skin_start);
        for (std::size_t vi = arm_skin_start; vi < arm_skin_end; ++vi) {
            orig_arm_pos.push_back(m.vertices[vi].pos);
            orig_arm_nrm.push_back(m.vertices[vi].normal);
        }

        skin_comp::OverlapColliders arm_col{};
        for (int side = 0; side < 2; ++side) {
            const auto& ac = caches[side];
            for (float ay : {rig.map_y(1.242f), rig.map_y(1.045f)}) {
                int best_r = 0;
                float best_d = 1e9f;
                for (int r = 0; r <= kRings; ++r) {
                    const float d = std::fabs(ac.centers[r].y - ay);
                    if (d < best_d) { best_d = d; best_r = r; }
                }
                std::vector<Vec3> rpts, rnrms;
                rpts.reserve(19u);
                rnrms.reserve(19u);
                for (int s = 0; s <= 18; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / 18.0f);
                    const Vec3 nrm = normalize_safe(ac.fu[best_r] * std::cos(ang) + ac.fv[best_r] * std::sin(ang), ac.fu[best_r]);
                    rpts.push_back(ac.centers[best_r] + nrm * (ac.rads[best_r] + cord_off));
                    rnrms.push_back(nrm);
                }
                arm_col.add_cord("arm_cords", std::move(rpts), r_cord, true, std::move(rnrms));
            }
        }
        (void)skin_comp::apply_skin_compression_to_range(
            m, arm_skin_start, arm_skin_end, bands, comp_params, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &arm_col);

        // Fade `arm_cords` outward bulge smoothly to 0 near the tucked open top rim so the cylinder edge
        // stays buried inside the SDF deltoid socket with zero seam poke-through at any tightness!
        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int side = 0; side < 2; ++side) {
            const auto& ac = caches[side];
            for (int r = 0; r <= kRings; ++r) {
                const float u = ac.u_vals[r];
                if (u >= 1.20f) break;
                const float bulge_w = bunny_sdf::smoothstep_f(0.55f, 1.20f, u);
                const float tuck_w  = bunny_sdf::smoothstep_f(0.48f, 0.80f, u);
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const std::size_t vi = static_cast<std::size_t>(ac.base_v)
                                         + static_cast<std::size_t>(r) * stride
                                         + static_cast<std::size_t>(s);
                    const std::size_t li = vi - arm_skin_start;
                    auto& v = m.vertices[vi];
                    const Vec3& op = orig_arm_pos[li];
                    const Vec3& on = orig_arm_nrm[li];
                    Vec3 delta = v.pos - op;
                    const float dr = dot(delta, on);
                    if (dr > 0.0f) {
                        delta = delta - on * (dr * (1.0f - bulge_w));
                    }
                    delta = delta * tuck_w;
                    v.pos = op + delta;
                    v.normal = normalize_safe(lerp_v3(on, v.normal, std::fmin(bulge_w, tuck_w)), on);
                    if (tuck_w < 1.0f) {
                        v.color.w = lerp_f(1.0f, v.color.w, tuck_w);
                    }
                }
            }
        }
    }

    // Now wrap matte-black cords + crisp gold O-rings/clasps right into the arm grooves + hands!
    for (int side = 0; side < 2; ++side) {
        const auto& ac = caches[side];

        auto sample_arm_at_y = [&](float target_y, Vec3& out_c, float& out_r, Vec3& out_u, Vec3& out_v) {
            int best_r = 0;
            float best_d = 1e9f;
            for (int r = 0; r <= kRings; ++r) {
                const float d = std::fabs(ac.centers[r].y - target_y);
                if (d < best_d) { best_d = d; best_r = r; }
            }
            out_c = ac.centers[best_r];
            out_r = ac.rads[best_r];
            out_u = ac.fu[best_r];
            out_v = ac.fv[best_r];
        };

        // Upper-arm ring (`y ~ 1.242`) + Forearm ring (`y ~ 1.045`) + crisscross forearm cords
        for (float ay : {rig.map_y(1.242f), rig.map_y(1.045f)}) {
            Vec3 cc{}, uu{}, vv{}; float rr = 0.025f;
            sample_arm_at_y(ay, cc, rr, uu, vv);
            std::vector<Vec3> rpts;
            for (int s = 0; s <= 22; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / 22.0f);
                rpts.push_back(cc + (uu * std::cos(ang) + vv * std::sin(ang)) * (rr + cord_off));
            }
            append_tube(m, rpts, std::vector<float>(rpts.size(), r_cord), 7,
                        kCordBlack, kCordBlack, {kChCloth, 0.34f}, false, false);
            append_metal_oring(m, cc + uu * (rr + cord_off + 0.0020f), uu,
                               0.0085f * lerp_f(1.0f, ct, 0.35f), 0.0020f * lerp_f(1.0f, ct, 0.35f), kGold);
        }

        // Sleek criss-cross spiral cord around forearm (`u in [3.286, 4.50]`)
        for (int ds : {-1, 1}) {
            std::vector<Vec3> spts;
            for (int k = 0; k <= 18; ++k) {
                const float t = static_cast<float>(k) / 18.0f;
                const float u_s = lerp_f(3.286f, 4.50f, t);
                const float rf = clamp_val(
                    ((u_s - kArmUStart) / (5.0f - kArmUStart)) * static_cast<float>(kRings),
                    0.0f, static_cast<float>(kRings - 1) - 1e-4f);
                const int r0 = std::min(kRings - 1, static_cast<int>(rf));
                const float frac = rf - static_cast<float>(r0);
                const Vec3 cc = lerp_v3(ac.centers[r0], ac.centers[r0 + 1], frac);
                const float rr = lerp_f(ac.rads[r0], ac.rads[r0 + 1], frac) + r_cord * 0.52f;
                const Vec3 uu = normalize_safe(lerp_v3(ac.fu[r0], ac.fu[r0 + 1], frac), ac.fu[r0]);
                const Vec3 vv = normalize_safe(lerp_v3(ac.fv[r0], ac.fv[r0 + 1], frac), ac.fv[r0]);
                const float ang = static_cast<float>(ds) * t * kTwoPi * 1.1f;
                spts.push_back(cc + (uu * std::cos(ang) + vv * std::sin(ang)) * rr);
            }
            append_tube(m, spts, std::vector<float>(spts.size(), r_cord * 0.78f), 6,
                        kCordBlack, kCordBlack, {kChCloth, 0.32f});
        }

        // Articulated 5-Finger Hand
        {
            const Vec3 wrist = ac.centers[kRings];
            const Vec3 h_dir = normalize_safe(ac.centers[kRings] - ac.centers[kRings - 2], {0.0f, -0.85f, 0.52f});
            const Vec3 h_out = ac.fu[kRings];
            const Vec3 h_lat = normalize_safe(cross(h_dir, h_out), {0.0f, 0.0f, 1.0f});
            const Vec3 palm_c = wrist + h_dir * (0.036f * hs);

            const std::size_t sh = m.vertices.size();
            m.add_tapered_limb(wrist, palm_c + h_dir * (0.022f * hs), 0.0165f * hs, 0.0210f * hs, 10, kMoonSkin, true);
            m.add_ellipsoid(palm_c, {0.016f * hs, 0.028f * hs, 0.018f * hs}, 6, 8, kMoonSkin);

            static constexpr float kFOff[4] = {-0.0165f, -0.0055f, 0.0060f, 0.0165f};
            static constexpr float kFLen[4] = {0.052f, 0.058f, 0.054f, 0.043f};
            static constexpr float kFRad[4] = {0.0048f, 0.0050f, 0.0047f, 0.0042f};
            static constexpr float kCurl[4] = {0.14f, 0.20f, 0.28f, 0.36f};
            for (int f = 0; f < 4; ++f) {
                const float lat_s = (side == 0 ? 1.0f : -1.0f) * kFOff[f] * hs;
                const float f_len = kFLen[f] * hs * fl;
                const float fr    = kFRad[f] * hs;
                const Vec3 p0 = palm_c + h_dir * (0.028f * hs) + h_lat * lat_s;
                const Vec3 d1 = normalize_safe(h_dir + h_lat * (lat_s * 3.8f) - h_out * (0.14f + kCurl[f] * 0.45f), h_dir);
                const Vec3 p1 = p0 + d1 * (f_len * 0.56f);
                const Vec3 d2 = normalize_safe(d1 - h_out * (0.28f + kCurl[f] * 0.70f), d1);
                const Vec3 p2 = p1 + d2 * (f_len * 0.44f);
                m.add_tapered_limb(p0, p1, fr, fr * 0.84f, 7, kMoonSkin, true);
                m.add_tapered_limb(p1, p2, fr * 0.84f, fr * 0.56f, 7, kMoonSkin, true);
                m.add_ellipsoid(p2 + d2 * (fr * 0.35f), {fr * 0.55f, fr * 0.65f, fr * 0.55f}, 4, 6, kWineNail);
            }
            {
                const float t_lat = (side == 0 ? -1.0f : 1.0f) * 0.022f * hs;
                const Vec3 t0 = wrist + h_dir * (0.022f * hs) + h_lat * t_lat - h_out * (0.008f * hs);
                const Vec3 t1 = t0 + normalize_safe(h_dir * 0.75f + h_lat * (t_lat * 28.0f) - h_out * 0.25f, h_dir) * (0.026f * hs * fl);
                const Vec3 t2 = t1 + normalize_safe(h_dir * 0.85f - h_out * 0.35f, h_dir) * (0.022f * hs * fl);
                m.add_tapered_limb(t0, t1, 0.0056f * hs, 0.0048f * hs, 7, kMoonSkin, true);
                m.add_tapered_limb(t1, t2, 0.0048f * hs, 0.0034f * hs, 7, kMoonSkin, true);
            }
            bunny_sdf::tag_accessory_range(m, sh, 0.16f);
        }
    }
}

// =============================================================================
// 4. Grounded Strappy Matte-Black & Gold Heeled Sandals (`y = 0.0 m`)
// =============================================================================
inline void append_strappy_sandals(MeshData& m, const bunny_sdf::CharacterGeomParams& gp, float ct) {
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.03f, arz = 0.03f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const Vec3 base{ac.x, 0.0f, ac.z};
        const float yaw = is_right ? 0.10f : -0.06f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {base.x + l.x * cy + l.z * sy, base.y + l.y, base.z - l.x * sy + l.z * cy};
        };

        const std::size_t s0 = m.vertices.size();
        // Slim bare-foot base + matte-black sole + gold-tipped stiletto heel (grounded cleanly at y = 0.0 m!)
        m.add_tapered_limb(tf({0.0f, 0.056f, 0.006f}), tf({0.0f, 0.022f, 0.108f}), 0.030f, 0.017f, 12, kMoonSkin, true);
        m.add_ellipsoid(tf({0.0f, 0.018f, 0.114f}), {0.017f, 0.012f, 0.024f}, 5, 8, kMoonSkin, 0.0f, yaw, 0.0f);
        bunny_sdf::tag_accessory_range(m, s0, 0.16f);

        const std::size_t s1 = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.007f, 0.072f}), {0.028f, 0.007f, 0.062f}, 5, 10, kCordDeep, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.066f, -0.020f}), tf({0.0f, 0.004f, -0.028f}), 0.0095f, 0.0048f, 8, kCordDeep, true);
        bunny_sdf::tag_accessory_range(m, s1, 0.72f);

        const std::size_t sg = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.004f, -0.028f}), {0.0055f, 0.004f, 0.0055f}, 4, 6, kGold);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.92f};

        // Sleek ankle & instep cord straps + gold ankle clasp
        const float r_st = 0.0028f * clamp_val(ct, 0.6f, 1.8f);
        for (float ay : {0.095f, 0.125f}) {
            std::vector<Vec3> rpts;
            for (int k = 0; k <= 18; ++k) {
                const float ang = kTwoPi * (static_cast<float>(k) / 18.0f);
                rpts.push_back(tf({std::cos(ang) * (arx + 0.0038f), ay, std::sin(ang) * (arz + 0.0038f)}));
            }
            append_tube(m, rpts, std::vector<float>(rpts.size(), r_st), 6, kCordBlack, kCordBlack, {kChCloth, 0.34f}, false, false);
        }
        append_metal_clasp(m, tf({(is_right ? 1.0f : -1.0f) * (arx + 0.0055f), 0.110f, 0.0f}),
                           {0.0045f, 0.0065f, 0.0055f}, kGold);
    }
}

// =============================================================================
// 5. Sculpted Bat Wings (Cleanly Mounted to Bare Upper Back!) & Heart Tail
// =============================================================================
struct WingData {
    bool active{false};
    float scale{1.0f};
    std::array<Vec3, 3> l_pts{}, r_pts{};
    std::array<Vec3, 4> l_fgs{}, r_fgs{};
};

inline WingData append_wings_and_tail(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const NocturneCordCustomParams& cp)
{
    WingData wd{};
    const float ws = clamp_val(cp.wing_scale, 0.0f, 4.0f);
    const float sp = clamp_val(cp.wing_spread, 0.0f, 2.2f);
    const float tl = clamp_val(cp.tail_length, 0.0f, 3.5f);

    if (ws > 0.02f) {
        wd.active = true;
        wd.scale = ws;
        const float fold_x = lerp_f(0.28f, 1.00f, clamp_val(sp, 0.0f, 1.0f))
                           + std::fmax(0.0f, sp - 1.0f) * 0.42f;
        const float fold_z = lerp_f(-0.24f, -0.08f, clamp_val(sp, 0.0f, 1.0f));
        const float sx_b = bunny_sdf::spine_x_for(1.25f, gp);
        const float sz_b = bunny_sdf::spine_z_for(1.25f, gp);

        for (int side = 0; side < 2; ++side) {
            const float sgn = (side == 0) ? -1.0f : 1.0f;
            const Vec3 p_root{sx_b + sgn * 0.050f, 1.246f, sz_b - 0.070f};
            const Vec3 p_elbow = p_root + Vec3{sgn * 0.145f * fold_x, 0.098f, fold_z - 0.055f} * ws;
            const Vec3 p_apex  = p_elbow + Vec3{sgn * 0.210f * fold_x, 0.190f, -0.050f} * ws;
            const Vec3 f0 = p_apex + Vec3{sgn * 0.265f * fold_x,  0.045f, -0.045f} * ws;
            const Vec3 f1 = p_apex + Vec3{sgn * 0.195f * fold_x, -0.215f, -0.032f} * ws;
            const Vec3 f2 = p_apex + Vec3{sgn * 0.045f * fold_x, -0.340f, -0.025f} * ws;
            const Vec3 heel = p_root + Vec3{sgn * 0.085f * fold_x, -0.195f, -0.068f} * ws;

            if (side == 0) { wd.l_pts = {p_root, p_elbow, p_apex}; wd.l_fgs = {f0, f1, f2, heel}; }
            else           { wd.r_pts = {p_root, p_elbow, p_apex}; wd.r_fgs = {f0, f1, f2, heel}; }

            const float br = clamp_val(0.0115f * std::sqrt(ws), 0.0045f, 0.024f);
            append_tube(m, {p_root, p_elbow, p_apex}, {br, br * 0.85f, br * 0.65f}, 8, kWingBone, kWingBone, {0.0f, 0.56f});
            append_tube(m, {p_apex, f0}, {br * 0.62f, br * 0.18f}, 6, kWingBone, kWingBone, {0.0f, 0.52f});
            append_tube(m, {p_apex, f1}, {br * 0.55f, br * 0.16f}, 6, kWingBone, kWingBone, {0.0f, 0.52f});
            append_tube(m, {p_apex, f2}, {br * 0.50f, br * 0.15f}, 6, kWingBone, kWingBone, {0.0f, 0.52f});
            append_tube(m, {p_elbow, heel}, {br * 0.52f, br * 0.16f}, 6, kWingBone, kWingBone, {0.0f, 0.52f});
            // Tiny gold wing-apex claw ring (`CHANNEL M`)
            append_metal_clasp(m, p_apex, {br * 0.95f, br * 0.95f, br * 0.95f}, kGold);
        }
    }

    // Slender S-Curved Heart-Tipped Succubus Tail + Gold Tail Ring
    if (tl > 0.02f) {
        const Vec3 p0{bunny_sdf::spine_x_for(0.875f, gp), 0.875f, bunny_sdf::spine_z_for(0.875f, gp) - 0.095f};
        const Vec3 p1 = p0 + Vec3{ 0.090f, -0.115f, -0.165f} * tl;
        const Vec3 p2 = p0 + Vec3{ 0.255f, -0.220f, -0.105f} * tl;
        const Vec3 p3 = p0 + Vec3{ 0.295f, -0.055f,  0.035f} * tl;
        static constexpr int kTSegs = 24;
        std::vector<Vec3> tpts;
        std::vector<float> trads;
        for (int i = 0; i <= kTSegs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kTSegs);
            tpts.push_back(bunny_head::eval_cubic_bezier(p0, p1, p2, p3, t));
            trads.push_back(lerp_f(0.0115f, 0.0046f, std::pow(t, 0.72f)) * clamp_val(std::sqrt(tl), 0.65f, 1.8f));
        }
        append_tube(m, tpts, trads, 8, kCordDeep, kCordBlack, {0.0f, 0.62f});
        // Gold cuff ring near tail tip
        const Vec3 ring_p = tpts[kTSegs - 4];
        const Vec3 ring_n = normalize_safe(tpts[kTSegs - 3] - tpts[kTSegs - 5], {0.0f, 1.0f, 0.0f});
        append_metal_oring(m, ring_p, ring_n, trads[kTSegs - 4] * 1.35f, 0.0022f, kGold, 12, 6);

        // Sculpted Spade/Heart Tip
        const Vec3 td = normalize_safe(tpts[kTSegs] - tpts[kTSegs - 1], {0.2f, 0.8f, 0.4f});
        const Vec3 ts = normalize_safe(cross(td, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
        const Vec3 tn = normalize_safe(cross(ts, td), {0.0f, 0.0f, 1.0f});
        const float hsc = clamp_val(0.038f * std::sqrt(tl), 0.016f, 0.075f);
        const Vec3 tip = p3 + td * (hsc * 1.55f);
        const Vec3 lb  = p3 + td * (hsc * 0.25f) - ts * (hsc * 0.82f);
        const Vec3 rb  = p3 + td * (hsc * 0.25f) + ts * (hsc * 0.82f);
        const Vec3 ctr = p3 + td * (hsc * 0.50f);
        const uint32_t hb = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({ctr + tn * (hsc * 0.24f), tn, kCordBlack, {0.0f, 0.72f}});
        m.vertices.push_back({ctr - tn * (hsc * 0.24f), tn * -1.0f, kCordBlack, {0.0f, 0.72f}});
        m.vertices.push_back({tip, td, kCordBlack, {0.0f, 0.72f}});
        m.vertices.push_back({lb,  ts * -1.0f, kCordBlack, {0.0f, 0.72f}});
        m.vertices.push_back({rb,  ts,         kCordBlack, {0.0f, 0.72f}});
        m.vertices.push_back({p3,  td * -1.0f, kCordBlack, {0.0f, 0.72f}});
        const uint32_t tris[8][3] = {
            {0, 3, 2}, {0, 2, 4}, {0, 4, 5}, {0, 5, 3},
            {1, 2, 3}, {1, 4, 2}, {1, 5, 4}, {1, 3, 5}
        };
        for (const auto& tr : tris) {
            m.indices.push_back(hb + tr[0]);
            m.indices.push_back(hb + tr[1]);
            m.indices.push_back(hb + tr[2]);
        }
    }

    return wd;
}

inline void append_wing_membranes_f2(MeshData& m, const WingData& wd) {
    if (!wd.active) return;
    const Vec4 mem_outer{0.11f, 0.036f, 0.088f, 0.74f};
    const Vec4 mem_inner{0.22f, 0.045f, 0.125f, 0.66f};
    for (int side = 0; side < 2; ++side) {
        const auto& pts = (side == 0) ? wd.l_pts : wd.r_pts;
        const auto& fgs = (side == 0) ? wd.l_fgs : wd.r_fgs;
        auto emit_web = [&](Vec3 pivot, Vec3 tip_a, Vec3 tip_b, Vec3 anchor) {
            static constexpr int kWU = 8, kWV = 6;
            std::vector<Vec3> W(static_cast<std::size_t>((kWU + 1) * (kWV + 1)));
            auto at = [](int iu, int iv) noexcept -> std::size_t {
                return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kWU + 1) + static_cast<std::size_t>(iu);
            };
            for (int iv = 0; iv <= kWV; ++iv) {
                const float vr = static_cast<float>(iv) / static_cast<float>(kWV);
                for (int iu = 0; iu <= kWU; ++iu) {
                    const float uu = static_cast<float>(iu) / static_cast<float>(kWU);
                    const float sc = std::sin(uu * kPi);
                    const Vec3 rim = lerp_v3(lerp_v3(tip_a, tip_b, uu), anchor, 0.28f * sc);
                    Vec3 p = lerp_v3(pivot, rim, vr);
                    p.z -= 0.011f * wd.scale * sc * std::sin(vr * kPi);
                    W[at(iu, iv)] = p;
                }
            }
            for (int iv = 0; iv < kWV; ++iv) {
                for (int iu = 0; iu < kWU; ++iu) {
                    const Vec3& a = W[at(iu, iv)], &b = W[at(iu + 1, iv)];
                    const Vec3& c = W[at(iu + 1, iv + 1)], &d = W[at(iu, iv + 1)];
                    const Vec3 fn = normalize_safe(cross(b - a, c - a), {0.0f, 0.0f, -1.0f});
                    const Vec4 col = (iv >= kWV - 2) ? mem_inner : mem_outer;
                    const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({a, fn, col, {kChTulle, 0.60f}});
                    m.vertices.push_back({b, fn, col, {kChTulle, 0.60f}});
                    m.vertices.push_back({c, fn, col, {kChTulle, 0.60f}});
                    m.vertices.push_back({d, fn, col, {kChTulle, 0.60f}});
                    m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
                    m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
                }
            }
        };
        emit_web(pts[2], fgs[0], fgs[1], lerp_v3(pts[2], lerp_v3(fgs[0], fgs[1], 0.5f), 0.72f));
        emit_web(pts[2], fgs[1], fgs[2], lerp_v3(pts[2], lerp_v3(fgs[1], fgs[2], 0.5f), 0.72f));
        emit_web(pts[1], fgs[2], fgs[3], lerp_v3(pts[0], lerp_v3(fgs[2], fgs[3], 0.5f), 0.72f));
    }
}

// =============================================================================
// 6. Next-Gen Head, Obsidian Horns with Gold Cuff Rings & Flowing Dark Hair
// =============================================================================
inline void append_head_horns_and_hair(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const NocturneCordCustomParams& cp, bunny_head::AnimeFaceVariant face_variant)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::BunnyHeadRecipe hrec{};
    hrec.face_style = BunnyFaceStyle::ProceduralAnime;
    hrec.face_variant = face_variant;
    hrec.starlight_eyes = true;
    hrec.knowing_smile = true;
    hrec.skin_color = kMoonSkin;
    hrec.hair_root  = kHairRoot;
    hrec.hair_tip   = kHairTip;

    bunny_head::append_sculpted_anime_head(m, head_c, hrec);

    // Sculpted dark obsidian-violet hair crown cap (clears front face 100%!)
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.009f}, {0.108f, 0.107f, 0.111f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.530f, hz - 0.040f}, {0.102f, 0.086f, 0.088f}, 8, 12, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            const float t = clamp_val((1.68f - m.vertices[i].pos.y) / 0.26f, 0.0f, 1.0f);
            m.vertices[i].uv = {2.0f, t};
        }
    }

    // Sleek Curved Obsidian Horns with Sculpted Gold Cuff Rings (`CHANNEL M`)
    const float hs = clamp_val(cp.horn_scale, 0.0f, 4.0f);
    if (hs > 0.02f) {
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 p0{hx + sgn * 0.068f, 1.630f, hz + 0.014f};
            const Vec3 p1 = p0 + Vec3{sgn * 0.058f, 0.062f,  0.030f} * hs;
            const Vec3 p2 = p0 + Vec3{sgn * 0.098f, 0.145f, -0.025f} * hs;
            const Vec3 p3 = p0 + Vec3{sgn * 0.068f, 0.228f, -0.068f} * hs;
            static constexpr int kHSegs = 18;
            std::vector<Vec3> hpts;
            std::vector<float> hrads;
            for (int i = 0; i <= kHSegs; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kHSegs);
                hpts.push_back(bunny_head::eval_cubic_bezier(p0, p1, p2, p3, t));
                const float ridge = 1.0f + 0.07f * std::sin(t * kTwoPi * 6.0f) * (1.0f - t);
                hrads.push_back(lerp_f(0.0185f, 0.0022f, std::pow(t, 0.78f)) * ridge * clamp_val(std::sqrt(hs), 0.65f, 1.85f));
            }
            append_tube(m, hpts, hrads, 10, kHornRoot, kHornTip, {0.0f, 0.72f});

            // Twin gleaming gold cuff rings circling each horn!
            for (int idx : {4, 8}) {
                const Vec3 hp = hpts[static_cast<std::size_t>(idx)];
                const Vec3 ht = normalize_safe(hpts[static_cast<std::size_t>(idx + 1)] - hpts[static_cast<std::size_t>(idx - 1)], {0.0f, 1.0f, 0.0f});
                append_metal_oring(m, hp, ht, hrads[static_cast<std::size_t>(idx)] * 1.12f,
                                   0.0026f * clamp_val(std::sqrt(hs), 0.7f, 1.5f), kGold, 14, 6);
            }
        }
    }

    // Layered Wispy Hair-over-Eyebrow Front Bangs (`brow_trans` in NextGenAnime!)
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[10] = {
            {{ 0.006f, 1.662f, 0.036f}, { 0.012f, 1.646f, 0.098f}, { 0.005f, 1.592f, 0.116f}, {-0.005f, 1.526f, 0.113f}, 0.011f, 0.010f, 0.0012f, 0.0044f},
            {{-0.016f, 1.661f, 0.035f}, {-0.024f, 1.644f, 0.097f}, {-0.022f, 1.598f, 0.114f}, {-0.014f, 1.546f, 0.110f}, 0.013f, 0.011f, 0.0014f, 0.0046f},
            {{ 0.024f, 1.661f, 0.034f}, { 0.034f, 1.642f, 0.096f}, { 0.030f, 1.598f, 0.113f}, { 0.020f, 1.552f, 0.109f}, 0.014f, 0.012f, 0.0014f, 0.0046f},
            {{-0.038f, 1.656f, 0.030f}, {-0.054f, 1.636f, 0.091f}, {-0.054f, 1.594f, 0.108f}, {-0.046f, 1.558f, 0.106f}, 0.018f, 0.016f, 0.0022f, 0.0054f},
            {{ 0.040f, 1.656f, 0.030f}, { 0.056f, 1.636f, 0.090f}, { 0.058f, 1.592f, 0.107f}, { 0.050f, 1.550f, 0.105f}, 0.019f, 0.017f, 0.0022f, 0.0054f},
            {{-0.058f, 1.648f, 0.022f}, {-0.080f, 1.622f, 0.080f}, {-0.084f, 1.572f, 0.097f}, {-0.074f, 1.522f, 0.095f}, 0.021f, 0.019f, 0.0025f, 0.0056f},
            {{ 0.060f, 1.648f, 0.022f}, { 0.082f, 1.622f, 0.080f}, { 0.086f, 1.574f, 0.097f}, { 0.078f, 1.528f, 0.095f}, 0.020f, 0.018f, 0.0025f, 0.0056f},
            {{-0.074f, 1.636f, 0.014f}, {-0.098f, 1.602f, 0.066f}, {-0.102f, 1.545f, 0.082f}, {-0.092f, 1.488f, 0.080f}, 0.022f, 0.019f, 0.0028f, 0.0058f},
            {{ 0.074f, 1.636f, 0.014f}, { 0.098f, 1.602f, 0.066f}, { 0.102f, 1.545f, 0.082f}, { 0.092f, 1.488f, 0.080f}, 0.022f, 0.019f, 0.0028f, 0.0058f},
            {{-0.020f, 1.668f, 0.022f}, {-0.032f, 1.652f, 0.092f}, {-0.028f, 1.614f, 0.114f}, {-0.020f, 1.578f, 0.112f}, 0.013f, 0.011f, 0.0016f, 0.0042f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool brow_trans = (face_variant == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.088f);
            bunny_head::add_hair_ribbon(m,
                {hx + b.p0.x, b.p0.y, hz + b.p0.z},
                {hx + b.p1.x, b.p1.y, hz + b.p1.z},
                {hx + b.p2.x, b.p2.y, hz + b.p2.z},
                {hx + b.p3.x, b.p3.y, hz + b.p3.z},
                out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, brow_trans);
        }
    }

    // Flowing dark hair parted cleanly OUTSIDE bare open back, crossing cords & wing roots!
    const float hl = clamp_val(cp.hair_length, 0.30f, 2.60f);
    for (float sgn : {-1.0f, 1.0f}) {
        bunny_head::add_hair_ribbon(m,
            {hx + sgn * 0.086f, 1.614f, hz + 0.018f},
            {hx + sgn * 0.118f, 1.522f, hz + 0.056f},
            {hx + sgn * 0.112f, 1.410f, hz + 0.072f},
            {hx + sgn * 0.088f, std::fmax(0.55f, 1.40f - 0.24f * hl), hz + 0.068f},
            normalize_safe({sgn * 0.72f, 0.05f, 0.70f}, {sgn, 0.0f, 0.0f}),
            0.020f, 0.018f, 0.0025f, 0.0058f, 12, kHairRoot, kHairTip);

        for (int sidx = 0; sidx < 3; ++sidx) {
            const float x_widen = 0.104f + static_cast<float>(sidx) * 0.026f;
            const float z_clear = -0.100f - static_cast<float>(sidx) * 0.018f;
            const float drop = (0.56f - static_cast<float>(sidx) * 0.06f) * hl;
            bunny_head::add_hair_ribbon(m,
                {hx + sgn * (0.044f + sidx * 0.020f), 1.580f, hz - 0.082f},
                {hx + sgn * (x_widen + 0.024f),       1.432f, hz + z_clear - 0.022f},
                {hx + sgn * (x_widen + 0.064f),       std::fmax(0.28f, 1.40f - drop * 0.54f), hz + z_clear - 0.036f},
                {hx + sgn * (x_widen + 0.052f),       std::fmax(0.10f, 1.40f - drop),         hz + z_clear - 0.014f},
                normalize_safe({sgn * 0.55f, 0.10f, -0.84f}, {0.0f, 0.0f, -1.0f}),
                0.022f, 0.026f, 0.004f, 0.0068f, 14, kHairRoot, kHairTip);
        }
    }
}

} // namespace detail

// =============================================================================
// Top-Level Builder Registered in CharacterRegistry (`nocturne_cord`)
// =============================================================================
[[nodiscard]] inline MeshData build_nocturne_cord(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
        gp.lobe_rx = 0.085f;
        gp.lobe_ry = 0.083f;
        gp.lobe_rz = 0.102f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    NocturneCordCustomParams cp{};
    cp.cord_thickness    = ctx.custom_param("cord_thickness",    1.00f);
    cp.bandeau_top_y     = ctx.custom_param("bandeau_top_y",     1.210f);
    cp.bandeau_bot_y     = ctx.custom_param("bandeau_bot_y",     1.150f);
    cp.shorts_top_y      = ctx.custom_param("shorts_top_y",      0.862f);
    cp.shorts_front_cut  = ctx.custom_param("shorts_front_cut",  0.006f);
    cp.shorts_front_arch = ctx.custom_param("shorts_front_arch", 0.026f);
    cp.shorts_back_cut   = ctx.custom_param("shorts_back_cut",   0.023f);
    cp.horn_scale        = ctx.custom_param("horn_scale",        1.00f);
    cp.wing_scale        = ctx.custom_param("wing_scale",        1.00f);
    cp.wing_spread       = ctx.custom_param("wing_spread",       1.00f);
    cp.tail_length       = ctx.custom_param("tail_length",       1.00f);
    cp.hair_length       = ctx.custom_param("hair_length",       1.00f);

    const BandeauCurveParams bcp = BandeauCurveParams::from(cp.bandeau_bot_y, cp.bandeau_top_y);
    const ShortsCurveParams scp = ShortsCurveParams::from(&gp, cp);

    // Build dynamic band list so `bandeau_top` & `bandeau_bot` track live bandeau_top_y / bandeau_bot_y!
    std::vector<skin_comp::CompressionBandDef> dyn_bands(ctx.compression_bands.begin(), ctx.compression_bands.end());
    for (auto& b : dyn_bands) {
        if (b.key == "bandeau_top") b.center_y = bcp.b_top;
        else if (b.key == "bandeau_bot") b.center_y = bcp.b_bot;
    }

    // 1. Shared SDF base body -> strip legacy tray arms -> apply bare moonlit-porcelain skin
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

    const std::size_t body_skin_end = m.vertices.size();
    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) v.color = kMoonSkin;
    }

    // Query live groove depths FIRST so 3D cord overlap colliders & rendered cords share 1:1 centerlines!
    CordGrooveDepths gd{};
    gd.neck        = ctx.compression.query_band_groove_depth(dyn_bands, "neck_cord");
    gd.upper_chest = ctx.compression.query_band_groove_depth(dyn_bands, "upper_chest_cord");
    gd.rib         = ctx.compression.query_band_groove_depth(dyn_bands, "rib_harness_cord");
    gd.waist       = ctx.compression.query_band_groove_depth(dyn_bands, "waist_cord");
    gd.hip         = ctx.compression.query_band_groove_depth(dyn_bands, "hip_cord");
    gd.thigh       = ctx.compression.query_band_groove_depth(dyn_bands, "thigh_garter_cords");
    gd.arm         = ctx.compression.query_band_groove_depth(dyn_bands, "arm_cords");

    // 1b. Overlap-Driven SkinCompressionPass using EXACT 3D cord polylines & curved bandeau/shorts SDF rims!
    if (!dyn_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders body_colliders{};
        populate_vespera_body_colliders(body_colliders, gp, cp, bcp, scp, gd);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, body_skin_end, dyn_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &body_colliders);
    }

    // Snapshot compressed body surface BEFORE overriding lower-body uv.y so bandeau & shorts
    // conform 1:1 over compressed skin bulges with ZERO poke-through even at 1.8x-2.5x!
    const MeshData compressed_body = m;

    // Active-band-driven contact AO aligned strictly to exact curved bandeau/shorts rims & hip_cord (0.888f)
    // Strictly gated on POSITIVE overlap > 0 (ZERO phantom AO when disabled, r_cloth_inner >= r_skin, or covered side!)
    const float bandeau_top_ov = ctx.compression.query_band_overlap(dyn_bands, "bandeau_top",    kMinimalShellInnerClr);
    const float bandeau_bot_ov = ctx.compression.query_band_overlap(dyn_bands, "bandeau_bot",    kMinimalShellInnerClr);
    const float shorts_leg_ov  = ctx.compression.query_band_overlap(dyn_bands, "shorts_leg_rim", kMinimalShellInnerClr);
    if (!dyn_bands.empty() && ctx.compression.enabled) {
        skin_comp::ResolvedBandParams rb_top{}, rb_bot{}, rb_hip{}, rb_sleg{};
        const bool on_top  = ctx.compression.find_resolved_band(dyn_bands, "bandeau_top",    rb_top)  && (bandeau_top_ov > 1e-6f);
        const bool on_bot  = ctx.compression.find_resolved_band(dyn_bands, "bandeau_bot",    rb_bot)  && (bandeau_bot_ov > 1e-6f);
        const bool on_hip  = ctx.compression.find_resolved_band(dyn_bands, "hip_cord",       rb_hip)  && (gd.hip > 1e-6f);
        const bool on_sleg = ctx.compression.find_resolved_band(dyn_bands, "shorts_leg_rim", rb_sleg) && (shorts_leg_ov > 1e-6f);
        auto side_dist = [](float s, skin_comp::SquishSide side) noexcept -> float {
            if (side == skin_comp::SquishSide::AboveOnly && s < 0.0f) return 1e6f;
            if (side == skin_comp::SquishSide::BelowOnly && s > 0.0f) return 1e6f;
            return std::fabs(s);
        };
        if (on_top || on_bot || on_hip || on_sleg) {
            skin_comp::apply_garment_contact_ao(
                m, 0u, body_skin_end,
                [&](Vec3 p) noexcept -> float {
                    float d = 1e6f;
                    const float sx = bunny_sdf::spine_x_for(p.y, gp);
                    const float sz = bunny_sdf::spine_z_for(p.y, gp);
                    const float th = std::atan2(p.x - sx, (p.z - sz) + 1e-6f);
                    if (on_top)  d = std::fmin(d, side_dist(p.y - bcp.y_top_at(th), rb_top.side));
                    if (on_bot)  d = std::fmin(d, side_dist(p.y - bcp.y_bot_at(th), rb_bot.side));
                    if (on_hip)  d = std::fmin(d, side_dist(p.y - 0.888f, rb_hip.side));
                    if (on_sleg) d = std::fmin(d, side_dist(p.y - scp.y_bot_at(th), rb_sleg.side));
                    return d;
                },
                0.012f, 0.085f, false);
        }
    }

    // Keep entire lower body pure bare porcelain skin (disable legacy bunny fishnets!)
    for (std::size_t i = 0; i < body_skin_end; ++i) {
        auto& v = m.vertices[i];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.985f) {
            v.uv = {1.0f, 0.95f};
        }
    }

    // 2. Minimal Matte-Black Base Coverage, Crossing Cord Harness + Gold/Silver Hardware, Wings & Tail
    append_minimal_base_coverage(m, base_body, compressed_body, gp, bcp, scp,
                                 std::fmax(bandeau_top_ov, bandeau_bot_ov), shorts_leg_ov);
    append_black_cord_harness_and_hardware(m, gp, cp, gd);
    const WingData wd = append_wings_and_tail(m, gp, cp);

    MeshData sheer_pass{};
    append_wing_membranes_f2(sheer_pass, wd);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer_pass, 0u, sheer_pass.vertices.size(), rig);
    }

    // 3. Dedicated Bare Curved-Spline Arms + Compressed Arm Cords + 5-Finger Hands
    append_bare_arms_and_wrapped_cords(m, gp, cp, dyn_bands, ctx.compression, gd.arm);

    // 4. Grounded Strappy Heeled Sandals (`y = 0.0 m`)
    append_strappy_sandals(m, gp, cp.cord_thickness);

    // 5. Next-Gen Anime Head, Gold-Cuffed Obsidian Horns & Flowing Hair
    const std::size_t head_start = m.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_horns_and_hair(m, gp, cp, fv);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
    }

    // 6. Emit `CHANNEL F2` Translucent Wing Membranes STRICTLY LAST
    if (!sheer_pass.vertices.empty()) {
        const uint32_t voff = static_cast<uint32_t>(m.vertices.size());
        m.vertices.insert(m.vertices.end(), sheer_pass.vertices.begin(), sheer_pass.vertices.end());
        for (uint32_t idx : sheer_pass.indices) m.indices.push_back(voff + idx);
    }

    if (!gp.body.is_default()) {
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }

    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::nocturne_cord
