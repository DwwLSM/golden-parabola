#pragma once
// =============================================================================
// src/app/characters/succubus_anomaly.hpp — "Lilith — Urban Anomaly Succubus"
//   Purely Supernatural / Otherworldly Seven Deadly Sins Guide Built Natively
//   on Next-Gen Anime Face, Shared SDF Body, BodyProportionParams & Pose Rig!
// =============================================================================
// 1. Visual & Structural Spec:
//    - Moonlit-pale porcelain skin contrast (`kMoonSkin`), hypnotic slightly
//      upturned crimson-to-gold eyes with crisp 4-point starlight catchlights,
//      subtle `aegyo-sal`, and a faintly uncanny knowing smile (`NextGenAnime`).
//    - Strips legacy SDF tray arms; builds dedicated curved-spline arms and
//      articulated 5-finger hands with upper-arm crossed bands and fingerless
//      forearm sleeves featuring diamond outer cutouts & V-pointed hand cuffs.
//    - Sculpted front halter choker with diamond chest keyhole cutout,
//      symmetrical bare side-waist cutouts bridged by slender crossed straps,
//      and a deep diamond open-back framing bare bat-wing roots (ZERO cloth
//      clipping!), accented by a hanging gold spine chain + crimson gem drop
//      and crisscrossed lower-back dark-wine/gold straps.
//    - Fitted high-slit satin underskirt (`CHANNEL F1`), smooth sculpted 3D
//      thigh-high stockings with ornate 3D top cuffs (ZERO jagged vertex-paint
//      borders!), slender garter straps, and grounded gothic-heeled boots.
//    - Supernatural silhouette: curved ridged demon horns (`horn_scale`),
//      articulated foldable bat wings (`wing_scale`, `wing_spread`), slender
//      S-curved heart-tipped tail (`tail_length`), and wing-cleared flowing
//      obsidian-to-wine hair (`hair_length`).
//    - `CHANNEL F2` sheer layers (open-front high-low trailing tulle veil
//      parting cleanly around the tail, translucent bat-wing membranes, and
//      subtle dark-crimson hem mist wisps) are emitted LAST matching
//      `linglong_azure.hpp`'s proven draw order for clean 360-deg rotation!
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/characters/sin_ghost_common.hpp"
#include "app/mesh_builder.hpp"
#include "app/skin_compression.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app::succubus {

struct SuccubusCustomParams {
    float horn_scale{1.00f};       // Curved demon horn scale [0.00 .. 4.00]
    float wing_scale{1.00f};       // Articulated bat-wing scale [0.00 .. 4.00]
    float wing_spread{1.00f};      // Wing fold/unfurl spread [0.00 .. 2.20]
    float tail_length{1.00f};      // S-curved heart-tipped tail scale [0.00 .. 3.50]
    float dress_length{0.360f};    // High-slit underskirt drop (m) [0.10 .. 1.15]
    float dress_width{1.00f};      // Veil & skirt flare multiplier [0.40 .. 2.40]
    float tulle_alpha{0.62f};      // Sheer tulle & hem mist opacity [0.00 .. 1.00]
    float hair_length{1.00f};      // Flowing wing-cleared back hair scale [0.30 .. 2.60]
    float cloth_thickness{0.0038f};// Physical garment shell thickness (m) [0.001 .. 0.025]
    float heart_vfx_scale{1.00f};  // Shattered glowing neon-pink crystalline hearts behind shoulders [0.00 .. 2.20]
    float hover_height{0.045f};    // Barefoot ghostly hover elevation above ripple pool (m) [0.00 .. 0.12]
};

// Moonlit-pale porcelain face recipe with glowing magenta-pink eyes & alluring eerie smile!
[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.knowing_smile = true;
    r.skin_color  = {0.968f, 0.908f, 0.922f, 1.0f}; // Moonlit-pale otherworldly porcelain
    r.hair_root   = {0.105f, 0.068f, 0.148f, 1.0f}; // Deep dark plum-black
    r.hair_tip    = {0.440f, 0.072f, 0.220f, 1.0f}; // Crimson-violet inner undertones
    r.iris_top    = {0.380f, 0.042f, 0.240f};       // Deep hypnotic plum-magenta canopy
    r.iris_mid    = {0.920f, 0.140f, 0.500f};       // Vivid glowing magenta-pink
    r.iris_glow   = {1.000f, 0.640f, 0.880f};       // Luminous rose-magenta crescent glow
    r.brow_color  = {0.180f, 0.110f, 0.210f};
    r.blush_color = {0.940f, 0.420f, 0.600f};
    r.lip_color   = {0.660f, 0.110f, 0.280f};       // Deep plum-rose lip tint
    return r;
}

namespace detail {

inline constexpr Vec4 kMoonSkin{0.968f, 0.908f, 0.922f, 1.0f};
inline constexpr Vec4 kObsidian{0.078f, 0.064f, 0.098f, 1.0f};
inline constexpr Vec4 kObsidianDeep{0.045f, 0.036f, 0.062f, 1.0f};
inline constexpr Vec4 kWine{0.460f, 0.055f, 0.135f, 1.0f};
inline constexpr Vec4 kWineBright{0.660f, 0.075f, 0.175f, 1.0f};
inline constexpr Vec4 kGold{0.920f, 0.740f, 0.300f, 1.0f};
inline constexpr Vec4 kGoldHi{0.990f, 0.890f, 0.540f, 1.0f};
inline constexpr Vec4 kRubyGem{0.900f, 0.080f, 0.220f, 1.0f};
inline constexpr Vec4 kStocking{0.070f, 0.055f, 0.092f, 1.0f};
inline constexpr Vec4 kHornRoot{0.100f, 0.062f, 0.110f, 1.0f};
inline constexpr Vec4 kHornTip{0.560f, 0.075f, 0.165f, 1.0f};
inline constexpr Vec4 kWingBone{0.085f, 0.058f, 0.102f, 1.0f};
inline constexpr Vec4 kHairRoot{0.105f, 0.072f, 0.145f, 1.0f};
inline constexpr Vec4 kHairTip{0.420f, 0.065f, 0.165f, 1.0f};

inline constexpr float kChSatin    = 3.92f;
inline constexpr float kChTulle    = 4.75f;
inline constexpr float kChMetal    = 6.00f;
inline constexpr float kChStocking = 7.00f;

[[nodiscard]] inline bool is_gold_color(Vec4 c) noexcept {
    return (c.x > 0.82f && c.y > 0.62f && c.z < 0.58f);
}

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

// Sample outermost radial distance from parameterized spine to torso/bust/glute SDF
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
    for (int it = 0; it < 4; ++it) {
        const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * r, y, sz + ct * r}, gp);
        if (d >= offset - 0.0003f) break;
        r += (offset + 0.0004f - d) * 1.12f;
    }
    return {sx + st * r, y, sz + ct * r};
}

// Smooth swept tube along arbitrary 3D polyline with parallel-transport frame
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

// Body-conforming crisp double-sided cloth shell with exact SDF cutout clipping!
// Clips base SDF triangles cleanly against `keep_sdf(p) <= 0` so diamond chest keyhole,
// deep diamond open-back around wing roots & side-waist cutouts have razor-clean curves
// and raised physical thickness + zero cloth clipping into wing roots!
template <typename CutoutSdfFn, typename TrimColFn>
inline void append_cutout_bodice_shell(
    MeshData& m,
    const MeshData& base,
    const bunny_sdf::CharacterGeomParams& gp,
    float y_lo, float y_hi,
    float offset, float thick,
    CutoutSdfFn&& cutout_sdf,
    TrimColFn&& trim_col_fn,
    Vec2 uv_out, Vec2 uv_in)
{
    auto eval_col = [&](Vec3 p, float d_edge) noexcept -> Vec4 {
        return trim_col_fn(p, d_edge);
    };
    auto make_v = [&](Vec3 pos, Vec3 nrm, float d_edge, bool inner) noexcept -> rhi::Vertex3D {
        const Vec3 n = normalize_safe(nrm, {0.0f, 0.0f, 1.0f});
        const Vec4 col = eval_col(pos, d_edge);
        const Vec2 uv_use = is_gold_color(col) ? Vec2{kChMetal, 0.88f} : (inner ? uv_in : uv_out);
        if (inner) {
            return {pos + n * std::fmax(0.0008f, offset - thick), n * -1.0f, darken(col, 0.72f), uv_use};
        }
        return {pos + n * offset, n, col, uv_use};
    };
    auto interp_edge = [&](const rhi::Vertex3D& va, float da, const rhi::Vertex3D& vb, float db, bool inner) noexcept -> rhi::Vertex3D {
        float t0 = 0.0f, t1 = 1.0f, f0 = da;
        for (int it = 0; it < 6; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const float fm = cutout_sdf(lerp_v3(va.pos, vb.pos, tm));
            if ((fm <= 0.0f) == (f0 <= 0.0f)) { t0 = tm; f0 = fm; }
            else { t1 = tm; }
        }
        const float t = (std::fabs(db - da) > 1e-7f) ? (0.5f * (t0 + t1)) : 0.5f;
        Vec3 pos = lerp_v3(va.pos, vb.pos, t);
        Vec3 nrm = normalize_safe(lerp_v3(va.normal, vb.normal, t), va.normal);
        const float f = bunny_sdf::evaluate_torso_shell_sdf(pos, gp);
        const Vec3 g = bunny_sdf::evaluate_torso_shell_grad(pos, gp);
        const float g2 = dot(g, g);
        if (g2 > 1e-8f) {
            pos = pos - g * clamp_val(f / g2, -0.005f, 0.005f);
            nrm = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(pos, gp), nrm);
        }
        return make_v(pos, nrm, 0.0f, inner);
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
    auto push_gold_rim = [&](const rhi::Vertex3D& ea_o, const rhi::Vertex3D& eb_o,
                             const rhi::Vertex3D& ea_i, const rhi::Vertex3D& eb_i) {
        const Vec3 edge_dir = eb_o.pos - ea_o.pos;
        const Vec3 depth_dir = ea_i.pos - ea_o.pos;
        const Vec3 rn = normalize_safe(cross(edge_dir, depth_dir), ea_o.normal);
        const uint32_t b = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({ea_o.pos, rn, kGold, {kChMetal, 0.90f}});
        m.vertices.push_back({eb_o.pos, rn, kGold, {kChMetal, 0.90f}});
        m.vertices.push_back({eb_i.pos, rn, kGold, {kChMetal, 0.90f}});
        m.vertices.push_back({ea_i.pos, rn, kGold, {kChMetal, 0.90f}});
        m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
        m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
    };

    const std::size_t ic = base.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const auto& v0 = base.vertices[base.indices[k + 0u]];
        const auto& v1 = base.vertices[base.indices[k + 1u]];
        const auto& v2 = base.vertices[base.indices[k + 2u]];
        if (v0.uv.x < 0.5f || v0.uv.x > 1.5f || v0.uv.y > 0.45f) continue;
        if (v1.uv.x < 0.5f || v1.uv.x > 1.5f || v1.uv.y > 0.45f) continue;
        if (v2.uv.x < 0.5f || v2.uv.x > 1.5f || v2.uv.y > 0.45f) continue;
        const float ymax = std::fmax(v0.pos.y, std::fmax(v1.pos.y, v2.pos.y));
        const float ymin = std::fmin(v0.pos.y, std::fmin(v1.pos.y, v2.pos.y));
        if (ymax < y_lo || ymin > y_hi) continue;

        const float d[3] = {cutout_sdf(v0.pos), cutout_sdf(v1.pos), cutout_sdf(v2.pos)};
        const bool in[3] = {d[0] <= 0.0f, d[1] <= 0.0f, d[2] <= 0.0f};
        const int cnt = (in[0] ? 1 : 0) + (in[1] ? 1 : 0) + (in[2] ? 1 : 0);
        if (cnt == 0) continue;

        const rhi::Vertex3D* vs[3] = {&v0, &v1, &v2};
        if (cnt == 3) {
            push_double_tri(
                make_v(v0.pos, v0.normal, d[0], false), make_v(v1.pos, v1.normal, d[1], false), make_v(v2.pos, v2.normal, d[2], false),
                make_v(v0.pos, v0.normal, d[0], true),  make_v(v1.pos, v1.normal, d[1], true),  make_v(v2.pos, v2.normal, d[2], true));
        } else if (cnt == 1) {
            int i0 = in[0] ? 0 : (in[1] ? 1 : 2);
            int i1 = (i0 + 1) % 3, i2 = (i0 + 2) % 3;
            auto a_o = make_v(vs[i0]->pos, vs[i0]->normal, d[i0], false);
            auto b_o = interp_edge(*vs[i0], d[i0], *vs[i1], d[i1], false);
            auto c_o = interp_edge(*vs[i0], d[i0], *vs[i2], d[i2], false);
            auto a_i = make_v(vs[i0]->pos, vs[i0]->normal, d[i0], true);
            auto b_i = interp_edge(*vs[i0], d[i0], *vs[i1], d[i1], true);
            auto c_i = interp_edge(*vs[i0], d[i0], *vs[i2], d[i2], true);
            push_double_tri(a_o, b_o, c_o, a_i, b_i, c_i);
            push_gold_rim(b_o, c_o, b_i, c_i);
        } else {
            int o0 = !in[0] ? 0 : (!in[1] ? 1 : 2);
            int i1 = (o0 + 1) % 3, i2 = (o0 + 2) % 3;
            auto a_o = make_v(vs[i1]->pos, vs[i1]->normal, d[i1], false);
            auto b_o = make_v(vs[i2]->pos, vs[i2]->normal, d[i2], false);
            auto c_o = interp_edge(*vs[i2], d[i2], *vs[o0], d[o0], false);
            auto e_o = interp_edge(*vs[i1], d[i1], *vs[o0], d[o0], false);
            auto a_i = make_v(vs[i1]->pos, vs[i1]->normal, d[i1], true);
            auto b_i = make_v(vs[i2]->pos, vs[i2]->normal, d[i2], true);
            auto c_i = interp_edge(*vs[i2], d[i2], *vs[o0], d[o0], true);
            auto e_i = interp_edge(*vs[i1], d[i1], *vs[o0], d[o0], true);
            push_double_tri(a_o, b_o, c_o, a_i, b_i, c_i);
            push_double_tri(a_o, c_o, e_o, a_i, c_i, e_i);
            push_gold_rim(c_o, e_o, c_i, e_i);
        }
    }
}

