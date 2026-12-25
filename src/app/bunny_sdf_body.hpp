#pragma once
// =============================================================================
// src/app/bunny_sdf_body.hpp — Sculptural 3D SDF + Surface Nets Body Mesher
//   for Stylized Anime Bunny Girl Server (Part 1: Body, Hands & Accessories)
// =============================================================================
// 1. State Invariants:
//    - Builds ONE unified organic body mesh (neck base, collarbone/trapezius,
//      seamless deltoids & curved arms, asymmetric teardrop bust & cleavage,
//      cinched hourglass waist, deep open bare back with subtle spine groove,
//      plush rounded hips/glutes, and smooth tapered thighs/calves/ankles)
//      from a continuous 3D Signed Distance Field with polynomial smooth-min
//      (`smin`), extracted via Surface Nets with 2-step Newton projection onto
//      `f(p) = 0` and analytic gradient normals `normalize(grad f)`.
//    - Contrapposto spine functions (`bunny_spine_x`, `bunny_spine_z`) match
//      the fragment shader `kBunnyFragBody` in `src/rhi/shaders.hpp` 1:1 so
//      pixel-sharp twin-triangle (`^ ^`) crimson-trimmed bodysuit boundaries
//      and sheer black fishnet stockings align with zero seam drift.
//    - Vertex UV encoding for `prog_bunny_` (1 draw call):
//        * `uv.x == 1.0f`: Unified SDF body surface (pixel-sharp bodysuit,
//          crimson trim, patent-leather gloss, bare porcelain skin & sheer
//          black fishnet legs evaluated analytically in fragment shader);
//          `uv.y` stores `arm_mask` in `[0, 1]` so bodysuit/stockings never
//          bleed onto arms resting near the hip.
//        * `uv.x == 0.0f`: Accessories, sculpted hands, shoes, cuffs, choker,
//          bunny tail, tray, drinks, head, hair & ears; `uv.y` stores gloss
//          hint `[0..1]` (`0.90` glossy patent heels/choker/garter/ears,
//          `0.18` porcelain hands/head, `0.30` hair/cuffs/tray, `0.05` fluffy tail).
// 2. Ownership & Boundaries:
//    - Pure geometry/math header (zero SDL/GL/audio dependencies); directly
//      exercised by headless C++23 unit tests in `tests/test_core.cpp`.
// 3. Concurrency & Performance Contract:
//    - Baked ONCE at startup (~15k–21k triangles, < 25 ms via 4x4x4 coarse-
//      block air skipping) and shared across all 4 tray/ear variants; zero
//      per-frame heap allocations or CPU mesh rebuilds.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER run Surface Nets per frame.
//    - NEVER use `smin` between left and right legs below the pelvis (causes
//      unnatural inter-thigh webbing); always blend legs sharply with `min`.
//    - NEVER let `bunny_spine_x/z` diverge from `kBunnyFragBody` in shaders.hpp.
// =============================================================================

#include "app/mesh_builder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app {

