#pragma once
// =============================================================================
// src/app/characters/shiden_empress.hpp — "Shiden — Violet Electro Empress"
//   Reference-Guided High-Craft Overhaul & Full 18-Parameter Live Studio Suite:
//   - High Charcoal Mandarin Collar w/ Front V-Notch, Gold Piping & Crimson Bow
//   - Twin Sheer Smoky-Charcoal Shoulder-Cap Yokes + Open Bare-Skin Keyhole
//     (SDF-projected via evaluate_body_sdf for strict positive clearance)
//   - Diagonal Crossed V-Wrap Off-Shoulder Kimono Bodice (porcelain-white to
//     soft lilac silk, 3D scalloped cloud-wave lapel trim & fine gold piping)
//   - Pleated Crimson Obi, Twisted Obijime Cord, Ornate Mitsudomoe Medallion
//     (figure-8 gold cord, striped ribbon wings, pearl drop & twin tassels),
//     Crisp Folded Back Obi-Musubi Bow & Skirt-Hugging Trailing Violet Sashes
//   - Seamless High-Res Pleated Kimono Skirt seated inside the lower obi rim
//   - Continuous Draped Right Furisode Sleeve & Seated Winged Left Pauldron
//     w/ Independent Sheer Fitted Left Sleeve & Poised 5-Finger Hands
//   - Volumetric Crown Hair, Layered Feathered Bangs, Fan-Crescent Kanzashi
//     (3D pleated folding fan + gold crescent blade + twin blossoms + tassel),
//     and Continuous 3-Strand Interwoven Back Braid routed strictly behind bow
//   - Crackling Jagged Lightning-Arc Halo w/ Eye-Diamond Mitsudomoe Crown Crest
//   - Adjustable Sheer-to-Opaque Stockings seated flush into Shrine Boots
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
    // Existing 7 parameters (preserved verbatim)
    float braid_length{1.00f};        // [0.30 .. 2.40]
    float halo_scale{1.00f};          // [0.00 .. 2.40]
    float tulle_alpha{0.58f};         // [0.00 .. 1.00] Sheer shoulder yoke opacity
    float pauldron_scale{1.00f};      // [0.00 .. 2.20]
    float skirt_length{0.330f};       // [0.140 .. 0.850]
    float skirt_width{1.00f};         // [0.50 .. 2.20]
    float tassel_scale{1.00f};        // [0.00 .. 2.50]

    // New 11 live parameters
    float keyhole_openness{1.00f};    // [0.00 .. 1.60] Open chest keyhole & V-neck reveal
    float collar_height{1.00f};       // [0.00 .. 1.50] Mandarin collar & front bow scale
    float sleeve_flare{1.00f};        // [0.40 .. 2.00] Right furisode sleeve drape width
    float sleeve_sheer_alpha{0.58f};  // [0.00 .. 1.00] Independent left sheer sleeve opacity
    float obi_bow_scale{1.00f};       // [0.00 .. 2.00] Back folded obi bow & tail sashes
    float obi_medallion_scale{1.00f}; // [0.00 .. 2.00] Front gold medallion, fig-8 cord & wings
    float kanzashi_scale{1.00f};      // [0.00 .. 2.00] Folding fan + crescent blade + blossoms
    float braid_thickness{1.00f};     // [0.50 .. 1.80] Interwoven back braid fullness
    float braid_side_sweep{0.00f};    // [-1.00 .. 1.00] Sweep braid left/right over rear shoulder
    float halo_jaggedness{1.00f};     // [0.00 .. 2.00] Lightning-arc crackle amplitude
    float stocking_alpha{0.78f};      // [0.00 .. 1.00] Sheer dark-violet stocking opacity
};

[[nodiscard]] inline ShidenCustomParams sanitize_params(ShidenCustomParams sp) noexcept {
    auto cl = [](float v, float lo, float hi, float def) noexcept -> float {
        return std::isfinite(v) ? clamp_val(v, lo, hi) : def;
    };
    sp.braid_length        = cl(sp.braid_length,        0.30f,  2.40f, 1.00f);
    sp.halo_scale          = cl(sp.halo_scale,          0.00f,  2.40f, 1.00f);
    sp.tulle_alpha         = cl(sp.tulle_alpha,         0.00f,  1.00f, 0.58f);
    sp.pauldron_scale      = cl(sp.pauldron_scale,      0.00f,  2.20f, 1.00f);
    sp.skirt_length        = cl(sp.skirt_length,        0.140f, 0.850f, 0.330f);
    sp.skirt_width         = cl(sp.skirt_width,         0.50f,  2.20f, 1.00f);
    sp.tassel_scale        = cl(sp.tassel_scale,        0.00f,  2.50f, 1.00f);
    sp.keyhole_openness    = cl(sp.keyhole_openness,    0.00f,  1.60f, 1.00f);
    sp.collar_height       = cl(sp.collar_height,       0.00f,  1.50f, 1.00f);
    sp.sleeve_flare        = cl(sp.sleeve_flare,        0.40f,  2.00f, 1.00f);
    sp.sleeve_sheer_alpha  = cl(sp.sleeve_sheer_alpha,  0.00f,  1.00f, 0.58f);
    sp.obi_bow_scale       = cl(sp.obi_bow_scale,       0.00f,  2.00f, 1.00f);
    sp.obi_medallion_scale = cl(sp.obi_medallion_scale, 0.00f,  2.00f, 1.00f);
    sp.kanzashi_scale      = cl(sp.kanzashi_scale,      0.00f,  2.00f, 1.00f);
    sp.braid_thickness     = cl(sp.braid_thickness,     0.50f,  1.80f, 1.00f);
    sp.braid_side_sweep    = cl(sp.braid_side_sweep,   -1.00f,  1.00f, 0.00f);
    sp.halo_jaggedness     = cl(sp.halo_jaggedness,     0.00f,  2.00f, 1.00f);
    sp.stocking_alpha      = cl(sp.stocking_alpha,      0.00f,  1.00f, 0.78f);
    return sp;
}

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
    r.hair_root   = {0.168f, 0.118f, 0.358f, 1.0f}; // Deep indigo-violet
    r.hair_tip    = {0.375f, 0.230f, 0.635f, 1.0f}; // Rich royal amethyst tips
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
inline constexpr Vec4 kHairRoot{0.168f, 0.118f, 0.358f, 1.0f};
inline constexpr Vec4 kHairMid{0.265f, 0.168f, 0.495f, 1.0f};
inline constexpr Vec4 kHairTip{0.375f, 0.230f, 0.635f, 1.0f};
inline constexpr Vec4 kKimonoWhite{0.962f, 0.946f, 0.988f, 1.0f};
inline constexpr Vec4 kSoftLilac{0.855f, 0.780f, 0.968f, 1.0f};
inline constexpr Vec4 kLilac{0.765f, 0.645f, 0.935f, 1.0f};
inline constexpr Vec4 kPetalViolet{0.680f, 0.440f, 0.910f, 1.0f};
inline constexpr Vec4 kRoyalPurple{0.425f, 0.205f, 0.675f, 1.0f};
inline constexpr Vec4 kDeepViolet{0.235f, 0.115f, 0.415f, 1.0f};
inline constexpr Vec4 kDarkPlumTrim{0.170f, 0.095f, 0.290f, 1.0f};
inline constexpr Vec4 kCharcoalCollar{0.125f, 0.100f, 0.185f, 1.0f};
inline constexpr Vec4 kObsidianArmor{0.102f, 0.086f, 0.156f, 1.0f};
inline constexpr Vec4 kCrimsonObi{0.505f, 0.072f, 0.162f, 1.0f};
inline constexpr Vec4 kCrimsonDeep{0.355f, 0.044f, 0.112f, 1.0f};
inline constexpr Vec4 kCrimsonBright{0.765f, 0.112f, 0.220f, 1.0f};
inline constexpr Vec4 kGold{0.940f, 0.775f, 0.320f, 1.0f};
inline constexpr Vec4 kGoldBright{0.990f, 0.895f, 0.540f, 1.0f};
inline constexpr Vec4 kPearl{0.985f, 0.970f, 0.995f, 1.0f};
inline constexpr Vec4 kStockingViolet{0.128f, 0.085f, 0.218f, 1.0f};
inline constexpr Vec4 kHaloViolet{0.725f, 0.345f, 1.000f, 0.84f};
inline constexpr Vec4 kHaloCore{0.975f, 0.865f, 1.000f, 0.96f};
inline constexpr Vec4 kHaloSpark{0.890f, 0.650f, 1.000f, 0.92f};

inline constexpr float kChCloth    = 3.92f;
inline constexpr float kChTulle    = 4.78f;
inline constexpr float kChMetal    = 6.00f;
inline constexpr float kChStocking = 7.00f;

[[nodiscard]] inline Vec4 mix4(Vec4 a, Vec4 b, float t) noexcept {
    const float u = clamp_val(t, 0.0f, 1.0f);
    return {lerp_f(a.x, b.x, u), lerp_f(a.y, b.y, u), lerp_f(a.z, b.z, u), lerp_f(a.w, b.w, u)};
}

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

// =============================================================================
// Shared Surface Samplers & Silhouette Curves (Single Source of Truth!)
// =============================================================================
[[nodiscard]] inline float sample_torso_r(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x_for(y, gp), y, bunny_sdf::spine_z_for(y, gp)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.28f * std::fmax(1.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale));
    float r_lo = 0.012f, r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.012f; r -= 0.012f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.012f);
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

// Projects cleanly onto `evaluate_body_sdf` (INCLUDES upper-arm deltoid sockets!)
// guaranteeing strict positive outward clearance across collarbones, deltoids & rear scapulae!
[[nodiscard]] inline Vec3 sample_upper_body_pt(
    float theta, float y, float offset_m, const bunny_sdf::CharacterGeomParams& gp,
    Vec3* out_normal = nullptr) noexcept
{
    const Vec3 c{bunny_sdf::spine_x_for(y, gp), y, bunny_sdf::spine_z_for(y, gp)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.30f * std::fmax(1.0f, gp.body.shoulder_width_scale);
    float r_lo = 0.012f, r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.012f; r -= 0.012f) {
        if (bunny_sdf::evaluate_body_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.012f);
            hit = true;
            break;
        }
    }
    float r_surf = hit ? 0.5f * (r_lo + r_hi) : 0.055f;
    if (hit) {
        for (int it = 0; it < 10; ++it) {
            const float rm = 0.5f * (r_lo + r_hi);
            if (bunny_sdf::evaluate_body_sdf(c + dir * rm, gp) <= 0.0f) r_lo = rm;
            else r_hi = rm;
        }
        r_surf = 0.5f * (r_lo + r_hi);
    }

    Vec3 p = c + dir * std::fmax(0.012f, r_surf + offset_m);
    // Newton push along full-body SDF gradient until guaranteed >= offset_m outside skin!
    for (int it = 0; it < 6; ++it) {
        const float sd = bunny_sdf::evaluate_body_sdf(p, gp);
        if (sd >= offset_m - 0.00025f) break;
        const Vec3 g = normalize_safe(bunny_sdf::evaluate_body_grad(p, gp), dir);
        // Emphasize radial/upward push so y silhouette stays smooth while strictly clearing skin
        const Vec3 push = normalize_safe({g.x, g.y * 0.55f, g.z}, g);
        p = p + push * ((offset_m + 0.00045f - sd) * 1.15f);
    }
    if (out_normal) {
        *out_normal = normalize_safe(bunny_sdf::evaluate_body_grad(p, gp), dir);
    }
    return p;
}

// Shared neckline height for the Crossed V-Wrap Kimono Bodice (single source of truth
// shared by bodice, sheer shoulder yoke lower seam & keyhole framing piping!)
[[nodiscard]] inline float eval_bodice_top_y(float theta, float keyhole_open) noexcept {
    const float kh = clamp_val(keyhole_open, 0.0f, 1.60f);
    const float abs_th = std::fabs(theta);
    // V-neck plunge deepens smoothly with keyhole_openness (0 -> subtle 1.246, 1.0 -> 1.196, 1.6 -> 1.164)
    const float v_depth = (0.012f + 0.048f * kh) * std::exp(-std::pow(abs_th / (0.28f + 0.14f * kh), 1.8f));
    // Off-shoulder sweep gently descends slightly over upper arms & gracefully dips across upper back
    const float shoulder_dip = -0.006f * std::exp(-std::pow((abs_th - 1.52f) / 0.42f, 2.0f));
    const float back_drop    = -0.026f * bunny_sdf::smoothstep_f(1.55f, 2.55f, abs_th);
    // Soft authentic kimono cloud-wave scallop along bust/shoulder edge (quiet at center V & back)
    const float wave_mask = bunny_sdf::smoothstep_f(0.16f, 0.48f, abs_th) * (1.0f - bunny_sdf::smoothstep_f(2.15f, 2.75f, abs_th));
    const float scallop   = 0.0075f * (0.5f + 0.5f * std::cos(abs_th * 8.0f)) * wave_mask;
    return 1.254f - v_depth + shoulder_dip + back_drop + scallop;
}

// Shared teardrop keyhole half-angle in radians (tv = 0 at bodice V-neck, tv = 1 at collar base)
[[nodiscard]] inline float eval_keyhole_half_theta(float tv, float keyhole_open) noexcept {
    const float kh = clamp_val(keyhole_open, 0.0f, 1.60f);
    if (kh <= 0.02f) return 0.0f;
    const float u = clamp_val(tv, 0.0f, 1.0f);
    // Teardrop curve: pinched neatly beneath the crimson collar bow at u=1,
    // full graceful curve across upper chest (u ~ 0.38), flowing smoothly into V-neck at u=0!
    const float teardrop = std::pow(std::fmax(0.0f, std::sin(u * kPi)), 0.72f) * (1.12f - 0.36f * u)
                         + 0.24f * (1.0f - bunny_sdf::smoothstep_f(0.0f, 0.35f, u));
    const float max_ang = clamp_val(0.42f * kh, 0.0f, 0.70f);
    return clamp_val(max_ang * teardrop + 0.024f * std::fmin(kh, 1.0f) * (1.0f - u * 0.45f), 0.0f, 0.76f);
}

// Shared rear skirt outer radius at canonical height `y` (used by skirt, trailing sashes & braid routing!)
[[nodiscard]] inline float eval_skirt_radius_at(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp, float* out_vd = nullptr, float cached_r_waist = -1.0f) noexcept
{
    const float y_top  = 0.942f;
    const float abs_th = std::fabs(theta);
    const float hi_lo  = lerp_f(0.88f, 1.12f, bunny_sdf::smoothstep_f(0.35f, 2.25f, abs_th));
    const float total_drop = std::fmax(0.08f, sp.skirt_length * hi_lo);
    const float vd = clamp_val((y_top - y) / total_drop, 0.0f, 1.0f);
    if (out_vd) *out_vd = vd;

    // Seat skirt waist cleanly INSIDE lower obi rim (`obi_off ~ 0.0115`), then flare smoothly below y=0.916!
    const float r_waist = (cached_r_waist > 0.0f ? cached_r_waist : sample_torso_r(theta, y_top, gp)) + 0.0068f;
    const float below_obi = bunny_sdf::smoothstep_f(0.02f, 0.22f, vd);
    const float flare   = (0.098f * sp.skirt_width) * std::pow(vd, 1.14f) * (0.25f + 0.75f * below_obi);
    const float pleat_amp = 0.0135f * vd * std::fmin(sp.skirt_width, 1.65f) * below_obi;
    const float pleat   = pleat_amp * (std::sin(theta * 16.0f) + 0.22f * std::sin(theta * 32.0f));
    const float r_est   = r_waist + flare + pleat;
    // Fast-path: if skirt already clears torso SDF by >= 12 mm, skip redundant full torso raymarch!
    const float y_chk = std::fmax(0.68f, y);
    const float min_clr = 0.012f * below_obi + 0.0055f;
    const Vec3 p_est{bunny_sdf::spine_x_for(y_chk, gp) + std::sin(theta) * r_est, y_chk,
                     bunny_sdf::spine_z_for(y_chk, gp) + std::cos(theta) * r_est};
    if (bunny_sdf::evaluate_torso_shell_sdf(p_est, gp) >= min_clr) {
        return r_est;
    }
    const float r_body  = sample_torso_r(theta, y_chk, gp) + min_clr;
    return std::fmax(r_est, r_body);
}

// Rear clearance envelope (canonical Z of back-most obi bow, trailing sashes & skirt at height `y`)
struct BackClearanceEnvelope {
    float obi_back_z{-0.18f};
    float obi_bow_half_w{0.11f};
    float obi_bow_y0{0.92f};
    float obi_bow_y1{1.06f};
    float ribbon_end_y{0.58f};
    float obi_bow_scale{1.0f};
    ShidenCustomParams sp{};
    bunny_sdf::CharacterGeomParams gp{};

    [[nodiscard]] float min_back_z_at(float y, float x) const noexcept {
        const float sz = bunny_sdf::spine_z_for(std::fmax(0.50f, y), gp);
        float z_min = sz - sample_torso_r(kPi, clamp_val(y, 0.76f, 1.44f), gp) - 0.014f;

        // Account for folded back obi bow & pinched knot
        if (obi_bow_scale > 0.02f) {
            const float dy_bow = (y - 0.988f) / (0.068f * (0.65f + 0.35f * obi_bow_scale));
            const float dx_bow = x / (0.135f * obi_bow_scale + 0.045f);
            const float bow_env = std::exp(-0.5f * dy_bow * dy_bow) * std::exp(-0.35f * dx_bow * dx_bow);
            const float bow_z = obi_back_z - (0.022f + 0.032f * obi_bow_scale) * bow_env;
            z_min = std::fmin(z_min, bow_z);
        }

        // Account for pleated skirt + trailing violet silk sashes
        const float y_skirt_bot = std::fmax(0.08f, 0.942f - sp.skirt_length * 1.14f);
        if (y <= 0.96f && y >= y_skirt_bot - 0.06f) {
            const float r_sk = eval_skirt_radius_at(kPi, clamp_val(y, y_skirt_bot, 0.942f), gp, sp);
            const float sash_pad = (obi_bow_scale > 0.02f && y >= ribbon_end_y - 0.04f) ? 0.030f : 0.012f;
            z_min = std::fmin(z_min, sz - r_sk - sash_pad);
        }
        return z_min;
    }
};

