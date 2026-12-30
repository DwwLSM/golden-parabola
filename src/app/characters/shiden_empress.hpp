#pragma once
// =============================================================================
// src/app/characters/shiden_empress.hpp — "Shiden — Violet Electro Empress"
//   High-Craft Visual Benchmark Showcase Character Testing NextGenAnime Face
//   (Beauty Mark + Violet-Magenta Eyes + Translucent Bangs), CHANNEL F2 Sheer
//   Yoke & Fitted Sleeve, Scalloped CHANNEL F1 Brocade Kimono, CHANNEL M Gold
//   Pauldron/Blossom Hairpiece/Obi Medallion, Braided Ponytail & Violet Halo!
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

namespace gp::app::shiden_empress {

struct ShidenCustomParams {
    float braid_length{1.00f};   // Thick braided ponytail length [0.30 .. 2.40]
    float halo_scale{1.00f};     // Floating violet lightning halo scale [0.00 .. 2.40]
    float tulle_alpha{0.58f};    // Sheer charcoal yoke & fitted sleeve opacity [0.00 .. 1.00]
    float pauldron_scale{1.00f}; // Asymmetric left-shoulder armor pauldron scale [0.00 .. 2.20]
    float skirt_length{0.330f};  // Scalloped kimono skirt drop (m) [0.140 .. 0.850]
    float skirt_width{1.00f};    // Skirt flare & width multiplier [0.50 .. 2.20]
    float tassel_scale{1.00f};   // Hair/collar/pauldron/obi tassels scale [0.00 .. 2.50]
};

// Soft porcelain anime face with luminous violet-magenta gradient eyes,
// starlight catchlights, serene slight smile, AND tiny beauty mark mole under
// her right eye (viewer's left)!
[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.knowing_smile  = false; // Gentle serene slight smile
    r.right_eye_mole = true;  // Signature beauty mark under right eye (viewer's left)
    r.skin_color  = {0.980f, 0.905f, 0.878f, 1.0f}; // Soft warm porcelain
    r.hair_root   = {0.175f, 0.125f, 0.365f, 1.0f}; // Deep indigo-violet
    r.hair_tip    = {0.360f, 0.220f, 0.620f, 1.0f}; // Rich royal amethyst tips
    r.iris_top    = {0.260f, 0.095f, 0.440f};       // Deep imperial indigo-violet
    r.iris_mid    = {0.620f, 0.260f, 0.880f};       // Luminous amethyst-violet
    r.iris_glow   = {0.985f, 0.640f, 0.980f};       // Glowing magenta-lilac crescent
    r.brow_color  = {0.200f, 0.140f, 0.380f};
    r.blush_color = {0.960f, 0.500f, 0.620f};
    r.lip_color   = {0.760f, 0.290f, 0.440f};
    return r;
}

namespace detail {

inline constexpr Vec4 kPorcelain{0.980f, 0.905f, 0.878f, 1.0f};
inline constexpr Vec4 kHairRoot{0.175f, 0.125f, 0.365f, 1.0f};
inline constexpr Vec4 kHairTip{0.360f, 0.220f, 0.620f, 1.0f};
inline constexpr Vec4 kKimonoWhite{0.955f, 0.935f, 0.985f, 1.0f};
inline constexpr Vec4 kLilac{0.785f, 0.675f, 0.945f, 1.0f};
inline constexpr Vec4 kDeepViolet{0.265f, 0.130f, 0.455f, 1.0f};
inline constexpr Vec4 kRoyalPurple{0.440f, 0.215f, 0.690f, 1.0f};
inline constexpr Vec4 kPetalViolet{0.695f, 0.440f, 0.915f, 1.0f};
inline constexpr Vec4 kCharcoalCollar{0.135f, 0.108f, 0.195f, 1.0f};
inline constexpr Vec4 kObsidianArmor{0.105f, 0.088f, 0.158f, 1.0f};
inline constexpr Vec4 kCrimsonObi{0.485f, 0.068f, 0.152f, 1.0f};
inline constexpr Vec4 kCrimsonBright{0.745f, 0.105f, 0.210f, 1.0f};
inline constexpr Vec4 kGold{0.940f, 0.775f, 0.320f, 1.0f};
inline constexpr Vec4 kGoldBright{0.990f, 0.895f, 0.540f, 1.0f};
inline constexpr Vec4 kStockingViolet{0.135f, 0.092f, 0.225f, 1.0f};
inline constexpr Vec4 kHaloViolet{0.720f, 0.360f, 1.000f, 0.82f};
inline constexpr Vec4 kHaloCore{0.960f, 0.820f, 1.000f, 0.95f};

inline constexpr float kChCloth    = 3.92f;
inline constexpr float kChTulle    = 4.78f;
inline constexpr float kChMetal    = 6.00f;
inline constexpr float kChStocking = 7.00f;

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
    if (!hit) return 0.052f;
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

inline void append_torus(
    MeshData& m, Vec3 center, Vec3 axis, float major_r, float minor_r,
    Vec4 col, Vec2 uv, int seg_u = 18, int seg_v = 8)
{
    const Vec3 n = normalize_safe(axis, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize_safe(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = normalize_safe(cross(n, u), {0.0f, 1.0f, 0.0f});
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= seg_u; ++i) {
        const float au = kTwoPi * (static_cast<float>(i) / static_cast<float>(seg_u));
        const Vec3 rad = u * std::cos(au) + v * std::sin(au);
        const Vec3 rc = center + rad * major_r;
        for (int j = 0; j <= seg_v; ++j) {
            const float av = kTwoPi * (static_cast<float>(j) / static_cast<float>(seg_v));
            const Vec3 tn = normalize_safe(rad * std::cos(av) + n * std::sin(av), rad);
            m.vertices.push_back({rc + tn * minor_r, tn, col, uv});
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

// Reusable sculpted hanging tassel (cord + gold cap bead + flared silk skirt)
inline void append_hanging_tassel(
    MeshData& m, Vec3 anchor, Vec3 dir_down, float length_m, float scale,
    Vec4 cord_col, Vec4 tassel_col, Vec2 tassel_uv = {kChCloth, 0.78f})
{
    if (scale <= 0.02f || length_m <= 0.005f) return;
    const Vec3 d = normalize_safe(dir_down, {0.0f, -1.0f, 0.0f});
    const float sc = clamp_val(scale, 0.1f, 2.5f);
    const float cord_l = length_m * 0.48f * sc;
    const float bell_l = length_m * 0.52f * sc;
    const Vec3 p_bead = anchor + d * cord_l;
    const Vec3 p_end  = p_bead + d * bell_l;

    append_tube(m, {anchor, p_bead}, {0.0022f * std::sqrt(sc), 0.0020f * std::sqrt(sc)}, 6,
                cord_col, cord_col, {kChCloth, 0.70f});

    // Gold cap bead (`CHANNEL M`)
    const std::size_t sb = m.vertices.size();
    const float br = 0.0048f * std::sqrt(sc);
    m.add_ellipsoid(p_bead, {br, br * 1.15f, br}, 5, 8, kGold);
    for (std::size_t i = sb; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.92f};

    // Flared silk tassel bundle
    const std::size_t st = m.vertices.size();
    m.add_tapered_limb(p_bead + d * (br * 0.6f), p_end, br * 0.85f, br * 1.75f, 10, tassel_col, true);
    for (std::size_t i = st; i < m.vertices.size(); ++i) m.vertices[i].uv = tassel_uv;
}

// Sculpted 5-petal purple-and-gold electro blossom (for right-side ornate hairpiece!)
inline void append_five_petal_blossom(
    MeshData& m, Vec3 center, Vec3 normal_out, float radius_m, float roll_rad)
{
    const Vec3 n = normalize_safe(normal_out, {-0.6f, 0.2f, 0.75f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize_safe(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = normalize_safe(cross(n, u), {0.0f, 1.0f, 0.0f});

    for (int p = 0; p < 5; ++p) {
        const float ang = roll_rad + kTwoPi * (static_cast<float>(p) / 5.0f);
        const Vec3 p_dir = normalize_safe(u * std::cos(ang) + v * std::sin(ang), u);
        const Vec3 p_lat = normalize_safe(cross(n, p_dir), v);
        // Sculpted slightly cupped almond petal with violet base & lilac-gold tip
        const Vec3 base_p = center + p_dir * (radius_m * 0.16f);
        const Vec3 mid_p  = center + p_dir * (radius_m * 0.62f) + n * (radius_m * 0.16f);
        const Vec3 tip_p  = center + p_dir * (radius_m * 1.05f) + n * (radius_m * 0.24f);
        const float hw = radius_m * 0.34f;
        const Vec3 ml = mid_p - p_lat * hw;
        const Vec3 mr = mid_p + p_lat * hw;
        const Vec3 pn = normalize_safe(n - p_dir * 0.18f, n);

        const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({base_p, pn, kDeepViolet,  {kChCloth, 0.85f}});
        m.vertices.push_back({ml,     pn, kPetalViolet, {kChCloth, 0.88f}});
        m.vertices.push_back({tip_p,  pn, kLilac,       {kChCloth, 0.92f}});
        m.vertices.push_back({mr,     pn, kPetalViolet, {kChCloth, 0.88f}});
        // Front & back faces of sculpted petal
        m.indices.push_back(vb + 0u); m.indices.push_back(vb + 1u); m.indices.push_back(vb + 2u);
        m.indices.push_back(vb + 0u); m.indices.push_back(vb + 2u); m.indices.push_back(vb + 3u);
        m.indices.push_back(vb + 0u); m.indices.push_back(vb + 2u); m.indices.push_back(vb + 1u);
        m.indices.push_back(vb + 0u); m.indices.push_back(vb + 3u); m.indices.push_back(vb + 2u);

        // Delicate gold central petal vein (`CHANNEL M`)
        append_tube(m, {base_p + n * 0.0012f, mid_p + n * 0.0018f}, {radius_m * 0.05f, radius_m * 0.03f},
                    5, kGold, kGoldBright, {kChMetal, 0.92f});
    }
    // Bright gold blossom stamen core (`CHANNEL M`)
    const std::size_t sc = m.vertices.size();
    m.add_ellipsoid(center + n * (radius_m * 0.14f), {radius_m * 0.24f, radius_m * 0.24f, radius_m * 0.20f},
                    5, 8, kGoldBright);
    for (std::size_t i = sc; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.96f};
}

// =============================================================================
// 1. High Mandarin Collar (Gold Trim + Crimson Bow & Tassels), Off-Shoulder
//    Scalloped White-and-Lavender Kimono Bodice + Deep Violet Brocade Band,
//    AND Wide Pleated Crimson Obi + Twisted Purple Cord + Gold Crest Medallion!
// =============================================================================
inline void append_collar_bodice_and_obi(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp, float collar_inset, float obi_inset)
{
    const float ts = clamp_val(sp.tassel_scale, 0.0f, 2.50f);

    // --- 1a. High Dark-Charcoal/Violet Mandarin Collar (`y in [1.366, 1.418]`) + Gold Piping ---
    {
        static constexpr int kCSegs = 36;
        static constexpr int kCRings = 6;
        const float y0 = 1.366f, y1 = 1.418f;
        const float c_off = 0.0046f - collar_inset * 0.65f;
        const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kCRings; ++r) {
            const float tv = static_cast<float>(r) / static_cast<float>(kCRings);
            const float y = lerp_f(y0, y1, tv);
            const bool is_trim = (r == 0 || r == kCRings);
            const Vec4 col = is_trim ? kGold : kCharcoalCollar;
            const Vec2 uv  = is_trim ? Vec2{kChMetal, 0.92f} : Vec2{kChCloth, 0.64f};
            for (int s = 0; s <= kCSegs; ++s) {
                const float th = -kPi + kTwoPi * (static_cast<float>(s) / static_cast<float>(kCSegs));
                const Vec3 p = sample_torso_pt(th, y, c_off + (is_trim ? 0.0010f : 0.0f), gp);
                const Vec3 n = normalize_safe({std::sin(th), 0.0f, std::cos(th)}, {0.0f, 0.0f, 1.0f});
                m.vertices.push_back({p, n, col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kCSegs + 1);
        for (int r = 0; r < kCRings; ++r) {
            for (int s = 0; s < kCSegs; ++s) {
                const uint32_t a = cb + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }

        // Center-front Crimson Braided Bow Knot + Tiny Gold Emblem Bead + Dual Red Tassels!
        const Vec3 p_knot = sample_torso_pt(0.0f, 1.372f, c_off + 0.0075f, gp);
        const std::size_t sg = m.vertices.size();
        m.add_ellipsoid(p_knot, {0.0078f, 0.0078f, 0.0058f}, 5, 8, kGoldBright);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.96f};
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> loop;
            for (int k = 0; k <= 12; ++k) {
                const float a = kTwoPi * (static_cast<float>(k) / 12.0f);
                loop.push_back(p_knot + Vec3{sgn * (0.014f + 0.012f * std::cos(a)), 0.0085f * std::sin(a), 0.0025f});
            }
            append_tube(m, loop, std::vector<float>(loop.size(), 0.0032f), 6,
                        kCrimsonBright, kCrimsonObi, {kChCloth, 0.78f}, false, false);
            append_hanging_tassel(m, p_knot + Vec3{sgn * 0.0085f, -0.005f, 0.002f},
                                  {sgn * 0.22f, -1.0f, 0.14f}, 0.056f, ts, kCrimsonBright, kCrimsonBright);
        }
    }

    // --- 1b. Off-Shoulder White-and-Lavender Scalloped Kimono Bodice + Deep Violet Brocade Band ---
    //     Parametric torso-conforming surface with scalloped lilac-white upper wave neckline + crisp gold piping!
    {
        static constexpr int kBU = 56;
        static constexpr int kBV = 22;
        const float y_bot = 1.035f;
        const float off   = 0.0062f;

        auto eval_scallop_top = [](float th) noexcept -> float {
            // Graceful sweetheart V-dip at center chest + crisp scalloped lilac wave pattern!
            const float abs_th = std::fabs(th);
            const float v_dip = -0.024f * std::exp(-std::pow(abs_th / 0.24f, 2.0f));
            const float back_drop = -0.022f * bunny_sdf::smoothstep_f(1.45f, 2.60f, abs_th);
            const float scallop = 0.0085f * std::fabs(std::cos(th * 6.0f));
            return 1.242f + v_dip + back_drop + scallop;
        };

        std::vector<Vec3> P(static_cast<std::size_t>((kBU + 1) * (kBV + 1)));
        std::vector<Vec3> N(P.size());
        auto at = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kBU + 1) + static_cast<std::size_t>(iu);
        };

        for (int iv = 0; iv <= kBV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kBV); // 0 = bottom, 1 = scalloped top
            for (int iu = 0; iu <= kBU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kBU));
                const float yt = eval_scallop_top(th);
                const float y  = lerp_f(y_bot, yt, tv);
                // Smooth tailored kimono bridge across bust cleavage so cloth reads regal, never vacuum-sucked!
                float r = sample_torso_r(th, y, gp) + off;
                const float front_c = std::exp(-std::pow(th / 0.26f, 2.0f));
                if (front_c > 0.02f && y > 1.12f && y < 1.25f) {
                    const float r_lobe = std::fmax(sample_torso_r(0.28f, y, gp), sample_torso_r(-0.28f, y, gp));
                    r = std::fmax(r, lerp_f(r, r_lobe + off + 0.003f, front_c * 0.58f));
                }
                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);
                P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
            }
        }
        for (int iv = 0; iv <= kBV; ++iv) {
            for (int iu = 0; iu <= kBU; ++iu) {
                const int ium = (iu + kBU - 1) % kBU, iup = (iu + 1) % kBU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kBV, iv + 1);
                const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(P[at(iu, ivp)] - P[at(iu, ivm)], {0.0f, 1.0f, 0.0f});
                N[at(iu, iv)] = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
            }
        }

        const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kBV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kBV);
            for (int iu = 0; iu <= kBU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kBU));
                // Layered kimono palette:
                //   - Top scalloped wave rim (tv >= 0.84): lilac-white trim
                //   - Mid kimono fold (tv in [0.40, 0.84]): crisp white-to-soft-lavender satin with diagonal collar wrap!
                //   - Lower brocade band (tv < 0.40): deep violet floral brocade with subtle gold diamond motifs!
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.72f};
                if (tv >= 0.93f) {
                    col = kGold;
                    uv = {kChMetal, 0.90f};
                } else if (tv >= 0.80f) {
                    col = kLilac;
                    uv = {kChCloth, 0.80f};
                } else if (tv < 0.36f) {
                    const float broc = std::fabs(std::sin(th * 8.0f + tv * 18.0f) * std::sin(th * 8.0f - tv * 18.0f));
                    col = (broc > 0.78f) ? kRoyalPurple : kDeepViolet;
                    uv = {kChCloth, 0.82f};
                } else {
                    // Subtle kimono diagonal crossover overlap line across front chest
                    const float overlap_d = std::fabs(th - (tv - 0.55f) * 0.65f);
                    if (overlap_d < 0.055f) {
                        col = kGold;
                        uv = {kChMetal, 0.88f};
                    } else if (overlap_d < 0.14f) {
                        col = kLilac;
                    } else {
                        col = {
                            lerp_f(kLilac.x, kKimonoWhite.x, bunny_sdf::smoothstep_f(0.38f, 0.68f, tv)),
                            lerp_f(kLilac.y, kKimonoWhite.y, bunny_sdf::smoothstep_f(0.38f, 0.68f, tv)),
                            lerp_f(kLilac.z, kKimonoWhite.z, bunny_sdf::smoothstep_f(0.38f, 0.68f, tv)),
                            1.0f
                        };
                    }
                }
                m.vertices.push_back({P[at(iu, iv)], N[at(iu, iv)], col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kBU + 1);
        for (int iv = 0; iv < kBV; ++iv) {
            for (int iu = 0; iu < kBU; ++iu) {
                const uint32_t a = vb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }

        // Razor-sharp 3D Gold Piping tracing the scalloped neckline wave!
        std::vector<Vec3> pip;
        pip.reserve(kBU + 1u);
        for (int iu = 0; iu <= kBU; ++iu) {
            pip.push_back(P[at(iu, kBV)] + N[at(iu, kBV)] * 0.0022f);
        }
        append_tube(m, pip, std::vector<float>(pip.size(), 0.0026f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
    }

    // --- 1c. Wide Deep-Crimson Pleated Obi Sash (`y in [0.922, 1.056]`) + Twisted Purple Cord +
    //         Gold-and-Violet Crest Medallion in Thick Gold Braided Rope Loop + Dual Tassels + Back Bow! ---
    {
        static constexpr int kOU = 48;
        static constexpr int kOV = 14;
        const float y0 = 0.922f, y1 = 1.056f;
        const float obi_off = 0.0115f - obi_inset * 0.55f;

        const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kOV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kOV);
            const float y = lerp_f(y0, y1, tv);
            // Crisp sculpted horizontal obi pleats
            const float pleat = 0.0026f * std::sin(tv * kTwoPi * 4.0f);
            const bool is_gold_edge = (iv == 0 || iv == kOV);
            const Vec4 col = is_gold_edge ? kGold : ((iv % 3 == 0) ? darken(kCrimsonObi, 0.86f) : kCrimsonObi);
            const Vec2 uv  = is_gold_edge ? Vec2{kChMetal, 0.92f} : Vec2{kChCloth, 0.78f};
            for (int iu = 0; iu <= kOU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kOU));
                const Vec3 p = sample_torso_pt(th, y, obi_off + pleat + (is_gold_edge ? 0.0014f : 0.0f), gp);
                const Vec3 n = normalize_safe({std::sin(th), 0.14f * std::cos(tv * kTwoPi * 4.0f), std::cos(th)}, {0.0f, 0.0f, 1.0f});
                m.vertices.push_back({p, n, col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kOU + 1);
        for (int iv = 0; iv < kOV; ++iv) {
            for (int iu = 0; iu < kOU; ++iu) {
                const uint32_t a = ob + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }

        // Thick Twisted Purple Braided Cord circling the obi at y = 0.988 (2 intertwined helical strands!)
        for (int strand = 0; strand < 2; ++strand) {
            const float phase = static_cast<float>(strand) * kPi;
            std::vector<Vec3> cpts;
            static constexpr int kCS = 64;
            for (int s = 0; s <= kCS; ++s) {
                const float t = static_cast<float>(s) / static_cast<float>(kCS);
                const float th = -kPi + t * kTwoPi;
                const float twist = t * kTwoPi * 16.0f + phase;
                const float dy = 0.0052f * std::sin(twist);
                const float dr = 0.0048f * std::cos(twist);
                cpts.push_back(sample_torso_pt(th, 0.988f + dy, obi_off + 0.0078f + dr, gp));
            }
            const Vec4 scol = (strand == 0) ? kRoyalPurple : kDeepViolet;
            append_tube(m, cpts, std::vector<float>(cpts.size(), 0.0054f), 7, scol, scol, {kChCloth, 0.80f}, false, false);
        }

        // Center-Front Gold-and-Violet Crest Medallion framed inside a Thick Gold Braided Rope Loop + Dual Tassels!
        const Vec3 p_med = sample_torso_pt(0.0f, 0.988f, obi_off + 0.0175f, gp);
        // Thick outer gold braided rope loop framing the medallion (`CHANNEL M`)
        append_torus(m, p_med, {0.0f, 0.0f, 1.0f}, 0.036f, 0.0062f, kGold, {kChMetal, 0.94f}, 24, 8);
        append_torus(m, p_med + Vec3{0.0f, 0.0f, 0.002f}, {0.0f, 0.0f, 1.0f}, 0.026f, 0.0038f, kGoldBright, {kChMetal, 0.96f}, 20, 7);
        // Deep violet inner electro crest disc
        const std::size_t sm = m.vertices.size();
        m.add_ellipsoid(p_med + Vec3{0.0f, 0.0f, 0.001f}, {0.024f, 0.024f, 0.0065f}, 6, 12, kDeepViolet);
        for (std::size_t i = sm; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChCloth, 0.85f};
        // Three gleaming gold electro crest spokes / tomoe emblem inside medallion (`CHANNEL M`)
        for (int k = 0; k < 3; ++k) {
            const float a = kTwoPi * (static_cast<float>(k) / 3.0f) + 0.52f;
            const Vec3 tp = p_med + Vec3{std::cos(a) * 0.012f, std::sin(a) * 0.012f, 0.0068f};
            const std::size_t st = m.vertices.size();
            m.add_ellipsoid(tp, {0.0062f, 0.0062f, 0.0042f}, 4, 7, kGoldBright);
            for (std::size_t i = st; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.96f};
        }
        // Dual Purple & Gold Hanging Tassels below the crest medallion!
        append_hanging_tassel(m, p_med + Vec3{-0.018f, -0.026f, 0.002f}, {-0.14f, -1.0f, 0.08f},
                              0.145f, ts, kRoyalPurple, kRoyalPurple, {kChCloth, 0.82f});
        append_hanging_tassel(m, p_med + Vec3{ 0.018f, -0.026f, 0.002f}, { 0.14f, -1.0f, 0.08f},
                              0.145f, ts, kGold, kGoldBright, {kChMetal, 0.90f});

        // Regal Sculpted Crimson & Violet Back Obi Bow (`theta = pi`)
        const Vec3 p_bow = sample_torso_pt(kPi, 0.988f, obi_off + 0.016f, gp);
        const std::size_t sb = m.vertices.size();
        m.add_ellipsoid(p_bow, {0.028f, 0.032f, 0.022f}, 6, 10, kCrimsonObi);
        for (std::size_t i = sb; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChCloth, 0.78f};
        for (float sgn : {-1.0f, 1.0f}) {
            const std::size_t sw = m.vertices.size();
            m.add_ellipsoid(p_bow + Vec3{sgn * 0.086f, 0.014f, -0.032f},
                            {0.072f, 0.044f, 0.024f}, 7, 12, kCrimsonObi, 0.08f, sgn * 0.36f, sgn * 0.18f);
            for (std::size_t i = sw; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChCloth, 0.80f};
            // Trailing crimson & gold-trimmed obi tail ribbon
            std::vector<Vec3> rpts = {
                p_bow + Vec3{sgn * 0.024f, -0.018f, -0.016f},
                p_bow + Vec3{sgn * 0.068f, -0.145f, -0.068f},
                p_bow + Vec3{sgn * 0.092f, -0.310f, -0.092f}
            };
            append_tube(m, rpts, {0.024f, 0.030f, 0.036f}, 8, kDeepViolet, kRoyalPurple, {kChCloth, 0.82f});
        }
    }
}

// =============================================================================
// 2. Scalloped/Pleated White-and-Lavender Short Kimono Skirt Panels (`CHANNEL F1`
//    + `CHANNEL M` Gold Trim), Sheer Dark-Violet Stockings (`CHANNEL S`), & Boots
// =============================================================================
inline void append_scalloped_skirt_stockings_and_boots(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const ShidenCustomParams& sp)
{
    const float sk_len = clamp_val(sp.skirt_length, 0.140f, 0.850f);
    const float sk_w   = clamp_val(sp.skirt_width,  0.50f,  2.20f);
    const float y_top  = 0.935f;

    // 2a. Outer Pleated White-and-Lavender Scalloped Skirt Layer (360-deg wrapped w/ front kimono split!)
    {
        static constexpr int kSU = 64;
        static constexpr int kSV = 18;
        std::vector<Vec3> P(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        std::vector<Vec3> N(P.size());
        auto at = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kSU + 1) + static_cast<std::size_t>(iu);
        };

        for (int iv = 0; iv <= kSV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kSV); // 0 = waist, 1 = scalloped hem
            for (int iu = 0; iu <= kSU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kSU);
                const float th = -kPi + u * kTwoPi;
                const float abs_th = std::fabs(th);
                // Asymmetric kimono skirt silhouette: slightly shorter front-center reveal, graceful scalloped wave hem!
                const float hi_lo = lerp_f(0.84f, 1.12f, bunny_sdf::smoothstep_f(0.35f, 2.25f, abs_th));
                const float scallop_hem = 0.016f * std::fabs(std::cos(th * 8.0f)) * vd * vd;
                const float y = std::fmax(0.05f, y_top - (sk_len * hi_lo + scallop_hem) * vd);
                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);

                const float r_waist = sample_torso_r(th, y_top, gp) + 0.014f;
                const float flare   = (0.092f * sk_w) * std::pow(vd, 1.18f);
                const float pleat   = 0.012f * std::sin(th * 16.0f) * vd * std::fmin(sk_w, 1.6f);
                const float r_body  = sample_torso_r(th, y, gp) + 0.016f;
                const float r = std::fmax(r_waist + flare + pleat, r_body);
                P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
            }
        }
        for (int iv = 0; iv <= kSV; ++iv) {
            for (int iu = 0; iu <= kSU; ++iu) {
                const int ium = (iu + kSU - 1) % kSU, iup = (iu + 1) % kSU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kSV, iv + 1);
                const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(P[at(iu, ivm)] - P[at(iu, ivp)], {0.0f, 1.0f, 0.0f});
                N[at(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            }
        }

        const uint32_t sb = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kSV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kSV);
            for (int iu = 0; iu <= kSU; ++iu) {
                const float th = -kPi + (static_cast<float>(iu) / static_cast<float>(kSU)) * kTwoPi;
                // Crisp tiered kimono skirt banding: white upper pleats -> lilac mid -> deep violet floral band -> gold scalloped hem!
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.76f};
                if (vd >= 0.93f) {
                    col = kGold;
                    uv = {kChMetal, 0.92f};
                } else if (vd >= 0.74f) {
                    const float floral = std::fabs(std::sin(th * 10.0f) * std::cos(vd * 28.0f));
                    col = (floral > 0.65f) ? kPetalViolet : kDeepViolet;
                    uv = {kChCloth, 0.84f};
                } else if (vd >= 0.45f) {
                    col = kLilac;
                }
                m.vertices.push_back({P[at(iu, iv)], N[at(iu, iv)], col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSU + 1);
        for (int iv = 0; iv < kSV; ++iv) {
            for (int iu = 0; iu < kSU; ++iu) {
                const uint32_t a = sb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                // Outer & dark-violet inner lining
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
        // Dark-violet inner lining back-faces so any upward camera angle looks cleanly finished
        const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kSV; ++iv) {
            for (int iu = 0; iu <= kSU; ++iu) {
                m.vertices.push_back({P[at(iu, iv)] - N[at(iu, iv)] * 0.0025f, N[at(iu, iv)] * -1.0f,
                                      darken(kDeepViolet, 0.72f), {kChCloth, 0.55f}});
            }
        }
        for (int iv = 0; iv < kSV; ++iv) {
            for (int iu = 0; iu < kSU; ++iu) {
                const uint32_t a = ib + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            }
        }
    }

    // 2b. Sleek Sheer Dark-Violet Thigh-High Stockings (`CHANNEL S`) + Gold Top Trim!
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        static constexpr int kLRings = 18;
        static constexpr int kLSegs  = 24;
        const float t_top = 0.25f;
        const float t_bot = 0.94f;
        const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kLRings; ++r) {
            const float u = static_cast<float>(r) / static_cast<float>(kLRings);
            const float t_leg = lerp_f(t_top, t_bot, u);
            Vec3 c{}; float rx = 0.05f, rz = 0.05f;
            bunny_sdf::sample_leg_spline(is_right, t_leg, c, rx, rz, gp);
            const float off = (r == 0) ? 0.0034f : 0.0020f;
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 pos{c.x + ca * (rx + off), c.y, c.z + sa * (rz + off)};
                const Vec3 nrm = normalize_safe({ca / std::fmax(rx, 0.01f), 0.0f, sa / std::fmax(rz, 0.01f)}, {ca, 0.0f, sa});
                m.vertices.push_back({pos, nrm, kStockingViolet, {kChStocking, 0.62f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kLSegs + 1);
        for (int r = 0; r < kLRings; ++r) {
            for (int s = 0; s < kLSegs; ++s) {
                const uint32_t a = lb + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
        // Fine gold cuff ring at stocking top
        Vec3 c_top{}; float rx_t = 0.06f, rz_t = 0.06f;
        bunny_sdf::sample_leg_spline(is_right, t_top, c_top, rx_t, rz_t, gp);
        std::vector<Vec3> tr;
        for (int s = 0; s <= kLSegs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
            tr.push_back({c_top.x + std::cos(ang) * (rx_t + 0.0042f), c_top.y, c_top.z + std::sin(ang) * (rz_t + 0.0042f)});
        }
        append_tube(m, tr, std::vector<float>(tr.size(), 0.0022f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);
    }
}

// Grounded Dark-Violet & Gold Shrine-Empress Heeled Footwear (`y = 0.0 m`)
inline void append_shrine_footwear(MeshData& m, const bunny_sdf::CharacterGeomParams& gp) {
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
        m.add_tapered_limb(tf({0.0f, 0.064f, -0.005f}), tf({0.0f, 0.135f, -0.005f}),
                           arx + 0.0052f, arx + 0.0072f, 14, kObsidianArmor, true);
        m.add_tapered_limb(tf({0.0f, 0.054f, 0.012f}), tf({0.0f, 0.020f, 0.114f}),
                           0.033f, 0.017f, 12, kObsidianArmor, true);
        m.add_ellipsoid(tf({0.0f, 0.016f, 0.118f}), {0.018f, 0.014f, 0.026f}, 6, 10, kObsidianArmor, 0.0f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.006f, 0.082f}), {0.029f, 0.006f, 0.056f}, 5, 8, kDeepViolet, 0.0f, yaw, 0.0f);
        // Sculpted heel resting cleanly at y = 0.0 m
        m.add_tapered_limb(tf({0.0f, 0.066f, -0.022f}), tf({0.0f, 0.005f, -0.030f}),
                           0.0110f, 0.0058f, 8, kObsidianArmor, true);
        bunny_sdf::tag_accessory_range(m, s0, 0.72f);

        // Gleaming gold ankle trim & toe ornament (`CHANNEL M`)
        const std::size_t sg = m.vertices.size();
        m.add_tapered_limb(tf({0.0f, 0.130f, -0.005f}), tf({0.0f, 0.138f, -0.005f}),
                           arx + 0.0088f, arx + 0.0088f, 14, kGold, true);
        m.add_ellipsoid(tf({0.0f, 0.004f, -0.030f}), {0.0062f, 0.004f, 0.0062f}, 4, 6, kGold);
        m.add_ellipsoid(tf({0.0f, 0.034f, 0.086f}), {0.010f, 0.005f, 0.012f}, 4, 7, kGoldBright);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
    }
}

// =============================================================================
// 3. Dedicated Curved-Spline Arms with ASYMMETRIC Sleeves:
//    - Right Arm (`-X`, viewer's left): Off-Shoulder Draped White/Lavender
//      Scalloped Kimono Sleeve + Gold Piping + Deep Violet Lining!
//    - Left Arm (`+X`, viewer's right): Layered Obsidian-and-Gold Armored
//      Shoulder Pauldron (`pauldron_scale`) + Crimson Cord & Tassel + Sleek
//      Fitted Sheer Dark Smoky-Violet Sleeve (`CHANNEL F2`) + Gold Wrist Cuff!
// =============================================================================
inline void append_asymmetric_arms_pauldron_and_sleeves(
    MeshData& m, MeshData& sheer_pass,
    const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp,
    std::span<const skin_comp::CompressionBandDef> bands,
    const skin_comp::SkinCompressionParams& comp_params,
    float cuff_inset)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;
    const float ps = clamp_val(sp.pauldron_scale, 0.0f, 2.20f);
    const float ts = clamp_val(sp.tassel_scale,   0.0f, 2.50f);
    const float ta = clamp_val(sp.tulle_alpha,    0.0f, 1.00f);

    struct AKey { Vec3 c; float r; };
    const std::array<AKey, 6> kBaseR_Side = {{ // side == 0 -> -X (character's RIGHT arm, viewer's LEFT!)
        {{-0.154f, 1.306f, -0.006f}, 0.0335f},
        {{-0.174f, 1.260f, -0.008f}, 0.0305f},
        {{-0.198f, 1.196f, -0.006f}, 0.0272f},
        {{-0.218f, 1.106f,  0.006f}, 0.0242f},
        {{-0.212f, 1.022f,  0.032f}, 0.0218f},
        {{-0.196f, 0.946f,  0.062f}, 0.0178f}
    }};
    const std::array<AKey, 6> kBaseL_Side = {{ // side == 1 -> +X (character's LEFT arm, viewer's RIGHT!)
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

    const auto arm_r = rig_arm(kBaseR_Side);
    const auto arm_l = rig_arm(kBaseL_Side);

    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = 26;
    const std::size_t arm_skin_start = m.vertices.size();

    struct ArmCache {
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        std::array<Vec3, kRings + 1> fu{}, fv{};
    };
    ArmCache caches[2]{};

    for (int side = 0; side < 2; ++side) {
        const float sgn = (side == 0) ? -1.0f : 1.0f;
        const auto& keys = (side == 0) ? arm_r : arm_l;
        auto& ac = caches[side];
        for (int r = 0; r <= kRings; ++r) {
            const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            ac.centers[r] = bunny_sdf::catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            ac.rads[r]    = bunny_sdf::catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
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
        for (int r = 0; r <= kRings; ++r) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                m.vertices.push_back({ac.centers[r] + nrm * ac.rads[r], nrm, kPorcelain, {1.0f, 1.0f}});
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

    // Apply `sleeve_cuff` SkinCompressionPass cleanly on arm skin using actual cuff inner clearance!
    const std::size_t arm_skin_end = m.vertices.size();
    if (!bands.empty() && comp_params.enabled) {
        skin_comp::OverlapColliders arm_col{};
        arm_col.set_band_clearance("sleeve_cuff", 0.0012f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, arm_skin_start, arm_skin_end, bands, comp_params, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &arm_col);
    }

    // --- 3a. Character's RIGHT Arm (`side == 0`, `-X`, viewer's LEFT):
    //         Off-Shoulder Draped White-and-Lavender Kimono Sleeve w/ Scalloped Hem & Gold Trim! ---
    {
        const auto& ac = caches[0];
        static constexpr int kR0 = 3;
        static constexpr int kR1 = 22;
        const uint32_t sb = static_cast<uint32_t>(m.vertices.size());
        for (int r = kR0; r <= kR1; ++r) {
            const float tv = static_cast<float>(r - kR0) / static_cast<float>(kR1 - kR0);
            // Graceful off-shoulder kimono sleeve flaring downward into a sweeping lilac-white drape!
            const float flare_r = lerp_f(0.012f, 0.054f, std::pow(tv, 1.25f));
            const float drop_y  = -0.095f * std::pow(tv, 1.45f);
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                // Extra kimono sleeve drape along bottom-outer underside!
                const float bottom_w = std::fmax(0.0f, -nrm.y);
                const float scallop = (r == kR1) ? (0.0085f * std::fabs(std::cos(ang * 4.0f))) : 0.0f;
                Vec3 pos = ac.centers[r] + nrm * (ac.rads[r] + flare_r + scallop);
                pos.y += drop_y * (0.28f + 0.72f * bottom_w);
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.78f};
                if (r == kR0 || r == kR1) {
                    col = kGold; uv = {kChMetal, 0.92f};
                } else if (tv > 0.76f) {
                    col = kLilac;
                } else if (tv > 0.56f) {
                    col = kDeepViolet;
                }
                m.vertices.push_back({pos, nrm, col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int r = 0; r < (kR1 - kR0); ++r) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = sb + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                // Inner violet kimono lining visible inside sleeve mouth
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            }
        }
        // Sleek dark-violet & gold wrist cuff on right wrist (compressed by `sleeve_cuff`!)
        const Vec3 wc = ac.centers[kRings - 2];
        const float wr = ac.rads[kRings - 2] + 0.0038f - cuff_inset * 0.65f;
        std::vector<Vec3> cband;
        for (int s = 0; s <= 18; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / 18.0f);
            cband.push_back(wc + (ac.fu[kRings - 2] * std::cos(ang) + ac.fv[kRings - 2] * std::sin(ang)) * wr);
        }
        append_tube(m, cband, std::vector<float>(cband.size(), 0.0052f), 7, kDeepViolet, kDeepViolet, {kChCloth, 0.78f}, false, false);
        append_tube(m, cband, std::vector<float>(cband.size(), 0.0022f), 6, kGold, kGold, {kChMetal, 0.92f}, false, false);
    }

    // --- 3b. Character's LEFT Arm (`side == 1`, `+X`, viewer's RIGHT):
    //         Layered Obsidian-and-Gold Armored Shoulder Pauldron (`pauldron_scale`) +
    //         Crimson Braided Cord & Tassel + Fitted Sheer Smoky-Violet Sleeve (`CHANNEL F2`)! ---
    {
        const auto& ac = caches[1];

        // 1) Layered 3-Lame Curved Obsidian & Gold Armored Pauldron on Left Shoulder (`+X`)!
        if (ps > 0.02f) {
            const Vec3 sh_anchor = ac.centers[0] + Vec3{0.012f, 0.024f, 0.002f};
            for (int lame = 0; lame < 3; ++lame) {
                const float lf = static_cast<float>(lame);
                const float y_hi = sh_anchor.y + (0.036f - lf * 0.042f) * ps;
                const float y_lo = y_hi - (0.056f - lf * 0.005f) * ps;
                const float rad_base = (0.056f + lf * 0.011f) * ps;
                const float z_flare  = (0.052f + lf * 0.009f) * ps;
                static constexpr int kPU = 14, kPV = 6;

                const uint32_t pb = static_cast<uint32_t>(m.vertices.size());
                for (int iv = 0; iv <= kPV; ++iv) {
                    const float tv = static_cast<float>(iv) / static_cast<float>(kPV);
                    const float y  = lerp_f(y_hi, y_lo, tv);
                    const float flare = lerp_f(0.84f, 1.16f, tv);
                    const bool is_gold_rim = (iv == 0 || iv == kPV);
                    for (int iu = 0; iu <= kPU; ++iu) {
                        const float tu = static_cast<float>(iu) / static_cast<float>(kPU);
                        // Wraps cleanly over outer left shoulder from front (+Z) around +X to back (-Z)
                        const float ang = lerp_f(-1.28f, 1.28f, tu);
                        const float ca = std::cos(ang), sa = std::sin(ang);
                        const bool side_rim = (iu == 0 || iu == kPU);
                        const bool gold = is_gold_rim || side_rim;
                        const Vec3 off_v{
                            (rad_base * flare * (0.45f + 0.55f * ca)) + (gold ? 0.0018f : 0.0f),
                            0.0f,
                            z_flare * flare * sa
                        };
                        const Vec3 pos{sh_anchor.x + off_v.x - 0.018f * ps, y, sh_anchor.z + off_v.z};
                        const Vec3 nrm = normalize_safe({ca * 0.92f + 0.15f, 0.25f * (1.0f - tv), sa}, {1.0f, 0.2f, 0.0f});
                        m.vertices.push_back({pos, nrm, gold ? kGold : kObsidianArmor,
                                              gold ? Vec2{kChMetal, 0.94f} : Vec2{kChCloth, 0.58f}});
                    }
                }
                const uint32_t stride = static_cast<uint32_t>(kPU + 1);
                for (int iv = 0; iv < kPV; ++iv) {
                    for (int iu = 0; iu < kPU; ++iu) {
                        const uint32_t a = pb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                        const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                        m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                        m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                    }
                }
            }
            // Gold electro crest medallion + hanging crimson braided cord & red tassel on front of pauldron!
            const Vec3 p_crest = sh_anchor + Vec3{0.044f * ps, -0.008f * ps, 0.036f * ps};
            append_torus(m, p_crest, {0.65f, 0.18f, 0.74f}, 0.015f * ps, 0.0032f * ps, kGoldBright, {kChMetal, 0.96f}, 14, 6);
            append_hanging_tassel(m, p_crest + Vec3{0.006f * ps, -0.014f * ps, 0.008f * ps},
                                  {0.18f, -1.0f, 0.12f}, 0.105f, ts * std::sqrt(ps), kCrimsonBright, kCrimsonBright);
        }

        // 2) Sleek Fitted Sheer Dark Smoky-Violet Sleeve (`CHANNEL F2`, emitted into `sheer_pass`!)
        if (ta > 0.02f) {
            const Vec4 sleeve_col{0.140f, 0.095f, 0.240f, clamp_val(ta * 0.94f, 0.06f, 0.92f)};
            const uint32_t sb = static_cast<uint32_t>(sheer_pass.vertices.size());
            static constexpr int kSR0 = 2, kSR1 = 24;
            for (int r = kSR0; r <= kSR1; ++r) {
                const float off = 0.0028f;
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                    const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                    sheer_pass.vertices.push_back({ac.centers[r] + nrm * (ac.rads[r] + off), nrm, sleeve_col, {kChTulle, 0.56f}});
                }
            }
            const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
            for (int r = 0; r < (kSR1 - kSR0); ++r) {
                for (int s = 0; s < kRadialSegs; ++s) {
                    const uint32_t a = sb + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(c); sheer_pass.indices.push_back(d);
                    sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(d); sheer_pass.indices.push_back(b);
                }
            }
        }

        // 3) Crisp Dark-Violet & Gold Satin Wrist Cuff seated in `sleeve_cuff` groove!
        {
            const Vec3 wc = ac.centers[kRings - 2];
            const float wr = ac.rads[kRings - 2] + 0.0040f - cuff_inset * 0.68f;
            std::vector<Vec3> cband, cg1, cg2;
            const Vec3 t_ax = normalize_safe(ac.centers[kRings] - ac.centers[kRings - 4], {0.0f, -1.0f, 0.0f});
            for (int s = 0; s <= 20; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / 20.0f);
                const Vec3 rad = ac.fu[kRings - 2] * std::cos(ang) + ac.fv[kRings - 2] * std::sin(ang);
                cband.push_back(wc + rad * wr);
                cg1.push_back(wc - t_ax * 0.011f + rad * (wr + 0.0012f));
                cg2.push_back(wc + t_ax * 0.011f + rad * (wr + 0.0012f));
            }
            append_tube(m, cband, std::vector<float>(cband.size(), 0.0105f), 8, kDeepViolet, kDeepViolet, {kChCloth, 0.80f}, false, false);
            append_tube(m, cg1,   std::vector<float>(cg1.size(),   0.0024f), 6, kGold, kGold, {kChMetal, 0.94f}, false, false);
            append_tube(m, cg2,   std::vector<float>(cg2.size(),   0.0024f), 6, kGold, kGold, {kChMetal, 0.94f}, false, false);
        }
    }

    // --- 3c. Articulated 5-Finger Porcelain Hands on Both Arms ---
    for (int side = 0; side < 2; ++side) {
        const auto& ac = caches[side];
        const Vec3 wrist = ac.centers[kRings];
        const Vec3 h_dir = normalize_safe(ac.centers[kRings] - ac.centers[kRings - 2], {0.0f, -0.85f, 0.52f});
        const Vec3 h_out = ac.fu[kRings];
        const Vec3 h_lat = normalize_safe(cross(h_dir, h_out), {0.0f, 0.0f, 1.0f});
        const Vec3 palm_c = wrist + h_dir * (0.036f * hs);

        const std::size_t sh = m.vertices.size();
        m.add_tapered_limb(wrist, palm_c + h_dir * (0.022f * hs), 0.0165f * hs, 0.0210f * hs, 10, kPorcelain, true);
        m.add_ellipsoid(palm_c, {0.016f * hs, 0.028f * hs, 0.018f * hs}, 6, 8, kPorcelain);

        static constexpr float kFOff[4] = {-0.0165f, -0.0055f, 0.0060f, 0.0165f};
        static constexpr float kFLen[4] = {0.052f, 0.058f, 0.054f, 0.043f};
        static constexpr float kFRad[4] = {0.0048f, 0.0050f, 0.0047f, 0.0042f};
        static constexpr float kCurl[4] = {0.12f, 0.18f, 0.24f, 0.32f};
        for (int f = 0; f < 4; ++f) {
            const float lat_s = (side == 0 ? 1.0f : -1.0f) * kFOff[f] * hs;
            const float f_len = kFLen[f] * hs * fl;
            const float fr    = kFRad[f] * hs;
            const Vec3 p0 = palm_c + h_dir * (0.028f * hs) + h_lat * lat_s;
            const Vec3 d1 = normalize_safe(h_dir + h_lat * (lat_s * 3.8f) - h_out * (0.14f + kCurl[f] * 0.45f), h_dir);
            const Vec3 p1 = p0 + d1 * (f_len * 0.56f);
            const Vec3 d2 = normalize_safe(d1 - h_out * (0.28f + kCurl[f] * 0.70f), d1);
            const Vec3 p2 = p1 + d2 * (f_len * 0.44f);
            m.add_tapered_limb(p0, p1, fr, fr * 0.84f, 7, kPorcelain, true);
            m.add_tapered_limb(p1, p2, fr * 0.84f, fr * 0.56f, 7, kPorcelain, true);
        }
        {
            const float t_lat = (side == 0 ? -1.0f : 1.0f) * 0.022f * hs;
            const Vec3 t0 = wrist + h_dir * (0.022f * hs) + h_lat * t_lat - h_out * (0.008f * hs);
            const Vec3 t1 = t0 + normalize_safe(h_dir * 0.75f + h_lat * (t_lat * 28.0f) - h_out * 0.25f, h_dir) * (0.026f * hs * fl);
            const Vec3 t2 = t1 + normalize_safe(h_dir * 0.85f - h_out * 0.35f, h_dir) * (0.022f * hs * fl);
            m.add_tapered_limb(t0, t1, 0.0056f * hs, 0.0048f * hs, 7, kPorcelain, true);
            m.add_tapered_limb(t1, t2, 0.0048f * hs, 0.0034f * hs, 7, kPorcelain, true);
        }
        bunny_sdf::tag_accessory_range(m, sh, 0.16f);
    }
}

// =============================================================================
// 4. NextGenAnime Head, Deep Indigo-Violet Hair w/ Wispy Translucent Bangs,
//    Left-Cheek Framing Lock (`+X`), Ornate Right-Side Gold Crescent Hairpiece
//    with Two 5-Petal Blossoms & Gold Tassel (`-X`), & Thick Braided Ponytail!
// =============================================================================
inline void append_head_hair_ornament_and_braid(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp, bunny_head::AnimeFaceVariant face_variant)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    const float bl = clamp_val(sp.braid_length, 0.30f, 2.40f);
    const float ts = clamp_val(sp.tassel_scale, 0.0f,  2.50f);

