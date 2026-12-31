#pragma once
// =============================================================================
// src/app/bunny_head_hair.hpp — Anime Head, Procedural 256x256 2D Face Texture,
//   Bezier Flat Hair Ribbons, Flowing High Ponytail & Smooth Curved Bunny Ears
//   (v0.1.12 Part 2 — Modular & Reuse-Ready for Multi-Cosplayer Themes!)
// =============================================================================
// 1. State Invariants:
//    - Generates a crisp, 2x2-supersampled 256x256 RGBA8 procedural anime face
//      texture purely in C++ memory at startup (zero external image files):
//      blue-violet gradient irises, thick curved upper eyelashes, dual white
//      specular highlights, silver-lavender brows, warm rose cheek blush,
//      subtle nose accent, and cute small smile — ZERO protruding eyeball spheres.
//    - Sculpted anime head silhouette features a softly tapered anime chin,
//      gentle cheeks, subtle nose ridge, and UV-mapped front face hemisphere
//      encoded on negative `uv.x = -1.0f - u` for single-draw-call `prog_bunny_`.
//    - Supports 90/10 face roll (`BunnyFaceStyle::ProceduralAnime` vs
//      `BunnyFaceStyle::LegacyClassic`) and 50/50 smooth Bezier ear pose
//      (`BunnyEarPose::Upright` vs `BunnyEarPose::Drooped` with ZERO bulky hinge ball).
//    - All hair locks (layered front bangs, cheek-framing side locks, and
//      11-strand flowing high ponytail) are curved, flat, tapered lenticular
//      cubic-Bezier ribbons tagged `uv = {2.0f, t}` for anisotropic hair sheen.
// 2. Ownership & Boundaries:
//    - Pure geometry & CPU RGBA rasterizer header (zero SDL/GL/audio deps);
//      directly exercised by headless C++23 unit tests in `tests/test_core.cpp`.
// 3. Concurrency & Performance Contract:
//    - Face texture rasterization (256x256, 2x2 SSAA) takes < 4 ms once at
//      startup; head/hair/ear geometry adds ~5.5k tris in < 1 ms.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use protruding sphere eyeballs on ProceduralAnime face mode.
//    - NEVER use a spherical hinge ball on the drooped bunny ear.
//    - NEVER let the flowing ponytail clip through the white bunny tail.
// =============================================================================

#include "app/bunny_sdf_body.hpp"
#include "app/skin_compression.hpp"
#include "core/exterior_venue.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app {

namespace bunny_head {

struct ProceduralFaceImage {
    uint32_t width{256u};
    uint32_t height{256u};
    std::vector<uint8_t> pixels; // width * height * 4 RGBA8 (row 0 = bottom / v = 0)
};

// Selectable anime head & face craft generation (ClassicAnime = bit-exact v0.1.14.5 baseline;
// NextGenAnime = balanced sculpted jaw/cheeks, ellipsoid normal blending, alluring upturned eyes & lips)
enum class AnimeFaceVariant : uint8_t {
    ClassicAnime = 0,
    NextGenAnime = 1
};

// Reusable Character Head & Hair Recipe (swap colors/styles cleanly for future Comic-Con cosplayers!)
struct BunnyHeadRecipe {
    BunnyFaceStyle face_style{BunnyFaceStyle::ProceduralAnime};
    AnimeFaceVariant face_variant{AnimeFaceVariant::ClassicAnime};
    BunnyEarPose ear_pose{BunnyEarPose::Upright};
    bool starlight_eyes{false};
    bool knowing_smile{false};
    bool right_eye_mole{false}; // Tiny beauty mark mole under character's right eye (viewer's left!)
    bool concentric_iris{false};  // Hypnotic concentric ring iris (Gluttony / Guru)
    bool fang_open_smile{false};  // Playful fang-tipped open smile (Gluttony / Guru)
    bool drowsy_half_lids{false}; // Half-closed drowsy eyes & parted sleepy lips (Sloth / Mian)
    bool fierce_grin{false};      // Fierce street-racer grin (Wrath / Ignis)
    bool porcelain_cracks{false}; // Faint glowing cyan porcelain crack lines on cheek (Pride / Narcissa)
    bool cat_eyes{false};         // Luminous vertical-slit cat eyes (Envy / Cangtong)
    Vec4 skin_color{0.975f, 0.855f, 0.780f, 1.0f};
    Vec4 hair_root{0.92f, 0.94f, 0.99f, 1.0f};
    Vec4 hair_tip{0.79f, 0.83f, 0.92f, 1.0f};
    Vec4 tie_color{0.88f, 0.10f, 0.21f, 1.0f};
    Vec4 tie_deep{0.70f, 0.08f, 0.16f, 1.0f};
    Vec4 ear_outer{0.052f, 0.049f, 0.075f, 1.0f};
    Vec4 ear_inner{0.98f, 0.97f, 0.99f, 1.0f};
    Vec3 iris_top{0.11f, 0.13f, 0.38f};
    Vec3 iris_mid{0.28f, 0.35f, 0.89f};
    Vec3 iris_glow{0.62f, 0.82f, 1.00f};
    Vec3 brow_color{0.62f, 0.65f, 0.75f};
    Vec3 blush_color{0.99f, 0.50f, 0.59f};
    Vec3 lip_color{0.72f, 0.24f, 0.34f};
};

// Complete Reusable Stylized Character Recipe (Body + Head + Hair + Ears)
struct BunnyCharacterRecipe {
    bunny_sdf::BunnyBodyRecipe body{};
    BunnyHeadRecipe head{};
};

[[nodiscard]] inline Vec3 eval_cubic_bezier(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, float t) noexcept {
    const float u = 1.0f - t;
    const float u2 = u * u;
    const float t2 = t * t;
    return p0 * (u2 * u) + p1 * (3.0f * u2 * t) + p2 * (3.0f * u * t2) + p3 * (t2 * t);
}

[[nodiscard]] inline Vec3 eval_cubic_bezier_deriv(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, float t) noexcept {
    const float u = 1.0f - t;
    return (p1 - p0) * (3.0f * u * u)
         + (p2 - p1) * (6.0f * u * t)
         + (p3 - p2) * (3.0f * t * t);
}

// =============================================================================
// 1. Figurine-Grade Procedural 512x512 RGBA8 2D Anime Face Texture (2x2 SSAA, Zero External Files!)
//    v = 0 is bottom (chin), v = 1 is top (forehead); u = 0.5 is nose/mouth centerline.
//    Figurine proportions: eyes lowered to v ~ 0.432 (+23% visual scale), tall luminous gradient
//    irises (~78% eye height), thick sweeping dark upper eyelashes + outer wing, whisper-thin
//    minimal lower lash, clearer brows, raised cute mouth (v ~ 0.288).
// =============================================================================
// Shared Next-Gen Genshin-Grade Eye Contour Spec (1:1 aligned across 512x512 face texture,
// carved 3D concave eye socket opening, recessed inner eyeball/iris layer & 3D eyelashes!)
struct NextGenEyeSpec {
    static constexpr float kCenterX = 0.178f; // Balanced inter-eye spacing (~1 eye width)
    static constexpr float kCenterY = 0.456f; // Slightly lowered Genshin-grade youthful clarity
    static constexpr float kHalfW   = 0.095f;

    [[nodiscard]] static constexpr float arch_top(float xn) noexcept {
        return 0.068f * (1.0f - 0.62f * xn * xn) + 0.017f * xn - 0.005f * (xn < 0.0f ? -xn : 0.0f);
    }
    [[nodiscard]] static constexpr float arch_bot(float xn) noexcept {
        return -0.044f * (1.0f - 0.72f * xn * xn) + 0.015f * xn;
    }
};

// =============================================================================
// 1-NG. Next-Generation Procedural 512x512 RGBA8 2D Anime Face Texture (2x2 SSAA)
//       - Slightly lowered Genshin-inspired almond eye proportions & larger jewel iris
//       - Multi-tone jewel-gradient iris + luminous crescent + 4-point starlight accent
//       - Delicate lower-eyelid (`aegyo-sal`) cushion highlight & warm shadow cue
//       - Refined nose bridge/tip highlight plane + soft cupid's-bow curved lip gloss
// =============================================================================
[[nodiscard]] inline ProceduralFaceImage generate_nextgen_anime_face_texture(const BunnyHeadRecipe& recipe = {}) {
    ProceduralFaceImage img{};
    img.width = 512u;
    img.height = 512u;
    img.pixels.resize(static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height) * 4u, 255u);

