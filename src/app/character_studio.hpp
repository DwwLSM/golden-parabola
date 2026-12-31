#pragma once
// =============================================================================
// src/app/character_studio.hpp — Live 1:1 Character Studio & Parameter Workbench
//   (v0.1.14.5 dev Preview: Central CharacterRegistry Roster, Orbit/Pan/Zoom
//    Camera, Live SDF Rebuild, Live NPR/Outline Uniforms, Wireframe & JSON)
// =============================================================================
// 1. State Invariants:
//    - Uses the EXACT same C++23 CharacterRegistry (`character_registry.hpp`),
//      SDF builders (`bunny_sdf_body.hpp`, `bunny_head_hair.hpp`), and RHI
//      shaders (`rhi.hpp`, `shaders.hpp`) as the live game — 100% 1:1 parity.
//    - JSON parsing strictly uses `nlohmann::json::parse(..., nullptr, false)`
//      (`JSON_NOEXCEPTION=1`, `-fno-exceptions` safe).
//    - Reuses pre-created GPU MeshHandles via `replace_static_mesh` (zero GPU
//      buffer leaks across hundreds of interactive slider rebuilds).
// 2. Ownership & Boundaries:
//    - Pure C++23 header with zero SDL/GL direct calls (depends only on
//      `rhi::IRenderBackend` and `CharacterRegistry`); directly testable in
//      headless `tests/test_core.cpp`.
// =============================================================================

#include "app/character_pose_rig.hpp"
#include "app/character_registry.hpp"
#include "rhi/rhi.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gp::app {

// Aliases backed directly by the central zero-cost `CharacterRegistry`
using StudioCharacterEntry = CharacterSpec;
inline constexpr const auto& kStudioCharacterRoster = kCharacterRegistry;

[[nodiscard]] inline const CharacterSpec& find_studio_character(std::string_view id_or_index) noexcept {
    return CharacterRegistry::find_or_default(id_or_index);
}

// =============================================================================
// Deduplicated GL_LINES Wireframe Edge Index Builder (WebGL2 & GL 3.3 Core Safe!)
// =============================================================================
[[nodiscard]] inline std::vector<uint32_t> build_wireframe_edge_indices(const MeshData& md) {
    const std::size_t ic = md.indices.size();
    const std::size_t vc = md.vertices.size();
    std::vector<uint64_t> edges;
    edges.reserve(ic);

    auto push_edge = [&](uint32_t a, uint32_t b) {
        if (a == b || a >= vc || b >= vc) return;
        const uint32_t lo = (a < b) ? a : b;
        const uint32_t hi = (a < b) ? b : a;
        edges.push_back((static_cast<uint64_t>(lo) << 32) | static_cast<uint64_t>(hi));
    };

    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const uint32_t i0 = md.indices[k + 0u];
        const uint32_t i1 = md.indices[k + 1u];
        const uint32_t i2 = md.indices[k + 2u];
        push_edge(i0, i1);
        push_edge(i1, i2);
        push_edge(i2, i0);
    }

    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end()), edges.end());

    std::vector<uint32_t> line_indices;
    line_indices.reserve(edges.size() * 2u);
    for (uint64_t e : edges) {
        line_indices.push_back(static_cast<uint32_t>(e >> 32));
        line_indices.push_back(static_cast<uint32_t>(e & 0xFFFFFFFFu));
    }
    return line_indices;
}

// =============================================================================
// Sleek Minimalist Studio Turntable Plinth (Grounds Heels Without Visual Clutter)
// =============================================================================
[[nodiscard]] inline MeshData build_studio_stage_mesh() {
    MeshData m;
    const Vec4 plinth_top{0.16f, 0.17f, 0.21f, 1.0f};
    const Vec4 plinth_rim{0.26f, 0.30f, 0.38f, 1.0f};
    const Vec4 tick_col{0.34f, 0.44f, 0.56f, 1.0f};
    const Vec4 front_accent{0.32f, 0.84f, 0.96f, 1.0f};

    // Main circular studio plinth (top flush at y = -0.002 m so heels rest cleanly on y = 0!)
    m.add_cylinder_y({0.0f, -0.044f, 0.0f}, 0.68f, 0.64f, 0.042f, 36, plinth_top, true);
    m.add_cylinder_y({0.0f, -0.054f, 0.0f}, 0.74f, 0.70f, 0.012f, 36, plinth_rim, true);

    // Subtle directional crosshairs + +Z front marker on plinth top
    m.add_box({0.0f, -0.001f, 0.50f}, {0.065f, 0.002f, 0.012f}, front_accent);
    m.add_box({0.0f, -0.001f, 0.00f}, {0.58f, 0.0012f, 0.004f}, tick_col);
    m.add_box({0.0f, -0.001f, 0.00f}, {0.004f, 0.0012f, 0.58f}, tick_col);
    return m;
}

// =============================================================================
// Pointer-Free Orbit / Pan / Zoom Studio Camera + Framing Presets
// =============================================================================
struct StudioCamera {
    float yaw{0.0f};          // 0 = looking straight at +Z character front
    float pitch{0.05f};       // Radians above horizontal
    float distance{2.72f};    // Meters from target
    Vec3 target{0.0f, 1.02f, 0.0f};
    float fov_deg{44.0f};

    void apply_preset(int preset_id) noexcept {
        switch (preset_id) {
            case 1: // Upper Chest Close-Up
                yaw = 0.0f;
                pitch = 0.06f;
                distance = 0.62f;
                target = {0.0f, 1.24f, 0.06f};
                fov_deg = 38.0f;
                break;
            case 2: // Face Close-Up
                yaw = 0.0f;
                pitch = 0.02f;
                distance = 0.62f;
                target = {0.0f, 1.62f, 0.04f};
                fov_deg = 36.0f;
                break;
            case 3: // Side Profile (Right 3/4-to-90 deg showing nose/philtrum/lip/chin & bust curve)
                yaw = 1.48f;
                pitch = 0.03f;
                distance = 0.72f;
                target = {0.0f, 1.38f, 0.02f};
                fov_deg = 38.0f;
                break;
            case 4: // Back View (Deep Open Back, Ponytail & Bunny Tail)
                yaw = kPi;
                pitch = 0.06f;
                distance = 1.68f;
                target = {0.0f, 1.08f, -0.04f};
                fov_deg = 42.0f;
                break;
            case 0: // Full Body
            default:
                yaw = 0.0f;
                pitch = 0.05f;
                distance = 2.72f;
                target = {0.0f, 1.02f, 0.0f};
                fov_deg = 44.0f;
                break;
        }
    }

    void orbit(float dx_px, float dy_px) noexcept {
        if (!std::isfinite(dx_px) || !std::isfinite(dy_px)) return;
        yaw -= dx_px * 0.0075f;
        pitch = clamp_val(pitch + dy_px * 0.0065f, -1.25f, 1.25f);
    }

