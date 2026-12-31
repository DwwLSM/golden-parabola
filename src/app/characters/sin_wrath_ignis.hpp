#pragma once
// =============================================================================
// src/app/characters/sin_wrath_ignis.hpp — "Ignis (Crimson Brake)" — Wrath
//   Midnight Drift-Garage Biker Ghost: Flaming High Ponytail, Glowing Red STOP
//   Eyepatch, Half-Off Leather Jacket w/ Floating Burning Right Sleeve, Hazard
//   Caution Tape Scarf, Snapped Brake Cable & Orbiting Tail-Light Glass Shards
// =============================================================================

#include "app/characters/sin_ghost_common.hpp"

namespace gp::app::sin_wrath {

struct WrathCustomParams {
    float flame_intensity{1.00f};   // Ponytail & floating-sleeve flame arcs + embers [0.00 .. 2.00]
    float shard_orbit_scale{1.00f}; // Orbiting shattered red car tail-light shards [0.00 .. 2.00]
    float eyepatch_glow{1.00f};     // Glowing neon-red STOP eyepatch sign [0.00 .. 2.00]
    float ponytail_length{1.00f};   // Wild sweeping fiery crimson ponytail [0.50 .. 1.80]
    float jacket_drape{1.00f};      // Half-off studded biker jacket & floating sleeve [0.00 .. 1.50]
};

[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe(
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.face_variant = variant;
    r.starlight_eyes = true;
    r.fierce_grin = true;
    r.skin_color  = {0.960f, 0.902f, 0.910f, 1.0f}; // Pale moonlit skin
    r.hair_root   = {0.720f, 0.085f, 0.115f, 1.0f}; // Fiery crimson-red
    r.hair_tip    = {1.000f, 0.420f, 0.100f, 1.0f}; // Glowing orange-red tips
    r.iris_top    = {0.500f, 0.030f, 0.055f};       // Deep furnace crimson
    r.iris_mid    = {0.980f, 0.120f, 0.160f};       // Intense glowing crimson
    r.iris_glow   = {1.000f, 0.680f, 0.280f};       // Fiery ember highlight
    r.brow_color  = {0.420f, 0.060f, 0.080f};
    r.blush_color = {0.940f, 0.360f, 0.420f};
    r.lip_color   = {0.620f, 0.100f, 0.140f};
    return r;
}

namespace detail {

using namespace sin_ghost;

inline constexpr Vec4 kSkin{0.960f, 0.902f, 0.910f, 1.0f};
inline constexpr Vec4 kLeather{0.072f, 0.068f, 0.084f, 1.0f};
inline constexpr Vec4 kLeatherHi{0.138f, 0.125f, 0.148f, 1.0f};
inline constexpr Vec4 kTankCrimson{0.440f, 0.052f, 0.088f, 1.0f};
inline constexpr Vec4 kStopRed{1.000f, 0.100f, 0.140f, 1.0f};
inline constexpr Vec4 kFlameCore{1.000f, 0.680f, 0.180f, 0.88f};
inline constexpr Vec4 kFlameEdge{1.000f, 0.160f, 0.120f, 0.72f};
inline constexpr Vec4 kChrome{0.840f, 0.870f, 0.920f, 1.0f};
inline constexpr Vec4 kHazardRed{0.960f, 0.140f, 0.160f, 1.0f};
inline constexpr Vec4 kHairRoot{0.720f, 0.085f, 0.115f, 1.0f};
inline constexpr Vec4 kHairTip{1.000f, 0.380f, 0.100f, 1.0f};

// 1. Torn Cropped Tank Top + Half-Off Studded Biker Jacket + Armored Biker Pants + Hazard Scarf & Brake Cable
inline void append_biker_outfit_and_scarf(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const std::array<ArmChain, 2>& arms, const WrathCustomParams& cp)
{
    const float jd = clamp_val(cp.jacket_drape, 0.0f, 1.50f);
    const float fi = clamp_val(cp.flame_intensity, 0.0f, 2.00f);

    // 1a. Torn Dark-Crimson Cropped Tank Top (y in [1.055 .. 1.320], jagged lower tear!)
    {
        static constexpr int kU = 40;
        static constexpr int kV = 12;
        std::vector<Vec3> TP(static_cast<std::size_t>((kU + 1) * (kV + 1)));
        std::vector<Vec3> TN(TP.size());
        auto tat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kV);
            for (int iu = 0; iu <= kU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kU));
                const float tear = 0.022f * std::sin(th * 6.0f + 0.5f) * (1.0f - vt);
                const float y = lerp_f(1.062f + tear, 1.318f, vt);
                TP[tat(iu, iv)] = sample_torso_pt(th, y, 0.0052f, gp);
            }
        }
        for (int iv = 0; iv <= kV; ++iv) {
            for (int iu = 0; iu <= kU; ++iu) {
                const int ium = (iu + kU - 1) % kU, iup = (iu + 1) % kU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kV, iv + 1);
                const Vec3 du = normalize_safe(TP[tat(iup, iv)] - TP[tat(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(TP[tat(iu, ivp)] - TP[tat(iu, ivm)], {0.0f, 1.0f, 0.0f});
                TN[tat(iu, iv)] = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
            }
        }
        for (int iv = 0; iv < kV; ++iv) {
            for (int iu = 0; iu < kU; ++iu) {
                const float th = -kPi + kTwoPi * ((static_cast<float>(iu) + 0.5f) / static_cast<float>(kU));
                const float ath = std::fabs(th);
                if (iv >= kV - 3 && ath > 0.72f && ath < 2.25f) continue; // Tank armholes
                if (iv == kV - 1 && ath < 0.35f) continue; // Scoop neck
                const Vec4 col = (iv == 0) ? kLeather : kTankCrimson;
                const uint32_t b = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({TP[tat(iu, iv)],         TN[tat(iu, iv)],         col, {kChSatin, 0.38f}});
                m.vertices.push_back({TP[tat(iu + 1, iv)],     TN[tat(iu + 1, iv)],     col, {kChSatin, 0.38f}});
                m.vertices.push_back({TP[tat(iu + 1, iv + 1)], TN[tat(iu + 1, iv + 1)], col, {kChSatin, 0.38f}});
                m.vertices.push_back({TP[tat(iu, iv + 1)],     TN[tat(iu, iv + 1)],     col, {kChSatin, 0.38f}});
                m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
                m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
            }
        }
        // Subtle glowing ember scar-lines on bare right shoulder/upper arm
        if (fi > 0.05f) {
            const auto& rch = arms[1];
            std::vector<Vec3> sc1, sc2;
            for (int r = 1; r <= 7; r += 2) {
                sc1.push_back(rch.centers[r] + rch.fu[r] * (rch.rads[r] + 0.0026f));
                sc2.push_back(rch.centers[r] + normalize_safe(rch.fu[r] * 0.7f + rch.fv[r] * 0.7f, rch.fu[r]) * (rch.rads[r] + 0.0026f));
            }
            append_tube(sheer, sc1, std::vector<float>(sc1.size(), 0.0024f * std::sqrt(fi)), 5, kFlameCore, kFlameEdge, {kChTulle, 0.96f});
            append_tube(sheer, sc2, std::vector<float>(sc2.size(), 0.0018f * std::sqrt(fi)), 5, kFlameEdge, kFlameCore, {kChTulle, 0.96f});
        }
    }

    // 1b. Half-Off Black-and-Crimson Studded Leather Biker Jacket + Floating Burning Right Sleeve (`jacket_drape`)!
    if (jd > 0.04f) {
        static constexpr int kJU = 30;
        static constexpr int kJV = 12;
        std::vector<Vec3> JP(static_cast<std::size_t>((kJU + 1) * (kJV + 1)));
        auto jat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kJU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kJV; ++iv) {
            const float vt = static_cast<float>(iv) / static_cast<float>(kJV); // 0=waist hem, 1=upper collar
            for (int iu = 0; iu <= kJU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kJU);
                // Open front biker lapels: wraps left chest -> back -> drooping half-off right shoulder!
                const float th = lerp_f(-0.42f, -kTwoPi + 0.68f, u);
                // Right side (sin(th) > 0) drops off shoulder dramatically!
                const float right_w = bunny_sdf::smoothstep_f(-0.1f, 0.75f, std::sin(th));
                const float y_hi_loc = lerp_f(1.345f, 1.195f - 0.035f * jd, right_w);
                const float y_lo_loc = lerp_f(0.995f, 0.945f, right_w);
                const float y = lerp_f(y_lo_loc, y_hi_loc, vt);
                const float off = 0.018f + 0.012f * jd * (1.0f - 0.4f * vt);
                JP[jat(iu, iv)] = sample_torso_pt(th, y, off, gp);
            }
        }
        for (int iv = 0; iv < kJV; ++iv) {
            for (int iu = 0; iu < kJU; ++iu) {
                const bool crimson_trim = (iu == 0 || iu == kJU - 1 || iv == 0);
                const Vec4 jc = crimson_trim ? kStopRed : ((iv >= kJV - 2) ? kLeatherHi : kLeather);
                const Vec2 juv = crimson_trim ? Vec2{kChSatin, 0.82f} : Vec2{2.95f, 0.60f};
                append_quad_2sided(m, JP[jat(iu, iv)], JP[jat(iu + 1, iv)],
                                   JP[jat(iu + 1, iv + 1)], JP[jat(iu, iv + 1)], jc, juv);
            }
        }
        // Chrome biker studs along lapel edges
        const std::size_t sst = m.vertices.size();
        for (int iv = 2; iv <= kJV - 1; iv += 2) {
            m.add_ellipsoid(JP[jat(1, iv)] + Vec3{0.0f, 0.0f, 0.008f}, {0.0055f, 0.0055f, 0.0055f}, 4, 6, kChrome);
            m.add_ellipsoid(JP[jat(kJU - 1, iv)] + Vec3{0.0f, 0.0f, 0.008f}, {0.0055f, 0.0055f, 0.0055f}, 4, 6, kChrome);
        }
        for (std::size_t i = sst; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChMetal, 0.94f};

