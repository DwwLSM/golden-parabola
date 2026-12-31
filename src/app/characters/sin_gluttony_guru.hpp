#pragma once
// =============================================================================
// src/app/characters/sin_gluttony_guru.hpp — "Guru (Sugar-Frost)" — Gluttony
//   24H Convenience-Store Ghost Girl: Melting Syrup Twin-Tails, Oversized Clear
//   Neon-Splattered Raincoat, Pull-Tab Choker, Neon Ramen Bowl & Fizzy Soda Cup
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_gluttony {

struct GluttonyCustomParams {
    float raincoat_alpha{0.48f};         // Clear-vinyl raincoat opacity [0.00 .. 1.00]
    float syrup_hair_glow{1.00f};        // Melting amber syrup tips & fizzy bubbles [0.00 .. 2.00]
    float prop_scale{1.00f};             // Ramen bowl & iced-soda cup scale (0 hides) [0.00 .. 1.80]
    float pulltab_necklace_scale{1.00f}; // Floating soda pull-tab choker ring [0.00 .. 1.80]
    float skirt_length{0.290f};          // Pleated mini-skirt drop (m) [0.16 .. 0.55]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.concentric_iris = true;
    r.fang_open_smile = true;
    r.skin_color  = {0.962f, 0.922f, 0.946f, 1.0f}; // Pale ghostly porcelain
    r.hair_root   = {0.720f, 0.830f, 0.945f, 1.0f}; // Pale silver-blue
    r.hair_tip    = {0.980f, 0.680f, 0.160f, 1.0f}; // Melting amber syrup tips
    r.iris_top    = {0.680f, 0.360f, 0.040f};       // Deep honey-amber canopy
    r.iris_mid    = {0.980f, 0.720f, 0.100f};       // Hypnotic glowing amber-yellow
    r.iris_glow   = {1.000f, 0.950f, 0.480f};       // Bright fizzy golden highlight
    r.brow_color  = {0.420f, 0.500f, 0.620f};
    r.blush_color = {0.980f, 0.520f, 0.660f};
    r.lip_color   = {0.760f, 0.240f, 0.360f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.962f, 0.922f, 0.946f, 1.0f};
inline constexpr Vec4 kCharcoal{0.115f, 0.118f, 0.145f, 1.0f};
inline constexpr Vec4 kCharcoalHi{0.185f, 0.192f, 0.230f, 1.0f};
inline constexpr Vec4 kApronDark{0.072f, 0.088f, 0.112f, 1.0f};
inline constexpr Vec4 kApronStripe{0.180f, 0.840f, 0.680f, 1.0f};
inline constexpr Vec4 kSkirtDark{0.105f, 0.098f, 0.142f, 1.0f};
inline constexpr Vec4 kSkirtPlaid{0.920f, 0.320f, 0.580f, 1.0f};
inline constexpr Vec4 kHairRoot{0.730f, 0.840f, 0.955f, 1.0f};
inline constexpr Vec4 kHairMid{0.580f, 0.740f, 0.900f, 1.0f};
inline constexpr Vec4 kSyrupAmber{1.000f, 0.680f, 0.120f, 0.84f};
inline constexpr Vec4 kSyrupGlow{1.000f, 0.880f, 0.320f, 0.90f};
inline constexpr Vec4 kSilverTab{0.840f, 0.880f, 0.940f, 1.0f};
inline constexpr Vec4 kNeonPink{1.000f, 0.260f, 0.660f, 1.0f};
inline constexpr Vec4 kNeonMint{0.220f, 0.960f, 0.740f, 1.0f};
inline constexpr Vec4 kNeonCyan{0.200f, 0.900f, 1.000f, 1.0f};
inline constexpr Vec4 kSneakerWhite{0.930f, 0.940f, 0.970f, 1.0f};

// 1. Dark Charcoal Hoodie + Convenience-Store Apron + Pleated Mini-Skirt
inline void append_hoodie_apron_and_skirt(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const GluttonyCustomParams& cp)
{
    // 1a. Relaxed charcoal hoodie torso shell (y in [0.940 .. 1.355])
    static constexpr int kU = 40;
    static constexpr int kV = 18;
    const float y_lo = 0.935f, y_hi = 1.355f;
    std::vector<Vec3> P(static_cast<std::size_t>((kU + 1) * (kV + 1)));
    std::vector<Vec3> N(P.size());
    auto at = [](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
    };
    for (int iv = 0; iv <= kV; ++iv) {
        const float vt = static_cast<float>(iv) / static_cast<float>(kV);
        const float y = lerp_f(y_lo, y_hi, vt);
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        // Slightly relaxed boxy-cute hoodie ease around waist/ribs
        const float hoodie_ease = 0.011f + 0.008f * (1.0f - bunny_sdf::smoothstep_f(0.15f, 0.70f, vt));
        for (int iu = 0; iu <= kU; ++iu) {
            const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kU));
            const float r_body = sample_torso_r(th, y, gp);
            const float r_chest = (vt > 0.65f) ? sample_torso_r(th, 1.21f, gp) : r_body;
            const float r = std::fmax(r_body, r_chest * 0.88f) + hoodie_ease;
            P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
        }
    }
    for (int iv = 0; iv <= kV; ++iv) {
        for (int iu = 0; iu <= kU; ++iu) {
            const int ium = (iu + kU - 1) % kU, iup = (iu + 1) % kU;
            const int ivm = std::max(0, iv - 1), ivp = std::min(kV, iv + 1);
            const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
            const Vec3 dv = normalize_safe(P[at(iu, ivp)] - P[at(iu, ivm)], {0.0f, 1.0f, 0.0f});
            N[at(iu, iv)] = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
        }
    }
    for (int iv = 0; iv < kV; ++iv) {
        const bool is_rib_hem = (iv == 0 || iv == 1);
        const Vec4 col = is_rib_hem ? kCharcoalHi : kCharcoal;
        for (int iu = 0; iu < kU; ++iu) {
            const uint32_t b = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({P[at(iu, iv)],         N[at(iu, iv)],         col, {kChSatin, 0.25f}});
            m.vertices.push_back({P[at(iu + 1, iv)],     N[at(iu + 1, iv)],     col, {kChSatin, 0.25f}});
            m.vertices.push_back({P[at(iu + 1, iv + 1)], N[at(iu + 1, iv + 1)], col, {kChSatin, 0.25f}});
            m.vertices.push_back({P[at(iu, iv + 1)],     N[at(iu, iv + 1)],     col, {kChSatin, 0.25f}});
            m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
            m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
        }
    }
    // Cozy hoodie collar cowl draped behind neck/shoulders
    {
        std::vector<Vec3> cowl;
        for (int i = 0; i <= 28; ++i) {
            const float th = -kPi + kTwoPi * (static_cast<float>(i) / 28.0f);
            const float y = lerp_f(1.345f, 1.375f, 0.5f - 0.5f * std::cos(th));
            cowl.push_back(sample_torso_pt(th, y, 0.022f, gp));
        }
        append_tube(m, cowl, std::vector<float>(cowl.size(), 0.020f), 8, kCharcoal, kCharcoalHi, {kChSatin, 0.26f}, false, false);
    }

    // 1b. Pleated Dark Mini-Skirt (`skirt_length`, 64 x 12 deep crisp knife pleats!)
    {
        const float slen = clamp_val(cp.skirt_length, 0.16f, 0.55f);
        static constexpr int kSU = 64;
        static constexpr int kSV = 12;
        const float y_top = 0.960f;
        std::vector<Vec3> SP(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
        std::vector<Vec3> SN(SP.size());
        auto sat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kSU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kSV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kSV);
            const float y = std::fmax(0.18f, y_top - slen * vd);
            const float sx = bunny_sdf::spine_x_for(y, gp);
            const float sz = bunny_sdf::spine_z_for(y, gp);
            for (int iu = 0; iu <= kSU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kSU);
                const float th = -kPi + kTwoPi * u;
                const float r_top = sample_torso_r(th, y_top, gp) + 0.015f;
                const float flare = 0.115f * std::pow(vd, 1.15f) * (slen / 0.29f);
                const float pleat = 0.014f * std::sin(u * kTwoPi * 16.0f) * (0.35f + 0.65f * vd);
                const float r = std::fmax(r_top + flare + pleat, sample_torso_r(th, y, gp) + 0.016f);
                SP[sat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
            }
        }
        for (int iv = 0; iv <= kSV; ++iv) {
            for (int iu = 0; iu <= kSU; ++iu) {
                const int ium = (iu + kSU - 1) % kSU, iup = (iu + 1) % kSU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kSV, iv + 1);
                const Vec3 du = normalize_safe(SP[sat(iup, iv)] - SP[sat(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(SP[sat(iu, ivm)] - SP[sat(iu, ivp)], {0.0f, 1.0f, 0.0f});
                SN[sat(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            }
        }
        for (int iv = 0; iv < kSV; ++iv) {
            const bool stripe_hem = (iv == kSV - 2);
            const Vec4 sc = stripe_hem ? kSkirtPlaid : kSkirtDark;
            for (int iu = 0; iu < kSU; ++iu) {
                const uint32_t b = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({SP[sat(iu, iv + 1)],     SN[sat(iu, iv + 1)],     sc, {kChSatin, 0.35f}});
                m.vertices.push_back({SP[sat(iu + 1, iv + 1)], SN[sat(iu + 1, iv + 1)], sc, {kChSatin, 0.35f}});
                m.vertices.push_back({SP[sat(iu + 1, iv)],     SN[sat(iu + 1, iv)],     sc, {kChSatin, 0.35f}});
                m.vertices.push_back({SP[sat(iu, iv)],         SN[sat(iu, iv)],         sc, {kChSatin, 0.35f}});
                m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
                m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
            }
        }
    }

    // 1c. Dark 24H Convenience-Store Apron (layered cleanly outside hoodie & skirt!)
    {
        static constexpr int kAU = 16;
        static constexpr int kAV = 14;
        const float y_a_top = 1.275f;
        const float y_a_bot = std::fmax(0.68f, 0.960f - clamp_val(cp.skirt_length, 0.16f, 0.55f) * 0.78f);
        std::vector<Vec3> AP(static_cast<std::size_t>((kAU + 1) * (kAV + 1)));
        auto aat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kAU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kAV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kAV); // 0=top bib, 1=bottom hem
            const float y = lerp_f(y_a_top, y_a_bot, vt);
            const float sx = bunny_sdf::spine_x_for(y, gp);
            const float sz = bunny_sdf::spine_z_for(y, gp);
            // Narrower bib on chest, widening cleanly at waist into front convenience apron!
            const float half_th = lerp_f(0.56f, 1.05f, bunny_sdf::smoothstep_f(0.35f, 0.62f, vt));
            const float apron_off = lerp_f(0.024f, 0.056f, bunny_sdf::smoothstep_f(0.52f, 1.0f, vt));
            for (int iu = 0; iu <= kAU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kAU);
                const float th = lerp_f(-half_th, half_th, u);
                const float r = std::fmax(sample_torso_r(th, y, gp), sample_torso_r(th, 1.20f, gp) * 0.92f) + apron_off;
                AP[aat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
            }
        }
        for (int iv = 0; iv < kAV; ++iv) {
            const bool mint_stripe = (iv == 1 || iv == kAV - 1);
            const Vec4 ac = mint_stripe ? kApronStripe : kApronDark;
            for (int iu = 0; iu < kAU; ++iu) {
                append_quad_2sided(m, AP[aat(iu, iv)], AP[aat(iu + 1, iv)],
                                   AP[aat(iu + 1, iv + 1)], AP[aat(iu, iv + 1)], ac, {kChSatin, 0.42f});
            }
        }
        // Apron waist tie wrapping cleanly around back + neon 24H name badge on chest!
        std::vector<Vec3> tie_pts;
        for (int i = 0; i <= 28; ++i) {
            const float th = -kPi + kTwoPi * (static_cast<float>(i) / 28.0f);
            tie_pts.push_back(sample_torso_pt(th, 0.975f, 0.026f, gp));
        }
        append_tube(m, tie_pts, std::vector<float>(tie_pts.size(), 0.006f), 6, kApronDark, kApronDark, {kChSatin, 0.40f}, false, false);
        const Vec3 badge_p = sample_torso_pt(0.28f, 1.225f, 0.032f, gp);
        const std::size_t sb = m.vertices.size();
        m.add_box(badge_p, {0.038f, 0.020f, 0.005f}, kNeonMint);
        m.add_box(badge_p + Vec3{0.0f, 0.0f, 0.003f}, {0.028f, 0.008f, 0.003f}, kNeonPink);
        bunny_sdf::tag_accessory_range(m, sb, 0.85f);
    }

    // 1d. Floating Ring of Metallic Soda-Can Pull-Tabs Choker Necklace (`pulltab_necklace_scale`)!
    const float pt_s = clamp_val(cp.pulltab_necklace_scale, 0.0f, 1.80f);
    if (pt_s > 0.04f) {
        const float y_nk = 1.388f;
        const float sx = bunny_sdf::spine_x_for(y_nk, gp);
        const float sz = bunny_sdf::spine_z_for(y_nk, gp);
        const float r_orbit = 0.088f + 0.024f * pt_s;
        static constexpr int kTabs = 12;
        for (int ti = 0; ti < kTabs; ++ti) {
            const float ang = kTwoPi * (static_cast<float>(ti) / static_cast<float>(kTabs));
            const float y_bob = y_nk + 0.008f * std::sin(ang * 3.0f) - 0.012f * std::cos(ang);
            const Vec3 pos{sx + std::sin(ang) * r_orbit, y_bob, sz + std::cos(ang) * r_orbit};
            const Vec3 out_n = normalize_safe({std::sin(ang), 0.15f, std::cos(ang)}, {0.0f, 0.0f, 1.0f});
            const float tr = 0.0095f * pt_s;
            // Iconic figure-8 metallic soda-can pull-tab (two joined shiny aluminum rings!)
            append_ring(m, pos + Vec3{0.0f,  tr * 0.72f, 0.0f}, out_n, tr, tr * 0.28f, 12, 5, kSilverTab, {kChMetal, 0.94f});
            append_ring(m, pos + Vec3{0.0f, -tr * 0.62f, 0.0f}, out_n, tr * 0.78f, tr * 0.26f, 12, 5, kSilverTab, {kChMetal, 0.94f});
        }
    }
}

// 2. Mismatched Knee-High Socks & Chunky Streetwear Sneakers (Neon-Pink Left & Mint-Green Right Laces!)
inline void append_socks_and_sneakers(MeshData& m, const bunny_sdf::CharacterGeomParams& gp) {
    // Asymmetric mismatched dark distressed knee-high socks
    append_sculpted_stockings(
        m, gp, 0.44f, 0.56f, 0.95f,
        {0.095f, 0.092f, 0.128f, 1.0f}, 0.94f,
        {0.92f, 0.93f, 0.96f, 1.0f}, kNeonPink, true);

    // Chunky streetwear sneakers grounded cleanly at y = 0.0 m
    const std::size_t s0 = m.vertices.size();
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.028f, arz = 0.028f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const float yaw = is_right ? 0.12f : -0.10f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {ac.x + l.x * cy + l.z * sy, l.y, ac.z - l.x * sy + l.z * cy};
        };
        const Vec4 lace_col = is_right ? kNeonMint : kNeonPink;
        // Chunky sculpted white platform midsole (y = 0.00..0.036)
        m.add_box(tf({0.0f, 0.018f, 0.038f}), {0.074f, 0.036f, 0.195f}, kSneakerWhite);
        m.add_box(tf({0.0f, 0.005f, 0.038f}), {0.078f, 0.010f, 0.200f}, kCharcoal);
        // Dark sneaker upper + padded ankle collar + toe cap
        m.add_tapered_limb(tf({0.0f, 0.034f, -0.006f}), tf({0.0f, 0.108f, -0.006f}),
                           arx + 0.012f, arx + 0.015f, 14, kCharcoal, true);
        m.add_tapered_limb(tf({0.0f, 0.052f, 0.010f}), tf({0.0f, 0.036f, 0.108f}),
                           0.038f, 0.030f, 12, kCharcoalHi, true);
        m.add_ellipsoid(tf({0.0f, 0.036f, 0.116f}), {0.033f, 0.022f, 0.030f}, 6, 10, kSneakerWhite, 0.0f, yaw, 0.0f);
        // Vivid mismatched criss-cross neon laces + bow loop on tongue!
        for (int li = 0; li < 4; ++li) {
            const float lt = static_cast<float>(li) / 3.0f;
            const float ly = lerp_f(0.088f, 0.056f, lt);
            const float lz = lerp_f(0.022f, 0.082f, lt);
            append_tube(m, {tf({-0.022f, ly, lz}), tf({0.022f, ly - 0.004f, lz + 0.006f})},
                        {0.0032f, 0.0032f}, 5, lace_col, lace_col, {0.0f, 0.85f});
            append_tube(m, {tf({ 0.022f, ly, lz}), tf({-0.022f, ly - 0.004f, lz + 0.006f})},
                        {0.0032f, 0.0032f}, 5, lace_col, lace_col, {0.0f, 0.85f});
        }
    }
    bunny_sdf::tag_accessory_range(m, s0, 0.55f);
}