    void pan(float dx_px, float dy_px) noexcept {
        if (!std::isfinite(dx_px) || !std::isfinite(dy_px)) return;
        const Vec3 eye = compute_eye();
        const Vec3 fwd = normalize_safe(target - eye, {0.0f, 0.0f, -1.0f});
        const Vec3 right = normalize_safe(cross(fwd, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        const Vec3 up = normalize_safe(cross(right, fwd), {0.0f, 1.0f, 0.0f});
        const float scale = distance * 0.00145f;
        target = target - right * (dx_px * scale) + up * (dy_px * scale);
        target.x = clamp_val(target.x, -1.5f, 1.5f);
        target.y = clamp_val(target.y, -0.2f, 2.5f);
        target.z = clamp_val(target.z, -1.5f, 1.5f);
    }

    void zoom(float wheel_delta) noexcept {
        if (!std::isfinite(wheel_delta)) return;
        const float factor = std::exp(clamp_val(wheel_delta, -6.0f, 6.0f) * 0.11f);
        distance = clamp_val(distance * factor, 0.25f, 15.0f);
    }

    [[nodiscard]] Vec3 compute_eye() const noexcept {
        const float cp = std::cos(pitch);
        const float sp = std::sin(pitch);
        const float sy = std::sin(yaw);
        const float cy = std::cos(yaw);
        return target + Vec3{sy * cp * distance, sp * distance, cy * cp * distance};
    }
};

// =============================================================================
// JSON Parameter Parsers (`JSON_NOEXCEPTION=1` Safe — Partial or Full Payloads!)
// =============================================================================
inline void apply_geom_params_json(bunny_sdf::CharacterGeomParams& gp, std::string_view json_str) noexcept {
    const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;

    auto read_f = [&](const char* key, float& dst, float lo, float hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number()) {
            const float v = it->get<float>();
            if (std::isfinite(v)) dst = clamp_val(v, lo, hi);
        }
    };
    auto read_i = [&](const char* key, int& dst, int lo, int hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number()) {
            dst = clamp_val(it->get<int>(), lo, hi);
        }
    };
    auto read_b = [&](const char* key, bool& dst) {
        if (auto it = j.find(key); it != j.end() && it->is_boolean()) {
            dst = it->get<bool>();
        }
    };

    read_f("top_anchor_x", gp.top_anchor_x, 0.015f, 0.160f);
    read_f("top_anchor_y", gp.top_anchor_y, 1.120f, 1.420f);
    read_f("top_anchor_z_off", gp.top_anchor_z_off, -0.020f, 0.180f);
    read_f("r_top", gp.r_top, 0.010f, 0.130f);
    read_f("low_full_x", gp.low_full_x, 0.020f, 0.175f);
    read_f("low_full_y", gp.low_full_y, 1.040f, 1.340f);
    read_f("low_full_z_off", gp.low_full_z_off, 0.020f, 0.240f);
    read_f("r_bot", gp.r_bot, 0.020f, 0.175f);

    read_f("lobe_x", gp.lobe_x, 0.020f, 0.175f);
    read_f("lobe_y", gp.lobe_y, 1.040f, 1.330f);
    read_f("lobe_z_off", gp.lobe_z_off, 0.020f, 0.240f);
    read_f("lobe_rx", gp.lobe_rx, 0.025f, 0.190f);
    read_f("lobe_ry", gp.lobe_ry, 0.025f, 0.190f);
    read_f("lobe_rz", gp.lobe_rz, 0.030f, 0.220f);
    read_f("lobe_rot_x", gp.lobe_rot_x, -0.90f, 0.90f);
    read_f("lobe_rot_y", gp.lobe_rot_y, -0.90f, 0.90f);
    read_f("slope_lobe_smin", gp.slope_lobe_smin, 0.000f, 0.090f);
    read_f("cleavage_u_smin", gp.cleavage_u_smin, 0.0000f, 0.060f);

    read_f("k_bust_center", gp.k_bust_center, 0.0000f, 0.060f);
    read_f("k_bust_lower", gp.k_bust_lower, 0.000f, 0.100f);
    read_f("k_bust_upper", gp.k_bust_upper, 0.000f, 0.120f);
    read_f("center_att_inner", gp.center_att_inner, 0.000f, 0.060f);
    read_f("center_att_outer", gp.center_att_outer, 0.002f, 0.100f);
    read_f("upper_env_y0", gp.upper_env_y0, 1.120f, 1.360f);
    read_f("upper_env_y1", gp.upper_env_y1, 1.200f, 1.460f);
    read_b("gate_center_att_by_y", gp.gate_center_att_by_y);

    read_f("subdiv_r1_ymax", gp.subdiv_r1_ymax, 1.240f, 1.460f);
    read_f("subdiv_r2_ymax", gp.subdiv_r2_ymax, 1.180f, 1.420f);
    read_i("normal_smooth_passes", gp.normal_smooth_passes, 0, 8);
    read_f("normal_smooth_weight", gp.normal_smooth_weight, 0.0f, 1.0f);
    read_f("normal_smooth_center_excl_x0", gp.normal_smooth_center_excl_x0, 0.000f, 0.060f);
    read_f("normal_smooth_center_excl_x1", gp.normal_smooth_center_excl_x1, 0.002f, 0.080f);
    read_b("normal_smooth_include_upper_center", gp.normal_smooth_include_upper_center);

    // Full-Body Proportion Parameters (generously widened ranges; accepted flat under geom AND nested under geom.body!)
    auto read_body = [&](const nlohmann::json& obj) {
        auto rf = [&](const char* key, float& dst, float lo, float hi) {
            if (auto it = obj.find(key); it != obj.end() && it->is_number()) {
                const float v = it->get<float>();
                if (std::isfinite(v)) dst = clamp_val(v, lo, hi);
            }
        };
        rf("height_scale",           gp.body.height_scale,           0.35f,  3.00f);
        rf("head_scale",             gp.body.head_scale,             0.35f,  3.00f);
        rf("neck_length_scale",      gp.body.neck_length_scale,      0.30f,  2.80f);
        rf("neck_y_offset",          gp.body.neck_y_offset,         -0.120f, 0.120f);
        rf("shoulder_width_scale",   gp.body.shoulder_width_scale,   0.45f,  2.40f);
        rf("torso_length_scale",     gp.body.torso_length_scale,     0.45f,  2.40f);
        rf("waist_width_scale",      gp.body.waist_width_scale,      0.40f,  2.50f);
        rf("hip_width_scale",        gp.body.hip_width_scale,        0.40f,  2.50f);
        rf("upper_arm_length_scale", gp.body.upper_arm_length_scale, 0.35f,  2.60f);
        rf("lower_arm_length_scale", gp.body.lower_arm_length_scale, 0.35f,  2.60f);
        rf("hand_scale",             gp.body.hand_scale,             0.35f,  3.00f);
        rf("finger_length_scale",    gp.body.finger_length_scale,    0.35f,  3.00f);
        rf("thigh_length_scale",     gp.body.thigh_length_scale,     0.40f,  2.50f);
        rf("calf_length_scale",      gp.body.calf_length_scale,      0.40f,  2.50f);
        rf("spine_sway_x",           gp.body.spine_sway_x,          -2.50f,  3.50f);
        rf("spine_sway_z",           gp.body.spine_sway_z,          -2.50f,  3.50f);
        rf("hip_crease_depth",       gp.body.hip_crease_depth,       0.00f,  2.50f);
    };
    read_body(j);
    if (auto it = j.find("body"); it != j.end() && it->is_object()) {
        read_body(*it);
    }
}

struct StudioShaderControlState {
    rhi::CharacterShaderParams shader{};
    int debug_view{0};           // 0=Final NPR, 1=Normals RGB, 2=Neutral Clay, 3=Wireframe Overlay
    float light_azimuth_deg{45.0f};
    float light_elevation_deg{43.0f};
    int light_preset{0};         // 0=Nightclub (exact v0.1.14.2), 1=Neutral Studio, 2=Warm Daylight
    bool idle_breathing{true};
    bool show_stage{true};
};

