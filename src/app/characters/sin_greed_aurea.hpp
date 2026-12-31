#pragma once
// =============================================================================
// src/app/characters/sin_greed_aurea.hpp — "Aurea (Mammon)" — Greed
//   Arcade Coin-Plaza Aristocratic Ghost: Obsidian & Gold Cheongsam, Cracked
//   Gilded Half-Mask, Golden Nail Guards, Shattering Gold-Shard Hem & Coin Halo
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_greed {

struct GreedCustomParams {
    float mask_scale{1.00f};       // Half-face cracked gilded porcelain mask (0 removes) [0.00 .. 1.60]
    float coin_halo_scale{1.00f};  // Double-ring golden coin & rune halo [0.00 .. 2.20]
    float shard_hem_spread{1.00f}; // Shattering floating gold geometric hem shards [0.00 .. 2.00]
    float sleeve_alpha{0.58f};     // Sheer dark-smoke long arm sleeves [0.00 .. 1.00]
    float nail_guard_scale{1.00f}; // Elongated golden fingertip nail guards [0.00 .. 1.80]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.knowing_smile = true;
    r.skin_color  = {0.968f, 0.916f, 0.918f, 1.0f}; // Cold pale aristocratic porcelain
    r.hair_root   = {0.068f, 0.064f, 0.088f, 1.0f}; // Flowing ink-black hair
    r.hair_tip    = {0.140f, 0.115f, 0.150f, 1.0f};
    r.iris_top    = {0.540f, 0.300f, 0.040f};       // Deep antique-gold canopy
    r.iris_mid    = {0.950f, 0.700f, 0.120f};       // Luminous glowing amber-gold
    r.iris_glow   = {1.000f, 0.940f, 0.500f};       // Molten-gold highlight
    r.brow_color  = {0.100f, 0.085f, 0.115f};
    r.blush_color = {0.920f, 0.480f, 0.520f};
    r.lip_color   = {0.680f, 0.140f, 0.180f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.968f, 0.916f, 0.918f, 1.0f};
inline constexpr Vec4 kObsidian{0.062f, 0.058f, 0.078f, 1.0f};
inline constexpr Vec4 kObsidianSilk{0.105f, 0.095f, 0.128f, 1.0f};
inline constexpr Vec4 kGold{0.950f, 0.765f, 0.280f, 1.0f};
inline constexpr Vec4 kGoldBright{1.000f, 0.910f, 0.520f, 1.0f};
inline constexpr Vec4 kGoldGlow{1.000f, 0.850f, 0.340f, 0.86f};
inline constexpr Vec4 kMaskIvory{0.965f, 0.940f, 0.885f, 1.0f};
inline constexpr Vec4 kHairRoot{0.068f, 0.064f, 0.088f, 1.0f};
inline constexpr Vec4 kHairTip{0.155f, 0.125f, 0.165f, 1.0f};

// 1. Sleek Obsidian & Gold-Embroidered Modern High-Collar Cheongsam + High Side Slit + Waist Cutout
inline void append_cheongsam_and_shattering_hem(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp, const GreedCustomParams& cp)
{
    static constexpr int kU = 56;
    static constexpr int kV = 30;
    const float y_top = 1.388f;
    const float y_bot = 0.440f;

    std::vector<Vec3> P(static_cast<std::size_t>((kU + 1) * (kV + 1)));
    std::vector<Vec3> N(P.size());
    auto at = [](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
    };

    for (int iv = 0; iv <= kV; ++iv) {
        const float vt = static_cast<float>(iv) / static_cast<float>(kV); // 0=collar, 1=shattering hem
        const float y = lerp_f(y_top, y_bot, vt);
        const float sx = bunny_sdf::spine_x_for(y, gp);
        const float sz = bunny_sdf::spine_z_for(y, gp);
        for (int iu = 0; iu <= kU; ++iu) {
            const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kU));
            float r = sample_torso_r(th, y, gp) + 0.0052f;
            // Below pelvis (y < 0.86): sleek fitted cheongsam pencil-skirt bridging legs cleanly
            if (y < 0.86f) {
                const float r_hip = sample_torso_r(th, 0.86f, gp) + 0.009f;
                const float drop_t = clamp_val((0.86f - y) / 0.42f, 0.0f, 1.0f);
                const float skirt_r = r_hip * lerp_f(1.00f, 1.12f, drop_t);
                r = std::fmax(r, skirt_r);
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
        const float y = lerp_f(y_top, y_bot, (static_cast<float>(iv) + 0.5f) / static_cast<float>(kV));
        for (int iu = 0; iu < kU; ++iu) {
            const float th = -kPi + kTwoPi * ((static_cast<float>(iu) + 0.5f) / static_cast<float>(kU));
            const float ath = std::fabs(th);

            // Armhole cutout on outer shoulders (y in [1.18..1.35], |th| in [1.05..2.05])
            if (y > 1.18f && y < 1.35f && ath > 1.05f && ath < 2.08f) continue;
            // Subtle aristocratic diamond side-waist cutout on left flank (th ~ -1.55, y in [0.99..1.09])
            if (y > 0.995f && y < 1.088f && std::fabs(th + 1.52f) < 0.34f) continue;
            // High right-leg cheongsam slit (th ~ +1.48, y < 0.80)
            if (y < 0.80f && std::fabs(th - 1.48f) < lerp_f(0.14f, 0.42f, clamp_val((0.80f - y) / 0.36f, 0.0f, 1.0f))) continue;
            // Jagged shattering hem edge near bottom (y < 0.52)
            const float jag = 0.46f + 0.045f * std::sin(th * 7.0f) + 0.025f * std::cos(th * 13.0f);
            if (y < jag) continue;

            // Gold key-fret trim along collar, diagonal placket, side slit & shattering edge!
            const bool is_collar_trim = (y > 1.365f || std::fabs(y - 1.335f) < 0.014f);
            const bool is_placket = (y > 1.16f && y < 1.34f && th > -0.10f && th < 0.95f &&
                                     std::fabs((y - 1.33f) + th * 0.16f) < 0.018f);
            const bool is_slit_edge = (y < 0.81f && std::fabs(std::fabs(th - 1.48f) - lerp_f(0.14f, 0.42f, clamp_val((0.80f - y) / 0.36f, 0.0f, 1.0f))) < 0.11f);
            const bool is_hem_gold = (y < jag + 0.032f);
            const bool is_gold = is_collar_trim || is_placket || is_slit_edge || is_hem_gold;
            const Vec4 col = is_gold ? kGold : (((iu + iv) % 5 == 0 && y < 0.95f) ? kObsidianSilk : kObsidian);
            const Vec2 uv  = is_gold ? Vec2{kChMetal, 0.92f} : Vec2{kChSatin, 0.82f};

            const uint32_t b = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({P[at(iu, iv + 1)],     N[at(iu, iv + 1)],     col, uv});
            m.vertices.push_back({P[at(iu + 1, iv + 1)], N[at(iu + 1, iv + 1)], col, uv});
            m.vertices.push_back({P[at(iu + 1, iv)],     N[at(iu + 1, iv)],     col, uv});
            m.vertices.push_back({P[at(iu, iv)],         N[at(iu, iv)],         col, uv});
            m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
            m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
        }
    }

    // Gold Mandarin Collar Rim + Ornate Frog-Button Clasp
    {
        std::vector<Vec3> c_top, c_bot;
        for (int i = 0; i <= 32; ++i) {
            const float th = -kPi + kTwoPi * (static_cast<float>(i) / 32.0f);
            c_top.push_back(sample_torso_pt(th, 1.396f, 0.0068f, gp));
            c_bot.push_back(sample_torso_pt(th, 1.352f, 0.0065f, gp));
        }
        append_tube(m, c_top, std::vector<float>(c_top.size(), 0.0028f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        append_tube(m, c_bot, std::vector<float>(c_bot.size(), 0.0026f), 6, kGold, kGoldBright, {kChMetal, 0.94f}, false, false);
        const Vec3 clasp = sample_torso_pt(0.08f, 1.355f, 0.009f, gp);
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid(clasp, {0.014f, 0.007f, 0.005f}, 5, 8, kGoldBright);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.95f};
    }

    // 1b. Shattering Floating Golden Geometric Shards & Swirling Golden Mist Around Legs (`shard_hem_spread`)!
    const float shs = clamp_val(cp.shard_hem_spread, 0.0f, 2.00f);
    if (shs > 0.03f) {
        static constexpr int kShards = 22;
        for (int si = 0; si < kShards; ++si) {
            const float u = static_cast<float>(si) / static_cast<float>(kShards);
            const float ang = u * kTwoPi + 0.25f * static_cast<float>(si % 3);
            const float drop = (0.04f + 0.26f * std::fmod(static_cast<float>(si) * 0.37f, 1.0f)) * shs;
            const float y = std::fmax(0.09f, 0.48f - drop);
            const float r_out = 0.165f + (0.055f + 0.085f * (drop / (0.30f * shs + 1e-4f))) * shs;
            const Vec3 c{std::sin(ang) * r_out, y, std::cos(ang) * r_out};
            const Vec3 up_a = normalize_safe({std::sin(ang + 0.5f) * 0.35f, 0.92f, std::cos(ang) * 0.30f}, {0.0f, 1.0f, 0.0f});
            const Vec3 rt_a = normalize_safe({std::cos(ang), 0.18f * ((si % 2) ? 1.0f : -1.0f), -std::sin(ang)}, {1.0f, 0.0f, 0.0f});
            const float sz_s = (0.024f + 0.014f * static_cast<float>(si % 3)) * clamp_val(std::sqrt(shs), 0.6f, 1.6f);
            if (si % 3 == 0) {
                append_diamond_shard(sheer, c, up_a, rt_a, sz_s * 1.45f, sz_s * 0.62f, sz_s * 0.18f,
                                     kGoldGlow, {0.92f, 0.62f, 0.14f, 0.62f}, {kChTulle, 0.96f});
            } else {
                append_diamond_shard(m, c, up_a, rt_a, sz_s * 1.35f, sz_s * 0.55f, sz_s * 0.15f,
                                     kGoldBright, kGold, {kChMetal, 0.95f});
            }
        }
        // Swirling golden mist ribbon around shattering hem (`CHANNEL F2`)
        for (int wi = 0; wi < 3; ++wi) {
            const float ang0 = static_cast<float>(wi) * (kTwoPi / 3.0f);
            static constexpr int kMS = 14;
            const uint32_t mb = static_cast<uint32_t>(sheer.vertices.size());
            for (int i = 0; i <= kMS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kMS);
                const float a = ang0 + t * 2.1f;
                const float env = std::fmax(0.0f, std::sin(t * kPi));
                const float r = 0.21f + 0.09f * shs * env;
                const float y = 0.16f + t * 0.34f;
                const float hw = 0.024f * env * clamp_val(shs, 0.5f, 1.6f);
                const Vec3 c{std::sin(a) * r, y, std::cos(a) * r};
                const Vec3 n = normalize_safe({std::sin(a), 0.25f, std::cos(a)}, {0.0f, 0.0f, 1.0f});
                const Vec4 mc{1.00f, 0.82f, 0.28f, 0.42f * env};
                sheer.vertices.push_back({c - Vec3{0.0f, hw, 0.0f}, n, mc, {kChTulle, 0.85f}});
                sheer.vertices.push_back({c + Vec3{0.0f, hw, 0.0f}, n, mc, {kChTulle, 0.85f}});
            }
            for (int i = 0; i < kMS; ++i) {
                const uint32_t a = mb + static_cast<uint32_t>(i * 2);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
            }
        }
    }
}

// 2. Sheer Dark-Smoke Long Sleeves (`CHANNEL F2`) + Ornate Gold Upper-Arm Cuffs
inline void append_smoke_sleeves_and_cuffs(
    MeshData& m, MeshData& sheer, const std::array<ArmChain, 2>& arms, const GreedCustomParams& cp)
{
    const float sa = clamp_val(cp.sleeve_alpha, 0.0f, 1.0f);
    for (int side = 0; side < 2; ++side) {
        const auto& ch = arms[side];
        // Ornate double gold upper-arm cuff
        for (int cr : {4, 6}) {
            const Vec3 tang = normalize_safe(ch.centers[cr + 1] - ch.centers[cr - 1], {0.0f, -1.0f, 0.0f});
            append_ring(m, ch.centers[cr], tang, ch.rads[cr] + 0.0055f, 0.0042f, 16, 6, kGold, {kChMetal, 0.94f});
        }
        // Wrist gold filigree cuff
        {
            const int cr = ArmChain::kRings - 1;
            const Vec3 tang = normalize_safe(ch.centers[cr] - ch.centers[cr - 2], {0.0f, -1.0f, 0.0f});
            append_ring(m, ch.centers[cr], tang, ch.rads[cr] + 0.0045f, 0.0034f, 14, 6, kGoldBright, {kChMetal, 0.95f});
        }
        // Fitted sheer dark-smoke long sleeve (`CHANNEL F2`)
        if (sa >= 0.02f) {
            static constexpr int kSS = 16;
            const Vec4 scol{0.08f, 0.07f, 0.11f, clamp_val(sa * 0.72f, 0.05f, 0.85f)};
            const uint32_t b0 = static_cast<uint32_t>(sheer.vertices.size());
            for (int r = 5; r <= ArmChain::kRings - 1; ++r) {
                const float sr = ch.rads[r] + 0.0048f;
                for (int s = 0; s <= kSS; ++s) {
                    const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSS));
                    const Vec3 nrm = normalize_safe(ch.fu[r] * std::cos(ang) + ch.fv[r] * std::sin(ang), ch.fu[r]);
                    sheer.vertices.push_back({ch.centers[r] + nrm * sr, nrm, scol, {kChTulle, 0.76f}});
                }
            }
            const uint32_t st = static_cast<uint32_t>(kSS + 1);
            const int nr = (ArmChain::kRings - 1) - 5;
            for (int r = 0; r < nr; ++r) {
                for (int s = 0; s < kSS; ++s) {
                    const uint32_t a = b0 + static_cast<uint32_t>(r) * st + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + st, d = c + 1u;
                    sheer.indices.push_back(a); sheer.indices.push_back(c); sheer.indices.push_back(d);
                    sheer.indices.push_back(a); sheer.indices.push_back(d); sheer.indices.push_back(b);
                }
            }
        }
    }
}

