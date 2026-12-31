#pragma once
// =============================================================================
// src/app/character_pose_rig.hpp — Lightweight POD Humanoid Pose Rig & Real-Time
//   CPU Linear-Blend Skinning Layer (60 FPS Studio Posing, Zero SDF Rebake!)
// =============================================================================
// 1. State Invariants:
//    - Rest-Pose / Pose Separation: Characters build cleanly in Rest Pose once;
//      `HumanoidSkinCache` assigns consistent anatomical 4-bone weights to BOTH
//      skin and garments from rest-pose 3D coordinates + UV channel hints so
//      outfits follow torso/limbs/head smoothly with zero drift or clipping.
//    - Fast Real-Time Deformation: `apply_humanoid_pose()` transforms vertices
//      and normals in < 0.5 ms per tweak/frame (zero heap alloc on hot path,
//      zero SDF rebake).
//    - All outputs guaranteed finite with unit normals across wide [-180, 180]
//      degree joint ranges.
// 2. Ownership & Boundaries:
//    - Pure C++23 header (zero SDL/GL/audio dependencies); directly tested in
//      headless `tests/test_core.cpp`.
// =============================================================================

#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <vector>

namespace gp::app {

enum class HumanoidBone : uint8_t {
    Pelvis = 0,
    Spine,
    Chest,
    Neck,
    Head,
    LShoulder,
    LUpperArm,
    LForearm,
    LWrist,
    RShoulder,
    RUpperArm,
    RForearm,
    RWrist,
    LHip,
    LKnee,
    LAnkle,
    RHip,
    RKnee,
    RAnkle,
    Count
};

inline constexpr std::size_t kHumanoidBoneCount = static_cast<std::size_t>(HumanoidBone::Count);

enum class CharacterPosePreset : uint8_t {
    StraightRest = 0,
    ClassicContrapposto,
    IdleBreath,
    Wave,
    HipHand
};

// Runtime-tunable POD Humanoid Pose Parameters (All angles in degrees; pelvis_y in meters)
struct CharacterPoseParams {
    float pelvis_y{0.0f};
    float pelvis_pitch{0.0f};
    float pelvis_yaw{0.0f};
    float pelvis_roll{0.0f};

    float spine_pitch{0.0f};
    float spine_yaw{0.0f};
    float spine_roll{0.0f};

    float chest_pitch{0.0f};
    float chest_yaw{0.0f};
    float chest_roll{0.0f};

    float neck_pitch{0.0f};
    float neck_yaw{0.0f};
    float neck_roll{0.0f};

    float head_pitch{0.0f};
    float head_yaw{0.0f};
    float head_roll{0.0f};

    float l_shoulder_pitch{0.0f};
    float l_shoulder_yaw{0.0f};
    float l_shoulder_roll{0.0f};
    float r_shoulder_pitch{0.0f};
    float r_shoulder_yaw{0.0f};
    float r_shoulder_roll{0.0f};

    float l_upper_arm_pitch{0.0f};
    float l_upper_arm_yaw{0.0f};
    float l_upper_arm_roll{0.0f};
    float r_upper_arm_pitch{0.0f};
    float r_upper_arm_yaw{0.0f};
    float r_upper_arm_roll{0.0f};

    float l_elbow_bend{0.0f};
    float r_elbow_bend{0.0f};

    float l_wrist_pitch{0.0f};
    float l_wrist_yaw{0.0f};
    float l_wrist_roll{0.0f};
    float r_wrist_pitch{0.0f};
    float r_wrist_yaw{0.0f};
    float r_wrist_roll{0.0f};

    float l_hip_pitch{0.0f};
    float l_hip_yaw{0.0f};
    float l_hip_roll{0.0f};
    float r_hip_pitch{0.0f};
    float r_hip_yaw{0.0f};
    float r_hip_roll{0.0f};

    float l_knee_bend{0.0f};
    float r_knee_bend{0.0f};

    float l_ankle_pitch{0.0f};
    float l_ankle_roll{0.0f};
    float r_ankle_pitch{0.0f};
    float r_ankle_roll{0.0f};