    auto sstep = [](float e0, float e1, float x) noexcept -> float {
        const float t = clamp_val((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    auto mix3 = [](Vec3 a, Vec3 b, float t) noexcept -> Vec3 {
        const float c = clamp_val(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * c, a.y + (b.y - a.y) * c, a.z + (b.z - a.z) * c};
    };

    const Vec3 base_skin{recipe.skin_color.x, recipe.skin_color.y, recipe.skin_color.z};
    const Vec3 lash_col{0.052f, 0.040f, 0.088f};
    const Vec3 crease_col{0.70f, 0.49f, 0.48f};
    const Vec3 sclera_col{0.996f, 0.996f, 1.00f};
    const Vec3 sclera_shade{0.80f, 0.78f, 0.89f};
    const Vec3 pupil_col{0.042f, 0.032f, 0.112f};
    const Vec3 limbal_col{0.072f, 0.052f, 0.168f};
    const Vec3 nose_shade{0.75f, 0.52f, 0.51f};
    const Vec3 lip_blush = mix3(recipe.lip_color, {1.0f, 0.72f, 0.76f}, 0.48f);

    auto eval_ng_pixel = [&](float u, float v) noexcept -> Vec3 {
        Vec3 col = base_skin;
        const float sx = u - 0.50f;
        const float ax = std::fabs(sx);

        // --- A. Soft Diffused Cheek Blush (sculpted softly beneath outer eye corners) ---
        {
            const float bx = (ax - 0.232f) / 0.094f;
            const float by = (v - 0.344f) / 0.046f;
            const float br2 = bx * bx + by * by;
            if (br2 < 2.8f) {
                col = mix3(col, recipe.blush_color, 0.44f * std::exp(-br2 * 1.25f));
            }
        }

        // --- A2. Optional Signature Beauty Mark Mole Under Right Eye (Viewer's Left: sx < 0) ---
        if (recipe.right_eye_mole) {
            const float mx_m = (sx + 0.214f) / 0.0082f;
            const float my_m = (v  - 0.380f) / 0.0082f;
            const float mr = std::sqrt(mx_m * mx_m + my_m * my_m);
            const float mm = 1.0f - sstep(0.62f, 1.08f, mr);
            col = mix3(col, {0.145f, 0.082f, 0.140f}, mm * 0.94f);
        }

        // --- A3. Optional Glowing Cyan Porcelain Hairline Cracks on Cheek (Pride / Narcissa) ---
        if (recipe.porcelain_cracks && sx > 0.08f && sx < 0.34f && v > 0.24f && v < 0.44f) {
            const float c1_y = 0.365f - 0.55f * (sx - 0.14f) + 0.012f * std::sin((sx - 0.14f) * 42.0f);
            const float c2_y = 0.320f + 0.38f * (sx - 0.21f) - 0.008f * std::cos((sx - 0.21f) * 55.0f);
            const float env1 = sstep(0.11f, 0.15f, sx) * (1.0f - sstep(0.29f, 0.33f, sx));
            const float env2 = sstep(0.18f, 0.21f, sx) * (1.0f - sstep(0.30f, 0.33f, sx));
            const float d1 = std::fabs(v - c1_y);
            const float d2 = std::fabs(v - c2_y);
            const float glow1 = (1.0f - sstep(0.001f, 0.014f, d1)) * env1;
            const float glow2 = (1.0f - sstep(0.001f, 0.011f, d2)) * env2;
            const float line1 = (1.0f - sstep(0.0010f, 0.0032f, d1)) * env1;
            const float line2 = (1.0f - sstep(0.0009f, 0.0028f, d2)) * env2;
            col = mix3(col, {0.32f, 0.92f, 1.00f}, clamp_val((glow1 + glow2) * 0.42f, 0.0f, 0.60f));
            col = mix3(col, {0.72f, 0.99f, 1.00f}, clamp_val(line1 + line2, 0.0f, 0.95f));
        }

        // --- B. Refined Genshin-Proportioned Almond Anime Eyes + Larger Jewel Iris + Aegyo-Sal ---
        {
            const float ec_x = NextGenEyeSpec::kCenterX;
            const float ec_y = NextGenEyeSpec::kCenterY;
            const float ex = ax - ec_x;
            const float ey = v - ec_y;

            if (std::fabs(ex) < 0.150f && std::fabs(ey) < 0.150f) {
                const float xn = clamp_val(ex / NextGenEyeSpec::kHalfW, -1.28f, 1.28f);
                const float raw_arch_top = NextGenEyeSpec::arch_top(xn);
                const float arch_top = recipe.drowsy_half_lids
                    ? (raw_arch_top * 0.42f - 0.010f)
                    : raw_arch_top;
                const float arch_bot = NextGenEyeSpec::arch_bot(xn);

                // Subtle tired under-eye shadows for Sloth (Mian)
                if (recipe.drowsy_half_lids && std::fabs(xn) < 1.05f) {
                    const float tired_y = arch_bot - 0.022f;
                    const float td = std::fabs(ey - tired_y);
                    const float tm = (1.0f - sstep(0.003f, 0.026f, td)) * (1.0f - sstep(0.68f, 1.02f, std::fabs(xn)));
                    col = mix3(col, {0.56f, 0.56f, 0.68f}, tm * 0.38f);
                }

                // Soft warm eyelid gradient + refined double-eyelid crease
                if (std::fabs(xn) < 1.12f) {
                    const float lid_d = ey - (arch_top + 0.010f);
                    if (lid_d > -0.006f && lid_d < 0.026f) {
                        const float sh = (1.0f - sstep(0.002f, 0.024f, std::fabs(lid_d)))
                                       * (1.0f - sstep(0.76f, 1.08f, std::fabs(xn)));
                        col = mix3(col, mix3(base_skin * 0.84f, recipe.blush_color, 0.28f), sh * 0.30f);
                    }
                    const float crease_y = arch_top + 0.026f + 0.005f * (1.0f - xn * xn) + 0.004f * xn;
                    const float cr_d = std::fabs(ey - crease_y);
                    const float cr_m = (1.0f - sstep(0.0014f, 0.0033f, cr_d))
                                     * (1.0f - sstep(0.70f, 1.02f, std::fabs(xn)));
                    col = mix3(col, crease_col, cr_m * 0.74f);

                    // Delicate lower-eyelid (`aegyo-sal`) cushion highlight & soft tear-trough cue!
                    const float aegyo_hi_y = arch_bot - 0.011f;
                    const float aegyo_sh_y = arch_bot - 0.022f;
                    const float aegyo_env = (1.0f - sstep(0.58f, 0.92f, std::fabs(xn - 0.05f)));
                    const float aegyo_hi = (1.0f - sstep(0.002f, 0.009f, std::fabs(ey - aegyo_hi_y))) * aegyo_env;
                    const float aegyo_sh = (1.0f - sstep(0.0016f, 0.0045f, std::fabs(ey - aegyo_sh_y))) * aegyo_env;
                    col = mix3(col, {1.0f, 0.96f, 0.95f}, aegyo_hi * 0.26f);
                    col = mix3(col, crease_col, aegyo_sh * 0.36f);
                }

                // Generous eyeball sclera mask (extends cleanly behind recessed socket rim so 3/4 parallax never clips!)
                const float in_x = 1.0f - sstep(0.090f, 0.098f, std::fabs(ex));
                const float in_top = 1.0f - sstep(arch_top + 0.004f, arch_top + 0.010f, ey);
                const float in_bot = sstep(arch_bot - 0.008f, arch_bot - 0.002f, ey);
                const float sclera_mask = in_x * in_top * in_bot;

                if (sclera_mask > 0.001f) {
                    const float top_shadow = 1.0f - sstep(arch_top - 0.032f, arch_top - 0.002f, ey);
                    Vec3 eye_rgb = mix3(sclera_shade, sclera_col, top_shadow);

                    // Larger, clearer Genshin-grade jewel-like multi-tone vertical-oval iris!
                    const float ix = (ex + 0.003f) / 0.060f;
                    const float iy = (ey - 0.003f) / 0.067f;
                    const float ir = std::sqrt(ix * ix + iy * iy);
                    const float iris_mask = 1.0f - sstep(0.93f, 1.02f, ir);

                    if (iris_mask > 0.001f) {
                        const float v_grad = clamp_val(0.50f - iy * 0.58f, 0.0f, 1.0f);
                        Vec3 iris_rgb = mix3(recipe.iris_top, recipe.iris_mid, sstep(0.08f, 0.52f, v_grad));
                        // Luminous lower crescent jewel glow + crisp inner halo ring
                        const float crescent = sstep(0.36f, 0.88f, v_grad) * (1.0f - sstep(0.42f, 0.90f, std::fabs(ix)));
                        const float ring_glow = std::exp(-std::pow((ir - 0.62f) / 0.13f, 2.0f)) * sstep(0.16f, 0.68f, v_grad);
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, clamp_val(crescent * 0.96f + ring_glow * 0.40f, 0.0f, 1.0f));

                        // Fine jewel radial prism fibers
                        const float ang = std::atan2(iy, ix + 1e-6f);
                        const float fibers = 0.5f + 0.5f * std::sin(ang * 24.0f + ir * 4.0f);
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, fibers * 0.16f * (1.0f - sstep(0.82f, 0.95f, ir)));

                        // Hypnotic concentric amber rings for Gluttony (Guru)
                        if (recipe.concentric_iris) {
                            const float rings = 0.5f + 0.5f * std::sin(ir * kTwoPi * 3.0f);
                            const float ring_band = sstep(0.68f, 0.92f, rings) * (1.0f - sstep(0.84f, 0.96f, ir));
                            iris_rgb = mix3(iris_rgb, recipe.iris_glow, ring_band * 0.68f);
                        }

                        // Crisp deep limbal rim
                        const float limbal = sstep(0.75f, 0.92f, ir);
                        iris_rgb = mix3(iris_rgb, limbal_col, limbal * 0.90f);

                        // Deep hypnotic vertical-oval pupil (or sharp cat-slit pupil for Envy!)
                        const float px_div = recipe.cat_eyes ? 0.0115f : 0.023f;
                        const float py_div = recipe.cat_eyes ? 0.044f  : 0.032f;
                        const float px_n = (ex + 0.003f) / px_div;
                        const float py_n = (ey - 0.002f) / py_div;
                        const float pr = std::sqrt(px_n * px_n + py_n * py_n);
                        const float pupil_halo = (1.0f - sstep(0.82f, 1.40f, pr)) * sstep(0.65f, 0.96f, pr);
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, pupil_halo * 0.42f);
                        const float pupil_m = 1.0f - sstep(0.80f, 1.03f, pr);
                        iris_rgb = mix3(iris_rgb, pupil_col, pupil_m * 0.97f);

                        // Rich upper-lid cast shadow across upper iris canopy
                        const float upper_iris_sh = sstep(0.18f, 0.68f, iy);
                        iris_rgb = mix3(iris_rgb, recipe.iris_top * 0.50f, upper_iris_sh * 0.68f);

                        eye_rgb = mix3(eye_rgb, iris_rgb, iris_mask);
                    }

                    // Crisp asymmetric primary catchlight + lower rim sparkle + 4-point starlight accent!
                    const float hl1_x = (sx >= 0.0f) ? (ex - 0.024f) : (ex + 0.024f);
                    const float hl1_d = std::sqrt(std::pow(hl1_x / 0.018f, 2.0f) + std::pow((ey - 0.028f) / 0.017f, 2.0f));
                    const float hl1 = 1.0f - sstep(0.68f, 1.02f, hl1_d);

                    const float hl2_x = (sx >= 0.0f) ? (ex + 0.021f) : (ex - 0.021f);
                    const float hl2_d = std::sqrt(std::pow(hl2_x / 0.011f, 2.0f) + std::pow((ey + 0.022f) / 0.010f, 2.0f));
                    const float hl2 = 1.0f - sstep(0.66f, 1.02f, hl2_d);

                    // Crisp 4-point starlight glint nestled in the lower/outer iris quadrant!
                    const float st_x = (sx >= 0.0f) ? (ex + 0.018f) : (ex - 0.018f);
                    const float st_y = ey - 0.020f;
                    const float star_scale = recipe.starlight_eyes ? 1.32f : 0.96f;
                    const float arm_h = std::exp(-std::fabs(st_x) / (0.015f * star_scale) - std::fabs(st_y) / (0.0025f * star_scale));
                    const float arm_v = std::exp(-std::fabs(st_y) / (0.016f * star_scale) - std::fabs(st_x) / (0.0025f * star_scale));
                    const float star_m = clamp_val((arm_h + arm_v) * (recipe.starlight_eyes ? 1.08f : 0.82f), 0.0f, 1.0f);

                    eye_rgb = mix3(eye_rgb, {1.0f, 0.99f, 0.96f}, clamp_val(hl1 * 0.99f + hl2 * 0.92f + star_m, 0.0f, 1.0f));
                    col = mix3(col, eye_rgb, sclera_mask);
                }

                // Sleek Sweeping Dark Arched Upper Eyelash + Alluring Upturned Winged Liner Flick!
                {
                    const float lash_thick = lerp_f(0.0105f, 0.0200f, sstep(-0.74f, 0.88f, xn));
                    const float wing_lift = 0.028f * sstep(0.62f, 1.26f, xn);
                    const float lash_y = arch_top + 0.0045f + wing_lift;
                    const float lash_d = std::fabs(ey - lash_y);
                    const float lash_len = (1.0f - sstep(0.98f, 1.28f, xn)) * sstep(-1.06f, -0.84f, xn);
                    const float lash_m = (1.0f - sstep(lash_thick - 0.0022f, lash_thick + 0.0022f, lash_d)) * lash_len;
                    col = mix3(col, lash_col, lash_m * 0.99f);
                }

                // Delicate outer-third lower lash accent
                {
                    const float lo_d = std::fabs(ey - (arch_bot - 0.0014f));
                    const float lo_len = sstep(0.18f, 0.56f, xn) * (1.0f - sstep(0.86f, 1.06f, xn));
                    const float lo_m = (1.0f - sstep(0.0016f, 0.0034f, lo_d)) * lo_len;
                    col = mix3(col, lash_col, lo_m * 0.54f);
                }
            }
        }

        // --- C. Expressive Sleek Tapered Eyebrows (Aligned over lowered Genshin-proportioned eyes!) ---
        {
            const float bx = (ax - NextGenEyeSpec::kCenterX) / 0.088f;
            if (std::fabs(bx) < 1.15f) {
                const float brow_y = 0.592f + 0.015f * (1.0f - bx * bx) + 0.004f * bx;
                const float bd = std::fabs(v - brow_y);
                const float thick = lerp_f(0.0074f, 0.0030f, std::fabs(bx));
                const float bm = (1.0f - sstep(thick - 0.0015f, thick + 0.0017f, bd))
                               * (1.0f - sstep(0.86f, 1.12f, std::fabs(bx)));
                col = mix3(col, recipe.brow_color * 0.85f, bm * 0.97f);
            }
        }

        // --- D. Delicate Sculpted Anime Nose Bridge Highlight & Petite Tip Shadow ---
        {
            const float br_x = sx / 0.0065f;
            const float br_y = (v - 0.386f) / 0.036f;
            const float bridge_hi = (1.0f - sstep(0.30f, 1.05f, std::sqrt(br_x * br_x + br_y * br_y)));
            col = mix3(col, {1.0f, 0.98f, 0.98f}, bridge_hi * 0.30f);

            const float nx = (sx - 0.0035f) / 0.0085f;
            const float ny = (v - 0.346f) / 0.0115f;
            const float ns = 1.0f - sstep(0.38f, 1.04f, std::sqrt(nx * nx + ny * ny));
            col = mix3(col, nose_shade, ns * 0.54f);

            const float hx_n = (sx + 0.0025f) / 0.0062f;
            const float hy_n = (v - 0.354f) / 0.0082f;
            const float nh = 1.0f - sstep(0.32f, 1.00f, std::sqrt(hx_n * hx_n + hy_n * hy_n));
            col = mix3(col, {1.0f, 0.98f, 0.98f}, nh * 0.54f);
        }

        // --- E. Soft Curved Lips (Cupid's Bow, Gloss Highlight & Sin-Specific Expressions!) ---
        {
            if (recipe.fang_open_smile) {
                // Playful wide open smile with cute tiny upper fang (Gluttony / Guru)
                const float mx = sx / 0.072f;
                const float my = (v - 0.208f) / 0.032f;
                if (std::fabs(mx) < 1.18f && std::fabs(my) < 1.45f) {
                    const float top_edge = 0.014f + 0.010f * mx * mx;
                    const float bot_edge = -0.028f * std::fmax(0.0f, 1.0f - mx * mx * 0.92f);
                    const float dy_m = v - 0.208f;
                    const float in_mouth = (1.0f - sstep(0.92f, 1.04f, std::fabs(mx)))
                                         * (1.0f - sstep(top_edge - 0.003f, top_edge + 0.003f, dy_m))
                                         * sstep(bot_edge - 0.003f, bot_edge + 0.003f, dy_m);
                    Vec3 inside_col = mix3({0.58f, 0.14f, 0.24f}, {0.92f, 0.42f, 0.50f}, sstep(-0.026f, -0.005f, dy_m));
                    // Cute bright upper tooth & tiny pointed right fang
                    const float teeth_m = sstep(top_edge - 0.010f, top_edge - 0.003f, dy_m);
                    const float fang_x = (sx - 0.024f) / 0.0085f;
                    const float fang_y = (dy_m - (top_edge - 0.014f)) / 0.013f;
                    const float fang_m = (1.0f - sstep(0.35f, 1.0f, std::fabs(fang_x) + std::fmax(0.0f, -fang_y))) * sstep(-0.3f, 0.8f, fang_y);
                    inside_col = mix3(inside_col, {0.99f, 0.98f, 0.97f}, clamp_val(teeth_m * 0.88f + fang_m * 0.96f, 0.0f, 1.0f));
                    col = mix3(col, inside_col, in_mouth * 0.96f);
                    // Crisp lip outline
                    const float rim = (1.0f - sstep(0.002f, 0.0055f, std::fabs(dy_m - top_edge))) * (1.0f - sstep(0.88f, 1.08f, std::fabs(mx)));
                    col = mix3(col, recipe.lip_color, rim * 0.92f);
                }
            } else if (recipe.fierce_grin) {
                // Fierce wide toothy street-racer grin (Wrath / Ignis)
                const float mx = sx / 0.084f;
                const float dy_m = v - (0.210f + 0.022f * mx * mx + 0.005f * mx);
                if (std::fabs(mx) < 1.15f && std::fabs(dy_m) < 0.036f) {
                    const float h_open = 0.015f * std::fmax(0.0f, 1.0f - mx * mx * 0.88f);
                    const float in_g = (1.0f - sstep(0.92f, 1.05f, std::fabs(mx)))
                                     * (1.0f - sstep(h_open - 0.003f, h_open + 0.003f, std::fabs(dy_m)));
                    const float tooth_line = 1.0f - sstep(0.0012f, 0.0032f, std::fabs(dy_m));
                    const Vec3 grin_col = mix3({0.98f, 0.96f, 0.95f}, {0.35f, 0.06f, 0.10f}, tooth_line * 0.80f);
                    col = mix3(col, grin_col, in_g * 0.95f);
                    const float border = (1.0f - sstep(0.002f, 0.0055f, std::fabs(std::fabs(dy_m) - h_open))) * (1.0f - sstep(0.90f, 1.08f, std::fabs(mx)));
                    col = mix3(col, recipe.lip_color, border * 0.94f);
                }
            } else if (recipe.drowsy_half_lids) {
                // Softly parted sleepy lips (Sloth / Mian)
                const float mx = sx / 0.038f;
                const float my = (v - 0.212f) / 0.015f;
                const float mr = std::sqrt(mx * mx + my * my);
                if (mr < 1.45f) {
                    const float soft_lip = 1.0f - sstep(0.45f, 1.32f, mr);
                    const float part_in  = 1.0f - sstep(0.32f, 0.72f, mr);
                    col = mix3(col, lip_blush, soft_lip * 0.62f);
                    col = mix3(col, {0.42f, 0.18f, 0.26f}, part_in * 0.86f);
                }
            } else {
                const float m_span = recipe.knowing_smile ? 0.064f : 0.058f;
                const float mx = sx / m_span;
                if (std::fabs(mx) < 1.24f) {
                    const float smile_curve = recipe.knowing_smile ? 0.020f : 0.014f;
                    const float asym_smirk  = recipe.knowing_smile ? (0.0032f * mx) : 0.0f;
                    const float mouth_y = 0.214f + smile_curve * (mx * mx) - 0.0035f * (1.0f - mx * mx) + asym_smirk;

                    // Soft tinted upper cupid's-bow lip + fuller lower lip with glossy highlight
                    const float bow_dip = -0.0032f * std::exp(-(mx * mx) / 0.14f);
                    const float up_d = std::sqrt(std::pow(sx / (m_span * 0.78f), 2.0f) +
                                                 std::pow((v - (mouth_y + 0.008f + bow_dip)) / 0.012f, 2.0f));
                    const float lo_d = std::sqrt(std::pow(sx / (m_span * 0.72f), 2.0f) +
                                                 std::pow((v - (mouth_y - 0.011f)) / 0.016f, 2.0f));
                    const float up_lip = 1.0f - sstep(0.35f, 1.05f, up_d);
                    const float lo_lip = 1.0f - sstep(0.28f, 1.05f, lo_d);
                    col = mix3(col, lip_blush, clamp_val(up_lip * 0.44f + lo_lip * 0.68f, 0.0f, 0.85f));

                    // Subtle pinpoint lower-lip gloss sheen
                    const float gloss_d = std::sqrt(std::pow((sx + 0.008f) / 0.015f, 2.0f) +
                                                    std::pow((v - (mouth_y - 0.011f)) / 0.0065f, 2.0f));
                    col = mix3(col, {1.0f, 0.96f, 0.97f}, (1.0f - sstep(0.35f, 1.0f, gloss_d)) * 0.46f);

                    // Crisp central parting line + softly lifted smile corners
                    const float md = std::fabs(v - mouth_y);
                    const float m_len = 1.0f - sstep(0.78f, 1.08f, std::fabs(mx));
                    const float m_thick = lerp_f(0.0085f, 0.0040f, std::fabs(mx));
                    const float m_line = (1.0f - sstep(m_thick - 0.0020f, m_thick + 0.0024f, md)) * m_len;
                    col = mix3(col, recipe.lip_color, m_line * 0.95f);
                }
            }
        }

        return col;
    };

    static constexpr float kOff[2] = {0.25f, 0.75f};
    for (uint32_t py = 0; py < img.height; ++py) {
        for (uint32_t px = 0; px < img.width; ++px) {
            Vec3 acc{0.0f, 0.0f, 0.0f};
            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    const float u = (static_cast<float>(px) + kOff[sx]) / static_cast<float>(img.width);
                    const float v = (static_cast<float>(py) + kOff[sy]) / static_cast<float>(img.height);
                    acc = acc + eval_ng_pixel(u, v);
                }
            }
            acc = acc * 0.25f;
            const std::size_t idx = (static_cast<std::size_t>(py) * static_cast<std::size_t>(img.width) +
                                     static_cast<std::size_t>(px)) * 4u;
            img.pixels[idx + 0u] = static_cast<uint8_t>(clamp_val(acc.x * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 1u] = static_cast<uint8_t>(clamp_val(acc.y * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 2u] = static_cast<uint8_t>(clamp_val(acc.z * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 3u] = 255u;
        }
    }
    return img;
}

[[nodiscard]] inline ProceduralFaceImage generate_anime_face_texture(const BunnyHeadRecipe& recipe = {}) {
    if (recipe.face_variant == AnimeFaceVariant::NextGenAnime) {
        return generate_nextgen_anime_face_texture(recipe);
    }
    ProceduralFaceImage img{};
    img.width = 512u;
    img.height = 512u;
    img.pixels.resize(static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height) * 4u, 255u);

