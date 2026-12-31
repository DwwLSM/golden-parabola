#pragma once
// =============================================================================
// src/app/characters/sin_pride_narcissa.hpp — "Narcissa (Mirror Maiden)" — Pride
//   Cafe Shattered-Mirror Noblewoman Ghost: Hovering White Floor-Length Gown,
//   High Peacock-Blue Collar & Wing-Cloak, Cyan Porcelain Cracks & Baroque Mirror
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_pride {

struct PrideCustomParams {
    float mirror_scale{1.00f}; // Shattered baroque gold-framed mirror behind shoulders [0.00 .. 2.00]
    float crack_glow{1.00f};   // Glowing cyan porcelain-fracture veining [0.00 .. 2.00]
    float cloak_flare{1.00f};  // Peacock-blue outer cloak-sleeves & overskirt flare [0.50 .. 1.80]
    float collar_scale{1.00f}; // High upturned peacock-blue architectural collar [0.00 .. 1.60]
    float hover_height{0.045f};// Hover elevation above icy-cyan ripple pool (m) [0.00 .. 0.12]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.porcelain_cracks = true;
    r.skin_color  = {0.968f, 0.935f, 0.955f, 1.0f}; // Cool aristocratic porcelain
    r.hair_root   = {0.910f, 0.940f, 0.985f, 1.0f}; // Silky silver-white straight hair
    r.hair_tip    = {0.760f, 0.855f, 0.955f, 1.0f};
    r.iris_top    = {0.095f, 0.340f, 0.680f};       // Deep royal ice-blue
    r.iris_mid    = {0.320f, 0.780f, 0.980f};       // Luminous icy sky-blue
    r.iris_glow   = {0.780f, 0.970f, 1.000f};       // Frozen crystal highlight
    r.brow_color  = {0.520f, 0.580f, 0.680f};
    r.blush_color = {0.860f, 0.540f, 0.680f};
    r.lip_color   = {0.740f, 0.300f, 0.440f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.968f, 0.935f, 0.955f, 1.0f};
inline constexpr Vec4 kPorcelainWhite{0.965f, 0.972f, 0.990f, 1.0f};
inline constexpr Vec4 kIvoryShade{0.865f, 0.895f, 0.945f, 1.0f};
inline constexpr Vec4 kPeacockBlue{0.055f, 0.305f, 0.465f, 1.0f};
inline constexpr Vec4 kPeacockDeep{0.032f, 0.180f, 0.315f, 1.0f};
inline constexpr Vec4 kGold{0.945f, 0.775f, 0.320f, 1.0f};
inline constexpr Vec4 kGoldBright{1.000f, 0.915f, 0.560f, 1.0f};
inline constexpr Vec4 kCyanCrack{0.340f, 0.940f, 1.000f, 0.92f};
inline constexpr Vec4 kCyanMist{0.260f, 0.860f, 0.980f, 0.52f};
inline constexpr Vec4 kHairRoot{0.915f, 0.942f, 0.988f, 1.0f};
inline constexpr Vec4 kHairTip{0.755f, 0.855f, 0.960f, 1.0f};

// 1. Pure-White Fitted Floor-Length Gown + Upturned Peacock-Blue Collar + Wing-Like Cloak Panels + Cyan Cracks
inline void append_gown_collar_cloak_and_cracks(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp, const PrideCustomParams& cp)
{
    const float cf = clamp_val(cp.cloak_flare, 0.50f, 1.80f);
    const float cs = clamp_val(cp.collar_scale, 0.0f, 1.60f);
    const float cg = clamp_val(cp.crack_glow, 0.0f, 2.00f);

    // 1a. Regal Pure-White Fitted Floor-Length Gown (open-shoulder bodice -> sweeping floor hem!)
    static constexpr int kU = 52;
    static constexpr int kV = 30;
    const float y_top = 1.245f;
    const float y_bot = 0.035f;
    std::vector<Vec3> P(static_cast<std::size_t>((kU + 1) * (kV + 1)));
    std::vector<Vec3> N(P.size());
    auto at = [](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
    };
    for (int iv = 0; iv <= kV; ++iv) {
        const float vt = static_cast<float>(iv) / static_cast<float>(kV);
        const float y = lerp_f(y_top, y_bot, vt);
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        for (int iu = 0; iu <= kU; ++iu) {
            const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kU));
            float r = sample_torso_r(th, std::fmax(y, 0.86f), gp) + 0.0055f;
            if (y < 0.88f) {
                const float dt = clamp_val((0.88f - y) / 0.845f, 0.0f, 1.0f);
                const float r_hip = sample_torso_r(th, 0.88f, gp) + 0.009f;
                const float flare = 0.145f * std::pow(dt, 1.35f) * lerp_f(0.85f, 1.15f, (1.0f - std::cos(th)) * 0.5f);
                const float fold = 0.014f * std::sin(th * 8.0f) * dt;
                r = std::fmax(r_hip + flare + fold, sample_torso_r(th, y, gp) + 0.018f);
            }
            P[at(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r};
        }
    }
    for (int iv = 0; iv <= kV; ++iv) {
        for (int iu = 0; iu <= kU; ++iu) {
            const int ium = (iu + kU - 1) % kU, iup = (iu + 1) % kU;
            const int ivm = std::max(0, iv - 1), ivp = std::min(kV, iv + 1);
            const Vec3 du = normalize_safe(P[at(iup, iv)] - P[at(ium, iv)], {1.0f, 0.0f, 0.0f});
            const Vec3 dv = normalize_safe(P[at(iu, ivm)] - P[at(iu, ivp)], {0.0f, 1.0f, 0.0f});
            N[at(iu, iv)] = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
        }
    }
    for (int iv = 0; iv < kV; ++iv) {
        const bool is_trim = (iv == 0 || iv == kV - 1 || iv == 7);
        for (int iu = 0; iu < kU; ++iu) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kV);
            const Vec4 col = is_trim ? kGold : mix_v4(kPorcelainWhite, kIvoryShade, vt * 0.35f);
            const Vec2 uv  = is_trim ? Vec2{kChMetal, 0.94f} : Vec2{kChSatin, 0.78f};
            const uint32_t b = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({P[at(iu, iv + 1)],     N[at(iu, iv + 1)],     col, uv});
            m.vertices.push_back({P[at(iu + 1, iv + 1)], N[at(iu + 1, iv + 1)], col, uv});
            m.vertices.push_back({P[at(iu + 1, iv)],     N[at(iu + 1, iv)],     col, uv});
            m.vertices.push_back({P[at(iu, iv)],         N[at(iu, iv)],         col, uv});
            m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
            m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
        }
    }

    // 1b. High Upturned Peacock-Blue & Gold-Trimmed Architectural Collar (`collar_scale`)
    if (cs > 0.04f) {
        static constexpr int kCU = 24;
        static constexpr int kCV = 8;
        std::vector<Vec3> CP(static_cast<std::size_t>((kCU + 1) * (kCV + 1)));
        auto cat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kCU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kCV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kCV); // 0=neck base, 1=high arched crest
            for (int iu = 0; iu <= kCU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kCU);
                // Sweeps behind neck & shoulders from left clavicle (+0.95) around back (pi) to right (-0.95)
                const float th = lerp_f(0.95f, kTwoPi - 0.95f, u);
                const float back_arch = std::fmax(0.0f, std::sin(u * kPi));
                const float h = (0.045f + 0.145f * back_arch) * cs;
                const float y = 1.325f + h * vt;
                const float r_base = sample_upper_body_pt(th, 1.325f, 0.012f, gp).z;
                (void)r_base;
                const float sx = bunny_sdf::spine_x_for(1.33f, gp);
                const float sz = bunny_sdf::spine_z_for(1.33f, gp);
                const float r = 0.095f + (0.068f + 0.045f * back_arch) * vt * cs;
                CP[cat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r - 0.020f * vt * cs};
            }
        }
        for (int iv = 0; iv < kCV; ++iv) {
            for (int iu = 0; iu < kCU; ++iu) {
                const bool gold_rim = (iv == kCV - 1 || iu == 0 || iu == kCU - 1);
                const Vec4 cc = gold_rim ? kGoldBright : ((iv < 2) ? kPeacockDeep : kPeacockBlue);
                const Vec2 cuv = gold_rim ? Vec2{kChMetal, 0.95f} : Vec2{kChSatin, 0.84f};
                append_quad_2sided(m, CP[cat(iu, iv)], CP[cat(iu + 1, iv)],
                                   CP[cat(iu + 1, iv + 1)], CP[cat(iu, iv + 1)], cc, cuv);
            }
        }
    }

    // 1c. Flowing Peacock-Blue Outer Cloak-Sleeves / Royal Wing Overskirt Panels (`cloak_flare`)!
    for (int side = 0; side < 2; ++side) {
        const float sgn = (side == 0) ? -1.0f : 1.0f;
        static constexpr int kPU = 14;
        static constexpr int kPV = 20;
        std::vector<Vec3> WP(static_cast<std::size_t>((kPU + 1) * (kPV + 1)));
        auto wat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kPU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kPV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kPV); // 0=shoulder/waist, 1=dramatic sweeping lower wing hem
            const float y = lerp_f(1.245f, 0.085f, vd);
            const float sx = bunny_sdf::spine_x_for(y, gp);
            const float sz = bunny_sdf::spine_z_for(y, gp);
            for (int iu = 0; iu <= kPU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kPU); // 0=front edge, 1=rear back edge
                const float th = sgn * lerp_f(0.88f, kPi - 0.14f, u);
                const float r_gown = sample_torso_r(th, std::fmax(y, 0.88f), gp) + 0.025f;
                const float wing_flare = (0.28f * cf) * std::pow(vd, 1.25f) * (0.55f + 0.65f * std::sin(u * kPi));
                const float fold = 0.018f * std::sin(u * kPi * 4.0f) * vd * cf;
                const float r = r_gown + wing_flare + fold;
                const float z_sweep = -0.14f * cf * vd * vd * u;
                WP[wat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r + z_sweep};
            }
        }
        for (int iv = 0; iv < kPV; ++iv) {
            for (int iu = 0; iu < kPU; ++iu) {
                const bool gold_filigree = (iu == 0 || iu == kPU - 1 || iv == kPV - 1 || iv == 0);
                const Vec4 pc = gold_filigree ? kGold : mix_v4(kPeacockBlue, kPeacockDeep, static_cast<float>(iv) / static_cast<float>(kPV));
                const Vec2 puv = gold_filigree ? Vec2{kChMetal, 0.94f} : Vec2{kChSatin, 0.86f};
                append_quad_2sided(m, WP[wat(iu, iv)], WP[wat(iu + 1, iv)],
                                   WP[wat(iu + 1, iv + 1)], WP[wat(iu, iv + 1)], pc, puv);
            }
        }
    }

    // 1d. Glowing Cyan Porcelain-Fracture Veining along Collarbone & White Gown Skirt (`crack_glow`)!
    if (cg > 0.04f) {
        const float cr_r = 0.0024f * clamp_val(std::sqrt(cg), 0.5f, 1.6f);
        // Collarbone porcelain crack branch
        std::vector<Vec3> cb_crack;
        for (int i = 0; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8.0f;
            const float th = lerp_f(-0.12f, 0.58f, t);
            const float y = lerp_f(1.335f, 1.285f, t) + 0.008f * std::sin(t * kPi * 3.0f);
            cb_crack.push_back(sample_torso_pt(th, y, 0.0032f, gp));
        }
        append_tube(sheer, cb_crack, std::vector<float>(cb_crack.size(), cr_r), 5,
                    kCyanCrack, {0.72f, 0.99f, 1.00f, 0.96f}, {kChTulle, 0.98f});

        // Dramatic branching cyan crack lightning down the front-left white gown skirt!
        for (int br = 0; br < 2; ++br) {
            std::vector<Vec3> sk_crack;
            for (int i = 0; i <= 12; ++i) {
                const float t = static_cast<float>(i) / 12.0f;
                const int iv = std::min(kV, static_cast<int>(lerp_f(10.0f, 29.0f, t)));
                const float th_base = (br == 0) ? -0.35f : 0.42f;
                const float th = th_base + 0.14f * std::sin(t * kPi * 3.5f + static_cast<float>(br));
                const float u_norm = clamp_val((th + kPi) / kTwoPi, 0.0f, 0.999f);
                const int iu = std::min(kU, static_cast<int>(u_norm * static_cast<float>(kU)));
                sk_crack.push_back(P[at(iu, iv)] + N[at(iu, iv)] * 0.0045f);
            }
            append_tube(sheer, sk_crack, std::vector<float>(sk_crack.size(), cr_r * 1.15f), 5,
                        kCyanCrack, {0.72f, 0.99f, 1.00f, 0.95f}, {kChTulle, 0.98f});
        }
    }
}

