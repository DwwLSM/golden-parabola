#pragma once
// =============================================================================
// src/app/bunny_sdf_body.hpp — Sculptural Hybrid SDF Torso + Smooth Parametric
//   Limbs + Physical 3D Bodysuit Shell & Piping for AnimeBunnyGirl (v0.1.12)
// =============================================================================
// 1. State Invariants:
//    - Hybrid Body Architecture (ZERO voxel stair-stepping / beaded limbs!):
//        * Core organic torso, neck, smooth upper chest, seamless deltoids,
//          cleanly separated teardrop bust (hard min cleavage), cinched waist,
//          deep open bare back with subtle spine groove, plush rounded glutes
//          & upper thigh sockets are extracted from a fine 1.15 cm 3D SDF via
//          Surface Nets + 3-pass volume-preserving Taubin smoothing + Newton
//          re-projection onto f(p) = 0 with analytic gradient normals.
//        * Both legs (upper thigh -> smooth knee -> sculpted calf -> ankle)
//          and both arms (inside crimson bicep band -> smooth curved elbow ->
//          slender forearm -> wrist) are lofted as 24-segment cubic-spline
//          parametric tubes seamlessly matched to the SDF sockets -> 100%
//          sleek continuous silhouettes at macro close-up range.
//    - Physical 3D Bodysuit Shell (+2.8 mm proud of body) & Rolled 3D Crimson
//      Piping: constructed directly around the torso SDF with inward thickness
//      flanges and parameterized by BunnyOutfitCut:
//        * StraightDrop (34%): lower twin-triangle peaks (y = 1.258), strictly
//          monotonic straight diagonal drop to open back (y = 0.942), zero side
//          upward hook/scoop.
//        * HighScoop (34%): preserved taller v0.1.11 peak cut (y = 1.288).
//    - Vertex UV Material Channels for single-draw-call `prog_bunny_`:
//        * uv.x < -0.5f        : Textured 256x256 Anime Face (u = -(uv.x+1), v = uv.y)
//        * uv.x in (2.5, 3.5]  : Physical Patent-Leather Bodysuit Shell (uv.y = front_w)
//        * uv.x in (3.5, 4.5]  : Satin / Brocade / Lace Cloth (uv.y = sheen)
//        * uv.x >  4.5f        : Sheer Tulle / Organza Veil (alpha blended, uv.y = sheen)
//        * uv.x in (1.5, 2.5]  : Silky Bezier Hair Ribbon (uv.y = strand t in [0,1])
//        * uv.x in (0.5, 1.5]  : Skin + Sheer Black Fishnet Stocking Body (uv.y = arm_mask)
//        * uv.x in [-0.5, 0.5] : Accessories, 3D Crimson Piping, Hands, Shoes,
//                                Choker, Tail, Tray, Legacy Face & Ears (uv.y = gloss)
// 2. Ownership & Boundaries:
//    - Pure geometry/math header (zero SDL/GL/audio dependencies); directly
//      exercised by headless C++23 unit tests in `tests/test_core.cpp`.
// 3. Concurrency & Performance Contract:
//    - Base body (fine SDF torso + smooth limbs) is baked ONCE at startup
//      (< 25 ms) and cached; assembling outfit shell + accessories + head takes
//      < 2 ms only when variant/face/ear/tray state changes.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER run Surface Nets per frame.
//    - NEVER blend left and right bust lobes with large-radius smin (glues
//      cleavage together); always use hard min(left, right).
//    - NEVER place protruding clavicle capsules above y = 1.29–1.34 (carves
//      dark concave trough above the neckline peaks).
// =============================================================================

#include "app/mesh_builder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace gp::app {

namespace bunny_sdf {

enum class BunnyOutfitCut : uint8_t {
    StraightDrop = 0, // 34% — lower peaks (1.258), strictly monotonic straight diagonal to open back (0.942)
    HighScoop         // 34% — taller v0.1.11 scooped neckline cut (1.288)
};

// Reusable outfit/body color recipe (ready for multi-cosplayer venues such as Comic-Con!)
struct BunnyBodyRecipe {
    BunnyOutfitCut cut{BunnyOutfitCut::StraightDrop};
    Vec4 skin_color{0.975f, 0.855f, 0.780f, 1.0f};
    Vec4 suit_black{0.052f, 0.049f, 0.075f, 1.0f};
    Vec4 suit_hi{0.11f, 0.11f, 0.16f, 1.0f};
    Vec4 trim_color{0.88f, 0.10f, 0.21f, 1.0f};
    Vec4 cuff_color{0.98f, 0.98f, 1.00f, 1.0f};
    bool holding_tray_drink{true};
};

// Runtime-tunable Full-Body Proportion Parameters (Universal Layer, Zero-Regression at 1.0/0.0 Defaults!)
struct BodyProportionParams {
    float height_scale{1.0f};            // Overall uniform height scale (grounded at y = 0.0)
    float head_scale{1.0f};              // Isotropic head + hair + headgear scale around neck seat
    float neck_length_scale{1.0f};       // Neck vertical length multiplier
    float neck_y_offset{0.0f};           // Vertical head seat offset (m); auto-extends neck to prevent gaps
    float shoulder_width_scale{1.0f};    // Shoulder & deltoid width multiplier
    float torso_length_scale{1.0f};      // Hip-to-shoulder vertical length multiplier
    float waist_width_scale{1.0f};       // Waist width & depth contour multiplier
    float hip_width_scale{1.0f};         // Hip, pelvis & glute width multiplier
    float upper_arm_length_scale{1.0f};  // Shoulder-to-elbow length multiplier
    float lower_arm_length_scale{1.0f};  // Elbow-to-wrist length multiplier
    float hand_scale{1.0f};              // Palm & hand overall scale
    float finger_length_scale{1.0f};     // Individual finger phalanx length multiplier
    float thigh_length_scale{1.0f};      // Knee-to-hip vertical length multiplier
    float calf_length_scale{1.0f};       // Ankle-to-knee vertical length multiplier
    float spine_sway_x{1.0f};            // Lateral contrapposto spine sway multiplier (1.0=classic, 0.0=straight)
    float spine_sway_z{1.0f};            // Sagittal S-curve spine sway multiplier (1.0=classic, 0.0=straight)
    float hip_crease_depth{1.0f};        // Anatomical hip-to-thigh inguinal crease / hip-dip / quad contour [0.0..2.5]

    [[nodiscard]] bool operator==(const BodyProportionParams&) const noexcept = default;
    [[nodiscard]] bool is_default() const noexcept { return *this == BodyProportionParams{}; }
};

// Optional Bunny-Specific Outfit Custom Overrides (data-driven via CharacterBuildContext)
struct BunnyOutfitCustomParams {
    float suit_shell_offset{0.0034f}; // Physical patent-leather shell thickness/standoff (m)
    float piping_radius{0.0042f};     // 3D rolled crimson neckline & leg-arch piping radius (m)
    bool stocking_enabled{true};      // Toggle sheer black fishnet stockings
    float stocking_density{1.0f};     // Stocking opacity & weave density [0..1.8]
};

// Runtime-tunable SDF, Full-Body Proportion & Normal Smoothing Parameters (v0.1.14.5 Tuned Baseline)
struct CharacterGeomParams {
    // Teardrop Upper Slope (d_slope)
    float top_anchor_x{0.052f};
    float top_anchor_y{1.312f};
    float top_anchor_z_off{0.026f};
    float r_top{0.032f};
    float low_full_x{0.069f};
    float low_full_y{1.196f};
    float low_full_z_off{0.094f};
    float r_bot{0.071f};

    // Bust Ellipsoid (d_lobe)
    float lobe_x{0.069f};
    float lobe_y{1.188f};
    float lobe_z_off{0.094f};
    float lobe_rx{0.083f};
    float lobe_ry{0.077f};
    float lobe_rz{0.096f};
    float lobe_rot_x{0.16f};
    float lobe_rot_y{0.14f};
    float slope_lobe_smin{0.020f};
    float cleavage_u_smin{0.0050f}; // Tight smooth U-groove between left & right bust lobes

    // Torso-Bust Blending (evaluate_torso_shell_sdf)
    float k_bust_center{0.0020f};
    float k_bust_lower{0.024f};
    float k_bust_upper{0.040f};
    float center_att_inner{0.004f};
    float center_att_outer{0.016f};
    float upper_env_y0{1.235f};
    float upper_env_y1{1.340f};
    bool gate_center_att_by_y{true};

    // Local Chest Subdivision & Upper-Chest Normal Smoothing
    float subdiv_r1_ymax{1.390f};
    float subdiv_r2_ymax{1.310f};
    int normal_smooth_passes{3};
    float normal_smooth_weight{0.65f};
    float normal_smooth_center_excl_x0{0.015f};
    float normal_smooth_center_excl_x1{0.026f};
    bool normal_smooth_include_upper_center{true};

    // Universal Full-Body Proportions (all 1.0f / 0.0f by default -> bit-exact v0.1.14.5 baseline!)
    BodyProportionParams body{};

    [[nodiscard]] bool operator==(const CharacterGeomParams&) const noexcept = default;
};

// Piecewise-Monotonic Anatomical Rig Mapping (Grounded at y = 0.0, Zero Floating Head/Neck Gaps!)
struct BodyRigFrame {
    static constexpr float kY0Ankle    = 0.082f;
    static constexpr float kY0Knee     = 0.465f;
    static constexpr float kY0Hip      = 0.835f;
    static constexpr float kY0Shoulder = 1.362f;
    static constexpr float kY0NeckTop  = 1.448f;
    static constexpr float kY0HeadC    = 1.545f;

    BodyProportionParams bp{};
    float y_ankle{kY0Ankle};
    float y_knee{kY0Knee};
    float y_hip{kY0Hip};
    float y_shoulder{kY0Shoulder};
    float y_neck_top{kY0NeckTop};
    float y_head_seat{kY0NeckTop};
    float y_head_c{kY0HeadC};

    [[nodiscard]] static BodyRigFrame from(const BodyProportionParams& p) noexcept {
        BodyRigFrame f{};
        f.bp = p;
        if (p.is_default()) return f;
        f.y_ankle     = kY0Ankle;
        f.y_knee      = f.y_ankle    + (kY0Knee     - kY0Ankle)    * p.calf_length_scale;
        f.y_hip       = f.y_knee     + (kY0Hip      - kY0Knee)     * p.thigh_length_scale;
        f.y_shoulder  = f.y_hip      + (kY0Shoulder - kY0Hip)      * p.torso_length_scale;
        const float raw_neck_top = f.y_shoulder + (kY0NeckTop - kY0Shoulder) * p.neck_length_scale;
        f.y_head_seat = raw_neck_top + p.neck_y_offset;
        // Extend SDF neck top cleanly upward whenever neck_y_offset > 0 so head NEVER floats with a gap!
        f.y_neck_top  = raw_neck_top + std::fmax(0.0f, p.neck_y_offset);
        f.y_head_c    = f.y_head_seat + (kY0HeadC - kY0NeckTop) * p.head_scale;
        return f;
    }

    [[nodiscard]] float map_y(float y) const noexcept {
        if (bp.is_default()) return y;
        if (y <= kY0Ankle) return y;
        if (y <= kY0Knee) {
            return lerp_f(y_ankle, y_knee, (y - kY0Ankle) / (kY0Knee - kY0Ankle));
        }
        if (y <= kY0Hip) {
            return lerp_f(y_knee, y_hip, (y - kY0Knee) / (kY0Hip - kY0Knee));
        }
        if (y <= kY0Shoulder) {
            return lerp_f(y_hip, y_shoulder, (y - kY0Hip) / (kY0Shoulder - kY0Hip));
        }
        if (y <= kY0NeckTop) {
            return lerp_f(y_shoulder, y_neck_top, (y - kY0Shoulder) / (kY0NeckTop - kY0Shoulder));
        }
        return y_neck_top + (y - kY0NeckTop);
    }

    [[nodiscard]] float dmap_y(float y) const noexcept {
        if (bp.is_default()) return 1.0f;
        if (y <= kY0Ankle) return 1.0f;
        if (y <= kY0Knee) return std::fmax(bp.calf_length_scale, 0.25f);
        if (y <= kY0Hip) return std::fmax(bp.thigh_length_scale, 0.25f);
        if (y <= kY0Shoulder) return std::fmax(bp.torso_length_scale, 0.25f);
        if (y <= kY0NeckTop) {
            return std::fmax((y_neck_top - y_shoulder) / (kY0NeckTop - kY0Shoulder), 0.25f);
        }
        return 1.0f;
    }