    auto sstep = [](float e0, float e1, float x) noexcept -> float {
        const float t = clamp_val((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    auto mix3 = [](Vec3 a, Vec3 b, float t) noexcept -> Vec3 {
        const float c = clamp_val(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * c, a.y + (b.y - a.y) * c, a.z + (b.z - a.z) * c};
    };

    const Vec3 base_skin{recipe.skin_color.x, recipe.skin_color.y, recipe.skin_color.z};
    const Vec3 lash_col{0.072f, 0.062f, 0.115f};
    const Vec3 crease_col{0.72f, 0.52f, 0.47f};
    const Vec3 sclera_col{0.995f, 0.995f, 1.00f};
    const Vec3 sclera_shade{0.81f, 0.82f, 0.92f};
    const Vec3 pupil_col{0.06f, 0.07f, 0.20f};
    const Vec3 limbal_col{0.09f, 0.10f, 0.29f};
    const Vec3 nose_shade{0.76f, 0.52f, 0.48f};
    const Vec3 lip_blush{0.96f, 0.60f, 0.67f};

    auto eval_face_pixel = [&](float u, float v) noexcept -> Vec3 {
        Vec3 col = base_skin;

        // Mirror horizontally around u = 0.50 (sx = signed offset from center, ax >= 0)
        const float sx = u - 0.50f;
        const float ax = std::fabs(sx);

        // --- A. Soft Warm Anime Cheek Blush directly beneath outer-lower eye corners ---
        {
            const float bx = (ax - 0.228f) / 0.088f;
            const float by = (v - 0.365f) / 0.042f;
            const float br2 = bx * bx + by * by;
            if (br2 < 2.6f) {
                const float blush_a = 0.48f * std::exp(-br2 * 1.35f);
                col = mix3(col, recipe.blush_color, blush_a);
            }
            if (ax > 0.184f && ax < 0.274f && v > 0.336f && v < 0.394f) {
                for (int hi = -1; hi <= 1; ++hi) {
                    const float hc = 0.228f + static_cast<float>(hi) * 0.019f;
                    const float dy = v - 0.365f;
                    const float dx = (ax - hc) - dy * 0.45f;
                    const float stroke = (1.0f - sstep(0.0022f, 0.0044f, std::fabs(dx)))
                                       * (1.0f - sstep(0.010f, 0.017f, std::fabs(dy)));
                    col = mix3(col, {0.95f, 0.38f, 0.50f}, stroke * 0.32f);
                }
            }
        }
        if (recipe.right_eye_mole) {
            const float mx_m = (sx + 0.214f) / 0.0082f;
            const float my_m = (v  - 0.392f) / 0.0082f;
            const float mr = std::sqrt(mx_m * mx_m + my_m * my_m);
            col = mix3(col, {0.145f, 0.082f, 0.140f}, (1.0f - sstep(0.62f, 1.08f, mr)) * 0.94f);
        }

        // --- B. True Figurine-Proportioned Anime Eyes (Centered at Mid-Face v = 0.475, ~1 Eye-Width Apart!) ---
        {
            const float ec_x = 0.180f; // Inner corner at 0.088 -> inter-eye gap 0.176 ~ 0.96x eye width (0.184)!
            const float ec_y = 0.475f; // True vertical mid-face (~48-50% from chin to crown)!
            // Local eye coords: ex > 0 toward outer temple, ex < 0 toward nose bridge!
            const float ex = ax - ec_x;
            const float ey = v - ec_y;

            if (std::fabs(ex) < 0.140f && std::fabs(ey) < 0.140f) {
                // Sleek gently lifted almond upper lid + softened flattened lower lid (ZERO deep saucer bowl!)
                const float xn = clamp_val(ex / 0.092f, -1.28f, 1.28f);
                const float arch_top = 0.068f * (1.0f - 0.68f * xn * xn) + 0.012f * xn - 0.005f * std::fmax(0.0f, -xn);
                const float arch_bot = -0.042f * (1.0f - 0.72f * xn * xn) + 0.010f * xn;

                // Soft warm eyelid ambient shadow + delicate double-eyelid crease line above upper lash
                if (std::fabs(xn) < 1.08f) {
                    const float lid_d = ey - (arch_top + 0.010f);
                    if (lid_d > -0.005f && lid_d < 0.022f) {
                        const float sh = (1.0f - sstep(0.002f, 0.020f, std::fabs(lid_d)))
                                       * (1.0f - sstep(0.76f, 1.04f, std::fabs(xn)));
                        col = mix3(col, {0.88f, 0.72f, 0.68f}, sh * 0.24f);
                    }
                    const float crease_y = arch_top + 0.029f + 0.004f * (1.0f - xn * xn);
                    const float cr_d = std::fabs(ey - crease_y);
                    const float cr_m = (1.0f - sstep(0.0016f, 0.0036f, cr_d))
                                     * (1.0f - sstep(0.68f, 0.96f, std::fabs(xn)));
                    col = mix3(col, crease_col, cr_m * 0.66f);
                }

                // Inside sleek anime eye sclera mask (trimmed excess white sclera!)
                const float in_x = 1.0f - sstep(0.086f, 0.094f, std::fabs(ex));
                const float in_top = 1.0f - sstep(arch_top - 0.0028f, arch_top + 0.0028f, ey);
                const float in_bot = sstep(arch_bot - 0.0028f, arch_bot + 0.0028f, ey);
                const float sclera_mask = in_x * in_top * in_bot;

                if (sclera_mask > 0.001f) {
                    // Clean sclera with soft cool cast shadow directly under upper lashes
                    const float top_shadow = 1.0f - sstep(arch_top - 0.028f, arch_top - 0.004f, ey);
                    Vec3 eye_rgb = mix3(sclera_shade, sclera_col, top_shadow);

                    // Taller Sleek Vertical-Oval Luminous Iris meeting upper lash & nearly touching lower lid!
                    const float ix = (ex + 0.003f) / 0.056f;
                    const float iy = (ey - 0.005f) / 0.064f;
                    const float ir = std::sqrt(ix * ix + iy * iy);
                    const float iris_mask = 1.0f - sstep(0.93f, 1.02f, ir);

                    if (iris_mask > 0.001f) {
                        const float v_grad = clamp_val(0.5f - iy * 0.56f, 0.0f, 1.0f);
                        Vec3 iris_rgb = mix3(recipe.iris_top, recipe.iris_mid, sstep(0.10f, 0.58f, v_grad));
                        // Luminous lower crescent glow (signature anime figurine eye depth!)
                        const float crescent = sstep(0.42f, 0.90f, v_grad) * (1.0f - sstep(0.46f, 0.92f, std::fabs(ix)));
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, crescent * 0.92f);

                        // Subtle radial jewel-like iris sparkle fibers
                        const float ang = std::atan2(iy, ix + 1e-6f);
                        const float fibers = 0.5f + 0.5f * std::sin(ang * 20.0f);
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, fibers * 0.11f * (1.0f - sstep(0.84f, 0.95f, ir)));

                        // Deep velvety limbal ring framing the iris
                        const float limbal = sstep(0.76f, 0.91f, ir);
                        iris_rgb = mix3(iris_rgb, limbal_col, limbal * 0.86f);

                        // Crisp deep vertical-oval pupil
                        const float px_n = (ex + 0.003f) / 0.024f;
                        const float py_n = (ey - 0.004f) / 0.032f;
                        const float pr = std::sqrt(px_n * px_n + py_n * py_n);
                        const float pupil_m = 1.0f - sstep(0.82f, 1.04f, pr);
                        iris_rgb = mix3(iris_rgb, pupil_col, pupil_m * 0.96f);

                        // Soft deep upper iris shadow under upper lashes
                        const float upper_iris_sh = sstep(0.22f, 0.70f, iy);
                        iris_rgb = mix3(iris_rgb, recipe.iris_top * 0.62f, upper_iris_sh * 0.58f);

                        eye_rgb = mix3(eye_rgb, iris_rgb, iris_mask);
                    }

                    // Crisp Primary + Secondary + Micro-Sparkle White Catchlights (matched left/right light direction!)
                    const float hl1_x = (sx >= 0.0f) ? (ex - 0.022f) : (ex + 0.022f);
                    const float hl1_d = std::sqrt((hl1_x / 0.018f) * (hl1_x / 0.018f) + ((ey - 0.028f) / 0.017f) * ((ey - 0.028f) / 0.017f));
                    const float hl1 = 1.0f - sstep(0.72f, 1.04f, hl1_d);

                    const float hl2_x = (sx >= 0.0f) ? (ex + 0.020f) : (ex - 0.020f);
                    const float hl2_d = std::sqrt((hl2_x / 0.011f) * (hl2_x / 0.011f) + ((ey + 0.020f) / 0.010f) * ((ey + 0.020f) / 0.010f));
                    const float hl2 = 1.0f - sstep(0.70f, 1.04f, hl2_d);

                    const float hl3_d = std::sqrt((hl2_x / 0.0062f) * (hl2_x / 0.0062f) + ((ey - 0.026f) / 0.0062f) * ((ey - 0.026f) / 0.0062f));
                    const float hl3 = 1.0f - sstep(0.65f, 1.04f, hl3_d);

                    eye_rgb = mix3(eye_rgb, {1.0f, 1.0f, 1.0f}, clamp_val(hl1 * 0.99f + hl2 * 0.92f + hl3 * 0.78f, 0.0f, 1.0f));
                    col = mix3(col, eye_rgb, sclera_mask);
                }

                // Sleek Sweeping Dark Upper Eyelash + Graceful Gently Lifted Outer Wing Flick!
                {
                    const float lash_thick = lerp_f(0.0105f, 0.0190f, sstep(-0.72f, 0.86f, xn));
                    const float wing_lift = 0.020f * sstep(0.68f, 1.24f, xn);
                    const float lash_y = arch_top + 0.0045f + wing_lift;
                    const float lash_d = std::fabs(ey - lash_y);
                    const float lash_len = (1.0f - sstep(0.96f, 1.24f, xn)) * sstep(-1.06f, -0.84f, xn);
                    const float lash_m = (1.0f - sstep(lash_thick - 0.0024f, lash_thick + 0.0024f, lash_d)) * lash_len;
                    col = mix3(col, lash_col, lash_m * 0.99f);
                }

                // Whisper-Thin Minimal Lower Lash Accent strictly along outer corner (NO heavy dark lower outline!)
                {
                    const float lo_d = std::fabs(ey - (arch_bot - 0.0012f));
                    const float lo_len = sstep(0.22f, 0.56f, xn) * (1.0f - sstep(0.84f, 1.04f, xn));
                    const float lo_m = (1.0f - sstep(0.0014f, 0.0030f, lo_d)) * lo_len;
                    col = mix3(col, {0.34f, 0.26f, 0.34f}, lo_m * 0.38f);
                }
            }
        }

        // --- C. Graceful Silver-Lavender Eyebrows (Aligned over wider-spaced eyes!) ---
        {
            const float bx = (ax - 0.180f) / 0.084f;
            if (std::fabs(bx) < 1.15f) {
                const float brow_y = 0.606f + 0.015f * (1.0f - bx * bx) - 0.007f * bx;
                const float bd = std::fabs(v - brow_y);
                const float thick = lerp_f(0.0076f, 0.0034f, std::fabs(bx));
                const float bm = (1.0f - sstep(thick - 0.0016f, thick + 0.0018f, bd))
                               * (1.0f - sstep(0.86f, 1.10f, std::fabs(bx)));
                col = mix3(col, recipe.brow_color * 0.88f, bm * 0.96f);
            }
        }

        // --- D. Delicate Anime Nose Tip Shadow & Pinpoint Highlight (Cleanly below lower eye rim at v = 0.365!) ---
        {
            const float nx = (sx - 0.004f) / 0.010f;
            const float ny = (v - 0.365f) / 0.014f;
            const float nr = std::sqrt(nx * nx + ny * ny);
            const float ns = 1.0f - sstep(0.42f, 1.05f, nr);
            col = mix3(col, nose_shade, ns * 0.58f);

            const float hx_n = (sx + 0.003f) / 0.007f;
            const float hy_n = (v - 0.371f) / 0.009f;
            const float nh = 1.0f - sstep(0.35f, 1.00f, std::sqrt(hx_n * hx_n + hy_n * hy_n));
            col = mix3(col, {1.0f, 0.97f, 0.95f}, nh * 0.42f);
        }

        // --- E. Cute Anime Smile Cleanly Midway Between Nose (0.365) and Chin (0.065) -> v = 0.220 (~17% compact chin!) ---
        {
            const float mx = sx / 0.058f;
            if (std::fabs(mx) < 1.24f) {
                const float mouth_y = 0.220f + 0.014f * (mx * mx) - 0.003f * (1.0f - mx * mx);
                const float md = std::fabs(v - mouth_y);
                const float m_len = 1.0f - sstep(0.76f, 1.06f, std::fabs(mx));
                const float m_thick = lerp_f(0.0102f, 0.0050f, std::fabs(mx));
                const float m_line = (1.0f - sstep(m_thick - 0.0024f, m_thick + 0.0028f, md)) * m_len;
                const float lx_n = sx / 0.042f;
                const float ly_n = (v - (mouth_y - 0.011f)) / 0.015f;
                const float lip_g = (1.0f - sstep(0.30f, 1.05f, std::sqrt(lx_n * lx_n + ly_n * ly_n)));
                col = mix3(col, lip_blush, lip_g * 0.60f);
                col = mix3(col, recipe.lip_color, m_line * 0.96f);
            }
        }

        return col;
    };

    // 2x2 Supersampling for razor-sharp anti-aliased eyelashes, luminous irises & lips!
    static constexpr float kOff[2] = {0.25f, 0.75f};
    for (uint32_t py = 0; py < img.height; ++py) {
        for (uint32_t px = 0; px < img.width; ++px) {
            Vec3 acc{0.0f, 0.0f, 0.0f};
            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    const float u = (static_cast<float>(px) + kOff[sx]) / static_cast<float>(img.width);
                    const float v = (static_cast<float>(py) + kOff[sy]) / static_cast<float>(img.height);
                    acc = acc + eval_face_pixel(u, v);
                }
            }
            acc = acc * 0.25f;
            const std::size_t idx = (static_cast<std::size_t>(py) * static_cast<std::size_t>(img.width) +
                                     static_cast<std::size_t>(px)) * 4u;
            img.pixels[idx + 0u] = static_cast<uint8_t>(clamp_val(acc.x * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 1u] = static_cast<uint8_t>(clamp_val(acc.y * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 2u] = static_cast<uint8_t>(clamp_val(acc.z * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 3u] = 255u;
        }
    }
    return img;
}

// =============================================================================
// 1a. Procedural 128x128 2D SDF Face Shadow Threshold Map (Genshin-Style NPR!)
//     Authored for light incidence from +X (u = 1) sweeping shadow from -X (u = 0).
//     Shader flips sample U horizontally when light comes from -X side.
//     Encodes brow/eye luminous bridge, nose-bridge/tip shadow cusp, graceful
//     cheekbone S-curve, and compact V-chin sweep — ZERO external image files!
// =============================================================================
[[nodiscard]] inline ProceduralFaceImage generate_anime_face_sdf_shadow_map() {
    ProceduralFaceImage img{};
    img.width = 128u;
    img.height = 128u;
    img.pixels.resize(static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height) * 4u, 255u);

    auto sstep = [](float e0, float e1, float x) noexcept -> float {
        const float t = clamp_val((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };

    for (uint32_t py = 0; py < img.height; ++py) {
        const float v = (static_cast<float>(py) + 0.5f) / static_cast<float>(img.height);

        // Vertical anime face shadow contour shaping
        const float temple_wrap = -0.055f * sstep(0.60f, 0.92f, v);
        const float eye_bridge  =  0.048f * std::exp(-std::pow((v - 0.500f) / 0.115f, 2.0f));
        const float nose_v      =  std::exp(-std::pow((v - 0.382f) / 0.068f, 2.0f));
        const float cheek_v     =  std::exp(-std::pow((v - 0.245f) / 0.125f, 2.0f));
        const float chin_taper  = -0.058f * sstep(0.18f, 0.03f, v);

        for (uint32_t px = 0; px < img.width; ++px) {
            const float u = (static_cast<float>(px) + 0.5f) / static_cast<float>(img.width);

            // Base horizontal sweep [0.06 .. 0.94] guarantees 0-deg full lit and 180-deg full cel shadow
            const float base_t = 0.06f + 0.88f * u;
            // Nose-ridge shadow cusp (crisp anime nose shadow triangle on side lighting)
            const float nose_cusp = -0.082f * nose_v * std::exp(-std::pow((u - 0.465f) / 0.095f, 2.0f));
            // Graceful anime cheek-to-jaw cel shadow sweep on the far cheek
            const float cheek_curve = -0.044f * cheek_v * (1.0f - sstep(0.32f, 0.68f, u));

            const float thresh = clamp_val(
                base_t + temple_wrap + eye_bridge + nose_cusp + cheek_curve + chin_taper,
                0.04f, 0.96f);
            const uint8_t byte_val = static_cast<uint8_t>(clamp_val(thresh * 255.0f + 0.5f, 0.0f, 255.0f));

            const std::size_t idx = (static_cast<std::size_t>(py) * static_cast<std::size_t>(img.width) +
                                     static_cast<std::size_t>(px)) * 4u;
            img.pixels[idx + 0u] = byte_val;
            img.pixels[idx + 1u] = byte_val;
            img.pixels[idx + 2u] = byte_val;
            img.pixels[idx + 3u] = 255u;
        }
    }
    return img;
}

// =============================================================================
// 1b. Procedural 256x256 RGBA8 Greasy Mustachioed Uncle Bunny Face Texture (v0.1.13!)
//     Thick dark handlebar mustache, cheek/jaw stubble, half-lidded smug/winking
//     confident eyes, crow's-feet smile creases & lopsided greasy-bro grin!
// =============================================================================
[[nodiscard]] inline ProceduralFaceImage generate_greasy_uncle_face_texture() {
    ProceduralFaceImage img{};
    img.width = 256u;
    img.height = 256u;
    img.pixels.resize(static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height) * 4u, 255u);

    auto sstep = [](float e0, float e1, float x) noexcept -> float {
        const float t = clamp_val((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    auto mix3 = [](Vec3 a, Vec3 b, float t) noexcept -> Vec3 {
        const float c = clamp_val(t, 0.0f, 1.0f);
        return {a.x + (b.x - a.x) * c, a.y + (b.y - a.y) * c, a.z + (b.z - a.z) * c};
    };
    auto hash2 = [](float x, float y) noexcept -> float {
        const float s = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
        return s - std::floor(s);
    };

    const Vec3 skin{0.90f, 0.74f, 0.63f};
    const Vec3 blush_oil{0.93f, 0.64f, 0.58f};
    const Vec3 stubble_tint{0.54f, 0.45f, 0.43f};
    const Vec3 hair_dark{0.08f, 0.07f, 0.08f};
    const Vec3 brow_dark{0.10f, 0.08f, 0.09f};
    const Vec3 crease_col{0.64f, 0.46f, 0.39f};

    auto eval_uncle_pixel = [&](float u, float v) noexcept -> Vec3 {
        Vec3 col = skin;
        const float sx = u - 0.50f;
        const float ax = std::fabs(sx);

        // Warm oily forehead & cheek sheen
        const float fore_g = std::exp(-(sx * sx) / 0.025f - std::pow((v - 0.72f) / 0.09f, 2.0f));
        col = mix3(col, {0.98f, 0.87f, 0.78f}, fore_g * 0.25f);
        const float ch_g = std::exp(-std::pow((ax - 0.20f) / 0.085f, 2.0f) - std::pow((v - 0.37f) / 0.055f, 2.0f));
        col = mix3(col, blush_oil, ch_g * 0.32f);

        // Cheek & lower-jaw 5-o'clock shadow stubble!
        {
            const float jaw_band = (1.0f - sstep(0.28f, 0.42f, v)) * sstep(0.06f, 0.14f, v)
                                 * (1.0f - sstep(0.26f, 0.40f, ax));
            if (jaw_band > 0.01f) {
                const float grain = hash2(std::floor(u * 190.0f), std::floor(v * 190.0f));
                const float dots = sstep(0.56f, 0.86f, grain);
                col = mix3(col, stubble_tint, jaw_band * (0.28f + 0.36f * dots));
            }
        }

        // Left Eye (sx < 0): Half-lidded smug confident eye with eyebag & glint!
        // Right Eye (sx > 0): Playful confident WINK (`>`) with crow's-feet creases!
        {
            const float ec_x = 0.155f;
            const float ec_y = 0.485f;
            if (sx <= 0.0f) {
                const float ex = ax - ec_x;
                const float ey = v - ec_y;
                if (std::fabs(ex) < 0.11f && std::fabs(ey) < 0.09f) {
                    const float xn = clamp_val(ex / 0.082f, -1.2f, 1.2f);
                    // Droopy smug half-lidded top lid!
                    const float top_y = 0.018f - 0.008f * xn * xn + 0.006f * xn;
                    const float bot_y = -0.036f * (1.0f - 0.78f * xn * xn);
                    const float in_x = 1.0f - sstep(0.075f, 0.085f, std::fabs(ex));
                    const float in_eye = in_x * (1.0f - sstep(top_y - 0.003f, top_y + 0.003f, ey))
                                              * sstep(bot_y - 0.003f, bot_y + 0.003f, ey);
                    if (in_eye > 0.001f) {
                        Vec3 er{0.96f, 0.95f, 0.93f};
                        const float ir = std::sqrt(std::pow((ex + 0.008f) / 0.032f, 2.0f) + std::pow((ey + 0.004f) / 0.032f, 2.0f));
                        er = mix3(er, {0.14f, 0.10f, 0.09f}, 1.0f - sstep(0.82f, 1.02f, ir));
                        const float hl = 1.0f - sstep(0.60f, 1.0f, std::sqrt(std::pow((ex - 0.004f) / 0.009f, 2.0f) + std::pow((ey - 0.006f) / 0.009f, 2.0f)));
                        er = mix3(er, {1.0f, 1.0f, 1.0f}, hl * 0.95f);
                        col = mix3(col, er, in_eye);
                    }
                    // Heavy confident upper lid line + tired uncle under-eye bag
                    const float lid = (1.0f - sstep(0.006f, 0.011f, std::fabs(ey - (top_y + 0.004f)))) * in_x;
                    col = mix3(col, hair_dark, lid * 0.95f);
                    const float bag = (1.0f - sstep(0.002f, 0.007f, std::fabs(ey - (bot_y - 0.016f)))) * in_x;
                    col = mix3(col, crease_col, bag * 0.55f);
                }
            } else {
                // Smug playful WINK eye on right (+X)
                const float ex = ax - ec_x;
                const float ey = v - (ec_y - 0.004f);
                const float xn = clamp_val(ex / 0.082f, -1.2f, 1.2f);
                const float wink_y = 0.016f * (1.0f - xn * xn) - 0.010f * std::fabs(xn);
                const float wm = (1.0f - sstep(0.0065f, 0.0115f, std::fabs(ey - wink_y)))
                               * (1.0f - sstep(0.84f, 1.05f, std::fabs(xn)));
                col = mix3(col, hair_dark, wm * 0.96f);
                // Crow's-feet laugh lines at outer corner
                if (ex > 0.068f && ex < 0.115f && std::fabs(ey) < 0.036f) {
                    const float cf1 = 1.0f - sstep(0.002f, 0.005f, std::fabs(ey - (ex - 0.07f) * 0.45f));
                    const float cf2 = 1.0f - sstep(0.002f, 0.005f, std::fabs(ey + (ex - 0.07f) * 0.45f));
                    col = mix3(col, crease_col, clamp_val(cf1 + cf2, 0.0f, 1.0f) * 0.60f);
                }
            }
        }

        // Thick Expressive Arched Uncle Eyebrows (right brow cocked smugly higher!)
        {
            const float bx = (ax - 0.155f) / 0.095f;
            if (std::fabs(bx) < 1.12f) {
                const float cock = (sx > 0.0f) ? 0.022f : -0.008f;
                const float by = 0.578f + cock + 0.018f * (1.0f - bx * bx) - 0.008f * bx;
                const float thick = lerp_f(0.018f, 0.009f, std::fabs(bx));
                const float bm = (1.0f - sstep(thick - 0.003f, thick + 0.003f, std::fabs(v - by)))
                               * (1.0f - sstep(0.85f, 1.08f, std::fabs(bx)));
                col = mix3(col, brow_dark, bm * 0.96f);
            }
        }

        // Prominent Nose Bridge & Bulb Shadow
        {
            const float nd = std::sqrt(std::pow(sx / 0.034f, 2.0f) + std::pow((v - 0.375f) / 0.022f, 2.0f));
            col = mix3(col, crease_col, (1.0f - sstep(0.55f, 1.05f, nd)) * 0.34f);
        }

        // Thick Dark Handlebar / Chevron Mustache (v ~ 0.28..0.35, spans ax in [0, 0.145]!)
        {
            const float mx = ax / 0.140f;
            if (mx < 1.15f) {
                const float my_center = 0.312f - 0.026f * mx * mx + 0.016f * sstep(0.76f, 1.12f, mx);
                const float m_half_h = lerp_f(0.034f, 0.010f, std::pow(clamp_val(mx, 0.0f, 1.0f), 1.15f));
                const float m_mask = (1.0f - sstep(m_half_h - 0.005f, m_half_h + 0.005f, std::fabs(v - my_center)))
                                   * (1.0f - sstep(0.92f, 1.10f, mx));
                const float bristles = 0.85f + 0.15f * std::sin(u * 260.0f);
                col = mix3(col, hair_dark * bristles, m_mask * 0.98f);
            }
        }

        // Confident Lopsided Smug Grin peeking right under the mustache (with gleaming white tooth flash!)
        {
            const float gx = (sx - 0.016f) / 0.072f;
            if (std::fabs(gx) < 1.10f) {
                const float smile_y = 0.236f + 0.022f * gx + 0.016f * gx * gx;
                const float tooth_m = (1.0f - sstep(0.010f, 0.015f, std::fabs(v - smile_y)))
                                    * (1.0f - sstep(0.68f, 0.96f, std::fabs(gx)));
                const float border_m = (1.0f - sstep(0.014f, 0.019f, std::fabs(v - smile_y)))
                                     * (1.0f - sstep(0.76f, 1.02f, std::fabs(gx)));
                col = mix3(col, {0.42f, 0.18f, 0.18f}, border_m * 0.85f);
                col = mix3(col, {0.98f, 0.98f, 0.95f}, tooth_m * 0.92f);
            }
        }

        // Goatee soul-patch right under lower lip
        {
            const float gd = std::sqrt(std::pow(sx / 0.030f, 2.0f) + std::pow((v - 0.172f) / 0.024f, 2.0f));
            col = mix3(col, hair_dark, (1.0f - sstep(0.65f, 1.05f, gd)) * 0.82f);
        }

        return col;
    };

    static constexpr float kOff[2] = {0.25f, 0.75f};
    for (uint32_t py = 0; py < img.height; ++py) {
        for (uint32_t px = 0; px < img.width; ++px) {
            Vec3 acc{0.0f, 0.0f, 0.0f};
            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    const float u = (static_cast<float>(px) + kOff[sx]) / static_cast<float>(img.width);
                    const float v = (static_cast<float>(py) + kOff[sy]) / static_cast<float>(img.height);
                    acc = acc + eval_uncle_pixel(u, v);
                }
            }
            acc = acc * 0.25f;
            const std::size_t idx = (static_cast<std::size_t>(py) * static_cast<std::size_t>(img.width) +
                                     static_cast<std::size_t>(px)) * 4u;
            img.pixels[idx + 0u] = static_cast<uint8_t>(clamp_val(acc.x * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 1u] = static_cast<uint8_t>(clamp_val(acc.y * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 2u] = static_cast<uint8_t>(clamp_val(acc.z * 255.0f + 0.5f, 0.0f, 255.0f));
            img.pixels[idx + 3u] = 255u;
        }
    }
    return img;
}

// =============================================================================
// 2. Curved, Flat, Tapered Lenticular Cubic-Bezier Hair Ribbon (`add_hair_ribbon`)
//    Zero cylindrical sticks! Tags vertices with uv = {2.0f, t} for anime hair sheen!
// =============================================================================
inline void add_hair_ribbon(
    MeshData& m,
    Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3,
    Vec3 outward_hint,
    float w_root, float w_mid, float w_tip,
    float thickness,
    int segs,
    Vec4 col_root,
    Vec4 col_tip,
    bool eyebrow_translucent = false)
{
    segs = std::max(4, segs);
    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
    const float hair_ch_u = eyebrow_translucent ? 2.35f : 2.0f;

    // Emit 4-vertex lenticular cross-section rings (front ridge, +side, back ridge, -side)
    for (int i = 0; i <= segs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segs);
        const Vec3 c = eval_cubic_bezier(p0, p1, p2, p3, t);
        const Vec3 tang = normalize_safe(eval_cubic_bezier_deriv(p0, p1, p2, p3, t), {0.0f, -1.0f, 0.0f});

        // Smooth width profile: root -> mid fullness -> razor-clean anime hair tip!
        const float hw = (t < 0.45f)
            ? lerp_f(w_root, w_mid, bunny_sdf::smoothstep_f(0.0f, 0.45f, t))
            : lerp_f(w_mid, w_tip, std::pow((t - 0.45f) / 0.55f, 1.15f));
        const float ht = std::fmax(0.0012f, thickness * (1.0f - 0.78f * t * t));

        Vec3 out_n = normalize_safe(outward_hint - tang * dot(outward_hint, tang), {0.0f, 0.0f, 1.0f});
        if (length_sq(out_n) < 0.01f) {
            out_n = normalize_safe(cross(tang, {1.0f, 0.0f, 0.0f}), {0.0f, 0.0f, 1.0f});
        }
        const Vec3 side_b = normalize_safe(cross(tang, out_n), {1.0f, 0.0f, 0.0f});
        out_n = normalize_safe(cross(side_b, tang), out_n);

        const Vec4 col{
            lerp_f(col_root.x, col_tip.x, t),
            lerp_f(col_root.y, col_tip.y, t),
            lerp_f(col_root.z, col_tip.z, t),
            1.0f
        };
        const Vec2 uv{hair_ch_u, t}; // Silky Bezier Hair Ribbon channel (2.35 => eyebrow-translucent bangs!)

        // 4 lenticular vertices per ring (smooth normals tilted gently outward for silky light wrap!)
        m.vertices.push_back({c + out_n * ht,   out_n,                                             col, uv});
        m.vertices.push_back({c + side_b * hw,  normalize_safe(side_b * 0.75f + out_n * 0.66f, side_b), col, uv});
        m.vertices.push_back({c - out_n * ht,   out_n * -1.0f,                                     col, uv});
        m.vertices.push_back({c - side_b * hw,  normalize_safe(side_b * -0.75f + out_n * 0.66f, side_b * -1.0f), col, uv});
    }

    for (int i = 0; i < segs; ++i) {
        const uint32_t r0 = base_v + static_cast<uint32_t>(i * 4);
        const uint32_t r1 = r0 + 4u;
        for (uint32_t k = 0; k < 4u; ++k) {
            const uint32_t kn = (k + 1u) & 3u;
            m.indices.push_back(r0 + k);  m.indices.push_back(r1 + k);  m.indices.push_back(r1 + kn);
            m.indices.push_back(r0 + k);  m.indices.push_back(r1 + kn); m.indices.push_back(r0 + kn);
        }
    }
    // Cleanly close sharp anime hair tip cap
    const uint32_t tip_center = static_cast<uint32_t>(m.vertices.size());
    const Vec3 tip_t = normalize_safe(eval_cubic_bezier_deriv(p0, p1, p2, p3, 1.0f), {0.0f, -1.0f, 0.0f});
    m.vertices.push_back({p3 + tip_t * 0.004f, tip_t, col_tip, {hair_ch_u, 1.0f}});
    const uint32_t last_r = base_v + static_cast<uint32_t>(segs * 4);
    for (uint32_t k = 0; k < 4u; ++k) {
        const uint32_t kn = (k + 1u) & 3u;
        m.indices.push_back(last_r + k); m.indices.push_back(tip_center); m.indices.push_back(last_r + kn);
    }
}

// =============================================================================
// 3. Smooth Multi-Segment Curved Bunny Ear Blade (ZERO Bulky Spherical Hinge Ball!)
// =============================================================================
inline void add_bunny_ear_blade(
    MeshData& m,
    Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3,
    Vec3 front_hint,
    float max_half_w,
    float max_thick,
    Vec4 outer_col,
    Vec4 inner_col)
{
    static constexpr int kSegs = 14;
    static constexpr int kRing = 12;

    // Helper sweeps either the outer glossy black ear shell OR the slightly narrower recessed white inner ear!
    auto emit_ear_shell = [&](float w_scale, float t_scale, float front_offset, Vec4 col, float gloss, float t_start, float t_end) {
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
        Vec3 prev_t = normalize_safe(eval_cubic_bezier_deriv(p0, p1, p2, p3, t_start), {0.0f, 1.0f, 0.0f});
        Vec3 fwd = normalize_safe(front_hint - prev_t * dot(front_hint, prev_t), {0.0f, 0.0f, 1.0f});
        Vec3 side = normalize_safe(cross(prev_t, fwd), {1.0f, 0.0f, 0.0f});
        fwd = normalize_safe(cross(side, prev_t), fwd);

        for (int i = 0; i <= kSegs; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(kSegs);
            const float t = lerp_f(t_start, t_end, u);
            const Vec3 c = eval_cubic_bezier(p0, p1, p2, p3, t);
            const Vec3 tang = normalize_safe(eval_cubic_bezier_deriv(p0, p1, p2, p3, t), prev_t);
            // Smooth parallel-transport frame so drooped ear arch stays untwisted & continuous!
            fwd = normalize_safe(fwd - tang * dot(fwd, tang), fwd);
            side = normalize_safe(cross(tang, fwd), side);
            fwd = normalize_safe(cross(side, tang), fwd);
            prev_t = tang;

            // Classic bunny-ear silhouette: slender base -> full mid-blade -> soft rounded ear tip!
            const float prof = std::sin(clamp_val(u, 0.0f, 1.0f) * kPi * 0.90f + 0.24f);
            const float tip_close = std::sqrt(std::fmax(0.0f, 1.0f - std::pow(std::fmax(0.0f, (u - 0.78f) / 0.22f), 2.0f)));
            const float env = std::fmax(0.06f, prof * tip_close);
            const float hw = max_half_w * w_scale * env;
            const float ht = max_thick * t_scale * (0.45f + 0.55f * env);
            const Vec3 ctr = c + fwd * front_offset;

            for (int s = 0; s <= kRing; ++s) {
                const float ang = (static_cast<float>(s) / static_cast<float>(kRing)) * kTwoPi;
                const float ca = std::cos(ang), sa = std::sin(ang);
                // Slight concave front dish on outer shell so inner ear sits naturally nestled!
                const float dish = (front_offset == 0.0f && sa > 0.0f) ? (-0.22f * ht * sa * (1.0f - ca * ca)) : 0.0f;
                const Vec3 pos = ctr + side * (ca * hw) + fwd * (sa * ht + dish);
                const Vec3 nrm = normalize_safe(side * (ca / std::fmax(hw, 0.004f)) +
                                                fwd  * (sa / std::fmax(ht, 0.004f)), fwd);
                m.vertices.push_back({pos, nrm, col, {0.0f, gloss}});
            }
        }

        const uint32_t stride = static_cast<uint32_t>(kRing + 1);
        for (int i = 0; i < kSegs; ++i) {
            for (int s = 0; s < kRing; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u;
                const uint32_t c_idx = a + stride;
                const uint32_t d = c_idx + 1u;
                m.indices.push_back(a); m.indices.push_back(c_idx); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    };

    // Glossy black outer bunny ear blade + recessed matte pure-white inner ear lining
    emit_ear_shell(1.00f, 1.00f, 0.000f, outer_col, 0.88f, 0.00f, 1.00f);
    emit_ear_shell(0.58f, 0.44f, 0.010f, inner_col, 0.12f, 0.08f, 0.88f);
}

// =============================================================================
// 4. Sculpted Anime Head (Flattened Front Facial Plane, Defined Side-Profile
//    Silhouette: Brow -> Petite Nose Tip -> Philtrum -> Lip Ridge -> V-Chin,
//    Recessed Irises Relative to Upper Eyelid & 3D Curved Upper Eyelashes!)
// =============================================================================
// =============================================================================
// 4-NG. Genshin-Grade Next-Generation Sculpted Anime Head (`NextGenAnime`)
//       - True carved concave 3D eye sockets + separate recessed curved inner
//         eyeball/iris layer (~4.2 mm parallax depth behind upper eyelid rim!)
//       - Crisp thicker 3D sweeping upper eyelashes + feline outer lash accents
//         + delicate 3D upper eyelid fold geometry
//       - Softer balanced jawline, petite upturned side-profile nose & smooth
//         ellipsoid normal blending (zero harsh triangular shadows!)
// =============================================================================
inline void append_sculpted_anime_head_nextgen(MeshData& m, Vec3 head_c, const BunnyHeadRecipe& recipe) {
    static constexpr int kLat = 44;
    static constexpr int kLon = 60;
    static constexpr float kFaceSpanRad = 1.15f;

    auto eval_ng_surface = [&](float lat_t, float lon_t, bool with_socket_recess = true) noexcept -> Vec3 {
        const float phi = -0.5f * kPi + lat_t * kPi;
        const float theta = -kPi + lon_t * kTwoPi;
        const float cp = std::cos(phi);
        const float sp = std::sin(phi);
        const float st = std::sin(theta);
        const float ct = std::cos(theta);
        const float abs_th = std::fabs(theta);

        // Balanced Genshin-grade anime cranium with softer rounded-V jaw & smooth jaw-to-ear sweep!
        float rx = 0.095f;
        float ry = 0.104f;
        float rz = 0.098f;

        const float lower_t = bunny_sdf::smoothstep_f(-0.12f, -0.94f, sp);
        const float jaw_curve = std::pow(lower_t, 1.20f);
        rx *= (1.0f - 0.27f * jaw_curve);
        rz *= (1.0f - 0.13f * jaw_curve);
        const float chin_lift = 0.0068f * bunny_sdf::smoothstep_f(-0.56f, -0.98f, sp);

        // Gentle cheek fullness across mid-lower cheeks (soft appealing 3/4 contour!)
        const float cheek_ang = std::exp(-std::pow((abs_th - 0.72f) / 0.36f, 2.0f));
        const float cheek_y   = std::exp(-std::pow((sp + 0.22f) / 0.28f, 2.0f));
        const float cheek_puff = 0.0056f * cheek_ang * cheek_y;

        // Smooth softly-flattened front facial plane avoiding spherical bloat while keeping natural cheeks
        const float front_plane_mask =
            (1.0f - bunny_sdf::smoothstep_f(0.32f, 0.74f, abs_th))
          * bunny_sdf::smoothstep_f(-0.88f, -0.50f, sp)
          * (1.0f - bunny_sdf::smoothstep_f(0.28f, 0.66f, sp))
          * bunny_sdf::smoothstep_f(0.35f, 0.78f, ct);
        const float ct_flat = lerp_f(ct, 0.882f + 0.062f * ct, 0.62f * front_plane_mask);

        const float front_half = bunny_sdf::smoothstep_f(0.45f, 0.88f, ct);
        const float center_wide = std::exp(-std::pow(theta / 0.28f, 2.0f)) * front_half;

        // Subtle brow hood, delicate petite upturned anime nose silhouette, soft cupid's-bow lips
        const float brow_ridge = 0.0040f
            * std::exp(-std::pow((sp - 0.15f) / 0.15f, 2.0f))
            * std::exp(-std::pow(theta / 0.54f, 2.0f)) * front_half;
        const float nose_bridge = 0.0052f
            * std::exp(-std::pow((sp + 0.18f) / 0.13f, 2.0f))
            * std::exp(-std::pow(theta / 0.092f, 2.0f))
            * bunny_sdf::smoothstep_f(0.55f, 0.90f, ct);
        const float nose_dy = sp + 0.295f;
        const float nose_sigma = (nose_dy >= 0.0f) ? 0.074f : 0.042f;
        const float nose_tip = 0.0124f
            * std::exp(-std::pow(nose_dy / nose_sigma, 2.0f))
            * std::exp(-std::pow(theta / 0.090f, 2.0f))
            * bunny_sdf::smoothstep_f(0.60f, 0.92f, ct);
        const float philtrum_dip = -0.0038f
            * std::exp(-std::pow((sp + 0.420f) / 0.068f, 2.0f)) * center_wide;
        const float upper_lip = 0.0048f
            * std::exp(-std::pow((sp + 0.520f) / 0.052f, 2.0f))
            * std::exp(-std::pow(theta / 0.20f, 2.0f)) * front_half;
        const float lower_lip = 0.0054f
            * std::exp(-std::pow((sp + 0.600f) / 0.056f, 2.0f))
            * std::exp(-std::pow(theta / 0.18f, 2.0f)) * front_half;
        const float sublip_dip = -0.0028f
            * std::exp(-std::pow((sp + 0.685f) / 0.064f, 2.0f)) * center_wide;
        const float chin_fwd = 0.0086f
            * bunny_sdf::smoothstep_f(-0.58f, -0.90f, sp)
            * std::exp(-std::pow(theta / 0.48f, 2.0f)) * std::fmax(0.0f, ct);

        // True Curved Concave Orbital Eye Socket + Sculpted Upper Eyelid Overhang!
        float eye_depth = 0.0f;
        if (with_socket_recess) {
            const float eye_socket = std::exp(-std::pow((abs_th - 0.409f) / 0.205f, 2.0f))
                                   * std::exp(-std::pow((sp + 0.102f) / 0.145f, 2.0f)) * front_half;
            const float upper_lid_hood = std::exp(-std::pow((abs_th - 0.409f) / 0.220f, 2.0f))
                                       * std::exp(-std::pow((sp - 0.052f) / 0.068f, 2.0f)) * front_half;
            const float lower_lid_rim  = std::exp(-std::pow((abs_th - 0.409f) / 0.195f, 2.0f))
                                       * std::exp(-std::pow((sp + 0.225f) / 0.052f, 2.0f)) * front_half;
            eye_depth = -0.0062f * eye_socket + 0.0034f * upper_lid_hood + 0.0014f * lower_lid_rim;
        }

        const float x = (rx + cheek_puff) * cp * st;
        const float y = ry * sp + chin_lift;
        const float z = (rz + cheek_puff * 0.42f) * cp * ct_flat
                      + brow_ridge + nose_bridge + nose_tip
                      + philtrum_dip + upper_lip + lower_lip + sublip_dip + chin_fwd + eye_depth;
        return head_c + Vec3{x, y, z};
    };

    auto eval_face_uv_to_surf = [&](float face_u, float face_v, bool with_socket = true) noexcept -> Vec3 {
        const float theta = (face_u - 0.50f) * (2.0f * kFaceSpanRad);
        const float sp = clamp_val((face_v - 0.50f) / 0.54f - 0.02f, -0.95f, 0.95f);
        const float phi = std::asin(sp);
        const float lat_t = (phi + 0.5f * kPi) / kPi;
        const float lon_t = (theta + kPi) / kTwoPi;
        return eval_ng_surface(lat_t, lon_t, with_socket);
    };

    auto is_inside_eye_aperture = [&](float face_u, float face_v) noexcept -> bool {
        const float ax = std::fabs(face_u - 0.50f);
        const float ex = ax - NextGenEyeSpec::kCenterX;
        const float ey = face_v - NextGenEyeSpec::kCenterY;
        if (std::fabs(ex) >= NextGenEyeSpec::kHalfW * 0.88f) return false;
        const float xn = clamp_val(ex / NextGenEyeSpec::kHalfW, -1.0f, 1.0f);
        return (ey > NextGenEyeSpec::arch_bot(xn) + 0.0035f) &&
               (ey < NextGenEyeSpec::arch_top(xn) - 0.0035f);
    };

    // 1. Outer Sculpted Anime Head Shell (with true carved almond eye socket openings!)
    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
    std::vector<Vec2> grid_fuv(static_cast<std::size_t>((kLat + 1) * (kLon + 1)));
    const uint32_t stride = static_cast<uint32_t>(kLon + 1);

    for (int i = 0; i <= kLat; ++i) {
        const float lat_t = static_cast<float>(i) / static_cast<float>(kLat);
        const float phi = -0.5f * kPi + lat_t * kPi;
        const float sp = std::sin(phi);
        const float face_v = clamp_val(0.50f + (sp + 0.02f) * 0.54f, 0.02f, 0.98f);

        for (int j = 0; j <= kLon; ++j) {
            const float lon_t = static_cast<float>(j) / static_cast<float>(kLon);
            const float theta = -kPi + lon_t * kTwoPi;
            const float ct = std::cos(theta);

            const Vec3 p = eval_ng_surface(lat_t, lon_t, true);
            const float dl = 0.004f;
            const Vec3 d_lat = eval_ng_surface(clamp_val(lat_t + dl, 0.001f, 0.999f), lon_t, true)
                             - eval_ng_surface(clamp_val(lat_t - dl, 0.001f, 0.999f), lon_t, true);
            const Vec3 d_lon = eval_ng_surface(lat_t, lon_t + dl, true)
                             - eval_ng_surface(lat_t, lon_t - dl, true);
            Vec3 n_geom = normalize_safe(cross(d_lat, d_lon), normalize_safe(p - head_c, {0.0f, 1.0f, 0.0f}));
            if (dot(n_geom, p - head_c) < 0.0f) n_geom = n_geom * -1.0f;

            // Smooth Ellipsoid Anime Face Normal Blending: eliminates harsh triangular cel shadows across cheeks & nose!
            const Vec3 rel = p - head_c;
            const Vec3 n_guide = normalize_safe({rel.x / 0.098f, rel.y / 0.112f, rel.z / 0.104f}, n_geom);
            const float front_mask = bunny_sdf::smoothstep_f(0.18f, 0.62f, ct)
                                   * bunny_sdf::smoothstep_f(-0.92f, -0.58f, sp)
                                   * (1.0f - bunny_sdf::smoothstep_f(0.38f, 0.72f, sp));
            const float nose_lip_keep =
                std::exp(-std::pow(theta / 0.14f, 2.0f)) *
                (std::exp(-std::pow((sp + 0.295f) / 0.09f, 2.0f)) +
                 0.65f * std::exp(-std::pow((sp + 0.560f) / 0.10f, 2.0f)));
            const float blend_w = clamp_val(0.74f * front_mask * (1.0f - 0.48f * clamp_val(nose_lip_keep, 0.0f, 1.0f)), 0.0f, 0.78f);
            const Vec3 nrm = normalize_safe(lerp_v3(n_geom, n_guide, blend_w), n_guide);

            const float face_u = clamp_val(0.50f + theta / (2.0f * kFaceSpanRad), 0.02f, 0.98f);
            grid_fuv[static_cast<std::size_t>(i) * stride + static_cast<std::size_t>(j)] = {face_u, face_v};
            m.vertices.push_back({p, nrm, recipe.skin_color, {-1.0f - face_u, face_v}});
        }
    }

    for (int i = 0; i < kLat; ++i) {
        for (int j = 0; j < kLon; ++j) {
            const std::size_t g00 = static_cast<std::size_t>(i) * stride + static_cast<std::size_t>(j);
            const std::size_t g11 = static_cast<std::size_t>(i + 1) * stride + static_cast<std::size_t>(j + 1);
            const Vec2 fc = (grid_fuv[g00] + grid_fuv[g11]) * 0.5f;
            // Carve true concave eye aperture opening strictly on front face hemisphere!
            if (j >= kLon / 4 && j < (3 * kLon) / 4 && is_inside_eye_aperture(fc.x, fc.y)) {
                continue;
            }
            const uint32_t a = base_v + static_cast<uint32_t>(g00);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }

    // 2. Separate Recessed Curved Inner Eyeball / Iris Layer (~4.2 mm Parallax Depth Behind Eyelid Rim!)
    //    Spans slightly wider than the carved almond opening so turning to 3/4 or profile shows authentic
    //    3D depth & iris parallax inside the eyelids with ZERO edge gaps!
    {
        static constexpr int kEU = 14;
        static constexpr int kEV = 12;
        for (float sx : {-1.0f, 1.0f}) {
            const uint32_t eb = static_cast<uint32_t>(m.vertices.size());
            for (int iv = 0; iv <= kEV; ++iv) {
                const float tv = static_cast<float>(iv) / static_cast<float>(kEV); // 0=bot, 1=top
                for (int iu = 0; iu <= kEU; ++iu) {
                    const float tu = static_cast<float>(iu) / static_cast<float>(kEU); // 0=inner, 1=outer
                    const float xn = lerp_f(-1.12f, 1.12f, tu);
                    const float ex = xn * NextGenEyeSpec::kHalfW;
                    const float y_lo = NextGenEyeSpec::arch_bot(clamp_val(xn, -1.0f, 1.0f)) - 0.018f;
                    const float y_hi = NextGenEyeSpec::arch_top(clamp_val(xn, -1.0f, 1.0f)) + 0.018f;
                    const float ey = lerp_f(y_lo, y_hi, tv);
                    const float face_u = clamp_val(0.50f + sx * (NextGenEyeSpec::kCenterX + ex), 0.02f, 0.98f);
                    const float face_v = clamp_val(NextGenEyeSpec::kCenterY + ey, 0.02f, 0.98f);

                    const Vec3 p_base = eval_face_uv_to_surf(face_u, face_v, false);
                    const Vec3 n_out  = normalize_safe(p_base - head_c, {0.0f, 0.0f, 1.0f});
                    // Subtle convex eyeball dome seated ~4.4 mm recessed behind the sculpted eyelid rim!
                    const float du_c = (tu - 0.5f) * 2.0f;
                    const float dv_c = (tv - 0.5f) * 2.0f;
                    const float dome_bulge = 0.0020f * std::fmax(0.0f, 1.0f - (du_c * du_c * 0.55f + dv_c * dv_c * 0.55f));
                    const Vec3 p_eye = p_base - n_out * (0.0056f - dome_bulge);
                    const Vec3 n_eye = normalize_safe(n_out + Vec3{sx * du_c * 0.14f, dv_c * 0.12f, 0.0f}, n_out);
                    m.vertices.push_back({p_eye, n_eye, recipe.skin_color, {-1.0f - face_u, face_v}});
                }
            }
            const uint32_t e_stride = static_cast<uint32_t>(kEU + 1);
            for (int iv = 0; iv < kEV; ++iv) {
                for (int iu = 0; iu < kEU; ++iu) {
                    const uint32_t a = eb + static_cast<uint32_t>(iv) * e_stride + static_cast<uint32_t>(iu);
                    const uint32_t b = a + 1u, c = a + e_stride, d = c + 1u;
                    if (sx > 0.0f) {
                        m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                    } else {
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                        m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    }
                }
            }

            // 2b. Smooth Sculpted Eyelid Socket Rim Bevel sealing outer skin cleanly inward to the recessed eyeball!
            static constexpr int kRimSegs = 22;
            const Vec4 lid_rim_col{
                recipe.skin_color.x * 0.90f, recipe.skin_color.y * 0.80f, recipe.skin_color.z * 0.82f, 1.0f
            };
            const uint32_t rb = static_cast<uint32_t>(m.vertices.size());
            for (int s = 0; s <= kRimSegs; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRimSegs));
                const float xn = std::cos(ang) * 0.92f;
                const float sy = std::sin(ang);
                const float y_c = 0.5f * (NextGenEyeSpec::arch_top(xn) + NextGenEyeSpec::arch_bot(xn));
                const float y_h = 0.5f * (NextGenEyeSpec::arch_top(xn) - NextGenEyeSpec::arch_bot(xn));
                const float face_u = clamp_val(0.50f + sx * (NextGenEyeSpec::kCenterX + xn * NextGenEyeSpec::kHalfW), 0.02f, 0.98f);
                const float face_v = clamp_val(NextGenEyeSpec::kCenterY + y_c + sy * y_h, 0.02f, 0.98f);
                const Vec3 p_outer = eval_face_uv_to_surf(face_u, face_v, true);
                const Vec3 n_out   = normalize_safe(p_outer - head_c, {0.0f, 0.0f, 1.0f});
                const Vec3 p_inner = eval_face_uv_to_surf(face_u, face_v, false) - n_out * 0.0052f;
                const Vec3 wall_n  = normalize_safe(Vec3{-sx * xn * 0.45f, -sy * 0.85f, 0.35f}, n_out);
                m.vertices.push_back({p_outer, n_out,  recipe.skin_color, {-1.0f - face_u, face_v}});
                m.vertices.push_back({p_inner, wall_n, lid_rim_col,       {0.0f, 0.14f}});
            }
            for (int s = 0; s < kRimSegs; ++s) {
                const uint32_t a = rb + static_cast<uint32_t>(s * 2);
                const uint32_t b = a + 1u, c = a + 2u, d = a + 3u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }
    }

    // Soft sculpted anime ears tucked cleanly at sides
    const std::size_t se = m.vertices.size();
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({head_c.x + sx * 0.093f, head_c.y - 0.015f, head_c.z - 0.008f},
                        {0.0125f, 0.0215f, 0.0135f}, 5, 6, recipe.skin_color, 0.0f, sx * -0.24f, sx * 0.15f);
    }
    bunny_sdf::tag_accessory_range(m, se, 0.16f);

    // 3. Crisp, Thicker 3D Sweeping Upper Eyelashes + Upturned Outer Wing + Delicate 3D Eyelid Fold!
    {
        const Vec4 lash_3d_col{0.048f, 0.036f, 0.082f, 1.0f};
        const Vec4 fold_col{
            recipe.skin_color.x * 0.82f, recipe.skin_color.y * 0.68f, recipe.skin_color.z * 0.68f, 1.0f
        };
        static constexpr int kLashSegs = 16;
        for (float sx : {-1.0f, 1.0f}) {
            const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kLashSegs; ++i) {
                const float u_seg = static_cast<float>(i) / static_cast<float>(kLashSegs);
                const float xn = lerp_f(-0.95f, 1.24f, u_seg);
                const float face_u = 0.50f + sx * (NextGenEyeSpec::kCenterX + xn * NextGenEyeSpec::kHalfW);
                const float arch_top = NextGenEyeSpec::arch_top(xn);
                const float wing_lift = 0.028f * bunny_sdf::smoothstep_f(0.62f, 1.26f, xn);
                const float face_v = NextGenEyeSpec::kCenterY + arch_top + 0.0045f + wing_lift;

                const Vec3 p_surf = eval_face_uv_to_surf(face_u, face_v, true);
                const Vec3 n_out = normalize_safe(p_surf - head_c, {0.0f, 0.0f, 1.0f});
                const float env = std::sin(u_seg * kPi * 0.90f + 0.14f);
                const float wing_boost = 1.0f + 0.58f * bunny_sdf::smoothstep_f(0.50f, 1.0f, u_seg);
                // Fuller sculptural 3D lash thickness & forward curl hovering cleanly proud of socket rim!
                const float half_h = (0.0018f + 0.0020f * env) * wing_boost;
                const float depth_out = (0.0026f + 0.0028f * env) * wing_boost;
                const Vec3 up_v{0.0f, 1.0f, 0.0f};
                const Vec3 p_base = p_surf + n_out * 0.0008f;
                const Vec3 p_tip  = p_surf + n_out * depth_out + up_v * (0.0020f * wing_boost);

                m.vertices.push_back({p_base - up_v * half_h, normalize_safe(n_out - up_v * 0.5f, n_out), lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_tip,                  n_out,                                      lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_base + up_v * half_h, normalize_safe(n_out + up_v * 0.5f, n_out), lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_surf - n_out * 0.0004f, n_out * -1.0f,                            lash_3d_col, {0.0f, 0.11f}});
            }
            for (int i = 0; i < kLashSegs; ++i) {
                const uint32_t r0 = lb + static_cast<uint32_t>(i * 4);
                const uint32_t r1 = r0 + 4u;
                for (uint32_t k = 0; k < 4u; ++k) {
                    const uint32_t kn = (k + 1u) & 3u;
                    m.indices.push_back(r0 + k); m.indices.push_back(r1 + k); m.indices.push_back(r1 + kn);
                    m.indices.push_back(r0 + k); m.indices.push_back(r1 + kn); m.indices.push_back(r0 + kn);
                }
            }

            // 3 delicate sculpted 3D outer lash flicks fanning gracefully off the outer eye corner!
            for (int fk = 0; fk < 3; ++fk) {
                const float xn = 0.72f + static_cast<float>(fk) * 0.18f;
                const float face_u = 0.50f + sx * (NextGenEyeSpec::kCenterX + xn * NextGenEyeSpec::kHalfW);
                const float face_v = NextGenEyeSpec::kCenterY + NextGenEyeSpec::arch_top(xn)
                                   + 0.0045f + 0.028f * bunny_sdf::smoothstep_f(0.62f, 1.26f, xn);
                const Vec3 p0 = eval_face_uv_to_surf(face_u, face_v, true);
                const Vec3 n_o = normalize_safe(p0 - head_c, {0.0f, 0.0f, 1.0f});
                const Vec3 p1 = p0 + n_o * (0.0052f + fk * 0.0008f) + Vec3{sx * (0.0036f + fk * 0.0014f), 0.0032f + fk * 0.0008f, 0.0f};
                const std::size_t sf = m.vertices.size();
                m.add_tapered_limb(p0, p1, 0.0013f, 0.0003f, 5, lash_3d_col, true);
                for (std::size_t vi = sf; vi < m.vertices.size(); ++vi) m.vertices[vi].uv = {0.0f, 0.11f};
            }

            // Delicate 3D Upper Eyelid Fold Ridge hovering cleanly above the socket rim!
            const uint32_t fb = static_cast<uint32_t>(m.vertices.size());
            static constexpr int kFoldSegs = 10;
            for (int i = 0; i <= kFoldSegs; ++i) {
                const float u_seg = static_cast<float>(i) / static_cast<float>(kFoldSegs);
                const float xn = lerp_f(-0.78f, 0.92f, u_seg);
                const float face_u = 0.50f + sx * (NextGenEyeSpec::kCenterX + xn * NextGenEyeSpec::kHalfW);
                const float face_v = NextGenEyeSpec::kCenterY + NextGenEyeSpec::arch_top(xn)
                                   + 0.026f + 0.005f * (1.0f - xn * xn) + 0.004f * xn;
                const Vec3 p_s = eval_face_uv_to_surf(face_u, face_v, true);
                const Vec3 n_o = normalize_safe(p_s - head_c, {0.0f, 0.0f, 1.0f});
                const float hh = 0.00085f * std::sin(u_seg * kPi);
                const Vec3 up_v{0.0f, 1.0f, 0.0f};
                m.vertices.push_back({p_s + n_o * 0.0007f - up_v * hh, n_o, fold_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_s + n_o * 0.0007f + up_v * hh, n_o, fold_col, {0.0f, 0.11f}});
            }
            for (int i = 0; i < kFoldSegs; ++i) {
                const uint32_t a = fb + static_cast<uint32_t>(i * 2);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 2u); m.indices.push_back(a + 3u);
                m.indices.push_back(a + 0u); m.indices.push_back(a + 3u); m.indices.push_back(a + 1u);
            }
        }
    }
}

inline void append_sculpted_anime_head(MeshData& m, Vec3 head_c, const BunnyHeadRecipe& recipe) {
    if (recipe.face_variant == AnimeFaceVariant::NextGenAnime &&
        recipe.face_style == BunnyFaceStyle::ProceduralAnime) {
        append_sculpted_anime_head_nextgen(m, head_c, recipe);
        return;
    }
    static constexpr int kLat = 34;
    static constexpr int kLon = 48;
    static constexpr float kFaceSpanRad = 1.15f; // +-66 deg front face UV window

    auto eval_head_surface = [&](float lat_t, float lon_t) noexcept -> Vec3 {
        // phi in [-pi/2 (chin), +pi/2 (crown)], theta in [-pi, +pi] (0 = +Z front nose!)
        const float phi = -0.5f * kPi + lat_t * kPi;
        const float theta = -kPi + lon_t * kTwoPi;
        const float cp = std::cos(phi);
        const float sp = std::sin(phi);
        const float st = std::sin(theta);
        const float ct = std::cos(theta);
        const float abs_th = std::fabs(theta);

        // Refined sleek figurine anime cranium & tapered V-jawline (compact lower chin, ZERO wide round jaw!)
        float rx = 0.094f;
        float ry = 0.104f;
        float rz = 0.097f;

        // Graceful tapered anime V-jawline & compact lifted chin below mid-face
        const float lower_t = bunny_sdf::smoothstep_f(-0.14f, -0.92f, sp);
        rx *= (1.0f - 0.39f * lower_t);
        rz *= (1.0f - 0.16f * lower_t);
        const float chin_lift = 0.0085f * bunny_sdf::smoothstep_f(-0.50f, -0.98f, sp);

        // Flatten the front facial plane (|theta| < 0.65 rad) so 3D perspective never bloats cheeks or warps eyes!
        const float front_plane_mask =
            (1.0f - bunny_sdf::smoothstep_f(0.30f, 0.70f, abs_th))
          * bunny_sdf::smoothstep_f(-0.88f, -0.52f, sp)
          * (1.0f - bunny_sdf::smoothstep_f(0.28f, 0.66f, sp))
          * bunny_sdf::smoothstep_f(0.35f, 0.78f, ct);
        const float ct_flat = lerp_f(ct, 0.865f + 0.070f * ct, 0.70f * front_plane_mask);

        // Subtle anime cheek wrap strictly outside the flattened front facial plane (|theta| ~ 48 deg)
        const float cheek_ang = std::exp(-std::pow((abs_th - 0.80f) / 0.34f, 2.0f));
        const float cheek_y   = std::exp(-std::pow((sp + 0.24f) / 0.26f, 2.0f));
        const float cheek_puff = 0.0036f * cheek_ang * cheek_y;

        // --- Defined Anime Side-Profile Silhouette (Visible & Crisp in 3/4 & 90-deg Profile!) ---
        const float front_half = bunny_sdf::smoothstep_f(0.45f, 0.88f, ct);
        const float center_wide = std::exp(-std::pow(theta / 0.28f, 2.0f)) * front_half;

        // 1. Gentle brow ridge above upper eyelid (sp ~ +0.18)
        const float brow_ridge = 0.0040f
            * std::exp(-std::pow((sp - 0.18f) / 0.15f, 2.0f))
            * std::exp(-std::pow(theta / 0.56f, 2.0f))
            * front_half;

        // 2. Crisp small anime nose bridge & upturned petite nose tip (sp ~ -0.27 -> face_v ~ 0.365)
        const float nose_bridge = 0.0046f
            * std::exp(-std::pow((sp + 0.16f) / 0.13f, 2.0f))
            * std::exp(-std::pow(theta / 0.115f, 2.0f))
            * bunny_sdf::smoothstep_f(0.55f, 0.90f, ct);
        const float nose_dy = sp + 0.270f;
        const float nose_sigma = (nose_dy >= 0.0f) ? 0.082f : 0.046f; // Crisp tuck beneath nose tip!
        const float nose_tip = 0.0112f
            * std::exp(-std::pow(nose_dy / nose_sigma, 2.0f))
            * std::exp(-std::pow(theta / 0.105f, 2.0f))
            * bunny_sdf::smoothstep_f(0.60f, 0.92f, ct);

        // 3. Recessed philtrum directly under nose tip & above upper lip (sp ~ -0.405)
        const float philtrum_dip = -0.0040f
            * std::exp(-std::pow((sp + 0.405f) / 0.070f, 2.0f))
            * center_wide;

        // 4. Subtle anime lip ridge aligned with smile (sp ~ -0.535 -> face_v ~ 0.220)
        const float lip_ridge = 0.0044f
            * std::exp(-std::pow((sp + 0.535f) / 0.068f, 2.0f))
            * std::exp(-std::pow(theta / 0.23f, 2.0f))
            * bunny_sdf::smoothstep_f(0.55f, 0.90f, ct);

        // 5. Delicate sub-lip mentolabial hollow (sp ~ -0.655)
        const float sublip_dip = -0.0030f
            * std::exp(-std::pow((sp + 0.655f) / 0.066f, 2.0f))
            * center_wide;

        // 6. Compact forward V-tapered chin point (sp ~ -0.80)
        const float chin_fwd = 0.0096f
            * bunny_sdf::smoothstep_f(-0.54f, -0.88f, sp)
            * std::exp(-std::pow(theta / 0.44f, 2.0f))
            * std::fmax(0.0f, ct);

        // 7. Slightly recessed irises/eye sockets relative to upper eyelid hood + 3D curved eyelashes!
        const float eye_socket = std::exp(-std::pow((abs_th - 0.414f) / 0.21f, 2.0f))
                               * std::exp(-std::pow((sp + 0.072f) / 0.16f, 2.0f))
                               * bunny_sdf::smoothstep_f(0.45f, 0.88f, ct);
        const float upper_lid_hood = std::exp(-std::pow((abs_th - 0.414f) / 0.23f, 2.0f))
                                   * std::exp(-std::pow((sp - 0.072f) / 0.075f, 2.0f))
                                   * bunny_sdf::smoothstep_f(0.45f, 0.88f, ct);
        const float eye_depth = -0.0044f * eye_socket + 0.0022f * upper_lid_hood;

        const float x = (rx + cheek_puff) * cp * st;
        const float y = ry * sp + chin_lift;
        const float z = (rz + cheek_puff * 0.4f) * cp * ct_flat
                      + brow_ridge + nose_bridge + nose_tip
                      + philtrum_dip + lip_ridge + sublip_dip + chin_fwd + eye_depth;
        return head_c + Vec3{x, y, z};
    };

    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= kLat; ++i) {
        const float lat_t = static_cast<float>(i) / static_cast<float>(kLat);
        const float phi = -0.5f * kPi + lat_t * kPi;
        const float sp = std::sin(phi);
        // Map vertical face span sp in [-0.90 (chin), +0.86 (forehead)] -> face_v in [0.02, 0.98]
        const float face_v = clamp_val(0.50f + (sp + 0.02f) * 0.54f, 0.02f, 0.98f);

        for (int j = 0; j <= kLon; ++j) {
            const float lon_t = static_cast<float>(j) / static_cast<float>(kLon);
            const float theta = -kPi + lon_t * kTwoPi;

            const Vec3 p = eval_head_surface(lat_t, lon_t);
            // Analytic parametric tangent normal via tiny central differences
            const float dl = 0.004f;
            const Vec3 d_lat = eval_head_surface(clamp_val(lat_t + dl, 0.001f, 0.999f), lon_t)
                             - eval_head_surface(clamp_val(lat_t - dl, 0.001f, 0.999f), lon_t);
            const Vec3 d_lon = eval_head_surface(lat_t, lon_t + dl)
                             - eval_head_surface(lat_t, lon_t - dl);
            Vec3 nrm = normalize_safe(cross(d_lat, d_lon), normalize_safe(p - head_c, {0.0f, 1.0f, 0.0f}));
            if (dot(nrm, p - head_c) < 0.0f) nrm = nrm * -1.0f;

            Vec2 uv{0.0f, 0.16f};
            if (recipe.face_style == BunnyFaceStyle::ProceduralAnime) {
                // Encode procedural 2D anime face UVs onto negative uv.x = -1.0f - u!
                // Outer 2% border of the 256x256 texture is pure skin_color -> zero seam wrap!
                const float face_u = clamp_val(0.50f + theta / (2.0f * kFaceSpanRad), 0.02f, 0.98f);
                uv = {-1.0f - face_u, face_v};
            }
            m.vertices.push_back({p, nrm, recipe.skin_color, uv});
        }
    }

    const uint32_t stride = static_cast<uint32_t>(kLon + 1);
    for (int i = 0; i < kLat; ++i) {
        for (int j = 0; j < kLon; ++j) {
            const uint32_t a = base_v + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }

    // Small sculpted human ears tucked softly at the sides of the head
    const std::size_t se = m.vertices.size();
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({head_c.x + sx * 0.092f, head_c.y - 0.016f, head_c.z - 0.008f},
                        {0.013f, 0.022f, 0.014f}, 5, 6, recipe.skin_color, 0.0f, sx * -0.25f, sx * 0.16f);
    }
    bunny_sdf::tag_accessory_range(m, se, 0.16f);

    // Physical 3D Curved Upper Eyelash Ribbons (~2.6 mm proud of upper eyelid contour!)
    // Gives authentic figurine 3D eyelash depth at 3/4 and profile angles matching the 512x512 eye art!
    if (recipe.face_style == BunnyFaceStyle::ProceduralAnime) {
        const std::size_t sl = m.vertices.size();
        const Vec4 lash_3d_col{0.062f, 0.055f, 0.102f, 1.0f};
        static constexpr int kLashSegs = 12;

        for (float sx : {-1.0f, 1.0f}) {
            const uint32_t lb = static_cast<uint32_t>(m.vertices.size());
            for (int i = 0; i <= kLashSegs; ++i) {
                const float u_seg = static_cast<float>(i) / static_cast<float>(kLashSegs);
                const float xn = lerp_f(-0.92f, 1.18f, u_seg);
                const float ex = xn * 0.092f;
                const float ax = 0.180f + ex;
                const float face_u = 0.50f + sx * ax;
                const float arch_top = 0.068f * (1.0f - 0.68f * xn * xn) + 0.012f * xn - 0.005f * std::fmax(0.0f, -xn);
                const float wing_lift = 0.020f * bunny_sdf::smoothstep_f(0.68f, 1.24f, xn);
                const float face_v = 0.475f + arch_top + 0.005f + wing_lift;

                const float theta = (face_u - 0.50f) * (2.0f * kFaceSpanRad);
                const float sp = clamp_val((face_v - 0.50f) / 0.54f - 0.02f, -0.95f, 0.95f);
                const float phi = std::asin(sp);
                const float lat_t = (phi + 0.5f * kPi) / kPi;
                const float lon_t = (theta + kPi) / kTwoPi;

                const Vec3 p_surf = eval_head_surface(lat_t, lon_t);
                const Vec3 n_out = normalize_safe(p_surf - head_c, {0.0f, 0.0f, 1.0f});
                // Tapered thickness & outward curl: fuller across outer half + delicate upturned outer wing!
                const float env = std::sin(u_seg * kPi * 0.92f + 0.12f);
                const float wing_boost = 1.0f + 0.35f * bunny_sdf::smoothstep_f(0.55f, 1.0f, u_seg);
                const float half_h = (0.0014f + 0.0016f * env) * wing_boost;
                const float depth_out = (0.0016f + 0.0018f * env) * wing_boost;
                const Vec3 up_v{0.0f, 1.0f, 0.0f};
                const Vec3 p_base = p_surf + n_out * 0.0005f;
                const Vec3 p_tip  = p_surf + n_out * depth_out + up_v * (0.0010f * wing_boost);

                // 4-vertex solid dark lash ribbon cross-section (uv.y = 0.11 -> zero outline extrusion!)
                m.vertices.push_back({p_base - up_v * half_h, normalize_safe(n_out - up_v * 0.5f, n_out), lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_tip,                  n_out,                                      lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_base + up_v * half_h, normalize_safe(n_out + up_v * 0.5f, n_out), lash_3d_col, {0.0f, 0.11f}});
                m.vertices.push_back({p_surf - n_out * 0.0005f, n_out * -1.0f,                            lash_3d_col, {0.0f, 0.11f}});
            }
            for (int i = 0; i < kLashSegs; ++i) {
                const uint32_t r0 = lb + static_cast<uint32_t>(i * 4);
                const uint32_t r1 = r0 + 4u;
                for (uint32_t k = 0; k < 4u; ++k) {
                    const uint32_t kn = (k + 1u) & 3u;
                    m.indices.push_back(r0 + k); m.indices.push_back(r1 + k); m.indices.push_back(r1 + kn);
                    m.indices.push_back(r0 + k); m.indices.push_back(r1 + kn); m.indices.push_back(r0 + kn);
                }
            }
        }
        (void)sl;
    }

    // 10% Legacy Classic 3D-Primitive Doll Face variant (when rolled!)
    if (recipe.face_style == BunnyFaceStyle::LegacyClassic) {
        const Vec4 white{0.98f, 0.98f, 1.00f, 1.0f};
        const Vec4 eye_violet{recipe.iris_mid.x, recipe.iris_mid.y, recipe.iris_mid.z, 1.0f};
        const Vec4 eye_deep{recipe.iris_top.x, recipe.iris_top.y, recipe.iris_top.z, 1.0f};
        const Vec4 lash_blk{0.06f, 0.06f, 0.09f, 1.0f};
        const Vec4 silver_shade = recipe.hair_tip;
        const Vec4 blush{recipe.blush_color.x, recipe.blush_color.y, recipe.blush_color.z, 1.0f};
        const Vec4 skin_warm{0.95f, 0.80f, 0.74f, 1.0f};
        const Vec4 mouth_pink{0.92f, 0.36f, 0.46f, 1.0f};
        const float hx = head_c.x;
        const float hz = head_c.z - 0.008f;

        const std::size_t sf = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            const float ex = hx + sx * 0.040f;
            m.add_ellipsoid({ex, 1.536f, hz + 0.094f}, {0.023f, 0.021f, 0.010f}, 5, 8, white, 0.0f, sx * 0.26f, 0.0f);
            m.add_ellipsoid({ex, 1.535f, hz + 0.100f}, {0.017f, 0.019f, 0.008f}, 5, 8, eye_violet, 0.0f, sx * 0.26f, 0.0f);
            m.add_ellipsoid({ex, 1.541f, hz + 0.103f}, {0.013f, 0.010f, 0.006f}, 4, 6, eye_deep, 0.0f, sx * 0.26f, 0.0f);
            m.add_ellipsoid({ex, 1.534f, hz + 0.104f}, {0.007f, 0.009f, 0.005f}, 4, 6, lash_blk, 0.0f, sx * 0.26f, 0.0f);
            m.add_ellipsoid({ex + 0.006f, 1.544f, hz + 0.108f}, {0.0052f, 0.0052f, 0.003f}, 3, 5, white);
            m.add_ellipsoid({ex - 0.005f, 1.527f, hz + 0.107f}, {0.0028f, 0.0028f, 0.002f}, 3, 5, white);
            m.add_tapered_limb({ex - sx * 0.022f, 1.554f, hz + 0.095f}, {ex + sx * 0.025f, 1.552f, hz + 0.087f}, 0.0045f, 0.0055f, 5, lash_blk, true);
            m.add_tapered_limb({ex - sx * 0.018f, 1.574f, hz + 0.093f}, {ex + sx * 0.020f, 1.570f, hz + 0.087f}, 0.0032f, 0.0028f, 5, silver_shade, true);
            m.add_ellipsoid({hx + sx * 0.060f, 1.506f, hz + 0.084f}, {0.017f, 0.009f, 0.006f}, 4, 6, blush, 0.0f, sx * 0.45f, 0.0f);
        }
        m.add_ellipsoid({hx, 1.512f, hz + 0.102f}, {0.0042f, 0.0048f, 0.005f}, 3, 5, skin_warm);
        m.add_ellipsoid({hx, 1.482f, hz + 0.092f}, {0.015f, 0.0062f, 0.005f}, 4, 6, mouth_pink);
        bunny_sdf::tag_accessory_range(m, sf, 0.25f);
    }
}

// =============================================================================
// 5. Complete Part 2 Head, Bezier Hair Ribbons, Flowing Ponytail & Smooth Ears!
// =============================================================================
inline void append_anime_head_hair_and_ears(
    MeshData& m, const BunnyHeadRecipe& recipe,
    const bunny_sdf::CharacterGeomParams& gp = {})
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    // 1. Sculpted Anime Head (90% Procedural 2D Face Texture / 10% Legacy Classic Face)
    append_sculpted_anime_head(m, head_c, recipe);