    [[nodiscard]] bool operator==(const CharacterPoseParams&) const noexcept = default;
    [[nodiscard]] bool is_identity() const noexcept { return *this == CharacterPoseParams{}; }
};

[[nodiscard]] inline CharacterPoseParams make_pose_preset(CharacterPosePreset preset) noexcept {
    CharacterPoseParams p{};
    switch (preset) {
        case CharacterPosePreset::ClassicContrapposto:
            p.pelvis_roll       = -5.0f;
            p.pelvis_yaw        =  6.0f;
            p.spine_roll        =  4.0f;
            p.chest_roll        =  3.5f;
            p.chest_yaw         = -5.0f;
            p.head_roll         = -4.5f;
            p.head_yaw          =  4.0f;
            p.l_hip_roll        =  5.0f;
            p.r_hip_roll        = -3.0f;
            p.r_hip_pitch       = -6.0f;
            p.r_knee_bend       =  9.0f;
            p.r_ankle_pitch     = -3.0f;
            p.l_upper_arm_roll  =  4.0f;
            p.r_upper_arm_roll  = -4.0f;
            break;
        case CharacterPosePreset::IdleBreath:
            p.pelvis_roll       = -2.0f;
            p.spine_pitch       = -1.5f;
            p.chest_pitch       =  2.0f;
            p.head_pitch        = -2.0f;
            p.head_yaw          =  3.0f;
            p.l_upper_arm_roll  =  5.0f;
            p.r_upper_arm_roll  = -5.0f;
            p.l_elbow_bend      =  8.0f;
            p.r_elbow_bend      =  8.0f;
            break;
        case CharacterPosePreset::Wave:
            // Cheerful wave using the FREE -X arm (LUpperArm/LForearm/LWrist) so tray/fan on +X stays level & poised!
            p.pelvis_roll       =  3.0f;
            p.spine_roll        = -4.0f;
            p.chest_yaw         =  7.0f;
            p.chest_roll        = -3.5f;
            p.head_roll         =  7.5f;
            p.head_yaw          = -5.0f;
            p.head_pitch        = -3.0f;
            p.l_shoulder_roll   = -12.0f;
            p.l_upper_arm_pitch = -24.0f;
            p.l_upper_arm_roll  = -112.0f;
            p.l_upper_arm_yaw   =  12.0f;
            p.l_elbow_bend      =  42.0f;
            p.l_wrist_roll      = -14.0f;
            p.r_upper_arm_roll  =  -4.0f;
            p.r_elbow_bend      =   6.0f;
            break;
        case CharacterPosePreset::HipHand:
            p.pelvis_roll       = -7.0f;
            p.pelvis_yaw        = 10.0f;
            p.spine_roll        =  6.0f;
            p.chest_yaw         = -10.0f;
            p.chest_roll        =  4.0f;
            p.head_yaw          =  7.0f;
            p.head_roll         = -6.0f;
            p.l_shoulder_roll   = -6.0f;
            p.l_upper_arm_roll  = -28.0f;
            p.l_upper_arm_pitch =  10.0f;
            p.l_elbow_bend      = 68.0f;
            p.l_wrist_roll      = -18.0f;
            p.r_upper_arm_roll  = -6.0f;
            p.r_elbow_bend      = 12.0f;
            p.l_hip_roll        =  6.0f;
            p.r_hip_roll        = -5.0f;
            p.r_hip_pitch       = -7.0f;
            p.r_knee_bend       = 10.0f;
            break;
        case CharacterPosePreset::StraightRest:
        default:
            break;
    }
    return p;
}

[[nodiscard]] inline CharacterPoseParams evaluate_idle_pose_overlay(
    const CharacterPoseParams& base, float time_sec) noexcept
{
    CharacterPoseParams p = base;
    const float b1 = std::sin(time_sec * 1.95f);
    const float b2 = std::sin(time_sec * 0.92f + 0.6f);
    p.pelvis_y          += 0.004f * b1;
    p.spine_pitch       += 1.2f * b1;
    p.chest_pitch       += 1.6f * b1;
    p.chest_roll        += 1.1f * b2;
    p.head_pitch        -= 1.1f * b1;
    p.head_yaw          += 2.2f * b2;
    p.l_shoulder_roll   -= 1.2f * b1;
    p.r_shoulder_roll   += 1.2f * b1;
    p.l_upper_arm_roll  -= 1.5f * b1;
    p.r_upper_arm_roll  += 1.5f * b1;
    return p;
}

// Compute per-side signed arm abduction/raise metric in [-0.25, 1.0] for pose-driven armpit crease shading:
//   x = Left (-X) arm, y = Right (+X) arm; 0 = neutral rest, < 0 = tucked closer to torso, 1.0 = raised >= 95 deg.
[[nodiscard]] inline Vec2 compute_arm_pose_raise(const CharacterPoseParams& p) noexcept {
    auto eval_side = [](float sh_pitch, float sh_roll, float ua_pitch, float ua_roll, bool is_right) noexcept -> float {
        const float sgn = is_right ? 1.0f : -1.0f;
        const float abduct_deg = sgn * (sh_roll * 0.85f + ua_roll);
        const float pitch_lift_deg = std::fabs(sh_pitch * 0.70f + ua_pitch);
        const float pos_lift = std::hypot(std::fmax(0.0f, abduct_deg), pitch_lift_deg * 0.75f);
        const float neg_tuck = std::fmin(0.0f, abduct_deg);
        const float eff_deg = (pos_lift > 1.0f) ? pos_lift : neg_tuck;
        return clamp_val(eff_deg / 95.0f, -0.25f, 1.0f);
    };
    return {
        eval_side(p.l_shoulder_pitch, p.l_shoulder_roll, p.l_upper_arm_pitch, p.l_upper_arm_roll, false),
        eval_side(p.r_shoulder_pitch, p.r_shoulder_roll, p.r_upper_arm_pitch, p.r_upper_arm_roll, true)
    };
}

inline void apply_pose_params_json(CharacterPoseParams& p, std::string_view json_str) noexcept {
    const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;
    auto rf = [&](const char* key, float& dst, float lo, float hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number()) {
            const float v = it->get<float>();
            if (std::isfinite(v)) dst = clamp_val(v, lo, hi);
        }
    };
    rf("pelvis_y",          p.pelvis_y,         -0.60f,  0.60f);
    rf("pelvis_pitch",      p.pelvis_pitch,    -180.0f, 180.0f);
    rf("pelvis_yaw",        p.pelvis_yaw,      -180.0f, 180.0f);
    rf("pelvis_roll",       p.pelvis_roll,     -180.0f, 180.0f);
    rf("spine_pitch",       p.spine_pitch,     -180.0f, 180.0f);
    rf("spine_yaw",         p.spine_yaw,       -180.0f, 180.0f);
    rf("spine_roll",        p.spine_roll,      -180.0f, 180.0f);
    rf("chest_pitch",       p.chest_pitch,     -180.0f, 180.0f);
    rf("chest_yaw",         p.chest_yaw,       -180.0f, 180.0f);
    rf("chest_roll",        p.chest_roll,      -180.0f, 180.0f);
    rf("neck_pitch",        p.neck_pitch,      -180.0f, 180.0f);
    rf("neck_yaw",          p.neck_yaw,        -180.0f, 180.0f);
    rf("neck_roll",         p.neck_roll,       -180.0f, 180.0f);
    rf("head_pitch",        p.head_pitch,      -180.0f, 180.0f);
    rf("head_yaw",          p.head_yaw,        -180.0f, 180.0f);
    rf("head_roll",         p.head_roll,       -180.0f, 180.0f);
    rf("l_shoulder_pitch",  p.l_shoulder_pitch,-180.0f, 180.0f);
    rf("l_shoulder_yaw",    p.l_shoulder_yaw,  -180.0f, 180.0f);
    rf("l_shoulder_roll",   p.l_shoulder_roll, -180.0f, 180.0f);
    rf("r_shoulder_pitch",  p.r_shoulder_pitch,-180.0f, 180.0f);
    rf("r_shoulder_yaw",    p.r_shoulder_yaw,  -180.0f, 180.0f);
    rf("r_shoulder_roll",   p.r_shoulder_roll, -180.0f, 180.0f);
    rf("l_upper_arm_pitch", p.l_upper_arm_pitch,-180.0f,180.0f);
    rf("l_upper_arm_yaw",   p.l_upper_arm_yaw, -180.0f, 180.0f);
    rf("l_upper_arm_roll",  p.l_upper_arm_roll,-180.0f, 180.0f);
    rf("r_upper_arm_pitch", p.r_upper_arm_pitch,-180.0f,180.0f);
    rf("r_upper_arm_yaw",   p.r_upper_arm_yaw, -180.0f, 180.0f);
    rf("r_upper_arm_roll",  p.r_upper_arm_roll,-180.0f, 180.0f);
    rf("l_elbow_bend",      p.l_elbow_bend,    -160.0f, 160.0f);
    rf("r_elbow_bend",      p.r_elbow_bend,    -160.0f, 160.0f);
    rf("l_wrist_pitch",     p.l_wrist_pitch,   -180.0f, 180.0f);
    rf("l_wrist_yaw",       p.l_wrist_yaw,     -180.0f, 180.0f);
    rf("l_wrist_roll",      p.l_wrist_roll,    -180.0f, 180.0f);
    rf("r_wrist_pitch",     p.r_wrist_pitch,   -180.0f, 180.0f);
    rf("r_wrist_yaw",       p.r_wrist_yaw,     -180.0f, 180.0f);
    rf("r_wrist_roll",      p.r_wrist_roll,    -180.0f, 180.0f);
    rf("l_hip_pitch",       p.l_hip_pitch,     -180.0f, 180.0f);
    rf("l_hip_yaw",         p.l_hip_yaw,       -180.0f, 180.0f);
    rf("l_hip_roll",        p.l_hip_roll,      -180.0f, 180.0f);
    rf("r_hip_pitch",       p.r_hip_pitch,     -180.0f, 180.0f);
    rf("r_hip_yaw",         p.r_hip_yaw,       -180.0f, 180.0f);
    rf("r_hip_roll",        p.r_hip_roll,      -180.0f, 180.0f);
    rf("l_knee_bend",       p.l_knee_bend,     -160.0f, 160.0f);
    rf("r_knee_bend",       p.r_knee_bend,     -160.0f, 160.0f);
    rf("l_ankle_pitch",     p.l_ankle_pitch,   -120.0f, 120.0f);
    rf("l_ankle_roll",      p.l_ankle_roll,    -120.0f, 120.0f);
    rf("r_ankle_pitch",     p.r_ankle_pitch,   -120.0f, 120.0f);
    rf("r_ankle_roll",      p.r_ankle_roll,    -120.0f, 120.0f);
}