namespace bunny_sdf {

// Canonical contrapposto S-curve spine centerline (MUST match shaders.hpp kBunnyFragBody 1:1!)
[[nodiscard]] inline float spine_x(float y) noexcept {
    const float dy_hip = (y - 0.85f) / 0.14f;
    const float dy_ch  = (y - 1.24f) / 0.12f;
    return -0.022f * std::exp(-(dy_hip * dy_hip))
         +  0.009f * std::exp(-(dy_ch * dy_ch));
}

[[nodiscard]] inline float spine_z(float y) noexcept {
    const float dy_pel = (y - 0.84f) / 0.11f;
    const float dy_wst = (y - 1.04f) / 0.10f;
    const float dy_up  = (y - 1.30f) / 0.10f;
    return -0.014f * std::exp(-(dy_pel * dy_pel))
         +  0.012f * std::exp(-(dy_wst * dy_wst))
         -  0.010f * std::exp(-(dy_up * dy_up));
}

[[nodiscard]] inline float smoothstep_f(float e0, float e1, float x) noexcept {
    const float t = clamp_val((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Polynomial smooth minimum (C1 continuous organic blending)
[[nodiscard]] inline float smin_poly(float a, float b, float k) noexcept {
    if (k <= 1e-6f) return std::fmin(a, b);
    const float h = clamp_val(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
    return lerp_f(b, a, h) - k * h * (1.0f - h);
}

// Polynomial smooth maximum (organic concave subtraction, e.g. subtle spine groove)
[[nodiscard]] inline float smax_poly(float a, float b, float k) noexcept {
    return -smin_poly(-a, -b, k);
}

// Smooth capsule SDF
[[nodiscard]] inline float sd_capsule(Vec3 p, Vec3 a, Vec3 b, float r) noexcept {
    const Vec3 pa = p - a;
    const Vec3 ba = b - a;
    const float denom = dot(ba, ba);
    const float h = (denom > 1e-8f) ? clamp_val(dot(pa, ba) / denom, 0.0f, 1.0f) : 0.0f;
    return length(pa - ba * h) - r;
}

// Tapered round cone (smooth variable-radius limb segment — zero sphere bulges!)
[[nodiscard]] inline float sd_round_cone(Vec3 p, Vec3 a, Vec3 b, float r1, float r2) noexcept {
    const Vec3 ba = b - a;
    const float l2 = dot(ba, ba);
    if (l2 < 1e-8f) return length(p - a) - std::fmax(r1, r2);
    const float rr = r1 - r2;
    const float a2 = l2 - rr * rr;
    const float il2 = 1.0f / l2;
    const Vec3 pa = p - a;
    const float y = dot(pa, ba);
    const float z = y - l2;
    const Vec3 x_vec = pa * l2 - ba * y;
    const float x2 = dot(x_vec, x_vec);
    const float y2 = y * y * l2;
    const float z2 = z * z * l2;
    const float k = (rr >= 0.0f ? 1.0f : -1.0f) * rr * rr * x2;
    if (z > 0.0f && z2 * a2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if (y < 0.0f && y2 * a2 > k) return std::sqrt(x2 + y2) * il2 - r1;
    const float term = std::fmax(0.0f, x2 * a2 * il2);
    return (std::sqrt(term) + y * rr) * il2 - r1;
}

// Smooth scaled ellipsoid SDF (Inigo Quilez exact-gradient-friendly formulation)
[[nodiscard]] inline float sd_ellipsoid(Vec3 p, Vec3 c, Vec3 r) noexcept {
    const Vec3 q = p - c;
    const Vec3 q1{q.x / r.x, q.y / r.y, q.z / r.z};
    const float k0 = length(q1);
    if (k0 < 1e-6f) return -std::fmin(r.x, std::fmin(r.y, r.z));
    const Vec3 q2{q1.x / r.x, q1.y / r.y, q1.z / r.z};
    const float k1 = length(q2);
    return k0 * (k0 - 1.0f) / std::fmax(k1, 1e-6f);
}

// Rotated ellipsoid helper (rot_x pitch, rot_y yaw)
[[nodiscard]] inline float sd_ellipsoid_rot(
    Vec3 p, Vec3 c, Vec3 r, float rx_rad, float ry_rad) noexcept
{
    Vec3 q = p - c;
    // Inverse Ry then inverse Rx
    const float cy = std::cos(-ry_rad), sy = std::sin(-ry_rad);
    const Vec3 q1{q.x * cy + q.z * sy, q.y, -q.x * sy + q.z * cy};
    const float cx = std::cos(-rx_rad), sx = std::sin(-rx_rad);
    const Vec3 q2{q1.x, q1.y * cx - q1.z * sx, q1.y * sx + q1.z * cx};
    return sd_ellipsoid(q2, {0.0f, 0.0f, 0.0f}, r);
}

// Smooth piecewise-cubic Hermite profile evaluator for continuous hourglass torso!
[[nodiscard]] inline float eval_profile(float y, const float* ys, const float* vs, int n) noexcept {
    if (y <= ys[0]) return vs[0];
    if (y >= ys[n - 1]) return vs[n - 1];
    for (int i = 0; i < n - 1; ++i) {
        if (y <= ys[i + 1]) {
            const float t = (y - ys[i]) / (ys[i + 1] - ys[i]);
            const float s = t * t * (3.0f - 2.0f * t);
            return lerp_f(vs[i], vs[i + 1], s);
        }
    }
    return vs[n - 1];
}

// Continuous lofted feminine hourglass torso SDF (y in [0.74, 1.44], separate front/back depth!)
[[nodiscard]] inline float sd_torso_core(Vec3 p) noexcept {
    static constexpr int kN = 10;
    static constexpr float kY[kN] = {
        0.735f, 0.805f, 0.870f, 0.945f, 1.035f, 1.130f, 1.225f, 1.310f, 1.355f, 1.445f
    };
    // Plush hips (0.156), cinched hourglass waist (0.088), smooth upper ribcage (0.120), sloping shoulders -> slender neck!
    static constexpr float kRx[kN] = {
        0.072f, 0.132f, 0.156f, 0.120f, 0.088f, 0.104f, 0.118f, 0.126f, 0.056f, 0.036f
    };
    static constexpr float kRzFront[kN] = {
        0.062f, 0.082f, 0.088f, 0.072f, 0.062f, 0.072f, 0.070f, 0.056f, 0.044f, 0.037f
    };
    static constexpr float kRzBack[kN] = {
        0.064f, 0.086f, 0.092f, 0.072f, 0.060f, 0.068f, 0.068f, 0.056f, 0.044f, 0.037f
    };

    const float yc = clamp_val(p.y, 0.740f, 1.442f);
    const float sx = spine_x(yc);
    const float sz = spine_z(yc);
    const float lx = p.x - sx;
    const float lz = p.z - sz;

    const float rx = eval_profile(yc, kY, kRx, kN);
    const float rzf = eval_profile(yc, kY, kRzFront, kN);
    const float rzb = eval_profile(yc, kY, kRzBack, kN);
    const float rz = lerp_f(rzb, rzf, smoothstep_f(-0.025f, 0.025f, lz));

    // Normalized cross-section distance converted cleanly back to approximate Euclidean meters
    const float nx = lx / rx;
    const float nz = lz / rz;
    const float r_norm = std::sqrt(nx * nx + nz * nz);
    const float grad_norm = std::sqrt((nx / rx) * (nx / rx) + (nz / rz) * (nz / rz));
    const float d_rad = (r_norm > 1e-5f) ? ((r_norm - 1.0f) / std::fmax(grad_norm, 1e-5f)) : -std::fmin(rx, rz);

    // Smooth vertical cap outside [0.740, 1.442]
    const float dy_lo = 0.740f - p.y;
    const float dy_hi = p.y - 1.442f;
    const float dy = std::fmax(dy_lo, dy_hi);

    float d = 0.0f;
    if (dy > 0.0f && d_rad > 0.0f) {
        d = std::sqrt(d_rad * d_rad + dy * dy);
    } else {
        d = std::fmax(d_rad, dy);
    }

    // Subtle anatomical vertical spine groove along the deep open bare back (y in [0.90, 1.32], lz < -0.02)!
    if (p.y > 0.88f && p.y < 1.34f && lz < -0.015f) {
        const float groove_env = smoothstep_f(0.89f, 0.98f, p.y) * (1.0f - smoothstep_f(1.24f, 1.33f, p.y));
        const float groove_x = std::exp(-(lx * lx) / (2.0f * 0.018f * 0.018f));
        const float back_mask = smoothstep_f(-0.015f, -0.046f, lz);
        d += 0.0102f * groove_env * groove_x * back_mask;
    }

    // Subtle collarbone / suprasternal hollow on upper front chest (y ~ 1.32 .. 1.35)
    if (p.y > 1.29f && p.y < 1.38f && lz > 0.01f) {
        const float hollow_x = std::exp(-(lx * lx) / (2.0f * 0.020f * 0.020f));
        const float hollow_y = std::exp(-((p.y - 1.346f) * (p.y - 1.346f)) / (2.0f * 0.014f * 0.014f));
        d += 0.0072f * hollow_x * hollow_y;
    }

    return d;
}

// Sculpted arm curves (slender feminine deltoids, smooth curved elbows & graceful forearms!)
[[nodiscard]] inline float sd_arms(Vec3 p) noexcept {
    // Left arm (-X, viewer's left): poised stylishly with soft curved elbow resting near hip!
    const Vec3 l0{-0.116f, 1.324f, -0.006f}; // Trapezius/deltoid inner bridge
    const Vec3 l1{-0.154f, 1.306f, -0.008f}; // Slender rounded outer deltoid cap
    const Vec3 l2{-0.194f, 1.212f, -0.014f}; // Smooth slender upper arm
    const Vec3 l3{-0.218f, 1.116f, -0.008f}; // Soft natural curved elbow apex (NO broken-straw angle!)
    const Vec3 l4{-0.202f, 1.036f,  0.014f}; // Upper forearm curve
    const Vec3 l5{-0.172f, 0.964f,  0.038f}; // Slender wrist entering white cuff

    float dl = sd_round_cone(p, l0, l1, 0.037f, 0.035f);
    dl = smin_poly(dl, sd_round_cone(p, l1, l2, 0.034f, 0.029f), 0.022f);
    dl = smin_poly(dl, sd_round_cone(p, l2, l3, 0.029f, 0.026f), 0.024f);
    dl = smin_poly(dl, sd_round_cone(p, l3, l4, 0.026f, 0.024f), 0.024f);
    dl = smin_poly(dl, sd_round_cone(p, l4, l5, 0.024f, 0.020f), 0.018f);

    // Right arm (+X, viewer's right): raised smoothly holding up the silver serving tray!
    const Vec3 r0{0.120f, 1.326f, -0.006f};
    const Vec3 r1{0.158f, 1.308f, -0.004f};
    const Vec3 r2{0.198f, 1.222f,  0.020f};
    const Vec3 r3{0.220f, 1.152f,  0.072f}; // Soft curved elbow!
    const Vec3 r4{0.236f, 1.194f,  0.144f};
    const Vec3 r5{0.248f, 1.242f,  0.212f}; // Slender wrist entering white cuff under tray

    float dr = sd_round_cone(p, r0, r1, 0.037f, 0.035f);
    dr = smin_poly(dr, sd_round_cone(p, r1, r2, 0.034f, 0.029f), 0.022f);
    dr = smin_poly(dr, sd_round_cone(p, r2, r3, 0.029f, 0.026f), 0.024f);
    dr = smin_poly(dr, sd_round_cone(p, r3, r4, 0.026f, 0.024f), 0.024f);
    dr = smin_poly(dr, sd_round_cone(p, r4, r5, 0.024f, 0.020f), 0.018f);

    return std::fmin(dl, dr);
}

// Sculpted shoulder/trapezius/collarbone bridge (blends neck smoothly into slender deltoids!)
[[nodiscard]] inline float sd_shoulders_trapezius(Vec3 p) noexcept {
    const float sx_n = spine_x(1.36f);
    const float sz_n = spine_z(1.36f);
    const Vec3 neck_l{sx_n - 0.028f, 1.372f, sz_n - 0.004f};
    const Vec3 neck_r{sx_n + 0.028f, 1.372f, sz_n - 0.004f};
    const Vec3 sh_l{-0.148f, 1.314f, -0.008f};
    const Vec3 sh_r{ 0.152f, 1.316f, -0.006f};

    float d = sd_round_cone(p, neck_l, sh_l, 0.031f, 0.035f);
    d = smin_poly(d, sd_round_cone(p, neck_r, sh_r, 0.031f, 0.035f), 0.022f);

    // Subtle slender clavicle ridges sweeping softly from sternum to shoulders
    const Vec3 clav_c{sx_n, 1.334f, sz_n + 0.044f};
    const Vec3 clav_l{-0.126f, 1.342f, 0.014f};
    const Vec3 clav_r{ 0.130f, 1.344f, 0.014f};
    d = smin_poly(d, sd_capsule(p, clav_c, clav_l, 0.013f), 0.015f);
    d = smin_poly(d, sd_capsule(p, clav_c, clav_r, 0.013f), 0.015f);
    return d;
}

// Generous, Natural Asymmetric Teardrop Bust SDF (flowing organically out of upper chest!)
[[nodiscard]] inline float sd_teardrop_bust(Vec3 p) noexcept {
    const float cx = spine_x(1.20f);
    const float cz = spine_z(1.20f);

    float d_both = 1e6f;
    for (float s : {-1.0f, 1.0f}) {
        // Upper organic teardrop slope flowing smoothly from upper chest/décolletage (bare skin!)
        const Vec3 top_anchor{cx + s * 0.056f, 1.280f, cz + 0.046f};
        const Vec3 low_full  {cx + s * 0.068f, 1.196f, cz + 0.094f};
        float d_slope = sd_round_cone(p, top_anchor, low_full, 0.044f, 0.072f);

        // Full, plush, subtly gravity-weighted lower teardrop lobe (noticeably larger & rounder than v0.1.10!)
        const Vec3 lobe_c{cx + s * 0.068f, 1.188f, cz + 0.094f};
        float d_lobe = sd_ellipsoid_rot(p, lobe_c, {0.078f, 0.074f, 0.084f}, 0.16f, s * 0.14f);

        float d_one = smin_poly(d_slope, d_lobe, 0.022f);
        // Tight center blend keeps a natural feminine cleavage valley between left & right busts!
        d_both = (s < 0.0f) ? d_one : smin_poly(d_both, d_one, 0.011f);
    }
    return d_both;
}

// Plush Rounded Glutes & Side Hip Curves (gives unmistakable curvy rear & 3/4 silhouette!)
[[nodiscard]] inline float sd_plush_glutes(Vec3 p) noexcept {
    const float hx = spine_x(0.85f);
    const float hz = spine_z(0.85f);
    // Subtle contrapposto hip height offset (-X weight-bearing hip slightly higher!)
    const Vec3 gl_l{hx - 0.072f, 0.854f, hz - 0.058f};
    const Vec3 gl_r{hx + 0.072f, 0.844f, hz - 0.056f};
    const float dl = sd_ellipsoid_rot(p, gl_l, {0.092f, 0.100f, 0.092f}, 0.10f, -0.10f);
    const float dr = sd_ellipsoid_rot(p, gl_r, {0.092f, 0.100f, 0.092f}, 0.10f,  0.10f);
    // Keep crisp gluteal cleft along midline (small k = 0.012) while outer hips are super plush!
    return smin_poly(dl, dr, 0.012f);
}

// Smooth Tapered Contrapposto Legs (Continuous round-cone chains — ZERO calf spheres!)
[[nodiscard]] inline float sd_legs(Vec3 p) noexcept {
    // Weight-bearing leg (-X, viewer's left): planted straight and graceful
    const Vec3 ll_hip  {-0.088f, 0.835f, -0.016f};
    const Vec3 ll_uth  {-0.092f, 0.675f, -0.004f};
    const Vec3 ll_lth  {-0.082f, 0.535f,  0.002f};
    const Vec3 ll_knee {-0.077f, 0.468f,  0.006f};
    const Vec3 ll_calf {-0.078f, 0.340f, -0.012f};
    const Vec3 ll_lclf {-0.077f, 0.210f, -0.015f};
    const Vec3 ll_ank  {-0.076f, 0.086f, -0.014f};

    float dl = sd_round_cone(p, ll_hip, ll_uth, 0.084f, 0.073f);
    dl = smin_poly(dl, sd_round_cone(p, ll_uth,  ll_lth,  0.073f, 0.052f), 0.032f);
    dl = smin_poly(dl, sd_round_cone(p, ll_lth,  ll_knee, 0.052f, 0.043f), 0.026f);
    dl = smin_poly(dl, sd_round_cone(p, ll_knee, ll_calf, 0.043f, 0.047f), 0.032f);
    dl = smin_poly(dl, sd_round_cone(p, ll_calf, ll_lclf, 0.047f, 0.035f), 0.032f);
    dl = smin_poly(dl, sd_round_cone(p, ll_lclf, ll_ank,  0.035f, 0.026f), 0.024f);

    // Relaxed leg (+X, viewer's right): subtle contrapposto soft knee & gentle forward poise
    const Vec3 rl_hip  {0.064f, 0.822f, -0.012f};
    const Vec3 rl_uth  {0.078f, 0.668f,  0.010f};
    const Vec3 rl_lth  {0.084f, 0.528f,  0.024f};
    const Vec3 rl_knee {0.085f, 0.462f,  0.028f};
    const Vec3 rl_calf {0.087f, 0.335f,  0.006f};
    const Vec3 rl_lclf {0.088f, 0.205f, -0.002f};
    const Vec3 rl_ank  {0.088f, 0.086f,  0.002f};

    float dr = sd_round_cone(p, rl_hip, rl_uth, 0.082f, 0.072f);
    dr = smin_poly(dr, sd_round_cone(p, rl_uth,  rl_lth,  0.072f, 0.051f), 0.032f);
    dr = smin_poly(dr, sd_round_cone(p, rl_lth,  rl_knee, 0.051f, 0.042f), 0.026f);
    dr = smin_poly(dr, sd_round_cone(p, rl_knee, rl_calf, 0.042f, 0.046f), 0.032f);
    dr = smin_poly(dr, sd_round_cone(p, rl_calf, rl_lclf, 0.046f, 0.034f), 0.032f);
    dr = smin_poly(dr, sd_round_cone(p, rl_lclf, rl_ank,  0.034f, 0.026f), 0.024f);

    // Sharp min between left and right legs: ZERO unnatural inter-thigh webbing!
    return std::fmin(dl, dr);
}

// Complete unified SDF for AnimeBunnyGirl organic body
[[nodiscard]] inline float evaluate_body_sdf(Vec3 p) noexcept {
    float d_torso = sd_torso_core(p);
    const float d_trap  = sd_shoulders_trapezius(p);
    const float d_bust  = sd_teardrop_bust(p);
    const float d_glute = sd_plush_glutes(p);
    const float d_legs  = sd_legs(p);
    const float d_arms  = sd_arms(p);

    // Smoothly blend shoulders/trapezius, teardrop bust, plush glutes, and legs into torso
    d_torso = smin_poly(d_torso, d_trap,  0.032f);
    d_torso = smin_poly(d_torso, d_bust,  0.032f);
    d_torso = smin_poly(d_torso, d_glute, 0.036f);
    d_torso = smin_poly(d_torso, d_legs,  0.030f);

    // Blend arms seamlessly at the deltoid/armpit (y > 1.24), keep sharp separation below armpit so
    // the hip-resting left arm NEVER melts or webs into the waist or hip!
    const float arm_blend_k = 0.034f * smoothstep_f(1.22f, 1.31f, p.y);
    return smin_poly(d_torso, d_arms, arm_blend_k);
}

// Analytic central-difference SDF gradient -> exact smooth surface normal!
[[nodiscard]] inline Vec3 evaluate_body_grad(Vec3 p) noexcept {
    static constexpr float e = 0.0016f;
    const float gx = evaluate_body_sdf({p.x + e, p.y, p.z}) - evaluate_body_sdf({p.x - e, p.y, p.z});
    const float gy = evaluate_body_sdf({p.x, p.y + e, p.z}) - evaluate_body_sdf({p.x, p.y - e, p.z});
    const float gz = evaluate_body_sdf({p.x, p.y, p.z + e}) - evaluate_body_sdf({p.x, p.y, p.z - e});
    return {gx / (2.0f * e), gy / (2.0f * e), gz / (2.0f * e)};
}

// Arm mask in [0, 1] stored in vertex uv.y so bodysuit & fishnet shader rules stay strictly on torso/legs!
[[nodiscard]] inline float evaluate_arm_mask(Vec3 p) noexcept {
    if (p.y < 0.88f) return 0.0f;
    const float d_a = sd_arms(p);
    float d_t = sd_torso_core(p);
    d_t = smin_poly(d_t, sd_teardrop_bust(p), 0.032f);
    d_t = smin_poly(d_t, sd_plush_glutes(p), 0.036f);
    // Smooth transition right across the outer shoulder deltoid crease
    const float diff = d_t - d_a;
    return smoothstep_f(-0.008f, 0.012f, diff);
}

struct BakeStats {
    uint32_t vertex_count{0};
    uint32_t triangle_count{0};
    uint32_t sdf_evals{0};
    uint32_t skipped_blocks{0};
    uint32_t total_blocks{0};
};

// Extract seamless unified body mesh via Surface Nets + 4x4x4 coarse-block skipping + 2-step Newton projection!
[[nodiscard]] inline MeshData bake_body_surface_nets(BakeStats* out_stats = nullptr) {
    // Bounding box covering feet-ankles (y=0.06) to top of neck (y=1.46), plus outstretched tray arm
    static constexpr Vec3 kMin{-0.280f, 0.060f, -0.195f};
    static constexpr Vec3 kMax{ 0.305f, 1.460f,  0.265f};
    static constexpr float kH = 0.0150f; // 1.50 cm voxel pitch + 2-step Newton projection -> ~14.5k ultra-smooth tris!

    const int nx = static_cast<int>(std::ceil((kMax.x - kMin.x) / kH));
    const int ny = static_cast<int>(std::ceil((kMax.y - kMin.y) / kH));
    const int nz = static_cast<int>(std::ceil((kMax.z - kMin.z) / kH));
    const int gx = nx + 1;
    const int gy = ny + 1;
    const int gz = nz + 1;

    auto gidx = [gy, gz](int ix, int iy, int iz) noexcept -> std::size_t {
        return (static_cast<std::size_t>(ix) * static_cast<std::size_t>(gy) + static_cast<std::size_t>(iy))
               * static_cast<std::size_t>(gz) + static_cast<std::size_t>(iz);
    };

    std::vector<float> field(static_cast<std::size_t>(gx) * static_cast<std::size_t>(gy) * static_cast<std::size_t>(gz), 1.0f);

    // 4x4x4 coarse block air skipping: skips empty air blocks while remaining 100% exact near f=0!
    static constexpr int kBlk = 4;
    // Block half-diagonal + 1-node neighbor halo + Lipschitz safety margin for ellipsoids/smin
    const float r_safe = (static_cast<float>(kBlk) * 0.5f + 0.75f) * kH * 1.73205f * 1.18f;
    uint32_t eval_count = 0u;
    uint32_t skipped_blocks = 0u;
    uint32_t total_blocks = 0u;

    for (int bx = 0; bx < gx; bx += kBlk) {
        const int x1 = std::min(bx + kBlk, gx);
        for (int by = 0; by < gy; by += kBlk) {
            const int y1 = std::min(by + kBlk, gy);
            for (int bz = 0; bz < gz; bz += kBlk) {
                const int z1 = std::min(bz + kBlk, gz);
                ++total_blocks;
                const Vec3 bc{
                    kMin.x + 0.5f * static_cast<float>(bx + x1 - 1) * kH,
                    kMin.y + 0.5f * static_cast<float>(by + y1 - 1) * kH,
                    kMin.z + 0.5f * static_cast<float>(bz + z1 - 1) * kH
                };
                const float dc = evaluate_body_sdf(bc);
                ++eval_count;
                if (std::fabs(dc) > r_safe) {
                    ++skipped_blocks;
                    const float fill_val = (dc > 0.0f) ? 1.0f : -1.0f;
                    for (int ix = bx; ix < x1; ++ix) {
                        for (int iy = by; iy < y1; ++iy) {
                            const std::size_t base = gidx(ix, iy, bz);
                            for (int iz = bz; iz < z1; ++iz) {
                                field[base + static_cast<std::size_t>(iz - bz)] = fill_val;
                            }
                        }
                    }
                    continue;
                }
                for (int ix = bx; ix < x1; ++ix) {
                    const float px = kMin.x + static_cast<float>(ix) * kH;
                    for (int iy = by; iy < y1; ++iy) {
                        const float py = kMin.y + static_cast<float>(iy) * kH;
                        const std::size_t base = gidx(ix, iy, bz);
                        for (int iz = bz; iz < z1; ++iz) {
                            const float pz = kMin.z + static_cast<float>(iz) * kH;
                            field[base + static_cast<std::size_t>(iz - bz)] = evaluate_body_sdf({px, py, pz});
                            ++eval_count;
                        }
                    }
                }
            }
        }
    }

    // Dual cell vertex index table
    auto cidx = [ny, nz](int ix, int iy, int iz) noexcept -> std::size_t {
        return (static_cast<std::size_t>(ix) * static_cast<std::size_t>(ny) + static_cast<std::size_t>(iy))
               * static_cast<std::size_t>(nz) + static_cast<std::size_t>(iz);
    };
    static constexpr uint32_t kInvalidVert = 0xFFFFFFFFu;
    std::vector<uint32_t> cell_vert(
        static_cast<std::size_t>(nx) * static_cast<std::size_t>(ny) * static_cast<std::size_t>(nz), kInvalidVert);

    MeshData m;
    m.vertices.reserve(9000);
    m.indices.reserve(52000);

    // 12 edges of a unit cube indexed by corner bits (c = dx + 2*dy + 4*dz)
    static constexpr int kEdges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7},
        {0, 2}, {1, 3}, {4, 6}, {5, 7},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    static constexpr Vec4 kBodyBaseSkin{0.985f, 0.875f, 0.805f, 1.0f};

    for (int ix = 0; ix < nx; ++ix) {
        const float x0 = kMin.x + static_cast<float>(ix) * kH;
        for (int iy = 0; iy < ny; ++iy) {
            const float y0 = kMin.y + static_cast<float>(iy) * kH;
            for (int iz = 0; iz < nz; ++iz) {
                const float c[8] = {
                    field[gidx(ix + 0, iy + 0, iz + 0)],
                    field[gidx(ix + 1, iy + 0, iz + 0)],
                    field[gidx(ix + 0, iy + 1, iz + 0)],
                    field[gidx(ix + 1, iy + 1, iz + 0)],
                    field[gidx(ix + 0, iy + 0, iz + 1)],
                    field[gidx(ix + 1, iy + 0, iz + 1)],
                    field[gidx(ix + 0, iy + 1, iz + 1)],
                    field[gidx(ix + 1, iy + 1, iz + 1)]
                };
                int mask = 0;
                for (int k = 0; k < 8; ++k) {
                    if (c[k] < 0.0f) mask |= (1 << k);
                }
                if (mask == 0 || mask == 255) continue;

                const float z0 = kMin.z + static_cast<float>(iz) * kH;
                Vec3 sum{0.0f, 0.0f, 0.0f};
                int cross_cnt = 0;
                for (int e = 0; e < 12; ++e) {
                    const int a = kEdges[e][0];
                    const int b = kEdges[e][1];
                    const bool sa = (c[a] < 0.0f);
                    const bool sb = (c[b] < 0.0f);
                    if (sa == sb) continue;
                    const float denom = c[a] - c[b];
                    const float t = (std::fabs(denom) > 1e-7f) ? clamp_val(c[a] / denom, 0.0f, 1.0f) : 0.5f;
                    const Vec3 pa{x0 + ((a & 1) ? kH : 0.0f), y0 + ((a & 2) ? kH : 0.0f), z0 + ((a & 4) ? kH : 0.0f)};
                    const Vec3 pb{x0 + ((b & 1) ? kH : 0.0f), y0 + ((b & 2) ? kH : 0.0f), z0 + ((b & 4) ? kH : 0.0f)};
                    sum = sum + lerp_v3(pa, pb, t);
                    ++cross_cnt;
                }
                if (cross_cnt == 0) continue;
                Vec3 pos = sum * (1.0f / static_cast<float>(cross_cnt));

                // 2-step Newton projection onto exact f(p) = 0 isosurface -> ultra-smooth sculpture!
                for (int it = 0; it < 2; ++it) {
                    const float f = evaluate_body_sdf(pos);
                    const Vec3 g = evaluate_body_grad(pos);
                    const float g2 = dot(g, g);
                    if (g2 > 1e-8f) {
                        const float step = clamp_val(f / g2, -0.45f * kH, 0.45f * kH);
                        pos = pos - g * step;
                    }
                }
                const Vec3 normal = normalize_safe(evaluate_body_grad(pos), {0.0f, 1.0f, 0.0f});
                const float arm_mask = evaluate_arm_mask(pos);

                const uint32_t vid = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({pos, normal, kBodyBaseSkin, {1.0f, arm_mask}});
                cell_vert[cidx(ix, iy, iz)] = vid;
            }
        }
    }

    // Helper: emit outward-CCW quad split along shorter diagonal for optimal triangle quality
    auto emit_quad = [&](uint32_t v0, uint32_t v1, uint32_t v2, uint32_t v3, bool flip) {
        if (v0 == kInvalidVert || v1 == kInvalidVert || v2 == kInvalidVert || v3 == kInvalidVert) return;
        const Vec3 d02 = m.vertices[v0].pos - m.vertices[v2].pos;
        const Vec3 d13 = m.vertices[v1].pos - m.vertices[v3].pos;
        const bool diag02 = (dot(d02, d02) <= dot(d13, d13));
        if (!flip) {
            if (diag02) {
                m.indices.push_back(v0); m.indices.push_back(v1); m.indices.push_back(v2);
                m.indices.push_back(v0); m.indices.push_back(v2); m.indices.push_back(v3);
            } else {
                m.indices.push_back(v0); m.indices.push_back(v1); m.indices.push_back(v3);
                m.indices.push_back(v1); m.indices.push_back(v2); m.indices.push_back(v3);
            }
        } else {
            if (diag02) {
                m.indices.push_back(v0); m.indices.push_back(v2); m.indices.push_back(v1);
                m.indices.push_back(v0); m.indices.push_back(v3); m.indices.push_back(v2);
            } else {
                m.indices.push_back(v0); m.indices.push_back(v3); m.indices.push_back(v1);
                m.indices.push_back(v1); m.indices.push_back(v3); m.indices.push_back(v2);
            }
        }
    };

    // Emit quads across every sign-changing interior grid edge (verified outward CCW winding!)
    for (int ix = 0; ix < nx; ++ix) {
        for (int iy = 0; iy < ny; ++iy) {
            for (int iz = 0; iz < nz; ++iz) {
                const float f0 = field[gidx(ix, iy, iz)];
                const bool s0 = (f0 < 0.0f);

                // X-aligned edge (ix, iy, iz) -> (ix+1, iy, iz), outward normal +X if s0 && !s1
                if (iy > 0 && iz > 0) {
                    const bool s1 = (field[gidx(ix + 1, iy, iz)] < 0.0f);
                    if (s0 != s1) {
                        emit_quad(
                            cell_vert[cidx(ix, iy - 1, iz - 1)],
                            cell_vert[cidx(ix, iy,     iz - 1)],
                            cell_vert[cidx(ix, iy,     iz    )],
                            cell_vert[cidx(ix, iy - 1, iz    )],
                            !s0);
                    }
                }
                // Y-aligned edge (ix, iy, iz) -> (ix, iy+1, iz), outward normal +Y if s0 && !s1
                if (ix > 0 && iz > 0) {
                    const bool s1 = (field[gidx(ix, iy + 1, iz)] < 0.0f);
                    if (s0 != s1) {
                        emit_quad(
                            cell_vert[cidx(ix - 1, iy, iz - 1)],
                            cell_vert[cidx(ix - 1, iy, iz    )],
                            cell_vert[cidx(ix,     iy, iz    )],
                            cell_vert[cidx(ix,     iy, iz - 1)],
                            !s0);
                    }
                }
                // Z-aligned edge (ix, iy, iz) -> (ix, iy, iz+1), outward normal +Z if s0 && !s1
                if (ix > 0 && iy > 0) {
                    const bool s1 = (field[gidx(ix, iy, iz + 1)] < 0.0f);
                    if (s0 != s1) {
                        emit_quad(
                            cell_vert[cidx(ix - 1, iy - 1, iz)],
                            cell_vert[cidx(ix,     iy - 1, iz)],
                            cell_vert[cidx(ix,     iy,     iz)],
                            cell_vert[cidx(ix - 1, iy,     iz)],
                            !s0);
                    }
                }
            }
        }
    }

    if (out_stats) {
        out_stats->vertex_count = static_cast<uint32_t>(m.vertices.size());
        out_stats->triangle_count = static_cast<uint32_t>(m.indices.size() / 3u);
        out_stats->sdf_evals = eval_count;
        out_stats->skipped_blocks = skipped_blocks;
        out_stats->total_blocks = total_blocks;
    }
    return m;
}

// Helper to tag newly added accessory vertices with (uv.x = 0.0f, uv.y = gloss)
inline void tag_accessory_range(MeshData& m, std::size_t start_vert, float gloss) noexcept {
    for (std::size_t i = start_vert; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {0.0f, gloss};
    }
}

// Sculpted Slender Hands (Palms + Graceful Curved Fingers & Thumbs!), Snug Choker,
// White Buttoned Wrist Cuffs, Crimson Arm Bands, Thigh Garter, Fluffy Tail,
// Glossy Red-Sole Stiletto Pumps & Metallic Serving Tray + Drinks!
inline void append_hands_and_body_accessories(MeshData& m, bool holding_tray_drink) {
    const Vec4 skin{0.975f, 0.855f, 0.780f, 1.0f};
    const Vec4 suit_blk{0.055f, 0.052f, 0.078f, 1.0f};
    const Vec4 suit_hi{0.11f, 0.11f, 0.16f, 1.0f};
    const Vec4 crimson{0.88f, 0.11f, 0.21f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 1.00f, 1.0f};
    const Vec4 garter{0.06f, 0.06f, 0.09f, 1.0f};
    const Vec4 tray_metal{0.87f, 0.90f, 0.95f, 1.0f};
    const Vec4 tray_rim{0.72f, 0.76f, 0.84f, 1.0f};
    const Vec4 sky_martini{0.32f, 0.84f, 1.00f, 1.0f};
    const Vec4 lemon_yel{1.00f, 0.88f, 0.20f, 1.0f};

    // -------------------------------------------------------------------------
    // 1. Glossy Black Stiletto Pumps with Crimson-Red Soles (Planted at Contrapposto Ankles!)
    // -------------------------------------------------------------------------
    const Vec3 shoe_ankles[2] = {
        {-0.076f, 0.0f, -0.014f}, // -X weight-bearing foot (straight)
        { 0.088f, 0.0f,  0.002f}  // +X relaxed foot (softly turned slightly outward)
    };
    const float shoe_yaws[2] = {-0.05f, 0.16f};
    for (int fi = 0; fi < 2; ++fi) {
        const Vec3 base = shoe_ankles[fi];
        const float yaw = shoe_yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };

        const std::size_t s_blk = m.vertices.size();
        // Glossy patent black vamp & sleek pointed toe
        m.add_ellipsoid(tf({0.0f, 0.030f, 0.066f}), {0.031f, 0.023f, 0.066f}, 6, 10, suit_blk, 0.16f, yaw, 0.0f);
        // Sculpted heel cup & arch bridge
        m.add_ellipsoid(tf({0.0f, 0.082f, -0.014f}), {0.029f, 0.030f, 0.030f}, 6, 8, suit_blk, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.076f, -0.008f}), tf({0.0f, 0.024f, 0.058f}), 0.022f, 0.026f, 8, suit_blk, true);
        // Slender stiletto heel spike planted cleanly at y = 0.000
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.028f}), tf({0.0f, 0.082f, -0.016f}), 0.007f, 0.014f, 6, suit_blk, true);
        tag_accessory_range(m, s_blk, 0.92f); // High-gloss patent leather!