// 3. Signature Props: Steaming Glowing Neon Ramen Bowl + Oversized Fizzy Amber Iced-Soda Cup!
inline void append_ramen_and_soda_props(
    MeshData& m, MeshData& sheer, const std::array<ArmChain, 2>& arms, const GluttonyCustomParams& cp)
{
    const float ps = clamp_val(cp.prop_scale, 0.0f, 1.80f);
    if (ps < 0.04f) return;

    // 3a. Steaming Glowing Neon Ramen Bowl cradled beside Left Forearm/Hand
    {
        const Vec3 bc = arms[0].centers[ArmChain::kRings] + Vec3{-0.042f, 0.032f, 0.085f};
        const float br = 0.092f * ps;
        const float bh = 0.072f * ps;
        const std::size_t sb0 = m.vertices.size();
        // Lacquered black-and-red conical ramen bowl
        m.add_tapered_limb(bc + Vec3{0.0f, -bh * 0.55f, 0.0f}, bc + Vec3{0.0f, bh * 0.45f, 0.0f},
                           br * 0.55f, br, 20, {0.08f, 0.06f, 0.09f, 1.0f}, true);
        append_ring(m, bc + Vec3{0.0f, bh * 0.44f, 0.0f}, {0.0f, 1.0f, 0.0f}, br * 0.99f, 0.0055f * ps,
                    22, 6, {0.88f, 0.14f, 0.22f, 1.0f}, {0.0f, 0.88f});
        // Glowing golden ramen broth surface
        m.add_tapered_limb(bc + Vec3{0.0f, bh * 0.30f, 0.0f}, bc + Vec3{0.0f, bh * 0.36f, 0.0f},
                           br * 0.90f, br * 0.92f, 18, {1.00f, 0.78f, 0.20f, 1.0f}, true);
        // Wavy glowing noodle loops + twin narutomaki fish-cake swirls + chopsticks!
        for (int ni = 0; ni < 5; ++ni) {
            std::vector<Vec3> npts;
            const float ang0 = static_cast<float>(ni) * 1.15f;
            for (int k = 0; k <= 8; ++k) {
                const float t = static_cast<float>(k) / 8.0f;
                const float r = br * (0.20f + 0.52f * t);
                const float a = ang0 + t * 2.2f;
                npts.push_back(bc + Vec3{std::cos(a) * r, bh * 0.38f + 0.008f * ps * std::sin(t * kTwoPi), std::sin(a) * r});
            }
            append_tube(m, npts, std::vector<float>(npts.size(), 0.0042f * ps), 5,
                        {1.00f, 0.92f, 0.48f, 1.0f}, {1.00f, 0.84f, 0.32f, 1.0f}, {0.0f, 0.72f});
        }
        // Narutomaki white disc with neon-pink spiral center
        for (int sgn : {-1, 1}) {
            const Vec3 np = bc + Vec3{static_cast<float>(sgn) * br * 0.38f, bh * 0.42f, br * 0.16f};
            m.add_ellipsoid(np, {0.022f * ps, 0.006f * ps, 0.022f * ps}, 5, 10, {0.99f, 0.98f, 0.96f, 1.0f});
            m.add_ellipsoid(np + Vec3{0.0f, 0.004f * ps, 0.0f}, {0.011f * ps, 0.004f * ps, 0.011f * ps}, 4, 8, kNeonPink);
        }
        // Twin chopsticks resting across bowl rim
        append_tube(m, {bc + Vec3{-br * 1.15f, bh * 0.48f, -0.012f * ps}, bc + Vec3{br * 1.25f, bh * 0.52f, 0.010f * ps}},
                    {0.0038f * ps, 0.0020f * ps}, 5, {0.86f, 0.18f, 0.24f, 1.0f}, {0.92f, 0.78f, 0.48f, 1.0f}, {0.0f, 0.70f});
        append_tube(m, {bc + Vec3{-br * 1.15f, bh * 0.48f,  0.014f * ps}, bc + Vec3{br * 1.25f, bh * 0.52f, 0.024f * ps}},
                    {0.0038f * ps, 0.0020f * ps}, 5, {0.86f, 0.18f, 0.24f, 1.0f}, {0.92f, 0.78f, 0.48f, 1.0f}, {0.0f, 0.70f});
        bunny_sdf::tag_accessory_range(m, sb0, 0.78f);

        // Rising glowing neon ramen steam wisps (`CHANNEL F2`)
        for (int wi = 0; wi < 3; ++wi) {
            const float ox = (static_cast<float>(wi) - 1.0f) * 0.036f * ps;
            const float oz = (wi == 1 ? 0.020f : -0.014f) * ps;
            static constexpr int kSS = 10;
            const uint32_t sb = static_cast<uint32_t>(sheer.vertices.size());
            for (int i = 0; i <= kSS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kSS);
                const float env = std::fmax(0.0f, std::sin(t * kPi));
                const Vec3 sp = bc + Vec3{ox + 0.018f * ps * std::sin(t * kTwoPi + wi),
                                          bh * 0.46f + t * 0.22f * ps,
                                          oz + 0.012f * ps * std::cos(t * kTwoPi)};
                const float hw = 0.016f * ps * env;
                const Vec4 sc{1.00f, 0.92f, 0.72f, 0.52f * env};
                sheer.vertices.push_back({sp - Vec3{hw, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, sc, {kChTulle, 0.65f}});
                sheer.vertices.push_back({sp + Vec3{hw, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, sc, {kChTulle, 0.65f}});
            }
            for (int i = 0; i < kSS; ++i) {
                const uint32_t a = sb + static_cast<uint32_t>(i * 2);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
            }
        }
    }

    // 3b. Oversized Fizzy Amber Iced-Soda Cup w/ Striped Straw floating beside Right Forearm!
    {
        const Vec3 sc = arms[1].centers[ArmChain::kRings] + Vec3{0.075f, 0.075f, 0.068f};
        const float cr = 0.056f * ps;
        const float ch = 0.148f * ps;
        // Glowing amber soda core inside cup (opaque/semi-emissive)
        const std::size_t si0 = m.vertices.size();
        m.add_tapered_limb(sc + Vec3{0.0f, -ch * 0.45f, 0.0f}, sc + Vec3{0.0f, ch * 0.36f, 0.0f},
                           cr * 0.66f, cr * 0.90f, 16, {0.98f, 0.64f, 0.10f, 1.0f}, true);
        // Ice cubes peeking at top of soda
        m.add_box(sc + Vec3{-0.015f * ps, ch * 0.36f,  0.010f * ps}, {0.024f * ps, 0.022f * ps, 0.024f * ps}, {0.88f, 0.96f, 1.00f, 1.0f});
        m.add_box(sc + Vec3{ 0.016f * ps, ch * 0.38f, -0.010f * ps}, {0.022f * ps, 0.022f * ps, 0.022f * ps}, {0.92f, 0.98f, 1.00f, 1.0f});
        // Red-and-white striped bent straw
        const Vec3 st0 = sc + Vec3{0.0f, ch * 0.32f, 0.0f};
        const Vec3 st1 = sc + Vec3{0.012f * ps, ch * 0.72f, 0.008f * ps};
        const Vec3 st2 = sc + Vec3{0.048f * ps, ch * 0.86f, 0.022f * ps};
        append_tube(m, {st0, lerp_v3(st0, st1, 0.5f), st1, st2},
                    {0.0052f * ps, 0.0052f * ps, 0.0052f * ps, 0.0052f * ps}, 6,
                    kNeonPink, {0.99f, 0.98f, 0.98f, 1.0f}, {0.0f, 0.85f});
        bunny_sdf::tag_accessory_range(m, si0, 0.88f);

        // Translucent plastic cup shell & dome lid (`CHANNEL F2`) + drifting amber sparkle bubbles!
        const std::size_t sf0 = sheer.vertices.size();
        sheer.add_tapered_limb(sc + Vec3{0.0f, -ch * 0.50f, 0.0f}, sc + Vec3{0.0f, ch * 0.44f, 0.0f},
                               cr * 0.74f, cr * 1.02f, 16, {0.88f, 0.96f, 1.00f, 0.36f}, true);
        sheer.add_ellipsoid(sc + Vec3{0.0f, ch * 0.46f, 0.0f}, {cr * 1.02f, cr * 0.65f, cr * 1.02f},
                            6, 12, {0.92f, 0.98f, 1.00f, 0.34f});
        for (int bi = 0; bi < 8; ++bi) {
            const float a = static_cast<float>(bi) * 0.82f;
            const float br_b = (0.04f + 0.05f * static_cast<float>(bi % 3)) * ps;
            const Vec3 bp = sc + Vec3{std::cos(a) * br_b, ch * 0.52f + static_cast<float>(bi) * 0.032f * ps, std::sin(a) * br_b};
            const float rad = (0.007f + 0.004f * static_cast<float>(bi % 2)) * ps;
            sheer.add_ellipsoid(bp, {rad, rad, rad}, 5, 8, (bi % 2 == 0) ? kSyrupGlow : Vec4{0.35f, 0.98f, 0.86f, 0.80f});
        }
        for (std::size_t i = sf0; i < sheer.vertices.size(); ++i) sheer.vertices[i].uv = {kChTulle, 0.92f};
    }
}

// 4. Head + Pale Silver-Blue Twin-Tails w/ Soda-Tab Cuffs & Melting Glowing Amber Syrup Tips!
inline void append_head_and_syrup_twintails(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const GluttonyCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairMid, 0.114f, 0.114f, 0.118f);

    // Wispy playful silver-blue bangs + cheek locks
    struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
    const Bang bangs[9] = {
        {{ 0.000f, 1.662f, 0.036f}, { 0.004f, 1.645f, 0.100f}, { 0.002f, 1.594f, 0.116f}, {-0.004f, 1.544f, 0.113f}, 0.014f, 0.012f, 0.0018f, 0.0048f},
        {{-0.022f, 1.660f, 0.034f}, {-0.028f, 1.640f, 0.097f}, {-0.026f, 1.594f, 0.114f}, {-0.018f, 1.548f, 0.111f}, 0.015f, 0.013f, 0.0020f, 0.0048f},
        {{ 0.022f, 1.660f, 0.034f}, { 0.028f, 1.640f, 0.097f}, { 0.026f, 1.594f, 0.114f}, { 0.018f, 1.548f, 0.111f}, 0.015f, 0.013f, 0.0020f, 0.0048f},
        {{-0.044f, 1.654f, 0.028f}, {-0.058f, 1.630f, 0.088f}, {-0.058f, 1.586f, 0.107f}, {-0.048f, 1.542f, 0.105f}, 0.018f, 0.016f, 0.0024f, 0.0052f},
        {{ 0.044f, 1.654f, 0.028f}, { 0.058f, 1.630f, 0.088f}, { 0.058f, 1.586f, 0.107f}, { 0.048f, 1.542f, 0.105f}, 0.018f, 0.016f, 0.0024f, 0.0052f},
        {{-0.072f, 1.642f, 0.018f}, {-0.096f, 1.602f, 0.068f}, {-0.102f, 1.525f, 0.082f}, {-0.088f, 1.448f, 0.076f}, 0.022f, 0.020f, 0.0028f, 0.0058f},
        {{ 0.072f, 1.642f, 0.018f}, { 0.096f, 1.602f, 0.068f}, { 0.102f, 1.525f, 0.082f}, { 0.088f, 1.448f, 0.076f}, 0.022f, 0.020f, 0.0028f, 0.0058f},
        {{-0.088f, 1.622f, 0.006f}, {-0.114f, 1.565f, 0.045f}, {-0.116f, 1.475f, 0.058f}, {-0.096f, 1.395f, 0.054f}, 0.020f, 0.018f, 0.0026f, 0.0055f},
        {{ 0.088f, 1.622f, 0.006f}, { 0.114f, 1.565f, 0.045f}, { 0.116f, 1.475f, 0.058f}, { 0.096f, 1.395f, 0.054f}, 0.020f, 0.018f, 0.0026f, 0.0055f}
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
        bunny_head::add_hair_ribbon(m,
            {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
            {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
            out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairMid, bt);
    }

    // Long Pale Silver-Blue Twin-Tails w/ Metallic Soda-Tab Cuffs + Melting Amber Syrup Tips (`syrup_hair_glow`)!
    const float sg = clamp_val(cp.syrup_hair_glow, 0.0f, 2.00f);
    for (float sgn : {-1.0f, 1.0f}) {
        const Vec3 tie_p{hx + sgn * 0.104f, 1.608f, hz - 0.036f};
        // Soda-tab cuff tying twin-tail root
        append_ring(m, tie_p, {sgn * 0.8f, 0.4f, -0.3f}, 0.026f, 0.0065f, 14, 6, kSilverTab, {kChMetal, 0.94f});
        append_ring(m, tie_p + Vec3{sgn * 0.014f, 0.012f, 0.004f}, {0.0f, 0.0f, 1.0f}, 0.014f, 0.0038f, 12, 5, kNeonMint, {kChMetal, 0.90f});

        // 4 volumetric sculpted silver-blue hair clumps per twin-tail sweeping gracefully down to waist/hip
        for (int ci = 0; ci < 4; ++ci) {
            const float ang = static_cast<float>(ci) * 1.57f;
            const float ox = std::cos(ang) * 0.018f;
            const float oz = std::sin(ang) * 0.020f;
            const Vec3 p0 = tie_p;
            const Vec3 p1 = tie_p + Vec3{sgn * (0.095f + 0.020f * ci),  0.035f, -0.055f + oz};
            const Vec3 p2 = tie_p + Vec3{sgn * (0.165f + 0.024f * ci), -0.320f, -0.095f + oz * 1.4f};
            const Vec3 p3 = tie_p + Vec3{sgn * (0.145f + ox * 1.8f),   -0.760f - 0.04f * ci, -0.075f + oz};
            const Vec4 tip_c = (sg > 0.1f) ? mix_v4(kHairMid, {1.00f, 0.72f, 0.18f, 1.0f}, clamp_val(sg * 0.65f, 0.0f, 1.0f)) : kHairMid;
            bunny_head::add_hair_ribbon(m, p0, p1, p2, p3,
                normalize_safe({sgn * 0.75f, 0.1f, -0.65f}, {sgn, 0.0f, 0.0f}),
                0.026f, 0.034f, 0.007f, 0.010f, 16, kHairRoot, tip_c);

            // Translucent glowing melting amber syrup drips & rising fizzy bubbles (`CHANNEL F2`)!
            if (sg > 0.05f) {
                const Vec3 drip_end = p3 + Vec3{sgn * 0.012f * (ci - 1.5f), -0.16f * sg, 0.008f};
                const Vec3 drip_mid = lerp_v3(p3, drip_end, 0.55f) + Vec3{sgn * 0.015f, 0.0f, -0.01f};
                append_tube(sheer, {p3 + Vec3{0.0f, 0.04f, 0.0f}, drip_mid, drip_end},
                            {0.012f * std::sqrt(sg), 0.0085f * std::sqrt(sg), 0.0028f}, 7,
                            kSyrupAmber, kSyrupGlow, {kChTulle, 0.94f});
                const std::size_t sb0 = sheer.vertices.size();
                const float dr = 0.0105f * std::sqrt(sg);
                sheer.add_ellipsoid(drip_end + Vec3{0.0f, -0.015f * sg, 0.0f}, {dr * 0.85f, dr * 1.45f, dr * 0.85f}, 5, 8, kSyrupGlow);
                // Fizzy neon bubbles rising around melting hair tips
                const Vec3 bub_p = p3 + Vec3{sgn * 0.035f * (ci - 1.2f), 0.05f * ci, 0.025f * std::sin(ang)};
                sheer.add_ellipsoid(bub_p, {0.008f * sg, 0.008f * sg, 0.008f * sg}, 4, 6,
                                    (ci % 2 == 0) ? Vec4{1.0f, 0.86f, 0.28f, 0.84f} : Vec4{0.28f, 0.96f, 0.84f, 0.82f});
                for (std::size_t i = sb0; i < sheer.vertices.size(); ++i) sheer.vertices[i].uv = {kChTulle, 0.92f};
            }
        }
    }
}

// 5. Oversized Translucent Clear-Vinyl Raincoat (`CHANNEL F2`) w/ Neon Soda/Syrup Splatter Decals!
inline void append_clear_vinyl_raincoat(
    MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const GluttonyCustomParams& cp)
{
    const float alpha = clamp_val(cp.raincoat_alpha, 0.0f, 1.0f);
    if (alpha < 0.02f) return;

    const Vec4 vinyl_col{0.84f, 0.94f, 1.00f, clamp_val(alpha * 0.52f, 0.04f, 0.62f)};
    const Vec4 vinyl_rim{0.94f, 0.98f, 1.00f, clamp_val(alpha * 0.78f, 0.08f, 0.86f)};

    // 5a. Oversized open-front clear-vinyl raincoat body draping loosely over hoodie, apron & skirt!
    static constexpr int kRU = 34;
    static constexpr int kRV = 16;
    const float y_top = 1.365f;
    const float y_bot = 0.540f;
    std::vector<Vec3> RP(static_cast<std::size_t>((kRU + 1) * (kRV + 1)));
    std::vector<Vec3> RN(RP.size());
    auto rat = [](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kRU + 1) + static_cast<std::size_t>(iu);
    };
    for (int iv = 0; iv <= kRV; ++iv) {
        const float vd = static_cast<float>(iv) / static_cast<float>(kRV); // 0=shoulder, 1=lower coat hem
        const float y = lerp_f(y_top, y_bot, vd);
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        // Open front gap so apron & hoodie remain readable through the clear open lapels!
        const float open_front = lerp_f(0.32f, 0.62f, vd);
        for (int iu = 0; iu <= kRU; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(kRU);
            const float th = lerp_f(open_front, kTwoPi - open_front, u);
            const float r_ref = (y > 0.94f) ? sample_torso_r(th, y, gp) : sample_torso_r(th, 0.94f, gp);
            const float coat_flare = 0.048f + 0.148f * std::pow(vd, 1.15f);
            const float wave = 0.012f * std::sin(u * kPi * 6.0f) * vd;
            const float r = std::fmax(r_ref + coat_flare + wave, sample_torso_r(th, y, gp) + 0.042f);
            RP[rat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
        }
    }
    for (int iv = 0; iv <= kRV; ++iv) {
        for (int iu = 0; iu <= kRU; ++iu) {
            const int ium = std::max(0, iu - 1), iup = std::min(kRU, iu + 1);
            const int ivm = std::max(0, iv - 1), ivp = std::min(kRV, iv + 1);
            const Vec3 du = normalize_safe(RP[rat(iup, iv)] - RP[rat(ium, iv)], {1.0f, 0.0f, 0.0f});
            const Vec3 dv = normalize_safe(RP[rat(iu, ivm)] - RP[rat(iu, ivp)], {0.0f, 1.0f, 0.0f});
            RN[rat(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, -1.0f});
        }
    }
    for (int iv = 0; iv < kRV; ++iv) {
        for (int iu = 0; iu < kRU; ++iu) {
            const bool is_edge = (iu == 0 || iu == kRU - 1 || iv == kRV - 1);
            const Vec4 cc = is_edge ? vinyl_rim : vinyl_col;
            const uint32_t b = static_cast<uint32_t>(sheer.vertices.size());
            sheer.vertices.push_back({RP[rat(iu, iv + 1)],     RN[rat(iu, iv + 1)],     cc, {kChTulle, 0.92f}});
            sheer.vertices.push_back({RP[rat(iu + 1, iv + 1)], RN[rat(iu + 1, iv + 1)], cc, {kChTulle, 0.92f}});
            sheer.vertices.push_back({RP[rat(iu + 1, iv)],     RN[rat(iu + 1, iv)],     cc, {kChTulle, 0.92f}});
            sheer.vertices.push_back({RP[rat(iu, iv)],         RN[rat(iu, iv)],         cc, {kChTulle, 0.92f}});
            sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 1u); sheer.indices.push_back(b + 2u);
            sheer.indices.push_back(b + 0u); sheer.indices.push_back(b + 2u); sheer.indices.push_back(b + 3u);
        }
    }

    // 5b. Oversized Clear-Vinyl Raincoat Sleeves enveloping both arms
    for (int side = 0; side < 2; ++side) {
        const auto& ch = arms[side];
        static constexpr int kSS = 14;
        const uint32_t b0 = static_cast<uint32_t>(sheer.vertices.size());
        for (int r = 1; r <= ArmChain::kRings - 2; ++r) {
            const float vt = static_cast<float>(r - 1) / static_cast<float>(ArmChain::kRings - 3);
            const float sr = ch.rads[r] + lerp_f(0.024f, 0.036f, vt);
            for (int s = 0; s <= kSS; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSS));
                const Vec3 nrm = normalize_safe(ch.fu[r] * std::cos(ang) + ch.fv[r] * std::sin(ang), ch.fu[r]);
                sheer.vertices.push_back({ch.centers[r] + nrm * sr, nrm, vinyl_col, {kChTulle, 0.90f}});
            }
        }
        const uint32_t st = static_cast<uint32_t>(kSS + 1);
        const int nr = ArmChain::kRings - 3;
        for (int r = 0; r < nr; ++r) {
            for (int s = 0; s < kSS; ++s) {
                const uint32_t a = b0 + static_cast<uint32_t>(r) * st + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + st, d = c + 1u;
                sheer.indices.push_back(a); sheer.indices.push_back(c); sheer.indices.push_back(d);
                sheer.indices.push_back(a); sheer.indices.push_back(d); sheer.indices.push_back(b);
            }
        }
    }

    // 5c. Colorful Glowing Neon Soda/Syrup Paint-Splatter Decals on Clear-Vinyl Raincoat!
    struct Splat { int iu, iv; float r; Vec4 col; };
    const Splat splats[12] = {
        { 4, 12, 0.026f, {1.00f, 0.24f, 0.66f, 0.88f}},
        { 8,  9, 0.022f, {1.00f, 0.72f, 0.14f, 0.88f}},
        {12, 13, 0.030f, {0.22f, 0.96f, 0.74f, 0.86f}},
        {16,  7, 0.024f, {0.22f, 0.88f, 1.00f, 0.86f}},
        {19, 14, 0.028f, {1.00f, 0.26f, 0.68f, 0.88f}},
        {24, 10, 0.024f, {1.00f, 0.74f, 0.16f, 0.88f}},
        {28, 13, 0.026f, {0.26f, 0.96f, 0.76f, 0.86f}},
        {31,  8, 0.020f, {1.00f, 0.30f, 0.70f, 0.86f}},
        { 6, 14, 0.018f, {0.24f, 0.90f, 1.00f, 0.84f}},
        {15, 11, 0.019f, {1.00f, 0.78f, 0.18f, 0.86f}},
        {22,  6, 0.020f, {0.22f, 0.96f, 0.74f, 0.84f}},
        {29, 11, 0.018f, {1.00f, 0.24f, 0.66f, 0.86f}}
    };
    const std::size_t sp0 = sheer.vertices.size();
    for (const auto& sp : splats) {
        const Vec3 p = RP[rat(sp.iu, sp.iv)];
        const Vec3 n = RN[rat(sp.iu, sp.iv)];
        sheer.add_ellipsoid(p + n * 0.004f, {sp.r, sp.r * 1.25f, sp.r * 0.45f}, 4, 7, sp.col);
    }
    for (std::size_t i = sp0; i < sheer.vertices.size(); ++i) sheer.vertices[i].uv = {kChTulle, 0.96f};
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_gluttony_guru(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    GluttonyCustomParams cp{};
    cp.raincoat_alpha         = ctx.custom_param("raincoat_alpha",         0.48f);
    cp.syrup_hair_glow        = ctx.custom_param("syrup_hair_glow",        1.00f);
    cp.prop_scale             = ctx.custom_param("prop_scale",             1.00f);
    cp.pulltab_necklace_scale = ctx.custom_param("pulltab_necklace_scale", 1.00f);
    cp.skirt_length           = ctx.custom_param("skirt_length",           0.290f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    const std::size_t skin_end = prepare_ghost_base_body(m, kSkin, true);

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders col{};
        col.set_band_clearance("sock_cuffs", 0.0020f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
    }

    append_hoodie_apron_and_skirt(m, gp, cp);
    append_socks_and_sneakers(m, gp);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
    }

    // Playful cradling arm pose (left arm slightly lifted for ramen bowl, right relaxed near soda cup)
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.215f, 1.115f,  0.025f};
    aspec.k_l[4] = {-0.205f, 1.055f,  0.088f};
    aspec.k_l[5] = {-0.172f, 1.028f,  0.148f};
    aspec.k_r[3] = { 0.215f, 1.105f,  0.012f};
    aspec.k_r[4] = { 0.222f, 1.032f,  0.052f};
    aspec.k_r[5] = { 0.210f, 0.968f,  0.088f};
    aspec.nail_color = kNeonPink;
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    MeshData sheer{};
    append_ramen_and_soda_props(m, sheer, arms, cp);
    append_clear_vinyl_raincoat(sheer, gp, arms, cp);

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_and_syrup_twintails(m, sheer, gp, cp, fv);
    if (!gp.body.is_default()) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), hc, rig);
        bunny_sdf::apply_head_rig_to_range(sheer, sheer_head_start, sheer.vertices.size(), hc, rig);
    }

    append_mesh_last(m, sheer);
    if (!gp.body.is_default()) bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::sin_gluttony