// =============================================================================
// Procedural Geometry Primitives (Tubes, Tori, Tassels, Mitsudomoe, Blossoms)
// =============================================================================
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
        const float r = std::fmax(rads[i], 0.0004f);
        const Vec4 col = mix4(col_start, col_end, t);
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
    if (major_r <= 0.0005f || minor_r <= 0.0002f) return;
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

// Crisp 3-Fold Mitsudomoe Emblem (three swirling comma-teardrop arcs orbiting center!)
inline void append_mitsudomoe_emblem(
    MeshData& m, Vec3 center, Vec3 axis_n, float radius_m, float tube_r,
    Vec4 col_head, Vec4 col_tail, Vec2 uv)
{
    if (radius_m <= 0.002f) return;
    const Vec3 n = normalize_safe(axis_n, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize_safe(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = normalize_safe(cross(n, u), {0.0f, 1.0f, 0.0f});

    for (int k = 0; k < 3; ++k) {
        const float a0 = kTwoPi * (static_cast<float>(k) / 3.0f) + 0.52f;
        std::vector<Vec3> pts;
        std::vector<float> rads;
        static constexpr int kSeg = 10;
        for (int s = 0; s <= kSeg; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(kSeg);
            const float ang = a0 + t * 1.48f;
            const float r_orb = lerp_f(radius_m * 0.42f, radius_m * 0.94f, std::pow(t, 0.72f));
            pts.push_back(center + (u * std::cos(ang) + v * std::sin(ang)) * r_orb);
            rads.push_back(tube_r * lerp_f(1.45f, 0.28f, std::pow(t, 0.85f)));
        }
        append_tube(m, pts, rads, 6, col_head, col_tail, uv, true, true);
    }
}

// Reusable sculpted hanging tassel (cord + gold cap bead + flared silk skirt)
inline void append_hanging_tassel(
    MeshData& m, Vec3 anchor, Vec3 dir_down, float length_m, float scale,
    Vec4 cord_col, Vec4 tassel_col, Vec2 tassel_uv = {kChCloth, 0.78f})
{
    if (scale <= 0.02f || length_m <= 0.005f) return;
    const Vec3 d = normalize_safe(dir_down, {0.0f, -1.0f, 0.0f});
    const float sc = clamp_val(scale, 0.05f, 2.5f);
    const float cord_l = length_m * 0.46f * sc;
    const float bell_l = length_m * 0.54f * sc;
    const Vec3 p_bead = anchor + d * cord_l;
    const Vec3 p_end  = p_bead + d * bell_l;

    append_tube(m, {anchor, p_bead}, {0.0021f * std::sqrt(sc), 0.0019f * std::sqrt(sc)}, 6,
                cord_col, cord_col, {kChCloth, 0.72f});

    // Gold cap bead (`CHANNEL M`)
    const std::size_t sb = m.vertices.size();
    const float br = 0.0046f * std::sqrt(sc);
    m.add_ellipsoid(p_bead, {br, br * 1.18f, br}, 5, 8, kGold);
    for (std::size_t i = sb; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.92f};

    // Flared silk tassel bundle
    const std::size_t st = m.vertices.size();
    m.add_tapered_limb(p_bead + d * (br * 0.55f), p_end, br * 0.80f, br * 1.80f, 10, tassel_col, true);
    for (std::size_t i = st; i < m.vertices.size(); ++i) m.vertices[i].uv = tassel_uv;
}

// Sculpted 5-petal lavender-and-gold electro blossom (layered inner & outer petals!)
inline void append_five_petal_blossom(
    MeshData& m, Vec3 center, Vec3 normal_out, float radius_m, float roll_rad)
{
    if (radius_m <= 0.003f) return;
    const Vec3 n = normalize_safe(normal_out, {-0.6f, 0.2f, 0.75f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = normalize_safe(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = normalize_safe(cross(n, u), {0.0f, 1.0f, 0.0f});

    for (int layer = 0; layer < 2; ++layer) {
        const float l_scale = (layer == 0) ? 1.0f : 0.66f;
        const float l_roll  = roll_rad + (layer == 1 ? 0.6283f : 0.0f);
        const float l_lift  = (layer == 0) ? 0.0f : (radius_m * 0.14f);
        for (int p = 0; p < 5; ++p) {
            const float ang = l_roll + kTwoPi * (static_cast<float>(p) / 5.0f);
            const Vec3 p_dir = normalize_safe(u * std::cos(ang) + v * std::sin(ang), u);
            const Vec3 p_lat = normalize_safe(cross(n, p_dir), v);
            const float R = radius_m * l_scale;
            const Vec3 base_p = center + n * l_lift + p_dir * (R * 0.14f);
            const Vec3 mid_p  = center + n * (l_lift + R * 0.16f) + p_dir * (R * 0.62f);
            const Vec3 tip_p  = center + n * (l_lift + R * 0.25f) + p_dir * (R * 1.05f);
            const float hw = R * 0.36f;
            const Vec3 ml = mid_p - p_lat * hw;
            const Vec3 mr = mid_p + p_lat * hw;
            const Vec3 pn = normalize_safe(n - p_dir * 0.16f, n);

            const Vec4 c_base = (layer == 0) ? kDeepViolet : kRoyalPurple;
            const Vec4 c_mid  = (layer == 0) ? kPetalViolet : kLilac;
            const Vec4 c_tip  = (layer == 0) ? kSoftLilac : kKimonoWhite;

            const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({base_p, pn, c_base, {kChCloth, 0.84f}});
            m.vertices.push_back({ml,     pn, c_mid,  {kChCloth, 0.88f}});
            m.vertices.push_back({tip_p,  pn, c_tip,  {kChCloth, 0.92f}});
            m.vertices.push_back({mr,     pn, c_mid,  {kChCloth, 0.88f}});
            m.indices.push_back(vb + 0u); m.indices.push_back(vb + 1u); m.indices.push_back(vb + 2u);
            m.indices.push_back(vb + 0u); m.indices.push_back(vb + 2u); m.indices.push_back(vb + 3u);
            m.indices.push_back(vb + 0u); m.indices.push_back(vb + 2u); m.indices.push_back(vb + 1u);
            m.indices.push_back(vb + 0u); m.indices.push_back(vb + 3u); m.indices.push_back(vb + 2u);

            if (layer == 0) {
                append_tube(m, {base_p + n * 0.0012f, mid_p + n * 0.0018f},
                            {R * 0.048f, R * 0.026f}, 5, kGold, kGoldBright, {kChMetal, 0.92f});
            }
        }
    }
    const std::size_t sc = m.vertices.size();
    m.add_ellipsoid(center + n * (radius_m * 0.24f), {radius_m * 0.21f, radius_m * 0.21f, radius_m * 0.17f},
                    5, 8, kGoldBright);
    for (std::size_t i = sc; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.96f};
}

// Crisp Flattened, Pleated Kimono Obi Bow Wing (`obi-musubi`, zero bean-ellipsoids!)
inline void append_pleated_obi_bow_wing(
    MeshData& m, Vec3 knot_c, float sgn, float bs)
{
    static constexpr int kU = 14; // Span outward from pinched knot to outer folded edge
    static constexpr int kV = 12; // Vertical height with 3 crisp pinch pleats
    const float w_out = 0.104f * bs;
    const float h_max = 0.044f * bs;
    const float th_max = 0.014f * bs;

    auto eval_wing_pt = [&](float u, float v_signed, float side_f) noexcept -> Vec3 {
        // u in [0, 1] from pinched knot outward; v_signed in [-1, 1] bottom to top
        // Smooth fan opening from pinched center into a crisp flat folded kimono bow blade
        const float h_env = lerp_f(0.28f, 1.00f, bunny_sdf::smoothstep_f(0.0f, 0.55f, u))
                          * (1.0f - 0.14f * u * u);
        const float fold_close = std::sin(u * kPi); // Pinched at u=0, closed fold at u=1
        const float pleat_z = 0.0032f * bs * std::cos(v_signed * kPi * 3.0f) * (1.0f - 0.45f * u);

        const float lx = sgn * (0.012f * bs + w_out * u);
        const float ly = (0.012f * bs * std::pow(u, 1.15f)) + v_signed * h_max * h_env;
        // Slight backward sweep wrapping cleanly around the back silhouette
        const float sweep_z = -0.008f * bs - 0.022f * bs * std::pow(u, 1.25f) + 0.006f * bs * u * u;
        const float lz = sweep_z + side_f * (0.0035f * bs + th_max * fold_close * (0.72f + 0.28f * (1.0f - v_signed * v_signed))) + pleat_z;
        return knot_c + Vec3{lx, ly, lz};
    };

    auto emit_face = [&](float side_f) {
        const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
        std::vector<Vec3> P(static_cast<std::size_t>((kU + 1) * (kV + 1)));
        auto idx = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kV; ++iv) {
            const float vs = -1.0f + 2.0f * (static_cast<float>(iv) / static_cast<float>(kV));
            for (int iu = 0; iu <= kU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kU);
                P[idx(iu, iv)] = eval_wing_pt(u, vs, side_f);
            }
        }
        for (int iv = 0; iv <= kV; ++iv) {
            const bool gold_edge = (iv == 0 || iv == kV);
            const bool dark_pleat = (iv == 3 || iv == 6 || iv == 9);
            const Vec4 col = gold_edge ? kGold : (dark_pleat ? kCrimsonDeep : kCrimsonObi);
            const Vec2 uv  = gold_edge ? Vec2{kChMetal, 0.92f} : Vec2{kChCloth, 0.80f};
            for (int iu = 0; iu <= kU; ++iu) {
                const int ium = std::max(0, iu - 1), iup = std::min(kU, iu + 1);
                const int ivm = std::max(0, iv - 1), ivp = std::min(kV, iv + 1);
                const Vec3 du = P[idx(iup, iv)] - P[idx(ium, iv)];
                const Vec3 dv = P[idx(iu, ivp)] - P[idx(iu, ivm)];
                Vec3 nrm = normalize_safe(cross(du, dv), {0.0f, 0.0f, side_f});
                if (dot(nrm, {0.0f, 0.0f, side_f}) < 0.0f) nrm = nrm * -1.0f;
                const bool outer_fold = (iu == kU);
                m.vertices.push_back({P[idx(iu, iv)], nrm, outer_fold ? kGold : col,
                                      outer_fold ? Vec2{kChMetal, 0.90f} : uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kU + 1);
        for (int iv = 0; iv < kV; ++iv) {
            for (int iu = 0; iu < kU; ++iu) {
                const uint32_t a = vb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                // Double-sided clean rendering for both front/rear panels of the flat folded bow
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            }
        }
    };
    emit_face(-1.0f); // Rear visible face (-Z)
    emit_face(+1.0f); // Inner face (+Z)

    // Crisp 3D gold piping along top & bottom edges of the folded wing
    for (float vs : {-1.0f, 1.0f}) {
        std::vector<Vec3> ep;
        for (int iu = 0; iu <= kU; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(kU);
            ep.push_back(eval_wing_pt(u, vs, -1.0f) + Vec3{0.0f, 0.0f, -0.0014f * bs});
        }
        append_tube(m, ep, std::vector<float>(ep.size(), 0.0020f * std::sqrt(bs)), 5, kGold, kGoldBright, {kChMetal, 0.94f});
    }
}

// Gracefully Draped, Flared Double-Sided Violet Silk Obi Sash Ribbon (follows skirt contour!)
inline void append_draped_obi_sash(
    MeshData& m, Vec3 knot_c, float sgn, float bs,
    const bunny_sdf::CharacterGeomParams& gp, const ShidenCustomParams& sp)
{
    static constexpr int kR = 18;
    static constexpr int kW = 4;
    const float drop_len = std::fmin(0.42f * bs, sp.skirt_length * 1.06f + 0.09f);
    const float y_start  = knot_c.y - 0.012f * bs;
    const float y_skirt_bot = std::fmax(0.08f, 0.942f - sp.skirt_length * 1.14f);

    std::vector<Vec3> P(static_cast<std::size_t>((kR + 1) * (kW + 1)));
    auto idx = [](int ir, int iw) noexcept -> std::size_t {
        return static_cast<std::size_t>(ir) * static_cast<std::size_t>(kW + 1) + static_cast<std::size_t>(iw);
    };

    for (int ir = 0; ir <= kR; ++ir) {
        const float t = static_cast<float>(ir) / static_cast<float>(kR);
        const float y = std::fmax(0.08f, y_start - drop_len * t);
        const float hw = lerp_f(0.020f, 0.044f, std::pow(t, 0.85f)) * std::sqrt(bs);
        // Gentle lateral sway fanning softly outward from the obi knot
        const float cx = knot_c.x + sgn * (0.022f * bs + (0.072f * bs + 0.022f * (sp.skirt_width - 1.0f)) * std::pow(t, 1.15f));
        const float sx = bunny_sdf::spine_x_for(std::fmax(0.55f, y), gp);
        const float sz = bunny_sdf::spine_z_for(std::fmax(0.55f, y), gp);

        // Compute exact outer skirt radius at this angle & height so sash drapes smoothly OVER skirt with ZERO clipping!
        const float approx_th = std::atan2(cx - sx, -0.22f);
        const float r_sk = eval_skirt_radius_at(approx_th, clamp_val(y, y_skirt_bot, 0.942f), gp, sp);
        const float z_clear = sz - r_sk * std::fabs(std::cos(approx_th)) - 0.018f - 0.008f * std::sin(t * kPi);
        const float cz = std::fmin(knot_c.z - 0.016f * bs - 0.012f * t, z_clear);
        // Subtle elegant diagonal swallowtail cut at bottom edge
        const float flutter = 0.006f * std::sin(t * kPi * 2.2f) * t;

        for (int iw = 0; iw <= kW; ++iw) {
            const float ws = -1.0f + 2.0f * (static_cast<float>(iw) / static_cast<float>(kW)); // -1 inner .. +1 outer
            const float y_tail = (ir == kR) ? (-0.016f * bs * ws * sgn) : 0.0f;
            const float arch_z = -0.0035f * (1.0f - ws * ws) + flutter * ws;
            P[idx(ir, iw)] = {cx + ws * hw, y + y_tail, cz + arch_z};
        }
    }

    const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
    for (int ir = 0; ir <= kR; ++ir) {
        const float t = static_cast<float>(ir) / static_cast<float>(kR);
        for (int iw = 0; iw <= kW; ++iw) {
            const int irm = std::max(0, ir - 1), irp = std::min(kR, ir + 1);
            const int iwm = std::max(0, iw - 1), iwp = std::min(kW, iw + 1);
            const Vec3 dr = P[idx(irp, iw)] - P[idx(irm, iw)];
            const Vec3 dw = P[idx(ir, iwp)] - P[idx(ir, iwm)];
            Vec3 nrm = normalize_safe(cross(dw, dr), {0.0f, 0.0f, -1.0f});
            if (nrm.z > 0.0f) nrm = nrm * -1.0f;

            const bool gold_hem = (ir == kR || iw == 0 || iw == kW);
            const Vec4 col = gold_hem ? kGold : mix4(kDeepViolet, kRoyalPurple, t);
            const Vec2 uv  = gold_hem ? Vec2{kChMetal, 0.90f} : Vec2{kChCloth, 0.84f};
            m.vertices.push_back({P[idx(ir, iw)], nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kW + 1);
    for (int ir = 0; ir < kR; ++ir) {
        for (int iw = 0; iw < kW; ++iw) {
            const uint32_t a = vb + static_cast<uint32_t>(ir) * stride + static_cast<uint32_t>(iw);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            // Reverse lining face
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
        }
    }
}

// =============================================================================
// 1. High Mandarin Collar (Notched Gold Piping + Crimson Bow & Tassels),
//    Keyhole Dark-Violet Border Piping, Diagonal Crossed V-Wrap Off-Shoulder
//    Kimono Bodice (Scalloped Lilac Cloud-Wave Trim + Deep Violet Band),
//    AND Wide Pleated Crimson Obi + Medallion + Crisp Folded Back Obi Bow!
// =============================================================================
inline void append_collar_bodice_and_obi(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp, float collar_inset, float obi_inset,
    BackClearanceEnvelope& out_back_env)
{
    const float ts = sp.tassel_scale;
    const float ch = sp.collar_height;
    const float kh = sp.keyhole_openness;
    const float bs = sp.obi_bow_scale;
    const float ms = sp.obi_medallion_scale;

    // --- 1a. High Dark-Charcoal Mandarin Collar (`collar_height`) + Center-Front Notch + Gold Piping + Bow ---
    if (ch > 0.02f) {
        static constexpr int kCSegs = 44;
        static constexpr int kCRings = 8;
        const float y0 = 1.366f;
        const float h_col = 0.052f * ch;
        const float c_off = 0.0052f - collar_inset * 0.65f;
        std::vector<Vec3> top_rim(static_cast<std::size_t>(kCSegs + 1));
        std::vector<Vec3> bot_rim(static_cast<std::size_t>(kCSegs + 1));

        const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
        for (int r = 0; r <= kCRings; ++r) {
            const float tv = static_cast<float>(r) / static_cast<float>(kCRings);
            const bool is_trim = (r == 0 || r == kCRings);
            const Vec4 col = is_trim ? kGold : kCharcoalCollar;
            const Vec2 uv  = is_trim ? Vec2{kChMetal, 0.92f} : Vec2{kChCloth, 0.66f};
            for (int s = 0; s <= kCSegs; ++s) {
                const float th = -kPi + kTwoPi * (static_cast<float>(s) / static_cast<float>(kCSegs));
                // Authentic crisp center-front mandarin V-notch at theta = 0!
                const float notch = 0.0115f * ch * std::exp(-std::pow(th / 0.15f, 2.0f));
                const float y_hi  = y0 + h_col - notch;
                const float y     = lerp_f(y0, y_hi, tv);
                const Vec3 p = sample_torso_pt(th, y, c_off + (is_trim ? 0.0010f : 0.0f), gp);
                const Vec3 n = normalize_safe({std::sin(th), 0.05f, std::cos(th)}, {0.0f, 0.0f, 1.0f});
                m.vertices.push_back({p, n, col, uv});
                if (r == 0) bot_rim[static_cast<std::size_t>(s)] = p + n * 0.0008f;
                if (r == kCRings) top_rim[static_cast<std::size_t>(s)] = p + n * 0.0008f;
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
        // Crisp 3D gold piping rims along lower and notched upper edges
        append_tube(m, bot_rim, std::vector<float>(bot_rim.size(), 0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        append_tube(m, top_rim, std::vector<float>(top_rim.size(), 0.0020f), 6, kGoldBright, kGold, {kChMetal, 0.95f}, false, false);

        // Center-front Crimson Braided Bow + Gleaming Gold Center Stud + Twin Red Silk Tassels!
        const float bow_s = clamp_val(0.55f + 0.45f * ch, 0.45f, 1.35f);
        const Vec3 p_knot = sample_torso_pt(0.0f, y0 + 0.007f * ch, c_off + 0.0078f, gp);
        const std::size_t sg = m.vertices.size();
        m.add_ellipsoid(p_knot, {0.0076f * bow_s, 0.0076f * bow_s, 0.0056f * bow_s}, 6, 10, kGoldBright);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.96f};
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> loop;
            for (int k = 0; k <= 14; ++k) {
                const float a = kTwoPi * (static_cast<float>(k) / 14.0f);
                loop.push_back(p_knot + Vec3{
                    sgn * (0.015f + 0.013f * std::cos(a)) * bow_s,
                    (0.0085f * std::sin(a) - 0.002f * std::cos(a)) * bow_s,
                    (0.0030f + 0.0018f * std::sin(a * 2.0f)) * bow_s
                });
            }
            append_tube(m, loop, std::vector<float>(loop.size(), 0.0034f * std::sqrt(bow_s)), 6,
                        kCrimsonBright, kCrimsonObi, {kChCloth, 0.80f}, false, false);
            append_hanging_tassel(m, p_knot + Vec3{sgn * 0.009f * bow_s, -0.005f * bow_s, 0.0025f},
                                  {sgn * 0.20f, -1.0f, 0.16f}, 0.056f, ts * std::sqrt(bow_s),
                                  kCrimsonBright, kCrimsonBright);
        }
    }

    // --- 1a-2. Dark-Violet Satin Keyhole Framing Piping (connects collar bow -> V-neckline cleanly!) ---
    if (sp.tulle_alpha > 0.02f && kh > 0.02f) {
        static constexpr int kKHSegs = 16;
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> kpts;
            kpts.reserve(kKHSegs + 1u);
            for (int i = 0; i <= kKHSegs; ++i) {
                const float tv = static_cast<float>(i) / static_cast<float>(kKHSegs);
                const float th = sgn * eval_keyhole_half_theta(tv, kh);
                const float y_lo = eval_bodice_top_y(th, kh) - 0.002f;
                const float y_hi = 1.368f;
                const float y = lerp_f(y_lo, y_hi, tv);
                kpts.push_back(sample_upper_body_pt(th, y, 0.0066f, gp));
            }
            append_tube(m, kpts, std::vector<float>(kpts.size(), 0.0028f), 6,
                        kDarkPlumTrim, kDarkPlumTrim, {kChCloth, 0.78f}, true, true);
        }
    }

    // --- 1b. Crossed Diagonal V-Wrap Off-Shoulder Kimono Bodice + Clean Deep-Violet Brocade Under-Band ---
    //     Zero aliased sin() checkerboard noise, zero stray yellow center-bust artifact!
    {
        static constexpr int kBU = 72;
        static constexpr int kBV = 24;
        const float y_bot = 1.028f;
        const float off   = 0.0072f;

        std::vector<Vec3> P(static_cast<std::size_t>((kBU + 1) * (kBV + 1)));
        std::vector<Vec3> N(P.size());
        auto at = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kBU + 1) + static_cast<std::size_t>(iu);
        };

        for (int iv = 0; iv <= kBV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kBV); // 0 = waist base, 1 = V-wrap scalloped top
            for (int iu = 0; iu <= kBU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kBU));
                const float yt = eval_bodice_top_y(th, kh);
                const float y  = lerp_f(y_bot, yt, tv);
                float r = sample_torso_r(th, y, gp) + off;

                // Gentle regal silk bridging over the lower cleavage valley (never clips bust, never vacuum-sucks!)
                const float front_c = std::exp(-std::pow(th / 0.28f, 2.0f));
                if (front_c > 0.02f && y > 1.10f && y < 1.24f) {
                    const float r_lobe = std::fmax(sample_torso_r(0.28f, y, gp), sample_torso_r(-0.28f, y, gp));
                    r = std::fmax(r, lerp_f(r, r_lobe + off + 0.0025f, front_c * 0.50f));
                }
                // Authentic 3D left-over-right kimono crossover lapel relief on front torso (`theta in [-0.45, 0.55]`)
                const float lapel_line = -0.34f + 0.72f * tv; // Diagonal from viewer's right (left waist) up to right chest!
                const float over_step = bunny_sdf::smoothstep_f(-0.06f, 0.05f, th - lapel_line)
                                      * (1.0f - bunny_sdf::smoothstep_f(0.42f, 0.85f, std::fabs(th)))
                                      * bunny_sdf::smoothstep_f(0.18f, 0.34f, tv);
                r += 0.0024f * over_step;

                // Verify positive clearance outside torso shell
                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);
                Vec3 pos{sx + std::sin(th) * r, y, sz + std::cos(th) * r};
                for (int it = 0; it < 3; ++it) {
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(pos, gp);
                    if (d >= off - 0.0005f) break;
                    r += (off + 0.0005f - d);
                    pos = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
                }
                P[at(iu, iv)] = pos;
            }
        }
        for (int iv = 0; iv <= kBV; ++iv) {
            for (int iu = 0; iu <= kBU; ++iu) {
                const int ium = (iu + kBU - 1) % kBU, iup = (iu + 1) % kBU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kBV, iv + 1);
                const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(P[at(iu, ivp)] - P[at(iu, ivm)], {0.0f, 1.0f, 0.0f});
                Vec3 nrm = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kBU));
                if (dot(nrm, {std::sin(th), 0.0f, std::cos(th)}) < 0.0f) nrm = nrm * -1.0f;
                N[at(iu, iv)] = nrm;
            }
        }

        // Clean ring-aligned color bands (ZERO color bleed, ZERO noisy checkerboard, ZERO yellow center spot!):
        //   iv in [0..6]   : Clean Deep-Violet silk brocade under-band (`kDeepViolet` + crisp `iv==6` gold border)
        //   iv in [7..19]  : Crisp Porcelain-White silk kimono bodice gently tinting to Soft Lilac at bottom
        //   iv in [20..23] : Scalloped Lilac-Lavender cloud-wave collar trim (`kLilac`)
        //   iv == 24       : Fine Gold neckline piping edge (`kGold`, reinforced by 3D tube!)
        const uint32_t vb = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kBV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kBV);
            for (int iu = 0; iu <= kBU; ++iu) {
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.76f};
                if (iv == kBV) {
                    col = kGold;
                    uv  = {kChMetal, 0.92f};
                } else if (iv >= 20) {
                    col = mix4(kSoftLilac, kLilac, static_cast<float>(iv - 20) / 3.0f);
                    uv  = {kChCloth, 0.84f};
                } else if (iv <= 5) {
                    col = mix4(kDeepViolet, kRoyalPurple, static_cast<float>(iv) / 5.0f * 0.45f);
                    uv  = {kChCloth, 0.82f};
                } else if (iv == 6) {
                    col = kGold;
                    uv  = {kChMetal, 0.90f};
                } else {
                    const float silk_t = bunny_sdf::smoothstep_f(0.28f, 0.62f, tv);
                    col = mix4(kSoftLilac, kKimonoWhite, silk_t);
                    uv  = {kChCloth, 0.78f};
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

        // Crisp 3D Gold Piping along the scalloped neckline edge (`iv == kBV`)
        std::vector<Vec3> pip_top;
        pip_top.reserve(kBU + 1u);
        for (int iu = 0; iu <= kBU; ++iu) {
            pip_top.push_back(P[at(iu, kBV)] + N[at(iu, kBV)] * 0.0020f);
        }
        append_tube(m, pip_top, std::vector<float>(pip_top.size(), 0.0024f), 6,
                    kGold, kGoldBright, {kChMetal, 0.94f}, false, false);

        // True 3D Crossed Kimono V-Wrap Lapel Collar Strips (left-over-right fold + scalloped lilac edge + gold trim!)
        for (int side = 0; side < 2; ++side) {
            // side == 0: under-lapel (right chest -> left waist), side == 1: over-lapel (left chest -> right waist, +2.8mm proud!)
            const float sgn = (side == 0) ? -1.0f : 1.0f;
            const float proud = (side == 0) ? 0.0026f : 0.0052f;
            static constexpr int kLS = 16;
            std::vector<Vec3> l_edge, l_band;
            for (int i = 0; i <= kLS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kLS);
                // Starts at outer shoulder/collarbone side, sweeps diagonally across chest to center-lower waist
                const float th_start = sgn * (0.48f + 0.14f * std::fmin(kh, 1.0f));
                const float th_end   = -sgn * 0.24f;
                const float th = lerp_f(th_start, th_end, t);
                const float y_hi = eval_bodice_top_y(th_start, kh) + 0.002f;
                const float y_lo = 1.055f;
                const float y = lerp_f(y_hi, y_lo, std::pow(t, 0.92f));
                const Vec3 p_base = sample_torso_pt(th, y, off + proud, gp);
                l_edge.push_back(p_base);
                l_band.push_back(sample_torso_pt(th + sgn * 0.075f, y - 0.008f, off + proud - 0.0008f, gp));
            }
            // Lilac lapel fold ribbon
            const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kLS; ++i) {
                const Vec3 p0 = l_edge[static_cast<std::size_t>(i)];
                const Vec3 p1 = l_band[static_cast<std::size_t>(i)];
                const Vec3 n0 = normalize_safe({p0.x, 0.12f, p0.z}, {0.0f, 0.0f, 1.0f});
                m.vertices.push_back({p0, n0, kLilac, {kChCloth, 0.86f}});
                m.vertices.push_back({p1, n0, kSoftLilac, {kChCloth, 0.84f}});
            }
            for (int i = 0; i < kLS; ++i) {
                const uint32_t a = lb + static_cast<uint32_t>(i * 2);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
            }
            // Fine 3D gold piping along the front kimono lapel fold!
            append_tube(m, l_edge, std::vector<float>(l_edge.size(), 0.0020f), 6,
                        kGoldBright, kGold, {kChMetal, 0.94f}, true, true);
        }
    }

    // --- 1c. Wide Deep-Crimson Pleated Obi Sash (`y in [0.916, 1.052]`) + Twisted Purple Obijime +
    //         Ornate Front Mitsudomoe Medallion (`obi_medallion_scale`) + Crisp Back Obi-Musubi Bow (`obi_bow_scale`)! ---
    {
        static constexpr int kOU = 56;
        static constexpr int kOV = 16;
        const float y0 = 0.916f, y1 = 1.052f;
        const float obi_off = 0.0118f - obi_inset * 0.55f;

        std::vector<Vec3> obi_top_pts(static_cast<std::size_t>(kOU + 1));
        std::vector<Vec3> obi_bot_pts(static_cast<std::size_t>(kOU + 1));

        const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kOV; ++iv) {
            const float tv = static_cast<float>(iv) / static_cast<float>(kOV);
            const float y = lerp_f(y0, y1, tv);
            const float pleat = 0.0024f * std::sin(tv * kTwoPi * 4.0f);
            const bool is_gold_edge = (iv == 0 || iv == kOV);
            const Vec4 col = is_gold_edge ? kGold : ((iv % 4 == 0) ? kCrimsonDeep : kCrimsonObi);
            const Vec2 uv  = is_gold_edge ? Vec2{kChMetal, 0.92f} : Vec2{kChCloth, 0.80f};
            for (int iu = 0; iu <= kOU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kOU));
                const Vec3 p = sample_torso_pt(th, y, obi_off + pleat + (is_gold_edge ? 0.0012f : 0.0f), gp);
                const Vec3 n = normalize_safe({std::sin(th), 0.12f * std::cos(tv * kTwoPi * 4.0f), std::cos(th)}, {0.0f, 0.0f, 1.0f});
                m.vertices.push_back({p, n, col, uv});
                if (iv == 0) obi_bot_pts[static_cast<std::size_t>(iu)] = p + n * 0.0010f;
                if (iv == kOV) obi_top_pts[static_cast<std::size_t>(iu)] = p + n * 0.0010f;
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
        append_tube(m, obi_top_pts, std::vector<float>(obi_top_pts.size(), 0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        append_tube(m, obi_bot_pts, std::vector<float>(obi_bot_pts.size(), 0.0022f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);

        // Twisted Purple Obijime Cord circling the obi at y = 0.985 (2 helical strands)
        for (int strand = 0; strand < 2; ++strand) {
            const float phase = static_cast<float>(strand) * kPi;
            std::vector<Vec3> cpts;
            static constexpr int kCS = 68;
            for (int s = 0; s <= kCS; ++s) {
                const float t = static_cast<float>(s) / static_cast<float>(kCS);
                const float th = -kPi + t * kTwoPi;
                const float twist = t * kTwoPi * 16.0f + phase;
                const float dy = 0.0046f * std::sin(twist);
                const float dr = 0.0042f * std::cos(twist);
                cpts.push_back(sample_torso_pt(th, 0.985f + dy, obi_off + 0.0072f + dr, gp));
            }
            const Vec4 scol = (strand == 0) ? kRoyalPurple : kDeepViolet;
            append_tube(m, cpts, std::vector<float>(cpts.size(), 0.0048f), 7, scol, scol, {kChCloth, 0.82f}, false, false);
        }

        // Front Ornate Gold Mitsudomoe Medallion (`obi_medallion_scale`) +
        // Diagonal Braided Gold Figure-8 Loop + Lilac-White Striped Ribbon Wings + Pearl Drop + Twin Tassels!
        if (ms > 0.02f) {
            const Vec3 p_med = sample_torso_pt(0.0f, 0.985f, obi_off + 0.0165f, gp);
            const float sm_r = std::sqrt(ms);

            // 1) Diagonal Braided Gold Figure-8 Cord Loop (`CHANNEL M`) nestled behind the medallion!
            {
                std::vector<Vec3> fig8;
                static constexpr int kF8 = 40;
                const float tilt = 0.54f; // Diagonal ~31 deg tilt
                const float ct = std::cos(tilt), st = std::sin(tilt);
                for (int i = 0; i <= kF8; ++i) {
                    const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(kF8));
                    const float lx = 0.058f * ms * std::sin(a);
                    const float ly = 0.026f * ms * std::sin(2.0f * a);
                    const float rx = lx * ct - ly * st;
                    const float ry = lx * st + ly * ct;
                    const float rz = -0.0035f + 0.0022f * std::cos(a);
                    fig8.push_back(p_med + Vec3{rx, ry, rz});
                }
                append_tube(m, fig8, std::vector<float>(fig8.size(), 0.0036f * sm_r), 6,
                            kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
            }

            // 2) Small Lilac-White Striped Ribbon Wings fanning neatly left & right from behind the medallion!
            for (float sgn : {-1.0f, 1.0f}) {
                static constexpr int kRS = 6;
                const uint32_t rb = static_cast<uint32_t>(m.vertices.size());
                for (int i = 0; i <= kRS; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kRS);
                    const float x = p_med.x + sgn * lerp_f(0.016f, 0.072f, t) * ms;
                    const float y_c = p_med.y + (0.006f - 0.016f * t) * ms;
                    const float hh  = lerp_f(0.011f, 0.020f, t) * ms;
                    const float z   = p_med.z - 0.004f - 0.010f * t * t * ms;
                    const Vec4 stripe_c = (i % 2 == 0) ? kKimonoWhite : kLilac;
                    const Vec3 wn = normalize_safe({sgn * 0.25f, 0.08f, 0.96f}, {0.0f, 0.0f, 1.0f});
                    m.vertices.push_back({{x, y_c - hh, z}, wn, stripe_c, {kChCloth, 0.84f}});
                    m.vertices.push_back({{x, y_c + hh, z}, wn, stripe_c, {kChCloth, 0.84f}});
                }
                for (int i = 0; i < kRS; ++i) {
                    const uint32_t a = rb + static_cast<uint32_t>(i * 2);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
                }
            }

            // 3) Double Gold Rope Medallion Frame + Deep-Violet Disc + Crisp 3-Fold Gold Mitsudomoe Emblem!
            append_torus(m, p_med, {0.0f, 0.0f, 1.0f}, 0.032f * ms, 0.0052f * sm_r, kGold, {kChMetal, 0.94f}, 24, 8);
            append_torus(m, p_med + Vec3{0.0f, 0.0f, 0.002f}, {0.0f, 0.0f, 1.0f}, 0.024f * ms, 0.0030f * sm_r, kGoldBright, {kChMetal, 0.96f}, 20, 7);
            const std::size_t sm = m.vertices.size();
            m.add_ellipsoid(p_med + Vec3{0.0f, 0.0f, 0.001f}, {0.023f * ms, 0.023f * ms, 0.0058f * sm_r}, 6, 12, kDeepViolet);
            for (std::size_t i = sm; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChCloth, 0.86f};
            append_mitsudomoe_emblem(m, p_med + Vec3{0.0f, 0.0f, 0.0062f * sm_r}, {0.0f, 0.0f, 1.0f},
                                     0.0175f * ms, 0.0030f * sm_r, kGoldBright, kGold, {kChMetal, 0.96f});

            // 4) Luminous Pearl Drop Bead suspended directly below the medallion!
            const Vec3 p_pearl = p_med + Vec3{0.0f, -0.042f * ms, 0.0025f};
            append_tube(m, {p_med + Vec3{0.0f, -0.032f * ms, 0.002f}, p_pearl},
                        {0.0016f * sm_r, 0.0016f * sm_r}, 5, kGold, kGoldBright, {kChMetal, 0.94f});
            const std::size_t sp_i = m.vertices.size();
            m.add_ellipsoid(p_pearl, {0.0072f * sm_r, 0.0084f * sm_r, 0.0072f * sm_r}, 6, 10, kPearl);
            bunny_sdf::tag_accessory_range(m, sp_i, 0.92f);

            // 5) Twin Purple & Gold Hanging Tassels below the medallion
            append_hanging_tassel(m, p_med + Vec3{-0.020f * ms, -0.025f * ms, 0.002f}, {-0.14f, -1.0f, 0.08f},
                                  0.142f, ts * sm_r, kRoyalPurple, kRoyalPurple, {kChCloth, 0.82f});
            append_hanging_tassel(m, p_med + Vec3{ 0.020f * ms, -0.025f * ms, 0.002f}, { 0.14f, -1.0f, 0.08f},
                                  0.142f, ts * sm_r, kGold, kGoldBright, {kChMetal, 0.92f});
        }

        // Back Crimson Folded Obi-Musubi Bow (`obi_bow_scale`) & Skirt-Hugging Trailing Violet Silk Sashes!
        const Vec3 p_bow = sample_torso_pt(kPi, 0.988f, obi_off + 0.012f, gp);
        out_back_env.obi_back_z    = p_bow.z;
        out_back_env.obi_bow_scale = bs;
        out_back_env.ribbon_end_y  = std::fmax(0.08f, p_bow.y - 0.012f * bs - std::fmin(0.42f * bs, sp.skirt_length * 1.06f + 0.09f));
        out_back_env.sp = sp;
        out_back_env.gp = gp;

        if (bs > 0.02f) {
            // Central pinched crimson & gold obi knot band (`obi-makura`)
            const std::size_t sk = m.vertices.size();
            m.add_ellipsoid(p_bow + Vec3{0.0f, 0.0f, -0.008f * bs},
                            {0.024f * bs, 0.030f * bs, 0.015f * bs}, 7, 12, kCrimsonObi);
            for (std::size_t i = sk; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChCloth, 0.82f};
            // Fine gold knot-cinch band vertically around center knot
            std::vector<Vec3> kband;
            for (int k = 0; k <= 16; ++k) {
                const float a = kTwoPi * (static_cast<float>(k) / 16.0f);
                kband.push_back(p_bow + Vec3{0.0f, 0.031f * bs * std::sin(a), -0.008f * bs + 0.016f * bs * std::cos(a)});
            }
            append_tube(m, kband, std::vector<float>(kband.size(), 0.0028f * std::sqrt(bs)), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);

            // Crisp flattened, pleated kimono bow wings + skirt-hugging flared violet silk sashes!
            for (float sgn : {-1.0f, 1.0f}) {
                append_pleated_obi_bow_wing(m, p_bow, sgn, bs);
                append_draped_obi_sash(m, p_bow, sgn, bs, gp, sp);
            }
        }
    }
}

