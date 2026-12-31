#pragma once
// =============================================================================
// src/app/characters/sin_sloth_mian.hpp — "Mian (Slumber 04:44)" — Sloth
//   Dead-End Escalator Ghost: Barefoot Hovering, Oversized Floor-Dragging
//   Cable-Knit Cardigan, Semi-Sheer Ivory Sleep-Dress, Glowing Crimson `04:44`
//   7-Segment Digital Clock Halo & Drifting White Pillow Feathers
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_sloth {

struct SlothCustomParams {
    float clock_halo_scale{1.00f};  // Glowing crimson `04:44` 7-segment clock halo [0.00 .. 2.20]
    float cardigan_length{1.00f};   // Oversized trailing knit cardigan length [0.60 .. 1.80]
    float sleep_dress_alpha{0.66f}; // Semi-sheer ivory slip sleep-dress opacity [0.20 .. 1.00]
    float feather_density{1.00f};   // Floating white pillow feathers [0.00 .. 2.00]
    float hover_height{0.055f};     // Weightless barefoot hover elevation (m) [0.00 .. 0.14]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.drowsy_half_lids = true;
    r.skin_color  = {0.955f, 0.928f, 0.956f, 1.0f}; // Pale sleepy moonlit porcelain
    r.hair_root   = {0.165f, 0.205f, 0.295f, 1.0f}; // Messy dark slate-blue
    r.hair_tip    = {0.265f, 0.320f, 0.435f, 1.0f};
    r.iris_top    = {0.260f, 0.330f, 0.440f};       // Drowsy slate grey-blue
    r.iris_mid    = {0.520f, 0.630f, 0.760f};
    r.iris_glow   = {0.820f, 0.890f, 0.960f};
    r.brow_color  = {0.240f, 0.280f, 0.380f};
    r.blush_color = {0.840f, 0.560f, 0.660f};
    r.lip_color   = {0.680f, 0.340f, 0.420f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.955f, 0.928f, 0.956f, 1.0f};
inline constexpr Vec4 kCardigan{0.205f, 0.255f, 0.355f, 1.0f};
inline constexpr Vec4 kCardiganRib{0.270f, 0.328f, 0.442f, 1.0f};
inline constexpr Vec4 kCardiganDeep{0.135f, 0.172f, 0.255f, 1.0f};
inline constexpr Vec4 kButtonDark{0.082f, 0.088f, 0.118f, 1.0f};
inline constexpr Vec4 kIvorySlip{0.975f, 0.962f, 0.930f, 1.0f};
inline constexpr Vec4 kClockRed{1.000f, 0.100f, 0.180f, 0.95f};
inline constexpr Vec4 kClockHalo{0.960f, 0.140f, 0.260f, 0.68f};
inline constexpr Vec4 kFeatherWhite{0.985f, 0.988f, 1.000f, 0.86f};
inline constexpr Vec4 kHairRoot{0.165f, 0.205f, 0.295f, 1.0f};
inline constexpr Vec4 kHairTip{0.275f, 0.335f, 0.455f, 1.0f};

// 1. Semi-Sheer Ivory Slip Sleep-Dress + Oversized Floor-Dragging Cable-Knit Cardigan & Drooping Sleeves
inline void append_sleep_dress_and_cardigan(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const SlothCustomParams& cp)
{
    const float sda = clamp_val(cp.sleep_dress_alpha, 0.20f, 1.00f);
    const float cl  = clamp_val(cp.cardigan_length,   0.60f, 1.80f);

    // 1a. Delicate Semi-Sheer Ivory Slip Sleep-Dress (fitted ivory opaque lining + sheer lace hem `CHANNEL F2`)
    {
        static constexpr int kU = 44;
        static constexpr int kV = 22;
        const float y_top = 1.255f;
        const float y_bot = 0.540f;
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
                const float r_body = sample_torso_r(th, std::fmax(y, 0.88f), gp) + 0.008f;
                const float flare = (y < 1.05f) ? (0.095f * std::pow((1.05f - y) / 0.51f, 1.2f)) : 0.0f;
                const float wave = 0.010f * std::sin(th * 7.0f) * vt;
                const float r = std::fmax(r_body + flare + wave, sample_torso_r(th, y, gp) + 0.012f);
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
            const bool sheer_hem = (iv >= kV - 7);
            MeshData& target = sheer_hem ? sheer : m;
            const float a_val = sheer_hem ? clamp_val(sda * lerp_f(0.88f, 0.48f, static_cast<float>(iv - (kV - 7)) / 7.0f), 0.15f, 0.95f) : 1.0f;
            const Vec4 col{kIvorySlip.x, kIvorySlip.y, kIvorySlip.z, a_val};
            const Vec2 uv = sheer_hem ? Vec2{kChTulle, 0.65f} : Vec2{kChSatin, 0.55f};
            for (int iu = 0; iu < kU; ++iu) {
                const uint32_t b = static_cast<uint32_t>(target.vertices.size());
                target.vertices.push_back({P[at(iu, iv + 1)],     N[at(iu, iv + 1)],     col, uv});
                target.vertices.push_back({P[at(iu + 1, iv + 1)], N[at(iu + 1, iv + 1)], col, uv});
                target.vertices.push_back({P[at(iu + 1, iv)],     N[at(iu + 1, iv)],     col, uv});
                target.vertices.push_back({P[at(iu, iv)],         N[at(iu, iv)],         col, uv});
                target.indices.push_back(b + 0u); target.indices.push_back(b + 1u); target.indices.push_back(b + 2u);
                target.indices.push_back(b + 0u); target.indices.push_back(b + 2u); target.indices.push_back(b + 3u);
            }
        }
        // Delicate spaghetti straps over bare shoulders
        for (float sgn : {-1.0f, 1.0f}) {
            std::vector<Vec3> st;
            for (int i = 0; i <= 8; ++i) {
                const float t = static_cast<float>(i) / 8.0f;
                const float z = lerp_f(0.068f, -0.064f, t);
                const float y = lerp_f(1.252f, 1.356f, std::sin(t * kPi));
                st.push_back({bunny_sdf::spine_x_for(y, gp) + sgn * 0.082f, y, bunny_sdf::spine_z_for(y, gp) + z});
            }
            append_tube(m, st, std::vector<float>(st.size(), 0.0028f), 5, kIvorySlip, kIvorySlip, {kChSatin, 0.55f});
        }
    }

    // 1b. Huge Oversized Slate-Blue Chunky Cable-Knit Cardigan w/ Extra-Long Trailing Coat Hem (`cardigan_length`)!
    {
        static constexpr int kCU = 38;
        static constexpr int kCV = 24;
        const float y_top = 1.340f;
        const float front_drop = clamp_val(0.92f * cl, 0.45f, 1.25f);
        const float back_drop  = clamp_val(1.29f * cl, 0.65f, 1.33f);
        std::vector<Vec3> CP(static_cast<std::size_t>((kCU + 1) * (kCV + 1)));
        auto cat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kCU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kCV; ++iv) {
            const float vd = static_cast<float>(iv) / static_cast<float>(kCV); // 0=shoulder, 1=dragging hem
            const float front_open = lerp_f(0.36f, 0.68f, vd);
            for (int iu = 0; iu <= kCU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kCU);
                const float th = lerp_f(front_open, kTwoPi - front_open, u);
                // Back drops dramatically lower into an extra-long trailing floor-drifting hem!
                const float back_w = 0.5f * (1.0f - std::cos(th));
                const float drop = lerp_f(front_drop, back_drop, back_w);
                const float y = std::fmax(0.015f, y_top - drop * vd);
                const float sx = bunny_sdf::spine_x_for(y, gp);
                const float sz = bunny_sdf::spine_z_for(y, gp);
                const float r_ref = sample_torso_r(th, std::fmax(y, 0.90f), gp);
                const float knit_rib = 0.0065f * std::sin(u * kPi * 16.0f); // Chunky cable-knit vertical relief!
                const float oversize = 0.036f + 0.135f * std::pow(vd, 1.25f) * (0.75f + 0.45f * back_w);
                const float r = std::fmax(r_ref + oversize + knit_rib, sample_torso_r(th, y, gp) + 0.032f);
                const float trail_z = -0.18f * cl * vd * vd * back_w;
                CP[cat(iu, iv)] = {sx + std::sin(th) * r, y, sz + std::cos(th) * r + trail_z};
            }
        }
        for (int iv = 0; iv < kCV; ++iv) {
            for (int iu = 0; iu < kCU; ++iu) {
                const bool placket = (iu <= 1 || iu >= kCU - 2 || iv == kCV - 1);
                const Vec4 col = placket ? kCardiganDeep : ((iu % 2 == 0) ? kCardiganRib : kCardigan);
                append_quad_2sided(m, CP[cat(iu, iv)], CP[cat(iu + 1, iv)],
                                   CP[cat(iu + 1, iv + 1)], CP[cat(iu, iv + 1)], col, {kChSatin, 0.18f});
            }
        }
        // Large dark cozy cardigan buttons along right front placket!
        const std::size_t sb0 = m.vertices.size();
        for (int bi = 0; bi < 4; ++bi) {
            const int iv = 5 + bi * 3;
            const Vec3 bp = CP[cat(1, iv)] + Vec3{0.0f, 0.0f, 0.010f};
            m.add_ellipsoid(bp, {0.014f, 0.014f, 0.006f}, 5, 8, kButtonDark);
        }
        bunny_sdf::tag_accessory_range(m, sb0, 0.42f);

        // Oversized Drooping Chunky Knit Sleeves swallowing past wrists!
        for (int side = 0; side < 2; ++side) {
            const auto& ch = arms[side];
            static constexpr int kSS = 16;
            const uint32_t b0 = static_cast<uint32_t>(m.vertices.size());
            const int extra_rings = 3;
            const int total_r = ArmChain::kRings + extra_rings;
            const Vec3 end_dir = normalize_safe(ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 2], {0.0f, -0.95f, 0.25f});
            for (int r = 0; r <= total_r; ++r) {
                const int rc = std::min(r, ArmChain::kRings);
                const Vec3 c = (r <= ArmChain::kRings)
                    ? ch.centers[rc]
                    : (ch.centers[ArmChain::kRings] + end_dir * (0.022f * static_cast<float>(r - ArmChain::kRings)));
                const float vt = static_cast<float>(r) / static_cast<float>(total_r);
                const float sr = ch.rads[rc] + lerp_f(0.022f, 0.044f, vt * vt);
                for (int s = 0; s <= kSS; ++s) {
                    const float a = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSS));
                    const float rib = 0.0038f * std::sin(a * 8.0f);
                    const Vec3 nrm = normalize_safe(ch.fu[rc] * std::cos(a) + ch.fv[rc] * std::sin(a), ch.fu[rc]);
                    const Vec4 col = (r >= total_r - 1) ? kCardiganDeep : ((s % 2 == 0) ? kCardiganRib : kCardigan);
                    m.vertices.push_back({c + nrm * (sr + rib), nrm, col, {kChSatin, 0.18f}});
                }
            }
            const uint32_t st = static_cast<uint32_t>(kSS + 1);
            for (int r = 0; r < total_r; ++r) {
                for (int s = 0; s < kSS; ++s) {
                    const uint32_t a = b0 + static_cast<uint32_t>(r) * st + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + st, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                }
            }
        }
    }
}