// =============================================================================
// 1. Cutout Gothic-Supernatural Bodice + Halter Choker + Diamond Keyhole +
//    Deep Diamond Open-Back (Bare Wing Roots!) + Gold Spine Chain & Straps
// =============================================================================
inline void append_succubus_bodice_and_cutouts(
    MeshData& m, const MeshData& base,
    const bunny_sdf::CharacterGeomParams& gp, const SuccubusCustomParams& sp,
    float waist_belt_ov = 0.0f, float side_strap_ov = 0.0f)
{
    const float thick = clamp_val(sp.cloth_thickness, 0.0010f, 0.025f);
    const float off   = std::fmax(0.0046f, thick + 0.0014f);

    // Signed distance for the sculpted bodice (`<= 0` = keep cloth, `> 0` = bare cutout window!)
    auto bodice_cutout_sdf = [&](Vec3 p) noexcept -> float {
        const float y = p.y;
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        const float lx = p.x - sx;
        const float lz = p.z - sz;
        const float ax = std::fabs(lx);
        const float th = std::atan2(lx, lz + 1e-6f);
        const float ath = std::fabs(th); // 0 = front center, pi = back center

        // Outer vertical envelope: waist cinch (0.945) to halter neckline (1.365)
        float d_env = std::fmax(0.948f - y, y - 1.365f);

        // Front halter neckline tapers diagonally up from outer bust toward neck choker
        if (lz >= -0.02f) {
            const float halter_max_x = lerp_f(0.148f, 0.044f, bunny_sdf::smoothstep_f(1.235f, 1.362f, y));
            d_env = std::fmax(d_env, ax - halter_max_x);
        }

        // 1. FRONT DIAMOND CHEST KEYHOLE CUTOUT (over sternum cleavage y in [1.145, 1.315]!)
        if (lz > 0.015f) {
            const float dy_k = std::fabs(y - 1.232f) / 0.078f;
            const float dx_k = ax / 0.044f;
            const float d_keyhole = 1.0f - (dx_k + dy_k); // > 0 inside diamond cutout!
            d_env = std::fmax(d_env, d_keyhole * 0.042f);
        }

        // 2. DEEP DIAMOND OPEN-BACK CUTOUT (frames bare upper back around bat-wing roots x=+-0.052, y=1.245!)
        //    Entire upper/mid back is wide bare diamond from y = 1.005 up to y = 1.365 so wings emerge from pure skin!
        if (lz < 0.010f) {
            const float dy_b = std::fabs(y - 1.215f) / 0.195f;
            const float dx_b = ax / 0.118f;
            const float d_back_diamond = 1.0f - (dx_b * 0.86f + dy_b * 0.92f);
            d_env = std::fmax(d_env, d_back_diamond * 0.095f);
            // Also expose bare shoulder blades cleanly above y = 1.245 on the back
            if (y > 1.255f && ath > 1.55f) {
                d_env = std::fmax(d_env, (y - 1.255f) * 0.8f);
            }
        }

        // 3. SYMMETRICAL SIDE-WAIST CUTOUTS (bare flanks y in [0.978, 1.115], |theta| in [0.90, 2.24]!)
        {
            const float dy_w = std::fabs(y - 1.046f) / 0.068f;
            const float dth_w = std::fabs(ath - 1.57f) / 0.66f;
            const float d_side_cut = 1.0f - (dy_w * dy_w + dth_w * dth_w);
            d_env = std::fmax(d_env, d_side_cut * 0.055f);
        }

        return d_env;
    };

    auto bodice_col = [&](Vec3 p, float d_edge) noexcept -> Vec4 {
        // Crisp dark-lace / gold edge piping + layered crimson satin corset bodice paneling!
        if (d_edge > -0.0042f) return kGold;
        const float sx = bunny_sdf::spine_x_for(p.y, gp);
        const float ax = std::fabs(p.x - sx);
        if (p.z > -0.005f && p.y > 0.968f && p.y < 1.265f && ax < 0.108f) {
            return (ax < 0.032f && p.y < 1.145f) ? kObsidianDeep : kWine;
        }
        return kObsidian;
    };

    append_cutout_bodice_shell(
        m, base, gp, 0.935f, 1.375f, off, thick,
        bodice_cutout_sdf, bodice_col,
        {kChSatin, 0.72f}, {kChSatin, 0.28f});

    // --- 1b. Sculpted Halter Choker + Crimson Ruby-Gold Teardrop Pendant ---
    {
        const float y_chk = 1.388f;
        const float sx = bunny_sdf::spine_x_for(y_chk, gp);
        const float sz = bunny_sdf::spine_z_for(y_chk, gp);
        std::vector<Vec3> ring_c, ring_t, ring_b;
        static constexpr int kN = 36;
        for (int i = 0; i <= kN; ++i) {
            const float th = kTwoPi * (static_cast<float>(i) / static_cast<float>(kN));
            const Vec3 p = sample_torso_pt(th, y_chk, 0.0042f, gp);
            ring_c.push_back(p);
            ring_t.push_back({p.x, p.y + 0.010f, p.z});
            ring_b.push_back({p.x, p.y - 0.010f, p.z});
        }
        append_tube(m, ring_c, std::vector<float>(ring_c.size(), 0.0085f), 8, kObsidianDeep, kObsidianDeep, {kChSatin, 0.65f}, false, false);
        append_tube(m, ring_t, std::vector<float>(ring_t.size(), 0.0022f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);
        append_tube(m, ring_b, std::vector<float>(ring_b.size(), 0.0022f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);

        // Ruby teardrop pendant hanging right above the diamond chest keyhole!
        const Vec3 p_front = sample_torso_pt(0.0f, 1.372f, 0.0075f, gp);
        const std::size_t sp0 = m.vertices.size();
        m.add_ellipsoid(p_front, {0.011f, 0.014f, 0.006f}, 6, 10, kGold);
        for (std::size_t i = sp0; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
        const std::size_t sp1 = m.vertices.size();
        m.add_ellipsoid(p_front + Vec3{0.0f, -0.001f, 0.004f}, {0.0065f, 0.0095f, 0.0045f}, 5, 8, kRubyGem);
        m.add_ellipsoid(p_front + Vec3{0.0f, -0.022f, 0.003f}, {0.0050f, 0.0085f, 0.0045f}, 5, 8, kRubyGem);
        bunny_sdf::tag_accessory_range(m, sp1, 0.92f);

        // Crisp 3D Gold Halter Neck Straps bridging choker to upper bust keyhole corners
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> hpts;
            for (int i = 0; i <= 10; ++i) {
                const float t = static_cast<float>(i) / 10.0f;
                const float y = lerp_f(1.380f, 1.312f, t);
                const float th = sgn * lerp_f(0.42f, 0.34f, t);
                hpts.push_back(sample_torso_pt(th, y, off + 0.0022f, gp));
            }
            append_tube(m, hpts, std::vector<float>(hpts.size(), 0.0038f), 6, kObsidian, kObsidian, {kChSatin, 0.78f});
        }
        // Delicate off-shoulder black lace sleeve straps draping gracefully over upper arms!
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> lace_strap;
            for (int i = 0; i <= 10; ++i) {
                const float t = static_cast<float>(i) / 10.0f;
                const float y = lerp_f(1.242f, 1.218f, std::sin(t * kPi));
                const float x = sgn * lerp_f(0.118f, 0.178f, std::sin(t * kPi * 0.5f));
                const float z = lerp_f(0.056f, -0.056f, t);
                Vec3 pt{bunny_sdf::spine_x_for(y, gp) + x, y, bunny_sdf::spine_z_for(y, gp) + z};
                const float d = bunny_sdf::evaluate_body_sdf(pt, gp);
                if (d < 0.006f) {
                    const Vec3 g = normalize_safe(bunny_sdf::evaluate_body_grad(pt, gp), {sgn, 0.0f, z});
                    pt = pt + g * (0.007f - d);
                }
                lace_strap.push_back(pt);
            }
            append_tube(m, lace_strap, std::vector<float>(lace_strap.size(), 0.0055f), 6,
                        kObsidianDeep, kObsidianDeep, {kChSatin, 0.72f});
        }
        (void)sx; (void)sz;
    }

    // --- 1c. Symmetrical Side-Waist Crossed X-Straps + Gold Clasp Rings ---
    const float strap_off = off + 0.0018f - std::fmax(0.0f, side_strap_ov);
    for (float sgn : {-1.0f, 1.0f}) {
        const float th0 = sgn * 0.92f;
        const float th1 = sgn * 2.22f;
        for (int diag = 0; diag < 2; ++diag) {
            std::vector<Vec3> pts;
            for (int i = 0; i <= 12; ++i) {
                const float t = static_cast<float>(i) / 12.0f;
                const float th = lerp_f(th0, th1, t);
                const float y = (diag == 0) ? lerp_f(1.098f, 0.992f, t) : lerp_f(0.992f, 1.098f, t);
                pts.push_back(sample_torso_pt(th, y, strap_off, gp));
            }
            const Vec4 scol = (diag == 0) ? kObsidian : kWine;
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0034f), 6, scol, scol, {kChSatin, 0.80f});
        }
        // Central gold clasp ring at X intersection
        const Vec3 mid = sample_torso_pt(sgn * 1.57f, 1.045f, strap_off + 0.0020f, gp);
        const std::size_t sr = m.vertices.size();
        m.add_ellipsoid(mid, {0.0065f, 0.0075f, 0.0065f}, 5, 8, kGold);
        for (std::size_t i = sr; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.92f};
        const std::size_t sr2 = m.vertices.size();
        m.add_ellipsoid(mid + Vec3{sgn * 0.003f, 0.0f, 0.0f}, {0.0032f, 0.0040f, 0.0032f}, 4, 6, kRubyGem);
        bunny_sdf::tag_accessory_range(m, sr2, 0.90f);
    }

    // --- 1d. Hanging Gold Spine Chain + Crimson Gem Drop in Bare Open-Back! ---
    {
        std::vector<Vec3> chain_pts;
        static constexpr int kCSegs = 18;
        for (int i = 0; i <= kCSegs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kCSegs);
            const float y = lerp_f(1.380f, 1.135f, t);
            chain_pts.push_back(sample_torso_pt(kPi, y, 0.0040f + 0.0020f * std::sin(t * kPi), gp));
        }
        append_tube(m, chain_pts, std::vector<float>(chain_pts.size(), 0.0016f), 6, kGold, kGoldHi, {kChMetal, 0.94f});
        // Small beaded chain accents + dangling crimson spine gem at bottom of chain!
        const std::size_t sg = m.vertices.size();
        for (int k : {4, 9, 14}) {
            m.add_ellipsoid(chain_pts[static_cast<std::size_t>(k)], {0.0032f, 0.0032f, 0.0032f}, 4, 6, kGoldHi);
        }
        const Vec3 tip = chain_pts.back();
        m.add_ellipsoid(tip, {0.0082f, 0.0125f, 0.0055f}, 6, 8, kGold);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
        const std::size_t sg2 = m.vertices.size();
        m.add_ellipsoid(tip + Vec3{0.0f, -0.001f, -0.0032f}, {0.0052f, 0.0088f, 0.0042f}, 5, 8, kRubyGem);
        bunny_sdf::tag_accessory_range(m, sg2, 0.94f);
    }

    // --- 1e. Crisscrossed Dark-Wine / Gold Straps Across Lower-Back Cutout (y in [1.00, 1.13]) ---
    for (int row = 0; row < 2; ++row) {
        const float y_lo_s = (row == 0) ? 1.012f : 1.066f;
        const float y_hi_s = (row == 0) ? 1.066f : 1.122f;
        const float th_span = (row == 0) ? 0.42f : 0.56f;
        for (int diag = 0; diag < 2; ++diag) {
            std::vector<Vec3> pts;
            for (int i = 0; i <= 10; ++i) {
                const float t = static_cast<float>(i) / 10.0f;
                const float th = kPi + lerp_f(-th_span, th_span, t);
                const float y  = (diag == 0) ? lerp_f(y_lo_s, y_hi_s, t) : lerp_f(y_hi_s, y_lo_s, t);
                pts.push_back(sample_torso_pt(th, y, off + 0.0015f, gp));
            }
            const Vec4 scol = (diag == 0) ? kWineBright : kGold;
            append_tube(m, pts, std::vector<float>(pts.size(), (diag == 0) ? 0.0032f : 0.0020f), 6,
                        scol, scol, (diag == 0) ? Vec2{kChSatin, 0.80f} : Vec2{kChMetal, 0.92f});
        }
    }

    // --- 1f. Sculpted Gothic Corset Belt Band at Waist (y in [0.942, 0.988]) ---
    {
        const float belt_off = off + 0.0040f - std::fmax(0.0f, waist_belt_ov);
        std::vector<Vec3> b_mid, b_top, b_bot;
        static constexpr int kBS = 48;
        for (int i = 0; i <= kBS; ++i) {
            const float th = kTwoPi * (static_cast<float>(i) / static_cast<float>(kBS));
            const float v_dip = -0.018f * std::fmax(0.0f, std::cos(th)); // Gothic V-dip at front!
            b_mid.push_back(sample_torso_pt(th, 0.968f + v_dip, belt_off, gp));
            b_top.push_back(sample_torso_pt(th, 0.986f + v_dip * 0.7f, belt_off + 0.0006f, gp));
            b_bot.push_back(sample_torso_pt(th, 0.950f + v_dip, belt_off + 0.0006f, gp));
        }
        append_tube(m, b_mid, std::vector<float>(b_mid.size(), 0.0125f), 8, kObsidianDeep, kObsidianDeep, {kChSatin, 0.74f}, false, false);
        append_tube(m, b_top, std::vector<float>(b_top.size(), 0.0024f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);
        append_tube(m, b_bot, std::vector<float>(b_bot.size(), 0.0024f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);

        // Front gothic crest clasp at V-dip
        const Vec3 fc = sample_torso_pt(0.0f, 0.950f, off + 0.014f, gp);
        const std::size_t sf = m.vertices.size();
        m.add_ellipsoid(fc, {0.016f, 0.020f, 0.007f}, 6, 10, kGold);
        for (std::size_t i = sf; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
        const std::size_t sf2 = m.vertices.size();
        m.add_ellipsoid(fc + Vec3{0.0f, 0.0f, 0.005f}, {0.0085f, 0.012f, 0.005f}, 5, 8, kRubyGem);
        bunny_sdf::tag_accessory_range(m, sf2, 0.92f);
    }
}

// =============================================================================
// 2. Fitted High-Slit Satin Underskirt (`CHANNEL F1`) + Sculpted 3D Thigh-High
//    Stockings & Ornate 3D Top Cuffs + Slender Garter Straps (ZERO Jagged Paint!)
// =============================================================================
inline void append_underskirt_stockings_and_boots(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const SuccubusCustomParams& sp,
    float cuff_groove_inset = 0.0f)
{
    const float thick = clamp_val(sp.cloth_thickness, 0.0010f, 0.025f);
    const float sk_len = clamp_val(sp.dress_length, 0.10f, 1.15f);
    const float sk_w   = clamp_val(sp.dress_width, 0.40f, 2.40f);

    // --- 2a. Fitted High-Slit Front & Back Satin Skirt Panels (`CHANNEL F1` + Gold Hem Trim) ---
    {
        const float y_top = 0.962f;
        const float y_bot = std::fmax(0.06f, y_top - sk_len);
        const float half_span_f = clamp_val(0.68f * sk_w, 0.30f, 1.25f);
        const float half_span_b = clamp_val(0.92f * sk_w, 0.36f, 1.38f);
        static constexpr int kSU = 24;
        static constexpr int kSV = 16;

        auto emit_slit_panel = [&](bool is_back, float h_span) {
            std::vector<Vec3> P(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
            std::vector<Vec3> N(P.size());
            auto at = [](int iu, int iv) noexcept -> std::size_t {
                return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kSU + 1) + static_cast<std::size_t>(iu);
            };
            std::array<float, kSU + 1> prev_r{};
            prev_r.fill(0.0f);

            for (int iv = 0; iv <= kSV; ++iv) {
                const float vd = static_cast<float>(iv) / static_cast<float>(kSV); // 0=top, 1=bottom
                const float y = lerp_f(y_top, y_bot, vd);
                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);
                // Elegant tapered gothic point hem in front, gentle flare downward
                const float center_drop_flare = 0.018f * vd * sk_w;

                for (int iu = 0; iu <= kSU; ++iu) {
                    const float u = static_cast<float>(iu) / static_cast<float>(kSU);
                    const float us = is_back ? (1.0f - 2.0f * u) : (2.0f * u - 1.0f);
                    // High side-slit curve: narrows slightly at bottom so bare outer thighs + garters gleam!
                    const float slit_taper = is_back ? lerp_f(1.0f, 0.94f, vd) : lerp_f(1.0f, 0.72f, vd * vd);
                    const float a = us * h_span * slit_taper;
                    const float th = is_back ? (kPi - a) : a;
                    float r = sample_torso_r(th, y, gp) + 0.0115f + center_drop_flare;
                    for (int it = 0; it < 3; ++it) {
                        const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + std::sin(th) * r, y, sz + std::cos(th) * r}, gp);
                        if (d >= 0.0105f) break;
                        r += (0.0112f - d);
                    }
                    if (iv > 0 && r < prev_r[static_cast<std::size_t>(iu)] + 0.0012f) {
                        r = prev_r[static_cast<std::size_t>(iu)] + 0.0012f;
                    }
                    prev_r[static_cast<std::size_t>(iu)] = r;
                    const float v_pt = (!is_back) ? (-0.042f * (1.0f - us * us) * vd) : 0.0f;
                    P[at(iu, iv)] = {sx + std::sin(th) * r, std::fmax(0.04f, y + v_pt), sz + std::cos(th) * r};
                }
            }
            for (int iv = 0; iv <= kSV; ++iv) {
                for (int iu = 0; iu <= kSU; ++iu) {
                    const int ium = std::max(0, iu - 1), iup = std::min(kSU, iu + 1);
                    const int ivm = std::max(0, iv - 1), ivp = std::min(kSV, iv + 1);
                    const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                    const Vec3 dv = normalize_safe(P[at(iu, ivm)] - P[at(iu, ivp)], {0.0f, 1.0f, 0.0f});
                    N[at(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, is_back ? -1.0f : 1.0f});
                }
            }
            for (int iv = 0; iv < kSV; ++iv) {
                for (int iu = 0; iu < kSU; ++iu) {
                    const bool is_gold_hem = (iv == kSV - 1) || (iu == 0) || (iu == kSU - 1);
                    const bool is_wine_stripe = (!is_gold_hem) && ((iv == kSV - 2) || (iu == 1) || (iu == kSU - 2));
                    const Vec4 c_out = is_gold_hem ? kGold : (is_wine_stripe ? kWine : kObsidian);
                    const Vec4 c_in  = darken(is_gold_hem ? kGold : kWine, 0.72f);
                    const Vec2 uv_o  = is_gold_hem ? Vec2{kChMetal, 0.90f} : Vec2{kChSatin, 0.76f};

                    const std::size_t i00 = at(iu, iv + 1), i10 = at(iu + 1, iv + 1);
                    const std::size_t i01 = at(iu, iv),     i11 = at(iu + 1, iv);

                    const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({P[i00], N[i00], c_out, uv_o});
                    m.vertices.push_back({P[i10], N[i10], c_out, uv_o});
                    m.vertices.push_back({P[i11], N[i11], c_out, uv_o});
                    m.vertices.push_back({P[i01], N[i01], c_out, uv_o});
                    m.indices.push_back(ob + 0u); m.indices.push_back(ob + 1u); m.indices.push_back(ob + 2u);
                    m.indices.push_back(ob + 0u); m.indices.push_back(ob + 2u); m.indices.push_back(ob + 3u);

                    const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({P[i00] - N[i00] * thick, N[i00] * -1.0f, c_in, {kChSatin, 0.30f}});
                    m.vertices.push_back({P[i10] - N[i10] * thick, N[i10] * -1.0f, c_in, {kChSatin, 0.30f}});
                    m.vertices.push_back({P[i11] - N[i11] * thick, N[i11] * -1.0f, c_in, {kChSatin, 0.30f}});
                    m.vertices.push_back({P[i01] - N[i01] * thick, N[i01] * -1.0f, c_in, {kChSatin, 0.30f}});
                    m.indices.push_back(ib + 0u); m.indices.push_back(ib + 2u); m.indices.push_back(ib + 1u);
                    m.indices.push_back(ib + 0u); m.indices.push_back(ib + 3u); m.indices.push_back(ib + 2u);
                }
            }
        };
        emit_slit_panel(false, half_span_f);
        emit_slit_panel(true,  half_span_b);
    }

    // --- 2b. Smooth Sculpted 3D Thigh-High Stockings + Ornate 3D Top Cuffs + Slender Garter Straps! ---
    //     Pure parametric leg-spline lofting -> razor-clean upper cuff, ZERO jagged vertex-paint edges!
    const float cuff_t[2] = {0.26f, 0.28f}; // Mid-upper thigh (y ~ 0.65..0.67 m)
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        const float sgn = is_right ? 1.0f : -1.0f;
        static constexpr int kLRings = 18;
        static constexpr int kLSegs  = 24;
        const float t_top = cuff_t[side];
        const float t_bot = 0.94f; // Meets gothic ankle boot cleanly!

        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kLRings; ++r) {
            const float u = static_cast<float>(r) / static_cast<float>(kLRings);
            const float t_leg = lerp_f(t_top, t_bot, u);
            Vec3 c{}; float rx = 0.05f, rz = 0.05f;
            bunny_sdf::sample_leg_spline(is_right, t_leg, c, rx, rz, gp);
            const float shell_off = (r == 0) ? (0.0040f - cuff_groove_inset * 0.65f) : (0.0022f - cuff_groove_inset * 0.25f * std::fmax(0.0f, 1.0f - u * 4.0f));
            const Vec4 col = (r <= 1) ? kObsidianDeep : kStocking;
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 pos{c.x + ca * (rx + shell_off), c.y, c.z + sa * (rz + shell_off)};
                const Vec3 nrm = normalize_safe({ca / std::fmax(rx, 0.01f), 0.0f, sa / std::fmax(rz, 0.01f)}, {ca, 0.0f, sa});
                m.vertices.push_back({pos, nrm, col, {kChStocking, 0.68f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kLSegs + 1);
        for (int r = 0; r < kLRings; ++r) {
            for (int s = 0; s < kLSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }

        // Sculpted 3D Ornate Stocking Top Cuff + Gold Trim Ring + Crimson Clasp!
        // Hugs tightly into the compressed thigh groove so plush skin bulges visibly over the top rim!
        Vec3 c_cuff{}; float rx_c = 0.07f, rz_c = 0.07f;
        bunny_sdf::sample_leg_spline(is_right, t_top, c_cuff, rx_c, rz_c, gp);
        const float cuff_cinch = cuff_groove_inset * 0.72f;
        std::vector<Vec3> cuff_band, cuff_gold_t, cuff_gold_b;
        for (int s = 0; s <= kLSegs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
            const float ca = std::cos(ang), sa = std::sin(ang);
            const float sc_wave = 0.0040f * std::sin(ang * 8.0f);
            cuff_band.push_back({c_cuff.x + ca * (rx_c + 0.0042f - cuff_cinch), c_cuff.y + 0.002f, c_cuff.z + sa * (rz_c + 0.0042f - cuff_cinch)});
            cuff_gold_t.push_back({c_cuff.x + ca * (rx_c + 0.0052f - cuff_cinch), c_cuff.y + 0.011f + sc_wave, c_cuff.z + sa * (rz_c + 0.0052f - cuff_cinch)});
            cuff_gold_b.push_back({c_cuff.x + ca * (rx_c + 0.0048f - cuff_cinch), c_cuff.y - 0.008f, c_cuff.z + sa * (rz_c + 0.0048f - cuff_cinch)});
        }
        append_tube(m, cuff_band,   std::vector<float>(cuff_band.size(),   0.0085f), 8, kWine, kWine, {kChSatin, 0.80f}, false, false);
        append_tube(m, cuff_gold_t, std::vector<float>(cuff_gold_t.size(), 0.0022f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);
        append_tube(m, cuff_gold_b, std::vector<float>(cuff_gold_b.size(), 0.0020f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);

        // Slender Garter Straps (outer-front & outer-back) rising cleanly from cuff to waist belt!
        for (float z_bias : {0.55f, -0.55f}) {
            const float ang_g = std::atan2(z_bias, sgn * 0.85f);
            const Vec3 p_bot{c_cuff.x + std::cos(ang_g) * (rx_c + 0.0060f), c_cuff.y + 0.010f,
                             c_cuff.z + std::sin(ang_g) * (rz_c + 0.0060f)};
            const float th_top = sgn * (z_bias > 0.0f ? 0.88f : 2.26f);
            const Vec3 p_top = sample_torso_pt(th_top, 0.942f, 0.0060f, gp);
            std::vector<Vec3> gpts;
            for (int k = 0; k <= 8; ++k) {
                const float tk = static_cast<float>(k) / 8.0f;
                Vec3 pt = lerp_v3(p_bot, p_top, tk);
                const float d = bunny_sdf::evaluate_torso_shell_sdf(pt, gp);
                if (d < 0.0045f) {
                    const Vec3 gr = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(pt, gp), {sgn, 0.0f, z_bias});
                    pt = pt + gr * (0.0052f - d);
                }
                gpts.push_back(pt);
            }
            append_tube(m, gpts, std::vector<float>(gpts.size(), 0.0024f), 6, kObsidianDeep, kObsidianDeep, {kChSatin, 0.78f});
            const std::size_t sc = m.vertices.size();
            m.add_ellipsoid(p_bot, {0.0052f, 0.0065f, 0.0045f}, 4, 6, kGold);
            for (std::size_t i = sc; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.92f};
        }
    }
}

// Grounded Obsidian & Gold Gothic Heeled Ankle Boots (grounded cleanly at y = 0.0 m!)
inline void append_succubus_boots(MeshData& m, const bunny_sdf::CharacterGeomParams& gp) {
    const std::size_t s0 = m.vertices.size();
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.03f, arz = 0.03f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const float y_ank = 0.088f;
        const Vec3 base{ac.x, 0.0f, ac.z};
        const float yaw = is_right ? 0.10f : -0.06f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {base.x + l.x * cy + l.z * sy, base.y + l.y, base.z - l.x * sy + l.z * cy};
        };

        // Sleek obsidian stiletto boot shaft, vamp, pointed toe & crimson sole!
        m.add_tapered_limb(tf({0.0f, 0.068f, -0.006f}), tf({0.0f, y_ank + 0.055f, -0.006f}),
                           arx + 0.0055f, arx + 0.0075f, 14, kObsidianDeep, true);
        m.add_tapered_limb(tf({0.0f, 0.054f, 0.012f}), tf({0.0f, 0.019f, 0.112f}),
                           0.033f, 0.017f, 12, kObsidianDeep, true);
        m.add_ellipsoid(tf({0.0f, 0.016f, 0.118f}), {0.018f, 0.014f, 0.026f}, 6, 10, kObsidianDeep, 0.0f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.006f, 0.082f}), {0.028f, 0.006f, 0.054f}, 5, 8, kWine, 0.0f, yaw, 0.0f);
        // Sculpted gold-tipped stiletto heel resting cleanly at y = 0.0 m
        m.add_tapered_limb(tf({0.0f, 0.066f, -0.022f}), tf({0.0f, 0.005f, -0.030f}),
                           0.0105f, 0.0052f, 8, kObsidianDeep, true);
        m.add_ellipsoid(tf({0.0f, 0.004f, -0.030f}), {0.0058f, 0.004f, 0.0058f}, 4, 6, kGold);
        // Gold gothic ankle strap & crimson buckle
        m.add_tapered_limb(tf({0.0f, y_ank + 0.050f, -0.006f}), tf({0.0f, y_ank + 0.058f, -0.006f}),
                           arx + 0.0090f, arx + 0.0090f, 14, kGold, true);
    }
    bunny_sdf::tag_accessory_range(m, s0, 0.86f);
}