    [[nodiscard]] float shader_y_scale() const noexcept {
        return (y_hip / kY0Hip) * bp.height_scale;
    }
};

inline void apply_vertical_rig_to_range(
    MeshData& m, std::size_t v_start, std::size_t v_end, const BodyRigFrame& rig) noexcept
{
    if (rig.bp.is_default()) return;
    const std::size_t lim = std::min(v_end, m.vertices.size());
    for (std::size_t i = v_start; i < lim; ++i) {
        auto& v = m.vertices[i];
        const float y_old = v.pos.y;
        v.pos.y = rig.map_y(y_old);
        const float dy = rig.dmap_y(y_old);
        if (std::fabs(dy - 1.0f) > 1e-4f) {
            v.normal = normalize_safe({v.normal.x, v.normal.y / dy, v.normal.z}, v.normal);
        }
    }
}

inline void apply_head_rig_to_range(
    MeshData& m, std::size_t v_start, std::size_t v_end, Vec3 head_c_canon, const BodyRigFrame& rig) noexcept
{
    if (rig.bp.is_default()) return;
    const Vec3 head_c_rig{head_c_canon.x, rig.y_head_c, head_c_canon.z};
    const float hs = rig.bp.head_scale;
    const std::size_t lim = std::min(v_end, m.vertices.size());
    for (std::size_t i = v_start; i < lim; ++i) {
        m.vertices[i].pos = head_c_rig + (m.vertices[i].pos - head_c_canon) * hs;
    }
}

inline void apply_height_scale(MeshData& m, float height_scale) noexcept {
    if (std::fabs(height_scale - 1.0f) < 1e-5f) return;
    for (auto& v : m.vertices) {
        v.pos = v.pos * height_scale;
    }
}

inline constexpr std::size_t kParametricArmVertCount = 2u * 27u * 21u;

// Parameterized contrapposto S-curve spine centerline (MUST match shaders.hpp kBunnyFragBody 1:1!)
[[nodiscard]] inline float spine_x(float y, float sway_x = 1.0f) noexcept {
    const float dy_hip = (y - 0.85f) / 0.14f;
    const float dy_ch  = (y - 1.24f) / 0.12f;
    return sway_x * (-0.022f * std::exp(-(dy_hip * dy_hip))
                   +  0.009f * std::exp(-(dy_ch * dy_ch)));
}

[[nodiscard]] inline float spine_z(float y, float sway_z = 1.0f) noexcept {
    const float dy_pel = (y - 0.84f) / 0.11f;
    const float dy_wst = (y - 1.04f) / 0.10f;
    const float dy_up  = (y - 1.30f) / 0.10f;
    return sway_z * (-0.014f * std::exp(-(dy_pel * dy_pel))
                   +  0.012f * std::exp(-(dy_wst * dy_wst))
                   -  0.010f * std::exp(-(dy_up * dy_up)));
}

[[nodiscard]] inline float spine_x_for(float y, const CharacterGeomParams& gp) noexcept {
    return spine_x(y, gp.body.spine_sway_x);
}

[[nodiscard]] inline float spine_z_for(float y, const CharacterGeomParams& gp) noexcept {
    return spine_z(y, gp.body.spine_sway_z);
}

[[nodiscard]] inline float smoothstep_f(float e0, float e1, float x) noexcept {
    const float span = e1 - e0;
    if (std::fabs(span) < 1e-6f) return (x >= e1) ? 1.0f : 0.0f;
    const float t = clamp_val((x - e0) / span, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

[[nodiscard]] inline float smin_poly(float a, float b, float k) noexcept {
    if (k <= 1e-6f) return std::fmin(a, b);
    const float h = clamp_val(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
    return lerp_f(b, a, h) - k * h * (1.0f - h);
}

[[nodiscard]] inline float sd_capsule(Vec3 p, Vec3 a, Vec3 b, float r) noexcept {
    const Vec3 pa = p - a;
    const Vec3 ba = b - a;
    const float denom = dot(ba, ba);
    const float h = (denom > 1e-8f) ? clamp_val(dot(pa, ba) / denom, 0.0f, 1.0f) : 0.0f;
    return length(pa - ba * h) - r;
}

[[nodiscard]] inline float sd_round_cone(Vec3 p, Vec3 a, Vec3 b, float r1, float r2) noexcept {
    const Vec3 ba = b - a;
    const float l2 = dot(ba, ba);
    if (l2 < 1e-8f) return length(p - a) - std::fmax(r1, r2);
    const float rr = r1 - r2;
    const float a2 = l2 - rr * rr;
    if (a2 <= 0.0f) {
        return length(p - (r1 >= r2 ? a : b)) - std::fmax(r1, r2);
    }
    const float il2 = 1.0f / l2;
    const Vec3 pa = p - a;
    const float y = dot(pa, ba);
    const float z = y - l2;
    const Vec3 x_vec = pa * l2 - ba * y;
    const float x2 = dot(x_vec, x_vec);
    const float y2 = y * y * l2;
    const float z2 = z * z * l2;
    const float s_rr = (rr > 0.0f) ? 1.0f : ((rr < 0.0f) ? -1.0f : 0.0f);
    const float s_z  = (z  > 0.0f) ? 1.0f : ((z  < 0.0f) ? -1.0f : 0.0f);
    const float s_y  = (y  > 0.0f) ? 1.0f : ((y  < 0.0f) ? -1.0f : 0.0f);
    const float k = s_rr * rr * rr * x2;
    if (s_z * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if (s_y * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    const float term = std::fmax(0.0f, x2 * a2 * il2);
    return (std::sqrt(term) + y * rr) * il2 - r1;
}

[[nodiscard]] inline float sd_ellipsoid(Vec3 p, Vec3 c, Vec3 r) noexcept {
    const Vec3 q = p - c;
    const Vec3 q1{q.x / r.x, q.y / r.y, q.z / r.z};
    const float k0 = length(q1);
    if (k0 < 1e-6f) return -std::fmin(r.x, std::fmin(r.y, r.z));
    const Vec3 q2{q1.x / r.x, q1.y / r.y, q1.z / r.z};
    const float k1 = length(q2);
    return k0 * (k0 - 1.0f) / std::fmax(k1, 1e-6f);
}

[[nodiscard]] inline float sd_ellipsoid_rot(
    Vec3 p, Vec3 c, Vec3 r, float rx_rad, float ry_rad) noexcept
{
    const Vec3 q = p - c;
    const float cy = std::cos(-ry_rad), sy = std::sin(-ry_rad);
    const Vec3 q1{q.x * cy + q.z * sy, q.y, -q.x * sy + q.z * cy};
    const float cx = std::cos(-rx_rad), sx = std::sin(-rx_rad);
    const Vec3 q2{q1.x, q1.y * cx - q1.z * sx, q1.y * sx + q1.z * cx};
    return sd_ellipsoid(q2, {0.0f, 0.0f, 0.0f}, r);
}

// Shape-Preserving Monotone Cubic Hermite Spline (Fritsch-Carlson / PCHIP) for Non-Uniform Knots:
//   - Strictly C1-continuous across every height knot with NON-ZERO dr/dy wherever the profile is
//     monotonic -> COMPLETELY eliminates 360-deg horizontal terraces / dents on chest, sides & suit!
//   - Zero overshoot / ringing across sharp transitions (e.g., shoulder -> neck taper).
[[nodiscard]] inline float eval_profile(float y, const float* ys, const float* vs, int n) noexcept {
    if (n <= 1 || y <= ys[0]) return vs[0];
    if (y >= ys[n - 1]) return vs[n - 1];

    int i = 0;
    for (int k = 0; k < n - 1; ++k) {
        if (y <= ys[k + 1]) {
            i = k;
            break;
        }
    }

    auto seg_h = [&](int k) noexcept -> float { return ys[k + 1] - ys[k]; };
    auto seg_d = [&](int k) noexcept -> float {
        const float h = ys[k + 1] - ys[k];
        return (std::fabs(h) > 1e-7f) ? ((vs[k + 1] - vs[k]) / h) : 0.0f;
    };

    auto knot_tangent = [&](int k) noexcept -> float {
        if (n == 2) return seg_d(0);
        if (k == 0) {
            const float h0 = seg_h(0), h1 = seg_h(1);
            const float d0 = seg_d(0), d1 = seg_d(1);
            float m = ((2.0f * h0 + h1) * d0 - h0 * d1) / (h0 + h1);
            if (m * d0 <= 0.0f) return 0.0f;
            if (d0 * d1 <= 0.0f && std::fabs(m) > 3.0f * std::fabs(d0)) {
                m = 3.0f * d0;
            }
            return m;
        }
        if (k == n - 1) {
            const int last = n - 2;
            const float hk = seg_h(last), hp = seg_h(last - 1);
            const float dk = seg_d(last), dp = seg_d(last - 1);
            float m = ((2.0f * hk + hp) * dk - hk * dp) / (hk + hp);
            if (m * dk <= 0.0f) return 0.0f;
            if (dk * dp <= 0.0f && std::fabs(m) > 3.0f * std::fabs(dk)) {
                m = 3.0f * dk;
            }
            return m;
        }
        const float h_prev = seg_h(k - 1), h_next = seg_h(k);
        const float d_prev = seg_d(k - 1), d_next = seg_d(k);
        if (d_prev * d_next <= 0.0f) return 0.0f;
        // Fritsch-Carlson / Brodlie weighted harmonic mean for non-uniform knot spacing
        const float w1 = 2.0f * h_next + h_prev;
        const float w2 = h_next + 2.0f * h_prev;
        return (w1 + w2) / (w1 / d_prev + w2 / d_next);
    };

    const float hi = seg_h(i);
    if (hi <= 1e-7f) return vs[i];
    const float m0 = knot_tangent(i);
    const float m1 = knot_tangent(i + 1);
    const float t = clamp_val((y - ys[i]) / hi, 0.0f, 1.0f);
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float h00 =  2.0f * t3 - 3.0f * t2 + 1.0f;
    const float h10 =         t3 - 2.0f * t2 + t;
    const float h01 = -2.0f * t3 + 3.0f * t2;
    const float h11 =         t3 -        t2;
    return h00 * vs[i] + h10 * hi * m0 + h01 * vs[i + 1] + h11 * hi * m1;
}

// Evaluate Catmull-Rom spline smoothly through control points (for sleek limbs!)
[[nodiscard]] inline Vec3 catmull_rom(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, float t) noexcept {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return (p1 * 2.0f +
            (p2 - p0) * t +
            (p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3) * t2 +
            (p1 * 3.0f - p0 - p2 * 3.0f + p3) * t3) * 0.5f;
}

[[nodiscard]] inline float catmull_rom_f(float p0, float p1, float p2, float p3, float t) noexcept {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

// =============================================================================
// Continuous Lofted Hourglass Torso SDF (Smooth Upper Chest — ZERO Concave Trough!)
// =============================================================================
[[nodiscard]] inline float sd_torso_core(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    static constexpr int kN = 10;
    static constexpr float kY[kN] = {
        0.735f, 0.805f, 0.870f, 0.945f, 1.035f, 1.130f, 1.225f, 1.310f, 1.362f, 1.448f
    };
    static constexpr float kRx[kN] = {
        0.072f, 0.132f, 0.156f, 0.120f, 0.088f, 0.104f, 0.118f, 0.124f, 0.054f, 0.036f
    };
    // Smooth, monotonically convex upper chest front depth (zero micro-inflection ripples
    // right above the twin-triangle neckline peaks!)
    static constexpr float kRzFront[kN] = {
        0.062f, 0.082f, 0.088f, 0.072f, 0.062f, 0.071f, 0.068f, 0.058f, 0.045f, 0.037f
    };
    static constexpr float kRzBack[kN] = {
        0.064f, 0.086f, 0.092f, 0.072f, 0.060f, 0.068f, 0.068f, 0.056f, 0.044f, 0.037f
    };

    const float yc = clamp_val(p.y, 0.740f, 1.446f);
    const float sx = spine_x_for(yc, gp);
    const float sz = spine_z_for(yc, gp);
    const float lx = p.x - sx;
    const float lz = p.z - sz;

    float rx = eval_profile(yc, kY, kRx, kN);
    float rzf = eval_profile(yc, kY, kRzFront, kN);
    float rzb = eval_profile(yc, kY, kRzBack, kN);
    if (!gp.body.is_default()) {
        const float hip_w = 1.0f - smoothstep_f(0.870f, 0.995f, yc);
        const float wst_w = smoothstep_f(0.865f, 0.960f, yc) * (1.0f - smoothstep_f(1.090f, 1.245f, yc));
        const float sh_w  = smoothstep_f(1.120f, 1.305f, yc) * (1.0f - smoothstep_f(1.332f, 1.366f, yc));
        const float sx_mul = clamp_val(
            1.0f + (gp.body.hip_width_scale - 1.0f) * hip_w
                 + (gp.body.waist_width_scale - 1.0f) * wst_w
                 + (gp.body.shoulder_width_scale - 1.0f) * sh_w,
            0.55f, 1.65f);
        const float sz_mul = clamp_val(
            1.0f + (gp.body.hip_width_scale - 1.0f) * 0.55f * hip_w
                 + (gp.body.waist_width_scale - 1.0f) * 0.65f * wst_w,
            0.60f, 1.55f);
        rx  *= sx_mul;
        rzf *= sz_mul;
        rzb *= sz_mul;
    }
    const float rz = lerp_f(rzb, rzf, smoothstep_f(-0.025f, 0.025f, lz));

    const float nx = lx / rx;
    const float nz = lz / rz;
    const float r_norm = std::sqrt(nx * nx + nz * nz);
    const float grad_norm = std::sqrt((nx / rx) * (nx / rx) + (nz / rz) * (nz / rz));
    const float d_rad = (r_norm > 1e-5f) ? ((r_norm - 1.0f) / std::fmax(grad_norm, 1e-5f)) : -std::fmin(rx, rz);

    const float dy_lo = 0.740f - p.y;
    const float dy_hi = p.y - 1.446f;
    const float dy = std::fmax(dy_lo, dy_hi);

    float d = 0.0f;
    if (dy > 0.0f && d_rad > 0.0f) {
        d = std::sqrt(d_rad * d_rad + dy * dy);
    } else {
        d = std::fmax(d_rad, dy);
    }

    // Subtle anatomical vertical spine groove along the deep open bare back (y in [0.90, 1.32], lz < -0.02)
    if (p.y > 0.88f && p.y < 1.34f && lz < -0.015f) {
        const float groove_env = smoothstep_f(0.89f, 0.98f, p.y) * (1.0f - smoothstep_f(1.24f, 1.33f, p.y));
        const float groove_x = std::exp(-(lx * lx) / (2.0f * 0.018f * 0.018f));
        const float back_mask = smoothstep_f(-0.015f, -0.046f, lz);
        d += 0.0092f * groove_env * groove_x * back_mask;
    }

    // Keep upper chest smooth and convex (zero concave dimple ripples above red peaks!)
    return d;
}

// Smooth sloping trapezius & deltoid shoulder bridge (ZERO protruding clavicle capsules!)
[[nodiscard]] inline float sd_shoulders_trapezius(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    const float sx_n = spine_x_for(1.36f, gp);
    const float sz_n = spine_z_for(1.36f, gp);
    const float sw = gp.body.shoulder_width_scale;
    const Vec3 neck_l{sx_n - 0.028f, 1.372f, sz_n - 0.004f};
    const Vec3 neck_r{sx_n + 0.028f, 1.372f, sz_n - 0.004f};
    const Vec3 sh_l{-0.148f * sw, 1.314f, -0.008f};
    const Vec3 sh_r{ 0.152f * sw, 1.316f, -0.006f};

    float d = sd_round_cone(p, neck_l, sh_l, 0.030f, 0.035f);
    d = smin_poly(d, sd_round_cone(p, neck_r, sh_r, 0.030f, 0.035f), 0.024f);
    return d;
}

// Upper-arm deltoid + upper bicep caps ONLY (terminating cleanly INSIDE the crimson bicep bands
// where the 24-segment smooth parametric arms seamlessly take over!)
[[nodiscard]] inline float sd_upper_arm_sockets(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    const float dx_l = -0.154f * (gp.body.shoulder_width_scale - 1.0f);
    const float dx_r =  0.158f * (gp.body.shoulder_width_scale - 1.0f);

    // Left shoulder -> upper bicep (crimson band sits at t = 0.42..0.56 along l1->l2)
    const Vec3 l0{-0.116f + dx_l * 0.78f, 1.324f, -0.006f};
    const Vec3 l1{-0.154f + dx_l,         1.306f, -0.008f};
    const Vec3 l2{-0.194f + dx_l,         1.212f, -0.014f};
    const Vec3 l_cap = lerp_v3(l1, l2, 0.48f);

    float dl = sd_round_cone(p, l0, l1, 0.036f, 0.035f);
    dl = smin_poly(dl, sd_round_cone(p, l1, l_cap, 0.034f, 0.0295f), 0.020f);

    // Right shoulder -> upper bicep (crimson band sits at t = 0.42..0.56 along r1->r2)
    const Vec3 r0{ 0.120f + dx_r * 0.78f, 1.326f, -0.006f};
    const Vec3 r1{ 0.158f + dx_r,         1.308f, -0.004f};
    const Vec3 r2{ 0.198f + dx_r,         1.222f,  0.020f};
    const Vec3 r_cap = lerp_v3(r1, r2, 0.48f);

    float dr = sd_round_cone(p, r0, r1, 0.036f, 0.035f);
    dr = smin_poly(dr, sd_round_cone(p, r1, r_cap, 0.034f, 0.0295f), 0.020f);

    return std::fmin(dl, dr);
}

// Natural Close-Together Asymmetric Teardrop Bust SDF (Exact v0.1.13 Baseline!):
//   - Exact v0.1.13 proportions: top_anchor |x| = 0.058 m, lobe_c |x| = 0.071 m,
//     ellipsoid radii {0.076, 0.074, 0.084} -> lush curves meet naturally at center
//     with ZERO wide flat gap!
//   - Hard min(left, right) + local 2-round chest subdivision (~2.9 mm edges) resolves
//     a razor-crisp contact cleavage crease without pulling the bust apart!
[[nodiscard]] inline float sd_teardrop_bust(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    const float cx = spine_x_for(1.20f, gp);
    const float cz = spine_z_for(1.20f, gp);

    float d_left = 1e6f;
    float d_right = 1e6f;
    for (float s : {-1.0f, 1.0f}) {
        const Vec3 top_anchor{cx + s * gp.top_anchor_x, gp.top_anchor_y, cz + gp.top_anchor_z_off};
        const Vec3 low_full  {cx + s * gp.low_full_x,   gp.low_full_y,   cz + gp.low_full_z_off};
        const float d_slope = sd_round_cone(p, top_anchor, low_full, gp.r_top, gp.r_bot);

        const Vec3 lobe_c{cx + s * gp.lobe_x, gp.lobe_y, cz + gp.lobe_z_off};
        const float d_lobe = sd_ellipsoid_rot(
            p, lobe_c, {gp.lobe_rx, gp.lobe_ry, gp.lobe_rz}, gp.lobe_rot_x, s * gp.lobe_rot_y);

        const float d_one = smin_poly(d_slope, d_lobe, gp.slope_lobe_smin);
        if (s < 0.0f) d_left = d_one;
        else          d_right = d_one;
    }
    // Tight smooth U-groove (cleavage_u_smin = 5 mm) replaces the non-differentiable V-cusp
    // of hard min(d_left, d_right) so normals rotate smoothly across x = 0 with ZERO stitched micro-tris!
    return smin_poly(d_left, d_right, gp.cleavage_u_smin);
}

// Plush Rounded Glutes & Side Hip Curves
[[nodiscard]] inline float sd_plush_glutes(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    const float hx = spine_x_for(0.85f, gp);
    const float hz = spine_z_for(0.85f, gp);
    const float hw = gp.body.hip_width_scale;
    const float hz_mul = lerp_f(1.0f, hw, 0.45f);
    const Vec3 gl_l{hx - 0.072f * hw, 0.854f, hz - 0.058f * hz_mul};
    const Vec3 gl_r{hx + 0.072f * hw, 0.844f, hz - 0.056f * hz_mul};
    const float dl = sd_ellipsoid_rot(p, gl_l, {0.092f * hw, 0.100f, 0.092f * hz_mul}, 0.10f, -0.10f);
    const float dr = sd_ellipsoid_rot(p, gl_r, {0.092f * hw, 0.100f, 0.092f * hz_mul}, 0.10f,  0.10f);
    return smin_poly(dl, dr, 0.011f);
}

// Shared Contrapposto Leg Spline Centerline & Radius (used by BOTH SDF hip sockets AND smooth 24-seg leg tubes!)
struct LegKey {
    Vec3 c;
    float rx;
    float rz;
};

[[nodiscard]] inline const std::array<LegKey, 7>& leg_spline_keys(bool is_right) noexcept {
    static constexpr std::array<LegKey, 7> kLeft = {{
        {{-0.088f, 0.835f, -0.016f}, 0.084f, 0.083f}, // Hip socket
        {{-0.092f, 0.675f, -0.004f}, 0.075f, 0.074f}, // Upper thigh (under garter)
        {{-0.082f, 0.535f,  0.002f}, 0.053f, 0.053f}, // Lower thigh
        {{-0.077f, 0.468f,  0.006f}, 0.043f, 0.044f}, // Smooth knee
        {{-0.078f, 0.340f, -0.012f}, 0.047f, 0.048f}, // Sculpted calf fullness
        {{-0.077f, 0.210f, -0.015f}, 0.034f, 0.035f}, // Lower calf taper
        {{-0.076f, 0.082f, -0.014f}, 0.025f, 0.026f}  // Slender ankle entering stiletto pump
    }};
    static constexpr std::array<LegKey, 7> kRight = {{
        {{ 0.064f, 0.822f, -0.012f}, 0.082f, 0.081f},
        {{ 0.078f, 0.668f,  0.010f}, 0.073f, 0.072f},
        {{ 0.084f, 0.528f,  0.024f}, 0.052f, 0.052f},
        {{ 0.085f, 0.462f,  0.028f}, 0.042f, 0.043f},
        {{ 0.087f, 0.335f,  0.006f}, 0.046f, 0.047f},
        {{ 0.088f, 0.205f, -0.002f}, 0.033f, 0.034f},
        {{ 0.088f, 0.082f,  0.002f}, 0.025f, 0.026f}
    }};
    return is_right ? kRight : kLeft;
}

inline void sample_leg_spline(
    bool is_right, float u, Vec3& out_c, float& out_rx, float& out_rz,
    const CharacterGeomParams& gp = {}) noexcept
{
    const auto& keys = leg_spline_keys(is_right);
    const int segs = static_cast<int>(keys.size()) - 1;
    const float su = clamp_val(u, 0.0f, 1.0f) * static_cast<float>(segs);
    const int i1 = std::min(static_cast<int>(std::floor(su)), segs - 1);
    const float t = su - static_cast<float>(i1);
    const int i0 = std::max(0, i1 - 1);
    const int i2 = std::min(segs, i1 + 1);
    const int i3 = std::min(segs, i1 + 2);
    out_c  = catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
    out_rx = catmull_rom_f(keys[i0].rx, keys[i1].rx, keys[i2].rx, keys[i3].rx, t);
    out_rz = catmull_rom_f(keys[i0].rz, keys[i1].rz, keys[i2].rz, keys[i3].rz, t);
    if (!gp.body.is_default()) {
        const float hw = gp.body.hip_width_scale;
        const float u_c = clamp_val(u, 0.0f, 1.0f);
        const float sway_dx = spine_x_for(out_c.y, gp) - spine_x(out_c.y, 1.0f);
        const float sway_dz = spine_z_for(out_c.y, gp) - spine_z(out_c.y, 1.0f);
        const float sway_w = 1.0f - smoothstep_f(0.0f, 0.55f, u_c);
        out_c.x += sway_dx * sway_w;
        out_c.z += sway_dz * sway_w;
        const float sx = spine_x_for(out_c.y, gp);
        const float x_scale = lerp_f(hw, lerp_f(1.0f, hw, 0.32f), smoothstep_f(0.0f, 0.65f, u_c));
        out_c.x = sx + (out_c.x - sx) * x_scale;
        const float r_scale = lerp_f(lerp_f(1.0f, hw, 0.55f), 1.0f, smoothstep_f(0.0f, 0.45f, u_c));
        out_rx *= r_scale;
        out_rz *= lerp_f(1.0f, r_scale, 0.65f);
    }
}

// Upper-thigh SDF sockets (smoothly tapering inward below y = 0.705 so the 24-segment smooth
// parametric legs take over tangentially with ZERO seam and ZERO inter-thigh webbing!)
[[nodiscard]] inline float sd_upper_thigh_sockets(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    Vec3 lc0{}, lc1{}, rc0{}, rc1{};
    float lrx0 = 0.0f, lrz0 = 0.0f, lrx1 = 0.0f, lrz1 = 0.0f;
    float rrx0 = 0.0f, rrz0 = 0.0f, rrx1 = 0.0f, rrz1 = 0.0f;
    if (gp.body.is_default()) {
        const auto& lk = leg_spline_keys(false);
        const auto& rk = leg_spline_keys(true);
        lc0 = lk[0].c; lc1 = lk[1].c; lrx0 = lk[0].rx; lrx1 = lk[1].rx;
        rc0 = rk[0].c; rc1 = rk[1].c; rrx0 = rk[0].rx; rrx1 = rk[1].rx;
    } else {
        sample_leg_spline(false, 0.0f, lc0, lrx0, lrz0, gp);
        sample_leg_spline(false, 1.0f / 6.0f, lc1, lrx1, lrz1, gp);
        sample_leg_spline(true, 0.0f, rc0, rrx0, rrz0, gp);
        sample_leg_spline(true, 1.0f / 6.0f, rc1, rrx1, rrz1, gp);
    }
    // Tuck 2.5 mm inward near y = 0.675 so SDF closes smoothly inside the parametric leg tube
    const float tuck = 0.0028f * smoothstep_f(0.715f, 0.675f, p.y);
    const float dl = sd_round_cone(p, lc0, lc1, lrx0, lrx1 - tuck);
    const float dr = sd_round_cone(p, rc0, rc1, rrx0, rrx1 - tuck);
    return std::fmin(dl, dr);
}

// Shared Anatomical Inguinal Crease Curve (Single Source of Truth for SDF Contour & Garment Leg-Cuts!)
//   theta = atan2(lx, lz) in [-pi, pi]: 0 = front groin (+Z), pi/2 = outer hip/ASIS, pi = center rear (-Z)
//   Slopes diagonally from front-outer ASIS (~0.876 m) down-inward into the front groin fold (~0.746 m)
//   and wraps gracefully around the outer hip into the rear glute fold (~0.760 m).
[[nodiscard]] inline float eval_inguinal_crease_y(
    float theta, const CharacterGeomParams& /*gp*/ = {}) noexcept
{
    const float u = clamp_val(std::fabs(theta) / kPi, 0.0f, 1.0f);
    const float ft = clamp_val(u / 0.44f, 0.0f, 1.0f);
    const float y_front = 0.746f + 0.130f * std::pow(ft, 1.25f);
    const float rt = clamp_val((1.0f - u) / 0.56f, 0.0f, 1.0f);
    const float y_back = 0.760f + 0.116f * std::pow(rt, 0.82f);
    const float front_w = smoothstep_f(0.50f, 0.40f, u);
    return lerp_f(y_back, y_front, front_w);
}

// Torso + Bust + Glutes + Upper-Thigh SDF WITHOUT arms (used to project physical garment shells cleanly!)
[[nodiscard]] inline float evaluate_torso_shell_sdf(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    float d = sd_torso_core(p, gp);
    d = smin_poly(d, sd_shoulders_trapezius(p, gp), 0.034f);
    // Attenuate chest-wall smin strictly along the narrow central meeting crease (|lx| < center_att_outer)
    // so close-together bust domes keep a crisp contact cleavage line while upper chest flows smoothly!
    const float lx = p.x - spine_x_for(p.y, gp);
    const float center_att = smoothstep_f(gp.center_att_inner, gp.center_att_outer, std::fabs(lx));
    const float upper_env  = smoothstep_f(gp.upper_env_y0, gp.upper_env_y1, p.y);
    const float eff_center_att = gp.gate_center_att_by_y ? lerp_f(center_att, 1.0f, upper_env) : center_att;
    const float k_bust_wall = lerp_f(gp.k_bust_center, lerp_f(gp.k_bust_lower, gp.k_bust_upper, upper_env), eff_center_att);
    d = smin_poly(d, sd_teardrop_bust(p, gp),   k_bust_wall);
    d = smin_poly(d, sd_plush_glutes(p, gp),    0.034f);
    d = smin_poly(d, sd_upper_thigh_sockets(p, gp), 0.028f);

    // Subtle anatomical hip-to-thigh contour (inguinal crease + lateral hip-dip + anterior upper-quad fullness)
    // Strictly zero modification when hip_crease_depth <= 0 -> bit-exact pre-contour baseline!
    const float crease_k = clamp_val(gp.body.hip_crease_depth, 0.0f, 2.5f);
    if (crease_k > 1e-4f && p.y > 0.64f && p.y < 0.96f) {
        const float sz_h = spine_z_for(p.y, gp);
        const float lz = p.z - sz_h;
        const float theta = std::atan2(lx, lz + 1e-6f);
        const float abs_th = std::fabs(theta);
        const float y_ing = eval_inguinal_crease_y(theta, gp);

        // (a) Readable diagonal inguinal crease (~5.6 mm soft inward transition from front-outer ASIS toward groin)
        const float ing_dy = p.y - y_ing;
        const float ing_y_env = std::exp(-(ing_dy * ing_dy) / (2.0f * 0.018f * 0.018f));
        const float ing_ang = smoothstep_f(0.06f, 0.28f, abs_th) * (1.0f - smoothstep_f(1.25f, 1.62f, abs_th));
        const float ing_front = smoothstep_f(-0.015f, 0.025f, lz);
        d += (0.0056f * crease_k) * ing_y_env * ing_ang * ing_front;

        // (b) Subtle lateral hip-dip (~3.6 mm soft inward transition between iliac crest & upper outer thigh)
        const float dip_dy = (p.y - 0.870f) / 0.032f;
        const float dip_th = (abs_th - 1.52f) / 0.34f;
        d += (0.0036f * crease_k) * std::exp(-0.5f * dip_dy * dip_dy) * std::exp(-0.5f * dip_th * dip_th);

        // (c) Convex anterior upper-quadriceps fullness (~4.8 mm outward swell strictly beneath inguinal crease)
        const float quad_dy = (p.y - (y_ing - 0.045f)) / 0.032f;
        const float quad_y_env = std::exp(-0.5f * quad_dy * quad_dy)
                               * smoothstep_f(0.65f, 0.70f, p.y)
                               * smoothstep_f(y_ing - 0.004f, y_ing - 0.030f, p.y);
        const float quad_ang = smoothstep_f(0.16f, 0.42f, abs_th) * (1.0f - smoothstep_f(1.05f, 1.48f, abs_th));
        const float quad_front = smoothstep_f(0.005f, 0.045f, lz);
        d -= (0.0048f * crease_k) * quad_y_env * quad_ang * quad_front;
    }

    return d;
}

[[nodiscard]] inline Vec3 evaluate_torso_shell_grad(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    static constexpr float e = 0.0014f;
    const float gx = evaluate_torso_shell_sdf({p.x + e, p.y, p.z}, gp) - evaluate_torso_shell_sdf({p.x - e, p.y, p.z}, gp);
    const float gy = evaluate_torso_shell_sdf({p.x, p.y + e, p.z}, gp) - evaluate_torso_shell_sdf({p.x, p.y - e, p.z}, gp);
    const float gz = evaluate_torso_shell_sdf({p.x, p.y, p.z + e}, gp) - evaluate_torso_shell_sdf({p.x, p.y, p.z - e}, gp);
    return {gx / (2.0f * e), gy / (2.0f * e), gz / (2.0f * e)};
}

// Complete Fine Torso Core SDF (Torso + Shoulders + Upper Bicep Sockets + Bust + Glutes + Upper Thighs)
[[nodiscard]] inline float evaluate_body_sdf(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    const float d_torso = evaluate_torso_shell_sdf(p, gp);
    const float d_uarm  = sd_upper_arm_sockets(p, gp);
    const float arm_blend_k = 0.030f * smoothstep_f(1.22f, 1.31f, p.y);
    return smin_poly(d_torso, d_uarm, arm_blend_k);
}

[[nodiscard]] inline Vec3 evaluate_body_grad(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    static constexpr float e = 0.0014f;
    const float gx = evaluate_body_sdf({p.x + e, p.y, p.z}, gp) - evaluate_body_sdf({p.x - e, p.y, p.z}, gp);
    const float gy = evaluate_body_sdf({p.x, p.y + e, p.z}, gp) - evaluate_body_sdf({p.x, p.y - e, p.z}, gp);
    const float gz = evaluate_body_sdf({p.x, p.y, p.z + e}, gp) - evaluate_body_sdf({p.x, p.y, p.z - e}, gp);
    return {gx / (2.0f * e), gy / (2.0f * e), gz / (2.0f * e)};
}

[[nodiscard]] inline float evaluate_arm_mask(Vec3 p, const CharacterGeomParams& gp = {}) noexcept {
    if (p.y < 1.16f) return 0.0f;
    const float d_a = sd_upper_arm_sockets(p, gp);
    const float d_t = evaluate_torso_shell_sdf(p, gp);
    return smoothstep_f(-0.008f, 0.012f, d_t - d_a);
}

// =============================================================================
// Bodysuit Neckline & High-Cut Leg-Opening Curves (Single Source of Truth!)
//   theta = atan2(lx, lz) in [-pi, pi]: 0 = center front (+Z), +-pi = center back (-Z)
// =============================================================================
[[nodiscard]] inline float eval_bodysuit_y_top(float theta, BunnyOutfitCut cut) noexcept {
    const float u = std::fabs(theta) / kPi; // [0, 1]
    static constexpr float kUPeak = 0.148f; // Aligns twin-triangle peaks cleanly over restored |x| = 0.071 m bust apexes!

    if (cut == BunnyOutfitCut::StraightDrop) {
        // v0.1.12 Straight-Drop Lower-Peak Cut (34%):
        //   - Sharp twin-triangle peaks lowered cleanly to y = 1.258 (deep central V at y = 1.132)
        //   - Strictly monotonic straight-line diagonal descent from peak (u = 0.148, y = 1.258)
        //     all the way to center low open back (u = 1.000, y = 0.942) -> ZERO upward scoop/hook!
        static constexpr float kYPeak = 1.258f;
        static constexpr float kYCenterV = 1.132f;
        static constexpr float kYBackLow = 0.942f;
        const float du = u - kUPeak;
        const float slope_in  = (kYPeak - kYCenterV) / kUPeak;
        const float slope_out = (kYPeak - kYBackLow) / (1.0f - kUPeak);
        // Tiny 0.007 smoothing radius strictly at the triangle tip apex (zero scoop!)
        const float w_out = smoothstep_f(-0.010f, 0.010f, du);
        const float y_in  = kYPeak + du * slope_in;
        const float y_out = kYPeak - du * slope_out;
        const float tip_round = 0.0035f * std::exp(-(du * du) / (2.0f * 0.012f * 0.012f));
        return lerp_f(y_in, y_out, w_out) - tip_round;
    }

    // v0.1.11 High-Peak Scooped Cut (34% preserved second wardrobe variant, cleanly tailored V-plunge!)
    static constexpr float kYPeakHi = 1.288f;
    const float du = u - kUPeak;
    const float tri_r = std::sqrt(du * du + 0.010f * 0.010f);
    const float y_front = kYPeakHi - lerp_f(0.96f, 0.72f, smoothstep_f(-0.015f, 0.015f, du)) * tri_r;
    const float bt = smoothstep_f(0.42f, 1.00f, u);
    const float y_back = lerp_f(1.168f, 0.942f, std::pow(bt, 0.86f));
    const float front_w = smoothstep_f(0.54f, 0.42f, u);
    return lerp_f(y_back, y_front, front_w);
}

[[nodiscard]] inline float eval_bodysuit_y_bot(float theta) noexcept {
    const float u = std::fabs(theta) / kPi; // 0 = front crotch, 0.5 = outer hip apex, 1.0 = narrow back strap
    // Front high-cut leg arch: rises smoothly from 0.744 at center front to 0.954 at side hip (u = 0.50)
    const float ft = clamp_val(u / 0.50f, 0.0f, 1.0f);
    const float y_front = 0.744f + 0.210f * std::pow(ft, 1.32f);
    // Rear narrow high-cut bodysuit strap between plush glutes: sweeps steeply down to 0.744!
    const float rt = clamp_val((1.0f - u - 0.10f) / 0.40f, 0.0f, 1.0f);
    const float y_back = 0.744f + 0.210f * std::pow(rt, 0.70f);
    const float front_w = smoothstep_f(0.54f, 0.46f, u);
    return lerp_f(y_back, y_front, front_w);
}

// =============================================================================
// Smooth 24-Segment Parametric Limb Tubes (ZERO Voxel Stepping / Beading!)
// =============================================================================
inline void append_smooth_parametric_legs(MeshData& m, const CharacterGeomParams& gp = {}) {
    static constexpr int kRadialSegs = 24;
    static constexpr int kRings = 34;
    static constexpr Vec4 kBodyBaseSkin{0.975f, 0.855f, 0.780f, 1.0f};

    for (int side = 0; side < 2; ++side) {
        const bool is_right = (side == 1);
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());

        // u in [0.13, 1.00]: starts right inside upper thigh socket (y ~ 0.715) and flows smoothly to ankle (y = 0.082)!
        static constexpr float kUStart = 0.135f;
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rxs{};
        std::array<float, kRings + 1> rzs{};
        for (int r = 0; r <= kRings; ++r) {
            const float u = lerp_f(kUStart, 1.0f, static_cast<float>(r) / static_cast<float>(kRings));
            sample_leg_spline(is_right, u, centers[r], rxs[r], rzs[r], gp);
        }

        for (int r = 0; r <= kRings; ++r) {
            const Vec3 c = centers[r];
            const Vec3 prev_c = centers[std::max(0, r - 1)];
            const Vec3 next_c = centers[std::min(kRings, r + 1)];
            const Vec3 tang = normalize_safe(next_c - prev_c, {0.0f, -1.0f, 0.0f});
            const Vec3 right_v = normalize_safe(cross({0.0f, 0.0f, 1.0f}, tang), {1.0f, 0.0f, 0.0f});
            const Vec3 fwd_v   = normalize_safe(cross(tang, right_v), {0.0f, 0.0f, 1.0f});

            // Smoothly blend top 4 rings onto exact SDF socket surface for an invisible C1 thigh join!
            const float sdf_blend = 1.0f - smoothstep_f(0.0f, 4.0f, static_cast<float>(r));

            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                const float ca = std::cos(ang), sa = std::sin(ang);
                Vec3 pos = c + right_v * (ca * rxs[r]) + fwd_v * (sa * rzs[r]);
                Vec3 nrm = normalize_safe(right_v * (ca / std::fmax(rxs[r], 0.01f)) +
                                          fwd_v   * (sa / std::fmax(rzs[r], 0.01f)), {ca, 0.0f, sa});
                if (sdf_blend > 0.01f) {
                    Vec3 proj = pos;
                    for (int it = 0; it < 2; ++it) {
                        const float f = evaluate_torso_shell_sdf(proj, gp);
                        const Vec3 g = evaluate_torso_shell_grad(proj, gp);
                        const float g2 = dot(g, g);
                        if (g2 > 1e-8f) {
                            proj = proj - g * clamp_val(f / g2, -0.012f, 0.012f);
                        }
                    }
                    const Vec3 gn = normalize_safe(evaluate_torso_shell_grad(proj, gp), nrm);
                    // Tuck the very top ring 1.2 mm inside the SDF socket so no open edge ever peeks out
                    const float top_tuck = (r == 0) ? -0.0012f : 0.0f;
                    pos = lerp_v3(pos, proj + gn * top_tuck, sdf_blend);
                    nrm = normalize_safe(lerp_v3(nrm, gn, sdf_blend), nrm);
                }
                // uv = {1.0f, 0.0f}: SDF body / sheer fishnet stocking channel!
                m.vertices.push_back({pos, nrm, kBodyBaseSkin, {1.0f, 0.0f}});
            }
        }

        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int r = 0; r < kRings; ++r) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u;
                const uint32_t c_idx = a + stride;
                const uint32_t d = c_idx + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c_idx);
            }
        }
    }
}

struct ArmKey {
    Vec3 c;
    float r;
};

// Kinematic Arm Chain (Anchored seamlessly at rigged shoulder -> scaled upper arm -> scaled forearm!)
// Identical bit-for-bit to canonical v0.1.14.5 keys when gp.body.is_default()!
struct RiggedArmChain {
    std::array<ArmKey, 6> left{};
    std::array<ArmKey, 6> right{};