// Helper: emit crisp 3D 7-segment digital clock digit (`0` or `4`) in `CHANNEL F2`!
inline void append_seven_seg_digit(
    MeshData& sheer, Vec3 origin, float scale, int digit, Vec4 col)
{
    // Segment bits: 0=top, 1=top-left, 2=top-right, 3=mid, 4=bot-left, 5=bot-right, 6=bot
    const uint8_t mask = (digit == 0) ? 0x77u : 0x2Eu; // 0 = 0,1,2,4,5,6; 4 = 1,2,3,5
    const float w = 0.030f * scale;
    const float h = 0.034f * scale;
    const float r = 0.0044f * std::sqrt(scale);
    struct Seg { Vec3 a, b; };
    const Seg segs[7] = {
        {{-w,  h * 2.0f, 0.0f}, { w,  h * 2.0f, 0.0f}}, // 0: top
        {{-w,  h * 2.0f, 0.0f}, {-w,  0.0f,     0.0f}}, // 1: top-left
        {{ w,  h * 2.0f, 0.0f}, { w,  0.0f,     0.0f}}, // 2: top-right
        {{-w,  0.0f,     0.0f}, { w,  0.0f,     0.0f}}, // 3: mid
        {{-w,  0.0f,     0.0f}, {-w, -h * 2.0f, 0.0f}}, // 4: bot-left
        {{ w,  0.0f,     0.0f}, { w, -h * 2.0f, 0.0f}}, // 5: bot-right
        {{-w, -h * 2.0f, 0.0f}, { w, -h * 2.0f, 0.0f}}  // 6: bot
    };
    for (int s = 0; s < 7; ++s) {
        if ((mask & (1u << s)) == 0u) continue;
        append_tube(sheer, {origin + segs[s].a, origin + segs[s].b}, {r, r}, 5, col, col, {kChTulle, 0.98f});
    }
}