    const auto hrec = face_recipe(face_variant);
    bunny_head::append_sculpted_anime_head(m, head_c, hrec);

    // 4a. Deep Indigo-Violet Hair Crown Cap (cleanly clears front face!)
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.009f}, {0.108f, 0.107f, 0.111f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.530f, hz - 0.040f}, {0.102f, 0.086f, 0.088f}, 8, 12, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            const float t = clamp_val((1.68f - m.vertices[i].pos.y) / 0.26f, 0.0f, 1.0f);
            m.vertices[i].uv = {2.0f, t};
        }
    }

    // 4b. Wispy Hair-over-Eyebrow Bangs (`brow_trans = true` in NextGenAnime!)
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[11] = {
            {{ 0.004f, 1.662f, 0.036f}, { 0.009f, 1.645f, 0.098f}, { 0.002f, 1.590f, 0.116f}, {-0.008f, 1.522f, 0.113f}, 0.011f, 0.010f, 0.0012f, 0.0042f},
            {{-0.016f, 1.662f, 0.035f}, {-0.024f, 1.644f, 0.097f}, {-0.022f, 1.596f, 0.114f}, {-0.015f, 1.544f, 0.110f}, 0.012f, 0.011f, 0.0014f, 0.0044f},
            {{ 0.022f, 1.661f, 0.034f}, { 0.032f, 1.642f, 0.096f}, { 0.028f, 1.596f, 0.113f}, { 0.018f, 1.548f, 0.109f}, 0.013f, 0.012f, 0.0014f, 0.0044f},
            {{-0.038f, 1.656f, 0.030f}, {-0.052f, 1.635f, 0.091f}, {-0.052f, 1.590f, 0.108f}, {-0.045f, 1.552f, 0.106f}, 0.017f, 0.015f, 0.0020f, 0.0052f},
            {{ 0.040f, 1.656f, 0.030f}, { 0.056f, 1.635f, 0.090f}, { 0.056f, 1.590f, 0.107f}, { 0.048f, 1.548f, 0.105f}, 0.018f, 0.016f, 0.0020f, 0.0052f},
            {{-0.058f, 1.648f, 0.022f}, {-0.080f, 1.622f, 0.080f}, {-0.084f, 1.570f, 0.097f}, {-0.074f, 1.518f, 0.095f}, 0.020f, 0.018f, 0.0024f, 0.0055f},
            {{ 0.060f, 1.648f, 0.022f}, { 0.082f, 1.622f, 0.080f}, { 0.086f, 1.572f, 0.097f}, { 0.078f, 1.522f, 0.095f}, 0.020f, 0.018f, 0.0024f, 0.0055f},
            {{-0.074f, 1.636f, 0.014f}, {-0.098f, 1.602f, 0.066f}, {-0.102f, 1.544f, 0.082f}, {-0.092f, 1.484f, 0.080f}, 0.021f, 0.019f, 0.0026f, 0.0056f},
            {{ 0.074f, 1.636f, 0.014f}, { 0.098f, 1.602f, 0.066f}, { 0.102f, 1.544f, 0.082f}, { 0.094f, 1.482f, 0.080f}, 0.021f, 0.019f, 0.0026f, 0.0056f},
            {{-0.022f, 1.668f, 0.024f}, {-0.032f, 1.652f, 0.092f}, {-0.030f, 1.612f, 0.114f}, {-0.022f, 1.574f, 0.112f}, 0.012f, 0.010f, 0.0015f, 0.0040f},
            {{ 0.024f, 1.668f, 0.024f}, { 0.034f, 1.652f, 0.092f}, { 0.032f, 1.612f, 0.114f}, { 0.024f, 1.574f, 0.112f}, 0.012f, 0.010f, 0.0015f, 0.0040f}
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

    // 4c. Long Slender Signature Face-Framing Lock on Her LEFT Cheek (`+X`, Viewer's RIGHT!)
    //     + Shorter Framing Lock on Right Temple (`-X`, framing the ornate hairpiece!)
    {
        bunny_head::add_hair_ribbon(m,
            {hx + 0.084f, 1.618f, hz + 0.022f},
            {hx + 0.112f, 1.525f, hz + 0.068f},
            {hx + 0.098f, 1.410f, hz + 0.082f},
            {hx + 0.086f, 1.255f, hz + 0.092f},
            normalize_safe({0.72f, 0.05f, 0.70f}, {1.0f, 0.0f, 0.0f}),
            0.017f, 0.014f, 0.0022f, 0.0052f, 14, kHairRoot, kHairTip);
        // Subtle companion wisp on left cheek
        bunny_head::add_hair_ribbon(m,
            {hx + 0.088f, 1.610f, hz + 0.010f},
            {hx + 0.120f, 1.512f, hz + 0.050f},
            {hx + 0.114f, 1.415f, hz + 0.062f},
            {hx + 0.104f, 1.325f, hz + 0.068f},
            normalize_safe({0.82f, 0.05f, 0.56f}, {1.0f, 0.0f, 0.0f}),
            0.014f, 0.012f, 0.0018f, 0.0046f, 12, kHairRoot, kHairTip);
        // Right temple framing lock (`-X`, tucked gracefully under blossom hairpiece!)
        bunny_head::add_hair_ribbon(m,
            {hx - 0.084f, 1.616f, hz + 0.020f},
            {hx - 0.108f, 1.535f, hz + 0.062f},
            {hx - 0.098f, 1.460f, hz + 0.066f},
            {hx - 0.086f, 1.395f, hz + 0.054f},
            normalize_safe({-0.72f, 0.05f, 0.70f}, {-1.0f, 0.0f, 0.0f}),
            0.016f, 0.013f, 0.0020f, 0.0048f, 12, kHairRoot, kHairTip);
    }

    // 4d. Ornate Gold Crescent/Fan-Shaped Hairpiece on Right Side of Head (`-X`, Viewer's LEFT!)
    //     Decorated with TWO Sculpted Purple-and-Gold 5-Petal Blossoms & Hanging Gold Tassel!
    {
        const Vec3 hp_root{hx - 0.098f, 1.612f, hz + 0.010f};
        const Vec3 hp_n = normalize_safe({-0.68f, 0.24f, 0.70f}, {-1.0f, 0.0f, 0.0f});

        // Sculpted Gold Crescent / Fan Arc (`CHANNEL M`) sweeping elegantly outward & upward from right temple!
        std::vector<Vec3> arc_outer, arc_inner;
        static constexpr int kArcSegs = 14;
        for (int i = 0; i <= kArcSegs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kArcSegs);
            const float ang = lerp_f(-0.45f, 1.65f, t);
            const float r_o = 0.072f * (0.76f + 0.28f * std::sin(t * kPi));
            const float r_i = 0.044f;
            arc_outer.push_back(hp_root + Vec3{-0.012f - std::cos(ang) * r_o * 0.85f,
                                                std::sin(ang) * r_o,
                                               -0.014f + std::cos(ang) * r_o * 0.42f});
            arc_inner.push_back(hp_root + Vec3{-0.006f - std::cos(ang) * r_i * 0.85f,
                                                std::sin(ang) * r_i,
                                               -0.008f + std::cos(ang) * r_i * 0.42f});
        }
        // Solid gold fan web between inner and outer crescent arcs
        const uint32_t fb = static_cast<uint32_t>(m.vertices.size());
        for (int i = 0; i <= kArcSegs; ++i) {
            m.vertices.push_back({arc_inner[static_cast<std::size_t>(i)], hp_n, kGold, {kChMetal, 0.92f}});
            m.vertices.push_back({arc_outer[static_cast<std::size_t>(i)], hp_n, kGoldBright, {kChMetal, 0.96f}});
        }
        for (int i = 0; i < kArcSegs; ++i) {
            const uint32_t a = fb + static_cast<uint32_t>(i * 2);
            m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
            m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
            m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
            m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
        }
        append_tube(m, arc_outer, std::vector<float>(arc_outer.size(), 0.0034f), 6, kGoldBright, kGold, {kChMetal, 0.96f});
        // Gold hairpin spike extending gracefully from behind the fan
        append_tube(m, {hp_root + Vec3{0.01f, -0.01f, -0.01f}, hp_root + Vec3{-0.088f, 0.068f, -0.024f}},
                    {0.0035f, 0.0014f}, 6, kGold, kGoldBright, {kChMetal, 0.95f});

        // Two Sculpted Purple-and-Gold 5-Petal Blossoms nestled along the gold crescent!
        append_five_petal_blossom(m, hp_root + Vec3{-0.028f, 0.028f, 0.020f}, hp_n, 0.030f, 0.25f);
        append_five_petal_blossom(m, hp_root + Vec3{-0.018f, -0.014f, 0.024f}, hp_n, 0.023f, 0.88f);

        // Hanging Gold Tassel dangling gracefully beside her right cheek (`-X`)!
        append_hanging_tassel(m, hp_root + Vec3{-0.024f, -0.030f, 0.018f},
                              {-0.12f, -1.0f, 0.06f}, 0.115f, ts, kGold, kGoldBright, {kChMetal, 0.92f});
    }

    // 4e. Thick Sculpted Braided Ponytail (`braid_length`) Draped Behind Her Shoulder & Back!
    {
        // Back hair sweep gathering cleanly into the braid tie at nape (`y = 1.48, z = -0.105`)
        const Vec3 tie_p{hx, 1.485f, hz - 0.110f};
        for (float sgn : {-1.0f, 1.0f}) {
            bunny_head::add_hair_ribbon(m,
                {hx + sgn * 0.065f, 1.600f, hz - 0.055f},
                {hx + sgn * 0.058f, 1.545f, hz - 0.102f},
                {hx + sgn * 0.030f, 1.505f, hz - 0.112f},
                tie_p + Vec3{sgn * 0.008f, -0.010f, 0.0f},
                normalize_safe({sgn * 0.4f, 0.1f, -0.9f}, {0.0f, 0.0f, -1.0f}),
                0.032f, 0.028f, 0.014f, 0.008f, 10, kHairRoot, kHairRoot);
        }

        // Gold & violet hair tie cuff at nape
        append_torus(m, tie_p, {0.0f, 0.85f, 0.52f}, 0.026f, 0.0055f, kGold, {kChMetal, 0.94f}, 16, 7);

        // Thick sculpted braided plait built from alternating overlapping left/right hair lobes!
        const float drop = 0.72f * bl;
        const Vec3 b0 = tie_p + Vec3{0.0f, -0.015f, -0.008f};
        const Vec3 b1 = tie_p + Vec3{0.032f, -drop * 0.30f, -0.062f};
        const Vec3 b2 = tie_p + Vec3{0.068f, -drop * 0.68f, -0.055f};
        const Vec3 b3 = tie_p + Vec3{0.042f, -drop,         -0.028f};

        const int n_plaits = std::clamp(static_cast<int>(std::round(15.0f * std::sqrt(bl))), 8, 28);
        for (int i = 0; i < n_plaits; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(n_plaits);
            const Vec3 c  = bunny_head::eval_cubic_bezier(b0, b1, b2, b3, t);
            const float sgn = (i % 2 == 0) ? -1.0f : 1.0f;
            const float w_plait = lerp_f(0.042f, 0.024f, t * 0.85f);
            const float h_plait = (drop / static_cast<float>(n_plaits)) * 0.92f;
            const Vec4 hc{
                lerp_f(kHairRoot.x, kHairTip.x, t),
                lerp_f(kHairRoot.y, kHairTip.y, t),
                lerp_f(kHairRoot.z, kHairTip.z, t),
                1.0f
            };
            const std::size_t vs = m.vertices.size();
            m.add_ellipsoid(c + Vec3{sgn * w_plait * 0.42f, 0.0f, -0.004f},
                            {w_plait * 0.68f, std::fmax(0.022f, h_plait), w_plait * 0.58f},
                            6, 10, hc, 0.14f, 0.0f, sgn * 0.48f);
            for (std::size_t k = vs; k < m.vertices.size(); ++k) {
                m.vertices[k].uv = {2.0f, t};
            }
        }
        // Lower gold braid ribbon clasp + flared silky hair tip ribbons!
        append_torus(m, b3 + Vec3{0.0f, 0.014f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.022f, 0.0048f, kGold, {kChMetal, 0.94f}, 14, 6);
        for (int s = -1; s <= 1; ++s) {
            const float sf = static_cast<float>(s);
            bunny_head::add_hair_ribbon(m,
                b3 + Vec3{sf * 0.008f, 0.008f, 0.0f},
                b3 + Vec3{sf * 0.024f, -0.065f, -0.016f},
                b3 + Vec3{sf * 0.036f, -0.145f, -0.012f},
                b3 + Vec3{sf * 0.028f, -0.220f,  0.006f},
                {sf * 0.35f, 0.1f, -0.92f},
                0.016f, 0.022f, 0.003f, 0.0065f, 10, kHairTip, kPetalViolet);
        }
    }
}