    [[nodiscard]] static RiggedArmChain build(const CharacterGeomParams& gp = {}) noexcept {
        static constexpr std::array<ArmKey, 6> kBaseL = {{
            {{-0.154f, 1.306f, -0.008f}, 0.034f},
            {{-0.172f, 1.264f, -0.011f}, 0.031f},
            {{-0.196f, 1.206f, -0.014f}, 0.0285f},
            {{-0.218f, 1.116f, -0.008f}, 0.0255f},
            {{-0.202f, 1.036f,  0.014f}, 0.0235f},
            {{-0.172f, 0.964f,  0.038f}, 0.0195f}
        }};
        static constexpr std::array<ArmKey, 6> kBaseR = {{
            {{ 0.158f, 1.308f, -0.004f}, 0.034f},
            {{ 0.176f, 1.270f,  0.006f}, 0.031f},
            {{ 0.200f, 1.216f,  0.024f}, 0.0285f},
            {{ 0.220f, 1.152f,  0.072f}, 0.0255f},
            {{ 0.236f, 1.194f,  0.144f}, 0.0235f},
            {{ 0.248f, 1.242f,  0.212f}, 0.0195f}
        }};

        RiggedArmChain out{kBaseL, kBaseR};
        if (gp.body.is_default()) return out;

        const BodyRigFrame rig = BodyRigFrame::from(gp.body);
        const float sw = gp.body.shoulder_width_scale;
        const float ua = gp.body.upper_arm_length_scale;
        const float la = gp.body.lower_arm_length_scale;

        auto rig_one = [&](const std::array<ArmKey, 6>& src, std::array<ArmKey, 6>& dst) noexcept {
            const Vec3 sh0 = src[0].c;
            const Vec3 sh_rig{sh0.x * sw, rig.map_y(sh0.y), sh0.z};
            const Vec3 el0 = src[3].c;
            const Vec3 el_rig = sh_rig + (el0 - sh0) * ua;
            dst[0] = {sh_rig, src[0].r};
            // Keep bicep socket anchor close to deltoid cap (blending torso/upper-arm scale)
            dst[1] = {sh_rig + (src[1].c - sh0) * lerp_f(1.0f, ua, 0.55f), src[1].r};
            dst[2] = {sh_rig + (src[2].c - sh0) * ua, src[2].r};
            dst[3] = {el_rig, src[3].r};
            dst[4] = {el_rig + (src[4].c - el0) * la, src[4].r};
            dst[5] = {el_rig + (src[5].c - el0) * la, src[5].r};
        };
        rig_one(kBaseL, out.left);
        rig_one(kBaseR, out.right);
        return out;
    }
};

inline void append_smooth_parametric_arms(MeshData& m, const CharacterGeomParams& gp = {}) {
    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = 26;
    static constexpr Vec4 kBodyBaseSkin{0.975f, 0.855f, 0.780f, 1.0f};

    const RiggedArmChain chain = RiggedArmChain::build(gp);

    for (int side = 0; side < 2; ++side) {
        const auto& keys = (side == 0) ? chain.left : chain.right;
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());

        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        // Sample along segments [1 .. 5] (starting cleanly inside the crimson arm band!)
        for (int r = 0; r <= kRings; ++r) {
            const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            centers[r] = catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            rads[r]    = catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
        }

        // Parallel-transport frame along the curved arm so there is ZERO twist artifact at the bent elbow!
        Vec3 prev_t = normalize_safe(centers[1] - centers[0], {0.0f, -1.0f, 0.0f});
        Vec3 frame_u = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
        if (length_sq(frame_u) < 0.01f) frame_u = {1.0f, 0.0f, 0.0f};
        Vec3 frame_v = normalize_safe(cross(prev_t, frame_u), {0.0f, 0.0f, 1.0f});

        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(
                centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
            // Re-orthogonalize frame cleanly (Gram-Schmidt parallel transport)
            frame_u = normalize_safe(frame_u - tang * dot(frame_u, tang), frame_u);
            frame_v = normalize_safe(cross(tang, frame_u), frame_v);
            prev_t = tang;

            const float rad = rads[r];
            for (int s = 0; s <= kRadialSegs; ++s) {
                const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                const float ca = std::cos(ang), sa = std::sin(ang);
                const Vec3 nrm = normalize_safe(frame_u * ca + frame_v * sa, frame_u);
                const Vec3 pos = centers[r] + nrm * rad;
                // uv = {1.0f, 1.0f}: Body porcelain skin with arm_mask = 1.0 (never shaded as stocking/suit!)
                m.vertices.push_back({pos, nrm, kBodyBaseSkin, {1.0f, 1.0f}});
            }
        }

        const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
        for (int r = 0; r < kRings; ++r) {
            for (int s = 0; s < kRadialSegs; ++s) {
                const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u;
                const uint32_t c_idx = a + stride;
                const uint32_t d = c_idx + 1u;
                m.indices.push_back(a); m.indices.push_back(c_idx); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    }
}

// =============================================================================
// Physical 3D Bodysuit Shell (+2.8 mm Offset) + Inward Flange + 3D Crimson Piping!
// =============================================================================
inline void append_3d_piping_loop(
    MeshData& m,
    const std::vector<Vec3>& loop_pts,
    const std::vector<Vec3>& loop_norms,
    float radius,
    Vec4 color,
    float gloss)
{
    const std::size_t n = loop_pts.size();
    if (n < 3u) return;
    static constexpr int kSegs = 8;
    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());

    for (std::size_t i = 0; i <= n; ++i) {
        const std::size_t idx = i % n;
        const std::size_t ip  = (idx + n - 1u) % n;
        const std::size_t in  = (idx + 1u) % n;
        const Vec3 tang = normalize_safe(loop_pts[in] - loop_pts[ip], {1.0f, 0.0f, 0.0f});
        const Vec3 out_n = normalize_safe(loop_norms[idx] - tang * dot(loop_norms[idx], tang), {0.0f, 0.0f, 1.0f});
        const Vec3 side_b = normalize_safe(cross(tang, out_n), {0.0f, 1.0f, 0.0f});
        const Vec3 center = loop_pts[idx] + loop_norms[idx] * 0.0010f;

        for (int s = 0; s <= kSegs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(kSegs)) * kTwoPi;
            const Vec3 nrm = normalize_safe(out_n * std::cos(ang) + side_b * std::sin(ang), out_n);
            const Vec3 pos = center + nrm * radius;
            m.vertices.push_back({pos, nrm, color, {0.0f, gloss}});
        }
    }