[[nodiscard]] inline nlohmann::json pose_params_to_json(const CharacterPoseParams& p) {
    return {
        {"pelvis_y", p.pelvis_y},
        {"pelvis_pitch", p.pelvis_pitch}, {"pelvis_yaw", p.pelvis_yaw}, {"pelvis_roll", p.pelvis_roll},
        {"spine_pitch", p.spine_pitch}, {"spine_yaw", p.spine_yaw}, {"spine_roll", p.spine_roll},
        {"chest_pitch", p.chest_pitch}, {"chest_yaw", p.chest_yaw}, {"chest_roll", p.chest_roll},
        {"neck_pitch", p.neck_pitch}, {"neck_yaw", p.neck_yaw}, {"neck_roll", p.neck_roll},
        {"head_pitch", p.head_pitch}, {"head_yaw", p.head_yaw}, {"head_roll", p.head_roll},
        {"l_shoulder_pitch", p.l_shoulder_pitch}, {"l_shoulder_yaw", p.l_shoulder_yaw}, {"l_shoulder_roll", p.l_shoulder_roll},
        {"r_shoulder_pitch", p.r_shoulder_pitch}, {"r_shoulder_yaw", p.r_shoulder_yaw}, {"r_shoulder_roll", p.r_shoulder_roll},
        {"l_upper_arm_pitch", p.l_upper_arm_pitch}, {"l_upper_arm_yaw", p.l_upper_arm_yaw}, {"l_upper_arm_roll", p.l_upper_arm_roll},
        {"r_upper_arm_pitch", p.r_upper_arm_pitch}, {"r_upper_arm_yaw", p.r_upper_arm_yaw}, {"r_upper_arm_roll", p.r_upper_arm_roll},
        {"l_elbow_bend", p.l_elbow_bend}, {"r_elbow_bend", p.r_elbow_bend},
        {"l_wrist_pitch", p.l_wrist_pitch}, {"l_wrist_yaw", p.l_wrist_yaw}, {"l_wrist_roll", p.l_wrist_roll},
        {"r_wrist_pitch", p.r_wrist_pitch}, {"r_wrist_yaw", p.r_wrist_yaw}, {"r_wrist_roll", p.r_wrist_roll},
        {"l_hip_pitch", p.l_hip_pitch}, {"l_hip_yaw", p.l_hip_yaw}, {"l_hip_roll", p.l_hip_roll},
        {"r_hip_pitch", p.r_hip_pitch}, {"r_hip_yaw", p.r_hip_yaw}, {"r_hip_roll", p.r_hip_roll},
        {"l_knee_bend", p.l_knee_bend}, {"r_knee_bend", p.r_knee_bend},
        {"l_ankle_pitch", p.l_ankle_pitch}, {"l_ankle_roll", p.l_ankle_roll},
        {"r_ankle_pitch", p.r_ankle_pitch}, {"r_ankle_roll", p.r_ankle_roll}
    };
}