inline void apply_shader_params_json(StudioShaderControlState& st, std::string_view json_str) noexcept {
    const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;

    auto read_f = [&](const char* key, float& dst, float lo, float hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number()) {
            const float v = it->get<float>();
            if (std::isfinite(v)) dst = clamp_val(v, lo, hi);
        }
    };
    auto read_i = [&](const char* key, int& dst, int lo, int hi) {
        if (auto it = j.find(key); it != j.end() && it->is_number()) {
            dst = clamp_val(it->get<int>(), lo, hi);
        }
    };
    auto read_b = [&](const char* key, bool& dst) {
        if (auto it = j.find(key); it != j.end() && it->is_boolean()) {
            dst = it->get<bool>();
        }
    };

    read_f("skin_cel_lo", st.shader.skin_cel_lo, 0.05f, 0.90f);
    read_f("skin_cel_hi", st.shader.skin_cel_hi, 0.08f, 0.98f);
    read_f("skin_cel_dark", st.shader.skin_cel_dark, 0.30f, 1.00f);
    read_f("cleavage_y_lo0", st.shader.cleavage_y_lo0, 1.040f, 1.240f);
    read_f("cleavage_y_lo1", st.shader.cleavage_y_lo1, 1.060f, 1.280f);
    read_f("cleavage_y_hi0", st.shader.cleavage_y_hi0, 1.150f, 1.360f);
    read_f("cleavage_y_hi1", st.shader.cleavage_y_hi1, 1.180f, 1.400f);
    read_f("cleavage_x_inner", st.shader.cleavage_x_inner, 0.000f, 0.040f);
    read_f("cleavage_x_outer", st.shader.cleavage_x_outer, 0.002f, 0.070f);
    read_f("cleavage_ao_strength", st.shader.cleavage_ao_strength, 0.0f, 1.0f);
    read_b("cleavage_line_enabled", st.shader.cleavage_line_enabled);
    read_f("cleavage_line_darkness", st.shader.cleavage_line_darkness, 0.0f, 1.0f);
    read_f("cleavage_line_opacity", st.shader.cleavage_line_opacity, 0.0f, 1.0f);
    read_f("cleavage_line_width", st.shader.cleavage_line_width, 0.0005f, 0.0060f);
    read_f("cleavage_line_feather", st.shader.cleavage_line_feather, 0.0f, 1.0f);
    read_f("cleavage_line_y_lo", st.shader.cleavage_line_y_lo, 1.040f, 1.320f);
    read_f("cleavage_line_y_hi", st.shader.cleavage_line_y_hi, 1.080f, 1.400f);
    read_b("armpit_line_enabled", st.shader.armpit_line_enabled);
    read_f("armpit_line_darkness", st.shader.armpit_line_darkness, 0.0f, 1.0f);
    read_f("armpit_line_opacity", st.shader.armpit_line_opacity, 0.0f, 1.0f);
    read_f("armpit_line_width", st.shader.armpit_line_width, 0.0005f, 0.0060f);
    read_f("armpit_line_feather", st.shader.armpit_line_feather, 0.0f, 1.0f);
    read_f("upper_chest_normal_blend", st.shader.upper_chest_normal_blend, 0.0f, 0.60f);
    read_f("outline_width_mm", st.shader.outline_width_mm, 0.0f, 5.0f);
    read_b("outline_mask_front_chest", st.shader.outline_mask_front_chest);

    read_i("debug_view", st.debug_view, 0, 3);
    read_f("light_azimuth_deg", st.light_azimuth_deg, -180.0f, 180.0f);
    read_f("light_elevation_deg", st.light_elevation_deg, -20.0f, 85.0f);
    read_i("light_preset", st.light_preset, 0, 2);
    read_b("idle_breathing", st.idle_breathing);
    read_b("show_stage", st.show_stage);
}

// =============================================================================
// Live Character Studio Controller (Shared Between Web & Optional Desktop CLI)
// =============================================================================
class CharacterStudioController {
public:
    void init(rhi::IRenderBackend& rhi, double now_ms = 0.0) {
        if (!mesh_stage_.valid()) {
            const auto stage = build_studio_stage_mesh();
            mesh_stage_ = rhi.create_static_mesh(stage.vertices, stage.indices);
        }
        camera_.apply_preset(0);
        rebuild_active_character(&rhi, true, now_ms, now_ms);
        initialized_ = true;
    }

    // Headless build helper (for unit tests without an OpenGL context)
    void rebuild_headless(bool force_sdf = true) {
        rebuild_active_character(nullptr, force_sdf, 0.0, 0.0);
    }

    void select_character(std::string_view id_or_index, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const auto& next = find_studio_character(id_or_index);
        if (active_entry_->id == next.id && has_mesh_) return;
        const auto* prev = active_entry_;
        active_entry_ = &next;
        // Adopt the new character's default geom overrides if the user had not manually diverged from prev's default
        auto adopt_f = [](float& cur, float prev_def, float next_def) noexcept {
            if (std::fabs(cur - prev_def) < 1e-4f) cur = next_def;
        };
        adopt_f(geom_.body.spine_sway_x, prev->default_geom.body.spine_sway_x, next.default_geom.body.spine_sway_x);
        adopt_f(geom_.body.spine_sway_z, prev->default_geom.body.spine_sway_z, next.default_geom.body.spine_sway_z);
        adopt_f(geom_.lobe_rx,           prev->default_geom.lobe_rx,           next.default_geom.lobe_rx);
        adopt_f(geom_.lobe_ry,           prev->default_geom.lobe_ry,           next.default_geom.lobe_ry);
        adopt_f(geom_.lobe_rz,           prev->default_geom.lobe_rz,           next.default_geom.lobe_rz);
        // Adopt the new character's default shader overrides if the user had not manually diverged from prev's default
        adopt_f(shader_ctrl_.shader.cleavage_y_hi0,        prev->default_shader.cleavage_y_hi0,        next.default_shader.cleavage_y_hi0);
        adopt_f(shader_ctrl_.shader.cleavage_y_hi1,        prev->default_shader.cleavage_y_hi1,        next.default_shader.cleavage_y_hi1);
        adopt_f(shader_ctrl_.shader.cleavage_line_opacity, prev->default_shader.cleavage_line_opacity, next.default_shader.cleavage_line_opacity);
        adopt_f(shader_ctrl_.shader.cleavage_line_y_lo,    prev->default_shader.cleavage_line_y_lo,    next.default_shader.cleavage_line_y_lo);
        adopt_f(shader_ctrl_.shader.cleavage_line_y_hi,    prev->default_shader.cleavage_line_y_hi,    next.default_shader.cleavage_line_y_hi);
        sync_active_custom_values();
        sync_active_compression_values();
        // Preserve current camera angle, pose & lighting when switching characters!
        rebuild_active_character(rhi, false, start_ms, start_ms);
    }

    // Real-time 60 FPS Pose Controls (ZERO SDF rebake!)
    void set_pose_params_json(std::string_view json_str, rhi::IRenderBackend* rhi) {
        const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
        if (j.is_discarded() || !j.is_object()) return;
        CharacterPoseParams next = pose_;
        apply_pose_params_json(next, json_str);
        if (auto it = j.find("pose_idle_anim"); it != j.end() && it->is_boolean()) {
            pose_idle_anim_ = it->get<bool>();
        }
        const bool changed = !(next == pose_);
        pose_ = next;
        if (changed) pose_preset_id_ = -1;
        if (has_mesh_) {
            apply_pose_and_upload(rhi, pose_);
        }
    }

    void apply_pose_preset(int preset_id, rhi::IRenderBackend* rhi) {
        const int clamped = clamp_val(preset_id, 0, 4);
        pose_preset_id_ = clamped;
        pose_ = make_pose_preset(static_cast<CharacterPosePreset>(clamped));
        pose_idle_anim_ = (clamped == static_cast<int>(CharacterPosePreset::IdleBreath));
        if (has_mesh_) {
            apply_pose_and_upload(rhi, pose_);
        }
    }

    void reset_pose(rhi::IRenderBackend* rhi) {
        pose_ = CharacterPoseParams{};
        pose_preset_id_ = 0;
        pose_idle_anim_ = false;
        if (has_mesh_) {
            apply_pose_and_upload(rhi, pose_);
        }
    }