// 2. Head + Tousled Slate-Blue Hair Obscuring One Eye + Glowing Crimson `04:44` Clock Halo + Floating Feathers!
inline void append_head_hair_clock_and_feathers(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const SlothCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.114f, 0.114f, 0.118f);

    // Messy tousled dark slate-blue bangs (extra-long asymmetric veil partially obscuring right eye!)
    struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
    const Bang bangs[10] = {
        {{-0.014f, 1.662f, 0.036f}, {-0.032f, 1.640f, 0.100f}, {-0.044f, 1.576f, 0.116f}, {-0.046f, 1.498f, 0.110f}, 0.022f, 0.020f, 0.0028f, 0.0056f},
        {{-0.042f, 1.658f, 0.030f}, {-0.062f, 1.630f, 0.094f}, {-0.068f, 1.564f, 0.110f}, {-0.056f, 1.488f, 0.105f}, 0.022f, 0.020f, 0.0028f, 0.0056f},
        {{ 0.008f, 1.662f, 0.036f}, { 0.014f, 1.644f, 0.098f}, { 0.008f, 1.590f, 0.116f}, {-0.006f, 1.540f, 0.112f}, 0.016f, 0.014f, 0.0020f, 0.0048f},
        {{ 0.034f, 1.656f, 0.030f}, { 0.052f, 1.634f, 0.090f}, { 0.056f, 1.584f, 0.108f}, { 0.046f, 1.536f, 0.104f}, 0.018f, 0.016f, 0.0022f, 0.0052f},
        {{-0.072f, 1.640f, 0.018f}, {-0.098f, 1.592f, 0.068f}, {-0.104f, 1.495f, 0.084f}, {-0.092f, 1.370f, 0.078f}, 0.024f, 0.022f, 0.0032f, 0.0060f},
        {{ 0.072f, 1.640f, 0.018f}, { 0.098f, 1.592f, 0.068f}, { 0.104f, 1.495f, 0.084f}, { 0.092f, 1.370f, 0.078f}, 0.024f, 0.022f, 0.0032f, 0.0060f},
        {{-0.088f, 1.615f, 0.002f}, {-0.122f, 1.500f, 0.045f}, {-0.118f, 1.310f, 0.058f}, {-0.104f, 1.135f, 0.052f}, 0.024f, 0.022f, 0.0032f, 0.0062f},
        {{ 0.088f, 1.615f, 0.002f}, { 0.122f, 1.500f, 0.045f}, { 0.118f, 1.310f, 0.058f}, { 0.104f, 1.135f, 0.052f}, 0.024f, 0.022f, 0.0032f, 0.0062f},
        // Bedhead wispy ahoge loops on crown!
        {{ 0.004f, 1.668f, 0.010f}, { 0.032f, 1.716f, -0.004f}, { 0.068f, 1.704f, -0.022f}, { 0.086f, 1.668f, -0.032f}, 0.010f, 0.008f, 0.0014f, 0.0038f},
        {{-0.012f, 1.666f, 0.005f}, {-0.040f, 1.708f, -0.010f}, {-0.074f, 1.692f, -0.026f}, {-0.088f, 1.660f, -0.036f}, 0.009f, 0.007f, 0.0012f, 0.0036f}
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
        bunny_head::add_hair_ribbon(m,
            {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
            {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
            out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
    }
    // Tousled long slate-blue rear hair
    for (int sidx = -3; sidx <= 3; ++sidx) {
        const float fx = static_cast<float>(sidx) * 0.034f;
        const float sway = 0.022f * std::sin(static_cast<float>(sidx) * 1.7f);
        const float z_back = -0.100f - 0.014f * std::fabs(static_cast<float>(sidx));
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.72f, 1.585f, hz - 0.085f},
            {hx + fx * 1.20f + sway, 1.350f, hz + z_back - 0.045f},
            {hx + fx * 1.42f - sway, 1.020f, hz + z_back - 0.068f},
            {hx + fx * 1.48f + sway, 0.720f + 0.03f * static_cast<float>(std::abs(sidx)), hz + z_back - 0.050f},
            normalize_safe({fx * 1.4f, 0.08f, -1.0f}, {0.0f, 0.0f, -1.0f}),
            0.030f, 0.034f, 0.006f, 0.0080f, 16, kHairRoot, kHairTip);
    }

    // 2b. Glowing Crimson `04:44` 7-Segment Digital Clock Halo Framed by Glowing Red Rune Ring (`clock_halo_scale`)!
    const float chs = clamp_val(cp.clock_halo_scale, 0.0f, 2.20f);
    if (chs > 0.03f) {
        const Vec3 cc{hx, 1.835f + 0.04f * chs, hz - 0.065f};
        // Glowing red tilted rune-like halo ring behind/around the digital clock
        append_ring(sheer, cc, {0.0f, 0.30f, 0.95f}, 0.255f * chs, 0.0062f * std::sqrt(chs), 40, 6, kClockHalo, {kChTulle, 0.98f});
        append_ring(sheer, cc, {0.0f, 0.30f, 0.95f}, 0.215f * chs, 0.0032f * std::sqrt(chs), 36, 5, kClockRed,  {kChTulle, 0.98f});
        // 12 tiny clock tick pips around outer ring
        for (int ti = 0; ti < 12; ++ti) {
            const float a = kTwoPi * (static_cast<float>(ti) / 12.0f);
            const Vec3 tp = cc + Vec3{std::cos(a) * 0.235f * chs, std::sin(a) * 0.224f * chs, -std::sin(a) * 0.070f * chs};
            append_diamond_shard(sheer, tp, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                                 0.010f * chs, 0.005f * chs, 0.004f * chs, kClockRed, kClockHalo, {kChTulle, 0.98f});
        }
        // Crisp 3D glowing crimson `0 4 : 4 4` digits!
        const float dx = 0.082f * chs;
        append_seven_seg_digit(sheer, cc + Vec3{-dx * 1.65f, 0.0f, 0.014f}, chs * 0.88f, 0, kClockRed);
        append_seven_seg_digit(sheer, cc + Vec3{-dx * 0.65f, 0.0f, 0.014f}, chs * 0.88f, 4, kClockRed);
        // Blinking-frozen colon `:`
        const std::size_t scol = sheer.vertices.size();
        const float cr = 0.0085f * std::sqrt(chs);
        sheer.add_ellipsoid(cc + Vec3{0.0f,  0.024f * chs, 0.014f}, {cr, cr, cr}, 4, 6, kClockRed);
        sheer.add_ellipsoid(cc + Vec3{0.0f, -0.024f * chs, 0.014f}, {cr, cr, cr}, 4, 6, kClockRed);
        for (std::size_t i = scol; i < sheer.vertices.size(); ++i) sheer.vertices[i].uv = {kChTulle, 0.98f};
        append_seven_seg_digit(sheer, cc + Vec3{ dx * 0.65f, 0.0f, 0.014f}, chs * 0.88f, 4, kClockRed);
        append_seven_seg_digit(sheer, cc + Vec3{ dx * 1.65f, 0.0f, 0.014f}, chs * 0.88f, 4, kClockRed);
    }

    // 2c. Softly Floating White Pillow Feathers Suspended Around Legs & Shoulders (`feather_density`)!
    const float fd = clamp_val(cp.feather_density, 0.0f, 2.00f);
    const int n_feathers = static_cast<int>(std::lround(10.0f * fd));
    for (int fi = 0; fi < n_feathers; ++fi) {
        const float u = static_cast<float>(fi) / static_cast<float>(std::max(1, n_feathers));
        const float a = u * kTwoPi * 2.3f + 0.4f;
        const float r = 0.30f + 0.16f * std::fmod(static_cast<float>(fi) * 0.41f, 1.0f);
        const float y = 0.18f + 1.38f * u;
        const Vec3 fc{std::sin(a) * r, y, std::cos(a) * r};
        const Vec3 ua = normalize_safe({std::cos(a) * 0.55f, 0.82f, std::sin(a) * 0.45f}, {0.0f, 1.0f, 0.0f});
        const Vec3 ra = normalize_safe({std::sin(a), -0.25f, -std::cos(a)}, {1.0f, 0.0f, 0.0f});
        const float flen = 0.042f + 0.016f * static_cast<float>(fi % 3);
        const float fwid = flen * 0.32f;
        // Soft curved white feather vane + central quill
        append_diamond_shard(sheer, fc, ua, ra, flen, fwid, 0.003f, kFeatherWhite, {0.82f, 0.88f, 0.96f, 0.72f}, {kChTulle, 0.72f});
        append_tube(sheer, {fc - ua * (flen * 1.05f), fc + ua * (flen * 0.85f)}, {0.0016f, 0.0008f}, 4,
                    kFeatherWhite, kFeatherWhite, {kChTulle, 0.80f});
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_sloth_mian(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    SlothCustomParams cp{};
    cp.clock_halo_scale  = ctx.custom_param("clock_halo_scale",  1.00f);
    cp.cardigan_length   = ctx.custom_param("cardigan_length",   1.00f);
    cp.sleep_dress_alpha = ctx.custom_param("sleep_dress_alpha", 0.66f);
    cp.feather_density   = ctx.custom_param("feather_density",   1.00f);
    cp.hover_height      = ctx.custom_param("hover_height",      0.055f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    (void)prepare_ghost_base_body(m, kSkin, true);

    // Languid drooping floating arm posture
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.205f, 1.095f, 0.022f};
    aspec.k_l[4] = {-0.195f, 1.005f, 0.054f};
    aspec.k_l[5] = {-0.178f, 0.922f, 0.072f};
    aspec.k_r[3] = { 0.208f, 1.098f, 0.014f};
    aspec.k_r[4] = { 0.202f, 1.008f, 0.044f};
    aspec.k_r[5] = { 0.188f, 0.924f, 0.062f};
    aspec.nail_color = {0.82f, 0.72f, 0.78f, 1.0f};
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    MeshData sheer{};
    append_sleep_dress_and_cardigan(m, sheer, gp, arms, cp);
    append_bare_hover_feet(m, gp, kSkin, {0.84f, 0.76f, 0.82f, 1.0f});

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_clock_and_feathers(m, sheer, gp, cp, fv);
    if (!gp.body.is_default()) {
        const Vec3 hc{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), hc, rig);
        bunny_sdf::apply_head_rig_to_range(sheer, sheer_head_start, sheer.vertices.size(), hc, rig);
    }

    // Weightless languid barefoot hover + soft slate-crimson midnight mist pool!
    const float hover_h = clamp_val(cp.hover_height, 0.0f, 0.14f);
    if (hover_h > 0.004f) {
        apply_hover_lift(m, hover_h);
        apply_hover_lift(sheer, hover_h);
        append_hover_mist_pool(
            sheer, hover_h,
            {0.58f, 0.68f, 0.88f, 0.50f},
            {0.82f, 0.22f, 0.34f, 0.38f}, 1.12f);
    }

    append_mesh_last(m, sheer);
    if (!gp.body.is_default()) bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::sin_sloth