        // Worn Left Biker Leather Sleeve (on arms[0]) + Fingerless Left Biker Glove!
        {
            const auto& lch = arms[0];
            static constexpr int kSS = 14;
            const uint32_t b0 = static_cast<uint32_t>(m.vertices.size());
            for (int r = 1; r <= ArmChain::kRings - 2; ++r) {
                const float sr = lch.rads[r] + 0.011f;
                const Vec4 sc = (r == ArmChain::kRings - 2) ? kStopRed : kLeather;
                for (int s = 0; s <= kSS; ++s) {
                    const float a = kTwoPi * (static_cast<float>(s) / static_cast<float>(kSS));
                    const Vec3 nrm = normalize_safe(lch.fu[r] * std::cos(a) + lch.fv[r] * std::sin(a), lch.fu[r]);
                    m.vertices.push_back({lch.centers[r] + nrm * sr, nrm, sc, {2.95f, 0.55f}});
                }
            }
            const uint32_t st = static_cast<uint32_t>(kSS + 1);
            const int nr = ArmChain::kRings - 3;
            for (int r = 0; r < nr; ++r) {
                for (int s = 0; s < kSS; ++s) {
                    const uint32_t a = b0 + static_cast<uint32_t>(r) * st + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + st, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                }
            }
            // Fingerless biker glove on left palm
            const Vec3 lw = lch.centers[ArmChain::kRings];
            const Vec3 ld = normalize_safe(lch.centers[ArmChain::kRings] - lch.centers[ArmChain::kRings - 2], {0.0f, -1.0f, 0.0f});
            const std::size_t sg = m.vertices.size();
            m.add_tapered_limb(lw, lw + ld * 0.056f, 0.020f, 0.023f, 10, kLeather, true);
            bunny_sdf::tag_accessory_range(m, sg, 0.78f);
        }