    void set_custom_params_json(std::string_view json_str, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
        if (j.is_discarded() || !j.is_object()) return;
        auto& vals = ensure_store_for(*active_entry_);
        bool changed = false;
        for (std::size_t i = 0; i < active_entry_->custom_params.size(); ++i) {
            const auto& def = active_entry_->custom_params[i];
            const std::string key_str(def.key);
            if (auto it = j.find(key_str); it != j.end()) {
                float nv = vals[i];
                if (def.kind == CharacterParamKind::Bool && it->is_boolean()) {
                    nv = it->get<bool>() ? 1.0f : 0.0f;
                } else if (it->is_number()) {
                    const float raw = it->get<float>();
                    if (std::isfinite(raw)) {
                        nv = clamp_val(raw, def.min_val, def.max_val);
                        if (def.kind == CharacterParamKind::Bool) nv = (nv >= 0.5f) ? 1.0f : 0.0f;
                        else if (def.kind == CharacterParamKind::Int) nv = std::round(nv);
                    }
                }
                if (std::fabs(nv - vals[i]) > 1e-6f) {
                    vals[i] = nv;
                    changed = true;
                }
            }
        }
        sync_active_custom_values();
        if (changed || !has_mesh_) {
            // Re-use cached SDF base body (no Surface Nets rebake needed for outfit-only custom sliders!)
            rebuild_active_character(rhi, false, start_ms, start_ms);
        }
    }

    void reset_custom_params(rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        auto& vals = ensure_store_for(*active_entry_);
        bool changed = false;
        for (std::size_t i = 0; i < active_entry_->custom_params.size(); ++i) {
            const float dv = active_entry_->custom_params[i].default_val;
            if (std::fabs(vals[i] - dv) > 1e-6f) {
                vals[i] = dv;
                changed = true;
            }
        }
        sync_active_custom_values();
        if (changed || !has_mesh_) {
            rebuild_active_character(rhi, false, start_ms, start_ms);
        }
    }

    // Selective Skin Compression Controls (per-character master toggle, global_strength & per-band!)
    void set_compression_params_json(std::string_view json_str, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const auto j = nlohmann::json::parse(json_str.begin(), json_str.end(), nullptr, false);
        if (j.is_discarded() || !j.is_object()) return;
        auto& cs = ensure_compression_store_for(*active_entry_);
        bool changed = false;
        if (auto it = j.find("enabled"); it != j.end() && it->is_boolean()) {
            const bool nv = it->get<bool>();
            if (nv != cs.enabled) { cs.enabled = nv; changed = true; }
        }
        if (auto it = j.find("global_strength"); it != j.end() && it->is_number()) {
            const float raw = it->get<float>();
            if (std::isfinite(raw)) {
                const float nv = clamp_val(raw, 0.0f, 2.5f);
                if (std::fabs(nv - cs.global_strength) > 1e-5f) { cs.global_strength = nv; changed = true; }
            }
        }
        if (auto bit = j.find("bands"); bit != j.end() && bit->is_object()) {
            for (std::size_t i = 0; i < active_entry_->compression_bands.size(); ++i) {
                const std::string key_str(active_entry_->compression_bands[i].key);
                if (auto bi = bit->find(key_str); bi != bit->end() && bi->is_object()) {
                    if (auto ei = bi->find("enabled"); ei != bi->end() && ei->is_boolean()) {
                        const bool nv = ei->get<bool>();
                        if (nv != cs.bands[i].enabled) { cs.bands[i].enabled = nv; changed = true; }
                    }
                    if (auto ti = bi->find("tightness"); ti != bi->end() && ti->is_number()) {
                        const float raw = ti->get<float>();
                        if (std::isfinite(raw)) {
                            const float nv = clamp_val(raw, 0.0f, 2.5f);
                            if (std::fabs(nv - cs.bands[i].tightness) > 1e-5f) { cs.bands[i].tightness = nv; changed = true; }
                        }
                    } else if (auto si = bi->find("strength"); si != bi->end() && si->is_number()) {
                        const float raw = si->get<float>();
                        if (std::isfinite(raw)) {
                            const float nv = clamp_val(raw, 0.0f, 2.5f);
                            if (std::fabs(nv - cs.bands[i].tightness) > 1e-5f) { cs.bands[i].tightness = nv; changed = true; }
                        }
                    }
                    if (auto di = bi->find("side"); di != bi->end()) {
                        skin_comp::SquishSide nv = cs.bands[i].side;
                        if (di->is_string()) {
                            nv = skin_comp::parse_squish_side(di->get<std::string>(), cs.bands[i].side);
                        } else if (di->is_number()) {
                            const int iv = clamp_val(di->get<int>(), 0, 2);
                            nv = static_cast<skin_comp::SquishSide>(iv);
                        }
                        if (nv != cs.bands[i].side) { cs.bands[i].side = nv; changed = true; }
                    }
                    if (auto wi = bi->find("half_band_w_scale"); wi != bi->end() && wi->is_number()) {
                        const float raw = wi->get<float>();
                        if (std::isfinite(raw)) {
                            const float nv = clamp_val(raw, 0.25f, 3.00f);
                            if (std::fabs(nv - cs.bands[i].half_band_w_scale) > 1e-5f) {
                                cs.bands[i].half_band_w_scale = nv;
                                changed = true;
                            }
                        }
                    }
                    if (auto ri = bi->find("bulge_span_scale"); ri != bi->end() && ri->is_number()) {
                        const float raw = ri->get<float>();
                        if (std::isfinite(raw)) {
                            const float nv = clamp_val(raw, 0.25f, 3.50f);
                            if (std::fabs(nv - cs.bands[i].bulge_span_scale) > 1e-5f) {
                                cs.bands[i].bulge_span_scale = nv;
                                changed = true;
                            }
                        }
                    }
                }
            }
        }
        sync_active_compression_values();
        if (changed || !has_mesh_) {
            // Re-use cached SDF base body -> fast rebuild (~2 ms) without Surface Nets rebake!
            rebuild_active_character(rhi, false, start_ms, start_ms);
        }
    }

    void reset_compression(rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        auto& cs = ensure_compression_store_for(*active_entry_);
        bool changed = (!cs.enabled) || (std::fabs(cs.global_strength - 1.0f) > 1e-5f);
        cs.enabled = true;
        cs.global_strength = 1.0f;
        for (std::size_t i = 0; i < active_entry_->compression_bands.size(); ++i) {
            const auto& def = active_entry_->compression_bands[i];
            if (cs.bands[i].enabled != def.default_enabled ||
                std::fabs(cs.bands[i].tightness - def.default_tightness) > 1e-5f ||
                cs.bands[i].side != def.default_side ||
                std::fabs(cs.bands[i].half_band_w_scale - 1.0f) > 1e-5f ||
                std::fabs(cs.bands[i].bulge_span_scale - 1.0f) > 1e-5f) {
                cs.bands[i].enabled = def.default_enabled;
                cs.bands[i].tightness = def.default_tightness;
                cs.bands[i].side = def.default_side;
                cs.bands[i].half_band_w_scale = 1.0f;
                cs.bands[i].bulge_span_scale = 1.0f;
                changed = true;
            }
        }
        sync_active_compression_values();
        if (changed || !has_mesh_) {
            rebuild_active_character(rhi, false, start_ms, start_ms);
        }
    }

    void set_character_options(int ear_pose, int face_style, int holding_drink, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const auto ep = (ear_pose == 1) ? BunnyEarPose::Drooped : BunnyEarPose::Upright;
        const auto fs = (face_style == 1) ? BunnyFaceStyle::LegacyClassic : BunnyFaceStyle::ProceduralAnime;
        const bool hd = (holding_drink != 0);
        if (ear_pose_ == ep && face_style_ == fs && holding_drink_ == hd && has_mesh_) return;
        ear_pose_ = ep;
        face_style_ = fs;
        holding_drink_ = hd;
        rebuild_active_character(rhi, false, start_ms, start_ms);
    }