// 2. Silky Silver-White Straight Hair + Gold/Cyan Hairclips + Shattered Baroque Mirror VFX!
inline void append_head_hair_and_baroque_mirror(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const PrideCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.112f, 0.112f, 0.116f);

    // Sleek regal center-parted silver-white bangs + long straight flowing silver-white curtains
    struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
    const Bang bangs[8] = {
        {{-0.010f, 1.662f, 0.036f}, {-0.024f, 1.644f, 0.098f}, {-0.036f, 1.592f, 0.114f}, {-0.048f, 1.536f, 0.109f}, 0.016f, 0.014f, 0.0020f, 0.0048f},
        {{ 0.010f, 1.662f, 0.036f}, { 0.024f, 1.644f, 0.098f}, { 0.036f, 1.592f, 0.114f}, { 0.048f, 1.536f, 0.109f}, 0.016f, 0.014f, 0.0020f, 0.0048f},
        {{-0.038f, 1.656f, 0.028f}, {-0.058f, 1.630f, 0.088f}, {-0.068f, 1.576f, 0.105f}, {-0.064f, 1.510f, 0.102f}, 0.019f, 0.017f, 0.0022f, 0.0052f},
        {{ 0.038f, 1.656f, 0.028f}, { 0.058f, 1.630f, 0.088f}, { 0.068f, 1.576f, 0.105f}, { 0.064f, 1.510f, 0.102f}, 0.019f, 0.017f, 0.0022f, 0.0052f},
        {{-0.068f, 1.642f, 0.018f}, {-0.096f, 1.598f, 0.068f}, {-0.102f, 1.500f, 0.086f}, {-0.092f, 1.380f, 0.084f}, 0.022f, 0.020f, 0.0028f, 0.0058f},
        {{ 0.068f, 1.642f, 0.018f}, { 0.096f, 1.598f, 0.068f}, { 0.102f, 1.500f, 0.086f}, { 0.092f, 1.380f, 0.084f}, 0.022f, 0.020f, 0.0028f, 0.0058f},
        {{-0.088f, 1.615f, 0.002f}, {-0.120f, 1.510f, 0.045f}, {-0.116f, 1.320f, 0.062f}, {-0.102f, 1.120f, 0.056f}, 0.024f, 0.022f, 0.0032f, 0.0062f},
        {{ 0.088f, 1.615f, 0.002f}, { 0.120f, 1.510f, 0.045f}, { 0.116f, 1.320f, 0.062f}, { 0.102f, 1.120f, 0.056f}, 0.024f, 0.022f, 0.0032f, 0.0062f}
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
        bunny_head::add_hair_ribbon(m,
            {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
            {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
            out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
    }
    // Very long silky straight silver-white rear hair cascading smoothly behind collar
    for (int sidx = -3; sidx <= 3; ++sidx) {
        const float fx = static_cast<float>(sidx) * 0.032f;
        const float z_back = -0.105f - 0.014f * std::fabs(static_cast<float>(sidx));
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.72f, 1.585f, hz - 0.086f},
            {hx + fx * 1.15f, 1.320f, hz + z_back - 0.055f},
            {hx + fx * 1.32f, 0.900f, hz + z_back - 0.075f},
            {hx + fx * 1.42f, 0.420f + 0.025f * std::fabs(static_cast<float>(sidx)), hz + z_back - 0.058f},
            normalize_safe({fx * 1.4f, 0.05f, -1.0f}, {0.0f, 0.0f, -1.0f}),
            0.028f, 0.032f, 0.005f, 0.0075f, 16, kHairRoot, kHairTip);
    }
    // Gold & Cyan Filigree Hairclips at both temples
    for (float sgn : {-1.0f, 1.0f}) {
        const Vec3 clip_p{hx + sgn * 0.082f, 1.608f, hz + 0.035f};
        append_diamond_shard(m, clip_p, {0.0f, 1.0f, 0.0f}, {sgn, 0.0f, 0.0f}, 0.018f, 0.026f, 0.006f, kGoldBright, kGold, {kChMetal, 0.95f});
        append_diamond_shard(sheer, clip_p + Vec3{0.0f, 0.0f, 0.006f}, {0.0f, 1.0f, 0.0f}, {sgn, 0.0f, 0.0f}, 0.010f, 0.014f, 0.004f, kCyanCrack, kCyanCrack, {kChTulle, 0.96f});
    }

    // 2b. Ornate Shattered Baroque Gold-Framed Mirror Floating Behind Head & Shoulders (`mirror_scale`)!
    const float ms = clamp_val(cp.mirror_scale, 0.0f, 2.00f);
    if (ms > 0.04f) {
        const Vec3 mc{hx, 1.54f, hz - 0.285f};
        const float rx = 0.28f * ms;
        const float ry = 0.40f * ms;
        // Sculpted oval baroque gold mirror frame + ornate crown scroll crest
        std::vector<Vec3> f_outer, f_inner;
        static constexpr int kFS = 36;
        for (int i = 0; i <= kFS; ++i) {
            const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(kFS));
            const float ca = std::cos(a), sa = std::sin(a);
            const float scroll = 1.0f + 0.06f * std::sin(a * 12.0f);
            f_outer.push_back(mc + Vec3{ca * rx * scroll, sa * ry * scroll, 0.0f});
            f_inner.push_back(mc + Vec3{ca * rx * 0.88f,  sa * ry * 0.88f,  0.004f});
        }
        append_tube(m, f_outer, std::vector<float>(f_outer.size(), 0.018f * std::sqrt(ms)), 8, kGold, kGoldBright, {kChMetal, 0.95f}, false, false);
        append_tube(m, f_inner, std::vector<float>(f_inner.size(), 0.008f * std::sqrt(ms)), 6, kGoldBright, kGold, {kChMetal, 0.95f}, false, false);
        // Crown filigree crest at top of baroque mirror
        append_diamond_shard(m, mc + Vec3{0.0f, ry + 0.055f * ms, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                             0.065f * ms, 0.042f * ms, 0.016f * ms, kGoldBright, kGold, {kChMetal, 0.96f});

        // Subtle dark tilted smiling silhouette reflection inside the mirror plane!
        {
            const Vec4 sil_c{0.055f, 0.075f, 0.135f, 0.82f};
            const Vec3 sc = mc + Vec3{0.032f * ms, 0.03f * ms, 0.002f};
            const std::size_t sb = m.vertices.size();
            // Tilted head & shoulders silhouette reflection
            m.add_ellipsoid(sc + Vec3{0.025f * ms, 0.085f * ms, 0.0f}, {0.068f * ms, 0.085f * ms, 0.008f}, 6, 12, sil_c, 0.0f, 0.0f, -0.22f);
            m.add_ellipsoid(sc + Vec3{0.005f * ms, -0.105f * ms, 0.0f}, {0.135f * ms, 0.145f * ms, 0.008f}, 6, 12, sil_c, 0.0f, 0.0f, -0.10f);
            // Eerie glowing cyan smiling crescent inside reflection!
            append_tube(m, {sc + Vec3{-0.008f * ms, 0.050f * ms, 0.010f},
                            sc + Vec3{ 0.026f * ms, 0.036f * ms, 0.010f},
                            sc + Vec3{ 0.060f * ms, 0.052f * ms, 0.010f}},
                        {0.0032f * ms, 0.0040f * ms, 0.0032f * ms}, 5, kCyanCrack, kCyanCrack, {0.0f, 0.98f});
            bunny_sdf::tag_accessory_range(m, sb, 0.35f);
        }

        // Jagged Shattered Mirror Glass Shards (`CHANNEL F2`) + 8 Orbiting Glass Fragments!
        const Vec4 glass_c{0.70f, 0.92f, 1.00f, 0.42f};
        const Vec4 crack_c{0.82f, 0.98f, 1.00f, 0.84f};
        static constexpr int kSlices = 9;
        for (int si = 0; si < kSlices; ++si) {
            const float a0 = kTwoPi * (static_cast<float>(si) / static_cast<float>(kSlices));
            const float a1 = kTwoPi * (static_cast<float>(si + 1) / static_cast<float>(kSlices)) - 0.06f;
            const float r_pull = (si % 3 == 0) ? 0.96f : 0.84f;
            const float z_tilt = (si % 2 == 0) ? 0.012f : -0.010f;
            const Vec3 p_c = mc + Vec3{std::cos(0.5f * (a0 + a1)) * 0.018f * ms, std::sin(0.5f * (a0 + a1)) * 0.024f * ms, z_tilt + 0.006f};
            const Vec3 p0  = mc + Vec3{std::cos(a0) * rx * r_pull, std::sin(a0) * ry * r_pull, z_tilt};
            const Vec3 p1  = mc + Vec3{std::cos(a1) * rx * r_pull, std::sin(a1) * ry * r_pull, -z_tilt};
            append_quad_2sided(sheer, p_c, p0, lerp_v3(p0, p1, 0.5f) + Vec3{0.0f, 0.0f, 0.008f}, p1, glass_c, {kChTulle, 0.94f});
            append_tube(sheer, {p_c, p0}, {0.0022f * ms, 0.0018f * ms}, 4, crack_c, crack_c, {kChTulle, 0.96f});
        }
        // 8 Small Orbiting Shattered Glass Fragments Floating Around Mirror & Shoulders
        for (int fi = 0; fi < 8; ++fi) {
            const float a = kTwoPi * (static_cast<float>(fi) / 8.0f) + 0.32f;
            const float r_x = (rx + 0.10f * ms) * (1.0f + 0.18f * static_cast<float>(fi % 2));
            const float r_y = (ry + 0.08f * ms) * (0.95f + 0.14f * static_cast<float>(fi % 3));
            const Vec3 fp = mc + Vec3{std::cos(a) * r_x, std::sin(a) * r_y * 0.85f, 0.08f * std::sin(a * 2.0f)};
            const float fs = (0.024f + 0.012f * static_cast<float>(fi % 3)) * std::sqrt(ms);
            append_diamond_shard(sheer, fp, normalize_safe({std::sin(a), 0.85f, 0.25f}, {0.0f, 1.0f, 0.0f}),
                                 {std::cos(a), 0.1f, -std::sin(a)}, fs * 1.4f, fs * 0.55f, fs * 0.14f,
                                 crack_c, glass_c, {kChTulle, 0.96f});
        }
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_pride_narcissa(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    PrideCustomParams cp{};
    cp.mirror_scale = ctx.custom_param("mirror_scale", 1.00f);
    cp.crack_glow   = ctx.custom_param("crack_glow",   1.00f);
    cp.cloak_flare  = ctx.custom_param("cloak_flare",  1.00f);
    cp.collar_scale = ctx.custom_param("collar_scale", 1.00f);
    cp.hover_height = ctx.custom_param("hover_height", 0.045f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    const std::size_t skin_end = prepare_ghost_base_body(m, kSkin, true);

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders col{};
        col.set_band_clearance("gown_bodice_rim", 0.0045f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
    }

    MeshData sheer{};
    append_gown_collar_cloak_and_cracks(m, sheer, gp, cp);
    append_pointed_stiletto_heels(m, gp, kPeacockDeep, kGold, kGoldBright);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    // Poised haughty noblewoman arm stance + glowing cyan porcelain crack along exposed right arm!
    ArmSpec aspec{};
    aspec.k_l[4] = {-0.214f, 1.032f, 0.042f};
    aspec.k_l[5] = {-0.198f, 0.962f, 0.072f};
    aspec.k_r[4] = { 0.214f, 1.045f, 0.056f};
    aspec.k_r[5] = { 0.192f, 0.985f, 0.092f};
    aspec.nail_color = kPeacockBlue;
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);
    if (cp.crack_glow > 0.04f) {
        const auto& rch = arms[1];
        std::vector<Vec3> acrack;
        for (int r = 3; r <= 18; r += 3) {
            const float a = 0.25f * std::sin(static_cast<float>(r));
            const Vec3 d = normalize_safe(rch.fu[r] * std::cos(a) + rch.fv[r] * std::sin(a), rch.fu[r]);
            acrack.push_back(rch.centers[r] + d * (rch.rads[r] + 0.0028f));
        }
        append_tube(sheer, acrack, std::vector<float>(acrack.size(), 0.0022f * std::sqrt(cp.crack_glow)),
                    5, kCyanCrack, {0.76f, 0.99f, 1.00f, 0.96f}, {kChTulle, 0.98f});
    }

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_and_baroque_mirror(m, sheer, gp, cp, fv);
    if (!gp.body.is_default()) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), hc, rig);
        bunny_sdf::apply_head_rig_to_range(sheer, sheer_head_start, sheer.vertices.size(), hc, rig);
    }

    // Weightless hover elevation above icy-cyan ripple & mist pool!
    const float hover_h = clamp_val(cp.hover_height, 0.0f, 0.12f);
    if (hover_h > 0.004f) {
        apply_hover_lift(m, hover_h);
        apply_hover_lift(sheer, hover_h);
        append_hover_mist_pool(sheer, hover_h, kCyanCrack, kCyanMist, 1.15f);
    }

    append_mesh_last(m, sheer);
    if (!gp.body.is_default()) bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::sin_pride