// =============================================================================
// 3. Dedicated Curved-Spline Arms, Upper-Arm Crossed Bands, Curved-Spline
//    Fingerless Sleeves w/ Diamond Forearm Cutouts & V-Pointed Hand Cuffs,
//    plus Articulated 5-Finger Hands! (Legacy SDF Tray Arms Stripped!)
// =============================================================================
inline void append_succubus_arms_sleeves_and_hands(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;

    struct AKey { Vec3 c; float r; };
    // Poised, symmetric alluring supernatural stance (gently draped outward, zero tray-holding angle!)
    const std::array<AKey, 6> kBaseL = {{
        {{-0.154f, 1.306f, -0.006f}, 0.0335f},
        {{-0.174f, 1.260f, -0.008f}, 0.0305f},
        {{-0.198f, 1.196f, -0.006f}, 0.0272f},
        {{-0.218f, 1.106f,  0.006f}, 0.0242f},
        {{-0.212f, 1.022f,  0.032f}, 0.0218f},
        {{-0.196f, 0.946f,  0.062f}, 0.0178f}
    }};
    const std::array<AKey, 6> kBaseR = {{
        {{ 0.154f, 1.306f, -0.006f}, 0.0335f},
        {{ 0.174f, 1.260f, -0.008f}, 0.0305f},
        {{ 0.198f, 1.196f, -0.006f}, 0.0272f},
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
    static constexpr int kRings = 26;

    for (int side = 0; side < 2; ++side) {
        const float sgn = (side == 0) ? -1.0f : 1.0f;
        const auto& keys = (side == 0) ? arm_l : arm_r;
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        std::array<Vec3, kRings + 1> frames_u{}, frames_v{};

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
        Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {sgn, 0.0f, 0.0f});
        if (dot(fu, {sgn, 0.0f, 0.0f}) < 0.0f) fu = fu * -1.0f; // Ensure fu points strictly OUTWARD along +-X!
        Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});
        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
            fu = normalize_safe(fu - tang * dot(fu, tang), fu);
            fv = normalize_safe(cross(tang, fu), fv);
            prev_t = tang;
            frames_u[r] = fu;
            frames_v[r] = fv;
        }

        // 3a. Smooth Moonlit-Porcelain Parametric Arm Skin (uv = {1.0f, 1.0f} -> Pose Rig exact arm mask!)
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kRings; ++r) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(frames_u[r] * std::cos(ang) + frames_v[r] * std::sin(ang), frames_u[r]);
                m.vertices.push_back({centers[r] + nrm * rads[r], nrm, kMoonSkin, {1.0f, 1.0f}});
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

        // 3b. Upper-Arm Crossed Obsidian & Gold Bands (rings r in [3..10])
        for (int dir_sign : {-1, 1}) {
            std::vector<Vec3> bpts;
            static constexpr int kBandSegs = 22;
            for (int k = 0; k <= kBandSegs; ++k) {
                const float t = static_cast<float>(k) / static_cast<float>(kBandSegs);
                const float rf = lerp_f(3.2f, 9.8f, t);
                const int r0 = std::min(kRings - 1, static_cast<int>(rf));
                const float frac = rf - static_cast<float>(r0);
                const Vec3 cc = lerp_v3(centers[r0], centers[r0 + 1], frac);
                const float rr = lerp_f(rads[r0], rads[r0 + 1], frac) + 0.0030f;
                const Vec3 uu = normalize_safe(lerp_v3(frames_u[r0], frames_u[r0 + 1], frac), frames_u[r0]);
                const Vec3 vv = normalize_safe(lerp_v3(frames_v[r0], frames_v[r0 + 1], frac), frames_v[r0]);
                const float ang = static_cast<float>(dir_sign) * t * kTwoPi * 1.05f;
                bpts.push_back(cc + (uu * std::cos(ang) + vv * std::sin(ang)) * rr);
            }
            const Vec4 bcol = (dir_sign > 0) ? kObsidianDeep : kGold;
            append_tube(m, bpts, std::vector<float>(bpts.size(), (dir_sign > 0) ? 0.0032f : 0.0018f), 6,
                        bcol, bcol, (dir_sign > 0) ? Vec2{kChSatin, 0.78f} : Vec2{kChMetal, 0.92f});
        }

        // 3c. Curved-Spline Fingerless Forearm Sleeves with Diamond Forearm Cutouts & V-Pointed Hand Cuffs!
        {
            static constexpr int kR0 = 14;
            static constexpr int kR1 = 26;
            const float sl_off = 0.0044f;
            for (int r = kR0; r < kR1; ++r) {
                const float vr0 = static_cast<float>(r - kR0) / static_cast<float>(kR1 - kR0);
                const float vr1 = static_cast<float>(r + 1 - kR0) / static_cast<float>(kR1 - kR0);
                const float vrm = 0.5f * (vr0 + vr1);
                for (int s = 0; s < kRadialSegs; ++s) {
                    const float a0 = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                    const float a1 = kTwoPi * (static_cast<float>(s + 1) / static_cast<float>(kRadialSegs));
                    const float am = 0.5f * (a0 + a1);
                    // Wrap angle relative to outer forearm (`ang = 0` along `frames_u`!)
                    const float da = std::fabs(std::atan2(std::sin(am), std::cos(am)));
                    const float diamond_d = (std::fabs(vrm - 0.50f) / 0.27f) + (da / 0.62f);
                    if (diamond_d < 0.92f) continue; // Crisp diamond cutout window on outer forearm!

                    const bool gold_border = (diamond_d < 1.18f) || (r == kR0) || (r == kR1 - 1);
                    const Vec4 scol = gold_border ? kGold : ((r == kR0 + 1 || r == kR1 - 2) ? kWine : kObsidian);
                    const Vec2 suv  = gold_border ? Vec2{kChMetal, 0.90f} : Vec2{kChSatin, 0.78f};

                    auto spt = [&](int ri, float ang) noexcept -> std::pair<Vec3, Vec3> {
                        const Vec3 nrm = normalize_safe(frames_u[ri] * std::cos(ang) + frames_v[ri] * std::sin(ang), frames_u[ri]);
                        return {centers[ri] + nrm * (rads[ri] + sl_off), nrm};
                    };
                    const auto [p00, n00] = spt(r, a0);
                    const auto [p10, n10] = spt(r, a1);
                    const auto [p01, n01] = spt(r + 1, a0);
                    const auto [p11, n11] = spt(r + 1, a1);

                    const uint32_t qb = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({p00, n00, scol, suv});
                    m.vertices.push_back({p10, n10, scol, suv});
                    m.vertices.push_back({p11, n11, scol, suv});
                    m.vertices.push_back({p01, n01, scol, suv});
                    m.indices.push_back(qb + 0u); m.indices.push_back(qb + 2u); m.indices.push_back(qb + 1u);
                    m.indices.push_back(qb + 0u); m.indices.push_back(qb + 3u); m.indices.push_back(qb + 2u);
                }
            }
        }

        // 3d. Articulated 5-Finger Hand + V-Pointed Fingerless Hand Cuff + Gold Finger Loop!
        {
            const Vec3 wrist = centers[kRings];
            const Vec3 h_dir = normalize_safe(centers[kRings] - centers[kRings - 2], {0.0f, -0.85f, 0.52f});
            const Vec3 h_out = frames_u[kRings]; // Dorsal (back of hand) direction!
            const Vec3 h_lat = normalize_safe(cross(h_dir, h_out), {0.0f, 0.0f, 1.0f});
            const Vec3 palm_c = wrist + h_dir * (0.036f * hs);

            // V-pointed gothic hand cuff extending cleanly across back of hand toward middle knuckle!
            const Vec3 v_tip = wrist + h_dir * (0.072f * hs) + h_out * (0.014f * hs);
            const Vec3 v_l   = wrist + h_dir * (0.008f * hs) + h_out * (0.019f * hs) - h_lat * (0.018f * hs);
            const Vec3 v_r   = wrist + h_dir * (0.008f * hs) + h_out * (0.019f * hs) + h_lat * (0.018f * hs);
            {
                const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({v_l,   h_out, kObsidianDeep, {kChSatin, 0.80f}});
                m.vertices.push_back({v_r,   h_out, kObsidianDeep, {kChSatin, 0.80f}});
                m.vertices.push_back({v_tip, h_out, kObsidianDeep, {kChSatin, 0.80f}});
                m.indices.push_back(vb + 0u); m.indices.push_back(vb + 1u); m.indices.push_back(vb + 2u);
                append_tube(m, {v_l, v_tip, v_r}, {0.0022f, 0.0024f, 0.0022f}, 6, kGold, kGold, {kChMetal, 0.92f});
            }

            // Sculpted palm & articulated 5 fingers (thumb + 4 graceful gently curled fingers w/ wine tips!)
            const std::size_t sh = m.vertices.size();
            m.add_tapered_limb(wrist, palm_c + h_dir * (0.022f * hs), 0.0165f * hs, 0.0210f * hs, 10, kMoonSkin, true);
            m.add_ellipsoid(palm_c, {0.016f * hs, 0.028f * hs, 0.018f * hs}, 6, 8, kMoonSkin);

            // 4 articulated fingers (index -> pinky)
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
                // Delicate manicured dark-wine nail accent at fingertip
                m.add_ellipsoid(p2 + d2 * (fr * 0.35f), {fr * 0.55f, fr * 0.65f, fr * 0.55f}, 4, 6, kWineBright);
            }
            // Articulated thumb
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
// 4. Sculpted Curved Demon Horns, Articulated Foldable Bat-Wing Skeletons
//    (Membranes Emitted Later in Final `CHANNEL F2` Pass!) & S-Curved Heart Tail
// =============================================================================
struct WingFrameData {
    bool active{false};
    float scale{1.0f};
    std::array<Vec3, 5> l_pts{}; // root, elbow, wrist_apex, outer_tip, inner_tip
    std::array<Vec3, 5> r_pts{};
    std::array<Vec3, 4> l_fingers{}; // 3 finger tips + inner heel
    std::array<Vec3, 4> r_fingers{};
};