    // A/B Face Generation toggle (-1 = Character Default, 0 = ClassicAnime, 1 = NextGenAnime)
    void set_face_variant(int variant_override, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const int clamped = clamp_val(variant_override, -1, 1);
        if (face_variant_override_ == clamped && has_mesh_) return;
        face_variant_override_ = clamped;
        rebuild_active_character(rhi, false, start_ms, start_ms);
    }

    [[nodiscard]] int effective_face_gen() const noexcept {
        if (face_variant_override_ == 0 || face_variant_override_ == 1) return face_variant_override_;
        return static_cast<int>(active_entry_->default_face_gen);
    }

    void set_geom_params_json(std::string_view json_str, rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        bunny_sdf::CharacterGeomParams next = geom_;
        apply_geom_params_json(next, json_str);
        const bool changed = !(next == geom_);
        geom_ = next;
        if (changed || !has_mesh_) {
            rebuild_active_character(rhi, true, start_ms, start_ms);
        }
    }

    void set_shader_params_json(std::string_view json_str) noexcept {
        apply_shader_params_json(shader_ctrl_, json_str);
    }

    void set_camera_preset(int preset_id) noexcept {
        camera_.apply_preset(preset_id);
    }

    void reset_defaults(rhi::IRenderBackend* rhi, double start_ms = 0.0) {
        const bunny_sdf::CharacterGeomParams def_geom = active_entry_->default_geom;
        const bool geom_changed = !(geom_ == def_geom);
        geom_ = def_geom;
        shader_ctrl_ = StudioShaderControlState{};
        shader_ctrl_.shader = active_entry_->default_shader;
        pose_ = CharacterPoseParams{};
        pose_preset_id_ = 0;
        pose_idle_anim_ = false;
        ear_pose_ = BunnyEarPose::Upright;
        face_style_ = BunnyFaceStyle::ProceduralAnime;
        face_variant_override_ = -1;
        holding_drink_ = true;
        auto& vals = ensure_store_for(*active_entry_);
        for (std::size_t i = 0; i < active_entry_->custom_params.size(); ++i) {
            vals[i] = active_entry_->custom_params[i].default_val;
        }
        sync_active_custom_values();
        auto& cs = ensure_compression_store_for(*active_entry_);
        cs.enabled = true;
        cs.global_strength = 1.0f;
        for (std::size_t i = 0; i < active_entry_->compression_bands.size(); ++i) {
            cs.bands[i].enabled = active_entry_->compression_bands[i].default_enabled;
            cs.bands[i].tightness = active_entry_->compression_bands[i].default_tightness;
            cs.bands[i].side = active_entry_->compression_bands[i].default_side;
            cs.bands[i].half_band_w_scale = 1.0f;
            cs.bands[i].bulge_span_scale = 1.0f;
        }
        sync_active_compression_values();
        if (geom_changed || !has_mesh_) {
            rebuild_active_character(rhi, true, start_ms, start_ms);
        } else {
            rebuild_active_character(rhi, false, start_ms, start_ms);
        }
    }

    void set_rebuild_ms(double ms) noexcept {
        last_rebuild_ms_ = (ms >= 0.0 && std::isfinite(ms)) ? ms : 0.0;
    }

    void render(
        rhi::IRenderBackend& rhi,
        rhi::TextureHandle tex_anime_face,
        rhi::TextureHandle tex_face_sdf,
        rhi::TextureHandle tex_uncle_face,
        int vp_w, int vp_h,
        float time_sec,
        rhi::TextureHandle tex_alt_face = {},
        rhi::TextureHandle tex_face2 = {},
        rhi::TextureHandle tex_succubus_face = {},
        rhi::TextureHandle tex_nextgen_face = {},
        rhi::TextureHandle tex_nextgen_alt_face = {},
        rhi::TextureHandle tex_succubus_classic_face = {},
        rhi::TextureHandle tex_shiden_face = {},
        rhi::TextureHandle tex_shiden_classic_face = {},
        std::span<const rhi::TextureHandle> extra_ng_faces = {},
        std::span<const rhi::TextureHandle> extra_classic_faces = {}) noexcept
    {
        if (vp_w <= 0) vp_w = 1;
        if (vp_h <= 0) vp_h = 1;

        // Clean studio dark backdrop (neutral dark charcoal in debug modes so RGB normals & clay pop!)
        Vec4 clear_col{0.085f, 0.095f, 0.130f, 1.0f};
        if (shader_ctrl_.debug_view == 1) clear_col = {0.060f, 0.065f, 0.085f, 1.0f};
        else if (shader_ctrl_.debug_view == 2 || shader_ctrl_.debug_view == 3) clear_col = {0.110f, 0.116f, 0.132f, 1.0f};
        else if (shader_ctrl_.light_preset == 1) clear_col = {0.135f, 0.145f, 0.165f, 1.0f};
        else if (shader_ctrl_.light_preset == 2) clear_col = {0.145f, 0.140f, 0.130f, 1.0f};

        rhi.begin_frame(vp_w, vp_h, clear_col);

        const Vec3 eye = camera_.compute_eye();
        const float aspect = static_cast<float>(vp_w) / static_cast<float>(vp_h);
        const Mat4 proj = Mat4::perspective(camera_.fov_deg * kDegToRad, aspect, 0.04f, 40.0f);
        const Mat4 view = Mat4::look_at(eye, camera_.target, {0.0f, 1.0f, 0.0f});

        // Compute directional light vector from Azimuth & Elevation (in character frame: +Z = front, +X = right)
        const float az = shader_ctrl_.light_azimuth_deg * kDegToRad;
        const float el = shader_ctrl_.light_elevation_deg * kDegToRad;
        const float cel = std::cos(el);
        const Vec3 light_dir = normalize_safe({std::sin(az) * cel, std::sin(el), std::cos(az) * cel}, {0.52f, 0.68f, 0.52f});

        rhi::SceneUniforms u{};
        u.view_proj = proj * view;
        u.model = Mat4::identity();
        u.cam_pos = eye;
        u.light_dir = light_dir;
        u.light_level = 1.0f;
        u.glossiness = 0.38f;
        u.highlight_boost = 0.0f;
        u.time_sec = shader_ctrl_.idle_breathing ? time_sec : 0.0f;
        u.debug_view = shader_ctrl_.debug_view;
        u.body_y_scale = active_entry_->supports_geom_sliders
            ? bunny_sdf::BodyRigFrame::from(geom_.body).shader_y_scale()
            : 1.0f;
        u.spine_sway_x = active_entry_->supports_geom_sliders
            ? geom_.body.spine_sway_x
            : active_entry_->default_geom.body.spine_sway_x;
        u.spine_sway_z = active_entry_->supports_geom_sliders
            ? geom_.body.spine_sway_z
            : active_entry_->default_geom.body.spine_sway_z;
        u.char_shader = shader_ctrl_.shader;

        // Live 60 FPS Idle Animation Preview (fast CPU LBS, zero SDF rebake!)
        CharacterPoseParams active_pose = pose_;
        if (pose_idle_anim_ && has_mesh_) {
            active_pose = evaluate_idle_pose_overlay(pose_, time_sec);
            apply_pose_and_upload(&rhi, active_pose);
        }
        u.arm_pose_raise = compute_arm_pose_raise(active_pose);

        if (shader_ctrl_.light_preset == 1) {
            // Neutral Studio (clean white key + cool-neutral fill)
            u.ambient_color = {0.48f, 0.48f, 0.50f};
            u.light_color = {0.95f, 0.95f, 0.96f};
        } else if (shader_ctrl_.light_preset == 2) {
            // Warm Daylight (90s School sunlit outdoor feel)
            u.ambient_color = {0.50f, 0.46f, 0.40f};
            u.light_color = {1.00f, 0.95f, 0.84f};
        } else {
            // Exact v0.1.14.2 Nightclub Bar Lighting Baseline!
            u.ambient_color = {0.42f, 0.34f, 0.56f};
            u.light_color = {0.86f, 0.88f, 1.00f};
        }

        // 1. Subtle studio turntable plinth (rendered in Final/Clay/Wireframe; kept subtle)
        if (shader_ctrl_.show_stage && mesh_stage_.valid()) {
            rhi::SceneUniforms su = u;
            su.debug_view = 0;
            su.glossiness = 0.25f;
            rhi.draw_scene_mesh(mesh_stage_, su, false);
        }

        // 2. Active Character Mesh (100% Real In-Game Shader Path — Zero Virtual Dispatch!)
        if (mesh_char_.valid()) {
            const auto rp = active_entry_->render_path;
            const bool uses_bunny_shader =
                (rp == CharacterRenderPath::StylizedAnimeNPR ||
                 rp == CharacterRenderPath::StylizedUncleNPR);
            if (uses_bunny_shader) {
                const bool is_uncle = (rp == CharacterRenderPath::StylizedUncleNPR);
                const bool use_ng = (effective_face_gen() == 1);
                rhi::TextureHandle ftex = tex_anime_face;
                if (is_uncle) {
                    ftex = tex_uncle_face;
                } else if (active_entry_->face_variant >= 5u) {
                    const std::size_t slot = static_cast<std::size_t>(active_entry_->face_variant - 5u);
                    if (slot < extra_ng_faces.size() && extra_ng_faces[slot].valid()) {
                        ftex = (!use_ng && slot < extra_classic_faces.size() && extra_classic_faces[slot].valid())
                            ? extra_classic_faces[slot]
                            : extra_ng_faces[slot];
                    } else if (tex_succubus_face.valid()) {
                        ftex = tex_succubus_face;
                    }
                } else if (active_entry_->face_variant == 4u && tex_shiden_face.valid()) {
                    ftex = (!use_ng && tex_shiden_classic_face.valid()) ? tex_shiden_classic_face : tex_shiden_face;
                } else if (active_entry_->face_variant == 3u && tex_succubus_face.valid()) {
                    ftex = (!use_ng && tex_succubus_classic_face.valid()) ? tex_succubus_classic_face : tex_succubus_face;
                } else if (active_entry_->face_variant == 2u && tex_face2.valid()) {
                    ftex = tex_face2;
                } else if (active_entry_->face_variant == 1u) {
                    ftex = (use_ng && tex_nextgen_alt_face.valid()) ? tex_nextgen_alt_face
                                                                    : (tex_alt_face.valid() ? tex_alt_face : tex_anime_face);
                } else {
                    ftex = (use_ng && tex_nextgen_face.valid()) ? tex_nextgen_face : tex_anime_face;
                }
                rhi.draw_bunny_mesh(mesh_char_, ftex, tex_face_sdf, u, !is_uncle);
            } else {
                rhi.draw_scene_mesh(mesh_char_, u, false);
            }

            // 3. Crisp WebGL2-Safe GL_LINES Wireframe Edge Overlay in Debug View 3!
            if (shader_ctrl_.debug_view == 3 && mesh_wire_.valid()) {
                const bool anim_wire = uses_bunny_shader && shader_ctrl_.idle_breathing;
                rhi.draw_wireframe_lines(mesh_wire_, u, {0.10f, 0.88f, 0.96f, 0.78f}, anim_wire);
            }
        }

        rhi.end_frame();
    }