// =============================================================================
// 2. Seamless Pleated Kimono Skirt (Seated Inside Lower Obi Rim, Smooth White ->
//    Lilac -> Royal-Violet Silk Gradient & Layered Scalloped Gold-Violet Hem),
//    Adjustable Sheer-to-Opaque Stockings (`stocking_alpha`) & Flush Shrine Boots
// =============================================================================
inline void append_scalloped_skirt_and_stockings(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const ShidenCustomParams& sp)
{
    const float sk_len = sp.skirt_length;
    const float y_top  = 0.942f; // Tucked cleanly inside lower rim of crimson obi (`y0 = 0.916`)!

    // 2a. Main High-Res Deep-Pleated Kimono Skirt (`kSU = 96, kSV = 24`)
    {
        static constexpr int kSU = 96;
        static constexpr int kSV = 24;
        std::vector<Vec3> P(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        std::vector<Vec3> N(P.size());
        auto at = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kSU + 1) + static_cast<std::size_t>(iu);
        };

        std::array<float, kSU + 1> r_waist_cache{};
        for (int iu = 0; iu <= kSU; ++iu) {
            const float th = -kPi + (static_cast<float>(iu) / static_cast<float>(kSU)) * kTwoPi;
            r_waist_cache[static_cast<std::size_t>(iu)] = sample_torso_r(th, y_top, gp);
        }
        for (int iv = 0; iv <= kSV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kSV);
            for (int iu = 0; iu <= kSU; ++iu) {
                const float th = -kPi + (static_cast<float>(iu) / static_cast<float>(kSU)) * kTwoPi;
                const float abs_th = std::fabs(th);
                const float hi_lo = lerp_f(0.88f, 1.12f, bunny_sdf::smoothstep_f(0.35f, 2.25f, abs_th));
                const float scallop_hem = 0.015f * std::fabs(std::cos(th * 8.0f)) * vd * vd;
                const float y = std::fmax(0.06f, y_top - (sk_len * hi_lo + scallop_hem) * vd);
                const float sx = bunny_sdf::spine_x_for(std::fmax(0.50f, y), gp);
                const float sz = bunny_sdf::spine_z_for(std::fmax(0.50f, y), gp);
                const float r  = eval_skirt_radius_at(th, y, gp, sp, nullptr, r_waist_cache[static_cast<std::size_t>(iu)]);
                P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
            }
        }
        for (int iv = 0; iv <= kSV; ++iv) {
            for (int iu = 0; iu <= kSU; ++iu) {
                const int ium = (iu + kSU - 1) % kSU, iup = (iu + 1) % kSU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kSV, iv + 1);
                const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(P[at(iu, ivm)] - P[at(iu, ivp)], {0.0f, 1.0f, 0.0f});
                Vec3 nrm = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
                const float th = -kPi + (static_cast<float>(iu) / static_cast<float>(kSU)) * kTwoPi;
                if (dot(nrm, {std::sin(th), 0.0f, std::cos(th)}) < 0.0f) nrm = nrm * -1.0f;
                N[at(iu, iv)] = nrm;
            }
        }

        // Smooth porcelain-white -> soft lilac -> deep royal-violet silk gradient + crisp gold hem (NO gingham noise!)
        const uint32_t sb = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kSV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kSV);
            for (int iu = 0; iu <= kSU; ++iu) {
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.78f};
                if (iv == kSV) {
                    col = kGold;
                    uv  = {kChMetal, 0.94f};
                } else if (iv >= kSV - 4) {
                    const float gt = static_cast<float>(iv - (kSV - 4)) / 4.0f;
                    col = mix4(kRoyalPurple, kDeepViolet, gt);
                    uv  = {kChCloth, 0.84f};
                } else if (vd >= 0.44f) {
                    const float lt = clamp_val((vd - 0.44f) / 0.36f, 0.0f, 1.0f);
                    col = mix4(kSoftLilac, kRoyalPurple, lt * 0.72f);
                    uv  = {kChCloth, 0.80f};
                } else {
                    const float wt = clamp_val(vd / 0.44f, 0.0f, 1.0f);
                    col = mix4(kKimonoWhite, kSoftLilac, wt);
                    uv  = {kChCloth, 0.76f};
                }
                m.vertices.push_back({P[at(iu, iv)], N[at(iu, iv)], col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSU + 1);
        for (int iv = 0; iv < kSV; ++iv) {
            for (int iu = 0; iu < kSU; ++iu) {
                const uint32_t a = sb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }

        // Crisp 3D gold scalloped hem piping tracing the skirt bottom edge!
        std::vector<Vec3> hem_pip;
        hem_pip.reserve(kSU + 1u);
        for (int iu = 0; iu <= kSU; ++iu) {
            hem_pip.push_back(P[at(iu, kSV)] + N[at(iu, kSV)] * 0.0018f);
        }
        append_tube(m, hem_pip, std::vector<float>(hem_pip.size(), 0.0022f), 5, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);

        // Layered Deep-Violet Scalloped Under-Hem Tier peeking 1.4 cm cleanly beneath the gold hem!
        {
            const uint32_t ub = static_cast<uint32_t>(m.vertices.size());
            for (int iv = 0; iv <= 2; ++iv) {
                const float ut = static_cast<float>(iv) * 0.5f;
                for (int iu = 0; iu <= kSU; ++iu) {
                    const float th = -kPi + (static_cast<float>(iu) / static_cast<float>(kSU)) * kTwoPi;
                    const Vec3 p_base = P[at(iu, kSV - 1 + (iv > 0 ? 1 : 0))];
                    const Vec3 n_base = N[at(iu, kSV)];
                    const float drop_u = ut * (0.015f + 0.008f * std::fabs(std::sin(th * 8.0f)));
                    const Vec3 pos = p_base - n_base * 0.0038f + Vec3{0.0f, -drop_u, 0.0f};
                    const Vec4 col = (iv == 2) ? kPetalViolet : kDeepViolet;
                    m.vertices.push_back({pos, n_base, col, {kChCloth, 0.84f}});
                }
            }
            for (int iv = 0; iv < 2; ++iv) {
                for (int iu = 0; iu < kSU; ++iu) {
                    const uint32_t a = ub + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                    m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                }
            }
        }

        // Clean dark-violet inner lining
        const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
        for (int iv = 0; iv <= kSV; ++iv) {
            for (int iu = 0; iu <= kSU; ++iu) {
                m.vertices.push_back({P[at(iu, iv)] - N[at(iu, iv)] * 0.0026f, N[at(iu, iv)] * -1.0f,
                                      darken(kDeepViolet, 0.72f), {kChCloth, 0.56f}});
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

    // 2b. Adjustable Sheer-to-Opaque Dark-Violet Thigh-High Stockings (`stocking_alpha` in [0..1])
    //     Runs all the way to `t_bot = 0.992f` (deep inside the boot shaft -> ZERO floating ankle gap!)
    if (sp.stocking_alpha > 0.02f) {
        const float sa = sp.stocking_alpha;
        for (int side = 0; side < 2; ++side) {
            const bool is_right = (side == 1);
            static constexpr int kLRings = 24;
            static constexpr int kLSegs  = 28;
            const float t_top = 0.24f;
            const float t_bot = 0.992f;
            const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
            for (int r = 0; r <= kLRings; ++r) {
                const float u = static_cast<float>(r) / static_cast<float>(kLRings);
                const float t_leg = lerp_f(t_top, t_bot, u);
                Vec3 c{}; float rx = 0.05f, rz = 0.05f;
                bunny_sdf::sample_leg_spline(is_right, t_leg, c, rx, rz, gp);
                const float off = (r == 0) ? 0.0028f : 0.0018f;
                for (int s = 0; s <= kLSegs; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                    const float ca = std::cos(ang), sa_a = std::sin(ang);
                    const Vec3 pos{c.x + ca * (rx + off), c.y, c.z + sa_a * (rz + off)};
                    const Vec3 nrm = normalize_safe({ca / std::fmax(rx, 0.01f), 0.0f, sa_a / std::fmax(rz, 0.01f)}, {ca, 0.0f, sa_a});
                    m.vertices.push_back({pos, nrm, kStockingViolet, {kChStocking, sa}});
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
            // Fine gold top cuff ring hugging the thigh
            Vec3 c_top{}; float rx_t = 0.06f, rz_t = 0.06f;
            bunny_sdf::sample_leg_spline(is_right, t_top, c_top, rx_t, rz_t, gp);
            std::vector<Vec3> tr;
            for (int s = 0; s <= kLSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kLSegs));
                tr.push_back({c_top.x + std::cos(ang) * (rx_t + 0.0036f), c_top.y, c_top.z + std::sin(ang) * (rz_t + 0.0036f)});
            }
            append_tube(m, tr, std::vector<float>(tr.size(), 0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.92f}, false, false);
        }
    }
}

// Grounded Dark-Violet & Gold Shrine-Empress Heeled Boots (`y = 0.0 m`) with
// Contoured Spline-Matched Ankle Cuff Seated FLUSH Against Stockings (ZERO gap!)
inline void append_shrine_footwear(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const bunny_sdf::BodyRigFrame& rig)
{
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.025f, arz = 0.026f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const Vec3 base{ac.x, 0.0f, ac.z};
        const float yaw = is_right ? 0.10f : -0.06f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {base.x + l.x * cy + l.z * sy, base.y + l.y, base.z - l.x * sy + l.z * cy};
        };

        // 1) Spline-matched contoured boot ankle shaft (`t in [0.900 .. 1.000]`, flush over stocking!)
        {
            static constexpr int kBRings = 7;
            static constexpr int kBSegs  = 24;
            const float t_cuff = 0.900f;
            const uint32_t bb = static_cast<uint32_t>(m.vertices.size());
            std::vector<Vec3> gold_collar;
            gold_collar.reserve(kBSegs + 1u);

            for (int r = 0; r <= kBRings; ++r) {
                const float u = static_cast<float>(r) / static_cast<float>(kBRings);
                const float t_leg = lerp_f(t_cuff, 1.000f, u);
                Vec3 c{}; float rx = 0.028f, rz = 0.028f;
                bunny_sdf::sample_leg_spline(is_right, t_leg, c, rx, rz, gp);
                // Map Y cleanly through rig so boot cuff tracks stocking 1:1 even under calf_length_scale!
                const float y_rig = gp.body.is_default() ? c.y : rig.map_y(c.y);
                // Tight 3.0 mm leather offset hugging stocking (+1.8 mm) with subtle flared cuff top lip
                const float off = (r == 0) ? 0.0032f : lerp_f(0.0038f, 0.0046f, u);
                for (int s = 0; s <= kBSegs; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kBSegs));
                    const float ca = std::cos(ang), sa = std::sin(ang);
                    const Vec3 pos{c.x + ca * (rx + off), y_rig, c.z + sa * (rz + off)};
                    const Vec3 nrm = normalize_safe({ca / std::fmax(rx, 0.01f), 0.0f, sa / std::fmax(rz, 0.01f)}, {ca, 0.0f, sa});
                    const bool is_gold = (r == 0);
                    m.vertices.push_back({pos, nrm, is_gold ? kGold : kObsidianArmor,
                                          is_gold ? Vec2{kChMetal, 0.94f} : Vec2{0.0f, 0.72f}});
                    if (r == 0) {
                        gold_collar.push_back({c.x + ca * (rx + 0.0034f), y_rig + 0.0005f, c.z + sa * (rz + 0.0034f)});
                    }
                }
            }
            const uint32_t stride = static_cast<uint32_t>(kBSegs + 1);
            for (int r = 0; r < kBRings; ++r) {
                for (int s = 0; s < kBSegs; ++s) {
                    const uint32_t a = bb + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                }
            }
            // Flush gold collar band seated right on the stocking/boot boundary (zero floating ring!)
            append_tube(m, gold_collar, std::vector<float>(gold_collar.size(), 0.0028f), 6,
                        kGold, kGoldBright, {kChMetal, 0.95f}, false, false);
        }

        // 2) Sculpted obsidian & deep-violet heeled foot + grounded stiletto heel resting at y = 0.0 m
        const float y_ank = gp.body.is_default() ? ac.y : rig.map_y(ac.y);
        const std::size_t s0 = m.vertices.size();
        m.add_tapered_limb({ac.x, y_ank, ac.z}, tf({0.0f, 0.056f, 0.004f}),
                           arx + 0.0046f, 0.032f, 14, kObsidianArmor, true);
        m.add_tapered_limb(tf({0.0f, 0.054f, 0.012f}), tf({0.0f, 0.020f, 0.114f}),
                           0.032f, 0.017f, 12, kObsidianArmor, true);
        m.add_ellipsoid(tf({0.0f, 0.016f, 0.118f}), {0.018f, 0.014f, 0.026f}, 6, 10, kObsidianArmor, 0.0f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.006f, 0.082f}), {0.029f, 0.006f, 0.056f}, 5, 8, kDeepViolet, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.064f, -0.020f}), tf({0.0f, 0.005f, -0.028f}),
                           0.0108f, 0.0058f, 8, kObsidianArmor, true);
        bunny_sdf::tag_accessory_range(m, s0, 0.74f);

        const std::size_t sg = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.004f, -0.028f}), {0.0062f, 0.004f, 0.0062f}, 4, 6, kGold);
        m.add_ellipsoid(tf({0.0f, 0.034f, 0.086f}), {0.010f, 0.005f, 0.012f}, 4, 7, kGoldBright);
        for (std::size_t i = sg; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};
    }
}