        // Eerie EMPTY RIGHT JACKET SLEEVE Floating in Mid-Air Behind/Beside Her Right Side Wreathed in Fire!
        {
            const Vec3 s0{0.195f, 1.155f, -0.095f};
            const Vec3 s1{0.315f * jd, 1.075f, -0.175f};
            const Vec3 s2{0.425f * jd, 1.025f, -0.125f};
            const Vec3 s3{0.495f * jd, 1.085f, -0.045f};
            std::vector<Vec3> fpts;
            std::vector<float> frads;
            for (int i = 0; i <= 14; ++i) {
                const float t = static_cast<float>(i) / 14.0f;
                fpts.push_back(bunny_head::eval_cubic_bezier(s0, s1, s2, s3, t));
                frads.push_back(lerp_f(0.044f, 0.026f, t));
            }
            append_tube(m, fpts, frads, 10, kLeather, kLeatherHi, {2.95f, 0.58f}, true, false);
            append_ring(m, s3, normalize_safe(s3 - s2, {1.0f, 0.0f, 0.0f}), 0.028f, 0.005f, 12, 6, kStopRed, {kChSatin, 0.85f});
            // Translucent red fire wisps wreathing the floating empty jacket sleeve (`CHANNEL F2`)!
            if (fi > 0.04f) {
                for (int wi = 0; wi < 3; ++wi) {
                    const float a0 = static_cast<float>(wi) * 2.1f;
                    std::vector<Vec3> flpts;
                    std::vector<float> flr;
                    for (int k = 0; k <= 10; ++k) {
                        const float t = static_cast<float>(k) / 10.0f;
                        const Vec3 bp = bunny_head::eval_cubic_bezier(s0, s1, s2, s3, t);
                        const float a = a0 + t * 5.2f;
                        const float r = 0.046f + 0.025f * fi * t;
                        flpts.push_back(bp + Vec3{std::cos(a) * r * 0.4f, std::sin(a) * r + 0.055f * fi * t, std::cos(a) * r});
                        flr.push_back(lerp_f(0.014f, 0.003f, t) * std::sqrt(fi));
                    }
                    append_tube(sheer, flpts, flr, 6, kFlameEdge, kFlameCore, {kChTulle, 0.96f});
                }
            }
        }
    }

    // 1c. Glowing Red-and-Black Hazard Caution Tape + Snapped Metallic Brake Cable Scarf!
    {
        // Hazard caution tape coiled around neck + twin fluttering ends!
        std::vector<Vec3> tape_loop;
        for (int i = 0; i <= 28; ++i) {
            const float th = -kPi + kTwoPi * (static_cast<float>(i) / 28.0f);
            tape_loop.push_back(sample_torso_pt(th, 1.372f + 0.012f * std::sin(th * 2.0f), 0.014f, gp));
        }
        append_tube(m, tape_loop, std::vector<float>(tape_loop.size(), 0.011f), 6, kHazardRed, kLeather, {kChSatin, 0.80f}, false, false);
        // Fluttering hazard caution tape streamers drifting off left chest/back
        for (int si = 0; si < 2; ++si) {
            const float sgn = (si == 0) ? -1.0f : 1.0f;
            const Vec3 p0 = sample_torso_pt(sgn * 0.35f, 1.355f, 0.018f, gp);
            const Vec3 p1 = p0 + Vec3{sgn * 0.06f, -0.14f, 0.06f - 0.14f * static_cast<float>(si)};
            const Vec3 p2 = p1 + Vec3{sgn * 0.14f, -0.18f, 0.05f - 0.18f * static_cast<float>(si)};
            for (int k = 0; k < 8; ++k) {
                const float t0 = static_cast<float>(k) / 8.0f;
                const float t1 = static_cast<float>(k + 1) / 8.0f;
                const Vec3 a = bunny_head::eval_cubic_bezier(p0, lerp_v3(p0, p1, 0.5f), p1, p2, t0);
                const Vec3 b = bunny_head::eval_cubic_bezier(p0, lerp_v3(p0, p1, 0.5f), p1, p2, t1);
                const Vec3 w{0.015f, 0.0f, 0.008f};
                const Vec4 stripe = (k % 2 == 0) ? kHazardRed : kLeather;
                append_quad_2sided(m, a - w, a + w, b + w, b - w, stripe, {kChSatin, 0.85f});
            }
        }
        // Snapped metallic braided brake cable draped over shoulders with frayed wire tip!
        std::vector<Vec3> cable;
        for (int i = 0; i <= 18; ++i) {
            const float t = static_cast<float>(i) / 18.0f;
            const float th = lerp_f(-0.8f, 2.2f, t);
            const float y = lerp_f(1.365f, 1.145f, t * t);
            cable.push_back(sample_torso_pt(th, y, 0.022f, gp));
        }
        append_tube(m, cable, std::vector<float>(cable.size(), 0.0042f), 6, kChrome, kChrome, {kChMetal, 0.95f});
    }

    // 1d. Fitted Black-and-Crimson Armored Biker Pants + Silver Waist Chains + Knee Guards + Combat Boots!
    {
        // Pelvis/hips biker pants shell (y in [0.76 .. 0.96])
        static constexpr int kPU = 36;
        static constexpr int kPV = 8;
        std::vector<Vec3> PP(static_cast<std::size_t>((kPU + 1) * (kPV + 1)));
        std::vector<Vec3> PN(PP.size());
        auto pat = [](int iu, int iv) noexcept -> std::size_t {
            return static_cast<std::size_t>(iv) * static_cast<std::size_t>(kPU + 1) + static_cast<std::size_t>(iu);
        };
        for (int iv = 0; iv <= kPV; ++iv) {
            const float y = lerp_f(0.775f, 0.965f, static_cast<float>(iv) / static_cast<float>(kPV));
            for (int iu = 0; iu <= kPU; ++iu) {
                const float th = -kPi + kTwoPi * (static_cast<float>(iu) / static_cast<float>(kPU));
                PP[pat(iu, iv)] = sample_torso_pt(th, y, 0.0052f, gp);
            }
        }
        for (int iv = 0; iv <= kPV; ++iv) {
            for (int iu = 0; iu <= kPU; ++iu) {
                const int ium = (iu + kPU - 1) % kPU, iup = (iu + 1) % kPU;
                const int ivm = std::max(0, iv - 1), ivp = std::min(kPV, iv + 1);
                const Vec3 du = normalize_safe(PP[pat(iup, iv)] - PP[pat(ium, iv)], {1.0f, 0.0f, 0.0f});
                const Vec3 dv = normalize_safe(PP[pat(iu, ivp)] - PP[pat(iu, ivm)], {0.0f, 1.0f, 0.0f});
                PN[pat(iu, iv)] = normalize_safe(cross(dv, du), {0.0f, 0.0f, 1.0f});
            }
        }
        for (int iv = 0; iv < kPV; ++iv) {
            const Vec4 pc = (iv == kPV - 1) ? kStopRed : kLeather;
            for (int iu = 0; iu < kPU; ++iu) {
                const uint32_t b = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({PP[pat(iu, iv)],         PN[pat(iu, iv)],         pc, {2.95f, 0.50f}});
                m.vertices.push_back({PP[pat(iu + 1, iv)],     PN[pat(iu + 1, iv)],     pc, {2.95f, 0.50f}});
                m.vertices.push_back({PP[pat(iu + 1, iv + 1)], PN[pat(iu + 1, iv + 1)], pc, {2.95f, 0.50f}});
                m.vertices.push_back({PP[pat(iu, iv + 1)],     PN[pat(iu, iv + 1)],     pc, {2.95f, 0.50f}});
                m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
                m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
            }
        }
        // Fitted biker pant legs + crimson armored knee guards + silver hip chain
        append_sculpted_stockings(m, gp, 0.02f, 0.02f, 0.90f, kLeather, 1.00f, kStopRed, kChrome, false);
        std::vector<Vec3> chain;
        for (int i = 0; i <= 14; ++i) {
            const float t = static_cast<float>(i) / 14.0f;
            const float th = lerp_f(-0.45f, -2.35f, t);
            const float y = 0.935f - 0.075f * std::sin(t * kPi);
            chain.push_back(sample_torso_pt(th, y, 0.014f, gp));
        }
        append_tube(m, chain, std::vector<float>(chain.size(), 0.0040f), 6, kChrome, kChrome, {kChMetal, 0.95f});

        // Sculpted crimson-and-black knee guards + heavy buckled combat boots (y = 0.0 m)
        const std::size_t sb = m.vertices.size();
        for (int side = 0; side < 2; ++side) {
            const bool is_right = (side == 1);
            Vec3 kc{}; float krx = 0.05f, krz = 0.05f;
            bunny_sdf::sample_leg_spline(is_right, 0.48f, kc, krx, krz, gp);
            m.add_ellipsoid(kc + Vec3{0.0f, 0.0f, krz + 0.006f}, {0.038f, 0.048f, 0.018f}, 6, 8, kStopRed);
            m.add_ellipsoid(kc + Vec3{0.0f, 0.0f, krz + 0.012f}, {0.024f, 0.028f, 0.012f}, 5, 7, kLeather);

            Vec3 ac{}; float arx = 0.03f, arz = 0.03f;
            bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
            const float yaw = is_right ? 0.12f : -0.10f;
            const float cy = std::cos(yaw), sy = std::sin(yaw);
            auto tf = [&](Vec3 l) noexcept -> Vec3 {
                return {ac.x + l.x * cy + l.z * sy, l.y, ac.z - l.x * sy + l.z * cy};
            };
            // Heavy lugged combat boot sole + mid-calf laced shaft + silver buckles
            m.add_box(tf({0.0f, 0.018f, 0.038f}), {0.076f, 0.036f, 0.205f}, kLeather);
            m.add_box(tf({0.0f, 0.005f, 0.038f}), {0.080f, 0.010f, 0.210f}, kStopRed);
            m.add_tapered_limb(tf({0.0f, 0.036f, -0.006f}), tf({0.0f, 0.210f, -0.008f}),
                               arx + 0.013f, arx + 0.018f, 14, kLeather, true);
            m.add_tapered_limb(tf({0.0f, 0.056f, 0.014f}), tf({0.0f, 0.038f, 0.116f}),
                               0.039f, 0.031f, 12, kLeatherHi, true);
            for (float by : {0.115f, 0.165f, 0.200f}) {
                m.add_tapered_limb(tf({0.0f, by, -0.006f}), tf({0.0f, by + 0.014f, -0.006f}),
                                   arx + 0.019f, arx + 0.019f, 14, kStopRed, true);
                m.add_box(tf({is_right ? 0.044f : -0.044f, by + 0.007f, 0.006f}), {0.010f, 0.016f, 0.018f}, kChrome);
            }
        }
        bunny_sdf::tag_accessory_range(m, sb, 0.72f);
    }
}