    [[nodiscard]] const std::string& roster_json() const {
        cached_roster_json_ = CharacterRegistry::to_roster_json();
        return cached_roster_json_;
    }

    [[nodiscard]] const std::string& stats_json() const {
        const auto& g = geom_;
        const auto& s = shader_ctrl_.shader;
        nlohmann::json j = {
            {"character_id", active_entry_->id},
            {"display_name", active_entry_->display_name},
            {"category", active_entry_->category},
            {"theme_tag", active_entry_->theme_tag},
            {"source_kind", character_mesh_source_name(active_entry_->source_kind)},
            {"supports_geom_sliders", active_entry_->supports_geom_sliders},
            {"supports_sdf_geom", active_entry_->supports_geom_sliders},
            {"supports_npr_shader", active_entry_->supports_npr_shader},
            {"supports_ear_face", active_entry_->supports_ear_face},
            {"vertex_count", vertex_count_},
            {"triangle_count", triangle_count_},
            {"edge_count", edge_count_},
            {"torso_vertex_count", last_bake_stats_.torso_vertex_count},
            {"torso_triangle_count", last_bake_stats_.torso_triangle_count},
            {"chest_subdiv_verts", last_bake_stats_.chest_subdiv_verts},
            {"sdf_evals", last_bake_stats_.sdf_evals},
            {"rebuild_ms", last_rebuild_ms_},
            {"rebuild_count", rebuild_count_},
            {"ear_pose", ear_pose_ == BunnyEarPose::Drooped ? 1 : 0},
            {"face_style", face_style_ == BunnyFaceStyle::LegacyClassic ? 1 : 0},
            {"face_variant_override", face_variant_override_},
            {"effective_face_gen", effective_face_gen()},
            {"holding_drink", holding_drink_},
            {"debug_view", shader_ctrl_.debug_view},
            {"light_azimuth_deg", shader_ctrl_.light_azimuth_deg},
            {"light_elevation_deg", shader_ctrl_.light_elevation_deg},
            {"light_preset", shader_ctrl_.light_preset},
            {"idle_breathing", shader_ctrl_.idle_breathing},
            {"show_stage", shader_ctrl_.show_stage},
            {"camera", {
                {"yaw", camera_.yaw},
                {"pitch", camera_.pitch},
                {"distance", camera_.distance},
                {"target", {camera_.target.x, camera_.target.y, camera_.target.z}},
                {"fov_deg", camera_.fov_deg}
            }},
            {"geom", {
                {"top_anchor_x", g.top_anchor_x},
                {"top_anchor_y", g.top_anchor_y},
                {"top_anchor_z_off", g.top_anchor_z_off},
                {"r_top", g.r_top},
                {"low_full_x", g.low_full_x},
                {"low_full_y", g.low_full_y},
                {"low_full_z_off", g.low_full_z_off},
                {"r_bot", g.r_bot},
                {"lobe_x", g.lobe_x},
                {"lobe_y", g.lobe_y},
                {"lobe_z_off", g.lobe_z_off},
                {"lobe_rx", g.lobe_rx},
                {"lobe_ry", g.lobe_ry},
                {"lobe_rz", g.lobe_rz},
                {"lobe_rot_x", g.lobe_rot_x},
                {"lobe_rot_y", g.lobe_rot_y},
                {"slope_lobe_smin", g.slope_lobe_smin},
                {"cleavage_u_smin", g.cleavage_u_smin},
                {"k_bust_center", g.k_bust_center},
                {"k_bust_lower", g.k_bust_lower},
                {"k_bust_upper", g.k_bust_upper},
                {"center_att_inner", g.center_att_inner},
                {"center_att_outer", g.center_att_outer},
                {"upper_env_y0", g.upper_env_y0},
                {"upper_env_y1", g.upper_env_y1},
                {"gate_center_att_by_y", g.gate_center_att_by_y},
                {"subdiv_r1_ymax", g.subdiv_r1_ymax},
                {"subdiv_r2_ymax", g.subdiv_r2_ymax},
                {"normal_smooth_passes", g.normal_smooth_passes},
                {"normal_smooth_weight", g.normal_smooth_weight},
                {"normal_smooth_center_excl_x0", g.normal_smooth_center_excl_x0},
                {"normal_smooth_center_excl_x1", g.normal_smooth_center_excl_x1},
                {"normal_smooth_include_upper_center", g.normal_smooth_include_upper_center},
                {"height_scale", g.body.height_scale},
                {"head_scale", g.body.head_scale},
                {"neck_length_scale", g.body.neck_length_scale},
                {"neck_y_offset", g.body.neck_y_offset},
                {"shoulder_width_scale", g.body.shoulder_width_scale},
                {"torso_length_scale", g.body.torso_length_scale},
                {"waist_width_scale", g.body.waist_width_scale},
                {"hip_width_scale", g.body.hip_width_scale},
                {"upper_arm_length_scale", g.body.upper_arm_length_scale},
                {"lower_arm_length_scale", g.body.lower_arm_length_scale},
                {"hand_scale", g.body.hand_scale},
                {"finger_length_scale", g.body.finger_length_scale},
                {"thigh_length_scale", g.body.thigh_length_scale},
                {"calf_length_scale", g.body.calf_length_scale},
                {"spine_sway_x", g.body.spine_sway_x},
                {"spine_sway_z", g.body.spine_sway_z},
                {"hip_crease_depth", g.body.hip_crease_depth}
            }},
            {"pose_preset", pose_preset_id_},
            {"pose_idle_anim", pose_idle_anim_},
            {"pose", pose_params_to_json(pose_)},
            {"custom_schema", CharacterRegistry::custom_schema_json(*active_entry_)},
            {"custom", build_active_custom_values_json()},
            {"compression_schema", CharacterRegistry::compression_schema_json(*active_entry_)},
            {"compression", build_active_compression_values_json()},
            {"geom_defaults", {
                {"spine_sway_x", active_entry_->default_geom.body.spine_sway_x},
                {"spine_sway_z", active_entry_->default_geom.body.spine_sway_z},
                {"lobe_rx", active_entry_->default_geom.lobe_rx},
                {"lobe_ry", active_entry_->default_geom.lobe_ry},
                {"lobe_rz", active_entry_->default_geom.lobe_rz}
            }},
            {"shader_defaults", {
                {"cleavage_y_hi0", active_entry_->default_shader.cleavage_y_hi0},
                {"cleavage_y_hi1", active_entry_->default_shader.cleavage_y_hi1},
                {"cleavage_line_opacity", active_entry_->default_shader.cleavage_line_opacity},
                {"cleavage_line_y_lo", active_entry_->default_shader.cleavage_line_y_lo},
                {"cleavage_line_y_hi", active_entry_->default_shader.cleavage_line_y_hi}
            }},
            {"shader", {
                {"skin_cel_lo", s.skin_cel_lo},
                {"skin_cel_hi", s.skin_cel_hi},
                {"skin_cel_dark", s.skin_cel_dark},
                {"cleavage_y_lo0", s.cleavage_y_lo0},
                {"cleavage_y_lo1", s.cleavage_y_lo1},
                {"cleavage_y_hi0", s.cleavage_y_hi0},
                {"cleavage_y_hi1", s.cleavage_y_hi1},
                {"cleavage_x_inner", s.cleavage_x_inner},
                {"cleavage_x_outer", s.cleavage_x_outer},
                {"cleavage_ao_strength", s.cleavage_ao_strength},
                {"cleavage_line_enabled", s.cleavage_line_enabled},
                {"cleavage_line_darkness", s.cleavage_line_darkness},
                {"cleavage_line_opacity", s.cleavage_line_opacity},
                {"cleavage_line_width", s.cleavage_line_width},
                {"cleavage_line_feather", s.cleavage_line_feather},
                {"cleavage_line_y_lo", s.cleavage_line_y_lo},
                {"cleavage_line_y_hi", s.cleavage_line_y_hi},
                {"armpit_line_enabled", s.armpit_line_enabled},
                {"armpit_line_darkness", s.armpit_line_darkness},
                {"armpit_line_opacity", s.armpit_line_opacity},
                {"armpit_line_width", s.armpit_line_width},
                {"armpit_line_feather", s.armpit_line_feather},
                {"upper_chest_normal_blend", s.upper_chest_normal_blend},
                {"outline_width_mm", s.outline_width_mm},
                {"outline_mask_front_chest", s.outline_mask_front_chest}
            }}
        };
        cached_stats_json_ = j.dump();
        return cached_stats_json_;
    }