// =============================================================================
// 3. Dedicated Curved-Spline Arms, Continuous Right Furisode Kimono Sleeve
//    (`sleeve_flare`), Seated Winged Left Pauldron (`pauldron_scale`) +
//    Independent Sheer Left Sleeve (`sleeve_sheer_alpha`), & Poised 5-Finger Hands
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
    const float ps = sp.pauldron_scale;
    const float ts = sp.tassel_scale;
    const float sf = sp.sleeve_flare;
    const float ssa = sp.sleeve_sheer_alpha;

    // Slightly relaxed poise clearing the flared skirt cleanly
    const float skirt_push = 0.014f * std::fmax(0.0f, sp.skirt_width - 1.0f);
    struct AKey { Vec3 c; float r; };
    const std::array<AKey, 6> kBaseR_Side = {{ // side == 0 -> -X (character's RIGHT arm, viewer's LEFT)
        {{-0.154f, 1.306f, -0.006f}, 0.0335f},
        {{-0.175f, 1.258f, -0.008f}, 0.0305f},
        {{-0.204f, 1.192f, -0.005f}, 0.0272f},
        {{-0.230f - skirt_push * 0.4f, 1.104f, 0.008f}, 0.0242f},
        {{-0.228f - skirt_push * 0.8f, 1.020f, 0.036f}, 0.0216f},
        {{-0.214f - skirt_push,        0.946f, 0.068f}, 0.0176f}
    }};
    const std::array<AKey, 6> kBaseL_Side = {{ // side == 1 -> +X (character's LEFT arm, viewer's RIGHT)
        {{ 0.154f, 1.306f, -0.006f}, 0.0335f},
        {{ 0.175f, 1.258f, -0.008f}, 0.0305f},
        {{ 0.204f, 1.192f, -0.005f}, 0.0272f},
        {{ 0.230f + skirt_push * 0.4f, 1.104f, 0.008f}, 0.0242f},
        {{ 0.228f + skirt_push * 0.8f, 1.020f, 0.036f}, 0.0216f},
        {{ 0.214f + skirt_push,        0.946f, 0.068f}, 0.0176f}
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

    static constexpr int kRadialSegs = 22;
    static constexpr int kRings = 28;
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
        // Start tucked smoothly at u = 0.65 inside deltoid socket (zero shoulder seam!)
        for (int r = 0; r <= kRings; ++r) {
            const float u = 0.65f + 4.35f * (static_cast<float>(r) / static_cast<float>(kRings));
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

    // Apply `sleeve_cuff` SkinCompressionPass cleanly on arm skin
    const std::size_t arm_skin_end = m.vertices.size();
    if (!bands.empty() && comp_params.enabled) {
        skin_comp::OverlapColliders arm_col{};
        arm_col.set_band_clearance("sleeve_cuff", 0.0012f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, arm_skin_start, arm_skin_end, bands, comp_params, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &arm_col);
    }

    // --- 3a. Character's RIGHT Arm (`side == 0`, `-X`, viewer's LEFT):
    //         Continuous Off-Shoulder Draped Kimono Furisode Sleeve (`sleeve_flare`)!
    //         Bridges seamlessly from the bodice shoulder (r = 0) down past the elbow with
    //         natural vertical drapery folds, lilac-violet gradient, gold cuff & deep lining! ---
    {
        const auto& ac = caches[0];
        static constexpr int kR0 = 0;  // Starts right at shoulder seam (eliminating mid-bicep cutoff & rear gap!)
        static constexpr int kR1 = 23;
        const int n_rings = kR1 - kR0;

        std::vector<Vec3> P(static_cast<std::size_t>((n_rings + 1) * (kRadialSegs + 1)));
        std::vector<Vec3> N(P.size());
        auto at = [](int ir, int is) noexcept -> std::size_t {
            return static_cast<std::size_t>(ir) * static_cast<std::size_t>(kRadialSegs + 1) + static_cast<std::size_t>(is);
        };

        for (int ir = 0; ir <= n_rings; ++ir) {
            const int r = kR0 + ir;
            const float tv = static_cast<float>(ir) / static_cast<float>(n_rings);
            // Smooth off-shoulder cowl hugging deltoid at tv=0 -> sweeping wide furisode pouch (`sleeve_flare`)!
            const float base_clr = lerp_f(0.011f, 0.018f, tv);
            const float flare_r  = (0.048f * sf) * std::pow(tv, 1.22f);
            const float drop_y   = -(0.125f * sf) * std::pow(tv, 1.38f);
            // Gently bridge medial side toward torso bodice at top rings (`tv < 0.25`) so rear gap is 100% sealed!
            const float bridge_in = (1.0f - bunny_sdf::smoothstep_f(0.0f, 0.28f, tv));

            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                const float bottom_w = std::fmax(0.0f, -nrm.y * 0.78f + (nrm.x < 0.0f ? -nrm.x * 0.22f : 0.0f));
                // Natural vertical drapery folds along the flowing furisode sleeve
                const float fold = (0.0085f * std::fmin(sf, 1.6f)) * std::sin(ang * 7.0f) * tv * (0.35f + 0.65f * bottom_w);
                const float scallop = (ir == n_rings) ? (0.0080f * std::fabs(std::cos(ang * 4.0f))) : 0.0f;

                Vec3 c_ring = ac.centers[r];
                if (bridge_in > 0.01f) {
                    // Anchor top cuff smoothly into the right bodice off-shoulder seam
                    c_ring.x += 0.022f * bridge_in * (nrm.x > 0.0f ? 1.0f : 0.35f);
                    c_ring.y -= 0.020f * bridge_in;
                }
                Vec3 pos = c_ring + nrm * (ac.rads[r] + base_clr + flare_r * (0.45f + 0.55f * bottom_w) + fold + scallop);
                pos.y += drop_y * (0.20f + 0.80f * bottom_w);
                P[at(ir, s)] = pos;
            }
        }
        for (int ir = 0; ir <= n_rings; ++ir) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                const int sm = (s + kRadialSegs - 1) % kRadialSegs, sp_i = (s + 1) % kRadialSegs;
                const int rm = std::max(0, ir - 1), rp = std::min(n_rings, ir + 1);
                const Vec3 du = P[at(ir, sp_i)] - P[at(ir, sm)];
                const Vec3 dv = P[at(rp, s)] - P[at(rm, s)];
                Vec3 nrm = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
                const Vec3 rad = P[at(ir, s)] - ac.centers[kR0 + ir];
                if (dot(nrm, rad) < 0.0f) nrm = nrm * -1.0f;
                N[at(ir, s)] = nrm;
            }
        }

        const uint32_t sb = static_cast<uint32_t>(m.vertices.size());
        std::vector<Vec3> top_pip, bot_pip;
        for (int ir = 0; ir <= n_rings; ++ir) {
            const float tv = static_cast<float>(ir) / static_cast<float>(n_rings);
            for (int s = 0; s <= kRadialSegs; ++s) {
                Vec4 col = kKimonoWhite;
                Vec2 uv{kChCloth, 0.78f};
                if (ir == 0 || ir == n_rings) {
                    col = kGold; uv = {kChMetal, 0.94f};
                } else if (tv < 0.14f) {
                    col = kLilac; uv = {kChCloth, 0.84f};
                } else if (tv > 0.78f) {
                    col = mix4(kRoyalPurple, kDeepViolet, (tv - 0.78f) / 0.22f);
                    uv  = {kChCloth, 0.84f};
                } else if (tv > 0.48f) {
                    col = mix4(kSoftLilac, kRoyalPurple, (tv - 0.48f) / 0.30f);
                } else {
                    col = mix4(kKimonoWhite, kSoftLilac, (tv - 0.14f) / 0.34f);
                }
                m.vertices.push_back({P[at(ir, s)], N[at(ir, s)], col, uv});
                if (ir == 0) top_pip.push_back(P[at(ir, s)] + N[at(ir, s)] * 0.0018f);
                if (ir == n_rings) bot_pip.push_back(P[at(ir, s)] + N[at(ir, s)] * 0.0018f);
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int ir = 0; ir < n_rings; ++ir) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = sb + static_cast<uint32_t>(ir) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
        // Rich deep-violet inner kimono sleeve lining (visible cleanly from rear & below!)
        const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
        for (int ir = 0; ir <= n_rings; ++ir) {
            for (int s = 0; s <= kRadialSegs; ++s) {
                m.vertices.push_back({P[at(ir, s)] - N[at(ir, s)] * 0.0026f, N[at(ir, s)] * -1.0f,
                                      darken(kDeepViolet, 0.78f), {kChCloth, 0.62f}});
            }
        }
        for (int ir = 0; ir < n_rings; ++ir) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = lb + static_cast<uint32_t>(ir) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            }
        }
        append_tube(m, top_pip, std::vector<float>(top_pip.size(), 0.0022f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        append_tube(m, bot_pip, std::vector<float>(bot_pip.size(), 0.0024f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);

        // Sleek dark-violet & gold wrist cuff on right wrist
        const Vec3 wc = ac.centers[kRings - 2];
        const float wr = ac.rads[kRings - 2] + 0.0036f - cuff_inset * 0.65f;
        std::vector<Vec3> cband;
        for (int s = 0; s <= 18; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / 18.0f);
            cband.push_back(wc + (ac.fu[kRings - 2] * std::cos(ang) + ac.fv[kRings - 2] * std::sin(ang)) * wr);
        }
        append_tube(m, cband, std::vector<float>(cband.size(), 0.0052f), 7, kDeepViolet, kDeepViolet, {kChCloth, 0.80f}, false, false);
        append_tube(m, cband, std::vector<float>(cband.size(), 0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
    }

    // --- 3b. Character's LEFT Arm (`side == 1`, `+X`, viewer's RIGHT):
    //         Seated Layered Obsidian & Gold Pauldron w/ Upturned Curved Gold Crest Wing,
    //         Crimson Braided Cord + Tassel, Upper Armlet Band & Independent Sheer Sleeve! ---
    {
        const auto& ac = caches[1];

        // 1) Seated 3-Lame Armored Pauldron tightly hugging left deltoid (`ac.centers[1..3]`, zero floating!)
        if (ps > 0.02f) {
            // Anchor snugly over actual deltoid ball (`x` pulled tight onto arm_l[0]/ac.centers[1])
            const Vec3 deltoid_c = lerp_v3(ac.centers[0], ac.centers[2], 0.42f);
            const Vec3 sh_anchor = deltoid_c + Vec3{-0.008f, 0.014f, 0.000f};

            for (int lame = 0; lame < 3; ++lame) {
                const float lf = static_cast<float>(lame);
                const float y_hi = sh_anchor.y + (0.042f - lf * 0.036f) * ps;
                const float y_lo = y_hi - (0.048f - lf * 0.004f) * ps;
                const float rx_base = (0.046f + lf * 0.0075f) * ps;
                const float rz_base = (0.045f + lf * 0.0065f) * ps;
                static constexpr int kPU = 16, kPV = 6;

                const uint32_t pb = static_cast<uint32_t>(m.vertices.size());
                for (int iv = 0; iv <= kPV; ++iv) {
                    const float tv = static_cast<float>(iv) / static_cast<float>(kPV);
                    const float y  = lerp_f(y_hi, y_lo, tv);
                    // Hugs shoulder dome closely at top (`lame==0`), flares sleekly outward along arm curve
                    const float dome_in = (lame == 0) ? lerp_f(0.68f, 1.04f, tv) : lerp_f(0.88f, 1.12f, tv);
                    const float arm_dx  = 0.007f * lf * ps + 0.008f * tv * ps;
                    const bool is_gold_rim = (iv == 0 || iv == kPV);
                    for (int iu = 0; iu <= kPU; ++iu) {
                        const float tu = static_cast<float>(iu) / static_cast<float>(kPU);
                        const float ang = lerp_f(-1.38f, 1.38f, tu); // Wraps smoothly front (+Z) -> outer (+X) -> back (-Z)
                        const float ca = std::cos(ang), sa = std::sin(ang);
                        const bool side_rim = (iu == 0 || iu == kPU);
                        const bool gold = is_gold_rim || side_rim;
                        const float r_extra = gold ? 0.0016f : 0.0f;
                        const Vec3 pos{
                            sh_anchor.x + arm_dx + (rx_base * dome_in + r_extra) * (0.20f + 0.80f * ca),
                            y + (lame == 0 ? 0.010f * (1.0f - tv) * (1.0f - ca) * ps : 0.0f),
                            sh_anchor.z + (rz_base * dome_in + r_extra) * sa
                        };
                        const Vec3 nrm = normalize_safe({ca * 0.90f + 0.14f, 0.28f * (1.0f - tv), sa}, {1.0f, 0.2f, 0.0f});
                        m.vertices.push_back({pos, nrm, gold ? kGold : kObsidianArmor,
                                              gold ? Vec2{kChMetal, 0.95f} : Vec2{kChCloth, 0.56f}});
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

            // Upturned Curved Gold Crest Wing sweeping gracefully up from the upper outer pauldron edge!
            {
                static constexpr int kWS = 12;
                std::vector<Vec3> w_outer, w_inner;
                for (int i = 0; i <= kWS; ++i) {
                    const float t = static_cast<float>(i) / static_cast<float>(kWS);
                    const Vec3 p_out = sh_anchor + Vec3{
                        (0.036f + 0.056f * std::pow(t, 0.85f) - 0.012f * t * t) * ps,
                        (0.022f + 0.068f * std::pow(t, 1.35f)) * ps,
                        (0.008f - 0.018f * t) * ps
                    };
                    const float blade_w = lerp_f(0.020f, 0.0015f, std::pow(t, 0.90f)) * ps;
                    const Vec3 p_in = p_out + Vec3{-blade_w * 0.78f, -blade_w * 0.45f, 0.003f * ps};
                    w_outer.push_back(p_out);
                    w_inner.push_back(p_in);
                }
                const Vec3 wn = normalize_safe({-0.25f, 0.20f, 0.94f}, {0.0f, 0.0f, 1.0f});
                const uint32_t wb = static_cast<uint32_t>(m.vertices.size());
                for (int i = 0; i <= kWS; ++i) {
                    m.vertices.push_back({w_inner[static_cast<std::size_t>(i)], wn, kDeepViolet, {kChCloth, 0.84f}});
                    m.vertices.push_back({w_outer[static_cast<std::size_t>(i)], wn, kGoldBright, {kChMetal, 0.96f}});
                }
                for (int i = 0; i < kWS; ++i) {
                    const uint32_t a = wb + static_cast<uint32_t>(i * 2);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
                    m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
                }
                append_tube(m, w_outer, std::vector<float>(w_outer.size(), 0.0030f * std::sqrt(ps)), 6,
                            kGold, kGoldBright, {kChMetal, 0.96f});
            }

            // Gold electro crest stud + hanging crimson braided cord & red tassel beneath pauldron!
            const Vec3 p_crest = sh_anchor + Vec3{0.044f * ps, -0.022f * ps, 0.036f * ps};
            append_torus(m, p_crest, {0.65f, 0.16f, 0.74f}, 0.0135f * ps, 0.0028f * std::sqrt(ps),
                         kGoldBright, {kChMetal, 0.96f}, 14, 6);
            append_hanging_tassel(m, p_crest + Vec3{0.006f * ps, -0.012f * ps, 0.006f * ps},
                                  {0.16f, -1.0f, 0.10f}, 0.102f, ts * std::sqrt(ps), kCrimsonBright, kCrimsonBright);
        }

        // 2) Sleek Dark-Violet & Gold Upper-Armlet Band framing the top of the left sheer sleeve!
        static constexpr int kSR0 = 6;
        static constexpr int kSR1 = kRings - 2;
        if (ssa > 0.02f || ps > 0.02f) {
            const Vec3 ac_top = ac.centers[kSR0];
            const float ar_top = ac.rads[kSR0] + 0.0044f;
            const Vec3 t_up = normalize_safe(ac.centers[kSR0 + 1] - ac.centers[kSR0 - 1], {0.0f, -1.0f, 0.0f});
            std::vector<Vec3> aband, ag1, ag2;
            for (int s = 0; s <= 20; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / 20.0f);
                const Vec3 rad = ac.fu[kSR0] * std::cos(ang) + ac.fv[kSR0] * std::sin(ang);
                aband.push_back(ac_top + rad * ar_top);
                ag1.push_back(ac_top - t_up * 0.0075f + rad * (ar_top + 0.0010f));
                ag2.push_back(ac_top + t_up * 0.0075f + rad * (ar_top + 0.0010f));
            }
            append_tube(m, aband, std::vector<float>(aband.size(), 0.0076f), 7, kDeepViolet, kDeepViolet, {kChCloth, 0.80f}, false, false);
            append_tube(m, ag1,   std::vector<float>(ag1.size(),   0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
            append_tube(m, ag2,   std::vector<float>(ag2.size(),   0.0020f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        }

        // 3) Independent Fitted Sheer Dark Smoky-Violet Sleeve (`sleeve_sheer_alpha`, emitted into `sheer_pass`!)
        if (ssa > 0.02f) {
            const Vec4 sleeve_col{0.135f, 0.092f, 0.235f, clamp_val(ssa * 0.94f, 0.05f, 0.94f)};
            const uint32_t sb = static_cast<uint32_t>(sheer_pass.vertices.size());
            for (int r = kSR0; r <= kSR1; ++r) {
                const float off = 0.0032f;
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadialSegs));
                    const Vec3 nrm = normalize_safe(ac.fu[r] * std::cos(ang) + ac.fv[r] * std::sin(ang), ac.fu[r]);
                    sheer_pass.vertices.push_back({ac.centers[r] + nrm * (ac.rads[r] + off), nrm, sleeve_col, {kChTulle, 0.54f}});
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

        // 4) Crisp Dark-Violet & Gold Satin Wrist Cuff seated cleanly in `sleeve_cuff` groove!
        {
            const Vec3 wc = ac.centers[kRings - 2];
            const float wr = ac.rads[kRings - 2] + 0.0038f - cuff_inset * 0.68f;
            std::vector<Vec3> cband, cg1, cg2;
            const Vec3 t_ax = normalize_safe(ac.centers[kRings] - ac.centers[kRings - 4], {0.0f, -1.0f, 0.0f});
            for (int s = 0; s <= 20; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / 20.0f);
                const Vec3 rad = ac.fu[kRings - 2] * std::cos(ang) + ac.fv[kRings - 2] * std::sin(ang);
                cband.push_back(wc + rad * wr);
                cg1.push_back(wc - t_ax * 0.0105f + rad * (wr + 0.0011f));
                cg2.push_back(wc + t_ax * 0.0105f + rad * (wr + 0.0011f));
            }
            append_tube(m, cband, std::vector<float>(cband.size(), 0.0100f), 8, kDeepViolet, kDeepViolet, {kChCloth, 0.80f}, false, false);
            append_tube(m, cg1,   std::vector<float>(cg1.size(),   0.0022f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
            append_tube(m, cg2,   std::vector<float>(cg2.size(),   0.0022f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        }
    }

    // --- 3c. Poised Articulated 5-Finger Porcelain Hands (gently angled clear of skirt!) ---
    for (int side = 0; side < 2; ++side) {
        const auto& ac = caches[side];
        const Vec3 wrist = ac.centers[kRings];
        const Vec3 h_out = ac.fu[kRings];
        // Slight outward wrist poise so fingers float gracefully clear of skirt flare
        const Vec3 h_dir = normalize_safe(
            (ac.centers[kRings] - ac.centers[kRings - 2]) + h_out * 0.010f,
            {0.0f, -0.85f, 0.52f});
        const Vec3 h_lat = normalize_safe(cross(h_dir, h_out), {0.0f, 0.0f, 1.0f});
        const Vec3 palm_c = wrist + h_dir * (0.036f * hs);

        const std::size_t sh = m.vertices.size();
        m.add_tapered_limb(wrist, palm_c + h_dir * (0.022f * hs), 0.0162f * hs, 0.0206f * hs, 10, kPorcelain, true);
        m.add_ellipsoid(palm_c, {0.0155f * hs, 0.028f * hs, 0.0175f * hs}, 6, 8, kPorcelain);

        static constexpr float kFOff[4] = {-0.0165f, -0.0055f, 0.0060f, 0.0165f};
        static constexpr float kFLen[4] = {0.052f, 0.058f, 0.054f, 0.043f};
        static constexpr float kFRad[4] = {0.0047f, 0.0049f, 0.0046f, 0.0041f};
        static constexpr float kCurl[4] = {0.10f, 0.16f, 0.22f, 0.28f};
        for (int f = 0; f < 4; ++f) {
            const float lat_s = (side == 0 ? 1.0f : -1.0f) * kFOff[f] * hs;
            const float f_len = kFLen[f] * hs * fl;
            const float fr    = kFRad[f] * hs;
            const Vec3 p0 = palm_c + h_dir * (0.028f * hs) + h_lat * lat_s;
            const Vec3 d1 = normalize_safe(h_dir + h_lat * (lat_s * 3.8f) - h_out * (0.10f + kCurl[f] * 0.40f), h_dir);
            const Vec3 p1 = p0 + d1 * (f_len * 0.56f);
            const Vec3 d2 = normalize_safe(d1 - h_out * (0.22f + kCurl[f] * 0.62f), d1);
            const Vec3 p2 = p1 + d2 * (f_len * 0.44f);
            m.add_tapered_limb(p0, p1, fr, fr * 0.84f, 7, kPorcelain, true);
            m.add_tapered_limb(p1, p2, fr * 0.84f, fr * 0.56f, 7, kPorcelain, true);
        }
        {
            const float t_lat = (side == 0 ? -1.0f : 1.0f) * 0.022f * hs;
            const Vec3 t0 = wrist + h_dir * (0.022f * hs) + h_lat * t_lat - h_out * (0.007f * hs);
            const Vec3 t1 = t0 + normalize_safe(h_dir * 0.76f + h_lat * (t_lat * 26.0f) - h_out * 0.20f, h_dir) * (0.026f * hs * fl);
            const Vec3 t2 = t1 + normalize_safe(h_dir * 0.86f - h_out * 0.30f, h_dir) * (0.022f * hs * fl);
            m.add_tapered_limb(t0, t1, 0.0055f * hs, 0.0047f * hs, 7, kPorcelain, true);
            m.add_tapered_limb(t1, t2, 0.0047f * hs, 0.0033f * hs, 7, kPorcelain, true);
        }
        bunny_sdf::tag_accessory_range(m, sh, 0.16f);
    }
}

// =============================================================================
// 4a. Volumetric Anime Head Hair, Layered Feathered Bangs, Smooth Back Crown,
//     Chest-Clearing Cheek Lock, & Ornate Right-Side Fan-Crescent Kanzashi!
// =============================================================================
inline void append_head_hair_and_kanzashi(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const ShidenCustomParams& sp, bunny_head::AnimeFaceVariant face_variant)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    const float ts = sp.tassel_scale;
    const float ks = sp.kanzashi_scale;

    const auto hrec = face_recipe(face_variant);
    bunny_head::append_sculpted_anime_head(m, head_c, hrec);

    // 4a-1. Fuller Rounded High-Res Indigo-Violet Hair Crown Volume (18x28 smooth dome!)
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.580f, hz - 0.010f}, {0.114f, 0.113f, 0.116f}, 18, 28, kHairRoot);
        m.add_ellipsoid({hx, 1.532f, hz - 0.044f}, {0.106f, 0.092f, 0.094f}, 14, 22, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            const float t = clamp_val((1.69f - m.vertices[i].pos.y) / 0.28f, 0.0f, 1.0f);
            m.vertices[i].color = mix4(kHairRoot, kHairMid, t * 0.45f);
            m.vertices[i].uv = {2.0f, t};
        }
    }

    // 4a-2. Soft Layered Feathered Bangs (15 ribbons across inner wispy + outer feathered tiers!)
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[15] = {
            // Fine central feathered wisps framing the eyes softly
            {{ 0.002f, 1.672f, 0.036f}, { 0.007f, 1.652f, 0.104f}, { 0.003f, 1.594f, 0.120f}, {-0.005f, 1.526f, 0.116f}, 0.013f, 0.012f, 0.0014f, 0.0046f},
            {{-0.016f, 1.672f, 0.035f}, {-0.024f, 1.650f, 0.102f}, {-0.024f, 1.596f, 0.118f}, {-0.018f, 1.540f, 0.114f}, 0.015f, 0.014f, 0.0016f, 0.0048f},
            {{ 0.020f, 1.671f, 0.034f}, { 0.030f, 1.648f, 0.101f}, { 0.028f, 1.596f, 0.117f}, { 0.020f, 1.542f, 0.113f}, 0.015f, 0.014f, 0.0016f, 0.0048f},
            // Mid-forehead soft layered arch bangs
            {{-0.036f, 1.666f, 0.030f}, {-0.052f, 1.642f, 0.096f}, {-0.054f, 1.592f, 0.112f}, {-0.046f, 1.546f, 0.109f}, 0.020f, 0.018f, 0.0022f, 0.0056f},
            {{ 0.038f, 1.666f, 0.030f}, { 0.054f, 1.642f, 0.095f}, { 0.056f, 1.592f, 0.111f}, { 0.048f, 1.544f, 0.108f}, 0.020f, 0.018f, 0.0022f, 0.0056f},
            // Outer sweeping temple framing feathers
            {{-0.056f, 1.658f, 0.022f}, {-0.080f, 1.628f, 0.084f}, {-0.086f, 1.572f, 0.101f}, {-0.076f, 1.514f, 0.098f}, 0.023f, 0.020f, 0.0026f, 0.0060f},
            {{ 0.058f, 1.658f, 0.022f}, { 0.082f, 1.628f, 0.084f}, { 0.088f, 1.574f, 0.101f}, { 0.080f, 1.516f, 0.098f}, 0.023f, 0.020f, 0.0026f, 0.0060f},
            {{-0.072f, 1.644f, 0.012f}, {-0.100f, 1.608f, 0.068f}, {-0.106f, 1.546f, 0.085f}, {-0.096f, 1.482f, 0.082f}, 0.024f, 0.021f, 0.0028f, 0.0062f},
            {{ 0.074f, 1.644f, 0.012f}, { 0.102f, 1.608f, 0.068f}, { 0.108f, 1.546f, 0.085f}, { 0.098f, 1.480f, 0.082f}, 0.024f, 0.021f, 0.0028f, 0.0062f},
            // Secondary airy top-layer feather locks (adds lush rounded silhouette depth!)
            {{-0.010f, 1.678f, 0.024f}, {-0.016f, 1.660f, 0.096f}, {-0.014f, 1.616f, 0.120f}, {-0.008f, 1.568f, 0.118f}, 0.014f, 0.012f, 0.0016f, 0.0044f},
            {{ 0.012f, 1.678f, 0.024f}, { 0.018f, 1.660f, 0.096f}, { 0.016f, 1.616f, 0.120f}, { 0.010f, 1.568f, 0.118f}, 0.014f, 0.012f, 0.0016f, 0.0044f},
            {{-0.030f, 1.674f, 0.022f}, {-0.042f, 1.654f, 0.092f}, {-0.040f, 1.610f, 0.116f}, {-0.032f, 1.568f, 0.114f}, 0.016f, 0.014f, 0.0018f, 0.0046f},
            {{ 0.032f, 1.674f, 0.022f}, { 0.044f, 1.654f, 0.092f}, { 0.042f, 1.610f, 0.116f}, { 0.034f, 1.568f, 0.114f}, 0.016f, 0.014f, 0.0018f, 0.0046f},
            {{-0.064f, 1.652f, 0.016f}, {-0.092f, 1.618f, 0.074f}, {-0.096f, 1.560f, 0.094f}, {-0.088f, 1.500f, 0.092f}, 0.018f, 0.016f, 0.0020f, 0.0050f},
            {{ 0.066f, 1.652f, 0.016f}, { 0.094f, 1.618f, 0.074f}, { 0.098f, 1.560f, 0.094f}, { 0.090f, 1.500f, 0.092f}, 0.018f, 0.016f, 0.0020f, 0.0050f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.p2.x * 1.35f, 0.28f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool brow_trans = (face_variant == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.092f);
            bunny_head::add_hair_ribbon(m,
                {hx + b.p0.x, b.p0.y, hz + b.p0.z},
                {hx + b.p1.x, b.p1.y, hz + b.p1.z},
                {hx + b.p2.x, b.p2.y, hz + b.p2.z},
                {hx + b.p3.x, b.p3.y, hz + b.p3.z},
                out_h, b.wr, b.wm, b.wt, b.th, 12, kHairRoot, kHairTip, brow_trans);
        }
    }

    // 4a-3. Delicate Single Curved Lock Sweeping Across Left Cheek & Collarbone (`+X`, CLEAR of chest mesh!)
    //       + Soft Shorter Right Temple Lock (`-X`)
    {
        // Project lower collarbone control points strictly forward of the upper chest SDF (+0.022 m clearance!)
        Vec3 c2{hx + 0.096f, 1.402f, hz + 0.092f};
        Vec3 c3{hx + 0.088f, 1.278f, hz + 0.118f};
        auto push_clear_chest = [&](Vec3& pt) {
            for (int it = 0; it < 5; ++it) {
                const float sd = bunny_sdf::evaluate_body_sdf(pt, gp);
                if (sd >= 0.022f) break;
                pt.z += (0.024f - sd);
            }
        };
        push_clear_chest(c2);
        push_clear_chest(c3);

        bunny_head::add_hair_ribbon(m,
            {hx + 0.086f, 1.622f, hz + 0.022f},
            {hx + 0.116f, 1.524f, hz + 0.072f},
            c2, c3,
            normalize_safe({0.66f, 0.06f, 0.75f}, {1.0f, 0.0f, 0.0f}),
            0.017f, 0.014f, 0.0020f, 0.0052f, 16, kHairRoot, kHairTip);

        // Soft shorter right temple lock (`-X`, framing the kanzashi fan cleanly!)
        bunny_head::add_hair_ribbon(m,
            {hx - 0.086f, 1.620f, hz + 0.020f},
            {hx - 0.112f, 1.536f, hz + 0.064f},
            {hx - 0.102f, 1.462f, hz + 0.068f},
            {hx - 0.090f, 1.398f, hz + 0.058f},
            normalize_safe({-0.72f, 0.05f, 0.70f}, {-1.0f, 0.0f, 0.0f}),
            0.017f, 0.014f, 0.0020f, 0.0048f, 12, kHairRoot, kHairTip);
    }

    // 4a-4. Smooth Layered Back-of-Head Hair Ribbons gathering cleanly into Nape Clasp (zero bare rear ellipsoid!)
    {
        const Vec3 tie_p{hx, 1.482f, hz - 0.108f};
        static constexpr int kBackStrands = 11;
        for (int i = 0; i < kBackStrands; ++i) {
            const float frac = -1.0f + 2.0f * (static_cast<float>(i) / static_cast<float>(kBackStrands - 1));
            const float ang  = frac * 1.28f; // Sweeps across back crown from left temple around rear to right temple
            const float sa = std::sin(ang), ca = std::cos(ang);
            const Vec3 p0{hx + sa * 0.072f, 1.668f - 0.024f * frac * frac, hz - ca * 0.054f};
            const Vec3 p1{hx + sa * 0.112f, 1.592f - 0.014f * frac * frac, hz - ca * 0.108f};
            const Vec3 p2{hx + sa * 0.068f, 1.526f,                        hz - ca * 0.116f - 0.008f};
            const Vec3 p3 = tie_p + Vec3{frac * 0.014f, -0.008f, -0.002f};
            const Vec3 out_h = normalize_safe({sa * 0.80f, 0.14f, -ca}, {0.0f, 0.0f, -1.0f});
            bunny_head::add_hair_ribbon(m, p0, p1, p2, p3, out_h,
                                        0.024f, 0.028f, 0.012f, 0.0068f, 12, kHairRoot, kHairMid);
        }
    }

    // 4a-5. Ornate Right-Side Kanzashi Hairpin (`-X`, Viewer's LEFT, `kanzashi_scale`):
    //       Deep-Violet 3D Pleated Folding Fan + Sweeping Gold Crescent Blade + Twin Blossoms + Gold Tassel!
    if (ks > 0.02f) {
        const Vec3 hp_root{hx - 0.094f, 1.608f, hz + 0.006f}; // Seated snugly into right-temple hair mass!
        const Vec3 hp_n = normalize_safe({-0.66f, 0.24f, 0.72f}, {-1.0f, 0.0f, 0.0f});
        const Vec3 fan_u = normalize_safe(cross({0.0f, 1.0f, 0.0f}, hp_n), {-0.72f, 0.0f, -0.68f});
        const Vec3 fan_v = normalize_safe(cross(hp_n, fan_u), {0.0f, 1.0f, 0.0f});
        const float sk_r = std::sqrt(ks);

        // 1) Deep-Violet 3D Accordion-Pleated Folding Fan (9 sculpted zig-zag ribs!)
        {
            static constexpr int kPleats = 16; // 8 alternating valley/peak accordion folds
            const float r_in  = 0.016f * ks;
            const float r_out = 0.072f * ks;
            const float a_start = -0.30f;
            const float a_end   =  1.42f;
            const Vec3 fan_pivot = hp_root + Vec3{-0.004f * ks, -0.004f * ks, 0.004f * ks};

            std::vector<Vec3> outer_rim;
            outer_rim.reserve(kPleats + 1u);
            const uint32_t fb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kPleats; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kPleats);
                const float ang = lerp_f(a_start, a_end, t);
                const Vec3 rdir = normalize_safe(fan_u * std::cos(ang) + fan_v * std::sin(ang), fan_u);
                const float zig = ((i & 1) == 0 ? 1.0f : -1.0f) * 0.0042f * ks;
                const Vec3 p_i = fan_pivot + rdir * r_in + hp_n * (zig * 0.35f);
                const Vec3 p_o = fan_pivot + rdir * r_out + hp_n * zig;
                outer_rim.push_back(p_o);

                const Vec4 c_out = ((i & 1) == 0) ? kRoyalPurple : kPetalViolet;
                m.vertices.push_back({p_i, hp_n, kDeepViolet, {kChCloth, 0.84f}});
                m.vertices.push_back({p_o, hp_n, c_out,       {kChCloth, 0.88f}});

                // Delicate gold fan rib along every second peak fold (`CHANNEL M`)
                if ((i & 1) == 0) {
                    append_tube(m, {p_i + hp_n * 0.0010f, p_o + hp_n * 0.0012f},
                                {0.0014f * sk_r, 0.0010f * sk_r}, 5, kGold, kGoldBright, {kChMetal, 0.94f});
                }
            }
            for (int i = 0; i < kPleats; ++i) {
                const uint32_t a = fb + static_cast<uint32_t>(i * 2);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
            }
            // Crisp gold outer arc rim crowning the pleated fan
            append_tube(m, outer_rim, std::vector<float>(outer_rim.size(), 0.0022f * sk_r), 6,
                        kGold, kGoldBright, {kChMetal, 0.96f});
        }

        // 2) Sweeping Curved Gold Crescent Blade backing the folding fan (`CHANNEL M`)
        {
            static constexpr int kCS = 16;
            std::vector<Vec3> c_out, c_in;
            for (int i = 0; i <= kCS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kCS);
                const float ang = lerp_f(-0.42f, 1.88f, t);
                const float r_o = (0.088f * ks) * (0.72f + 0.34f * std::sin(t * kPi));
                const float bw  = (0.017f * ks) * std::sin(t * kPi);
                const Vec3 rdir = normalize_safe(fan_u * std::cos(ang) + fan_v * std::sin(ang), fan_u);
                c_out.push_back(hp_root + rdir * r_o - hp_n * (0.008f * ks));
                c_in.push_back(hp_root + rdir * std::fmax(0.014f * ks, r_o - bw) - hp_n * (0.006f * ks));
            }
            const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kCS; ++i) {
                m.vertices.push_back({c_in[static_cast<std::size_t>(i)],  hp_n, kGold,       {kChMetal, 0.92f}});
                m.vertices.push_back({c_out[static_cast<std::size_t>(i)], hp_n, kGoldBright, {kChMetal, 0.97f}});
            }
            for (int i = 0; i < kCS; ++i) {
                const uint32_t a = cb + static_cast<uint32_t>(i * 2);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 1u); m.indices.push_back(a + 3u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 2u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
            }
            append_tube(m, c_out, std::vector<float>(c_out.size(), 0.0028f * sk_r), 6, kGoldBright, kGold, {kChMetal, 0.96f});
            // Slender kanzashi gold hairpin rod piercing cleanly behind the fan
            append_tube(m, {hp_root + Vec3{0.012f * ks, -0.012f * ks, -0.010f * ks},
                            hp_root + Vec3{-0.095f * ks, 0.072f * ks, -0.022f * ks}},
                        {0.0032f * sk_r, 0.0012f * sk_r}, 6, kGold, kGoldBright, {kChMetal, 0.95f});
        }

        // 3) Two Layered Lavender 5-Petal Blossoms seated snugly at the fan base!
        append_five_petal_blossom(m, hp_root + Vec3{-0.022f * ks,  0.024f * ks, 0.022f * ks}, hp_n, 0.030f * ks, 0.22f);
        append_five_petal_blossom(m, hp_root + Vec3{-0.014f * ks, -0.014f * ks, 0.024f * ks}, hp_n, 0.022f * ks, 0.85f);

        // 4) Hanging Gold Tassel dangling gracefully beside her right cheek (`-X`)!
        append_hanging_tassel(m, hp_root + Vec3{-0.020f * ks, -0.028f * ks, 0.018f * ks},
                              {-0.12f, -1.0f, 0.06f}, 0.112f, ts * sk_r, kGold, kGoldBright, {kChMetal, 0.93f});
    }
}

// =============================================================================
// 4b. Continuous Lush 3-Strand Interwoven Back Braid (`braid_length`,
//     `braid_thickness`, `braid_side_sweep`) — ZERO Disconnected Grape Ellipsoids,
//     Guaranteed Positive Depth Clearance Behind Obi Bow, Sashes & Skirt!
// =============================================================================
inline void append_interwoven_back_braid(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp,
    const bunny_sdf::BodyRigFrame& rig,
    const ShidenCustomParams& sp,
    const BackClearanceEnvelope& back_env)
{
    const float bl = sp.braid_length;
    const float bt = sp.braid_thickness;
    const float sw = sp.braid_side_sweep; // -1 = right shoulder (-X), 0 = center back, +1 = left shoulder (+X)

    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c_canon{hx, 1.545f, hz + 0.008f};
    const Vec3 tie_canon{hx, 1.482f, hz - 0.108f};

    // Match the exact rigged nape position where the head's back hair gathers!
    auto map_head_pt = [&](Vec3 p) noexcept -> Vec3 {
        if (gp.body.is_default()) return p;
        const Vec3 head_c_rig{head_c_canon.x, rig.y_head_c, head_c_canon.z};
        return head_c_rig + (p - head_c_canon) * rig.bp.head_scale;
    };
    const Vec3 tie_rig = map_head_pt(tie_canon);

    // Snugly seated gold nape braid clasp
    append_torus(m, tie_rig, {0.0f, 0.86f, 0.50f}, 0.024f * std::sqrt(bt), 0.0052f, kGold, {kChMetal, 0.95f}, 18, 7);

    // Compute smooth spine curve in rigged space with STRICT non-clipping rear depth routing!
    const float drop_canon = 0.72f * bl;
    const float y_end_canon = std::fmax(0.18f, tie_canon.y - drop_canon);
    const float y_end_rig   = gp.body.is_default() ? y_end_canon : rig.map_y(y_end_canon);
    const float drop_rig    = std::fmax(0.14f, tie_rig.y - y_end_rig);

    const int n_rings = std::clamp(static_cast<int>(std::round(68.0f * std::sqrt(bl))), 42, 132);
    static constexpr int kBSegs = 24;

    std::vector<Vec3> spine(static_cast<std::size_t>(n_rings + 1));
    std::vector<float> rx_arr(static_cast<std::size_t>(n_rings + 1));
    std::vector<float> rz_arr(static_cast<std::size_t>(n_rings + 1));

    for (int ir = 0; ir <= n_rings; ++ir) {
        const float t = static_cast<float>(ir) / static_cast<float>(n_rings);
        const float y_rig = tie_rig.y - drop_rig * t;
        // Approximate canonical y for querying the body/obi/skirt rear envelope cleanly across torso scales!
        const float y_canon = lerp_f(tie_canon.y, y_end_canon, t);

        // Lush natural braid taper: snug at nape tie -> plump upper-mid plait -> sleek tapered end
        const float fullness = lerp_f(0.76f, 1.04f, bunny_sdf::smoothstep_f(0.0f, 0.14f, t))
                             * lerp_f(1.00f, 0.44f, std::pow(t, 1.15f));
        const float rx = 0.042f * bt * fullness;
        const float rz = 0.028f * bt * fullness;
        rx_arr[static_cast<std::size_t>(ir)] = rx;
        rz_arr[static_cast<std::size_t>(ir)] = rz;

        // Smooth lateral sweep (`braid_side_sweep` in [-1..+1]) + gentle natural S-curve at center
        const float s_wave = 0.016f * std::sin(t * kPi * 1.15f) * (1.0f - 0.6f * std::fabs(sw));
        const float sweep_x = sw * 0.21f * std::pow(t, 0.82f) * (0.85f + 0.15f * gp.body.shoulder_width_scale);
        const float x = tie_rig.x + sweep_x + s_wave;

        // Default graceful hang arc
        float z = tie_rig.z - 0.012f - 0.056f * std::sin(std::fmin(t * 1.25f, 1.0f) * kPi * 0.72f);

        // STRICT guaranteed rear clearance behind body, folded obi bow, trailing violet ribbons & skirt!
        const float env_min_z = back_env.min_back_z_at(y_canon, x);
        const float z_safe = env_min_z - (rz * 1.22f + 0.022f);
        // Smooth blend from nape tie into safe rear depth (`t > 0.04`)
        const float gate = bunny_sdf::smoothstep_f(0.02f, 0.16f, t);
        z = std::fmin(z, lerp_f(z, z_safe, gate));

        spine[static_cast<std::size_t>(ir)] = {x, y_rig, z};
    }

    // 4-pass gentle Laplacian Z/X smoothing (preserving pin at ir=0 and strictly never moving forward past safe Z!)
    for (int pass = 0; pass < 4; ++pass) {
        std::vector<Vec3> tmp = spine;
        for (int ir = 1; ir < n_rings; ++ir) {
            const float avg_z = 0.25f * spine[static_cast<std::size_t>(ir - 1)].z
                              + 0.50f * spine[static_cast<std::size_t>(ir)].z
                              + 0.25f * spine[static_cast<std::size_t>(ir + 1)].z;
            // Only move further backward or gently relax while strictly keeping clearance!
            const float t = static_cast<float>(ir) / static_cast<float>(n_rings);
            const float y_canon = lerp_f(tie_canon.y, y_end_canon, t);
            const float z_safe = back_env.min_back_z_at(y_canon, spine[static_cast<std::size_t>(ir)].x)
                               - (rz_arr[static_cast<std::size_t>(ir)] * 1.20f + 0.020f);
            const float gate = bunny_sdf::smoothstep_f(0.02f, 0.16f, t);
            tmp[static_cast<std::size_t>(ir)].z = std::fmin(avg_z, lerp_f(avg_z, z_safe, gate));
        }
        spine.swap(tmp);
    }

    // Build continuous interwoven 3-strand chevron surface mesh!
    const float plait_cycles = std::fmax(5.0f, 11.5f * std::pow(bl, 0.85f));
    std::vector<Vec3> P(static_cast<std::size_t>((n_rings + 1) * (kBSegs + 1)));
    std::vector<Vec3> N(P.size());
    std::vector<float> groove_w(P.size(), 0.0f);
    auto at = [](int ir, int is) noexcept -> std::size_t {
        return static_cast<std::size_t>(ir) * static_cast<std::size_t>(kBSegs + 1) + static_cast<std::size_t>(is);
    };

    for (int ir = 0; ir <= n_rings; ++ir) {
        const float t = static_cast<float>(ir) / static_cast<float>(n_rings);
        const std::size_t im = (ir > 0) ? static_cast<std::size_t>(ir - 1) : 0u;
        const std::size_t ip = (ir < n_rings) ? static_cast<std::size_t>(ir + 1) : static_cast<std::size_t>(n_rings);
        const Vec3 tang = normalize_safe(spine[ip] - spine[im], {0.0f, -1.0f, 0.0f});
        const Vec3 side = normalize_safe(cross({0.0f, 0.0f, -1.0f}, tang), {1.0f, 0.0f, 0.0f});
        const Vec3 back = normalize_safe(cross(tang, side), {0.0f, 0.0f, -1.0f});

        const float rx = rx_arr[static_cast<std::size_t>(ir)];
        const float rz = rz_arr[static_cast<std::size_t>(ir)];
        const float u_phase = t * kTwoPi * plait_cycles;
        // Fade chevron relief cleanly at nape tie and bottom clasp
        const float relief_env = bunny_sdf::smoothstep_f(0.0f, 0.08f, t) * (1.0f - bunny_sdf::smoothstep_f(0.92f, 1.0f, t));

        for (int s = 0; s <= kBSegs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kBSegs));
            const float ca = std::cos(ang); // -1..+1 lateral X
            const float sa = std::sin(ang); // -1..+1 front/back Z

            // Interwoven 3-strand chevron displacement:
            //   - Diagonal alternating left/right plait lobes (`abs(ca)` shifts phase linearly -> crisp V-chevron!)
            //   - Subtle alternating lateral weave wiggle + center vertical interlock cleft
            const float chevron_ph = u_phase - 1.55f * std::fabs(ca) + (ca >= 0.0f ? 0.0f : kPi);
            const float lobe_puff  = 0.5f + 0.5f * std::cos(chevron_ph);
            const float center_cleft = std::exp(-std::pow(ca / 0.24f, 2.0f));
            const float radial_mod = 1.0f + relief_env * (0.24f * (lobe_puff - 0.35f) - 0.16f * center_cleft * (0.5f + 0.5f * std::fabs(sa)));
            const float lat_wiggle = 0.09f * rx * relief_env * std::sin(u_phase);

            const Vec3 pos = spine[static_cast<std::size_t>(ir)]
                           + side * (ca * rx * radial_mod + lat_wiggle)
                           + back * (sa * rz * radial_mod);
            P[at(ir, s)] = pos;
            groove_w[at(ir, s)] = relief_env * clamp_val((1.0f - lobe_puff) * 0.55f + center_cleft * 0.45f, 0.0f, 1.0f);
        }
    }

    for (int ir = 0; ir <= n_rings; ++ir) {
        for (int s = 0; s <= kBSegs; ++s) {
            const int sm = (s + kBSegs - 1) % kBSegs, sp_i = (s + 1) % kBSegs;
            const int rm = std::max(0, ir - 1), rp = std::min(n_rings, ir + 1);
            const Vec3 du = P[at(ir, sp_i)] - P[at(ir, sm)];
            const Vec3 dv = P[at(rp, s)] - P[at(rm, s)];
            Vec3 nrm = normalize_safe(cross(du, dv), {0.0f, 0.0f, -1.0f});
            const Vec3 rad = P[at(ir, s)] - spine[static_cast<std::size_t>(ir)];
            if (dot(nrm, rad) < 0.0f) nrm = nrm * -1.0f;
            N[at(ir, s)] = nrm;
        }
    }

    const uint32_t bb = static_cast<uint32_t>(m.vertices.size());
    for (int ir = 0; ir <= n_rings; ++ir) {
        const float t = static_cast<float>(ir) / static_cast<float>(n_rings);
        const Vec4 base_hc = mix4(kHairRoot, kHairTip, std::pow(t, 0.85f));
        for (int s = 0; s <= kBSegs; ++s) {
            // Subtle darker indigo-violet depth inside braid weave creases so chevron plait pops cleanly!
            const float gw = groove_w[at(ir, s)];
            const Vec4 col = darken(base_hc, 1.0f - 0.24f * gw);
            m.vertices.push_back({P[at(ir, s)], N[at(ir, s)], col, {2.0f, t}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kBSegs + 1);
    for (int ir = 0; ir < n_rings; ++ir) {
        for (int s = 0; s < kBSegs; ++s) {
            const uint32_t a = bb + static_cast<uint32_t>(ir) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }

    // Lower gold braid clasp + lush 5-ribbon feathered hair brush tip!
    const Vec3 b_end = spine[static_cast<std::size_t>(n_rings)];
    const Vec3 b_tan = normalize_safe(spine[static_cast<std::size_t>(n_rings)] - spine[static_cast<std::size_t>(n_rings - 2)],
                                      {0.0f, -1.0f, 0.0f});
    append_torus(m, b_end - b_tan * 0.012f, b_tan, 0.020f * bt, 0.0046f * std::sqrt(bt),
                 kGold, {kChMetal, 0.95f}, 16, 6);

    for (int k = -2; k <= 2; ++k) {
        const float sf = static_cast<float>(k) * 0.5f;
        const float spread = 0.032f * bt;
        const float tip_len = 0.175f * std::sqrt(bl);
        bunny_head::add_hair_ribbon(m,
            b_end + Vec3{sf * 0.012f * bt, 0.006f, 0.0f},
            b_end + Vec3{sf * spread * 0.85f, -tip_len * 0.34f, -0.012f},
            b_end + Vec3{sf * spread * 1.15f, -tip_len * 0.72f, -0.010f},
            b_end + Vec3{sf * spread * 0.75f, -tip_len,          0.004f},
            normalize_safe({sf * 0.38f, 0.10f, -0.92f}, {0.0f, 0.0f, -1.0f}),
            0.015f * bt, 0.020f * bt, 0.0022f, 0.0058f * std::sqrt(bt), 10, kHairTip, kPetalViolet);
    }
}

// =============================================================================
// 5. FINAL `CHANNEL F2` SHEER PASS (Emitted STRICTLY LAST!):
//    - Twin Sheer Smoky-Charcoal Shoulder-Cap Yokes w/ Open Chest Keyhole
//      (strictly positive clearance via `sample_upper_body_pt`!)
//    - Crackling Jagged Lightning-Arc Halo (`halo_scale`, `halo_jaggedness`) +
//      Horizontal Eye-Diamond Electro Crown Crest w/ Mitsudomoe Emblem +
//      Luminous Sparks/Petals & 6 Glowing Mitsudomoe Ring Nodes!
// =============================================================================
inline void append_sheer_yoke_and_violet_halo(
    MeshData& sheer_pass, const bunny_sdf::CharacterGeomParams& gp, const ShidenCustomParams& sp)
{
    const float ta = sp.tulle_alpha;
    const float kh = sp.keyhole_openness;
    const float hs = sp.halo_scale;
    const float hj = sp.halo_jaggedness;

    // 5a. Twin Sheer Smoky-Charcoal Shoulder-Cap Yokes + Open Bare-Skin Keyhole (`tulle_alpha`, `keyhole_openness`)
    if (ta > 0.02f) {
        static constexpr int kYU_Side = 26;
        static constexpr int kYV      = 12;
        const Vec4 yoke_col{0.112f, 0.088f, 0.172f, clamp_val(ta * 0.90f, 0.05f, 0.92f)};

        // Emit symmetric RIGHT (`side = -1`) and LEFT (`side = +1`) shoulder-cap yokes that
        // meet seamlessly at center back (`+-pi`) and open cleanly around the front teardrop keyhole!
        for (int side_idx = 0; side_idx < 2; ++side_idx) {
            const float sgn = (side_idx == 0) ? -1.0f : 1.0f;
            const uint32_t yb = static_cast<uint32_t>(sheer_pass.vertices.size());

            for (int iv = 0; iv <= kYV; ++iv) {
                const float tv = static_cast<float>(iv) / static_cast<float>(kYV); // 0 = bodice seam, 1 = collar base
                const float kh_start = eval_keyhole_half_theta(tv, kh);
                const float th_a = sgn * kh_start;
                const float th_b = sgn * kPi;

                for (int iu = 0; iu <= kYU_Side; ++iu) {
                    const float tu = static_cast<float>(iu) / static_cast<float>(kYU_Side);
                    const float th = lerp_f(th_a, th_b, tu);
                    const float abs_th = std::fabs(th);

                    // Lower edge tucks cleanly into kimono bodice front/back AND arches neatly over shoulder cap!
                    const float shoulder_arch = 0.042f * std::exp(-std::pow((abs_th - 1.56f) / 0.34f, 2.0f));
                    const float y_lo = eval_bodice_top_y(th, kh) - 0.004f + shoulder_arch;
                    const float y_hi = 1.368f;
                    const float y = lerp_f(y_lo, y_hi, tv);

                    // Strict >= +5.5 mm outward clearance over full body SDF (including deltoids & scapulae!)
                    Vec3 nrm{};
                    const Vec3 p = sample_upper_body_pt(th, y, 0.0056f, gp, &nrm);
                    sheer_pass.vertices.push_back({p, nrm, yoke_col, {kChTulle, 0.46f}});
                }
            }
            const uint32_t stride = static_cast<uint32_t>(kYU_Side + 1);
            for (int iv = 0; iv < kYV; ++iv) {
                for (int iu = 0; iu < kYU_Side; ++iu) {
                    const uint32_t a = yb + static_cast<uint32_t>(iv) * stride + static_cast<uint32_t>(iu);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    if (sgn > 0.0f) {
                        sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(c); sheer_pass.indices.push_back(d);
                        sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(d); sheer_pass.indices.push_back(b);
                    } else {
                        sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(d); sheer_pass.indices.push_back(c);
                        sheer_pass.indices.push_back(a); sheer_pass.indices.push_back(b); sheer_pass.indices.push_back(d);
                    }
                }
            }
        }
    }

    // 5b. High-Craft Crackling Lightning-Arc Halo & Horizontal Eye-Diamond Electro-Tomoe Crown!
    if (hs > 0.02f) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.46f, gp), 1.500f, bunny_sdf::spine_z_for(1.46f, gp) - 0.245f};
        const float r_main = 0.352f * hs;
        const float hs_r   = std::sqrt(hs);
        const Vec2 uv_halo{4.85f, 2.0f}; // Emissive translucent halo VFX (zero outline!)

        // Deterministic crackling triangle-wave helper for sharp anime lightning zig-zags!
        auto tri_wave = [](float x) noexcept -> float {
            const float f = x - std::floor(x);
            return 1.0f - 4.0f * std::fabs(f - 0.5f);
        };

        // 1) Crackling Jagged Violet-White Lightning-Arc Ring (`halo_jaggedness` in [0..2])
        {
            static constexpr int kLSegs = 128;
            std::vector<Vec3> outer_pts, core_pts;
            std::vector<float> outer_r, core_r;
            outer_pts.reserve(kLSegs + 1u);
            core_pts.reserve(kLSegs + 1u);
            outer_r.reserve(kLSegs + 1u);
            core_r.reserve(kLSegs + 1u);

            for (int i = 0; i <= kLSegs; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(kLSegs);
                const float ang = 0.5f * kPi + u * kTwoPi; // 0 = 12 o'clock top crown
                // Smoothly quiet crackle right at the 12 o'clock crown join so arc meets crest cleanly!
                const float crown_quiet = bunny_sdf::smoothstep_f(0.02f, 0.09f, std::fmin(u, 1.0f - u));
                const float zig1 = tri_wave(u * 19.0f + 0.13f);
                const float zig2 = tri_wave(u * 37.0f + 0.41f);
                const float spike = (0.0155f * zig1 + 0.0082f * zig2) * hj * hs * crown_quiet;
                const float z_jit = (0.0065f * tri_wave(u * 23.0f + 0.27f)) * hj * hs * crown_quiet;

                const float r_o = r_main + spike;
                const float r_c = r_main - 0.008f * hs + spike * 1.18f;
                outer_pts.push_back(hc + Vec3{std::cos(ang) * r_o, std::sin(ang) * r_o, z_jit});
                core_pts.push_back(hc + Vec3{std::cos(ang) * r_c, std::sin(ang) * r_c, z_jit + 0.003f * hs_r});
                outer_r.push_back((0.0108f + 0.0024f * std::fabs(zig1) * std::fmin(hj, 1.5f)) * hs_r);
                core_r.push_back((0.0044f + 0.0014f * std::fabs(zig2) * std::fmin(hj, 1.5f)) * hs_r);
            }
            append_tube(sheer_pass, outer_pts, outer_r, 7, kHaloViolet, kHaloViolet, uv_halo, false, false);
            append_tube(sheer_pass, core_pts,  core_r,  6, kHaloCore,   kHaloCore,   uv_halo, false, false);

            // Extra secondary crackling fork-arc wisps when `halo_jaggedness > 0.25`!
            if (hj > 0.25f) {
                const float fork_s = clamp_val((hj - 0.25f) / 1.0f, 0.0f, 1.75f);
                for (int k = 0; k < 8; ++k) {
                    const float a_mid = 0.5f * kPi + kTwoPi * ((static_cast<float>(k) + 0.5f) / 8.0f);
                    std::vector<Vec3> fpts;
                    std::vector<float> frads;
                    for (int j = 0; j <= 6; ++j) {
                        const float ft = static_cast<float>(j) / 6.0f;
                        const float a  = a_mid + (ft - 0.5f) * 0.24f;
                        const float off = (0.022f + 0.016f * tri_wave(ft * 3.0f + static_cast<float>(k) * 0.31f))
                                        * fork_s * hs * std::sin(ft * kPi);
                        fpts.push_back(hc + Vec3{std::cos(a) * (r_main + off), std::sin(a) * (r_main + off), 0.004f * hs_r});
                        frads.push_back(0.0028f * hs_r * std::sin(ft * kPi) + 0.0008f * hs_r);
                    }
                    append_tube(sheer_pass, fpts, frads, 5, kHaloCore, kHaloViolet, uv_halo, true, true);
                }
            }
        }

        // 2) Top Crown (12 o'clock): Glowing Horizontal Diamond / Eye-Shaped Violet Electro Crest
        //    housing a Crisp 3-Fold Glowing Mitsudomoe Emblem at the Center!
        {
            const Vec3 top_c = hc + Vec3{0.0f, r_main + 0.018f * hs, 0.006f};
            const float ew = 0.088f * hs; // Horizontal eye-diamond half-width
            const float eh = 0.048f * hs; // Vertical eye-diamond half-height

            // Upper & lower curved eye-diamond luminous arches (outer violet aura + inner bright core!)
            for (float sgn_y : {-1.0f, 1.0f}) {
                std::vector<Vec3> arc_o, arc_i;
                static constexpr int kEA = 16;
                for (int i = 0; i <= kEA; ++i) {
                    const float u = -1.0f + 2.0f * (static_cast<float>(i) / static_cast<float>(kEA));
                    const float curve = std::pow(std::fmax(0.0f, 1.0f - u * u), 0.78f);
                    arc_o.push_back(top_c + Vec3{u * ew, sgn_y * eh * curve, 0.0f});
                    arc_i.push_back(top_c + Vec3{u * (ew * 0.76f), sgn_y * (eh * 0.72f) * curve, 0.003f * hs_r});
                }
                append_tube(sheer_pass, arc_o, std::vector<float>(arc_o.size(), 0.0085f * hs_r), 6, kHaloViolet, kHaloViolet, uv_halo);
                append_tube(sheer_pass, arc_i, std::vector<float>(arc_i.size(), 0.0036f * hs_r), 5, kHaloCore,   kHaloCore,   uv_halo);
            }
            // Subtle pointed vertical spire fins crowning the eye-diamond
            append_tube(sheer_pass, {top_c + Vec3{0.0f, eh * 0.85f, 0.0f}, top_c + Vec3{0.0f, eh * 1.48f, 0.0f}},
                        {0.0068f * hs_r, 0.0012f * hs_r}, 6, kHaloCore, kHaloViolet, uv_halo);
            append_tube(sheer_pass, {top_c + Vec3{-ew * 0.92f, 0.0f, 0.0f}, top_c + Vec3{-ew * 1.24f, 0.0f, 0.0f}},
                        {0.0055f * hs_r, 0.0010f * hs_r}, 5, kHaloCore, kHaloViolet, uv_halo);
            append_tube(sheer_pass, {top_c + Vec3{ ew * 0.92f, 0.0f, 0.0f}, top_c + Vec3{ ew * 1.24f, 0.0f, 0.0f}},
                        {0.0055f * hs_r, 0.0010f * hs_r}, 5, kHaloCore, kHaloViolet, uv_halo);

            // Crisp glowing 3-fold Mitsudomoe emblem floating right inside the crown eye-diamond!
            append_mitsudomoe_emblem(sheer_pass, top_c + Vec3{0.0f, 0.0f, 0.004f * hs_r},
                                     {0.0f, 0.0f, 1.0f}, 0.028f * hs, 0.0042f * hs_r,
                                     kHaloCore, kHaloViolet, uv_halo);
        }

        // 3) 6 Crisp Glowing Mitsudomoe Ring Nodes around the Halo Circumference
        for (int k = 1; k <= 6; ++k) {
            const float ang = 0.5f * kPi + kTwoPi * (static_cast<float>(k) / 7.0f);
            const Vec3 np = hc + Vec3{std::cos(ang) * r_main, std::sin(ang) * r_main, 0.005f * hs_r};
            const float nr = 0.026f * hs;
            append_torus(sheer_pass, np, {0.0f, 0.0f, 1.0f}, nr, 0.0054f * hs_r, kHaloViolet, uv_halo, 16, 6);
            append_torus(sheer_pass, np + Vec3{0.0f, 0.0f, 0.002f * hs_r}, {0.0f, 0.0f, 1.0f},
                         nr * 0.84f, 0.0022f * hs_r, kHaloCore, uv_halo, 14, 5);
            append_mitsudomoe_emblem(sheer_pass, np + Vec3{0.0f, 0.0f, 0.0025f * hs_r}, {0.0f, 0.0f, 1.0f},
                                     nr * 0.62f, 0.0026f * hs_r, kHaloCore, kHaloViolet, uv_halo);
        }

        // 4) 12 Luminous Diamond Energy Sparks / Electro Petals Orbiting the Lightning Arc
        for (int k = 0; k < 12; ++k) {
            const float ang = 0.5f * kPi + kTwoPi * ((static_cast<float>(k) + 0.35f) / 12.0f);
            const float r_sp = r_main + (((k & 1) == 0) ? 0.044f : -0.040f) * hs * (0.75f + 0.25f * std::fmin(hj, 1.6f));
            const Vec3 sp_c = hc + Vec3{std::cos(ang) * r_sp, std::sin(ang) * r_sp, 0.006f * hs_r};
            const Vec3 rdir{std::cos(ang), std::sin(ang), 0.0f};
            const Vec3 tdir{-std::sin(ang), std::cos(ang), 0.0f};
            const float sl = (0.015f + 0.004f * (k % 3)) * hs;
            const float sw = 0.0065f * hs;
            const uint32_t vb = static_cast<uint32_t>(sheer_pass.vertices.size());
            sheer_pass.vertices.push_back({sp_c + rdir * sl,  {0,0,1}, kHaloCore,  uv_halo});
            sheer_pass.vertices.push_back({sp_c + tdir * sw,  {0,0,1}, kHaloSpark, uv_halo});
            sheer_pass.vertices.push_back({sp_c - rdir * sl,  {0,0,1}, kHaloViolet,uv_halo});
            sheer_pass.vertices.push_back({sp_c - tdir * sw,  {0,0,1}, kHaloSpark, uv_halo});
            sheer_pass.indices.push_back(vb + 0u); sheer_pass.indices.push_back(vb + 1u); sheer_pass.indices.push_back(vb + 2u);
            sheer_pass.indices.push_back(vb + 0u); sheer_pass.indices.push_back(vb + 2u); sheer_pass.indices.push_back(vb + 3u);
            sheer_pass.indices.push_back(vb + 0u); sheer_pass.indices.push_back(vb + 2u); sheer_pass.indices.push_back(vb + 1u);
            sheer_pass.indices.push_back(vb + 0u); sheer_pass.indices.push_back(vb + 3u); sheer_pass.indices.push_back(vb + 2u);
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
    sp.braid_length        = ctx.custom_param("braid_length",        1.00f);
    sp.halo_scale          = ctx.custom_param("halo_scale",          1.00f);
    sp.tulle_alpha         = ctx.custom_param("tulle_alpha",         0.58f);
    sp.pauldron_scale      = ctx.custom_param("pauldron_scale",      1.00f);
    sp.skirt_length        = ctx.custom_param("skirt_length",        0.330f);
    sp.skirt_width         = ctx.custom_param("skirt_width",         1.00f);
    sp.tassel_scale        = ctx.custom_param("tassel_scale",        1.00f);
    sp.keyhole_openness    = ctx.custom_param("keyhole_openness",    1.00f);
    sp.collar_height       = ctx.custom_param("collar_height",       1.00f);
    sp.sleeve_flare        = ctx.custom_param("sleeve_flare",        1.00f);
    sp.sleeve_sheer_alpha  = ctx.custom_param("sleeve_sheer_alpha",  0.58f);
    sp.obi_bow_scale       = ctx.custom_param("obi_bow_scale",       1.00f);
    sp.obi_medallion_scale = ctx.custom_param("obi_medallion_scale", 1.00f);
    sp.kanzashi_scale      = ctx.custom_param("kanzashi_scale",      1.00f);
    sp.braid_thickness     = ctx.custom_param("braid_thickness",     1.00f);
    sp.braid_side_sweep    = ctx.custom_param("braid_side_sweep",    0.00f);
    sp.halo_jaggedness     = ctx.custom_param("halo_jaggedness",     1.00f);
    sp.stocking_alpha      = ctx.custom_param("stocking_alpha",      0.78f);
    sp = sanitize_params(sp);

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

    // 1b. Selective SkinCompressionPass using actual rendered inner clearances
    //     (if collar is hidden via collar_height == 0, push collar clearance outside skin -> zero phantom dent!)
    static constexpr float kShidenCollarClear = 0.0026f;
    static constexpr float kShidenObiClear    = 0.0055f;
    static constexpr float kShidenCuffClear   = 0.0012f;
    const float eff_collar_clear = (sp.collar_height > 0.02f) ? kShidenCollarClear : 0.050f;
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders shiden_col{};
        shiden_col.set_band_clearance("collar_rim",    eff_collar_clear);
        shiden_col.set_band_clearance("obi_waist_rim", kShidenObiClear);
        shiden_col.set_band_clearance("sleeve_cuff",   kShidenCuffClear);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, body_skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &shiden_col);
    }

    const float collar_ov = ctx.compression.query_band_overlap(ctx.compression_bands, "collar_rim",    eff_collar_clear);
    const float obi_ov    = ctx.compression.query_band_overlap(ctx.compression_bands, "obi_waist_rim", kShidenObiClear);
    const float cuff_ov   = ctx.compression.query_band_overlap(ctx.compression_bands, "sleeve_cuff",   kShidenCuffClear);
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        const bool on_col = (collar_ov > 1e-6f) && (sp.collar_height > 0.02f);
        const bool on_obi = (obi_ov    > 1e-6f);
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

    // Disable legacy bunny fishnets (Shiden uses sculpted CHANNEL S stockings toggled by stocking_alpha!)
    for (std::size_t i = 0; i < body_skin_end; ++i) {
        auto& v = m.vertices[i];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.985f) {
            v.uv = {1.0f, 0.95f};
        }
    }

    const float collar_inset = (collar_ov > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "collar_rim") : 0.0f;
    const float obi_inset    = (obi_ov    > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "obi_waist_rim") : 0.0f;
    const float cuff_inset   = (cuff_ov   > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "sleeve_cuff") : 0.0f;

    // 2. High Mandarin Collar, Keyhole Piping, Crossed V-Wrap Kimono Bodice, Pleated Obi & Back Bow,
    //    Seamless Pleated Kimono Skirt & Adjustable Stockings
    BackClearanceEnvelope back_env{};
    append_collar_bodice_and_obi(m, gp, sp, collar_inset, obi_inset, back_env);
    append_scalloped_skirt_and_stockings(m, gp, sp);

    // Build sheer shoulder-cap yokes + crackling lightning halo in canonical space; emit STRICTLY LAST!
    MeshData sheer_pass{};
    append_sheer_yoke_and_violet_halo(sheer_pass, gp, sp);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer_pass, 0u, sheer_pass.vertices.size(), rig);
    }

    // 3. Asymmetric Arms (Continuous Right Furisode Sleeve; Seated Winged Left Pauldron + Sheer Fitted Sleeve!)
    append_asymmetric_arms_pauldron_and_sleeves(m, sheer_pass, gp, sp, ctx.compression_bands, ctx.compression, cuff_inset);

    // 4. Grounded Dark-Violet & Gold Shrine Boots seated FLUSH against stockings (`y = 0.0 m`)
    append_shrine_footwear(m, gp, rig);

    // 5. Next-Gen Anime Head (Beauty Mark!), Volumetric Hair, Feathered Bangs, Cheek Lock & Fan-Crescent Kanzashi
    const std::size_t head_start = m.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_and_kanzashi(m, gp, sp, fv);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
    }

    // 5b. Continuous 3-Strand Interwoven Back Braid (routed strictly behind rigged obi bow, sashes & skirt!)
    append_interwoven_back_braid(m, gp, rig, sp, back_env);

    // 6. Emit `CHANNEL F2` Sheer Pass (Twin Shoulder Yokes + Left Sheer Sleeve + Lightning Halo) STRICTLY LAST!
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
