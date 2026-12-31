#pragma once
// =============================================================================
// src/app/characters/sin_envy_cangtong.hpp — "Cangtong (Jade Doll)" — Envy
//   Collectibles-Shop BJD Marionette Ghost: Emerald & Black Gothic Lolita Dress,
//   Porcelain BJD Ball-Joint Seams, Sheer Thigh-Highs w/ Garter Straps, Platform
//   Mary-Janes & Glowing Jade Marionette Crossbars w/ Luminous Puppet Strings
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_envy {

struct EnvyCustomParams {
    float marionette_scale{1.00f};     // Jade marionette crossbars & strings (0 hides) [0.00 .. 2.00]
    float skirt_flare{1.00f};          // Multi-tiered scalloped gothic lolita skirt flare [0.60 .. 1.80]
    float stocking_alpha{0.72f};       // Sheer dark thigh-high stocking opacity [0.00 .. 1.00]
    float bjd_joint_visibility{1.00f}; // Porcelain BJD joint seams on elbows/wrists/knees [0.00 .. 1.50]
    float emerald_glow{1.00f};         // Emerald puppet string & hem mist glow intensity [0.00 .. 2.00]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.cat_eyes = true;
    r.skin_color  = {0.968f, 0.942f, 0.948f, 1.0f}; // Pale porcelain BJD complexion
    r.hair_root   = {0.055f, 0.068f, 0.072f, 1.0f}; // Ink-black w/ deep-jade under-sheen
    r.hair_tip    = {0.050f, 0.240f, 0.165f, 1.0f};
    r.iris_top    = {0.025f, 0.340f, 0.165f};       // Deep jade canopy
    r.iris_mid    = {0.100f, 0.880f, 0.440f};       // Intense luminous emerald-green
    r.iris_glow   = {0.580f, 1.000f, 0.720f};       // Bright cat-eye jade highlight
    r.brow_color  = {0.095f, 0.145f, 0.120f};
    r.blush_color = {0.900f, 0.500f, 0.580f};
    r.lip_color   = {0.640f, 0.200f, 0.280f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.968f, 0.942f, 0.948f, 1.0f};
inline constexpr Vec4 kGothicBlack{0.058f, 0.062f, 0.072f, 1.0f};
inline constexpr Vec4 kEmerald{0.048f, 0.385f, 0.235f, 1.0f};
inline constexpr Vec4 kEmeraldDeep{0.026f, 0.215f, 0.135f, 1.0f};
inline constexpr Vec4 kEmeraldGem{0.120f, 0.920f, 0.520f, 1.0f};
inline constexpr Vec4 kJadeGlow{0.180f, 0.980f, 0.580f, 0.88f};
inline constexpr Vec4 kJadeMist{0.100f, 0.780f, 0.460f, 0.46f};
inline constexpr Vec4 kSilver{0.860f, 0.900f, 0.930f, 1.0f};
inline constexpr Vec4 kHairRoot{0.055f, 0.068f, 0.072f, 1.0f};
inline constexpr Vec4 kHairTip{0.050f, 0.255f, 0.175f, 1.0f};

// 1. High Black Lace Choker + Laced Gothic Lolita Corset Bodice + Multi-Tiered Scalloped Skirt & Sheer Tulle
inline void append_gothic_lolita_dress(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const EnvyCustomParams& cp)
{
    const float sf = clamp_val(cp.skirt_flare, 0.60f, 1.80f);
    const float eg = clamp_val(cp.emerald_glow, 0.0f, 2.00f);

    // 1a. High Black Lace Choker with Luminous Emerald Gem Centerpiece
    {
        std::vector<Vec3> chk;
        for (int i = 0; i <= 32; ++i) {
            const float th = -kPi + kTwoPi * (static_cast<float>(i) / 32.0f);
            chk.push_back(sample_torso_pt(th, 1.388f, 0.0045f, gp));
        }
        append_tube(m, chk, std::vector<float>(chk.size(), 0.0090f), 8, kGothicBlack, kGothicBlack, {kChSatin, 0.65f}, false, false);
        const Vec3 gem_p = sample_torso_pt(0.0f, 1.386f, 0.011f, gp);
        append_diamond_shard(m, gem_p, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                             0.014f, 0.010f, 0.006f, kEmeraldGem, kEmerald, {kChMetal, 0.96f});
    }

    // 1b. Deep Emerald & Black Laced Corset Bodice (y in [0.955 .. 1.248])
    {
        static constexpr int kU = 44;
        static constexpr int kV = 14;
        std::vector<Vec3> BP(static_cast<std::size_t>((kU + 1) * (kV + 1)));
        std::vector<Vec3> BN(BP.size());
        auto bat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kV);
            const float y = lerp_f(0.952f, 1.248f, vt);
            for (int iu = 0; iu <= kU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kU));
                BP[bat(iu, iv)] = sample_torso_pt(th, y, 0.0052f, gp);
            }
        }
        for (int iv = 0; iv <= kV; ++iv) {
            for (int iu = 0; iu <= kU; ++iu) {
                const int ium = (iu + kU - 1) % kU, iup = (iu + 1) % kU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kV, iv + 1);
                const Vec3 du = normalize_safe(BP[bat(iup, iv)] - BP[bat(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(BP[bat(iu, ivp)] - BP[bat(iu, ivm)], {0.0f, 1.0f, 0.0f});
                BN[bat(iu, iv)] = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
            }
        }
        for (int iv = 0; iv < kV; ++iv) {
            for (int iu = 0; iu < kU; ++iu) {
                const float th = -kPi + kTwoPi * ((static_cast<float>(iu) + 0.5f) / static_cast<float>(kU));
                const bool center_panel = (std::fabs(th) < 0.42f);
                const bool silver_trim  = (iv == kV - 1 || iv == 0 || std::fabs(std::fabs(th) - 0.42f) < 0.08f);
                const Vec4 col = silver_trim ? kSilver : (center_panel ? kEmerald : kGothicBlack);
                const Vec2 uv  = silver_trim ? Vec2{kChMetal, 0.90f} : Vec2{kChSatin, 0.78f};
                const uint32_t b = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({BP[bat(iu, iv)],         BN[bat(iu, iv)],         col, uv});
                m.vertices.push_back({BP[bat(iu + 1, iv)],     BN[bat(iu + 1, iv)],     col, uv});
                m.vertices.push_back({BP[bat(iu + 1, iv + 1)], BN[bat(iu + 1, iv + 1)], col, uv});
                m.vertices.push_back({BP[bat(iu, iv + 1)],     BN[bat(iu, iv + 1)],     col, uv});
                m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
                m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
            }
        }
        // Crisscross corset lacing ribbons up the front center emerald panel!
        for (int li = 0; li < 4; ++li) {
            const float y0 = lerp_f(0.985f, 1.185f, static_cast<float>(li) / 4.0f);
            const float y1 = y0 + 0.048f;
            append_tube(m, {sample_torso_pt(-0.24f, y0, 0.0085f, gp), sample_torso_pt(0.24f, y1, 0.0085f, gp)},
                        {0.0024f, 0.0024f}, 5, kGothicBlack, kGothicBlack, {kChSatin, 0.80f});
            append_tube(m, {sample_torso_pt( 0.24f, y0, 0.0085f, gp), sample_torso_pt(-0.24f, y1, 0.0085f, gp)},
                        {0.0024f, 0.0024f}, 5, kGothicBlack, kGothicBlack, {kChSatin, 0.80f});
        }
        // Twin Gothic Waist Bows + Hanging Silver Chains!
        for (float sgn : {-1.0f, 1.0f}) {
            const Vec3 bow_c = sample_torso_pt(sgn * 0.78f, 0.962f, 0.018f, gp);
            append_diamond_shard(m, bow_c + Vec3{sgn * 0.022f, 0.004f, 0.012f}, {0.0f, 1.0f, 0.0f}, {sgn, 0.0f, 0.3f},
                                 0.020f, 0.032f, 0.010f, kEmerald, kEmeraldDeep, {kChSatin, 0.84f});
            append_diamond_shard(m, bow_c + Vec3{-sgn * 0.016f, -0.004f, 0.014f}, {0.0f, 1.0f, 0.0f}, {sgn, 0.0f, 0.3f},
                                 0.018f, 0.028f, 0.010f, kEmerald, kEmeraldDeep, {kChSatin, 0.84f});
            const Vec3 ch_end = sample_torso_pt(sgn * 1.45f, 0.955f, 0.020f, gp);
            const Vec3 ch_mid = lerp_v3(bow_c, ch_end, 0.5f) + Vec3{sgn * 0.02f, -0.055f, 0.018f};
            append_tube(m, {bow_c, ch_mid, ch_end}, {0.0022f, 0.0022f, 0.0022f}, 5, kSilver, kSilver, {kChMetal, 0.94f});
        }
    }

    // 1c. Puffed Off-Shoulder Ruffled Gothic Sleeves (around upper arms, leaving BJD elbow/wrist seams visible!)
    for (int side = 0; side < 2; ++side) {
        const auto& ch = arms[side];
        static constexpr int kSS = 18;
        const uint32_t b0 = static_cast<uint32_t>(m.vertices.size());
        for (int r = 1; r <= 9; ++r) {
            const float vt = static_cast<float>(r - 1) / 8.0f;
            const float puff = std::fmax(0.0f, std::sin(vt * kPi));
            const float sr = ch.rads[r] + 0.010f + 0.036f * puff;
            for (int s = 0; s <= kSS; ++s) {
                const float a = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSS));
                const float ruffle = 0.0045f * std::sin(a * 10.0f) * puff;
                const Vec3 nrm = normalize_safe(ch.fu[r] * std::cos(a) + ch.fv[r] * std::sin(a), ch.fu[r]);
                const Vec4 col = (r == 1 || r == 9) ? kEmerald : kGothicBlack;
                m.vertices.push_back({ch.centers[r] + nrm * (sr + ruffle), nrm, col, {kChSatin, 0.78f}});
            }
        }
        const uint32_t st = static_cast<uint32_t>(kSS + 1);
        for (int r = 0; r < 8; ++r) {
            for (int s = 0; s < kSS; ++s) {
                const uint32_t a = b0 + static_cast<uint32_t>(r) * st + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u, c = a + st, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    }

    // 1d. Multi-Tiered Scalloped High-Low Gothic Lolita Skirt + Translucent Dark-Tulle Overskirt (`skirt_flare`)!
    {
        auto emit_tier = [&](MeshData& target, float y_top, float len_f, float len_b,
                             float flare_base, float r_off, Vec4 col_top, Vec4 col_hem, Vec2 uv) {
            static constexpr int kSU = 64;
            static constexpr int kSV = 12;
            std::vector<Vec3> SP(static_cast<std::size_t>((kSU + 1) * (kSV + 1)));
            std::vector<Vec3> SN(SP.size());
            auto sat = [](int iu, int iv) noexcept -> std::size_t {
                return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kSU + 1) + static_cast<std::size_t>(iu);
            };
            for (int iv = 0; iv <= kSV; ++iv) {
                const float vd = static_cast<float>(iv) / static_cast<float>(kSV);
                for (int iu = 0; iu <= kSU; ++iu) {
                    const float u = static_cast<float>(iu) / static_cast<float>(kSU);
                    const float th = -kPi + kTwoPi * u;
                    const float back_w = 0.5f * (1.0f - std::cos(th));
                    const float scallop = 0.016f * std::fabs(std::sin(u * kPi * 12.0f)) * vd;
                    const float drop = lerp_f(len_f, len_b, back_w) + scallop;
                    const float y = std::fmax(0.14f, y_top - drop * vd);
                    const float sx = bunny_sdf::spine_x_for(y, gp);
                    const float sz = bunny_sdf::spine_z_for(y, gp);
                    const float r0 = sample_torso_r(th, y_top, gp) + r_off;
                    const float fl = flare_base * sf * std::pow(vd, 1.15f);
                    const float pleat = 0.018f * std::sin(u * kTwoPi * 14.0f) * vd * sf;
                    const float r = std::fmax(r0 + fl + pleat, sample_torso_r(th, y, gp) + r_off + 0.012f);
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
                const float vd = (static_cast<float>(iv) + 0.5f) / static_cast<float>(kSV);
                const Vec4 col = mix_v4(col_top, col_hem, vd);
                for (int iu = 0; iu < kSU; ++iu) {
                    const uint32_t b = static_cast<uint32_t>(target.vertices.size());
                    target.vertices.push_back({SP[sat(iu, iv + 1)],     SN[sat(iu, iv + 1)],     col, uv});
                    target.vertices.push_back({SP[sat(iu + 1, iv + 1)], SN[sat(iu + 1, iv + 1)], col, uv});
                    target.vertices.push_back({SP[sat(iu + 1, iv)],     SN[sat(iu + 1, iv)],     col, uv});
                    target.vertices.push_back({SP[sat(iu, iv)],         SN[sat(iu, iv)],         col, uv});
                    target.indices.push_back(b + 0u); target.indices.push_back(b + 1u); target.indices.push_back(b + 2u);
                    target.indices.push_back(b + 0u); target.indices.push_back(b + 2u); target.indices.push_back(b + 3u);
                }
            }
        };
        // Tier 1: Inner deep-emerald scalloped petticoat tier
        emit_tier(m, 0.942f, 0.34f, 0.52f, 0.21f, 0.010f, kEmeraldDeep, kEmerald, {kChSatin, 0.78f});
        // Tier 2: Upper ink-black scalloped gothic peplum tier
        emit_tier(m, 0.955f, 0.24f, 0.38f, 0.25f, 0.018f, kGothicBlack, kEmeraldDeep, {kChSatin, 0.82f});
        // Tier 3: Translucent dark-tulle high-low trailing overskirt (`CHANNEL F2`)
        emit_tier(sheer, 0.952f, 0.42f, 0.72f, 0.29f, 0.025f,
                  {0.04f, 0.14f, 0.10f, 0.62f}, {0.06f, 0.32f, 0.20f, 0.40f}, {kChTulle, 0.78f});
    }

    // Subtle swirling emerald mist around hem (`CHANNEL F2`)
    if (eg > 0.05f) {
        for (int wi = 0; wi < 3; ++wi) {
            const float ang0 = static_cast<float>(wi) * (kTwoPi / 3.0f);
            static constexpr int kMS = 14;
            const uint32_t mb = static_cast<uint32_t>(sheer.vertices.size());
            for (int i = 0; i <= kMS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kMS);
                const float a = ang0 + t * 2.0f;
                const float env = std::fmax(0.0f, std::sin(t * kPi));
                const float r = (0.28f + 0.08f * sf) + 0.05f * env;
                const float y = 0.24f + t * 0.28f;
                const float hw = 0.024f * env * std::sqrt(eg);
                const Vec3 c{std::sin(a) * r, y, std::cos(a) * r};
                const Vec3 n = normalize_safe({std::sin(a), 0.2f, std::cos(a)}, {0.0f, 0.0f, 1.0f});
                const Vec4 mc{kJadeMist.x, kJadeMist.y, kJadeMist.z, clamp_val(0.38f * env * std::fmin(eg, 1.5f), 0.02f, 0.56f)};
                sheer.vertices.push_back({c - Vec3{0.0f, hw, 0.0f}, n, mc, {kChTulle, 0.80f}});
                sheer.vertices.push_back({c + Vec3{0.0f, hw, 0.0f}, n, mc, {kChTulle, 0.80f}});
            }
            for (int i = 0; i < kMS; ++i) {
                const uint32_t a = mb + static_cast<uint32_t>(i * 2);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
            }
        }
    }
}