    [[nodiscard]] StudioCamera& camera() noexcept { return camera_; }
    [[nodiscard]] const StudioCamera& camera() const noexcept { return camera_; }
    [[nodiscard]] const bunny_sdf::CharacterGeomParams& geom_params() const noexcept { return geom_; }
    [[nodiscard]] const CharacterPoseParams& pose_params() const noexcept { return pose_; }
    [[nodiscard]] const MeshData& posed_mesh() const noexcept { return posed_mesh_; }
    [[nodiscard]] const MeshData& cached_base_body() const noexcept { return cached_base_body_; }
    [[nodiscard]] const bunny_sdf::CharacterGeomParams& active_geom() const noexcept { return geom_; }
    [[nodiscard]] const StudioShaderControlState& shader_ctrl() const noexcept { return shader_ctrl_; }
    [[nodiscard]] const StudioCharacterEntry& active_entry() const noexcept { return *active_entry_; }
    [[nodiscard]] uint32_t vertex_count() const noexcept { return vertex_count_; }
    [[nodiscard]] uint32_t triangle_count() const noexcept { return triangle_count_; }
    [[nodiscard]] uint32_t edge_count() const noexcept { return edge_count_; }
    [[nodiscard]] uint32_t rebuild_count() const noexcept { return rebuild_count_; }

    [[nodiscard]] std::span<const CharacterCustomParamValue> active_custom_params() const noexcept {
        return active_custom_values_;
    }

private:
    std::vector<float>& ensure_store_for(const CharacterSpec& spec) {
        const std::string key(spec.id);
        auto& vec = custom_store_[key];
        if (vec.size() != spec.custom_params.size()) {
            vec.resize(spec.custom_params.size());
            for (std::size_t i = 0; i < spec.custom_params.size(); ++i) {
                vec[i] = spec.custom_params[i].default_val;
            }
        }
        return vec;
    }

    void sync_active_custom_values() {
        const auto& vals = ensure_store_for(*active_entry_);
        active_custom_values_.resize(active_entry_->custom_params.size());
        for (std::size_t i = 0; i < active_entry_->custom_params.size(); ++i) {
            active_custom_values_[i] = {active_entry_->custom_params[i].key, vals[i]};
        }
    }

    [[nodiscard]] nlohmann::json build_active_custom_values_json() const {
        nlohmann::json obj = nlohmann::json::object();
        const auto it = custom_store_.find(std::string(active_entry_->id));
        for (std::size_t i = 0; i < active_entry_->custom_params.size(); ++i) {
            const auto& def = active_entry_->custom_params[i];
            const float v = (it != custom_store_.end() && i < it->second.size())
                ? it->second[i]
                : def.default_val;
            if (def.kind == CharacterParamKind::Bool) {
                obj[std::string(def.key)] = (v >= 0.5f);
            } else if (def.kind == CharacterParamKind::Int) {
                obj[std::string(def.key)] = static_cast<int>(std::round(v));
            } else {
                obj[std::string(def.key)] = v;
            }
        }
        return obj;
    }

    struct CompressionBandState {
        bool enabled{true};
        float tightness{1.0f};
        skin_comp::SquishSide side{skin_comp::SquishSide::Both};
        float half_band_w_scale{1.0f};
        float bulge_span_scale{1.0f};
    };
    struct CompressionStoreEntry {
        bool enabled{true};
        float global_strength{1.0f};
        std::vector<CompressionBandState> bands;
    };