    // 2. Sculpted Silver-White Hair Crown Cap (snugly covering back & top cranium, uv = {2.0f, 0.25f})
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.008f}, {0.108f, 0.106f, 0.110f}, 10, 14, recipe.hair_root);
        m.add_ellipsoid({hx, 1.535f, hz - 0.038f}, {0.102f, 0.088f, 0.088f}, 8, 12, recipe.hair_tip);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            const float t = clamp_val((1.68f - m.vertices[i].pos.y) / 0.24f, 0.0f, 1.0f);
            m.vertices[i].uv = {2.0f, t};
        }
    }

    // 3. Organic Varied Layered Bezier Front Bangs (11 varied-width, varied-length wisps!)
    //    Eliminates uniform horizontal fence: delicate center wisps taper softly down between the
    //    brows/inner eye bridge while staggered forehead locks frame the eyes cleanly without occluding irises!
    {
        struct BangSpec {
            float x0, y0, z0;
            float x1, y1, z1;
            float x2, y2, z2;
            float x3, y3, z3;
            float w_root, w_mid, w_tip, thick;
        };
        const BangSpec bangs[11] = {
            // Delicate narrow center-bridge wisp tapering softly between the eyes (clear of petite nose tip!)
            { 0.005f, 1.662f, 0.036f,  0.008f, 1.646f, 0.098f,  0.005f, 1.594f, 0.116f, -0.004f, 1.532f, 0.114f, 0.0105f, 0.0095f, 0.0012f, 0.0044f},
            // Asymmetric companion center-left & center-right slender wisps at staggered heights
            {-0.014f, 1.661f, 0.035f, -0.020f, 1.644f, 0.097f, -0.017f, 1.596f, 0.115f, -0.011f, 1.542f, 0.111f, 0.0125f, 0.0110f, 0.0014f, 0.0046f},
            { 0.020f, 1.661f, 0.035f,  0.027f, 1.644f, 0.097f,  0.023f, 1.599f, 0.115f,  0.015f, 1.552f, 0.111f, 0.0120f, 0.0108f, 0.0014f, 0.0046f},
            // Staggered inner forehead locks (varied widths & tips above the brow arches)
            {-0.032f, 1.658f, 0.032f, -0.046f, 1.640f, 0.093f, -0.046f, 1.602f, 0.110f, -0.038f, 1.568f, 0.108f, 0.0175f, 0.0160f, 0.0022f, 0.0054f},
            { 0.034f, 1.658f, 0.032f,  0.048f, 1.640f, 0.093f,  0.050f, 1.596f, 0.110f,  0.044f, 1.558f, 0.107f, 0.0185f, 0.0170f, 0.0022f, 0.0054f},
            // Mid-parted curved locks framing outer eyebrows asymmetrically
            {-0.052f, 1.652f, 0.025f, -0.072f, 1.630f, 0.084f, -0.074f, 1.584f, 0.100f, -0.066f, 1.544f, 0.097f, 0.0205f, 0.0188f, 0.0026f, 0.0058f},
            { 0.054f, 1.652f, 0.025f,  0.074f, 1.630f, 0.084f,  0.078f, 1.590f, 0.100f,  0.072f, 1.554f, 0.097f, 0.0195f, 0.0178f, 0.0025f, 0.0056f},
            // Outer temple cascading locks curving past outer eye wings toward upper cheeks
            {-0.070f, 1.640f, 0.016f, -0.094f, 1.610f, 0.070f, -0.098f, 1.556f, 0.086f, -0.088f, 1.504f, 0.084f, 0.0215f, 0.0192f, 0.0028f, 0.0058f},
            { 0.070f, 1.640f, 0.016f,  0.094f, 1.610f, 0.070f,  0.098f, 1.560f, 0.086f,  0.088f, 1.512f, 0.084f, 0.0215f, 0.0192f, 0.0028f, 0.0058f},
            // Airy upper-crown layered over-wisps breaking up the silhouette into authentic figurine depth
            {-0.024f, 1.668f, 0.020f, -0.036f, 1.652f, 0.092f, -0.034f, 1.614f, 0.114f, -0.026f, 1.576f, 0.113f, 0.0130f, 0.0115f, 0.0016f, 0.0042f},
            { 0.028f, 1.668f, 0.020f,  0.042f, 1.652f, 0.092f,  0.040f, 1.612f, 0.114f,  0.032f, 1.568f, 0.112f, 0.0135f, 0.0118f, 0.0016f, 0.0042f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.x2 * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool brow_trans = (recipe.face_variant == AnimeFaceVariant::NextGenAnime) && (std::fabs(b.x2) < 0.080f);
            add_hair_ribbon(m,
                {hx + b.x0, b.y0, hz + b.z0},
                {hx + b.x1, b.y1, hz + b.z1},
                {hx + b.x2, b.y2, hz + b.z2},
                {hx + b.x3, b.y3, hz + b.z3},
                out_h, b.w_root, b.w_mid, b.w_tip, b.thick, 10, recipe.hair_root, recipe.hair_tip, brow_trans);
        }
    }

    // 4. Sweeping Cheek-Framing Side Locks (4 curved Bezier ribbons per side cascading toward collarbones!)
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 out_s = normalize_safe({sx * 0.85f, 0.05f, 0.52f}, {sx, 0.0f, 0.0f});
        // Primary long cheek-framing lock curving gently inward below the jaw
        add_hair_ribbon(m,
            {hx + sx * 0.088f, 1.618f, hz + 0.016f},
            {hx + sx * 0.116f, 1.540f, hz + 0.050f},
            {hx + sx * 0.108f, 1.440f, hz + 0.068f},
            {hx + sx * 0.086f, 1.338f, hz + 0.064f},
            out_s, 0.022f, 0.021f, 0.003f, 0.0065f, 12, recipe.hair_root, recipe.hair_tip);
        // Inner wispy cheek-hugging lock
        add_hair_ribbon(m,
            {hx + sx * 0.082f, 1.608f, hz + 0.032f},
            {hx + sx * 0.104f, 1.535f, hz + 0.064f},
            {hx + sx * 0.094f, 1.462f, hz + 0.072f},
            {hx + sx * 0.070f, 1.404f, hz + 0.066f},
            out_s, 0.014f, 0.013f, 0.002f, 0.0048f, 10, recipe.hair_root, recipe.hair_tip);
        // Outer ear-framing back-side sweep
        add_hair_ribbon(m,
            {hx + sx * 0.094f, 1.602f, hz - 0.012f},
            {hx + sx * 0.120f, 1.522f, hz + 0.016f},
            {hx + sx * 0.118f, 1.448f, hz + 0.030f},
            {hx + sx * 0.102f, 1.375f, hz + 0.024f},
            normalize_safe({sx, 0.0f, 0.15f}, {sx, 0.0f, 0.0f}),
            0.020f, 0.018f, 0.003f, 0.0058f, 10, recipe.hair_root, recipe.hair_tip);
        // Delicate neckline nape wisp
        add_hair_ribbon(m,
            {hx + sx * 0.064f, 1.520f, hz - 0.074f},
            {hx + sx * 0.074f, 1.462f, hz - 0.066f},
            {hx + sx * 0.072f, 1.418f, hz - 0.056f},
            {hx + sx * 0.058f, 1.384f, hz - 0.048f},
            normalize_safe({sx * 0.6f, 0.0f, -0.8f}, {0.0f, 0.0f, -1.0f}),
            0.014f, 0.011f, 0.002f, 0.0040f, 8, recipe.hair_tip, recipe.hair_tip);
    }

    // 5. Crimson Scrunchie Hair Tie + Fluttering Ribbon Tails at High Back Crown!
    {
        const Vec3 tie_c{hx, 1.622f, hz - 0.104f};
        const std::size_t st = m.vertices.size();
        m.add_ellipsoid(tie_c, {0.042f, 0.034f, 0.028f}, 7, 10, recipe.tie_color);
        m.add_ellipsoid({hx - 0.034f, 1.616f, hz - 0.122f}, {0.024f, 0.014f, 0.010f}, 5, 8, recipe.tie_deep, 0.0f, 0.0f,  0.42f);
        m.add_ellipsoid({hx + 0.034f, 1.616f, hz - 0.122f}, {0.024f, 0.014f, 0.010f}, 5, 8, recipe.tie_deep, 0.0f, 0.0f, -0.42f);
        bunny_sdf::tag_accessory_range(m, st, 0.58f);

        // Two silky fluttering crimson ribbon tails via Bezier ribbons (re-tagged as satin ribbon!)
        const std::size_t sr = m.vertices.size();
        add_hair_ribbon(m,
            {hx - 0.014f, 1.610f, hz - 0.124f},
            {hx - 0.056f, 1.568f, hz - 0.168f},
            {hx - 0.088f, 1.500f, hz - 0.184f},
            {hx - 0.106f, 1.438f, hz - 0.172f},
            {0.0f, 0.2f, -1.0f}, 0.012f, 0.016f, 0.008f, 0.0032f, 8, recipe.tie_color, recipe.tie_deep);
        add_hair_ribbon(m,
            {hx + 0.014f, 1.610f, hz - 0.124f},
            {hx + 0.052f, 1.564f, hz - 0.165f},
            {hx + 0.072f, 1.494f, hz - 0.178f},
            {hx + 0.084f, 1.434f, hz - 0.162f},
            {0.0f, 0.2f, -1.0f}, 0.012f, 0.016f, 0.008f, 0.0032f, 8, recipe.tie_color, recipe.tie_deep);
        bunny_sdf::tag_accessory_range(m, sr, 0.55f);
    }

    // 6. Flowing Multi-Strand High Ponytail (11 Graceful Layered Bezier Hair Ribbons!)
    //    Sweeps outward to z ~ hz - 0.23 and slightly toward -X so BOTH the deep open bare back
    //    AND the fluffy white bunny tail (y = 0.892, z = -0.146) remain 100% clear with ZERO clipping!
    {
        struct TailStrand {
            Vec3 p1, p2, p3;
            float w_root, w_mid, w_tip, thick;
            float out_x, out_z;
        };
        const Vec3 p0{hx, 1.624f, hz - 0.108f};
        const TailStrand strands[11] = {
            // Core central cascading S-curve ribbons (cleanly swept behind & aside from white bunny tail!)
            {{-0.024f, 1.628f, -0.212f}, {-0.114f, 1.345f, -0.268f}, {-0.104f, 0.960f, -0.246f}, 0.026f, 0.044f, 0.004f, 0.012f, -0.15f, -1.0f},
            {{-0.052f, 1.616f, -0.205f}, {-0.150f, 1.325f, -0.256f}, {-0.138f, 0.955f, -0.238f}, 0.024f, 0.038f, 0.004f, 0.010f, -0.45f, -0.9f},
            {{ 0.010f, 1.618f, -0.208f}, {-0.062f, 1.335f, -0.262f}, {-0.062f, 0.985f, -0.248f}, 0.024f, 0.038f, 0.004f, 0.010f,  0.25f, -0.95f},
            // Mid-depth lush volume ribbons (well clear of white bunny tail at y=0.89, z=-0.146!)
            {{-0.036f, 1.592f, -0.194f}, {-0.122f, 1.300f, -0.244f}, {-0.114f, 0.995f, -0.234f}, 0.022f, 0.036f, 0.003f, 0.011f, -0.25f, -0.95f},
            {{-0.004f, 1.588f, -0.192f}, {-0.078f, 1.290f, -0.242f}, {-0.078f, 1.020f, -0.234f}, 0.020f, 0.032f, 0.003f, 0.010f,  0.10f, -1.0f},
            // Outer lively swept wing strands giving airy anime movement & silhouette!
            {{-0.076f, 1.595f, -0.188f}, {-0.180f, 1.295f, -0.230f}, {-0.168f, 0.975f, -0.214f}, 0.018f, 0.028f, 0.003f, 0.008f, -0.75f, -0.65f},
            {{ 0.034f, 1.598f, -0.190f}, {-0.024f, 1.315f, -0.246f}, {-0.026f, 1.025f, -0.236f}, 0.018f, 0.028f, 0.003f, 0.008f,  0.60f, -0.80f},
            // Upper crown bounce-arc wispy strands catching nightclub rim light
            {{-0.028f, 1.656f, -0.214f}, {-0.124f, 1.435f, -0.274f}, {-0.142f, 1.080f, -0.250f}, 0.015f, 0.024f, 0.002f, 0.006f, -0.25f, -1.0f},
            {{ 0.018f, 1.648f, -0.210f}, {-0.048f, 1.420f, -0.270f}, {-0.042f, 1.100f, -0.248f}, 0.014f, 0.022f, 0.002f, 0.006f,  0.30f, -1.0f},
            // Lower flared wispy tip-curl accent strands (swept gracefully away from bunny tail!)
            {{-0.064f, 1.568f, -0.200f}, {-0.164f, 1.245f, -0.244f}, {-0.192f, 0.935f, -0.226f}, 0.014f, 0.020f, 0.002f, 0.006f, -0.65f, -0.75f},
            {{ 0.004f, 1.572f, -0.200f}, {-0.096f, 1.235f, -0.258f}, {-0.088f, 0.945f, -0.248f}, 0.016f, 0.024f, 0.002f, 0.007f,  0.15f, -1.0f}
        };
        for (const auto& s : strands) {
            const Vec3 out_h = normalize_safe({s.out_x, 0.12f, s.out_z}, {0.0f, 0.0f, -1.0f});
            add_hair_ribbon(m,
                p0,
                {hx + s.p1.x, s.p1.y, hz + s.p1.z},
                {hx + s.p2.x, s.p2.y, hz + s.p2.z},
                {hx + s.p3.x, s.p3.y, hz + s.p3.z},
                out_h, s.w_root, s.w_mid, s.w_tip, s.thick, 14, recipe.hair_root, recipe.hair_tip);
        }
    }

    // 7. Glossy Black Headband + Smooth Multi-Segment Curved Bunny Ears (50/50 Upright vs Drooped!)
    {
        const std::size_t shb = m.vertices.size();
        static constexpr int kHbSegs = 12;
        for (int hi = 0; hi < kHbSegs; ++hi) {
            const float a0 = -1.28f + (2.56f * static_cast<float>(hi)) / static_cast<float>(kHbSegs);
            const float a1 = -1.28f + (2.56f * static_cast<float>(hi + 1)) / static_cast<float>(kHbSegs);
            const Vec3 hb0{hx + std::sin(a0) * 0.112f, 1.578f + std::cos(a0) * 0.102f, hz + 0.012f};
            const Vec3 hb1{hx + std::sin(a1) * 0.112f, 1.578f + std::cos(a1) * 0.102f, hz + 0.012f};
            m.add_tapered_limb(hb0, hb1, 0.0115f, 0.0115f, 8, recipe.ear_outer, true);
        }
        bunny_sdf::tag_accessory_range(m, shb, 0.90f);

        // Ear 1 (-X): Always tall graceful upright curve
        add_bunny_ear_blade(m,
            {hx - 0.056f, 1.656f, hz + 0.008f},
            {hx - 0.072f, 1.770f, hz + 0.002f},
            {hx - 0.094f, 1.885f, hz - 0.006f},
            {hx - 0.106f, 1.988f, hz - 0.012f},
            {0.18f, 0.0f, 0.98f},
            0.036f, 0.017f, recipe.ear_outer, recipe.ear_inner);

        // Ear 2 (+X): 50/50 Upright vs Silky Smooth Curved Drooped Arch (ZERO bulky hinge sphere!)
        if (recipe.ear_pose == BunnyEarPose::Upright) {
            add_bunny_ear_blade(m,
                {hx + 0.056f, 1.656f, hz + 0.008f},
                {hx + 0.072f, 1.770f, hz + 0.002f},
                {hx + 0.094f, 1.885f, hz - 0.006f},
                {hx + 0.106f, 1.988f, hz - 0.012f},
                {-0.18f, 0.0f, 0.98f},
                0.036f, 0.017f, recipe.ear_outer, recipe.ear_inner);
        } else {
            // Smooth continuous C2 Bezier forward-outward droop arch!
            add_bunny_ear_blade(m,
                {hx + 0.056f, 1.656f, hz + 0.008f},
                {hx + 0.082f, 1.825f, hz + 0.004f},
                {hx + 0.122f, 1.842f, hz + 0.078f},
                {hx + 0.168f, 1.716f, hz + 0.146f},
                {-0.26f, -0.30f, 0.92f},
                0.035f, 0.0165f, recipe.ear_outer, recipe.ear_inner);
        }
    }
}

