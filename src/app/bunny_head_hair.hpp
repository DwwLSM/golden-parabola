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

// Reusable Character Head & Hair Recipe (swap colors/styles cleanly for future Comic-Con cosplayers!)
struct BunnyHeadRecipe {
    BunnyFaceStyle face_style{BunnyFaceStyle::ProceduralAnime};
    BunnyEarPose ear_pose{BunnyEarPose::Upright};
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
    Vec3 blush_color{0.98f, 0.56f, 0.64f};
    Vec3 lip_color{0.76f, 0.34f, 0.42f};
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
// 1. Procedural 256x256 RGBA8 2D Anime Face Texture Generator (2x2 SSAA, Zero External Files!)
//    v = 0 is bottom (chin), v = 1 is top (forehead); u = 0.5 is nose/mouth centerline.
// =============================================================================
[[nodiscard]] inline ProceduralFaceImage generate_anime_face_texture(const BunnyHeadRecipe& recipe = {}) {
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

    const Vec3 base_skin{recipe.skin_color.x, recipe.skin_color.y, recipe.skin_color.z};
    const Vec3 lash_col{0.085f, 0.075f, 0.125f};
    const Vec3 crease_col{0.73f, 0.54f, 0.49f};
    const Vec3 sclera_col{0.99f, 0.99f, 1.00f};
    const Vec3 sclera_shade{0.82f, 0.82f, 0.91f};
    const Vec3 pupil_col{0.07f, 0.08f, 0.21f};
    const Vec3 limbal_col{0.10f, 0.11f, 0.30f};
    const Vec3 nose_shade{0.86f, 0.67f, 0.60f};
    const Vec3 lip_blush{0.95f, 0.62f, 0.68f};

    auto eval_face_pixel = [&](float u, float v) noexcept -> Vec3 {
        Vec3 col = base_skin;

        // Mirror horizontally around u = 0.50 (sx = signed offset from center, ax >= 0)
        const float sx = u - 0.50f;
        const float ax = std::fabs(sx);

        // --- A. Soft Warm Anime Cheek Blush + Subtle Diagonal Anime Blush Hash Marks ---
        {
            const float bx = (ax - 0.205f) / 0.082f;
            const float by = (v - 0.382f) / 0.042f;
            const float br2 = bx * bx + by * by;
            if (br2 < 2.2f) {
                const float blush_a = 0.36f * std::exp(-br2 * 1.45f);
                col = mix3(col, recipe.blush_color, blush_a);
            }
            // Three delicate diagonal anime cheek hash strokes
            if (ax > 0.155f && ax < 0.255f && v > 0.352f && v < 0.410f) {
                for (int hi = -1; hi <= 1; ++hi) {
                    const float hc = 0.205f + static_cast<float>(hi) * 0.021f;
                    const float dy = v - 0.382f;
                    const float dx = (ax - hc) - dy * 0.45f;
                    const float stroke = (1.0f - sstep(0.0020f, 0.0042f, std::fabs(dx)))
                                       * (1.0f - sstep(0.011f, 0.017f, std::fabs(dy)));
                    col = mix3(col, {0.96f, 0.46f, 0.57f}, stroke * 0.24f);
                }
            }
        }

        // --- B. Expressive Anime Eyes (Symmetrical at ax = 0.148, v = 0.495) ---
        {
            const float ec_x = 0.148f;
            const float ec_y = 0.495f;
            // Local eye coords: ex > 0 toward outer temple, ex < 0 toward nose bridge!
            const float ex = ax - ec_x;
            const float ey = v - ec_y;

            if (std::fabs(ex) < 0.135f && std::fabs(ey) < 0.135f) {
                // Graceful almond upper/lower lid curves (outer corner sweeps slightly higher)
                const float xn = clamp_val(ex / 0.092f, -1.25f, 1.25f);
                const float arch_top = 0.062f * (1.0f - 0.72f * xn * xn) + 0.008f * xn - 0.006f * std::fmax(0.0f, -xn);
                const float arch_bot = -0.056f * (1.0f - 0.80f * xn * xn) + 0.006f * xn;

                // Soft eyelid ambient shadow right above upper lash
                if (std::fabs(xn) < 1.05f) {
                    const float lid_d = ey - (arch_top + 0.010f);
                    if (lid_d > -0.006f && lid_d < 0.022f) {
                        const float sh = (1.0f - sstep(0.002f, 0.020f, std::fabs(lid_d)))
                                       * (1.0f - sstep(0.76f, 1.02f, std::fabs(xn)));
                        col = mix3(col, {0.88f, 0.73f, 0.69f}, sh * 0.28f);
                    }
                    // Delicate double-eyelid crease line hovering gracefully above the eye
                    const float crease_y = arch_top + 0.027f + 0.004f * (1.0f - xn * xn);
                    const float cr_d = std::fabs(ey - crease_y);
                    const float cr_m = (1.0f - sstep(0.0018f, 0.0040f, cr_d))
                                     * (1.0f - sstep(0.68f, 0.96f, std::fabs(xn)));
                    col = mix3(col, crease_col, cr_m * 0.62f);
                }

                // Inside almond sclera mask (smooth anti-aliased horizontal & vertical clipping)
                const float in_x = 1.0f - sstep(0.086f, 0.094f, std::fabs(ex));
                const float in_top = 1.0f - sstep(arch_top - 0.003f, arch_top + 0.003f, ey);
                const float in_bot = sstep(arch_bot - 0.003f, arch_bot + 0.003f, ey);
                const float sclera_mask = in_x * in_top * in_bot;

                if (sclera_mask > 0.001f) {
                    // Clean white sclera with soft cast shadow under upper eyelashes
                    const float top_shadow = 1.0f - sstep(arch_top - 0.028f, arch_top - 0.004f, ey);
                    Vec3 eye_rgb = mix3(sclera_shade, sclera_col, top_shadow);

                    // Luminous Blue-Violet Gradient Iris (slightly taller oval tucked cleanly inside sclera)
                    const float ix = (ex + 0.002f) / 0.056f;
                    const float iy = (ey + 0.004f) / 0.062f;
                    const float ir = std::sqrt(ix * ix + iy * iy);
                    const float iris_mask = 1.0f - sstep(0.92f, 1.02f, ir);

                    if (iris_mask > 0.001f) {
                        // Multi-stop vertical iris gradient: deep indigo top -> royal violet mid -> glowing lower crescent!
                        const float v_grad = clamp_val(0.5f - iy * 0.55f, 0.0f, 1.0f);
                        Vec3 iris_rgb = mix3(recipe.iris_top, recipe.iris_mid, sstep(0.12f, 0.62f, v_grad));
                        // Luminous sky-lavender glowing crescent in lower iris!
                        const float glow_c = sstep(0.48f, 0.90f, v_grad) * (1.0f - sstep(0.50f, 0.92f, std::fabs(ix)));
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, glow_c * 0.85f);

                        // Subtle radial iris fiber shimmer
                        const float ang = std::atan2(iy, ix + 1e-6f);
                        const float fibers = 0.5f + 0.5f * std::sin(ang * 18.0f);
                        iris_rgb = mix3(iris_rgb, recipe.iris_glow, fibers * 0.08f * (1.0f - sstep(0.85f, 0.95f, ir)));

                        // Crisp dark outer limbal ring framing the iris cleanly
                        const float limbal = sstep(0.76f, 0.90f, ir);
                        iris_rgb = mix3(iris_rgb, limbal_col, limbal * 0.82f);

                        // Deep indigo-black vertical-oval pupil
                        const float px_n = (ex + 0.002f) / 0.023f;
                        const float py_n = (ey + 0.003f) / 0.029f;
                        const float pr = std::sqrt(px_n * px_n + py_n * py_n);
                        const float pupil_m = 1.0f - sstep(0.82f, 1.05f, pr);
                        iris_rgb = mix3(iris_rgb, pupil_col, pupil_m * 0.96f);

                        // Upper-iris cast shadow band from thick eyelashes
                        const float upper_iris_sh = sstep(0.28f, 0.72f, iy);
                        iris_rgb = mix3(iris_rgb, recipe.iris_top * 0.65f, upper_iris_sh * 0.55f);

                        eye_rgb = mix3(eye_rgb, iris_rgb, iris_mask);
                    }

                    // Dual Crisp White Anime Specular Highlights (oriented consistently in world/face light!)
                    const float hl1_x = (sx >= 0.0f) ? (ex - 0.020f) : (ex + 0.020f);
                    const float hl1_d = std::sqrt((hl1_x / 0.017f) * (hl1_x / 0.017f) + ((ey - 0.024f) / 0.015f) * ((ey - 0.024f) / 0.015f));
                    const float hl1 = 1.0f - sstep(0.72f, 1.05f, hl1_d);

                    const float hl2_x = (sx >= 0.0f) ? (ex + 0.020f) : (ex - 0.020f);
                    const float hl2_d = std::sqrt((hl2_x / 0.0095f) * (hl2_x / 0.0095f) + ((ey + 0.024f) / 0.0090f) * ((ey + 0.024f) / 0.0090f));
                    const float hl2 = 1.0f - sstep(0.70f, 1.05f, hl2_d);

                    const float hl3_d = std::sqrt((hl2_x / 0.0052f) * (hl2_x / 0.0052f) + ((ey - 0.025f) / 0.0052f) * ((ey - 0.025f) / 0.0052f));
                    const float hl3 = 1.0f - sstep(0.65f, 1.05f, hl3_d);

                    eye_rgb = mix3(eye_rgb, {1.0f, 1.0f, 1.0f}, clamp_val(hl1 * 0.98f + hl2 * 0.90f + hl3 * 0.72f, 0.0f, 1.0f));
                    col = mix3(col, eye_rgb, sclera_mask);
                }

                // Thick Sweeping Dark Upper Eyelash + Upturned Outer Wing Flick!
                {
                    const float lash_thick = lerp_f(0.009f, 0.0165f, sstep(-0.75f, 0.85f, xn));
                    const float wing_lift = 0.016f * sstep(0.72f, 1.24f, xn);
                    const float lash_y = arch_top + 0.005f + wing_lift;
                    const float lash_d = std::fabs(ey - lash_y);
                    const float lash_len = (1.0f - sstep(0.95f, 1.24f, xn)) * sstep(-1.08f, -0.82f, xn);
                    const float lash_m = (1.0f - sstep(lash_thick - 0.0028f, lash_thick + 0.0028f, lash_d)) * lash_len;
                    col = mix3(col, lash_col, lash_m * 0.98f);
                }

                // Delicate Thin Lower Lash Accent along outer half of lower lid
                {
                    const float lo_d = std::fabs(ey - (arch_bot - 0.0015f));
                    const float lo_len = sstep(-0.20f, 0.25f, xn) * (1.0f - sstep(0.80f, 1.04f, xn));
                    const float lo_m = (1.0f - sstep(0.0022f, 0.0046f, lo_d)) * lo_len;
                    col = mix3(col, {0.22f, 0.17f, 0.26f}, lo_m * 0.78f);
                }
            }
        }

        // --- C. Delicate Silver-Lavender Eyebrows ---
        {
            const float bx = (ax - 0.146f) / 0.088f;
            if (std::fabs(bx) < 1.15f) {
                const float brow_y = 0.628f + 0.014f * (1.0f - bx * bx) - 0.006f * bx;
                const float bd = std::fabs(v - brow_y);
                const float thick = lerp_f(0.0068f, 0.0032f, std::fabs(bx));
                const float bm = (1.0f - sstep(thick - 0.0020f, thick + 0.0022f, bd))
                               * (1.0f - sstep(0.86f, 1.10f, std::fabs(bx)));
                col = mix3(col, recipe.brow_color, bm * 0.88f);
            }
        }

        // --- D. Subtle Anime Nose Shadow Accent & Pinpoint Highlight ---
        {
            const float nx = (sx - 0.005f) / 0.011f;
            const float ny = (v - 0.365f) / 0.015f;
            const float nr = std::sqrt(nx * nx + ny * ny);
            const float ns = 1.0f - sstep(0.45f, 1.05f, nr);
            col = mix3(col, nose_shade, ns * 0.42f);

            const float hx_n = (sx + 0.003f) / 0.007f;
            const float hy_n = (v - 0.371f) / 0.009f;
            const float nh = 1.0f - sstep(0.35f, 1.00f, std::sqrt(hx_n * hx_n + hy_n * hy_n));
            col = mix3(col, {1.0f, 0.96f, 0.93f}, nh * 0.32f);
        }

        // --- E. Cute Small Upturned Anime Smile + Soft Rosy Lower Lip ---
        {
            const float mx = sx / 0.050f;
            if (std::fabs(mx) < 1.20f) {
                // Gentle upturned anime smile curve
                const float mouth_y = 0.258f + 0.011f * (mx * mx) - 0.003f * (1.0f - mx * mx);
                const float md = std::fabs(v - mouth_y);
                const float m_len = 1.0f - sstep(0.78f, 1.06f, std::fabs(mx));
                const float m_thick = lerp_f(0.0046f, 0.0024f, std::fabs(mx));
                const float m_line = (1.0f - sstep(m_thick - 0.0018f, m_thick + 0.0020f, md)) * m_len;
                // Soft rosy lower-lip glow right beneath center of mouth line
                const float lx_n = sx / 0.036f;
                const float ly_n = (v - (mouth_y - 0.011f)) / 0.011f;
                const float lip_g = (1.0f - sstep(0.35f, 1.05f, std::sqrt(lx_n * lx_n + ly_n * ly_n)));
                col = mix3(col, lip_blush, lip_g * 0.45f);
                col = mix3(col, recipe.lip_color, m_line * 0.92f);
            }
        }

        return col;
    };