    CompressionStoreEntry& ensure_compression_store_for(const CharacterSpec& spec) {
        const std::string key(spec.id);
        auto& entry = compression_store_[key];
        if (entry.bands.size() != spec.compression_bands.size()) {
            entry.enabled = true;
            entry.global_strength = 1.0f;
            entry.bands.resize(spec.compression_bands.size());
            for (std::size_t i = 0; i < spec.compression_bands.size(); ++i) {
                entry.bands[i].enabled = spec.compression_bands[i].default_enabled;
                entry.bands[i].tightness = spec.compression_bands[i].default_tightness;
                entry.bands[i].side = spec.compression_bands[i].default_side;
                entry.bands[i].half_band_w_scale = 1.0f;
                entry.bands[i].bulge_span_scale = 1.0f;
            }
        }
        return entry;
    }

    void sync_active_compression_values() {
        const auto& cs = ensure_compression_store_for(*active_entry_);
        active_compression_enabled_ = cs.enabled;
        active_compression_global_ = cs.global_strength;
        active_compression_overrides_.resize(active_entry_->compression_bands.size());
        for (std::size_t i = 0; i < active_entry_->compression_bands.size(); ++i) {
            active_compression_overrides_[i] = {
                active_entry_->compression_bands[i].key,
                cs.bands[i].enabled,
                cs.bands[i].tightness,
                cs.bands[i].side,
                true,
                cs.bands[i].half_band_w_scale,
                cs.bands[i].bulge_span_scale
            };
        }
    }

    [[nodiscard]] nlohmann::json build_active_compression_values_json() const {
        nlohmann::json bands_obj = nlohmann::json::object();
        const auto it = compression_store_.find(std::string(active_entry_->id));
        const bool master_on = (it != compression_store_.end()) ? it->second.enabled : true;
        const float g_str = (it != compression_store_.end()) ? it->second.global_strength : 1.0f;
        for (std::size_t i = 0; i < active_entry_->compression_bands.size(); ++i) {
            const auto& def = active_entry_->compression_bands[i];
            const bool has_it = (it != compression_store_.end() && i < it->second.bands.size());
            const bool en = has_it ? it->second.bands[i].enabled : def.default_enabled;
            const float ti = has_it ? it->second.bands[i].tightness : def.default_tightness;
            const auto sd = has_it ? it->second.bands[i].side : def.default_side;
            const float ws = has_it ? it->second.bands[i].half_band_w_scale : 1.0f;
            const float bs = has_it ? it->second.bands[i].bulge_span_scale : 1.0f;
            bands_obj[std::string(def.key)] = {
                {"enabled", en},
                {"tightness", ti},
                {"side", skin_comp::squish_side_name(sd)},
                {"half_band_w_scale", ws},
                {"bulge_span_scale", bs}
            };
        }
        return {{"enabled", master_on}, {"global_strength", g_str}, {"bands", bands_obj}};
    }

    void rebuild_active_character(rhi::IRenderBackend* rhi, bool force_sdf, double /*start_ms*/, double /*end_ms*/) {
        sync_active_custom_values();
        sync_active_compression_values();
        CharacterBuildContext ctx{};
        ctx.geom = &geom_;
        ctx.ear_pose = ear_pose_;
        ctx.face_style = face_style_;
        ctx.face_variant_override = static_cast<int8_t>(face_variant_override_);
        ctx.holding_drink = holding_drink_;
        ctx.custom_params = active_custom_values_;
        ctx.compression.enabled = active_compression_enabled_;
        ctx.compression.global_strength = active_compression_global_;
        ctx.compression.overrides = active_compression_overrides_;
        ctx.compression_bands = active_entry_->compression_bands;

        if (active_entry_->supports_geom_sliders) {
            if (!has_cached_base_body_ || force_sdf || !(cached_base_geom_ == geom_)) {
                last_bake_stats_ = bunny_sdf::BakeStats{};
                cached_base_body_ = bunny_sdf::bake_body_surface_nets(&last_bake_stats_, geom_);
                cached_base_geom_ = geom_;
                has_cached_base_body_ = true;
            }
            ctx.cached_sdf_base = &cached_base_body_;
        } else {
            last_bake_stats_ = bunny_sdf::BakeStats{};
            ctx.out_bake_stats = &last_bake_stats_;
        }

        rest_mesh_ = CharacterRegistry::build_mesh(*active_entry_, ctx);
        skin_cache_.build(rest_mesh_, active_entry_->supports_geom_sliders ? geom_ : active_entry_->default_geom);

        rest_wire_indices_ = build_wireframe_edge_indices(rest_mesh_);
        vertex_count_ = static_cast<uint32_t>(rest_mesh_.vertices.size());
        triangle_count_ = static_cast<uint32_t>(rest_mesh_.indices.size() / 3u);
        edge_count_ = static_cast<uint32_t>(rest_wire_indices_.size() / 2u);
        ++rebuild_count_;
        has_mesh_ = true;

        apply_pose_and_upload(rhi, pose_);
    }

    void apply_pose_and_upload(rhi::IRenderBackend* rhi, const CharacterPoseParams& p) {
        if (p.is_identity()) {
            posed_mesh_ = rest_mesh_;
        } else {
            apply_humanoid_pose(rest_mesh_, skin_cache_, p, posed_mesh_);
        }
        if (rhi) {
            if (mesh_char_.valid()) {
                rhi->replace_static_mesh(mesh_char_, posed_mesh_.vertices, posed_mesh_.indices);
            } else {
                mesh_char_ = rhi->create_static_mesh(posed_mesh_.vertices, posed_mesh_.indices);
            }
            if (mesh_wire_.valid()) {
                rhi->replace_static_mesh(mesh_wire_, posed_mesh_.vertices, rest_wire_indices_);
            } else {
                mesh_wire_ = rhi->create_static_mesh(posed_mesh_.vertices, rest_wire_indices_);
            }
        }
    }

    bool initialized_{false};
    bool has_mesh_{false};
    const StudioCharacterEntry* active_entry_{&kStudioCharacterRoster[0]};
    StudioCamera camera_{};
    bunny_sdf::CharacterGeomParams geom_{};
    CharacterPoseParams pose_{};
    int pose_preset_id_{0};
    bool pose_idle_anim_{false};
    StudioShaderControlState shader_ctrl_{};
    BunnyEarPose ear_pose_{BunnyEarPose::Upright};
    BunnyFaceStyle face_style_{BunnyFaceStyle::ProceduralAnime};
    int face_variant_override_{-1};
    bool holding_drink_{true};

    bool has_cached_base_body_{false};
    bunny_sdf::CharacterGeomParams cached_base_geom_{};
    MeshData cached_base_body_{};
    MeshData rest_mesh_{};
    MeshData posed_mesh_{};
    std::vector<uint32_t> rest_wire_indices_{};
    HumanoidSkinCache skin_cache_{};
    bunny_sdf::BakeStats last_bake_stats_{};
    uint32_t vertex_count_{0};
    uint32_t triangle_count_{0};
    uint32_t edge_count_{0};
    uint32_t rebuild_count_{0};
    double last_rebuild_ms_{0.0};

    rhi::MeshHandle mesh_stage_{};
    rhi::MeshHandle mesh_char_{};
    rhi::MeshHandle mesh_wire_{};
    std::unordered_map<std::string, std::vector<float>> custom_store_{};
    std::vector<CharacterCustomParamValue> active_custom_values_{};
    std::unordered_map<std::string, CompressionStoreEntry> compression_store_{};
    bool active_compression_enabled_{true};
    float active_compression_global_{1.0f};
    std::vector<skin_comp::CompressionBandOverride> active_compression_overrides_{};
    mutable std::string cached_roster_json_;
    mutable std::string cached_stats_json_;
};

} // namespace gp::app