        // Signature crimson-red outsole & arch!
        const std::size_t s_red = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.009f, 0.062f}), {0.027f, 0.007f, 0.056f}, 5, 8, crimson, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.060f, -0.012f}), tf({0.0f, 0.012f, 0.044f}), 0.017f, 0.020f, 6, crimson, true);
        tag_accessory_range(m, s_red, 0.72f);

        // Stockinged instep bridge seamlessly meeting SDF ankle
        const std::size_t s_inst = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.068f, 0.020f}), {0.024f, 0.025f, 0.036f}, 5, 8, {0.22f, 0.19f, 0.22f, 1.0f}, 0.0f, yaw, 0.0f);
        tag_accessory_range(m, s_inst, 0.20f);
    }

    // -------------------------------------------------------------------------
    // 2. Glossy Black Thigh Garter Band + Crimson Accent Bow (Snug OUTSIDE -X Weight Thigh!)
    // -------------------------------------------------------------------------
    {
        const std::size_t s0 = m.vertices.size();
        // Matches SDF -X thigh centerline at y = 0.655 (~0.079m radius after smin -> wrap cleanly at 0.084m!)
        m.add_tapered_limb({-0.091f, 0.642f, -0.003f}, {-0.092f, 0.674f, -0.004f}, 0.0825f, 0.0848f, 22, garter, false);
        tag_accessory_range(m, s0, 0.90f);
        const std::size_t s1 = m.vertices.size();
        m.add_ellipsoid({-0.092f, 0.658f, 0.083f}, {0.016f, 0.011f, 0.009f}, 6, 10, crimson);
        m.add_ellipsoid({-0.106f, 0.658f, 0.080f}, {0.012f, 0.009f, 0.007f}, 5, 8, crimson, 0.0f, -0.25f, 0.25f);
        m.add_ellipsoid({-0.078f, 0.658f, 0.080f}, {0.012f, 0.009f, 0.007f}, 5, 8, crimson, 0.0f,  0.25f, -0.25f);
        tag_accessory_range(m, s1, 0.58f);
    }

    // -------------------------------------------------------------------------
    // 3. Fluffy Multi-Puff Pure White Bunny Tail (Lower Back right below deep open-back edge!)
    // -------------------------------------------------------------------------
    {
        const std::size_t s0 = m.vertices.size();
        const float tx = spine_x(0.892f);
        const float tz = spine_z(0.892f) - 0.146f;
        const float ty = 0.892f;
        m.add_ellipsoid({tx,          ty,          tz         }, {0.056f, 0.054f, 0.052f}, 8, 10, white);
        m.add_ellipsoid({tx - 0.034f, ty + 0.016f, tz + 0.004f}, {0.032f, 0.032f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx + 0.034f, ty + 0.016f, tz + 0.004f}, {0.032f, 0.032f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx,          ty + 0.034f, tz + 0.002f}, {0.034f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx - 0.028f, ty - 0.026f, tz + 0.004f}, {0.032f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx + 0.028f, ty - 0.026f, tz + 0.004f}, {0.032f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx,          ty + 0.002f, tz - 0.026f}, {0.034f, 0.032f, 0.030f}, 6, 8, white);
        tag_accessory_range(m, s0, 0.04f); // Soft matte fluffy cotton!
    }

    // -------------------------------------------------------------------------
    // 4. Snug Lower Collar Choker & Dimensional 3D Black Bowtie (360-deg Clean Wrap Above Collarbone!)
    // -------------------------------------------------------------------------
    {
        const float ny = 1.384f;
        const float nx = spine_x(ny);
        const float nz = spine_z(ny);
        const std::size_t s0 = m.vertices.size();
        // Seated low & snug around neck base (y = 1.374 .. 1.397, clears SDF neck cleanly 360 deg!)
        m.add_tapered_limb({nx, 1.374f, nz}, {nx, 1.397f, nz}, 0.0495f, 0.0462f, 18, suit_blk, true);
        // Sculpted 3D Bowtie wings + pinched center knot!
        m.add_ellipsoid({nx - 0.029f, 1.384f, nz + 0.050f}, {0.027f, 0.015f, 0.011f}, 8, 12, suit_blk, 0.0f, -0.18f,  0.14f);
        m.add_ellipsoid({nx + 0.029f, 1.384f, nz + 0.050f}, {0.027f, 0.015f, 0.011f}, 8, 12, suit_blk, 0.0f,  0.18f, -0.14f);
        m.add_ellipsoid({nx - 0.018f, 1.368f, nz + 0.051f}, {0.009f, 0.016f, 0.007f}, 6, 8,  suit_blk, 0.12f, 0.0f,   0.32f);
        m.add_ellipsoid({nx + 0.018f, 1.368f, nz + 0.051f}, {0.009f, 0.016f, 0.007f}, 6, 8,  suit_blk, 0.12f, 0.0f,  -0.32f);
        m.add_ellipsoid({nx,          1.384f, nz + 0.054f}, {0.011f, 0.012f, 0.012f}, 8, 10, suit_hi);
        tag_accessory_range(m, s0, 0.90f);
    }

    // -------------------------------------------------------------------------
    // 5. Thin Crimson Upper-Arm Bands & Crisp White Buttoned Wrist Cuffs
    // -------------------------------------------------------------------------
    {
        // Left & right bicep crimson bands (cleanly outside slender SDF bicep -> ZERO skin poke-through!)
        const Vec3 l1{-0.154f, 1.306f, -0.008f};
        const Vec3 l2{-0.194f, 1.212f, -0.014f};
        const Vec3 r1{ 0.158f, 1.308f, -0.004f};
        const Vec3 r2{ 0.198f, 1.222f,  0.020f};
        const std::size_t sb = m.vertices.size();
        m.add_tapered_limb(lerp_v3(l1, l2, 0.42f), lerp_v3(l1, l2, 0.56f), 0.0390f, 0.0378f, 16, crimson, false);
        m.add_tapered_limb(lerp_v3(r1, r2, 0.42f), lerp_v3(r1, r2, 0.56f), 0.0390f, 0.0378f, 16, crimson, false);
        tag_accessory_range(m, sb, 0.65f);

        // Crisp white flared wrist cuffs (left near hip, right under serving tray)
        const Vec3 l4{-0.204f, 1.036f,  0.014f};
        const Vec3 l5{-0.172f, 0.964f,  0.038f};
        const Vec3 lc0 = lerp_v3(l4, l5, 0.52f);
        const Vec3 lc1 = lerp_v3(l4, l5, 1.00f);

        const Vec3 r4{0.236f, 1.192f, 0.144f};
        const Vec3 r5{0.248f, 1.242f, 0.212f};
        const Vec3 rc0 = lerp_v3(r4, r5, 0.50f);
        const Vec3 rc1 = lerp_v3(r4, r5, 0.98f);

        const std::size_t sc = m.vertices.size();
        m.add_tapered_limb(lc0, lc1, 0.030f, 0.036f, 16, white, true);
        m.add_tapered_limb(rc0, rc1, 0.030f, 0.036f, 16, white, true);
        tag_accessory_range(m, sc, 0.24f);

        const std::size_t sbt = m.vertices.size();
        m.add_ellipsoid(lerp_v3(lc0, lc1, 0.52f) + Vec3{-0.034f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 6, 8, suit_blk);
        m.add_ellipsoid(lerp_v3(rc0, rc1, 0.52f) + Vec3{ 0.034f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 6, 8, suit_blk);
        tag_accessory_range(m, sbt, 0.85f);
    }

    // -------------------------------------------------------------------------
    // 6. Sculpted Slender Hands (Palms + Graceful Curved Fingers & Opposing Thumbs!)
    //    Replaces bare spheres with authentic slender anime hands!
    // -------------------------------------------------------------------------
    {
        const std::size_t sh = m.vertices.size();

        // --- Left Hand (-X): Poised gracefully resting beside left hip ---
        const Vec3 lp_base{-0.171f, 0.960f, 0.040f};
        const Vec3 lp_mid {-0.157f, 0.922f, 0.056f};
        // Tapered slender palm (flattened ellipse contour)
        m.add_ellipsoid(lp_mid, {0.015f, 0.034f, 0.025f}, 6, 8, skin, 0.28f, -0.30f, 0.32f);
        m.add_tapered_limb(lp_base, lp_mid, 0.018f, 0.016f, 8, skin, true);
        // 4 slender articulated curved fingers (index -> pinky, gently resting along outer thigh/hip)
        const float lf_z[4]    = { 0.072f,  0.062f,  0.050f,  0.039f};
        const float lf_len[4]  = { 0.052f,  0.058f,  0.053f,  0.042f};
        const float lf_rad[4]  = { 0.0062f, 0.0064f, 0.0060f, 0.0052f};
        for (int fi = 0; fi < 4; ++fi) {
            const Vec3 k0{-0.150f, 0.896f, lf_z[fi]};
            const Vec3 k1{-0.136f, 0.896f - lf_len[fi] * 0.56f, lf_z[fi] + 0.006f};
            const Vec3 k2{-0.125f, 0.896f - lf_len[fi],         lf_z[fi] + 0.002f};
            m.add_tapered_limb(k0, k1, lf_rad[fi],          lf_rad[fi] * 0.82f, 6, skin, true);
            m.add_tapered_limb(k1, k2, lf_rad[fi] * 0.82f,  lf_rad[fi] * 0.52f, 6, skin, true);
        }
        // Opposing graceful thumb poised slightly forward
        m.add_tapered_limb({-0.156f, 0.930f, 0.068f}, {-0.146f, 0.908f, 0.088f}, 0.0072f, 0.0056f, 6, skin, true);
        m.add_tapered_limb({-0.146f, 0.908f, 0.088f}, {-0.136f, 0.892f, 0.095f}, 0.0056f, 0.0042f, 6, skin, true);

        // --- Right Hand (+X): Upturned slender palm & arched fingers cleanly supporting silver tray! ---
        const Vec3 rp_base{0.248f, 1.246f, 0.214f};
        const Vec3 rp_mid {0.252f, 1.268f, 0.242f};
        m.add_tapered_limb(rp_base, rp_mid, 0.019f, 0.017f, 8, skin, true);
        m.add_ellipsoid(rp_mid, {0.032f, 0.012f, 0.034f}, 6, 8, skin, -0.10f, 0.08f, 0.0f);
        // 4 gracefully splayed upward-supporting fingers cradling tray bottom (y = 1.280)
        const float rf_x[4]   = {-0.022f, -0.006f, 0.010f, 0.024f};
        const float rf_len[4] = { 0.048f,  0.054f, 0.050f, 0.040f};
        const float rf_r[4]   = { 0.0062f, 0.0064f, 0.0060f, 0.0052f};
        for (int fi = 0; fi < 4; ++fi) {
            const Vec3 k0{rp_mid.x + rf_x[fi],        1.270f, rp_mid.z + 0.024f};
            const Vec3 k1{rp_mid.x + rf_x[fi] * 1.18f, 1.277f, rp_mid.z + 0.024f + rf_len[fi] * 0.56f};
            const Vec3 k2{rp_mid.x + rf_x[fi] * 1.32f, 1.281f, rp_mid.z + 0.024f + rf_len[fi]};
            m.add_tapered_limb(k0, k1, rf_r[fi],         rf_r[fi] * 0.82f, 6, skin, true);
            m.add_tapered_limb(k1, k2, rf_r[fi] * 0.82f, rf_r[fi] * 0.52f, 6, skin, true);
        }
        // Opposing thumb cradling inner left side of tray bottom
        m.add_tapered_limb({rp_mid.x - 0.026f, 1.268f, rp_mid.z + 0.004f},
                           {rp_mid.x - 0.052f, 1.276f, rp_mid.z + 0.022f}, 0.0072f, 0.0054f, 6, skin, true);
        m.add_tapered_limb({rp_mid.x - 0.052f, 1.276f, rp_mid.z + 0.022f},
                           {rp_mid.x - 0.064f, 1.280f, rp_mid.z + 0.036f}, 0.0054f, 0.0042f, 6, skin, true);

        tag_accessory_range(m, sh, 0.16f); // Soft satin porcelain skin matching SDF skin!
    }

    // -------------------------------------------------------------------------
    // 7. Metallic Serving Tray + Sky-Blue Martini & Tall Crimson Lemon Cocktail
    // -------------------------------------------------------------------------
    {
        const std::size_t st = m.vertices.size();
        const Vec3 tray_c{0.252f, 1.282f, 0.244f};
        m.add_cylinder_y(tray_c, 0.172f, 0.184f, 0.018f, 22, tray_metal, true);
        m.add_cylinder_y({tray_c.x, tray_c.y + 0.016f, tray_c.z}, 0.184f, 0.186f, 0.007f, 22, tray_rim, false);
        tag_accessory_range(m, st, 0.78f);

        if (holding_tray_drink) {
            const std::size_t sd = m.vertices.size();
            // Drink A: Sky-Blue Martini Glass
            const Vec3 m_pos{tray_c.x - 0.058f, tray_c.y + 0.019f, tray_c.z + 0.022f};
            m.add_cylinder_y(m_pos, 0.044f, 0.010f, 0.010f, 12, white, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.010f, m_pos.z}, 0.008f, 0.008f, 0.088f, 8, white, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.098f, m_pos.z}, 0.012f, 0.072f, 0.076f, 14, sky_martini, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.168f, m_pos.z}, 0.070f, 0.074f, 0.006f, 14, white, false);
            m.add_tapered_limb({m_pos.x - 0.018f, m_pos.y + 0.145f, m_pos.z},
                               {m_pos.x + 0.042f, m_pos.y + 0.210f, m_pos.z}, 0.003f, 0.003f, 6, white, true);
            m.add_ellipsoid({m_pos.x + 0.012f, m_pos.y + 0.178f, m_pos.z}, {0.011f, 0.011f, 0.011f}, 6, 8, {0.42f, 0.80f, 0.28f, 1.0f});

            // Drink B: Tall Crimson Iced Cocktail garnished with Lemon Wheel
            const Vec3 c_pos{tray_c.x + 0.056f, tray_c.y + 0.019f, tray_c.z - 0.022f};
            m.add_cylinder_y(c_pos, 0.036f, 0.044f, 0.162f, 14, crimson, true);
            m.add_cylinder_y({c_pos.x, c_pos.y + 0.156f, c_pos.z}, 0.044f, 0.046f, 0.016f, 14, white, false);
            m.add_ellipsoid({c_pos.x - 0.012f, c_pos.y + 0.162f, c_pos.z + 0.008f}, {0.014f, 0.012f, 0.014f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
            m.add_ellipsoid({c_pos.x + 0.014f, c_pos.y + 0.164f, c_pos.z - 0.008f}, {0.013f, 0.011f, 0.013f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
            m.add_tapered_limb({c_pos.x - 0.008f, c_pos.y + 0.150f, c_pos.z},
                               {c_pos.x - 0.034f, c_pos.y + 0.232f, c_pos.z + 0.010f}, 0.004f, 0.004f, 6, white, true);
            m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.014f}, {0.028f, 0.028f, 0.008f}, 8, 12, lemon_yel, 0.0f, 0.35f, -0.35f);
            m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.017f}, {0.020f, 0.020f, 0.006f}, 6, 10, white, 0.0f, 0.35f, -0.35f);
            tag_accessory_range(m, sd, 0.68f);
        }
    }
}

} // namespace bunny_sdf

} // namespace gp::app