    // 2x2 Supersampling for ultra-clean anti-aliased eyelashes, irises & lips!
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
    Vec4 col_tip)
{
    segs = std::max(4, segs);
    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());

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
        const Vec2 uv{2.0f, t}; // Silky Bezier Hair Ribbon channel!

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
    m.vertices.push_back({p3 + tip_t * 0.004f, tip_t, col_tip, {2.0f, 1.0f}});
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
// 4. Sculpted Anime Head (Tapered Chin, Gentle Cheeks, Subtle Nose Ridge & Face UV)
// =============================================================================
inline void append_sculpted_anime_head(MeshData& m, Vec3 head_c, const BunnyHeadRecipe& recipe) {
    static constexpr int kLat = 26;
    static constexpr int kLon = 36;
    static constexpr float kFaceSpanRad = 1.15f; // +-66 deg front face UV window

    auto eval_head_surface = [&](float lat_t, float lon_t) noexcept -> Vec3 {
        // phi in [-pi/2 (chin), +pi/2 (crown)], theta in [-pi, +pi] (0 = +Z front nose!)
        const float phi = -0.5f * kPi + lat_t * kPi;
        const float theta = -kPi + lon_t * kTwoPi;
        const float cp = std::cos(phi);
        const float sp = std::sin(phi);
        const float st = std::sin(theta);
        const float ct = std::cos(theta);

        // Base refined anime cranium proportions
        float rx = 0.097f;
        float ry = 0.114f;
        float rz = 0.099f;

        // Graceful tapered anime chin & V-jawline below mid-face (sp < -0.18)!
        const float lower_t = bunny_sdf::smoothstep_f(-0.12f, -0.92f, sp);
        rx *= (1.0f - 0.34f * lower_t);
        rz *= (1.0f - 0.16f * lower_t);

        // Soft gentle anime cheek fullness at |theta| ~ 42 deg, sp ~ -0.25
        const float cheek_ang = std::exp(-std::pow((std::fabs(theta) - 0.74f) / 0.42f, 2.0f));
        const float cheek_y   = std::exp(-std::pow((sp + 0.24f) / 0.30f, 2.0f));
        const float cheek_puff = 0.0055f * cheek_ang * cheek_y;

        // Subtle forward chin point (authentic anime side-profile jawline, NOT an egg!)
        const float chin_fwd = 0.011f * bunny_sdf::smoothstep_f(-0.42f, -0.95f, sp) * std::fmax(0.0f, ct);

        // Delicate tiny anime nose ridge at front centerline (theta ~ 0, sp ~ -0.24)
        const float nose_x = std::exp(-std::pow(theta / 0.14f, 2.0f));
        const float nose_y = std::exp(-std::pow((sp + 0.22f) / 0.14f, 2.0f));
        const float nose_bump = 0.0048f * nose_x * nose_y * bunny_sdf::smoothstep_f(0.5f, 0.9f, ct);

        // Gentle flattening across upper eye plane so 2D procedural anime eyes read crisp & undistorted
        const float eye_plane = std::exp(-std::pow((std::fabs(theta) - 0.34f) / 0.28f, 2.0f))
                              * std::exp(-std::pow((sp + 0.01f) / 0.22f, 2.0f))
                              * bunny_sdf::smoothstep_f(0.4f, 0.9f, ct);
        const float eye_recess = -0.0022f * eye_plane;

        const float x = (rx + cheek_puff) * cp * st;
        const float y = ry * sp;
        const float z = (rz + cheek_puff * 0.5f) * cp * ct + chin_fwd + nose_bump + eye_recess;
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
inline void append_anime_head_hair_and_ears(MeshData& m, const BunnyHeadRecipe& recipe) {
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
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

    // 3. Layered Curved Flat Bezier Front Bangs (9 silky ribbons cleanly framing the anime eyes!)
    //    Carefully curved over the forehead so they NEVER poke into or occlude the glowing blue-violet irises!
    {
        struct BangSpec {
            float x0, y0, z0;
            float x1, y1, z1;
            float x2, y2, z2;
            float x3, y3, z3;
            float w_root, w_mid, w_tip, thick;
        };
        const BangSpec bangs[9] = {
            // Center wispy part lock dipping softly between the eyebrows
            { 0.004f, 1.662f, 0.036f,  0.006f, 1.648f, 0.098f,  0.004f, 1.602f, 0.116f, -0.003f, 1.552f, 0.113f, 0.017f, 0.016f, 0.002f, 0.0055f},
            // Inner-left & inner-right layered bangs grazing gracefully above inner brows
            {-0.018f, 1.660f, 0.034f, -0.026f, 1.644f, 0.097f, -0.022f, 1.600f, 0.114f, -0.016f, 1.558f, 0.111f, 0.019f, 0.018f, 0.002f, 0.0055f},
            { 0.022f, 1.660f, 0.034f,  0.030f, 1.644f, 0.097f,  0.026f, 1.600f, 0.114f,  0.020f, 1.558f, 0.111f, 0.019f, 0.018f, 0.002f, 0.0055f},
            // Mid-left & mid-right parted sweep framing the outer eyebrows
            {-0.042f, 1.654f, 0.026f, -0.062f, 1.634f, 0.088f, -0.064f, 1.588f, 0.104f, -0.056f, 1.546f, 0.101f, 0.021f, 0.020f, 0.003f, 0.0060f},
            { 0.044f, 1.654f, 0.026f,  0.064f, 1.634f, 0.088f,  0.066f, 1.588f, 0.104f,  0.058f, 1.546f, 0.101f, 0.021f, 0.020f, 0.003f, 0.0060f},
            // Outer temple curved bangs curving softly past outer eye corners
            {-0.066f, 1.642f, 0.018f, -0.090f, 1.616f, 0.072f, -0.096f, 1.566f, 0.088f, -0.084f, 1.514f, 0.086f, 0.022f, 0.021f, 0.003f, 0.0060f},
            { 0.066f, 1.642f, 0.018f,  0.090f, 1.616f, 0.072f,  0.096f, 1.566f, 0.088f,  0.084f, 1.514f, 0.086f, 0.022f, 0.021f, 0.003f, 0.0060f},
            // Upper crown airy wispy over-strands for layered depth
            {-0.030f, 1.668f, 0.020f, -0.046f, 1.652f, 0.090f, -0.044f, 1.612f, 0.112f, -0.036f, 1.576f, 0.111f, 0.014f, 0.013f, 0.002f, 0.0045f},
            { 0.032f, 1.668f, 0.020f,  0.048f, 1.652f, 0.090f,  0.046f, 1.612f, 0.112f,  0.038f, 1.576f, 0.111f, 0.014f, 0.013f, 0.002f, 0.0045f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.x2 * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
            add_hair_ribbon(m,
                {hx + b.x0, b.y0, hz + b.z0},
                {hx + b.x1, b.y1, hz + b.z1},
                {hx + b.x2, b.y2, hz + b.z2},
                {hx + b.x3, b.y3, hz + b.z3},
                out_h, b.w_root, b.w_mid, b.w_tip, b.thick, 9, recipe.hair_root, recipe.hair_tip);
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
            // Core central cascading S-curve ribbons (back-most luminous outer cascade)
            {{-0.024f, 1.628f, -0.205f}, {-0.108f, 1.340f, -0.258f}, {-0.092f, 0.860f, -0.224f}, 0.026f, 0.044f, 0.004f, 0.012f, -0.15f, -1.0f},
            {{-0.052f, 1.616f, -0.198f}, {-0.146f, 1.320f, -0.246f}, {-0.128f, 0.895f, -0.218f}, 0.024f, 0.038f, 0.004f, 0.010f, -0.45f, -0.9f},
            {{ 0.010f, 1.618f, -0.200f}, {-0.056f, 1.330f, -0.252f}, {-0.048f, 0.910f, -0.226f}, 0.024f, 0.038f, 0.004f, 0.010f,  0.25f, -0.95f},
            // Mid-depth lush volume ribbons (slightly closer to -Z = -0.21, still cleanly >6 cm behind white bunny tail!)
            {{-0.036f, 1.592f, -0.186f}, {-0.118f, 1.295f, -0.232f}, {-0.104f, 0.945f, -0.214f}, 0.022f, 0.036f, 0.003f, 0.011f, -0.25f, -0.95f},
            {{-0.004f, 1.588f, -0.184f}, {-0.072f, 1.280f, -0.230f}, {-0.068f, 0.975f, -0.214f}, 0.020f, 0.032f, 0.003f, 0.010f,  0.10f, -1.0f},
            // Outer lively swept wing strands giving airy anime movement & silhouette!
            {{-0.076f, 1.595f, -0.182f}, {-0.178f, 1.295f, -0.222f}, {-0.162f, 0.960f, -0.202f}, 0.018f, 0.028f, 0.003f, 0.008f, -0.75f, -0.65f},
            {{ 0.034f, 1.598f, -0.184f}, {-0.018f, 1.310f, -0.236f}, {-0.014f, 0.995f, -0.218f}, 0.018f, 0.028f, 0.003f, 0.008f,  0.60f, -0.80f},
            // Upper crown bounce-arc wispy strands catching nightclub rim light
            {{-0.028f, 1.656f, -0.208f}, {-0.122f, 1.435f, -0.268f}, {-0.136f, 1.075f, -0.240f}, 0.015f, 0.024f, 0.002f, 0.006f, -0.25f, -1.0f},
            {{ 0.018f, 1.648f, -0.204f}, {-0.044f, 1.420f, -0.264f}, {-0.034f, 1.095f, -0.238f}, 0.014f, 0.022f, 0.002f, 0.006f,  0.30f, -1.0f},
            // Lower flared wispy tip-curl accent strands
            {{-0.064f, 1.568f, -0.194f}, {-0.160f, 1.240f, -0.236f}, {-0.184f, 0.915f, -0.212f}, 0.014f, 0.020f, 0.002f, 0.006f, -0.65f, -0.75f},
            {{ 0.004f, 1.572f, -0.192f}, {-0.088f, 1.225f, -0.246f}, {-0.062f, 0.840f, -0.228f}, 0.016f, 0.024f, 0.002f, 0.007f,  0.15f, -1.0f}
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

// =============================================================================
// 6. Complete Modular Character Assembly (Caches Fine SDF + Smooth Limbs ONCE!)
// =============================================================================
[[nodiscard]] inline MeshData assemble_stylized_bunny_character(const BunnyCharacterRecipe& recipe) {
    static const MeshData kCachedBaseBody = bunny_sdf::bake_body_surface_nets();

    MeshData m = kCachedBaseBody;
    bunny_sdf::append_bodysuit_shell_and_trim(m, recipe.body);
    bunny_sdf::append_hands_and_body_accessories(m, recipe.body);
    append_anime_head_hair_and_ears(m, recipe.head);
    return m;
}

} // namespace bunny_head

} // namespace gp::app