// 3. Head + Ink-Black Hair w/ Gold Hairpins + Cracked Gilded Half-Mask + Double-Ring Coin Halo!
inline void append_head_mask_hair_and_coin_halo(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const GreedCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.112f, 0.112f, 0.116f);

    // 3a. Half-Face Cracked Gilded Porcelain Masquerade Mask over Right Eye/Cheek (`mask_scale`)
    const float ms = clamp_val(cp.mask_scale, 0.0f, 1.60f);
    if (ms > 0.04f) {
        static constexpr int kMU = 10;
        static constexpr int kMV = 10;
        std::vector<Vec3> MP(static_cast<std::size_t>((kMU + 1) * (kMV + 1)));
        auto mat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kMU + 1) + static_cast<std::size_t>(iu);
        };
        const float r_face = 0.098f * lerp_f(0.88f, 1.06f, clamp_val((ms - 0.5f) / 1.1f, 0.0f, 1.0f));
        for (int iv = 0; iv <= kMV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kMV); // 0=brow, 1=cheek
            const float y = head_c.y + lerp_f(0.052f, -0.052f, vt) * std::fmin(ms, 1.35f);
            const float z_curve = 1.0f - 0.25f * std::pow(vt - 0.45f, 2.0f);
            for (int iu = 0; iu <= kMU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kMU);
                // Covers character's right side (x <= 0.008 -> -0.092, leaving left eye uncovered!)
                const float ang = lerp_f(0.08f, -1.12f * std::fmin(ms, 1.25f), u);
                const float rr = r_face * z_curve + 0.008f;
                MP[mat(iu, iv)] = {head_c.x + std::sin(ang) * rr, y, head_c.z + std::cos(ang) * rr + 0.006f};
            }
        }
        for (int iv = 0; iv < kMV; ++iv) {
            for (int iu = 0; iu < kMU; ++iu) {
                // Almond eye slit cutout on right eye (iu in [3..6], iv in [3..5])
                if (iu >= 3 && iu <= 6 && iv >= 3 && iv <= 5) continue;
                const bool gold_rim = (iu == 0 || iu == kMU - 1 || iv == 0 || iv == kMV - 1 ||
                                       (iu >= 2 && iu <= 7 && iv >= 2 && iv <= 6 && (iu == 2 || iu == 7 || iv == 2 || iv == 6)));
                const Vec4 mc = gold_rim ? kGold : kMaskIvory;
                const Vec2 muv = gold_rim ? Vec2{kChMetal, 0.94f} : Vec2{0.0f, 0.78f};
                append_quad_2sided(m, MP[mat(iu, iv)], MP[mat(iu + 1, iv)],
                                   MP[mat(iu + 1, iv + 1)], MP[mat(iu, iv + 1)], mc, muv);
            }
        }
        // Warm glowing golden hairline fracture running diagonally across cracked porcelain mask!
        std::vector<Vec3> crack_pts = {
            MP[mat(1, 1)] + Vec3{0.0f, 0.0f, 0.003f},
            MP[mat(3, 3)] + Vec3{-0.003f, 0.002f, 0.004f},
            MP[mat(5, 6)] + Vec3{0.002f, -0.002f, 0.004f},
            MP[mat(7, 8)] + Vec3{-0.002f, 0.0f, 0.003f},
            MP[mat(9, 9)] + Vec3{0.0f, 0.0f, 0.003f}
        };
        append_tube(sheer, crack_pts, {0.0022f, 0.0030f, 0.0028f, 0.0024f, 0.0016f}, 5,
                    kGoldGlow, {1.0f, 0.96f, 0.65f, 0.95f}, {kChTulle, 0.98f});
    }

    // 3b. Layered Ink-Black Bangs + Long Silky Flowing Hair + Gold Hairpins & Coin Tassels
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[8] = {
            {{ 0.012f, 1.662f, 0.036f}, { 0.018f, 1.644f, 0.098f}, { 0.012f, 1.594f, 0.116f}, { 0.002f, 1.542f, 0.114f}, 0.015f, 0.013f, 0.0018f, 0.0048f},
            {{-0.018f, 1.661f, 0.035f}, {-0.028f, 1.642f, 0.097f}, {-0.026f, 1.596f, 0.115f}, {-0.016f, 1.552f, 0.112f}, 0.016f, 0.014f, 0.0020f, 0.0048f},
            {{ 0.038f, 1.656f, 0.030f}, { 0.052f, 1.634f, 0.090f}, { 0.054f, 1.588f, 0.109f}, { 0.044f, 1.545f, 0.106f}, 0.019f, 0.017f, 0.0022f, 0.0052f},
            {{-0.042f, 1.656f, 0.030f}, {-0.056f, 1.634f, 0.090f}, {-0.060f, 1.586f, 0.108f}, {-0.050f, 1.542f, 0.105f}, 0.019f, 0.017f, 0.0022f, 0.0052f},
            {{ 0.068f, 1.642f, 0.018f}, { 0.094f, 1.602f, 0.070f}, { 0.098f, 1.520f, 0.086f}, { 0.086f, 1.430f, 0.084f}, 0.022f, 0.020f, 0.0026f, 0.0058f},
            {{-0.068f, 1.642f, 0.018f}, {-0.094f, 1.602f, 0.070f}, {-0.098f, 1.520f, 0.086f}, {-0.086f, 1.430f, 0.084f}, 0.022f, 0.020f, 0.0026f, 0.0058f},
            {{ 0.086f, 1.618f, 0.004f}, { 0.118f, 1.520f, 0.042f}, { 0.115f, 1.380f, 0.058f}, { 0.098f, 1.240f, 0.054f}, 0.024f, 0.022f, 0.0030f, 0.0062f},
            {{-0.086f, 1.618f, 0.004f}, {-0.118f, 1.520f, 0.042f}, {-0.115f, 1.380f, 0.058f}, {-0.098f, 1.240f, 0.054f}, 0.024f, 0.022f, 0.0030f, 0.0062f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
            bunny_head::add_hair_ribbon(m,
                {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
                {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
                out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
        }
        // Long sweeping ink-black rear hair curtain
        for (int sidx = -3; sidx <= 3; ++sidx) {
            const float fx = static_cast<float>(sidx) * 0.032f;
            const float z_back = -0.098f - 0.016f * std::fabs(static_cast<float>(sidx));
            bunny_head::add_hair_ribbon(m,
                {hx + fx * 0.72f, 1.585f, hz - 0.085f},
                {hx + fx * 1.22f, 1.380f, hz + z_back - 0.045f},
                {hx + fx * 1.45f, 1.040f, hz + z_back - 0.065f},
                {hx + fx * 1.52f, 0.740f + 0.025f * std::fabs(static_cast<float>(sidx)), hz + z_back - 0.040f},
                normalize_safe({fx * 1.5f, 0.08f, -1.0f}, {0.0f, 0.0f, -1.0f}),
                0.028f, 0.032f, 0.005f, 0.0075f, 16, kHairRoot, kHairTip);
        }
        // Ornate Gold Hairpins + Dangling Coin Tassels on both temples
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 pin_root{hx + sgn * 0.088f, 1.615f, hz - 0.018f};
            const Vec3 pin_tip = pin_root + Vec3{sgn * 0.085f, 0.055f, -0.025f};
            append_tube(m, {pin_root, pin_tip}, {0.0042f, 0.0018f}, 6, kGold, kGoldBright, {kChMetal, 0.95f});
            // Dangling gold tassel & mini coin
            const Vec3 tas_end = pin_root + Vec3{sgn * 0.042f, -0.095f, -0.008f};
            append_tube(m, {pin_root + Vec3{sgn * 0.035f, 0.012f, -0.008f}, tas_end},
                        {0.0018f, 0.0015f}, 5, kGold, kGoldBright, {kChMetal, 0.95f});
            append_ring(m, tas_end, {0.0f, 0.0f, 1.0f}, 0.011f, 0.0032f, 12, 5, kGoldBright, {kChMetal, 0.96f});
        }
    }

    // 3c. Double-Ring Spinning Luminous Golden Coin & Rune Halo (`coin_halo_scale`)!
    const float hs = clamp_val(cp.coin_halo_scale, 0.0f, 2.20f);
    if (hs > 0.03f) {
        const Vec3 hc{hx, 1.665f + 0.02f * hs, hz - 0.195f};
        const float r_in  = 0.21f * hs;
        const float r_out = 0.30f * hs;
        append_ring(m, hc, {0.0f, 0.0f, 1.0f}, r_in,  0.0055f * std::sqrt(hs), 40, 6, kGoldBright, {kChMetal, 0.96f});
        append_ring(m, hc, {0.0f, 0.0f, 1.0f}, r_out, 0.0048f * std::sqrt(hs), 44, 6, kGold,       {kChMetal, 0.94f});
        // Luminous translucent rune glow band between double rings (`CHANNEL F2`)
        append_ring(sheer, hc, {0.0f, 0.0f, 1.0f}, 0.5f * (r_in + r_out), 0.012f * std::sqrt(hs), 40, 6,
                    {1.00f, 0.86f, 0.32f, 0.54f}, {kChTulle, 0.96f});
        // 8 Orbiting Embossed Gold Dignity Coins (antique round coins w/ inner square rim)
        for (int ci = 0; ci < 8; ++ci) {
            const float a = kTwoPi * (static_cast<float>(ci) / 8.0f) + 0.18f;
            const Vec3 cp_pos = hc + Vec3{std::cos(a) * r_out, std::sin(a) * r_out, 0.012f * ((ci % 2 == 0) ? 1.0f : -1.0f)};
            const float cr = 0.028f * std::sqrt(hs);
            append_ring(m, cp_pos, {0.0f, 0.0f, 1.0f}, cr, cr * 0.28f, 14, 6, kGoldBright, {kChMetal, 0.96f});
            append_ring(m, cp_pos, {0.0f, 0.0f, 1.0f}, cr * 0.48f, cr * 0.14f, 4, 5, kGold, {kChMetal, 0.94f});
            append_diamond_shard(sheer, cp_pos + Vec3{0.0f, 0.0f, 0.006f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                                 cr * 0.40f, cr * 0.40f, 0.004f, kGoldGlow, kGoldGlow, {kChTulle, 0.96f});
        }
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_greed_aurea(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    GreedCustomParams cp{};
    cp.mask_scale       = ctx.custom_param("mask_scale",       1.00f);
    cp.coin_halo_scale  = ctx.custom_param("coin_halo_scale",  1.00f);
    cp.shard_hem_spread = ctx.custom_param("shard_hem_spread", 1.00f);
    cp.sleeve_alpha     = ctx.custom_param("sleeve_alpha",     0.58f);
    cp.nail_guard_scale = ctx.custom_param("nail_guard_scale", 1.00f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    const std::size_t skin_end = prepare_ghost_base_body(m, kSkin, true);

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders col{};
        col.set_band_clearance("collar_rim", 0.0045f);
        col.set_band_clearance("waist_fit",  0.0042f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
    }

    MeshData sheer{};
    append_cheongsam_and_shattering_hem(m, sheer, gp, cp);
    append_pointed_stiletto_heels(m, gp, kObsidian, kGold, kGoldBright);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    ArmSpec aspec{};
    aspec.nail_color = kGold;
    aspec.nail_guard_scale = cp.nail_guard_scale;
    aspec.nail_guard_color = kGold;
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);
    append_smoke_sleeves_and_cuffs(m, sheer, arms, cp);

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_mask_hair_and_coin_halo(m, sheer, gp, cp, fv);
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

} // namespace gp::app::sin_greed