// =============================================================================
// 5. FINAL `CHANNEL F2` SHEER PASS (Emitted STRICTLY LAST!)
//    - Semi-Sheer Dark Smoky-Charcoal Yoke spanning Collarbones/Upper Chest
//    - Floating Glowing Violet Lightning Halo (`uv = {4.85, 2.0}`, Emissive!)
// =============================================================================
inline void append_sheer_yoke_and_violet_halo(
    MeshData& sheer_pass, const bunny_sdf::CharacterGeomParams& gp, const ShidenCustomParams& sp)
{
    const float ta = clamp_val(sp.tulle_alpha, 0.0f, 1.0f);
    const float hs = clamp_val(sp.halo_scale,  0.0f, 2.40f);

    // 5a. Semi-Sheer Dark Smoky-Charcoal Tulle/Mesh Yoke (`y in [1.224, 1.372]`)
    if (ta > 0.02f) {
        static constexpr int kYU = 44;
        static constexpr int kYV = 10;
        const Vec4 yoke_col{0.115f, 0.092f, 0.175f, clamp_val(ta * 0.92f, 0.06f, 0.90f)};
        const uint32_t yb = static_cast<uint32_t>(sheer_pass.vertices.size());
        for (int iv = 0; iv <= kYV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kYV);
            for (int iu = 0; iu <= kYU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kYU));
                const float abs_th = std::fabs(th);
                const float v_dip = -0.024f * std::exp(-std::pow(abs_th / 0.24f, 2.0f));
                const float back_drop = -0.022f * bunny_sdf::smoothstep_f(1.45f, 2.60f, abs_th);
                const float y_lo = 1.236f + v_dip + back_drop;
                const float y_hi = 1.370f;
                const float y = lerp_f(y_lo, y_hi, tv);
                const Vec3 p = sample_torso_pt(th, y, 0.0038f, gp);
                const Vec3 n = normalize_safe({std::sin(th), 0.25f, std::cos(th)}, {0.0f, 0.2f, 1.0f});
                sheer_pass.vertices.push_back({p, n, yoke_col, {kChTulle, 0.48f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kYU + 1);
        for (int iv = 0; iv < kYV; ++iv) {
            for (int iu = 0; iu < kYU; ++iu) {
                const uint32_t a = yb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(c); sheer_pass.indices.push_back(d);
                sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(d); sheer_pass.indices.push_back(b);
            }
        }
    }

    // 5b. Floating Glowing Violet Lightning Halo (`uv = {4.85f, 2.0f}` -> Emissive Zero-Outline VFX!)
    if (hs > 0.02f) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.46f, gp), 1.490f, bunny_sdf::spine_z_for(1.46f, gp) - 0.215f};
        const float r_main = 0.345f * hs;
        const float r_inner = 0.312f * hs;
        const Vec2 uv_halo{4.85f, 2.0f}; // Emissive translucent halo sub-mode in CHANNEL F2!

        // Outer luminous violet ring & crisp bright inner filament
        append_torus(sheer_pass, hc, {0.0f, 0.0f, 1.0f}, r_main,  0.0115f * std::sqrt(hs), kHaloViolet, uv_halo, 44, 8);
        append_torus(sheer_pass, hc, {0.0f, 0.0f, 1.0f}, r_inner, 0.0045f * std::sqrt(hs), kHaloCore,   uv_halo, 40, 6);

        // Top-Center (12 o'clock) Luminous Diamond Electro Crest Emblem!
        const Vec3 top_c = hc + Vec3{0.0f, r_main + 0.012f * hs, 0.006f};
        const float dw = 0.048f * hs;
        const float dh = 0.068f * hs;
        const float dz = 0.010f * std::sqrt(hs);
        const uint32_t db = static_cast<uint32_t>(sheer_pass.vertices.size());
        sheer_pass.vertices.push_back({top_c + Vec3{0.0f,  0.0f,  dz}, {0.0f, 0.0f,  1.0f}, kHaloCore,   uv_halo});
        sheer_pass.vertices.push_back({top_c + Vec3{0.0f,  0.0f, -dz}, {0.0f, 0.0f, -1.0f}, kHaloCore,   uv_halo});
        sheer_pass.vertices.push_back({top_c + Vec3{0.0f,   dh,  0.0f}, {0.0f,  1.0f, 0.0f}, kHaloViolet, uv_halo});
        sheer_pass.vertices.push_back({top_c + Vec3{  dw,  0.0f, 0.0f}, { 1.0f, 0.0f, 0.0f}, kHaloViolet, uv_halo});
        sheer_pass.vertices.push_back({top_c + Vec3{0.0f,  -dh,  0.0f}, {0.0f, -1.0f, 0.0f}, kHaloViolet, uv_halo});
        sheer_pass.vertices.push_back({top_c + Vec3{ -dw,  0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, kHaloViolet, uv_halo});
        const uint32_t dtris[8][3] = {
            {0, 2, 5}, {0, 3, 2}, {0, 4, 3}, {0, 5, 4},
            {1, 5, 2}, {1, 2, 3}, {1, 3, 4}, {1, 4, 5}
        };
        for (const auto& tr : dtris) {
            sheer_pass.indices.push_back(db + tr[0]);
            sheer_pass.indices.push_back(db + tr[1]);
            sheer_pass.indices.push_back(db + tr[2]);
        }

        // 6 Glowing Crescent / Tomoe Nodes Spaced Symmetrically Around the Halo Arc!
        for (int k = 1; k <= 6; ++k) {
            const float ang = 0.5f * kPi + kTwoPi * (static_cast<float>(k) / 7.0f);
            const Vec3 np = hc + Vec3{std::cos(ang) * r_main, std::sin(ang) * r_main, 0.004f};
            const float nr = 0.024f * hs;
            append_torus(sheer_pass, np, {0.0f, 0.0f, 1.0f}, nr, 0.0065f * std::sqrt(hs), kHaloCore, uv_halo, 14, 6);
            const std::size_t sc = sheer_pass.vertices.size();
            sheer_pass.add_ellipsoid(np + Vec3{std::cos(ang) * nr * 0.35f, std::sin(ang) * nr * 0.35f, 0.0f},
                                     {nr * 0.55f, nr * 0.55f, 0.008f * std::sqrt(hs)}, 4, 7, kHaloViolet);
            for (std::size_t i = sc; i < sheer_pass.vertices.size(); ++i) sheer_pass.vertices[i].uv = uv_halo;
        }
    }
}

} // namespace detail