// 2. Sheer Thigh-High Stockings + BJD Knee Joint Seams + Chunky Gothic Platform Mary-Jane Shoes
inline void append_bjd_legs_stockings_and_maryjanes(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const EnvyCustomParams& cp)
{
    append_sculpted_stockings(
        m, gp, 0.24f, 0.24f, 0.96f,
        {0.055f, 0.085f, 0.078f, 1.0f}, cp.stocking_alpha,
        kGothicBlack, kEmeraldGem, true);

    // Subtle sculpted Porcelain BJD Knee Joint Rings visible through sheer stockings (`bjd_joint_visibility`)
    const float jv = clamp_val(cp.bjd_joint_visibility, 0.0f, 1.50f);
    if (jv > 0.04f) {
        const Vec4 seam_c{0.20f, 0.32f, 0.26f, 1.0f};
        for (int side = 0; side < 2; ++side) {
            Vec3 kc{}; float rx = 0.05f, rz = 0.05f;
            bunny_sdf::sample_leg_spline(side == 1, 0.49f, kc, rx, rz, gp);
            append_ring(m, kc + Vec3{0.0f,  0.015f, 0.0f}, {0.0f, 1.0f, 0.0f}, rx + 0.0032f, 0.0022f * jv, 18, 6, seam_c, {0.0f, 0.55f});
            append_ring(m, kc + Vec3{0.0f, -0.015f, 0.0f}, {0.0f, 1.0f, 0.0f}, rx + 0.0032f, 0.0022f * jv, 18, 6, seam_c, {0.0f, 0.55f});
        }
    }

    // Chunky Black Strapped Gothic Platform Mary-Jane Shoes with Emerald Buckles (grounded at y = 0.0 m)
    const std::size_t s0 = m.vertices.size();
    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        Vec3 ac{}; float arx = 0.028f, arz = 0.028f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        const float yaw = is_right ? 0.10f : -0.08f;
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 l) noexcept -> Vec3 {
            return {ac.x + l.x * cy + l.z * sy, l.y, ac.z - l.x * sy + l.z * cy};
        };
        // Chunky gothic platform sole (y = 0.00..0.044)
        m.add_box(tf({0.0f, 0.022f, 0.042f}), {0.072f, 0.044f, 0.192f}, kGothicBlack);
        m.add_box(tf({0.0f, 0.006f, 0.042f}), {0.076f, 0.012f, 0.196f}, kEmeraldDeep);
        // Rounded Mary-Jane toe box + heel counter + double instep straps w/ emerald buckles!
        m.add_ellipsoid(tf({0.0f, 0.056f, 0.098f}), {0.036f, 0.024f, 0.044f}, 6, 10, kGothicBlack, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.044f, -0.012f}), tf({0.0f, 0.098f, -0.012f}),
                           arx + 0.008f, arx + 0.006f, 12, kGothicBlack, true);
        for (float sy_s : {0.082f, 0.112f}) {
            m.add_tapered_limb(tf({0.0f, sy_s, 0.004f}), tf({0.0f, sy_s + 0.010f, 0.004f}),
                               arx + 0.010f, arx + 0.010f, 14, kGothicBlack, true);
            m.add_box(tf({is_right ? 0.038f : -0.038f, sy_s + 0.005f, 0.012f}), {0.010f, 0.014f, 0.014f}, kEmeraldGem);
        }
    }
    bunny_sdf::tag_accessory_range(m, s0, 0.80f);
}