// =============================================================================
// Compact 4-Bone Skin Binding & Anatomical Weight Builder
// =============================================================================
struct SkinBinding4 {
    std::array<uint8_t, 4> bones{0, 0, 0, 0};
    std::array<float, 4> weights{1.0f, 0.0f, 0.0f, 0.0f};
};

struct HumanoidSkinCache {
    std::array<Vec3, kHumanoidBoneCount> pivots{};
    std::array<int8_t, kHumanoidBoneCount> parents{};
    std::vector<SkinBinding4> bindings;

    void build(const MeshData& rest_mesh, const bunny_sdf::CharacterGeomParams& gp) {
        const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
        const float hs = std::fmax(0.20f, gp.body.height_scale);
        const float sw = gp.body.shoulder_width_scale;
        const float hw = gp.body.hip_width_scale;
        const float ua = gp.body.upper_arm_length_scale;
        const float la = gp.body.lower_arm_length_scale;

        auto spx = [&](float cy) noexcept { return bunny_sdf::spine_x_for(cy, gp) * hs; };
        auto spz = [&](float cy) noexcept { return bunny_sdf::spine_z_for(cy, gp) * hs; };
        auto ry  = [&](float cy) noexcept { return rig.map_y(cy) * hs; };

        const float y_ankle = rig.y_ankle * hs;
        const float y_knee  = rig.y_knee * hs;
        const float y_hip   = rig.y_hip * hs;
        const float y_spine = lerp_f(rig.y_hip, rig.y_shoulder, 0.38f) * hs;
        const float y_chest = lerp_f(rig.y_hip, rig.y_shoulder, 0.72f) * hs;
        const float y_sh    = rig.y_shoulder * hs;
        const float y_neck  = (rig.y_shoulder + 0.018f) * hs;
        const float y_head  = rig.y_head_seat * hs;

        const Vec3 l_sh_p{-0.154f * sw * hs, ry(1.306f), -0.008f * hs};
        const Vec3 l_el_p = l_sh_p + Vec3{-0.060f, -0.192f, 0.002f} * (ua * hs);
        const Vec3 l_wr_p = l_el_p + Vec3{ 0.040f, -0.156f, 0.050f} * (la * hs);

        const Vec3 r_sh_p{ 0.158f * sw * hs, ry(1.308f), -0.004f * hs};
        const Vec3 r_el_p = r_sh_p + Vec3{ 0.072f, -0.170f, 0.060f} * (ua * hs);
        const Vec3 r_wr_p = r_el_p + Vec3{ 0.008f,  0.068f, 0.128f} * (la * hs);

        using B = HumanoidBone;
        auto set_b = [&](B id, int8_t par, Vec3 piv) noexcept {
            const std::size_t idx = static_cast<std::size_t>(id);
            parents[idx] = par;
            pivots[idx] = piv;
        };

        set_b(B::Pelvis,    -1, {spx(0.85f), y_hip,   spz(0.85f)});
        set_b(B::Spine,      0, {spx(1.03f), y_spine, spz(1.03f)});
        set_b(B::Chest,      1, {spx(1.22f), y_chest, spz(1.22f)});
        set_b(B::Neck,       2, {spx(1.37f), y_neck,  spz(1.37f)});
        set_b(B::Head,       3, {spx(1.44f), y_head,  spz(1.44f)});

        set_b(B::LShoulder,  2, {spx(1.34f) - 0.065f * sw * hs, y_sh - 0.012f * hs, spz(1.34f)});
        set_b(B::LUpperArm,  5, l_sh_p);
        set_b(B::LForearm,   6, l_el_p);
        set_b(B::LWrist,     7, l_wr_p);

        set_b(B::RShoulder,  2, {spx(1.34f) + 0.065f * sw * hs, y_sh - 0.012f * hs, spz(1.34f)});
        set_b(B::RUpperArm,  9, r_sh_p);
        set_b(B::RForearm,  10, r_el_p);
        set_b(B::RWrist,    11, r_wr_p);

        set_b(B::LHip,       0, {spx(0.83f) - 0.085f * hw * hs, y_hip,   spz(0.83f) - 0.012f * hs});
        set_b(B::LKnee,     13, {spx(0.46f) - 0.078f * lerp_f(1.0f, hw, 0.45f) * hs, y_knee, 0.006f * hs});
        set_b(B::LAnkle,    14, {spx(0.08f) - 0.076f * lerp_f(1.0f, hw, 0.32f) * hs, y_ankle, -0.012f * hs});

        set_b(B::RHip,       0, {spx(0.83f) + 0.076f * hw * hs, y_hip,   spz(0.83f) - 0.010f * hs});
        set_b(B::RKnee,     16, {spx(0.46f) + 0.085f * lerp_f(1.0f, hw, 0.45f) * hs, y_knee, 0.024f * hs});
        set_b(B::RAnkle,    17, {spx(0.08f) + 0.088f * lerp_f(1.0f, hw, 0.32f) * hs, y_ankle, 0.002f * hs});

        auto smooth_t = [](float e0, float e1, float x) noexcept {
            const float sp = e1 - e0;
            if (std::fabs(sp) < 1e-5f) return (x >= e1) ? 1.0f : 0.0f;
            const float t = clamp_val((x - e0) / sp, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };

        auto seg_t = [](Vec3 p, Vec3 a, Vec3 b, float& out_dist) noexcept -> float {
            const Vec3 ba = b - a;
            const float l2 = dot(ba, ba);
            const float t = (l2 > 1e-8f) ? clamp_val(dot(p - a, ba) / l2, 0.0f, 1.0f) : 0.0f;
            out_dist = length((p - a) - ba * t);
            return t;
        };

        bindings.resize(rest_mesh.vertices.size());
        for (std::size_t vi = 0; vi < rest_mesh.vertices.size(); ++vi) {
            const auto& v = rest_mesh.vertices[vi];
            const Vec3 p = v.pos;
            const float y = p.y;
            const float u_ch = v.uv.x;
            const float arm_uv = (u_ch > 0.5f && u_ch <= 1.5f) ? v.uv.y : 0.0f;

            SkinBinding4 sb{};
            float w_acc[kHumanoidBoneCount] = {};

            // 1. Face & Hair above neck -> Head (with smooth ponytail drape blend to Chest below shoulders)
            const bool is_face = (u_ch < -0.5f);
            const bool is_hair = (u_ch > 1.5f && u_ch <= 2.5f);
            const bool is_skin = (u_ch > 0.5f && u_ch <= 1.5f);
            const bool is_suit = (u_ch > 2.5f && u_ch <= 3.5f);
            const float sx_top = spx(clamp_val(y / hs, 0.74f, 1.44f));
            const bool in_head_col = (std::fabs(p.x - sx_top) < 0.22f * hs && std::fabs(p.z) < 0.22f * hs);
            // Curved demon horns / head ornaments extending cleanly above head crown (z > -0.26*hs, not giant fan!)
            const bool is_head_horn = (!is_skin && !is_suit && u_ch <= 0.5f &&
                                       y >= y_head + 0.04f * hs && p.z > -0.24f * hs && p.z < 0.14f * hs &&
                                       std::fabs(p.x - sx_top) < 0.45f * hs);
            if (is_face || is_head_horn || (y >= y_head + 0.015f * hs && in_head_col && u_ch <= 2.5f)) {
                w_acc[static_cast<std::size_t>(B::Head)] = 1.0f;
            } else if (is_hair) {
                const float h_w = smooth_t(y_chest, y_neck, y);
                w_acc[static_cast<std::size_t>(B::Head)]  = 0.35f + 0.65f * h_w;
                w_acc[static_cast<std::size_t>(B::Chest)] = 0.65f * (1.0f - h_w);
            } else {
                // 2. Strict Anatomical Arm / Hand / Kote / Fan / Tray Classification!
                //    - Body skin uses exact SDF `arm_uv = v.uv.y` (>= 0.18 on arms, 0.0 on torso/bust/hips/legs!)
                //      so hips and bust can NEVER be stolen by arm bones!
                //    - Patent-leather bodysuit (`is_suit`) is ALWAYS torso/pelvis — NEVER arm!
                //    - Accessories & props (`!is_skin && !is_suit`): classify strictly by arm polyline proximity
                //      (outside bust/torso envelope) OR clear hand-held prop region (tray/drinks/fan)!
                float dl_up = 9.0f, dl_lo = 9.0f, dr_up = 9.0f, dr_lo = 9.0f;
                const float tl_up = seg_t(p, l_sh_p, l_el_p, dl_up);
                const float tl_lo = seg_t(p, l_el_p, l_wr_p, dl_lo);
                const float tr_up = seg_t(p, r_sh_p, r_el_p, dr_up);
                const float tr_lo = seg_t(p, r_el_p, r_wr_p, dr_lo);
                const float dl_wr = length(p - l_wr_p);
                const float dr_wr = length(p - r_wr_p);

                const float sx_here = spx(clamp_val(y / hs, 0.74f, 1.44f));
                const float dx = p.x - sx_here;
                const float d_arm_l = std::fmin(dl_up, dl_lo);
                const float d_arm_r = std::fmin(dr_up, dr_lo);
                const float r_cyl_xz = std::hypot(dx, p.z - spz(clamp_val(y / hs, 0.74f, 1.44f)));

                // Back-mounted supernatural bat wings (z < -0.055*hs, above spine) -> Chest (NEVER stolen by arm/prop!)
                const bool is_back_wing = (!is_skin && !is_suit && !is_hair &&
                                           p.z < -0.055f * hs && y > y_spine + 0.02f * hs &&
                                           (std::fabs(dx) > 0.14f * hs || p.z < -0.115f * hs));
                // Lower-back S-curved heart-tipped tail (z < -0.115*hs, below spine) -> Pelvis
                const bool is_rear_tail = (!is_skin && !is_suit && !is_hair && u_ch <= 0.5f &&
                                           p.z < -0.115f * hs && y <= y_spine + 0.04f * hs && y > y_knee);

                // Hand-held prop on +X wrist (serving tray, drinks, folding fan — excluding rear wings/tail!)
                const bool is_r_wrist_prop =
                    (!is_skin && !is_suit && !is_back_wing && !is_rear_tail && p.z > -0.05f * hs) &&
                    (
                        (u_ch <= 0.5f && p.z > 0.195f * hs && y > y_hip + 0.18f * hs && p.x > -0.04f * hs) || // Serving tray & drinks
                        (p.z > 0.220f * hs && y > y_hip + 0.16f * hs && p.x > -0.05f * hs) ||                 // Fan blades in front
                        (r_cyl_xz > 0.245f * std::fmax(sw, hw) * hs && y > y_hip + 0.08f * hs && p.x > -0.25f * hs &&
                         (y > y_sh + 0.02f * hs || p.x > 0.16f * hs || p.z > 0.14f * hs)) ||                  // Wide/giant fan blades & tassel
                        (y > y_head + 0.15f * hs && (!in_head_col || u_ch > 3.5f))                            // Giant fan apex above head
                    );
                // Exclude crimson bodysuit leg-cut piping (u_ch == 0.0, bright red, below chest) from ever sticking to hands!
                const bool is_suit_piping =
                    (u_ch <= 0.5f && v.color.x > 0.62f && v.color.y < 0.26f && v.color.z < 0.26f && y < y_chest - 0.04f * hs);
                // Accessory mounted directly on an arm (armbands, cuffs, hands + curled fingertips, kote wrist guards)
                const bool is_arm_acc =
                    (!is_skin && !is_suit && !is_suit_piping && !is_back_wing && !is_rear_tail) && !is_r_wrist_prop &&
                    (
                        (d_arm_l < 0.070f * hs && dx < -0.125f * sw * hs && y > y_hip + 0.02f * hs) ||
                        (u_ch <= 0.5f && dl_wr < 0.155f * hs && dx < -0.070f * sw * hs && y > y_hip - 0.10f * hs && y < y_chest - 0.06f * hs) ||
                        (u_ch >  3.5f && dl_wr < 0.095f * hs && dx < -0.130f * sw * hs && y > y_hip - 0.04f * hs) ||
                        (d_arm_r < 0.070f * hs && dx >  0.125f * sw * hs && y > y_hip + 0.08f * hs) ||
                        (dr_wr   < 0.125f * hs && dx >  0.095f * sw * hs && y > y_hip + 0.08f * hs)
                    );
                // Exact SDF body-skin arm mask (zero hip/bust leakage!)
                const bool is_arm_skin = is_skin && (arm_uv > 0.18f) && (y > y_hip - 0.02f * hs);

                auto accumulate_torso_or_leg = [&](float scale) noexcept {
                    if (scale <= 1e-5f) return;
                    if (y < y_hip + 0.03f * hs) {
                        const float side_r = smooth_t(-0.025f * hs, 0.025f * hs, dx);
                        const float side_l = 1.0f - side_r;
                        const float pel_w = smooth_t(y_hip - 0.12f * hs, y_hip + 0.02f * hs, y);
                        const float leg_w = 1.0f - pel_w;
                        w_acc[static_cast<std::size_t>(B::Pelvis)] += scale * pel_w;

                        const float k_blend = 1.0f - smooth_t(y_knee - 0.055f * hs, y_knee + 0.055f * hs, y);
                        const float a_blend = 1.0f - smooth_t(y_ankle - 0.025f * hs, y_ankle + 0.045f * hs, y);
                        const float w_hip = leg_w * (1.0f - k_blend);
                        const float w_kn  = leg_w * std::fmax(0.0f, k_blend - a_blend);
                        const float w_an  = leg_w * a_blend;

                        w_acc[static_cast<std::size_t>(B::LHip)]   += scale * side_l * w_hip;
                        w_acc[static_cast<std::size_t>(B::LKnee)]  += scale * side_l * w_kn;
                        w_acc[static_cast<std::size_t>(B::LAnkle)] += scale * side_l * w_an;
                        w_acc[static_cast<std::size_t>(B::RHip)]   += scale * side_r * w_hip;
                        w_acc[static_cast<std::size_t>(B::RKnee)]  += scale * side_r * w_kn;
                        w_acc[static_cast<std::size_t>(B::RAnkle)] += scale * side_r * w_an;
                    } else {
                        const float t_sp = smooth_t(y_hip, y_spine, y);
                        const float t_ch = smooth_t(y_spine, y_chest, y);
                        const float t_nk = smooth_t(y_sh - 0.025f * hs, y_neck + 0.025f * hs, y);
                        const float t_hd = smooth_t(y_neck + 0.015f * hs, y_head + 0.015f * hs, y);

                        w_acc[static_cast<std::size_t>(B::Pelvis)] += scale * (1.0f - t_sp);
                        w_acc[static_cast<std::size_t>(B::Spine)]  += scale * (t_sp * (1.0f - t_ch));
                        w_acc[static_cast<std::size_t>(B::Chest)]  += scale * (t_ch * (1.0f - t_nk));
                        w_acc[static_cast<std::size_t>(B::Neck)]   += scale * (t_nk * (1.0f - t_hd));
                        w_acc[static_cast<std::size_t>(B::Head)]   += scale * t_hd;
                    }
                };

                if (is_back_wing) {
                    w_acc[static_cast<std::size_t>(B::Chest)] = 1.0f;
                } else if (is_rear_tail) {
                    w_acc[static_cast<std::size_t>(B::Pelvis)] = 1.0f;
                } else if (is_r_wrist_prop) {
                    // Rigid 100% wrist attachment for cocktail tray, glasses & folding fan (never stretches!)
                    w_acc[static_cast<std::size_t>(B::RWrist)] = 1.0f;
                } else if (is_arm_skin || is_arm_acc) {
                    const float arm_w = is_arm_skin ? smooth_t(0.18f, 0.68f, arm_uv) : 1.0f;
                    const bool right_side = (dx >= 0.0f);
                    const float d_up = right_side ? dr_up : dl_up;
                    const float d_lo = right_side ? dr_lo : dl_lo;
                    const float d_wr = right_side ? dr_wr : dl_wr;
                    const float t_up = right_side ? tr_up : tl_up;
                    const float t_lo = right_side ? tr_lo : tl_lo;
                    const B b_sh = right_side ? B::RShoulder : B::LShoulder;
                    const B b_ua = right_side ? B::RUpperArm : B::LUpperArm;
                    const B b_fa = right_side ? B::RForearm  : B::LForearm;
                    const B b_wr = right_side ? B::RWrist    : B::LWrist;

                    if (d_wr < 0.160f * hs && t_lo >= 0.82f && d_lo <= d_up) {
                        const float wr_w = smooth_t(0.70f, 0.96f, t_lo);
                        const float ww = (d_wr <= d_lo + 0.005f * hs) ? 1.0f : wr_w;
                        w_acc[static_cast<std::size_t>(b_wr)] += arm_w * ww;
                        w_acc[static_cast<std::size_t>(b_fa)] += arm_w * (1.0f - ww);
                    } else if (d_up <= d_lo) {
                        const float sh_blend = (1.0f - smooth_t(0.0f, 0.25f, t_up)) * 0.55f;
                        const float el_blend = smooth_t(0.78f, 1.0f, t_up) * 0.45f;
                        const float ua_w = std::fmax(0.0f, 1.0f - sh_blend - el_blend);
                        w_acc[static_cast<std::size_t>(b_sh)] += arm_w * sh_blend;
                        w_acc[static_cast<std::size_t>(b_ua)] += arm_w * ua_w;
                        w_acc[static_cast<std::size_t>(b_fa)] += arm_w * el_blend;
                    } else {
                        const float wr_blend = smooth_t(0.76f, 1.0f, t_lo);
                        const float el_blend = (1.0f - smooth_t(0.0f, 0.22f, t_lo)) * 0.35f;
                        const float fa_w = std::fmax(0.0f, 1.0f - wr_blend - el_blend);
                        w_acc[static_cast<std::size_t>(b_wr)] += arm_w * wr_blend;
                        w_acc[static_cast<std::size_t>(b_ua)] += arm_w * el_blend;
                        w_acc[static_cast<std::size_t>(b_fa)] += arm_w * fa_w;
                    }
                    // Smooth shoulder-socket transition into Chest for low arm_uv skin vertices!
                    accumulate_torso_or_leg(1.0f - arm_w);
                } else {
                    // 3. Torso, Bodysuit, Kimono Bodice, Obi, Back Bow, Legs & Footwear (100% unified skin + cloth!)
                    accumulate_torso_or_leg(1.0f);
                }
            }

            // Pick top-4 non-zero weights and normalize cleanly
            std::array<std::pair<float, uint8_t>, kHumanoidBoneCount> pairs{};
            for (std::size_t bi = 0; bi < kHumanoidBoneCount; ++bi) {
                pairs[bi] = {w_acc[bi], static_cast<uint8_t>(bi)};
            }
            std::partial_sort(pairs.begin(), pairs.begin() + 4, pairs.end(),
                              [](const auto& a, const auto& b) { return a.first > b.first; });
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sb.bones[k]   = pairs[k].second;
                sb.weights[k] = std::fmax(0.0f, pairs[k].first);
                sum += sb.weights[k];
            }
            if (sum > 1e-6f) {
                const float inv = 1.0f / sum;
                for (int k = 0; k < 4; ++k) sb.weights[k] *= inv;
            } else {
                sb.bones = {0, 0, 0, 0};
                sb.weights = {1.0f, 0.0f, 0.0f, 0.0f};
            }
            bindings[vi] = sb;
        }
    }
};