// Guarantee 100% outward CCW triangle winding across every sub-mesh so the
// GL_FRONT-culled Inverted-Hull cartoon outline pass NEVER covers front-facing geometry!
inline void ensure_outward_ccw_winding(MeshData& m) noexcept {
    const std::size_t ic = m.indices.size();
    const std::size_t vc = m.vertices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const uint32_t i0 = m.indices[k + 0u];
        const uint32_t i1 = m.indices[k + 1u];
        const uint32_t i2 = m.indices[k + 2u];
        if (i0 >= vc || i1 >= vc || i2 >= vc) continue;
        const auto& v0 = m.vertices[i0];
        const auto& v1 = m.vertices[i1];
        const auto& v2 = m.vertices[i2];
        const Vec3 fn = cross(v1.pos - v0.pos, v2.pos - v0.pos);
        const Vec3 avg_n = v0.normal + v1.normal + v2.normal;
        if (dot(fn, avg_n) < 0.0f) {
            std::swap(m.indices[k + 1u], m.indices[k + 2u]);
        }
    }
}

// =============================================================================
// 6. Complete Modular Character Assembly (Caches Fine SDF + Smooth Limbs ONCE!)
// =============================================================================
[[nodiscard]] inline MeshData assemble_stylized_bunny_from_base(
    const MeshData& base_body,
    const BunnyCharacterRecipe& recipe,
    const bunny_sdf::CharacterGeomParams& gp = {},
    const bunny_sdf::BunnyOutfitCustomParams& outfit_custom = {},
    std::span<const skin_comp::CompressionBandDef> comp_bands = {},
    const skin_comp::SkinCompressionParams& comp_params = {})
{
    MeshData m = base_body;
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const std::size_t base_vc = base_body.vertices.size();
    const std::size_t torso_legs_end = (base_vc >= bunny_sdf::kParametricArmVertCount)
        ? (base_vc - bunny_sdf::kParametricArmVertCount)
        : base_vc;

    // Optional selective skin compression along bodysuit neckline & high-cut leg arches (default OFF!):
    // Passes actual rendered resting shell clearance (`suit_shell_offset`) so whenever the bodysuit
    // sits outside the skin (`r_cloth_inner >= r_skin`), displacement & AO stay strictly 0.0!
    const float suit_base_clear = clamp_val(outfit_custom.suit_shell_offset, 0.0010f, 0.030f);
    float top_rim_ov = 0.0f;
    float leg_rim_ov = 0.0f;
    if (!comp_bands.empty() && comp_params.enabled) {
        skin_comp::OverlapColliders suit_col{};
        suit_col.set_band_clearance("bodysuit_top",  suit_base_clear);
        suit_col.set_band_clearance("bodysuit_legs", suit_base_clear);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, torso_legs_end, comp_bands, comp_params, gp, recipe.body.cut, &suit_col);
        top_rim_ov = comp_params.query_band_overlap(comp_bands, "bodysuit_top",  suit_base_clear);
        leg_rim_ov = comp_params.query_band_overlap(comp_bands, "bodysuit_legs", suit_base_clear);
    }

    // Encode stocking toggle / density into Channel D uv.x (1.0f at exact default -> bit-exact v0.1.14.5!)
    const float eff_stock = outfit_custom.stocking_enabled
        ? clamp_val(outfit_custom.stocking_density, 0.0f, 1.8f)
        : 0.0f;
    if (std::fabs(eff_stock - 1.0f) > 1e-4f) {
        const float enc_u = 0.55f + 0.45f * eff_stock;
        for (std::size_t i = 0; i < torso_legs_end; ++i) {
            auto& v = m.vertices[i];
            if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.uv.y < 0.45f) {
                v.uv.x = enc_u;
            }
        }
    }

    // Build bodysuit shell & torso-mounted accessories in canonical Y (cinching rims 1:1 with overlap!)
    const std::size_t suit_and_acc_start = m.vertices.size();
    bunny_sdf::append_bodysuit_shell_and_trim(m, base_body, recipe.body, gp, outfit_custom, top_rim_ov, leg_rim_ov);
    bunny_sdf::append_torso_mounted_accessories(m, recipe.body, gp);
    const std::size_t suit_and_acc_end = m.vertices.size();

    // Apply piecewise-monotonic vertical rig to torso/legs, bodysuit, and torso-mounted accessories
    // (Note: arms in [torso_legs_end, base_vc) were already built in rigged Y via RiggedArmChain!)
    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, torso_legs_end, rig);
        bunny_sdf::apply_vertical_rig_to_range(m, suit_and_acc_start, suit_and_acc_end, rig);
    }

    // Append rigged shoes (grounded y = 0), bicep bands, wrist cuffs, scaled hands/fingers & serving tray
    bunny_sdf::append_rigged_shoes_hands_and_tray(m, recipe.body, gp);

    // Append head, hair, ponytail & ears around canonical head_c, then isotropically rig to neck seat!
    const std::size_t head_start = m.vertices.size();
    append_anime_head_hair_and_ears(m, recipe.head, gp);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }

    ensure_outward_ccw_winding(m);
    return m;
}

[[nodiscard]] inline MeshData assemble_stylized_bunny_character(const BunnyCharacterRecipe& recipe) {
    static const MeshData kCachedBaseBody = bunny_sdf::bake_body_surface_nets();
    return assemble_stylized_bunny_from_base(kCachedBaseBody, recipe);
}

[[nodiscard]] inline MeshData assemble_stylized_bunny_character_custom(
    const BunnyCharacterRecipe& recipe,
    const bunny_sdf::CharacterGeomParams& gp,
    bunny_sdf::BakeStats* out_stats = nullptr)
{
    const MeshData base_body = bunny_sdf::bake_body_surface_nets(out_stats, gp);
    return assemble_stylized_bunny_from_base(base_body, recipe, gp);
}

} // namespace bunny_head

} // namespace gp::app