// 3. Head + Wavy Ink-Black Hair w/ Jade Under-Sheen + Twin Glowing Jade Marionette Crossbars & Puppet Strings!
inline void append_head_hair_and_marionette_vfx(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const EnvyCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.114f, 0.114f, 0.118f);

    // Hime-cut doll bangs + wavy ink-black hair with deep-jade under-sheen + gothic ribbon bows
    struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
    const Bang bangs[9] = {
        {{ 0.000f, 1.662f, 0.036f}, { 0.000f, 1.644f, 0.100f}, { 0.000f, 1.596f, 0.116f}, { 0.000f, 1.552f, 0.114f}, 0.018f, 0.016f, 0.0030f, 0.0050f},
        {{-0.024f, 1.660f, 0.034f}, {-0.030f, 1.642f, 0.097f}, {-0.028f, 1.596f, 0.114f}, {-0.024f, 1.552f, 0.112f}, 0.018f, 0.016f, 0.0030f, 0.0050f},
        {{ 0.024f, 1.660f, 0.034f}, { 0.030f, 1.642f, 0.097f}, { 0.028f, 1.596f, 0.114f}, { 0.024f, 1.552f, 0.112f}, 0.018f, 0.016f, 0.0030f, 0.0050f},
        {{-0.050f, 1.654f, 0.026f}, {-0.066f, 1.628f, 0.088f}, {-0.068f, 1.576f, 0.106f}, {-0.062f, 1.530f, 0.104f}, 0.020f, 0.018f, 0.0030f, 0.0054f},
        {{ 0.050f, 1.654f, 0.026f}, { 0.066f, 1.628f, 0.088f}, { 0.068f, 1.576f, 0.106f}, { 0.062f, 1.530f, 0.104f}, 0.020f, 0.018f, 0.0030f, 0.0054f},
        {{-0.074f, 1.638f, 0.018f}, {-0.102f, 1.590f, 0.068f}, {-0.108f, 1.495f, 0.084f}, {-0.096f, 1.405f, 0.080f}, 0.023f, 0.021f, 0.0032f, 0.0058f},
        {{ 0.074f, 1.638f, 0.018f}, { 0.102f, 1.590f, 0.068f}, { 0.108f, 1.495f, 0.084f}, { 0.096f, 1.405f, 0.080f}, 0.023f, 0.021f, 0.0032f, 0.0058f},
        {{-0.092f, 1.612f, 0.002f}, {-0.128f, 1.495f, 0.042f}, {-0.120f, 1.320f, 0.056f}, {-0.106f, 1.150f, 0.050f}, 0.024f, 0.022f, 0.0034f, 0.0062f},
        {{ 0.092f, 1.612f, 0.002f}, { 0.128f, 1.495f, 0.042f}, { 0.120f, 1.320f, 0.056f}, { 0.106f, 1.150f, 0.050f}, 0.024f, 0.022f, 0.0034f, 0.0062f}
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
        bunny_head::add_hair_ribbon(m,
            {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
            {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
            out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
    }
    // Wavy long ink-black-to-jade rear hair + emerald headband bows
    for (int sidx = -3; sidx <= 3; ++sidx) {
        const float fx = static_cast<float>(sidx) * 0.034f;
        const float wave = 0.030f * ((sidx % 2 == 0) ? 1.0f : -1.0f);
        const float z_back = -0.100f - 0.014f * std::fabs(static_cast<float>(sidx));
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.72f, 1.585f, hz - 0.086f},
            {hx + fx * 1.18f + wave, 1.340f, hz + z_back - 0.048f},
            {hx + fx * 1.40f - wave, 1.020f, hz + z_back - 0.068f},
            {hx + fx * 1.55f + wave, 0.720f + 0.024f * static_cast<float>(std::abs(sidx)), hz + z_back - 0.046f},
            normalize_safe({fx * 1.4f, 0.08f, -1.0f}, {0.0f, 0.0f, -1.0f}),
            0.030f, 0.034f, 0.006f, 0.0080f, 16, kHairRoot, kHairTip);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        const Vec3 hp{hx + sgn * 0.095f, 1.628f, hz - 0.006f};
        append_diamond_shard(m, hp + Vec3{sgn * 0.020f, 0.012f, 0.0f}, {0.0f, 1.0f, 0.0f}, {sgn, 0.25f, 0.0f},
                             0.022f, 0.038f, 0.010f, kEmerald, kGothicBlack, {kChSatin, 0.82f});
        append_diamond_shard(m, hp, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                             0.011f, 0.011f, 0.011f, kEmeraldGem, kEmerald, {kChMetal, 0.96f});
    }

    // 3b. Two Translucent Glowing Jade Marionette Crossbars + Luminous Emerald Puppet Strings (`marionette_scale`)!
    const float ms = clamp_val(cp.marionette_scale, 0.0f, 2.00f);
    const float eg = clamp_val(cp.emerald_glow, 0.0f, 2.00f);
    if (ms > 0.04f) {
        const float bar_r = 0.0105f * std::sqrt(ms);
        const float str_r = 0.0022f * clamp_val(0.65f + 0.35f * eg, 0.5f, 1.6f);
        const Vec4 bar_col{0.10f, 0.78f, 0.44f, clamp_val(0.64f + 0.16f * eg, 0.35f, 0.92f)};
        const Vec4 str_col{0.32f, 1.00f, 0.66f, clamp_val(0.68f + 0.20f * eg, 0.35f, 0.96f)};

        for (int side = 0; side < 2; ++side) {
            const float sgn = (side == 0) ? -1.0f : 1.0f;
            const auto& ch = arms[side];
            const Vec3 wrist = ch.centers[ArmChain::kRings];
            const Vec3 elbow = ch.centers[ArmChain::kRings / 2];
            const Vec3 h_dir = normalize_safe(ch.centers[ArmChain::kRings] - ch.centers[ArmChain::kRings - 2], {0.0f, -1.0f, 0.0f});
            const Vec3 finger_tip = wrist + h_dir * 0.088f;

            // Floating translucent jade wooden crossbar suspended above each hand/side!
            const Vec3 c_bar{sgn * (0.28f + 0.04f * ms), 1.72f + 0.05f * ms, 0.06f};
            const float arm_a = 0.135f * ms;
            const float arm_b = 0.115f * ms;
            const Vec3 p_a0 = c_bar + Vec3{-arm_a,  0.018f * sgn, 0.0f};
            const Vec3 p_a1 = c_bar + Vec3{ arm_a, -0.018f * sgn, 0.0f};
            const Vec3 p_b0 = c_bar + Vec3{0.0f, 0.0f, -arm_b};
            const Vec3 p_b1 = c_bar + Vec3{0.0f, 0.0f,  arm_b};
            append_tube(sheer, {p_a0, p_a1}, {bar_r, bar_r}, 6, bar_col, kJadeGlow, {kChTulle, 0.94f});
            append_tube(sheer, {p_b0, p_b1}, {bar_r * 0.92f, bar_r * 0.92f}, 6, bar_col, kJadeGlow, {kChTulle, 0.94f});
            append_ring(sheer, c_bar + Vec3{0.0f, 0.022f * ms, 0.0f}, {0.0f, 0.0f, 1.0f},
                        0.020f * ms, 0.0038f * std::sqrt(ms), 12, 5, kJadeGlow, {kChTulle, 0.96f});

            // Crisp luminous emerald puppet strings descending directly to elbow, wrist & poised fingertips!
            append_tube(sheer, {p_a0, elbow},      {str_r, str_r * 0.85f}, 4, str_col, str_col, {kChTulle, 0.98f});
            append_tube(sheer, {p_a1, wrist},      {str_r, str_r * 0.85f}, 4, str_col, str_col, {kChTulle, 0.98f});
            append_tube(sheer, {p_b1, finger_tip}, {str_r, str_r * 0.80f}, 4, str_col, str_col, {kChTulle, 0.98f});
            append_tube(sheer, {p_b0, lerp_v3(wrist, elbow, 0.45f)}, {str_r * 0.85f, str_r * 0.80f}, 4, str_col, str_col, {kChTulle, 0.96f});
        }
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_envy_cangtong(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    EnvyCustomParams cp{};
    cp.marionette_scale     = ctx.custom_param("marionette_scale",     1.00f);
    cp.skirt_flare          = ctx.custom_param("skirt_flare",          1.00f);
    cp.stocking_alpha       = ctx.custom_param("stocking_alpha",       0.72f);
    cp.bjd_joint_visibility = ctx.custom_param("bjd_joint_visibility", 1.00f);
    cp.emerald_glow         = ctx.custom_param("emerald_glow",         1.00f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    const std::size_t skin_end = prepare_ghost_base_body(m, kSkin, true);

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders col{};
        col.set_band_clearance("stocking_cuff", 0.0020f);
        col.set_band_clearance("corset_waist",  0.0042f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
    }

    // Delicate doll-like poised marionette arms with sculpted BJD elbow & wrist joint rings!
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.232f, 1.118f, 0.018f};
    aspec.k_l[4] = {-0.252f, 1.055f, 0.068f};
    aspec.k_l[5] = {-0.242f, 1.020f, 0.125f};
    aspec.k_r[3] = { 0.232f, 1.118f, 0.018f};
    aspec.k_r[4] = { 0.252f, 1.055f, 0.068f};
    aspec.k_r[5] = { 0.242f, 1.020f, 0.125f};
    aspec.nail_color = kEmerald;
    aspec.bjd_joint_vis = cp.bjd_joint_visibility;
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    MeshData sheer{};
    append_gothic_lolita_dress(m, sheer, gp, arms, cp);
    append_bjd_legs_stockings_and_maryjanes(m, gp, cp);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_hair_and_marionette_vfx(m, sheer, gp, arms, cp, fv);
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

} // namespace gp::app::sin_envy