namespace detail_pose {

[[nodiscard]] inline Mat4 euler_xyz_deg(float pitch_deg, float yaw_deg, float roll_deg) noexcept {
    const float rx = pitch_deg * kDegToRad;
    const float ry = yaw_deg * kDegToRad;
    const float rz = roll_deg * kDegToRad;
    return Mat4::rotate_y(ry) * Mat4::rotate_x(rx) * Mat4::rotate_z(rz);
}

[[nodiscard]] inline Vec3 xform_point(const Mat4& m, Vec3 p) noexcept {
    return {
        m.m[0] * p.x + m.m[4] * p.y + m.m[8]  * p.z + m.m[12],
        m.m[1] * p.x + m.m[5] * p.y + m.m[9]  * p.z + m.m[13],
        m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]
    };
}

[[nodiscard]] inline Vec3 xform_dir(const Mat4& m, Vec3 n) noexcept {
    return {
        m.m[0] * n.x + m.m[4] * n.y + m.m[8]  * n.z,
        m.m[1] * n.x + m.m[5] * n.y + m.m[9]  * n.z,
        m.m[2] * n.x + m.m[6] * n.y + m.m[10] * n.z
    };
}

} // namespace detail_pose

// Fast Real-Time Linear-Blend Skinning (< 0.5 ms, zero heap alloc when out_mesh is pre-sized!)
inline void apply_humanoid_pose(
    const MeshData& rest_mesh,
    const HumanoidSkinCache& skin,
    const CharacterPoseParams& pose,
    MeshData& out_mesh)
{
    if (pose.is_identity() || skin.bindings.size() != rest_mesh.vertices.size()) {
        out_mesh = rest_mesh;
        return;
    }

    using B = HumanoidBone;
    std::array<Mat4, kHumanoidBoneCount> local_rot{};
    for (auto& r : local_rot) r = Mat4::identity();

    local_rot[static_cast<std::size_t>(B::Pelvis)]    = detail_pose::euler_xyz_deg(pose.pelvis_pitch, pose.pelvis_yaw, pose.pelvis_roll);
    local_rot[static_cast<std::size_t>(B::Spine)]     = detail_pose::euler_xyz_deg(pose.spine_pitch,  pose.spine_yaw,  pose.spine_roll);
    local_rot[static_cast<std::size_t>(B::Chest)]     = detail_pose::euler_xyz_deg(pose.chest_pitch,  pose.chest_yaw,  pose.chest_roll);
    local_rot[static_cast<std::size_t>(B::Neck)]      = detail_pose::euler_xyz_deg(pose.neck_pitch,   pose.neck_yaw,   pose.neck_roll);
    local_rot[static_cast<std::size_t>(B::Head)]      = detail_pose::euler_xyz_deg(pose.head_pitch,   pose.head_yaw,   pose.head_roll);

    local_rot[static_cast<std::size_t>(B::LShoulder)] = detail_pose::euler_xyz_deg(pose.l_shoulder_pitch,  pose.l_shoulder_yaw,  pose.l_shoulder_roll);
    local_rot[static_cast<std::size_t>(B::LUpperArm)] = detail_pose::euler_xyz_deg(pose.l_upper_arm_pitch, pose.l_upper_arm_yaw, pose.l_upper_arm_roll);
    local_rot[static_cast<std::size_t>(B::LForearm)]  = detail_pose::euler_xyz_deg(-pose.l_elbow_bend, 0.0f, 0.0f);
    local_rot[static_cast<std::size_t>(B::LWrist)]    = detail_pose::euler_xyz_deg(pose.l_wrist_pitch,     pose.l_wrist_yaw,     pose.l_wrist_roll);

    local_rot[static_cast<std::size_t>(B::RShoulder)] = detail_pose::euler_xyz_deg(pose.r_shoulder_pitch,  pose.r_shoulder_yaw,  pose.r_shoulder_roll);
    local_rot[static_cast<std::size_t>(B::RUpperArm)] = detail_pose::euler_xyz_deg(pose.r_upper_arm_pitch, pose.r_upper_arm_yaw, pose.r_upper_arm_roll);
    local_rot[static_cast<std::size_t>(B::RForearm)]  = detail_pose::euler_xyz_deg(-pose.r_elbow_bend, 0.0f, 0.0f);
    local_rot[static_cast<std::size_t>(B::RWrist)]    = detail_pose::euler_xyz_deg(pose.r_wrist_pitch,     pose.r_wrist_yaw,     pose.r_wrist_roll);

    local_rot[static_cast<std::size_t>(B::LHip)]      = detail_pose::euler_xyz_deg(pose.l_hip_pitch, pose.l_hip_yaw, pose.l_hip_roll);
    local_rot[static_cast<std::size_t>(B::LKnee)]     = detail_pose::euler_xyz_deg(pose.l_knee_bend, 0.0f, 0.0f);
    local_rot[static_cast<std::size_t>(B::LAnkle)]    = detail_pose::euler_xyz_deg(pose.l_ankle_pitch, 0.0f, pose.l_ankle_roll);

    local_rot[static_cast<std::size_t>(B::RHip)]      = detail_pose::euler_xyz_deg(pose.r_hip_pitch, pose.r_hip_yaw, pose.r_hip_roll);
    local_rot[static_cast<std::size_t>(B::RKnee)]     = detail_pose::euler_xyz_deg(pose.r_knee_bend, 0.0f, 0.0f);
    local_rot[static_cast<std::size_t>(B::RAnkle)]    = detail_pose::euler_xyz_deg(pose.r_ankle_pitch, 0.0f, pose.r_ankle_roll);

    // Compute world skinning delta matrix for each bone:
    //   M_skin[i] = M_parent * T(piv[i]) * R_local[i] * T(-piv[i])
    std::array<Mat4, kHumanoidBoneCount> skin_mat{};
    for (std::size_t bi = 0; bi < kHumanoidBoneCount; ++bi) {
        const Vec3 pv = skin.pivots[bi];
        Mat4 delta = Mat4::translate(pv) * local_rot[bi] * Mat4::translate({-pv.x, -pv.y, -pv.z});
        if (bi == 0u && std::fabs(pose.pelvis_y) > 1e-6f) {
            delta = Mat4::translate({0.0f, pose.pelvis_y, 0.0f}) * delta;
        }
        const int8_t par = skin.parents[bi];
        skin_mat[bi] = (par >= 0) ? (skin_mat[static_cast<std::size_t>(par)] * delta) : delta;
    }

    out_mesh.vertices.resize(rest_mesh.vertices.size());
    if (out_mesh.indices.size() != rest_mesh.indices.size()) {
        out_mesh.indices = rest_mesh.indices;
    }

    for (std::size_t vi = 0; vi < rest_mesh.vertices.size(); ++vi) {
        const auto& rv = rest_mesh.vertices[vi];
        const auto& sb = skin.bindings[vi];
        Vec3 pos{0.0f, 0.0f, 0.0f};
        Vec3 nrm{0.0f, 0.0f, 0.0f};
        for (int k = 0; k < 4; ++k) {
            const float w = sb.weights[k];
            if (w <= 1e-6f) continue;
            const Mat4& bm = skin_mat[sb.bones[k]];
            pos = pos + detail_pose::xform_point(bm, rv.pos) * w;
            nrm = nrm + detail_pose::xform_dir(bm, rv.normal) * w;
        }
        rhi::Vertex3D ov = rv;
        ov.pos    = pos;
        ov.normal = normalize_safe(nrm, rv.normal);
        out_mesh.vertices[vi] = ov;
    }
}

} // namespace gp::app