[[nodiscard]] inline WingFrameData append_wings_skeleton_and_tail(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const SuccubusCustomParams& sp)
{
    WingFrameData wf{};
    const float ws = clamp_val(sp.wing_scale, 0.0f, 4.00f);
    const float wsp = clamp_val(sp.wing_spread, 0.0f, 2.20f);

    // --- 4a. Articulated Foldable Bat-Wing Skeleton Emerging Directly from Bare Upper Back! ---
    if (ws > 0.03f) {
        wf.active = true;
        wf.scale = ws;
        const float sx = bunny_sdf::spine_x_for(1.245f, gp);
        const float sz = bunny_sdf::spine_z_for(1.245f, gp);
        const float unfold = clamp_val(wsp, 0.0f, 2.20f);
        // Smooth fold-to-unfurl kinematics (0.0 = sleek folded cape behind back, 1.0 = classic dramatic spread, 2.2 = grand seraphic span)
        const float x_span = lerp_f(0.28f, 1.00f, std::fmin(unfold, 1.0f)) + std::fmax(0.0f, unfold - 1.0f) * 0.72f;
        const float z_fold = lerp_f(-0.18f, -0.05f, std::fmin(unfold, 1.0f));
        const float y_lift = lerp_f(0.75f, 1.00f, std::fmin(unfold, 1.0f)) + std::fmax(0.0f, unfold - 1.0f) * 0.22f;

        for (int side = 0; side < 2; ++side) {
            const float sgn = (side == 0) ? -1.0f : 1.0f;
            // Wing root emerges directly from bare skin inside deep diamond open-back (ZERO cloth clipping!)
            const Vec3 p_root = sample_torso_pt(kPi - sgn * 0.36f, 1.242f, -0.002f, gp);
            const Vec3 p_elbow = p_root + Vec3{sgn * 0.135f * x_span,  0.078f * y_lift, -0.088f + z_fold * 0.35f} * ws;
            const Vec3 p_apex  = p_root + Vec3{sgn * 0.340f * x_span,  0.245f * y_lift, -0.155f + z_fold * 0.65f} * ws;
            const Vec3 p_f0    = p_root + Vec3{sgn * 0.560f * x_span,  0.190f * y_lift, -0.215f + z_fold * 0.85f} * ws; // Outer wingtip
            const Vec3 p_f1    = p_root + Vec3{sgn * 0.440f * x_span, -0.025f * y_lift, -0.195f + z_fold * 0.75f} * ws; // Mid finger tip
            const Vec3 p_f2    = p_root + Vec3{sgn * 0.275f * x_span, -0.155f * y_lift, -0.155f + z_fold * 0.55f} * ws; // Inner finger tip
            const Vec3 p_heel  = p_root + Vec3{sgn * 0.085f * x_span, -0.145f,          -0.095f + z_fold * 0.35f} * ws; // Inner membrane anchor

            auto& pts = (side == 0) ? wf.l_pts : wf.r_pts;
            auto& fgs = (side == 0) ? wf.l_fingers : wf.r_fingers;
            pts = {p_root, p_elbow, p_apex, p_f0, p_heel};
            fgs = {p_f0, p_f1, p_f2, p_heel};

            const float br = std::fmax(0.0045f, 0.0110f * std::sqrt(ws));
            // Leading bat-wing skeletal arm (root -> elbow -> apex -> outer tip)
            std::vector<Vec3> lead_pts;
            std::vector<float> lead_rads;
            for (int i = 0; i <= 14; ++i) {
                const float t = static_cast<float>(i) / 14.0f;
                lead_pts.push_back(bunny_head::eval_cubic_bezier(p_root, p_elbow, p_apex, p_f0, t));
                lead_rads.push_back(lerp_f(br * 1.15f, br * 0.26f, t));
            }
            append_tube(m, lead_pts, lead_rads, 8, kWingBone, kHornTip, {0.0f, 0.78f});

            // Sculpted gothic thumb claw spur at wing apex + gold accent cuff
            const Vec3 claw_tip = p_apex + Vec3{sgn * 0.025f, 0.052f, 0.018f} * ws;
            append_tube(m, {p_apex, claw_tip}, {br * 0.72f, br * 0.14f}, 6, kGold, kGoldHi, {kChMetal, 0.94f});

            // Secondary finger struts (apex -> f1, apex -> f2, elbow -> heel)
            auto emit_strut = [&](Vec3 a, Vec3 b, float r0) {
                const Vec3 mid = lerp_v3(a, b, 0.5f) + Vec3{0.0f, 0.018f * ws, -0.012f * ws};
                append_tube(m, {a, mid, b}, {r0, r0 * 0.65f, r0 * 0.22f}, 6, kWingBone, kHornTip, {0.0f, 0.74f});
            };
            emit_strut(p_apex, p_f1, br * 0.62f);
            emit_strut(p_apex, p_f2, br * 0.56f);
            emit_strut(p_elbow, p_heel, br * 0.54f);

            // Organic root cuff blending wing base cleanly onto bare upper back skin
            const std::size_t sr = m.vertices.size();
            m.add_ellipsoid(p_root, {0.018f * std::fmin(ws, 1.8f), 0.022f * std::fmin(ws, 1.8f), 0.014f * std::fmin(ws, 1.8f)},
                            5, 8, kWingBone);
            bunny_sdf::tag_accessory_range(m, sr, 0.65f);
        }
        (void)sx; (void)sz;
    }

    // --- 4b. Slender S-Curved Heart-Tipped Tail (Graceful Sweep Around Left Side!) ---
    const float tl = clamp_val(sp.tail_length, 0.0f, 3.50f);
    if (tl > 0.03f) {
        const Vec3 t0 = sample_torso_pt(kPi, 0.875f, 0.002f, gp);
        const Vec3 t1 = t0 + Vec3{-0.065f, -0.105f, -0.185f} * tl;
        const Vec3 t2 = t0 + Vec3{-0.315f, -0.215f, -0.165f} * tl;
        const Vec3 t3 = t0 + Vec3{-0.355f, -0.025f,  0.045f} * tl; // Sweeps gracefully forward-left so visible front & back!

        static constexpr int kTSegs = 24;
        std::vector<Vec3> tpts;
        std::vector<float> trads;
        for (int i = 0; i <= kTSegs; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(kTSegs);
            tpts.push_back(bunny_head::eval_cubic_bezier(t0, t1, t2, t3, u));
            trads.push_back(lerp_f(0.0105f, 0.0050f, u) * clamp_val(std::sqrt(tl), 0.65f, 1.8f));
        }
        append_tube(m, tpts, trads, 8, kObsidianDeep, kWine, {0.0f, 0.78f});

        // Sculpted 3D Faceted Crimson-Gold Heart Spade Tip!
        const Vec3 tip_dir = normalize_safe(bunny_head::eval_cubic_bezier_deriv(t0, t1, t2, t3, 1.0f), {0.0f, 0.6f, 0.8f});
        const Vec3 tip_side = normalize_safe(cross({0.0f, 1.0f, 0.0f}, tip_dir), {1.0f, 0.0f, 0.0f});
        const Vec3 tip_up = normalize_safe(cross(tip_dir, tip_side), {0.0f, 1.0f, 0.0f});
        const float hs_t = 0.040f * clamp_val(std::sqrt(tl), 0.65f, 2.0f);

        const Vec3 h_base = t3 - tip_dir * (hs_t * 0.10f);
        const Vec3 h_apex = t3 + tip_dir * (hs_t * 1.45f);
        const Vec3 h_l    = t3 + tip_dir * (hs_t * 0.35f) - tip_side * (hs_t * 0.85f);
        const Vec3 h_r    = t3 + tip_dir * (hs_t * 0.35f) + tip_side * (hs_t * 0.85f);
        const Vec3 h_lb   = t3 - tip_dir * (hs_t * 0.25f) - tip_side * (hs_t * 0.55f);
        const Vec3 h_rb   = t3 - tip_dir * (hs_t * 0.25f) + tip_side * (hs_t * 0.55f);
        const Vec3 h_top  = t3 + tip_dir * (hs_t * 0.42f) + tip_up * (hs_t * 0.34f);
        const Vec3 h_bot  = t3 + tip_dir * (hs_t * 0.42f) - tip_up * (hs_t * 0.34f);

        auto push_facet = [&](Vec3 a, Vec3 b, Vec3 c, Vec4 col) {
            const Vec3 fn = normalize_safe(cross(b - a, c - a), tip_up);
            const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({a, fn, col, {0.0f, 0.90f}});
            m.vertices.push_back({b, fn, col, {0.0f, 0.90f}});
            m.vertices.push_back({c, fn, col, {0.0f, 0.90f}});
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
        };
        const Vec3 ring_h[6] = {h_base, h_lb, h_l, h_apex, h_r, h_rb};
        const Vec4 neon_mag{1.00f, 0.24f, 0.68f, 1.0f};
        for (int k = 0; k < 6; ++k) {
            const Vec3& a = ring_h[k];
            const Vec3& b = ring_h[(k + 1) % 6];
            push_facet(h_top, a, b, (k == 2 || k == 3) ? neon_mag : kRubyGem);
            push_facet(h_bot, b, a, kWineBright);
        }
        // Tiny gold collar ring right behind heart spade
        const std::size_t stc = m.vertices.size();
        m.add_ellipsoid(h_base, {hs_t * 0.28f, hs_t * 0.28f, hs_t * 0.28f}, 5, 8, kGold);
        for (std::size_t i = stc; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
    }

    return wf;
}

// =============================================================================
// 5. Next-Gen Head + Sculpted Curved Demon Horns + Wing-Cleared Flowing Hair!
// =============================================================================
inline void append_succubus_head_horns_and_hair(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const SuccubusCustomParams& sp, bunny_head::AnimeFaceVariant face_variant)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    // 5a. Next-Gen Sculpted Anime Head + Pointed Elven/Succubus Ears!
    const auto hr = face_recipe(face_variant);
    bunny_head::append_sculpted_anime_head(m, head_c, hr);
    {
        const std::size_t se0 = m.vertices.size();
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 e0{hx + sgn * 0.088f, 1.542f, hz - 0.004f};
            const Vec3 e1{hx + sgn * 0.126f, 1.552f, hz - 0.016f};
            const Vec3 e2{hx + sgn * 0.156f, 1.570f, hz - 0.028f};
            append_tube(m, {e0, e1, e2}, {0.0145f, 0.0095f, 0.0018f}, 8, kMoonSkin, {0.96f, 0.80f, 0.85f, 1.0f}, {1.0f, 0.95f});
        }
        (void)se0;
    }

    // 5b. Sculpted Obsidian-Violet Hair Crown Cap
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.009f}, {0.108f, 0.107f, 0.111f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.530f, hz - 0.040f}, {0.102f, 0.086f, 0.088f}, 8, 12, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            const float t = clamp_val((1.68f - m.vertices[i].pos.y) / 0.26f, 0.0f, 1.0f);
            m.vertices[i].uv = {2.0f, t};
        }
    }

    // 5c. Sculpted Curved Ridged Demon Horns (`horn_scale`) + Gold Base Cuffs!
    const float hsc = clamp_val(sp.horn_scale, 0.0f, 4.00f);
    if (hsc > 0.03f) {
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 p0{hx + sgn * 0.068f, 1.630f, hz + 0.018f};
            const Vec3 p1 = p0 + Vec3{sgn * 0.056f, 0.072f, -0.022f} * hsc;
            const Vec3 p2 = p0 + Vec3{sgn * 0.105f, 0.165f, -0.075f} * hsc;
            const Vec3 p3 = p0 + Vec3{sgn * 0.062f, 0.245f, -0.035f} * hsc; // Graceful inward-upward curved demon tip!
            static constexpr int kHSegs = 16;
            std::vector<Vec3> hpts;
            std::vector<float> hrads;
            for (int i = 0; i <= kHSegs; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(kHSegs);
                hpts.push_back(bunny_head::eval_cubic_bezier(p0, p1, p2, p3, u));
                // Subtle demon horn ridge rings along length!
                const float ridge = 1.0f + 0.10f * std::sin(u * kPi * 10.0f) * (1.0f - u);
                const float base_r = lerp_f(0.0235f, 0.0022f, std::pow(u, 0.82f)) * clamp_val(std::sqrt(hsc), 0.55f, 2.2f);
                hrads.push_back(base_r * ridge);
            }
            append_tube(m, hpts, hrads, 10, kHornRoot, {0.78f, 0.18f, 0.58f, 1.0f}, {0.0f, 0.88f});
            // Subtle crystalline violet-magenta inner glow vein along outer curve of horn
            std::vector<Vec3> gpts;
            std::vector<float> grads;
            for (int i = 2; i <= kHSegs - 1; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(kHSegs);
                const Vec3 hp = hpts[static_cast<std::size_t>(i)];
                gpts.push_back(hp + Vec3{sgn * 0.002f, 0.002f, 0.006f * (1.0f - 0.5f * u)});
                grads.push_back(hrads[static_cast<std::size_t>(i)] * 0.32f);
            }
            append_tube(m, gpts, grads, 6, {0.68f, 0.16f, 0.88f, 1.0f}, {1.00f, 0.42f, 0.84f, 1.0f}, {0.0f, 0.96f});

            // Twin ornate gold horn cuffs near the base
            for (float tu : {0.14f, 0.24f}) {
                const Vec3 cp = bunny_head::eval_cubic_bezier(p0, p1, p2, p3, tu);
                const Vec3 ct = normalize_safe(bunny_head::eval_cubic_bezier_deriv(p0, p1, p2, p3, tu), {sgn, 1.0f, 0.0f});
                const float cr = lerp_f(0.0245f, 0.0040f, std::pow(tu, 0.82f)) * clamp_val(std::sqrt(hsc), 0.55f, 2.2f);
                const Vec3 ref = (std::fabs(ct.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
                const Vec3 u1 = normalize_safe(cross(ref, ct), {1.0f, 0.0f, 0.0f});
                const Vec3 u2 = normalize_safe(cross(ct, u1), {0.0f, 0.0f, 1.0f});
                std::vector<Vec3> rpts;
                for (int s = 0; s <= 14; ++s) {
                    const float a = kTwoPi * (static_cast<float>(s) / 14.0f);
                    rpts.push_back(cp + (u1 * std::cos(a) + u2 * std::sin(a)) * (cr + 0.0022f));
                }
                append_tube(m, rpts, std::vector<float>(rpts.size(), 0.0028f), 6, kGold, kGoldHi, {kChMetal, 0.94f}, false, false);
            }
        }
    }

    // 5d. Asymmetric Sweeping Front Bangs + Cheek-Framing Locks (Clear of Crimson-Gold Eyes!)
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[10] = {
            {{ 0.008f, 1.662f, 0.036f}, { 0.014f, 1.646f, 0.098f}, { 0.006f, 1.592f, 0.116f}, {-0.006f, 1.526f, 0.113f}, 0.011f, 0.010f, 0.0012f, 0.0044f},
            {{-0.014f, 1.661f, 0.035f}, {-0.022f, 1.644f, 0.097f}, {-0.020f, 1.598f, 0.114f}, {-0.012f, 1.546f, 0.110f}, 0.013f, 0.011f, 0.0014f, 0.0046f},
            {{ 0.024f, 1.661f, 0.034f}, { 0.034f, 1.642f, 0.096f}, { 0.030f, 1.598f, 0.113f}, { 0.020f, 1.552f, 0.109f}, 0.014f, 0.012f, 0.0014f, 0.0046f},
            {{-0.036f, 1.656f, 0.030f}, {-0.052f, 1.636f, 0.091f}, {-0.052f, 1.594f, 0.108f}, {-0.044f, 1.558f, 0.106f}, 0.018f, 0.016f, 0.0022f, 0.0054f},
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

    // 5e. Wing-Cleared Flowing Long Obsidian-to-Wine Hair (`hair_length`)!
    //     Parted cleanly FORWARD over both shoulders AND channeled into sleek outer flank cascades
    //     so the deep diamond open-back, hanging gold spine chain, AND both bat-wing roots
    //     (x = +-0.052, y = 1.242, z = -0.072) stay 100% visible with ZERO hair-to-wing clipping!
    const float hl = clamp_val(sp.hair_length, 0.30f, 2.60f);
    for (float sgn : {-1.0f, 1.0f}) {
        // Long silky front-shoulder locks cascading gracefully past collarbones
        bunny_head::add_hair_ribbon(m,
            {hx + sgn * 0.088f, 1.616f, hz + 0.016f},
            {hx + sgn * 0.122f, 1.520f, hz + 0.052f},
            {hx + sgn * 0.118f, lerp_f(1.42f, 1.32f, std::fmin(hl, 1.4f)), hz + 0.078f},
            {hx + sgn * 0.095f, std::fmax(0.45f, 1.42f - 0.34f * hl), hz + 0.092f},
            normalize_safe({sgn * 0.72f, 0.05f, 0.70f}, {sgn, 0.0f, 0.0f}),
            0.024f, 0.023f, 0.003f, 0.0068f, 14, kHairRoot, kHairTip);

        bunny_head::add_hair_ribbon(m,
            {hx + sgn * 0.082f, 1.606f, hz + 0.032f},
            {hx + sgn * 0.106f, 1.530f, hz + 0.068f},
            {hx + sgn * 0.096f, 1.450f, hz + 0.078f},
            {hx + sgn * 0.072f, std::fmax(0.55f, 1.44f - 0.16f * hl), hz + 0.072f},
            normalize_safe({sgn * 0.65f, 0.05f, 0.75f}, {sgn, 0.0f, 0.0f}),
            0.015f, 0.014f, 0.002f, 0.0048f, 10, kHairRoot, kHairTip);

        // Twin wide-parted back cascades sweeping cleanly OUTSIDE the wing roots (|x| >= 0.125 m, z <= -0.11 m)!
        for (int sidx = 0; sidx < 3; ++sidx) {
            const float x_widen = 0.098f + static_cast<float>(sidx) * 0.028f;
            const float z_clear = -0.098f - static_cast<float>(sidx) * 0.018f;
            const float drop    = (0.58f - static_cast<float>(sidx) * 0.06f) * hl;
            bunny_head::add_hair_ribbon(m,
                {hx + sgn * (0.045f + sidx * 0.020f), 1.580f, hz - 0.082f},
                {hx + sgn * (x_widen + 0.025f),       1.430f, hz + z_clear - 0.025f},
                {hx + sgn * (x_widen + 0.062f),       std::fmax(0.25f, 1.40f - drop * 0.55f), hz + z_clear - 0.040f},
                {hx + sgn * (x_widen + 0.048f),       std::fmax(0.08f, 1.40f - drop),         hz + z_clear - 0.015f},
                normalize_safe({sgn * 0.55f, 0.10f, -0.84f}, {0.0f, 0.0f, -1.0f}),
                0.024f, 0.028f, 0.004f, 0.0072f, 14, kHairRoot, kHairTip);
        }
    }
}

// =============================================================================
// 6. FINAL `CHANNEL F2` SHEER PASS (Emitted LAST matching linglong_azure.hpp!)
//    - Open-Front High-Low Trailing Sheer Tulle Veil (parted cleanly around tail!)
//    - Translucent Burgundy-Obsidian Bat-Wing Membranes
//    - Subtle Dark-Crimson Sheer Mist Wisps near the Trailing Hem
// =============================================================================
inline void append_final_sheer_tulle_and_membranes(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const SuccubusCustomParams& sp, const WingFrameData& wf)
{
    const float alpha = clamp_val(sp.tulle_alpha, 0.0f, 1.0f);
    const float dw    = clamp_val(sp.dress_width, 0.40f, 2.40f);
    const float dlen  = clamp_val(sp.dress_length, 0.10f, 1.15f);

    // --- 6a. Translucent Burgundy-Obsidian Bat-Wing Membranes (`CHANNEL F2`) ---
    if (wf.active) {
        const float mem_a = clamp_val(0.55f + 0.35f * alpha, 0.38f, 0.92f);
        const Vec4 mem_outer{0.18f, 0.032f, 0.075f, mem_a};
        const Vec4 mem_inner{0.34f, 0.048f, 0.115f, mem_a * 0.92f};

        for (int side = 0; side < 2; ++side) {
            const auto& pts = (side == 0) ? wf.l_pts : wf.r_pts;
            const auto& fgs = (side == 0) ? wf.l_fingers : wf.r_fingers;
            const Vec3 p_root = pts[0], p_elbow = pts[1], p_apex = pts[2];
            const Vec3 f0 = fgs[0], f1 = fgs[1], f2 = fgs[2], heel = fgs[3];

            // Emit 3 graceful scalloped membrane webs between adjacent wing fingers (outer->f1, f1->f2, f2->heel)
            auto emit_web = [&](Vec3 pivot, Vec3 tip_a, Vec3 tip_b, Vec3 mid_edge_anchor) {
                static constexpr int kWU = 8;
                static constexpr int kWV = 6;
                std::vector<Vec3> W(static_cast<std::size_t>((kWU + 1) * (kWV + 1)));
                auto at = [](int iu, int iv) noexcept -> std::size_t {
                    return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kWU + 1) + static_cast<std::size_t>(iu);
                };
                for (int iv = 0; iv <= kWV; ++iv) {
                    const float vr = static_cast<float>(iv) / static_cast<float>(kWV); // 0=pivot, 1=scalloped outer rim
                    for (int iu = 0; iu <= kWU; ++iu) {
                        const float uu = static_cast<float>(iu) / static_cast<float>(kWU);
                        // Scalloped bat-wing trailing edge curving gracefully inward between fingertips!
                        const Vec3 edge_p = lerp_v3(tip_a, tip_b, uu);
                        const float scallop = std::sin(uu * kPi);
                        const Vec3 rim_p = lerp_v3(edge_p, mid_edge_anchor, 0.28f * scallop);
                        Vec3 p = lerp_v3(pivot, rim_p, vr);
                        // Slight aerodynamic camber toward -Z
                        p.z -= 0.012f * wf.scale * scallop * std::sin(vr * kPi);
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
                        m.vertices.push_back({a, fn, col, {kChTulle, 0.65f}});
                        m.vertices.push_back({b, fn, col, {kChTulle, 0.65f}});
                        m.vertices.push_back({c, fn, col, {kChTulle, 0.65f}});
                        m.vertices.push_back({d, fn, col, {kChTulle, 0.65f}});
                        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
                        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
                    }
                }
            };

            emit_web(p_apex,  f0, f1, lerp_v3(p_apex, lerp_v3(f0, f1, 0.5f), 0.72f));
            emit_web(p_apex,  f1, f2, lerp_v3(p_apex, lerp_v3(f1, f2, 0.5f), 0.72f));
            emit_web(p_elbow, f2, heel, lerp_v3(p_root, lerp_v3(f2, heel, 0.5f), 0.72f));
        }
    }

    // --- 6b. Open-Front High-Low Trailing Sheer Tulle Veil (`CHANNEL F2`) ---
    //     Open across front legs (|theta| < 0.74 rad), cascading smoothly from hips to a dramatic
    //     high-low trailing back veil AND cleanly parted around the S-curved tail root at theta = pi!
    if (alpha >= 0.02f) {
        static constexpr int kVU = 22;
        static constexpr int kVV = 18;
        const float y_veil_top = 0.955f;
        const float train_len = clamp_val(dlen * 1.95f + 0.14f, 0.25f, 1.35f);
        const Vec4 veil_top_col{0.100f, 0.030f, 0.088f, alpha * 0.90f};
        const Vec4 veil_hem_col{0.240f, 0.032f, 0.092f, alpha * 0.62f};

        // Two symmetric flowing sheer panels parting at the front (|th| = 0.74) AND cleanly parting
        // with a graceful V-arch around the tail root at the back (|th - pi| >= 0.14 at waist)!
        for (int side = 0; side < 2; ++side) {
            const float sgn = (side == 0) ? -1.0f : 1.0f;
            std::vector<Vec3> P(static_cast<std::size_t>((kVU + 1) * (kVV + 1)));
            std::vector<Vec3> N(P.size());
            auto at = [](int iu, int iv) noexcept -> std::size_t {
                return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kVU + 1) + static_cast<std::size_t>(iu);
            };

            for (int iv = 0; iv <= kVV; ++iv) {
                const float vd = static_cast<float>(iv) / static_cast<float>(kVV);
                // Tail clearance notch near top back (th = pi): parts cleanly around tail root y = 0.875!
                const float back_gap = lerp_f(0.16f, 0.02f, bunny_sdf::smoothstep_f(0.08f, 0.42f, vd));
                const float front_open = lerp_f(0.74f, 1.08f, vd * vd); // Graceful sweeping open-front cascade!
                for (int iu = 0; iu <= kVU; ++iu) {
                    const float u = static_cast<float>(iu) / static_cast<float>(kVU);
                    const float u_ord = (sgn > 0.0f) ? u : (1.0f - u);
                    const float th = sgn * lerp_f(front_open, kPi - back_gap, u_ord);
                    // High-low profile: shorter at open front flanks, sweeping dramatically down to ankle train in back!
                    const float hl_factor = lerp_f(0.46f, 1.00f, std::pow(u_ord, 0.72f));
                    const float y = std::fmax(0.03f, y_veil_top - train_len * hl_factor * vd);
                    const float sx = bunny_sdf::spine_x_for(y, gp);
                    const float sz = bunny_sdf::spine_z_for(y, gp);

                    const float base_r = sample_torso_r(th, y_veil_top, gp) + 0.020f;
                    const float flare_r = (0.145f * dw) * std::pow(vd, 1.25f) * (0.65f + 0.45f * u_ord);
                    const float pleat = 0.014f * std::sin(u_ord * kPi * 5.0f) * vd * dw;
                    float r = std::fmax(base_r + flare_r + pleat, sample_torso_r(th, y, gp) + 0.024f);
                    // Extra trailing train sweep behind (-Z)
                    const float train_z = -0.115f * dw * vd * vd * u_ord * u_ord;
                    P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r + train_z};
                }
            }
            for (int iv = 0; iv <= kVV; ++iv) {
                for (int iu = 0; iu <= kVU; ++iu) {
                    const int ium = std::max(0, iu - 1), iup = std::min(kVU, iu + 1);
                    const int ivm = std::max(0, iv - 1), ivp = std::min(kVV, iv + 1);
                    const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                    const Vec3 dv = normalize_safe(P[at(iu, ivm)] - P[at(iu, ivp)], {0.0f, 1.0f, 0.0f});
                    N[at(iu, iv)] = normalize_safe(cross(du, dv), {sgn, 0.0f, -0.5f});
                }
            }
            for (int iv = 0; iv < kVV; ++iv) {
                const float vd = (static_cast<float>(iv) + 0.5f) / static_cast<float>(kVV);
                const Vec4 vc{
                    lerp_f(veil_top_col.x, veil_hem_col.x, vd),
                    lerp_f(veil_top_col.y, veil_hem_col.y, vd),
                    lerp_f(veil_top_col.z, veil_hem_col.z, vd),
                    lerp_f(veil_top_col.w, veil_hem_col.w, vd)
                };
                for (int iu = 0; iu < kVU; ++iu) {
                    const std::size_t i00 = at(iu, iv + 1), i10 = at(iu + 1, iv + 1);
                    const std::size_t i01 = at(iu, iv),     i11 = at(iu + 1, iv);
                    const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
                    m.vertices.push_back({P[i00], N[i00], vc, {kChTulle, 0.72f}});
                    m.vertices.push_back({P[i10], N[i10], vc, {kChTulle, 0.72f}});
                    m.vertices.push_back({P[i11], N[i11], vc, {kChTulle, 0.72f}});
                    m.vertices.push_back({P[i01], N[i01], vc, {kChTulle, 0.72f}});
                    m.indices.push_back(vb + 0u); m.indices.push_back(vb + 1u); m.indices.push_back(vb + 2u);
                    m.indices.push_back(vb + 0u); m.indices.push_back(vb + 2u); m.indices.push_back(vb + 3u);
                }
            }
        }
    }

    // --- 6c. Subtle Dark-Crimson Supernatural Sheer Mist Wisps Drifting Near Trailing Hem! ---
    if (alpha > 0.08f) {
        const Vec4 mist_col{0.46f, 0.045f, 0.145f, clamp_val(alpha * 0.34f, 0.04f, 0.36f)};
        for (int wi = 0; wi < 4; ++wi) {
            const float sgn = (wi % 2 == 0) ? -1.0f : 1.0f;
            const float ang0 = kPi + sgn * (0.35f + static_cast<float>(wi / 2) * 0.55f);
            const float rad0 = (0.24f + static_cast<float>(wi / 2) * 0.06f) * dw;
            const float y0 = 0.09f + static_cast<float>(wi) * 0.045f;
            static constexpr int kMSegs = 10;
            const uint32_t mb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kMSegs; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kMSegs);
                const float ang = ang0 + sgn * t * 0.85f;
                const float r = rad0 + 0.045f * std::sin(t * kPi) * dw;
                const float y = y0 + 0.11f * t + 0.025f * std::sin(t * kTwoPi);
                const float hw = 0.028f * std::sin(t * kPi) * clamp_val(dw, 0.6f, 1.8f);
                const Vec3 c{std::sin(ang) * r, y, std::cos(ang) * r - 0.06f * dw};
                const Vec3 n = normalize_safe({std::sin(ang), 0.25f, std::cos(ang)}, {0.0f, 0.0f, -1.0f});
                const Vec4 col_t{mist_col.x, mist_col.y, mist_col.z, mist_col.w * std::sin(t * kPi)};
                m.vertices.push_back({c + Vec3{0.0f, -hw, 0.0f}, n, col_t, {kChTulle, 0.45f}});
                m.vertices.push_back({c + Vec3{0.0f,  hw, 0.0f}, n, col_t, {kChTulle, 0.45f}});
            }
            for (int i = 0; i < kMSegs; ++i) {
                const uint32_t a = mb + static_cast<uint32_t>(i * 2);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
            }
        }
    }

    // --- 6d. 4 Shattered Glowing Neon-Pink Crystalline Hearts Floating Behind Shoulders (`heart_vfx_scale`) ---
    const float hvs = clamp_val(sp.heart_vfx_scale, 0.0f, 2.20f);
    if (hvs > 0.03f) {
        struct HeartVfx { Vec3 pos; float scale; float tilt; };
        const HeartVfx hearts[4] = {
            {{-0.31f, 1.44f, -0.18f}, 0.068f,  0.22f},
            {{ 0.33f, 1.38f, -0.16f}, 0.060f, -0.26f},
            {{-0.24f, 1.66f, -0.22f}, 0.048f, -0.18f},
            {{ 0.26f, 1.62f, -0.24f}, 0.052f,  0.16f}
        };
        const Vec4 h_glow{1.00f, 0.24f, 0.72f, 0.86f};
        const Vec4 h_core{1.00f, 0.68f, 0.92f, 0.92f};
        for (const auto& hv : hearts) {
            const float s = hv.scale * hvs;
            const float ct = std::cos(hv.tilt), st = std::sin(hv.tilt);
            auto rot = [&](Vec3 l) noexcept -> Vec3 {
                return hv.pos + Vec3{l.x * ct - l.y * st, l.x * st + l.y * ct, l.z};
            };
            // Split crystal heart into 2 cleanly separated shattered halves + 2 drifting crystal shards!
            const Vec3 gap_l{-0.12f * s,  0.04f * s, 0.0f};
            const Vec3 gap_r{ 0.14f * s, -0.05f * s, 0.0f};
            sin_ghost::append_diamond_shard(
                m, rot(Vec3{-0.26f * s, 0.14f * s, 0.0f} + gap_l),
                rot({-0.25f, 0.92f, 0.0f}) - hv.pos, rot({0.95f, 0.25f, 0.0f}) - hv.pos,
                0.56f * s, 0.34f * s, 0.16f * s, h_core, h_glow, {kChTulle, 0.95f});
            sin_ghost::append_diamond_shard(
                m, rot(Vec3{ 0.26f * s, 0.10f * s, 0.0f} + gap_r),
                rot({ 0.28f, 0.90f, 0.0f}) - hv.pos, rot({0.92f, -0.28f, 0.0f}) - hv.pos,
                0.54f * s, 0.32f * s, 0.16f * s, h_core, h_glow, {kChTulle, 0.95f});
            // Lower shattered apex crystal & drifting splinter
            sin_ghost::append_diamond_shard(
                m, rot({0.02f * s, -0.46f * s, 0.02f * s}),
                {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                0.36f * s, 0.22f * s, 0.12f * s, h_glow, h_core, {kChTulle, 0.92f});
            sin_ghost::append_diamond_shard(
                m, rot({0.46f * s, -0.22f * s, -0.03f * s}),
                {0.4f, 0.9f, 0.0f}, {0.9f, -0.4f, 0.0f},
                0.18f * s, 0.09f * s, 0.07f * s, h_core, h_glow, {kChTulle, 0.88f});
        }
    }
}

} // namespace detail