// =============================================================================
// Top-Level Builder Registered in CharacterRegistry (`shiden_empress`)
// =============================================================================
[[nodiscard]] inline MeshData build_shiden_empress(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    ShidenCustomParams sp{};
    sp.braid_length   = ctx.custom_param("braid_length",   1.00f);
    sp.halo_scale     = ctx.custom_param("halo_scale",     1.00f);
    sp.tulle_alpha    = ctx.custom_param("tulle_alpha",    0.58f);
    sp.pauldron_scale = ctx.custom_param("pauldron_scale", 1.00f);
    sp.skirt_length   = ctx.custom_param("skirt_length",   0.330f);
    sp.skirt_width    = ctx.custom_param("skirt_width",    1.00f);
    sp.tassel_scale   = ctx.custom_param("tassel_scale",   1.00f);

    // 1. Shared SDF base body -> strip legacy tray arms -> apply warm porcelain skin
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
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) v.color = kPorcelain;
    }

    // 1b. Selective SkinCompressionPass passing ACTUAL rendered inner clearances (`obi_waist_rim`, `collar_rim`)!
    static constexpr float kShidenCollarClear = 0.0026f;
    static constexpr float kShidenObiClear    = 0.0055f;
    static constexpr float kShidenCuffClear   = 0.0012f;
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders shiden_col{};
        shiden_col.set_band_clearance("collar_rim",    kShidenCollarClear);
        shiden_col.set_band_clearance("obi_waist_rim", kShidenObiClear);
        shiden_col.set_band_clearance("sleeve_cuff",   kShidenCuffClear);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, body_skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &shiden_col);
    }

    // Grounding Contact AO right under active collar/obi rims (strictly gated on POSITIVE overlap > 0!)
    const float collar_ov = ctx.compression.query_band_overlap(ctx.compression_bands, "collar_rim",    kShidenCollarClear);
    const float obi_ov    = ctx.compression.query_band_overlap(ctx.compression_bands, "obi_waist_rim", kShidenObiClear);
    const float cuff_ov   = ctx.compression.query_band_overlap(ctx.compression_bands, "sleeve_cuff",   kShidenCuffClear);
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        const bool on_col = collar_ov > 1e-6f;
        const bool on_obi = obi_ov    > 1e-6f;
        if (on_col || on_obi) {
            skin_comp::apply_garment_contact_ao(
                m, 0u, body_skin_end,
                [&](Vec3 p) noexcept -> float {
                    float d = 1e6f;
                    if (on_col) d = std::fmin(d, std::fabs(p.y - 1.388f));
                    if (on_obi) d = std::fmin(d, std::fabs(p.y - 0.990f));
                    return d;
                },
                0.015f, 0.11f, false);
        }
    }

    // Disable legacy bunny fishnets (Shiden wears sculpted CHANNEL S dark-violet sheer stockings!)
    for (std::size_t i = 0; i < body_skin_end; ++i) {
        auto& v = m.vertices[i];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.985f) {
            v.uv = {1.0f, 0.95f};
        }
    }

    const float collar_inset = (collar_ov > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "collar_rim") : 0.0f;
    const float obi_inset    = (obi_ov    > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "obi_waist_rim") : 0.0f;
    const float cuff_inset   = (cuff_ov   > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "sleeve_cuff") : 0.0f;

    // 2. High Collar, Scalloped Off-Shoulder Kimono Bodice, Crimson Pleated Obi & Crest, Skirt & Stockings
    append_collar_bodice_and_obi(m, gp, sp, collar_inset, obi_inset);
    append_scalloped_skirt_stockings_and_boots(m, gp, sp);

    // Build sheer yoke + glowing violet halo in canonical space; emit STRICTLY LAST!
    MeshData sheer_pass{};
    append_sheer_yoke_and_violet_halo(sheer_pass, gp, sp);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer_pass, 0u, sheer_pass.vertices.size(), rig);
    }

    // 3. Asymmetric Arms (Right Draped Kimono Sleeve; Left Obsidian-Gold Pauldron + Sheer Fitted Sleeve!)
    append_asymmetric_arms_pauldron_and_sleeves(m, sheer_pass, gp, sp, ctx.compression_bands, ctx.compression, cuff_inset);

    // 4. Grounded Dark-Violet & Gold Footwear (`y = 0.0 m`)
    append_shrine_footwear(m, gp);

    // 5. Next-Gen Anime Head (Beauty Mark!), Translucent Bangs, Left-Cheek Lock,
    //    Ornate Right-Side Gold Crescent & 5-Petal Blossoms + Thick Braided Ponytail!
    const std::size_t head_start = m.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_ornament_and_braid(m, gp, sp, fv);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
    }

    // 6. Emit `CHANNEL F2` Sheer Pass (Sheer Yoke + Fitted Sleeve + Glowing Violet Halo) STRICTLY LAST!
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

} // namespace gp::app::shiden_empress