// 2. Head + Glowing Red Neon `STOP` Eyepatch + Fiery High Ponytail Dissolving into Flame Arcs!
inline void append_head_eyepatch_and_flaming_ponytail(
    MeshData& m, MeshData& sheer, const bunny_sdf::CharacterGeomParams& gp,
    const WrathCustomParams& cp, bunny_head::AnimeFaceVariant fv)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::append_sculpted_anime_head(m, head_c, face_recipe(fv));
    append_hair_crown_dome(m, head_c, kHairRoot, kHairTip, 0.112f, 0.112f, 0.116f);

    // 2a. Sleek Dark Right Eyepatch Displaying a Glowing Red Neon `STOP` Sign (`eyepatch_glow`)!
    {
        const float eg = clamp_val(cp.eyepatch_glow, 0.0f, 2.00f);
        // Right eye patch position (character's right eye = -X in local head frame!)
        const Vec3 ep_c{head_c.x - 0.036f, head_c.y - 0.004f, head_c.z + 0.094f};
        const std::size_t sep = m.vertices.size();
        // Sleek dark eyepatch shield + diagonal head strap
        m.add_ellipsoid(ep_c, {0.029f, 0.024f, 0.011f}, 6, 10, kLeather, 0.0f, -0.28f, 0.08f);
        bunny_sdf::tag_accessory_range(m, sep, 0.70f);
        std::vector<Vec3> strap;
        for (int i = 0; i <= 18; ++i) {
            const float t = static_cast<float>(i) / 18.0f;
            const float a = lerp_f(-0.36f, kTwoPi - 0.36f, t);
            const float y = head_c.y + lerp_f(-0.004f, 0.045f, std::sin(t * kPi));
            strap.push_back({head_c.x + std::sin(a) * 0.104f, y, head_c.z + std::cos(a) * 0.106f});
        }
        append_tube(m, strap, std::vector<float>(strap.size(), 0.0042f), 5, kLeather, kLeather, {0.0f, 0.65f}, false, false);

        // Glowing Red Neon Octagonal `STOP` Sign on Eyepatch (`CHANNEL F2`)!
        if (eg > 0.04f) {
            const Vec3 sc = ep_c + Vec3{-0.004f, 0.0f, 0.010f};
            const Vec3 norm = normalize_safe({-0.32f, 0.0f, 0.95f}, {0.0f, 0.0f, 1.0f});
            const float sr = 0.018f * clamp_val(0.75f + 0.25f * eg, 0.6f, 1.4f);
            const Vec4 neon_r{1.00f, 0.12f, 0.16f, clamp_val(0.65f + 0.28f * eg, 0.3f, 0.98f)};
            const Vec4 neon_w{1.00f, 0.92f, 0.92f, clamp_val(0.72f + 0.22f * eg, 0.4f, 0.98f)};
            // Octagonal STOP border ring + bold horizontal STOP bar emblem
            append_ring(sheer, sc, norm, sr, 0.0026f * std::sqrt(eg), 8, 5, neon_r, {kChTulle, 0.98f});
            append_tube(sheer, {sc + Vec3{-sr * 0.62f, 0.0f, 0.003f}, sc + Vec3{sr * 0.62f, 0.0f, 0.003f}},
                        {0.0032f, 0.0032f}, 5, neon_w, neon_w, {kChTulle, 0.98f});
        }
    }

    // 2b. Fierce Layered Crimson Bangs + Wild Sweeping High Ponytail Dissolving into Flame Arcs!
    {
        struct Bang { Vec3 p0, p1, p2, p3; float wr, wm, wt, th; };
        const Bang bangs[8] = {
            {{ 0.008f, 1.662f, 0.036f}, { 0.016f, 1.644f, 0.098f}, { 0.010f, 1.592f, 0.116f}, {-0.004f, 1.538f, 0.113f}, 0.015f, 0.013f, 0.0016f, 0.0048f},
            {{-0.018f, 1.660f, 0.034f}, {-0.030f, 1.640f, 0.096f}, {-0.032f, 1.590f, 0.114f}, {-0.022f, 1.542f, 0.110f}, 0.016f, 0.014f, 0.0018f, 0.0050f},
            {{ 0.036f, 1.656f, 0.030f}, { 0.054f, 1.632f, 0.090f}, { 0.056f, 1.584f, 0.108f}, { 0.044f, 1.538f, 0.106f}, 0.018f, 0.016f, 0.0020f, 0.0052f},
            {{-0.046f, 1.654f, 0.026f}, {-0.066f, 1.628f, 0.086f}, {-0.072f, 1.576f, 0.104f}, {-0.062f, 1.525f, 0.102f}, 0.019f, 0.017f, 0.0022f, 0.0052f},
            {{ 0.070f, 1.640f, 0.016f}, { 0.098f, 1.594f, 0.068f}, { 0.105f, 1.515f, 0.084f}, { 0.092f, 1.445f, 0.080f}, 0.021f, 0.019f, 0.0025f, 0.0056f},
            {{-0.070f, 1.640f, 0.016f}, {-0.098f, 1.594f, 0.068f}, {-0.105f, 1.515f, 0.084f}, {-0.092f, 1.445f, 0.080f}, 0.021f, 0.019f, 0.0025f, 0.0056f},
            {{ 0.022f, 1.668f, 0.024f}, { 0.040f, 1.690f, 0.010f}, { 0.072f, 1.685f, -0.020f}, { 0.095f, 1.658f, -0.045f}, 0.012f, 0.010f, 0.0014f, 0.0042f},
            {{-0.026f, 1.668f, 0.022f}, {-0.046f, 1.692f, 0.006f}, {-0.076f, 1.682f, -0.024f}, {-0.098f, 1.652f, -0.048f}, 0.012f, 0.010f, 0.0014f, 0.0042f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.p2.x * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool bt = (fv == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.p2.x) < 0.085f);
            bunny_head::add_hair_ribbon(m,
                {hx + b.p0.x, b.p0.y, hz + b.p0.z}, {hx + b.p1.x, b.p1.y, hz + b.p1.z},
                {hx + b.p2.x, b.p2.y, hz + b.p2.z}, {hx + b.p3.x, b.p3.y, hz + b.p3.z},
                out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, bt);
        }

        // Wild Sweeping High Ponytail (`ponytail_length`) tied w/ chrome brake-clamp cuff!
        const float pl = clamp_val(cp.ponytail_length, 0.50f, 1.80f);
        const float fi = clamp_val(cp.flame_intensity, 0.0f, 2.00f);
        const Vec3 tie{hx + 0.015f, 1.648f, hz - 0.088f};
        append_ring(m, tie, {0.1f, 0.35f, -0.92f}, 0.030f, 0.0085f, 14, 6, kChrome, {kChMetal, 0.94f});
        for (int ci = 0; ci < 6; ++ci) {
            const float f = (static_cast<float>(ci) - 2.5f) * 0.24f;
            const Vec3 p0 = tie;
            const Vec3 p1 = tie + Vec3{f * 0.14f - 0.03f,  0.12f * pl, -0.14f * pl};
            const Vec3 p2 = tie + Vec3{f * 0.28f - 0.10f, -0.14f * pl, -0.26f * pl};
            const Vec3 p3 = tie + Vec3{f * 0.32f - 0.16f, -0.58f * pl, -0.20f * pl};
            bunny_head::add_hair_ribbon(m, p0, p1, p2, p3,
                normalize_safe({f * 0.6f, 0.25f, -0.92f}, {0.0f, 0.0f, -1.0f}),
                0.028f, 0.038f, 0.006f, 0.010f, 16, kHairRoot, kHairTip);

            // Glowing orange-red flame arcs & drifting embers streaming off ponytail tips (`CHANNEL F2`)!
            if (fi > 0.04f) {
                const Vec3 fl1 = p3 + Vec3{f * 0.08f, -0.09f * fi, -0.05f * fi};
                const Vec3 fl2 = fl1 + Vec3{f * 0.12f + 0.03f * ((ci % 2) ? 1.0f : -1.0f), 0.10f * fi, -0.06f * fi};
                append_tube(sheer, {p3 + Vec3{0.0f, 0.05f, 0.0f}, fl1, fl2},
                            {0.018f * std::sqrt(fi), 0.011f * std::sqrt(fi), 0.002f}, 6,
                            kFlameEdge, kFlameCore, {kChTulle, 0.96f});
                append_diamond_shard(sheer, fl2 + Vec3{0.0f, 0.04f * fi, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
                                     0.018f * fi, 0.008f * fi, 0.006f * fi, kFlameCore, kFlameEdge, {kChTulle, 0.98f});
            }
        }
    }
}