// =============================================================================
// Top-Level Builder Registered in CharacterRegistry (`succubus_anomaly`)
// =============================================================================
[[nodiscard]] inline MeshData build_succubus_anomaly(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    SuccubusCustomParams sp{};
    sp.horn_scale      = ctx.custom_param("horn_scale",      1.00f);
    sp.wing_scale      = ctx.custom_param("wing_scale",      1.00f);
    sp.wing_spread     = ctx.custom_param("wing_spread",     1.00f);
    sp.tail_length     = ctx.custom_param("tail_scale",      ctx.custom_param("tail_length", 1.00f));
    sp.dress_length    = ctx.custom_param("dress_length",    0.360f);
    sp.dress_width     = ctx.custom_param("dress_width",     1.00f);
    sp.tulle_alpha     = ctx.custom_param("tulle_alpha",     0.62f);
    sp.hair_length     = ctx.custom_param("hair_length",     1.00f);
    sp.cloth_thickness = ctx.custom_param("cloth_thickness", 0.0038f);
    sp.heart_vfx_scale = ctx.custom_param("heart_vfx_scale", 1.00f);
    sp.hover_height    = ctx.custom_param("hover_height",    0.045f);

    // 1. Shared SDF base body -> strip legacy tray arms & apply moonlit-pale skin (disable bunny fishnet!)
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
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            v.color = kMoonSkin;
        }
    }

    // 1b. Selective Per-Garment Skin Compression Pass passing ACTUAL rendered inner shell clearances!
    const float l_thick = clamp_val(sp.cloth_thickness, 0.0010f, 0.025f);
    const float l_bodice_off = std::fmax(0.0046f, l_thick + 0.0014f);
    const float l_bodice_clear = std::fmax(0.0010f, l_bodice_off - l_thick);
    const float l_strap_clear  = std::fmax(0.0014f, l_bodice_off + 0.0018f - 0.0034f);
    static constexpr float kCuffBaseClear   = 0.0012f;
    static constexpr float kGarterBaseClear = 0.0036f;

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders lilith_col{};
        lilith_col.set_band_clearance("stocking_cuff",    kCuffBaseClear);
        lilith_col.set_band_clearance("garter_straps",    kGarterBaseClear);
        lilith_col.set_band_clearance("corset_top",       l_bodice_clear);
        lilith_col.set_band_clearance("corset_waist",     l_bodice_clear);
        lilith_col.set_band_clearance("side_back_straps", l_strap_clear);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, body_skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &lilith_col);
    }

    // 1c. Active-band-driven Cloth-to-Skin Contact AO strictly gated on POSITIVE overlap > 0!
    const float cuff_ov  = ctx.compression.query_band_overlap(ctx.compression_bands, "stocking_cuff",    kCuffBaseClear);
    const float top_ov   = ctx.compression.query_band_overlap(ctx.compression_bands, "corset_top",       l_bodice_clear);
    const float belt_ov  = ctx.compression.query_band_overlap(ctx.compression_bands, "corset_waist",     l_bodice_clear);
    const float strap_ov = ctx.compression.query_band_overlap(ctx.compression_bands, "side_back_straps", l_strap_clear);
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::ResolvedBandParams rb_cuff{}, rb_belt{}, rb_top{};
        const bool on_cuff = ctx.compression.find_resolved_band(ctx.compression_bands, "stocking_cuff", rb_cuff) && (cuff_ov > 1e-6f);
        const bool on_belt = ctx.compression.find_resolved_band(ctx.compression_bands, "corset_waist",  rb_belt) && (belt_ov > 1e-6f);
        const bool on_top  = ctx.compression.find_resolved_band(ctx.compression_bands, "corset_top",    rb_top)  && (top_ov  > 1e-6f);
        auto side_dist = [](float s, skin_comp::SquishSide side) noexcept -> float {
            if (side == skin_comp::SquishSide::AboveOnly && s < 0.0f) return 1e6f;
            if (side == skin_comp::SquishSide::BelowOnly && s > 0.0f) return 1e6f;
            return std::fabs(s);
        };
        if (on_cuff || on_belt || on_top) {
            skin_comp::apply_garment_contact_ao(
                m, 0u, body_skin_end,
                [&](Vec3 p) noexcept -> float {
                    float d = 1e6f;
                    if (on_top)  d = std::fmin(d, side_dist(p.y - 1.248f, rb_top.side));
                    if (on_belt) d = std::fmin(d, side_dist(p.y - 0.968f, rb_belt.side));
                    if (on_cuff && p.y < 0.80f) {
                        const float sx = bunny_sdf::spine_x_for(p.y, gp);
                        const float cuff_y = ((p.x - sx) >= 0.0f) ? 0.573f : 0.597f;
                        d = std::fmin(d, side_dist(p.y - cuff_y, rb_cuff.side));
                    }
                    return d;
                },
                0.015f, 0.10f, false);
        }
    }

    // Disable legacy bunny fishnets on lower body (Lilith uses sculpted 3D Fresnel sheer stockings!)
    for (std::size_t i = 0; i < body_skin_end; ++i) {
        auto& v = m.vertices[i];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.985f) {
            v.uv = {1.0f, 0.95f};
        }
    }

    skin_comp::ResolvedBandParams rb_cuff_mesh{};
    const bool cuff_active = ctx.compression.find_resolved_band(ctx.compression_bands, "stocking_cuff", rb_cuff_mesh);
    // For AboveOnly, covered leg skin below cuff_y stays smooth (disp=0) while the pinch sits right at the upper lip!
    const float cuff_inset = (cuff_active && rb_cuff_mesh.side == skin_comp::SquishSide::AboveOnly)
        ? (cuff_ov * 0.55f)
        : cuff_ov;

    // 2. Opaque Cutout Bodice, Halter Choker, Gold Spine Chain, Underskirt, Sculpted Stockings, Wing Skeletons & Tail
    append_succubus_bodice_and_cutouts(m, base_body, gp, sp, belt_ov, strap_ov);
    append_underskirt_stockings_and_boots(m, gp, sp, cuff_inset);
    const WingFrameData wf = append_wings_skeleton_and_tail(m, gp, sp);

    // Build sheer tulle veil & wing membranes in canonical space, stored aside so they emit STRICTLY LAST!
    MeshData sheer_pass{};
    append_final_sheer_tulle_and_membranes(sheer_pass, gp, sp, wf);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer_pass, 0u, sheer_pass.vertices.size(), rig);
    }

    // 3. Dedicated Rigged Curved-Spline Arms, Upper-Arm Bands, Diamond-Cutout Sleeves & Articulated 5-Finger Hands
    append_succubus_arms_sleeves_and_hands(m, gp);

    // 4. Barefoot Hovering Feet (default hover_height = 4.5 cm) OR Grounded Gothic Boots (when hover_height == 0)
    const float hover_h = clamp_val(sp.hover_height, 0.0f, 0.12f);
    if (hover_h > 0.005f) {
        sin_ghost::append_bare_hover_feet(m, gp, kMoonSkin, kWineBright);
    } else {
        append_succubus_boots(m, gp);
    }

    // 5. Next-Gen Anime Head, Pointed Ears, Curved Demon Horns & Wing-Cleared Flowing Hair
    const std::size_t head_start = m.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_succubus_head_horns_and_hair(m, gp, sp, fv);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
    }

    // Apply weightless ghostly hover lift to body + sheer pass, then emit floor ripple pool at y = 0.008..0.05 m!
    if (hover_h > 0.004f) {
        sin_ghost::apply_hover_lift(m, hover_h);
        sin_ghost::apply_hover_lift(sheer_pass, hover_h);
        sin_ghost::append_hover_mist_pool(
            sheer_pass, hover_h,
            {0.96f, 0.28f, 0.72f, 0.62f},
            {0.34f, 0.08f, 0.36f, 0.44f}, 1.05f);
    }

    // 6. Append `CHANNEL F2` Sheer Pass STRICTLY LAST (matches linglong_azure.hpp proven 360-deg draw order!)
    sin_ghost::append_mesh_last(m, sheer_pass);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }

    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::succubus