    const uint32_t stride = static_cast<uint32_t>(kSegs + 1);
    for (std::size_t i = 0; i < n; ++i) {
        for (int s = 0; s < kSegs; ++s) {
            const uint32_t a = base_v + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }
}

// Analytical signed distance to bodysuit region (< 0 inside suit, == 0 on border, > 0 outside)
[[nodiscard]] inline float eval_suit_signed_dist(
    Vec3 p, float arm_mask, BunnyOutfitCut cut, const CharacterGeomParams& gp = {}) noexcept
{
    if (arm_mask > 0.45f) return 0.10f;
    const float sx = spine_x_for(p.y, gp);
    const float sz = spine_z_for(p.y, gp);
    const float theta = std::atan2(p.x - sx, p.z - sz + 1e-6f);
    const float y_top = eval_bodysuit_y_top(theta, cut);
    const float y_bot = eval_bodysuit_y_bot(theta);
    return std::fmax(p.y - y_top, y_bot - p.y);
}

inline void append_bodysuit_shell_and_trim(
    MeshData& m,
    const MeshData& base_body,
    const BunnyBodyRecipe& recipe,
    const CharacterGeomParams& gp = {},
    const BunnyOutfitCustomParams& outfit_custom = {},
    float top_rim_overlap = 0.0f,
    float leg_rim_overlap = 0.0f)
{
    const float shell_offset = clamp_val(outfit_custom.suit_shell_offset, 0.0010f, 0.030f);
    const float pipe_top_r = clamp_val(outfit_custom.piping_radius, 0.0010f, 0.030f);
    const float pipe_bot_r = pipe_top_r * (0.0038f / 0.0042f);
    const float top_cinch = std::fmax(0.0f, top_rim_overlap);
    const float leg_cinch = std::fmax(0.0f, leg_rim_overlap);

    // Local shell offset: stays at exact resting `shell_offset` when overlap == 0, and cinches cleanly
    // inward at top/leg rims whenever tightness pulls the inner wall past the resting skin!
    auto local_shell_offset = [&](Vec3 p) noexcept -> float {
        if (top_cinch <= 1e-6f && leg_cinch <= 1e-6f) return shell_offset;
        const float sx = spine_x_for(p.y, gp);
        const float sz = spine_z_for(p.y, gp);
        const float theta = std::atan2(p.x - sx, p.z - sz + 1e-6f);
        float off = shell_offset;
        if (top_cinch > 1e-6f) {
            const float d_top = std::fabs(p.y - eval_bodysuit_y_top(theta, recipe.cut));
            off -= top_cinch * (1.0f - smoothstep_f(0.0f, 0.030f, d_top));
        }
        if (leg_cinch > 1e-6f) {
            const float d_bot = std::fabs(p.y - eval_bodysuit_y_bot(theta));
            off -= leg_cinch * (1.0f - smoothstep_f(0.0f, 0.030f, d_bot));
        }
        return std::fmax(-0.010f, off);
    };

    // Helper: compute exact front-weight for vertical princess seam shading
    auto calc_front_w = [&](Vec3 p) noexcept -> float {
        const float lz = p.z - spine_z_for(p.y, gp);
        return smoothstep_f(-0.02f, 0.04f, lz);
    };

    // Helper: push a physical shell vertex offset cleanly along its exact analytic normal
    auto make_shell_vert = [&](Vec3 pos, Vec3 nrm) noexcept -> rhi::Vertex3D {
        const Vec3 n = normalize_safe(nrm, {0.0f, 0.0f, 1.0f});
        return {pos + n * local_shell_offset(pos), n, recipe.suit_black, {3.0f, calc_front_w(pos)}};
    };

    // Helper: exact edge crossing onto sd == 0 + snap smoothly onto f_body == 0 isosurface!
    auto interp_boundary = [&](const rhi::Vertex3D& va, float da, const rhi::Vertex3D& vb, float db) noexcept -> rhi::Vertex3D {
        float t0 = 0.0f, t1 = 1.0f;
        float f0 = da;
        for (int it = 0; it < 5; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const Vec3 pm = lerp_v3(va.pos, vb.pos, tm);
            const float am = lerp_f(va.uv.y, vb.uv.y, tm);
            const float fm = eval_suit_signed_dist(pm, am, recipe.cut, gp);
            if ((fm <= 0.0f) == (f0 <= 0.0f)) { t0 = tm; f0 = fm; }
            else                              { t1 = tm; }
        }
        const float t = (std::fabs(db - da) > 1e-7f) ? (0.5f * (t0 + t1)) : 0.5f;
        Vec3 pos = lerp_v3(va.pos, vb.pos, t);
        Vec3 nrm = normalize_safe(lerp_v3(va.normal, vb.normal, t), va.normal);
        // Project boundary vertex cleanly onto torso SDF = 0 so it sits flush with smooth contours
        const float f = evaluate_torso_shell_sdf(pos, gp);
        const Vec3 g = evaluate_torso_shell_grad(pos, gp);
        const float g2 = dot(g, g);
        if (g2 > 1e-8f) {
            pos = pos - g * clamp_val(f / g2, -0.005f, 0.005f);
            nrm = normalize_safe(evaluate_torso_shell_grad(pos, gp), nrm);
        }
        return make_shell_vert(pos, nrm);
    };

    auto push_shell_tri = [&](const rhi::Vertex3D& a, const rhi::Vertex3D& b, const rhi::Vertex3D& c) {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(a);
        m.vertices.push_back(b);
        m.vertices.push_back(c);
        m.indices.push_back(base + 0u);
        m.indices.push_back(base + 1u);
        m.indices.push_back(base + 2u);
    };

    // Emit inward thickness return flange along every clipped garment boundary edge!
    auto push_return_flange = [&](const rhi::Vertex3D& ea, const rhi::Vertex3D& eb) {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        rhi::Vertex3D ia = ea;
        rhi::Vertex3D ib = eb;
        ia.pos = ea.pos - ea.normal * (shell_offset + 0.0022f);
        ib.pos = eb.pos - eb.normal * (shell_offset + 0.0022f);
        m.vertices.push_back(ea);
        m.vertices.push_back(eb);
        m.vertices.push_back(ib);
        m.vertices.push_back(ia);
        m.indices.push_back(base + 0u); m.indices.push_back(base + 1u); m.indices.push_back(base + 2u);
        m.indices.push_back(base + 0u); m.indices.push_back(base + 2u); m.indices.push_back(base + 3u);
    };

    // 1. Exact Triangle-Clipped SDF Offset Shell:
    //    Follows the underboob overhang, cleavage valley, waist & plush glutes with 1.15 cm uniform
    //    watertight triangles -> ZERO overhang jumps, ZERO flipped triangles, ZERO skin poke-through!
    const std::size_t ic = base_body.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const auto& v0 = base_body.vertices[base_body.indices[k + 0u]];
        const auto& v1 = base_body.vertices[base_body.indices[k + 1u]];
        const auto& v2 = base_body.vertices[base_body.indices[k + 2u]];
        // Strictly torso/pelvis/bust/glutes (skip legs below 0.70 and skip arms!)
        if (v0.uv.x < 0.5f || v0.uv.y > 0.45f || v1.uv.y > 0.45f || v2.uv.y > 0.45f) continue;
        if (v0.pos.y < 0.70f && v1.pos.y < 0.70f && v2.pos.y < 0.70f) continue;
        if (v0.pos.y > 1.34f && v1.pos.y > 1.34f && v2.pos.y > 1.34f) continue;

        const float d[3] = {
            eval_suit_signed_dist(v0.pos, v0.uv.y, recipe.cut, gp),
            eval_suit_signed_dist(v1.pos, v1.uv.y, recipe.cut, gp),
            eval_suit_signed_dist(v2.pos, v2.uv.y, recipe.cut, gp)
        };
        const bool in0 = (d[0] <= 0.0f);
        const bool in1 = (d[1] <= 0.0f);
        const bool in2 = (d[2] <= 0.0f);
        const int in_cnt = (in0 ? 1 : 0) + (in1 ? 1 : 0) + (in2 ? 1 : 0);
        if (in_cnt == 0) continue;

        if (in_cnt == 3) {
            push_shell_tri(
                make_shell_vert(v0.pos, v0.normal),
                make_shell_vert(v1.pos, v1.normal),
                make_shell_vert(v2.pos, v2.normal));
            continue;
        }

        // Rotate indices so inside vertex(es) come first while preserving exact CCW winding!
        const rhi::Vertex3D vs[3] = {v0, v1, v2};
        const bool ins[3] = {in0, in1, in2};
        int rot = 0;
        if (in_cnt == 1) {
            rot = ins[0] ? 0 : (ins[1] ? 1 : 2);
            const int i0 = rot, i1 = (rot + 1) % 3, i2 = (rot + 2) % 3;
            const auto a = make_shell_vert(vs[i0].pos, vs[i0].normal);
            const auto c01 = interp_boundary(vs[i0], d[i0], vs[i1], d[i1]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_shell_tri(a, c01, c02);
            push_return_flange(c01, c02);
        } else {
            // in_cnt == 2: find the single outside vertex -> put it at index 2
            const int out_i = !ins[0] ? 0 : (!ins[1] ? 1 : 2);
            const int i0 = (out_i + 1) % 3, i1 = (out_i + 2) % 3, i2 = out_i;
            const auto a = make_shell_vert(vs[i0].pos, vs[i0].normal);
            const auto b = make_shell_vert(vs[i1].pos, vs[i1].normal);
            const auto c12 = interp_boundary(vs[i1], d[i1], vs[i2], d[i2]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_shell_tri(a, b, c12);
            push_shell_tri(a, c12, c02);
            push_return_flange(c12, c02);
        }
    }

    // 2. Clean underside pelvic gusset closing cleanly between front & back lower strap at y ~ 0.742
    {
        const std::size_t sg = m.vertices.size();
        const float gx = spine_x_for(0.75f, gp);
        const float gz = spine_z_for(0.75f, gp);
        m.add_ellipsoid({gx, 0.742f, gz}, {0.044f, 0.024f, 0.068f}, 6, 10, recipe.suit_black);
        for (std::size_t k = sg; k < m.vertices.size(); ++k) {
            m.vertices[k].uv = {3.0f, 0.5f};
        }
    }

    // 3. Real 3D Rolled Crimson Piping swept cleanly along top neckline (y_top) & bottom leg arch (y_bot)!
    static constexpr int kNPipe = 120;
    auto project_pipe_point = [&](float theta, float y, float target_off, Vec3& out_pos, Vec3& out_nrm) noexcept {
        const Vec3 c{spine_x_for(y, gp), y, spine_z_for(y, gp)};
        const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
        float r_hi = 0.250f * std::fmax(1.0f, std::fmax(gp.body.hip_width_scale, gp.body.shoulder_width_scale));
        float r_lo = 0.020f;
        for (float r = r_hi; r >= r_lo; r -= 0.0025f) {
            if (evaluate_torso_shell_sdf(c + dir * r, gp) - target_off <= 0.0f) {
                r_lo = r;
                r_hi = std::fmin(r_hi, r + 0.0025f);
                break;
            }
        }
        for (int it = 0; it < 7; ++it) {
            const float rm = 0.5f * (r_lo + r_hi);
            if (evaluate_torso_shell_sdf(c + dir * rm, gp) - target_off <= 0.0f) r_lo = rm;
            else r_hi = rm;
        }
        Vec3 pos = c + dir * (0.5f * (r_lo + r_hi));
        for (int it = 0; it < 2; ++it) {
            const float f = evaluate_torso_shell_sdf(pos, gp) - target_off;
            const Vec3 g = evaluate_torso_shell_grad(pos, gp);
            const float g2 = dot(g, g);
            if (g2 > 1e-8f) pos = pos - g * clamp_val(f / g2, -0.006f, 0.006f);
        }
        out_pos = pos;
        out_nrm = normalize_safe(evaluate_torso_shell_grad(pos, gp), dir);
    };

    const float pipe_top_off = std::fmax(-0.010f, shell_offset - top_cinch);
    const float pipe_bot_off = std::fmax(-0.010f, shell_offset - leg_cinch);
    std::vector<Vec3> top_pts(kNPipe), top_nrms(kNPipe), bot_pts(kNPipe), bot_nrms(kNPipe);
    for (int i = 0; i < kNPipe; ++i) {
        const float theta = -kPi + (kTwoPi * static_cast<float>(i)) / static_cast<float>(kNPipe);
        project_pipe_point(theta, eval_bodysuit_y_top(theta, recipe.cut), pipe_top_off, top_pts[i], top_nrms[i]);
        project_pipe_point(theta, eval_bodysuit_y_bot(theta),             pipe_bot_off, bot_pts[i], bot_nrms[i]);
    }
    append_3d_piping_loop(m, top_pts, top_nrms, pipe_top_r, recipe.trim_color, 0.65f);
    append_3d_piping_loop(m, bot_pts, bot_nrms, pipe_bot_r, recipe.trim_color, 0.65f);
}

struct BakeStats {
    uint32_t vertex_count{0};
    uint32_t triangle_count{0};
    uint32_t torso_vertex_count{0};
    uint32_t torso_triangle_count{0};
    uint32_t chest_subdiv_verts{0};
    uint32_t sdf_evals{0};
    uint32_t skipped_blocks{0};
    uint32_t total_blocks{0};
};

// =============================================================================
// Crack-Free Local 1-to-4 Chest/Cleavage Subdivision + Newton SDF Re-Projection
//   - Strictly refines triangles inside the front chest/cleavage region
//     (y in [1.10, 1.32], |x - spine_x(y)| < 0.16, z - spine_z(y) > 0.02).
//   - Boundary transition ring uses exact 1-to-2 and 1-to-3 edge-matched splits
//     so EVERY shared edge stays matched -> ZERO cracks, ZERO T-junctions!
//   - Every newly inserted midpoint is Newton-projected directly onto
//     evaluate_body_sdf(p) = 0 with exact analytic gradient normals.
// =============================================================================
inline uint32_t subdivide_chest_patch_watertight(
    MeshData& m, int rounds, float base_h, const CharacterGeomParams& gp = {})
{
    static constexpr Vec4 kBodyBaseSkin{0.975f, 0.855f, 0.780f, 1.0f};
    const std::size_t orig_vcount = m.vertices.size();

    auto in_chest_patch = [&](Vec3 p, int round) noexcept -> bool {
        if (round == 0) {
            // Round 1 (11.5 mm -> 5.75 mm): entire front chest & bust patch
            if (p.y < 1.10f || p.y > gp.subdiv_r1_ymax) return false;
            const float lx = p.x - spine_x_for(p.y, gp);
            const float lz = p.z - spine_z_for(p.y, gp);
            return (std::fabs(lx) < 0.16f) && (lz > 0.02f);
        }
        // Round 2 (5.75 mm -> 2.88 mm): razor-crisp focus on inner bust curves & central cleavage crease!
        if (p.y < 1.125f || p.y > gp.subdiv_r2_ymax) return false;
        const float lx = p.x - spine_x_for(p.y, gp);
        const float lz = p.z - spine_z_for(p.y, gp);
        return (std::fabs(lx) < 0.056f) && (lz > 0.048f);
    };
    auto edge_key = [](uint32_t u, uint32_t v) noexcept -> uint64_t {
        const uint32_t lo = (u < v) ? u : v;
        const uint32_t hi = (u < v) ? v : u;
        return (static_cast<uint64_t>(lo) << 32) | static_cast<uint64_t>(hi);
    };

    for (int r = 0; r < rounds; ++r) {
        const float step_h = base_h * std::pow(0.5f, static_cast<float>(r));
        const std::size_t ic = m.indices.size();
        const std::size_t tri_cnt = ic / 3u;

        std::unordered_map<uint64_t, uint32_t> edge_mid;
        edge_mid.reserve(tri_cnt / 3u + 64u);

        auto get_or_create_mid = [&](uint32_t u, uint32_t v) -> uint32_t {
            const uint64_t key = edge_key(u, v);
            if (auto it = edge_mid.find(key); it != edge_mid.end()) {
                return it->second;
            }
            const auto& vu = m.vertices[u];
            const auto& vv = m.vertices[v];
            Vec3 pos = (vu.pos + vv.pos) * 0.5f;
            for (int it = 0; it < 4; ++it) {
                const float f = evaluate_body_sdf(pos, gp);
                const Vec3 g = evaluate_body_grad(pos, gp);
                const float g2 = dot(g, g);
                if (g2 > 1e-8f) {
                    pos = pos - g * clamp_val(f / g2, -0.45f * step_h, 0.45f * step_h);
                }
            }
            const Vec3 fallback_n = normalize_safe(vu.normal + vv.normal, {0.0f, 0.0f, 1.0f});
            const Vec3 nrm = normalize_safe(evaluate_body_grad(pos, gp), fallback_n);
            const float arm_m = evaluate_arm_mask(pos, gp);
            const uint32_t mid_id = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({pos, nrm, kBodyBaseSkin, {1.0f, arm_m}});
            edge_mid.emplace(key, mid_id);
            return mid_id;
        };

        // Pass 1: mark front-chest triangles & create SDF-projected edge midpoints
        for (std::size_t k = 0; k + 2u < ic; k += 3u) {
            const uint32_t i0 = m.indices[k + 0u];
            const uint32_t i1 = m.indices[k + 1u];
            const uint32_t i2 = m.indices[k + 2u];
            const Vec3 cent = (m.vertices[i0].pos + m.vertices[i1].pos + m.vertices[i2].pos) * (1.0f / 3.0f);
            if (in_chest_patch(cent, r)) {
                (void)get_or_create_mid(i0, i1);
                (void)get_or_create_mid(i1, i2);
                (void)get_or_create_mid(i2, i0);
            }
        }
        if (edge_mid.empty()) break;

        // Pass 2: rebuild EVERY triangle in the torso mesh with matched boundary transitions (0 T-junctions!)
        std::vector<uint32_t> new_indices;
        new_indices.reserve(ic + edge_mid.size() * 9u);

        auto find_mid = [&](uint32_t u, uint32_t v, uint32_t& out_m) noexcept -> bool {
            const auto it = edge_mid.find(edge_key(u, v));
            if (it == edge_mid.end()) return false;
            out_m = it->second;
            return true;
        };
        auto emit_tri = [&](uint32_t a, uint32_t b, uint32_t c) {
            new_indices.push_back(a);
            new_indices.push_back(b);
            new_indices.push_back(c);
        };

        for (std::size_t k = 0; k + 2u < ic; k += 3u) {
            const uint32_t v[3] = {m.indices[k + 0u], m.indices[k + 1u], m.indices[k + 2u]};
            uint32_t mid[3] = {0u, 0u, 0u};
            const bool has[3] = {
                find_mid(v[0], v[1], mid[0]),
                find_mid(v[1], v[2], mid[1]),
                find_mid(v[2], v[0], mid[2])
            };
            const int split_cnt = (has[0] ? 1 : 0) + (has[1] ? 1 : 0) + (has[2] ? 1 : 0);

            if (split_cnt == 0) {
                emit_tri(v[0], v[1], v[2]);
            } else if (split_cnt == 3) {
                // Red 1-to-4 congruent subdivision
                emit_tri(v[0], mid[0], mid[2]);
                emit_tri(mid[0], v[1], mid[1]);
                emit_tri(mid[2], mid[1], v[2]);
                emit_tri(mid[0], mid[1], mid[2]);
            } else if (split_cnt == 1) {
                // Green 1-to-2 boundary transition
                const int e = has[0] ? 0 : (has[1] ? 1 : 2);
                const uint32_t a = v[e];
                const uint32_t b = v[(e + 1) % 3];
                const uint32_t c = v[(e + 2) % 3];
                const uint32_t m_ab = mid[e];
                emit_tri(a, m_ab, c);
                emit_tri(m_ab, b, c);
            } else {
                // 1-to-3 boundary transition: find the single UNSPLIT edge (e_un)
                const int e_un = !has[0] ? 0 : (!has[1] ? 1 : 2);
                // Put the vertex opposite the unsplit edge as a = v[(e_un + 2) % 3]
                const int ia = (e_un + 2) % 3;
                const int ib = e_un;
                const int ic_v = (e_un + 1) % 3;
                const uint32_t a = v[ia];
                const uint32_t b = v[ib];
                const uint32_t c = v[ic_v];
                const uint32_t m_ab = mid[ia];   // edge (a, b)
                const uint32_t m_ca = mid[ic_v]; // edge (c, a)
                emit_tri(a, m_ab, m_ca);
                // Split remaining quad (m_ab, b, c, m_ca) along shorter diagonal
                const float d1 = length_sq(m.vertices[m_ab].pos - m.vertices[c].pos);
                const float d2 = length_sq(m.vertices[m_ca].pos - m.vertices[b].pos);
                if (d1 <= d2) {
                    emit_tri(m_ab, b, c);
                    emit_tri(m_ab, c, m_ca);
                } else {
                    emit_tri(m_ab, b, m_ca);
                    emit_tri(m_ca, b, c);
                }
            }
        }
        m.indices = std::move(new_indices);
    }

    // Final crisp Newton re-projection on all chest-patch vertices so old & new vertices sit flush on f(p) = 0
    for (auto& vert : m.vertices) {
        if (!in_chest_patch(vert.pos, 0)) continue;
        Vec3 pos = vert.pos;
        for (int it = 0; it < 2; ++it) {
            const float f = evaluate_body_sdf(pos, gp);
            const Vec3 g = evaluate_body_grad(pos, gp);
            const float g2 = dot(g, g);
            if (g2 > 1e-8f) {
                pos = pos - g * clamp_val(f / g2, -0.0025f, 0.0025f);
            }
        }
        vert.pos = pos;
        vert.normal = normalize_safe(evaluate_body_grad(pos, gp), vert.normal);
        vert.uv.y = evaluate_arm_mask(pos, gp);
    }

    return static_cast<uint32_t>(m.vertices.size() - orig_vcount);
}

// =============================================================================
// Bake Fast Torso SDF (1.15 cm + 3-Pass Volume-Preserving Taubin Smoothing +
// Crack-Free 2-Round Local Chest Subdivision to ~2.9 mm + Newton Re-Projection)
// + Attach Seamless 24-Segment Smooth Parametric Limbs!
// =============================================================================
[[nodiscard]] inline MeshData bake_body_surface_nets(
    BakeStats* out_stats = nullptr,
    const CharacterGeomParams& gp = {})
{
    // Fast 11.5 mm torso Surface Nets grid + 2-round local chest subdivision (~2.9 mm cleavage crease!)
    // Dynamically widen X/Z bounds ONLY when non-default wide proportions exceed baseline -> bit-exact at default!
    const float width_pad = std::fmax(0.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale) - 1.0f) * 0.22f;
    const float depth_pad = std::fmax(0.0f, std::fmax(gp.body.waist_width_scale, gp.body.hip_width_scale) - 1.0f) * 0.10f;
    const Vec3 kMin{-0.215f - width_pad, 0.655f, -0.185f - depth_pad};
    const Vec3 kMax{ 0.215f + width_pad, 1.460f,  0.195f + depth_pad};
    static constexpr float kH = 0.0115f;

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

    static constexpr int kBlk = 4;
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
                const float dc = evaluate_body_sdf(bc, gp);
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
                            field[base + static_cast<std::size_t>(iz - bz)] = evaluate_body_sdf({px, py, pz}, gp);
                            ++eval_count;
                        }
                    }
                }
            }
        }
    }

    auto cidx = [ny, nz](int ix, int iy, int iz) noexcept -> std::size_t {
        return (static_cast<std::size_t>(ix) * static_cast<std::size_t>(ny) + static_cast<std::size_t>(iy))
               * static_cast<std::size_t>(nz) + static_cast<std::size_t>(iz);
    };
    static constexpr uint32_t kInvalidVert = 0xFFFFFFFFu;
    std::vector<uint32_t> cell_vert(
        static_cast<std::size_t>(nx) * static_cast<std::size_t>(ny) * static_cast<std::size_t>(nz), kInvalidVert);

    MeshData m;
    m.vertices.reserve(16500);
    m.indices.reserve(96000);

    static constexpr int kEdges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7},
        {0, 2}, {1, 3}, {4, 6}, {5, 7},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    static constexpr Vec4 kBodyBaseSkin{0.975f, 0.855f, 0.780f, 1.0f};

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

                for (int it = 0; it < 2; ++it) {
                    const float f = evaluate_body_sdf(pos, gp);
                    const Vec3 g = evaluate_body_grad(pos, gp);
                    const float g2 = dot(g, g);
                    if (g2 > 1e-8f) {
                        pos = pos - g * clamp_val(f / g2, -0.45f * kH, 0.45f * kH);
                    }
                }
                const Vec3 normal = normalize_safe(evaluate_body_grad(pos, gp), {0.0f, 1.0f, 0.0f});
                const float arm_mask = evaluate_arm_mask(pos, gp);

                const uint32_t vid = static_cast<uint32_t>(m.vertices.size());
                m.vertices.push_back({pos, normal, kBodyBaseSkin, {1.0f, arm_mask}});
                cell_vert[cidx(ix, iy, iz)] = vid;
            }
        }
    }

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

    for (int ix = 0; ix < nx; ++ix) {
        for (int iy = 0; iy < ny; ++iy) {
            for (int iz = 0; iz < nz; ++iz) {
                const float f0 = field[gidx(ix, iy, iz)];
                const bool s0 = (f0 < 0.0f);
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

    // 3-Pass Volume-Preserving Taubin Smoothing (lambda = +0.42, mu = -0.44) + Newton Re-Projection
    // Removes residual Surface Nets diagonal triangulation ripple on upper chest, waist & shoulders!
    const std::size_t sdf_vcount = m.vertices.size();
    if (sdf_vcount > 0u) {
        std::vector<Vec3> acc(sdf_vcount);
        std::vector<uint32_t> deg(sdf_vcount);

        auto taubin_step = [&](float factor) {
            std::fill(acc.begin(), acc.end(), Vec3{0.0f, 0.0f, 0.0f});
            std::fill(deg.begin(), deg.end(), 0u);
            const std::size_t ic = m.indices.size();
            for (std::size_t k = 0; k + 2u < ic; k += 3u) {
                const uint32_t i0 = m.indices[k];
                const uint32_t i1 = m.indices[k + 1u];
                const uint32_t i2 = m.indices[k + 2u];
                const Vec3 p0 = m.vertices[i0].pos;
                const Vec3 p1 = m.vertices[i1].pos;
                const Vec3 p2 = m.vertices[i2].pos;
                acc[i0] = acc[i0] + p1 + p2; deg[i0] += 2u;
                acc[i1] = acc[i1] + p0 + p2; deg[i1] += 2u;
                acc[i2] = acc[i2] + p0 + p1; deg[i2] += 2u;
            }
            for (std::size_t v = 0; v < sdf_vcount; ++v) {
                if (deg[v] > 0u) {
                    const Vec3& vp = m.vertices[v].pos;
                    const float vlx = std::fabs(vp.x - spine_x_for(vp.y, gp));
                    const float vlz = vp.z - spine_z_for(vp.y, gp);
                    // Exclude ONLY the narrow central contact cleavage line from Taubin flattening!
                    const float cleave_protect =
                        smoothstep_f(1.100f, 1.135f, vp.y) *
                        (1.0f - smoothstep_f(1.245f, 1.280f, vp.y)) *
                        smoothstep_f(0.035f, 0.065f, vlz) *
                        (1.0f - smoothstep_f(0.008f, 0.020f, vlx));
                    const float w = 1.0f - cleave_protect;
                    if (w > 0.01f) {
                        const Vec3 avg = acc[v] * (1.0f / static_cast<float>(deg[v]));
                        m.vertices[v].pos = m.vertices[v].pos + (avg - m.vertices[v].pos) * (factor * w);
                    }
                }
            }
        };

        for (int pass = 0; pass < 3; ++pass) {
            taubin_step( 0.42f);
            taubin_step(-0.44f);
        }
        // Snap smoothly back onto exact f(p) = 0 isosurface (3 Newton steps) & refresh analytic normals
        for (std::size_t v = 0; v < sdf_vcount; ++v) {
            Vec3 pos = m.vertices[v].pos;
            for (int it = 0; it < 3; ++it) {
                const float f = evaluate_body_sdf(pos, gp);
                const Vec3 g = evaluate_body_grad(pos, gp);
                const float g2 = dot(g, g);
                if (g2 > 1e-8f) {
                    pos = pos - g * clamp_val(f / g2, -0.35f * kH, 0.35f * kH);
                }
            }
            m.vertices[v].pos = pos;
            m.vertices[v].normal = normalize_safe(evaluate_body_grad(pos, gp), m.vertices[v].normal);
            m.vertices[v].uv.y = evaluate_arm_mask(pos, gp);
        }
    }

    // 2-round crack-free local 1-to-4 subdivision strictly on front chest/cleavage patch
    // (11.5 mm -> 5.75 mm -> ~2.9 mm edges) + Newton SDF re-projection!
    const uint32_t chest_subdiv_verts = subdivide_chest_patch_watertight(m, 2, kH, gp);
    const std::size_t torso_vcount = m.vertices.size();
    const std::size_t torso_tcount = m.indices.size() / 3u;

    const int n_passes = clamp_val(gp.normal_smooth_passes, 0, 8);
    if (torso_vcount > 0u && n_passes > 0 && gp.normal_smooth_weight > 1e-4f) {
        // Targeted normal smoothing strictly across the front upper chest/décolletage
        // (y in [1.255, 1.39], front z > 0.005, optionally including upper center above cleavage!)
        for (int npass = 0; npass < n_passes; ++npass) {
            std::vector<Vec3> n_acc(torso_vcount, Vec3{0.0f, 0.0f, 0.0f});
            std::vector<uint32_t> n_deg(torso_vcount, 0u);
            for (std::size_t k = 0; k + 2u < m.indices.size(); k += 3u) {
                const uint32_t i0 = m.indices[k + 0u];
                const uint32_t i1 = m.indices[k + 1u];
                const uint32_t i2 = m.indices[k + 2u];
                if (i0 >= torso_vcount || i1 >= torso_vcount || i2 >= torso_vcount) continue;
                const Vec3 n0 = m.vertices[i0].normal;
                const Vec3 n1 = m.vertices[i1].normal;
                const Vec3 n2 = m.vertices[i2].normal;
                n_acc[i0] = n_acc[i0] + n1 + n2; n_deg[i0] += 2u;
                n_acc[i1] = n_acc[i1] + n0 + n2; n_deg[i1] += 2u;
                n_acc[i2] = n_acc[i2] + n0 + n1; n_deg[i2] += 2u;
            }
            for (std::size_t v = 0; v < torso_vcount; ++v) {
                if (n_deg[v] == 0u) continue;
                const Vec3& p = m.vertices[v].pos;
                const float lx = std::fabs(p.x - spine_x_for(p.y, gp));
                const float lz = p.z - spine_z_for(p.y, gp);
                const float raw_x_mask = smoothstep_f(
                    gp.normal_smooth_center_excl_x0, gp.normal_smooth_center_excl_x1, lx);
                const float x_mask = gp.normal_smooth_include_upper_center
                    ? lerp_f(raw_x_mask, 1.0f, smoothstep_f(1.255f, 1.290f, p.y))
                    : raw_x_mask;
                const float chest_w = smoothstep_f(1.255f, 1.290f, p.y) *
                                      (1.0f - smoothstep_f(1.365f, 1.400f, p.y)) *
                                      smoothstep_f(0.005f, 0.032f, lz) *
                                      x_mask *
                                      (1.0f - smoothstep_f(0.20f, 0.45f, m.vertices[v].uv.y));
                if (chest_w > 0.01f) {
                    const Vec3 avg_n = normalize_safe(n_acc[v], m.vertices[v].normal);
                    m.vertices[v].normal = normalize_safe(
                        lerp_v3(m.vertices[v].normal, avg_n, gp.normal_smooth_weight * chest_w),
                        m.vertices[v].normal);
                }
            }
        }
    }

    // Seamlessly attach sleek 24-segment parametric legs & 20-segment curved parametric arms!
    append_smooth_parametric_legs(m, gp);
    append_smooth_parametric_arms(m, gp);

    if (out_stats) {
        out_stats->vertex_count = static_cast<uint32_t>(m.vertices.size());
        out_stats->triangle_count = static_cast<uint32_t>(m.indices.size() / 3u);
        out_stats->torso_vertex_count = static_cast<uint32_t>(torso_vcount);
        out_stats->torso_triangle_count = static_cast<uint32_t>(torso_tcount);
        out_stats->chest_subdiv_verts = chest_subdiv_verts;
        out_stats->sdf_evals = eval_count;
        out_stats->skipped_blocks = skipped_blocks;
        out_stats->total_blocks = total_blocks;
    }
    return m;
}

inline void tag_accessory_range(MeshData& m, std::size_t start_vert, float gloss) noexcept {
    for (std::size_t i = start_vert; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {0.0f, gloss};
    }
}

// =============================================================================
// Torso-Mounted Accessories (Canonical Y: Garter, Fluffy Bunny Tail & Choker)
// =============================================================================
inline void append_torso_mounted_accessories(
    MeshData& m, const BunnyBodyRecipe& recipe, const CharacterGeomParams& gp = {})
{
    const Vec4 suit_blk = recipe.suit_black;
    const Vec4 suit_hi = recipe.suit_hi;
    const Vec4 crimson = recipe.trim_color;
    const Vec4 white = recipe.cuff_color;
    const Vec4 garter{0.06f, 0.06f, 0.09f, 1.0f};

    // 2. Glossy Black Thigh Garter Band + Crimson Bow on -X Weight Thigh (tracks hip_width_scale!)
    {
        Vec3 c_bot{-0.091f, 0.642f, -0.003f};
        Vec3 c_top{-0.092f, 0.674f, -0.004f};
        float r_bot = 0.0795f;
        float r_top = 0.0815f;
        if (!gp.body.is_default()) {
            float rzb = 0.0f, rzt = 0.0f;
            sample_leg_spline(false, 0.205f, c_bot, r_bot, rzb, gp);
            sample_leg_spline(false, 0.168f, c_top, r_top, rzt, gp);
            r_bot = std::fmax(r_bot, rzb) + 0.0055f;
            r_top = std::fmax(r_top, rzt) + 0.0055f;
        }
        const std::size_t s0 = m.vertices.size();
        m.add_tapered_limb(c_bot, c_top, r_bot, r_top, 24, garter, false);
        tag_accessory_range(m, s0, 0.90f);
        const Vec3 mid = (c_bot + c_top) * 0.5f;
        const float bow_z = mid.z + std::fmax(r_bot, r_top) + 0.003f;
        const std::size_t s1 = m.vertices.size();
        m.add_ellipsoid({mid.x,          mid.y, bow_z         }, {0.016f, 0.011f, 0.009f}, 6, 10, crimson);
        m.add_ellipsoid({mid.x - 0.014f, mid.y, bow_z - 0.003f}, {0.012f, 0.009f, 0.007f}, 5, 8, crimson, 0.0f, -0.25f, 0.25f);
        m.add_ellipsoid({mid.x + 0.014f, mid.y, bow_z - 0.003f}, {0.012f, 0.009f, 0.007f}, 5, 8, crimson, 0.0f,  0.25f, -0.25f);
        tag_accessory_range(m, s1, 0.58f);
    }

    // 3. Fluffy Multi-Puff Pure White Bunny Tail (Lower Back right below deep open-back edge!)
    {
        const std::size_t s0 = m.vertices.size();
        const float tx = spine_x_for(0.892f, gp);
        const float hz_mul = lerp_f(1.0f, gp.body.hip_width_scale, 0.45f);
        const float tz = spine_z_for(0.892f, gp) - 0.146f * hz_mul;
        const float ty = 0.892f;
        m.add_ellipsoid({tx,          ty,          tz         }, {0.056f, 0.054f, 0.052f}, 8, 10, white);
        m.add_ellipsoid({tx - 0.034f, ty + 0.016f, tz + 0.004f}, {0.032f, 0.032f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx + 0.034f, ty + 0.016f, tz + 0.004f}, {0.032f, 0.032f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx,          ty + 0.034f, tz + 0.002f}, {0.034f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx - 0.028f, ty - 0.026f, tz + 0.004f}, {0.032f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx + 0.028f, ty - 0.026f, tz + 0.004f}, {0.032f, 0.030f, 0.032f}, 6, 8, white);
        m.add_ellipsoid({tx,          ty + 0.002f, tz - 0.026f}, {0.034f, 0.032f, 0.030f}, 6, 8, white);
        tag_accessory_range(m, s0, 0.04f);
    }

    // 4. Expanded 360-deg Visible Snug Black Collar Choker & Dimensional 3D Bowtie
    {
        const float ny = 1.388f;
        const float nx = spine_x_for(ny, gp);
        const float nz = spine_z_for(ny, gp);
        const std::size_t s0 = m.vertices.size();
        // Clearly visible glossy black collar band wrapping 360 deg cleanly around neck base!
        m.add_tapered_limb({nx, 1.374f, nz}, {nx, 1.402f, nz}, 0.0560f, 0.0522f, 24, suit_blk, true);
        // Crisp narrow satin highlight rim along top of collar band
        m.add_tapered_limb({nx, 1.400f, nz}, {nx, 1.403f, nz}, 0.0528f, 0.0526f, 24, suit_hi, false);
        // Sculpted 3D Bowtie seated proudly on front of collar band
        m.add_ellipsoid({nx - 0.029f, 1.388f, nz + 0.057f}, {0.027f, 0.015f, 0.011f}, 8, 12, suit_blk, 0.0f, -0.18f,  0.14f);
        m.add_ellipsoid({nx + 0.029f, 1.388f, nz + 0.057f}, {0.027f, 0.015f, 0.011f}, 8, 12, suit_blk, 0.0f,  0.18f, -0.14f);
        m.add_ellipsoid({nx - 0.018f, 1.372f, nz + 0.058f}, {0.009f, 0.016f, 0.007f}, 6, 8,  suit_blk, 0.12f, 0.0f,   0.32f);
        m.add_ellipsoid({nx + 0.018f, 1.372f, nz + 0.058f}, {0.009f, 0.016f, 0.007f}, 6, 8,  suit_blk, 0.12f, 0.0f,  -0.32f);
        m.add_ellipsoid({nx,          1.388f, nz + 0.061f}, {0.011f, 0.012f, 0.012f}, 8, 10, suit_hi);
        tag_accessory_range(m, s0, 0.90f);
    }
}

// =============================================================================
// Rigged Stiletto Pumps (Grounded y = 0), Arm Bands/Cuffs, Sculpted Slender
// Hands & Fingers (`hand_scale`, `finger_length_scale`) + Serving Tray!
// =============================================================================
inline void append_rigged_shoes_hands_and_tray(
    MeshData& m, const BunnyBodyRecipe& recipe, const CharacterGeomParams& gp = {})
{
    const Vec4 skin = recipe.skin_color;
    const Vec4 suit_blk = recipe.suit_black;
    const Vec4 crimson = recipe.trim_color;
    const Vec4 white = recipe.cuff_color;
    const Vec4 tray_metal{0.87f, 0.90f, 0.95f, 1.0f};
    const Vec4 tray_rim{0.72f, 0.76f, 0.84f, 1.0f};
    const Vec4 sky_martini{0.32f, 0.84f, 1.00f, 1.0f};
    const Vec4 lemon_yel{1.00f, 0.88f, 0.20f, 1.0f};

    // 1. Glossy Black Stiletto Pumps with Crimson-Red Soles (Planted at Rigged Ankles, y = 0.0!)
    Vec3 shoe_ankles[2] = {
        {-0.076f, 0.0f, -0.014f},
        { 0.088f, 0.0f,  0.002f}
    };
    if (!gp.body.is_default()) {
        for (int fi = 0; fi < 2; ++fi) {
            Vec3 ac{}; float arx = 0.0f, arz = 0.0f;
            sample_leg_spline(fi == 1, 1.0f, ac, arx, arz, gp);
            shoe_ankles[fi] = {ac.x, 0.0f, ac.z};
        }
    }
    const float shoe_yaws[2] = {-0.05f, 0.16f};
    for (int fi = 0; fi < 2; ++fi) {
        const Vec3 base = shoe_ankles[fi];
        const float yaw = shoe_yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };

        const std::size_t s_blk = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.030f, 0.066f}), {0.031f, 0.023f, 0.066f}, 6, 10, suit_blk, 0.16f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.082f, -0.014f}), {0.029f, 0.030f, 0.030f}, 6, 8, suit_blk, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.076f, -0.008f}), tf({0.0f, 0.024f, 0.058f}), 0.022f, 0.026f, 8, suit_blk, true);
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.028f}), tf({0.0f, 0.082f, -0.016f}), 0.007f, 0.014f, 6, suit_blk, true);
        tag_accessory_range(m, s_blk, 0.92f);

        const std::size_t s_red = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.009f, 0.062f}), {0.027f, 0.007f, 0.056f}, 5, 8, crimson, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.060f, -0.012f}), tf({0.0f, 0.012f, 0.044f}), 0.017f, 0.020f, 6, crimson, true);
        tag_accessory_range(m, s_red, 0.72f);

        const std::size_t s_inst = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.068f, 0.020f}), {0.024f, 0.025f, 0.036f}, 5, 8, {0.22f, 0.19f, 0.22f, 1.0f}, 0.0f, yaw, 0.0f);
        tag_accessory_range(m, s_inst, 0.20f);
    }

    // 5. Crimson Upper-Arm Bands & White Wrist Cuffs (anchored directly on RiggedArmChain!)
    const RiggedArmChain chain = RiggedArmChain::build(gp);
    {
        const Vec3 l1 = chain.left[0].c;
        const Vec3 l2 = chain.left[2].c;
        const Vec3 r1 = chain.right[0].c;
        const Vec3 r2 = chain.right[2].c;
        const std::size_t sb = m.vertices.size();
        m.add_tapered_limb(lerp_v3(l1, l2, 0.39f), lerp_v3(l1, l2, 0.56f), 0.0375f, 0.0362f, 18, crimson, true);
        m.add_tapered_limb(lerp_v3(r1, r2, 0.39f), lerp_v3(r1, r2, 0.56f), 0.0375f, 0.0362f, 18, crimson, true);
        tag_accessory_range(m, sb, 0.65f);

        const Vec3 l4 = chain.left[4].c;
        const Vec3 l5 = chain.left[5].c;
        const Vec3 lc0 = lerp_v3(l4, l5, 0.52f);
        const Vec3 lc1 = lerp_v3(l4, l5, 1.00f);

        const Vec3 r4 = chain.right[4].c;
        const Vec3 r5 = chain.right[5].c;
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

    // 6. Sculpted Slender Hands (Palms + Graceful Curved Fingers & Opposing Thumbs!)
    //    Anchored directly at rigged wrists; scales cleanly with `hand_scale` & `finger_length_scale`!
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;
    const Vec3 l_wr_base{-0.172f, 0.964f, 0.038f};
    const Vec3 r_wr_base{ 0.248f, 1.242f, 0.212f};
    const Vec3 l_wr = chain.left[5].c;
    const Vec3 r_wr = chain.right[5].c;

    auto map_lh = [&](Vec3 base_p) noexcept -> Vec3 {
        return l_wr + (base_p - l_wr_base) * hs;
    };
    auto map_rh = [&](Vec3 base_p) noexcept -> Vec3 {
        return r_wr + (base_p - r_wr_base) * hs;
    };

    {
        const std::size_t sh = m.vertices.size();
        const Vec3 lp_base = map_lh({-0.171f, 0.960f, 0.040f});
        const Vec3 lp_mid  = map_lh({-0.157f, 0.922f, 0.056f});
        m.add_ellipsoid(lp_mid, {0.015f * hs, 0.034f * hs, 0.025f * hs}, 6, 8, skin, 0.28f, -0.30f, 0.32f);
        m.add_tapered_limb(lp_base, lp_mid, 0.018f * hs, 0.016f * hs, 8, skin, true);
        const float lf_z[4]    = { 0.072f,  0.062f,  0.050f,  0.039f};
        const float lf_len[4]  = { 0.052f,  0.058f,  0.053f,  0.042f};
        const float lf_rad[4]  = { 0.0062f, 0.0064f, 0.0060f, 0.0052f};
        for (int fi = 0; fi < 4; ++fi) {
            const Vec3 b0{-0.150f, 0.896f, lf_z[fi]};
            const Vec3 b1{-0.136f, 0.896f - lf_len[fi] * 0.56f, lf_z[fi] + 0.006f};
            const Vec3 b2{-0.125f, 0.896f - lf_len[fi],         lf_z[fi] + 0.002f};
            const Vec3 k0 = map_lh(b0);
            const Vec3 k1 = k0 + (b1 - b0) * (hs * fl);
            const Vec3 k2 = k0 + (b2 - b0) * (hs * fl);
            m.add_tapered_limb(k0, k1, lf_rad[fi] * hs,          lf_rad[fi] * 0.82f * hs, 6, skin, true);
            m.add_tapered_limb(k1, k2, lf_rad[fi] * 0.82f * hs,  lf_rad[fi] * 0.52f * hs, 6, skin, true);
        }
        {
            const Vec3 tb0{-0.156f, 0.930f, 0.068f};
            const Vec3 tb1{-0.146f, 0.908f, 0.088f};
            const Vec3 tb2{-0.136f, 0.892f, 0.095f};
            const Vec3 t0 = map_lh(tb0);
            const Vec3 t1 = t0 + (tb1 - tb0) * (hs * fl);
            const Vec3 t2 = t0 + (tb2 - tb0) * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0072f * hs, 0.0056f * hs, 6, skin, true);
            m.add_tapered_limb(t1, t2, 0.0056f * hs, 0.0042f * hs, 6, skin, true);
        }

        const Vec3 rp_base = map_rh({0.248f, 1.246f, 0.214f});
        const Vec3 rp_mid_b{0.252f, 1.268f, 0.242f};
        const Vec3 rp_mid  = map_rh(rp_mid_b);
        m.add_tapered_limb(rp_base, rp_mid, 0.019f * hs, 0.017f * hs, 8, skin, true);
        m.add_ellipsoid(rp_mid, {0.032f * hs, 0.012f * hs, 0.034f * hs}, 6, 8, skin, -0.10f, 0.08f, 0.0f);
        const float rf_x[4]   = {-0.022f, -0.006f, 0.010f, 0.024f};
        const float rf_len[4] = { 0.048f,  0.054f, 0.050f, 0.040f};
        const float rf_r[4]   = { 0.0062f, 0.0064f, 0.0060f, 0.0052f};
        for (int fi = 0; fi < 4; ++fi) {
            const Vec3 b0{rp_mid_b.x + rf_x[fi],         1.270f, rp_mid_b.z + 0.024f};
            const Vec3 b1{rp_mid_b.x + rf_x[fi] * 1.18f, 1.277f, rp_mid_b.z + 0.024f + rf_len[fi] * 0.56f};
            const Vec3 b2{rp_mid_b.x + rf_x[fi] * 1.32f, 1.281f, rp_mid_b.z + 0.024f + rf_len[fi]};
            const Vec3 k0 = map_rh(b0);
            const Vec3 k1 = k0 + (b1 - b0) * (hs * fl);
            const Vec3 k2 = k0 + (b2 - b0) * (hs * fl);
            m.add_tapered_limb(k0, k1, rf_r[fi] * hs,         rf_r[fi] * 0.82f * hs, 6, skin, true);
            m.add_tapered_limb(k1, k2, rf_r[fi] * 0.82f * hs, rf_r[fi] * 0.52f * hs, 6, skin, true);
        }
        {
            const Vec3 tb0{rp_mid_b.x - 0.026f, 1.268f, rp_mid_b.z + 0.004f};
            const Vec3 tb1{rp_mid_b.x - 0.052f, 1.276f, rp_mid_b.z + 0.022f};
            const Vec3 tb2{rp_mid_b.x - 0.064f, 1.280f, rp_mid_b.z + 0.036f};
            const Vec3 t0 = map_rh(tb0);
            const Vec3 t1 = t0 + (tb1 - tb0) * (hs * fl);
            const Vec3 t2 = t0 + (tb2 - tb0) * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0072f * hs, 0.0054f * hs, 6, skin, true);
            m.add_tapered_limb(t1, t2, 0.0054f * hs, 0.0042f * hs, 6, skin, true);
        }
        tag_accessory_range(m, sh, 0.16f);
    }

    // 7. Metallic Serving Tray + Sky-Blue Martini & Tall Crimson Lemon Cocktail (anchored to rigged right hand!)
    {
        const std::size_t st = m.vertices.size();
        const Vec3 tray_c = map_rh({0.252f, 1.282f, 0.244f});
        m.add_cylinder_y(tray_c, 0.172f, 0.184f, 0.018f, 22, tray_metal, true);
        m.add_cylinder_y({tray_c.x, tray_c.y + 0.016f, tray_c.z}, 0.184f, 0.186f, 0.007f, 22, tray_rim, false);
        tag_accessory_range(m, st, 0.78f);

        if (recipe.holding_tray_drink) {
            const std::size_t sd = m.vertices.size();
            const Vec3 m_pos{tray_c.x - 0.058f, tray_c.y + 0.019f, tray_c.z + 0.022f};
            m.add_cylinder_y(m_pos, 0.044f, 0.010f, 0.010f, 12, white, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.010f, m_pos.z}, 0.008f, 0.008f, 0.088f, 8, white, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.098f, m_pos.z}, 0.012f, 0.072f, 0.076f, 14, sky_martini, true);
            m.add_cylinder_y({m_pos.x, m_pos.y + 0.168f, m_pos.z}, 0.070f, 0.074f, 0.006f, 14, white, false);
            m.add_tapered_limb({m_pos.x - 0.018f, m_pos.y + 0.145f, m_pos.z},
                               {m_pos.x + 0.042f, m_pos.y + 0.210f, m_pos.z}, 0.003f, 0.003f, 6, white, true);
            m.add_ellipsoid({m_pos.x + 0.012f, m_pos.y + 0.178f, m_pos.z}, {0.011f, 0.011f, 0.011f}, 6, 8, {0.42f, 0.80f, 0.28f, 1.0f});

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

// Legacy combined helper (preserved for backward compatibility)
inline void append_hands_and_body_accessories(
    MeshData& m, const BunnyBodyRecipe& recipe, const CharacterGeomParams& gp = {})
{
    append_torso_mounted_accessories(m, recipe, gp);
    append_rigged_shoes_hands_and_tray(m, recipe, gp);
}

// Overload for convenience
inline void append_hands_and_body_accessories(MeshData& m, bool holding_tray_drink) {
    BunnyBodyRecipe r{};
    r.holding_tray_drink = holding_tray_drink;
    append_hands_and_body_accessories(m, r);
}

} // namespace bunny_sdf

} // namespace gp::app