// 3. Swirling Ring of Shattered Red Car Tail-Light Glass Shards & Flame Ribbons (`shard_orbit_scale`)!
inline void append_taillight_shard_vortex(
    MeshData& sheer, const WrathCustomParams& cp)
{
    const float so = clamp_val(cp.shard_orbit_scale, 0.0f, 2.00f);
    const float fi = clamp_val(cp.flame_intensity, 0.0f, 2.00f);
    if (so < 0.03f) return;

    const Vec4 glass_red{1.00f, 0.08f, 0.14f, 0.84f};
    const Vec4 glass_hot{1.00f, 0.56f, 0.18f, 0.90f};
    static constexpr int kShards = 18;
    for (int si = 0; si < kShards; ++si) {
        const float u = static_cast<float>(si) / static_cast<float>(kShards);
        const float ang = u * kTwoPi * 1.5f;
        const float r = (0.32f + 0.14f * std::sin(u * kPi)) * clamp_val(0.65f + 0.35f * so, 0.4f, 1.6f);
        const float y = lerp_f(0.32f, 1.18f, u) + 0.04f * std::sin(ang * 2.0f);
        const Vec3 c{std::sin(ang) * r, y, std::cos(ang) * r};
        const Vec3 ua = normalize_safe({std::cos(ang) * 0.55f, 0.72f, -std::sin(ang) * 0.55f}, {0.0f, 1.0f, 0.0f});
        const Vec3 ra = normalize_safe({std::sin(ang), 0.15f, std::cos(ang)}, {1.0f, 0.0f, 0.0f});
        const float sz = (0.026f + 0.015f * static_cast<float>(si % 3)) * std::sqrt(so);
        append_diamond_shard(sheer, c, ua, ra, sz * 1.45f, sz * 0.65f, sz * 0.18f,
                             (si % 3 == 0) ? glass_hot : glass_red, glass_red, {kChTulle, 0.96f});
    }
    if (fi > 0.05f) {
        for (int wi = 0; wi < 2; ++wi) {
            const float a0 = static_cast<float>(wi) * kPi;
            static constexpr int kMS = 18;
            const uint32_t mb = static_cast<uint32_t>(sheer.vertices.size());
            for (int i = 0; i <= kMS; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(kMS);
                const float a = a0 + t * kTwoPi * 1.15f;
                const float env = std::fmax(0.0f, std::sin(t * kPi));
                const float r = (0.34f + 0.10f * env) * clamp_val(0.65f + 0.35f * so, 0.4f, 1.6f);
                const float y = lerp_f(0.26f, 1.16f, t);
                const float hw = 0.028f * env * std::sqrt(fi);
                const Vec3 c{std::sin(a) * r, y, std::cos(a) * r};
                const Vec3 n = normalize_safe({std::sin(a), 0.2f, std::cos(a)}, {0.0f, 0.0f, 1.0f});
                const Vec4 fc = mix_v4(kFlameEdge, kFlameCore, env);
                const Vec4 fc_a{fc.x, fc.y, fc.z, clamp_val(0.54f * env * std::fmin(fi, 1.5f), 0.03f, 0.72f)};
                sheer.vertices.push_back({c - Vec3{0.0f, hw, 0.0f}, n, fc_a, {kChTulle, 0.95f}});
                sheer.vertices.push_back({c + Vec3{0.0f, hw, 0.0f}, n, fc_a, {kChTulle, 0.95f}});
            }
            for (int i = 0; i < kMS; ++i) {
                const uint32_t a = mb + static_cast<uint32_t>(i * 2);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 2u); sheer.indices.push_back(a + 3u);
                sheer.indices.push_back(a + 0u); sheer.indices.push_back(a + 3u); sheer.indices.push_back(a + 1u);
            }
        }
    }
}

} // namespace detail

[[nodiscard]] inline MeshData build_sin_wrath_ignis(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    WrathCustomParams cp{};
    cp.flame_intensity   = ctx.custom_param("flame_intensity",   1.00f);
    cp.shard_orbit_scale = ctx.custom_param("shard_orbit_scale", 1.00f);
    cp.eyepatch_glow     = ctx.custom_param("eyepatch_glow",     1.00f);
    cp.ponytail_length   = ctx.custom_param("ponytail_length",   1.00f);
    cp.jacket_drape      = ctx.custom_param("jacket_drape",      1.00f);

    const MeshData base = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base;
    const std::size_t skin_end = prepare_ghost_base_body(m, kSkin, true);

    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders col{};
        col.set_band_clearance("tank_rim",  0.0042f);
        col.set_band_clearance("belt_waist", 0.0045f);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &col);
    }

    // Confident street-racer arm stance (left hand poised slightly forward, right arm relaxed & bare!)
    ArmSpec aspec{};
    aspec.k_l[3] = {-0.222f, 1.110f, 0.014f};
    aspec.k_l[4] = {-0.214f, 1.030f, 0.048f};
    aspec.k_l[5] = {-0.194f, 0.955f, 0.075f};
    aspec.k_r[3] = { 0.220f, 1.104f, 0.004f};
    aspec.k_r[4] = { 0.216f, 1.018f, 0.032f};
    aspec.k_r[5] = { 0.204f, 0.942f, 0.056f};
    aspec.nail_color = kStopRed;
    const auto arms = append_curved_arms_and_hands(m, gp, kSkin, aspec);

    MeshData sheer{};
    append_biker_outfit_and_scarf(m, sheer, gp, arms, cp);
    append_taillight_shard_vortex(sheer, cp);

    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
        bunny_sdf::apply_vertical_rig_to_range(sheer, 0u, sheer.vertices.size(), rig);
    }

    const std::size_t head_start = m.vertices.size();
    const std::size_t sheer_head_start = sheer.vertices.size();
    const bunny_head::AnimeFaceVariant fv = (ctx.face_variant_override == 0)
        ? bunny_head::AnimeFaceVariant::ClassicAnime
        : bunny_head::AnimeFaceVariant::NextGenAnime;
    append_head_eyepatch_and_flaming_ponytail(m, sheer, gp, cp, fv);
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

} // namespace gp::app::sin_wrath
