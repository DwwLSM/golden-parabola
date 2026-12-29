#pragma once
// =============================================================================
// src/core/urban_circuit.hpp — 5th Venue "Urban Circuit" (NTE / 异环-Inspired
//   Outdoor City), Drivable Arcade Race Car Physics, Progressive Anomaly Curve,
//   7 Hidden Seven Deadly Sins Clues & Exit 8 Dawn Ascension State Machine
// =============================================================================
// 1. State Invariants:
//    - 100% pure headless C++23 POD simulation (ZERO SDL/GL/audio deps).
//    - All geometry, road bounds, clue coordinates, Succubus sightlines, and
//      car physics live strictly in FloorPlanSpec::door_pose's outward local
//      frame (door at z = 0, interior z < 0, outdoor city z >= 0.06), ensuring
//      seamless mounting across ALL 9 restroom floor plans!
//    - Fresh runs (`0` clues, `0` sin actions, `0` completed rounds) yield
//      EXACT `anomaly_level == 0.0f` — zero uncanny filters or anomalies.
// 2. Ownership & Boundaries:
//    - Included by `exterior_venue.hpp` / `game_session.hpp` and shared with
//      `src/app/urban_circuit/urban_circuit_builder.cpp` as single source of truth.
// =============================================================================

#include "compat.hpp"
#include "math.hpp"
#include "prng.hpp"
#include "save_system.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace gp {

inline constexpr std::size_t kUrbanClueCount = 7u;

enum class UrbanSinKind : uint8_t {
    Gluttony = 0,
    Greed,
    Pride,
    Wrath,
    Sloth,
    Envy,
    Lust
};

struct UrbanClueSpec {
    UrbanSinKind sin{UrbanSinKind::Gluttony};
    const char* id{""};
    const char* title_key{""};
    const char* desc_key{""};
    const char* inscription_key{""};
    const char* discover_banter_key{""};
    const char* hover_key{""};
    Vec3 local_pos{};       // Position in FloorPlanSpec::door_pose local frame
    float inspect_radius{3.4f};
};

// Canonical 7 Seven Deadly Sins Hidden Environmental Clues across Urban Circuit
inline constexpr std::array<UrbanClueSpec, kUrbanClueCount> kUrbanClues = {{
    {
        UrbanSinKind::Gluttony,
        "sin_gluttony",
        "urban.clue.gluttony.title",
        "urban.clue.gluttony.desc",
        "urban.clue.gluttony.inscription",
        "banter.urban.clue.gluttony",
        "hover.urban.clue.gluttony",
        {-3.40f, 0.90f, 34.80f},
        3.6f
    },
    {
        UrbanSinKind::Greed,
        "sin_greed",
        "urban.clue.greed.title",
        "urban.clue.greed.desc",
        "urban.clue.greed.inscription",
        "banter.urban.clue.greed",
        "hover.urban.clue.greed",
        {17.80f, 0.70f, 50.50f},
        4.0f
    },
    {
        UrbanSinKind::Pride,
        "sin_pride",
        "urban.clue.pride.title",
        "urban.clue.pride.desc",
        "urban.clue.pride.inscription",
        "banter.urban.clue.pride",
        "hover.urban.clue.pride",
        {-17.80f, 1.25f, 50.50f},
        3.8f
    },
    {
        UrbanSinKind::Wrath,
        "sin_wrath",
        "urban.clue.wrath.title",
        "urban.clue.wrath.desc",
        "urban.clue.wrath.inscription",
        "banter.urban.clue.wrath",
        "hover.urban.clue.wrath",
        {46.80f, 1.80f, 23.80f},
        4.4f
    },
    {
        UrbanSinKind::Sloth,
        "sin_sloth",
        "urban.clue.sloth.title",
        "urban.clue.sloth.desc",
        "urban.clue.sloth.inscription",
        "banter.urban.clue.sloth",
        "hover.urban.clue.sloth",
        {-47.60f, 1.15f, 64.00f},
        4.2f
    },
    {
        UrbanSinKind::Envy,
        "sin_envy",
        "urban.clue.envy.title",
        "urban.clue.envy.desc",
        "urban.clue.envy.inscription",
        "banter.urban.clue.envy",
        "hover.urban.clue.envy",
        {47.20f, 1.25f, 66.00f},
        4.0f
    },
    {
        UrbanSinKind::Lust,
        "sin_lust",
        "urban.clue.lust.title",
        "urban.clue.lust.desc",
        "urban.clue.lust.inscription",
        "banter.urban.clue.lust",
        "hover.urban.clue.lust",
        {-12.00f, 5.40f, 15.50f},
        3.8f
    }
}};

// Key Urban Circuit Landmarks & Sightlines (in door_pose local coordinates)
namespace urban_layout {
inline constexpr Vec3 kCornerRestroomPos{27.60f, 0.0f, 73.80f};
inline constexpr Vec3 kExit8RampStart{0.0f, 0.0f, 92.50f};
inline constexpr Vec3 kExit8RampEnd{0.0f, 4.20f, 114.00f};
inline constexpr float kExit8TriggerZ = 103.50f;
inline constexpr Vec3 kCarSpawnPos{4.40f, 0.0f, 12.20f};
inline constexpr float kCarSpawnYaw = kHalfPi; // Faces +X down South Avenue!

struct SpeedBumpSpec {
    float cx{0.0f};
    float cz{0.0f};
    float half_x{1.0f};
    float half_z{1.0f};
};

inline constexpr std::array<SpeedBumpSpec, 4> kSpeedBumps = {{
    {-16.0f, 15.5f, 0.65f, 6.2f},  // South Avenue West
    { 39.0f, 50.5f, 6.2f,  0.65f}, // East Boulevard Mid
    { 16.0f, 85.5f, 0.65f, 6.2f},  // North Crosstown East
    {-39.0f, 50.5f, 6.2f,  0.65f}  // West Promenade Mid
}};

struct SuccubusSpotSpec {
    Vec3 local_pos{};
    float yaw{kPi};
};

// Stage 2+ Lilith Urban Anomaly sightline perches
inline constexpr std::array<SuccubusSpotSpec, 3> kSuccubusSpots = {{
    {{  0.00f, 4.40f,  15.50f}, kPi},       // Pedestrian Overpass overlooking South Avenue
    {{-46.20f, 0.00f,  36.00f}, kHalfPi},   // 24H Convenience Store corner
    {{  5.20f, 2.05f, 102.20f}, kPi}        // Exit 8 Overpass Ramp fog edge
}};

[[nodiscard]] constexpr float sample_exit8_ramp_y(float lx, float lz) noexcept {
    if (lz <= 92.5f || lx < -8.0f || lx > 8.0f) return 0.0f;
    const float t = clamp_val((lz - 92.5f) / (114.0f - 92.5f), 0.0f, 1.0f);
    return t * 4.20f;
}
} // namespace urban_layout

// =============================================================================
// Progressive Anomaly Escalation Curve (`anomaly_level: 0.0 -> 1.0`)
//   - Fresh playthrough (0 clues, 0 sin actions, 0 completed rounds): EXACT 0.0!
//   - Smooth climb across clues (+0.115 each), cumulative runs & sin actions.
// =============================================================================
[[nodiscard]] inline float compute_natural_anomaly_level(const SaveData& save) noexcept {
    const std::size_t clues = save.discovered_urban_clue_ids.size();
    const uint32_t sins = save.urban_sin_actions;
    const uint32_t runs = save.total_rounds_completed;
    if (clues == 0u && sins == 0u && runs == 0u) {
        return 0.0f; // Guaranteed 100% pure comedy baseline on fresh playthrough!
    }
    const float clue_term = static_cast<float>(clues) * 0.115f; // 7 clues -> 0.805 (Stage 3!)
    const float run_term  = (runs >= 2u) ? clamp_val(static_cast<float>(runs - 1u) * 0.032f, 0.0f, 0.16f) : 0.0f;
    const float sin_term  = clamp_val(static_cast<float>(sins) * 0.025f, 0.0f, 0.15f);
    return clamp_val(clue_term + run_term + sin_term, 0.0f, 1.0f);
}

[[nodiscard]] constexpr int anomaly_stage_from_level(float lvl) noexcept {
    if (lvl < 0.25f) return 0; // Pure normal comedy
    if (lvl < 0.50f) return 1; // Subtle uncanny (IM anomaly windows, sign flicker, radio static)
    if (lvl < 0.80f) return 2; // 3D-to-2D NPR shift, ink edges, chromatic aberration, Succubus cameos
    return 3;                  // Peak loop -> Exit 8 mist & Ascension threshold
}

[[nodiscard]] inline float compute_anomaly_zone_proximity(Vec3 door_local_pos, float anomaly_level) noexcept {
    if (anomaly_level < 0.25f) return 0.0f;
    float best = 0.0f;
    for (const auto& c : kUrbanClues) {
        const float d = distance(door_local_pos, c.local_pos);
        const float p = 1.0f - clamp_val((d - 2.5f) / 11.0f, 0.0f, 1.0f);
        if (p > best) best = p;
    }
    // Exit 8 mist ramp proximity
    if (door_local_pos.z > 82.0f && std::fabs(door_local_pos.x) < 16.0f) {
        const float ep = clamp_val((door_local_pos.z - 82.0f) / 22.0f, 0.0f, 1.0f);
        if (ep > best) best = ep;
    }
    return best * clamp_val((anomaly_level - 0.20f) / 0.55f, 0.0f, 1.0f);
}

// =============================================================================
// 120 Hz Deterministic Arcade Race Car Physics (Zero Heap Allocations!)
// =============================================================================
struct VehicleStepEvents {
    bool hit_speed_bump{false};
    bool hit_exit8_barrier{false};
    bool entered_exit8_ascension{false};
    bool emit_drift_particles{false};
    float bladder_pressure_bump{0.0f};
    float camera_shake{0.0f};
};

struct ArcadeRaceCar {
    bool present{false};
    Vec3 local_pos{urban_layout::kCarSpawnPos};
    float yaw{urban_layout::kCarSpawnYaw}; // Forward dir = (sin(yaw), 0, cos(yaw))
    float speed{0.0f};                     // Signed forward speed m/s [-9.5 .. 27.5]
    float lateral_vel{0.0f};               // Controlled drift slip speed m/s
    float steer_angle{0.0f};               // Front wheel steering angle rad [-0.52 .. 0.52]
    float wheel_spin{0.0f};                // Accumulated wheel rotation rad
    float body_roll{0.0f};                 // Spring-damped lateral roll rad
    float body_pitch{0.0f};                // Spring-damped longitudinal pitch rad
    float pitch_vel{0.0f};
    float drift_intensity{0.0f};           // [0..1] drives tire screech & skid particles
    float rpm_norm{0.0f};                  // [0..1] drives miniaudio engine pitch
    bool braking{false};
    bool headlights_on{true};
    float speed_bump_cooldown{0.0f};
    float barrier_cooldown{0.0f};

    void reset_to_spawn() noexcept {
        present = true;
        local_pos = urban_layout::kCarSpawnPos;
        yaw = urban_layout::kCarSpawnYaw;
        speed = 0.0f;
        lateral_vel = 0.0f;
        steer_angle = 0.0f;
        body_roll = 0.0f;
        body_pitch = 0.0f;
        pitch_vel = 0.0f;
        drift_intensity = 0.0f;
        rpm_norm = 0.08f;
        braking = false;
        headlights_on = true;
        speed_bump_cooldown = 0.0f;
        barrier_cooldown = 0.0f;
    }

    // `R` quick unstuck / upright reset onto nearest clear dual-lane avenue centerline!
    void reset_upright() noexcept {
        const float x = local_pos.x;
        const float z = local_pos.z;
        // Pick nearest of the 4 avenue centerlines (South z=15.5, North z=85.5, East x=39, West x=-39)
        const float d_south = std::fabs(z - 15.5f);
        const float d_north = std::fabs(z - 85.5f);
        const float d_east  = std::fabs(x - 39.0f);
        const float d_west  = std::fabs(x + 39.0f);
        const float m = std::fmin(std::fmin(d_south, d_north), std::fmin(d_east, d_west));
        if (m == d_south) {
            local_pos = {clamp_val(x, -40.0f, 40.0f), 0.0f, 15.5f};
            yaw = kHalfPi;
        } else if (m == d_north) {
            local_pos = {clamp_val(x, -40.0f, 40.0f), 0.0f, 85.5f};
            yaw = -kHalfPi;
        } else if (m == d_east) {
            local_pos = {39.0f, 0.0f, clamp_val(z, 15.5f, 85.5f)};
            yaw = 0.0f;
        } else {
            local_pos = {-39.0f, 0.0f, clamp_val(z, 15.5f, 85.5f)};
            yaw = kPi;
        }
        speed = 0.0f;
        lateral_vel = 0.0f;
        body_roll = 0.0f;
        body_pitch = 0.0f;
        pitch_vel = 0.0f;
        drift_intensity = 0.0f;
    }

    [[nodiscard]] Vec3 forward_dir() const noexcept {
        return {std::sin(yaw), 0.0f, std::cos(yaw)};
    }

    [[nodiscard]] Vec3 right_dir() const noexcept {
        // Right side of car when facing forward (sin(yaw), 0, cos(yaw))
        return {-std::cos(yaw), 0.0f, std::sin(yaw)};
    }

    [[nodiscard]] Vec3 driver_door_local_pos() const noexcept {
        // Left-side driver door offset 1.45 m clear of chassis
        const Vec3 left = right_dir() * -1.0f;
        Vec3 p = local_pos + left * 1.65f;
        p.x = clamp_val(p.x, -46.8f, 46.8f);
        p.z = clamp_val(p.z, 2.2f, 108.0f);
        // Never spawn driver inside the solid inner central city block!
        if (p.x > -29.0f && p.x < 29.0f && p.z > 25.2f && p.z < 75.8f) {
            p = local_pos + right_dir() * 1.65f;
        }
        p.y = urban_layout::sample_exit8_ramp_y(p.x, p.z);
        return p;
    }

    [[nodiscard]] bool is_drivable_point(float x, float z) const noexcept {
        // Exit 8 elevated ramp corridor
        if (z >= 91.5f && z <= 113.5f && std::fabs(x) <= 6.2f) return true;
        // Entry plaza curb apron (let player pull up right beside the corner restroom!)
        if (z >= 5.2f && z <= 10.0f && std::fabs(x) <= 9.5f) return true;
        // Outer perimeter bounds of the 4-avenue city circuit
        if (x < -44.6f || x > 44.6f || z < 8.8f || z > 91.6f) return false;
        // Solid central city block (cars stay on avenues; alleys are pedestrian-only!)
        if (x > -31.0f && x < 31.0f && z > 23.6f && z < 77.4f) return false;
        return true;
    }

    void step(
        float dt,
        float throttle_in, // [-1, +1] W/S
        float steer_in,    // [-1, +1] A=-1 (left), D=+1 (right)
        bool handbrake,
        bool exit8_unlocked,
        VehicleStepEvents& ev) noexcept
    {
        if (!present) return;
        if (speed_bump_cooldown > 0.0f) speed_bump_cooldown = std::fmax(0.0f, speed_bump_cooldown - dt);
        if (barrier_cooldown > 0.0f) barrier_cooldown = std::fmax(0.0f, barrier_cooldown - dt);

        const float prev_speed = speed;
        const float thr = clamp_val(throttle_in, -1.0f, 1.0f);
        const float str = clamp_val(steer_in, -1.0f, 1.0f);

        // Smooth front-wheel steering visual
        const float target_steer = -str * 0.48f; // In right-handed XZ with fwd=(sin,0,cos), positive yaw turns left (+X->+Z)
        steer_angle = lerp_f(steer_angle, target_steer, clamp_val(dt * 12.0f, 0.0f, 1.0f));

        // Longitudinal arcade acceleration, braking, handbrake & drag
        braking = false;
        if (thr > 0.05f) {
            if (speed < -0.5f) {
                speed += 28.0f * dt;
                braking = true;
            } else {
                const float accel = handbrake ? 9.0f : 18.5f;
                speed += thr * accel * dt;
            }
        } else if (thr < -0.05f) {
            if (speed > 0.8f) {
                speed -= 30.0f * dt;
                braking = true;
            } else {
                speed += thr * 11.5f * dt;
                braking = true;
            }
        } else {
            // Natural rolling resistance
            const float drag = (std::fabs(speed) > 0.2f) ? (3.8f + 0.018f * speed * speed) : 8.0f;
            if (speed > 0.0f) speed = std::fmax(0.0f, speed - drag * dt);
            else if (speed < 0.0f) speed = std::fmin(0.0f, speed + drag * dt);
        }
        if (handbrake) {
            braking = true;
            const float hb_drag = 7.5f * dt;
            if (speed > 0.0f) speed = std::fmax(0.0f, speed - hb_drag);
            else if (speed < 0.0f) speed = std::fmin(0.0f, speed + hb_drag);
        }
        speed = clamp_val(speed, -9.5f, 27.5f);

        // Steering & handbrake drift dynamics
        const float abs_v = std::fabs(speed);
        const float speed_factor = clamp_val(abs_v / 6.0f, 0.0f, 1.0f) * lerp_f(1.0f, 0.62f, clamp_val(abs_v / 27.5f, 0.0f, 1.0f));
        const float dir_sign = (speed >= -0.05f) ? 1.0f : -1.0f;
        const float yaw_rate = -str * dir_sign * (handbrake ? 2.85f : 2.15f) * speed_factor;
        yaw += yaw_rate * dt;

        // Lateral slip velocity (controlled arcade powerslide!)
        if (handbrake && abs_v > 6.0f && std::fabs(str) > 0.12f) {
            lateral_vel = lerp_f(lateral_vel, -str * abs_v * 0.36f, clamp_val(dt * 4.5f, 0.0f, 1.0f));
        } else {
            lateral_vel = lerp_f(lateral_vel, 0.0f, clamp_val(dt * 8.5f, 0.0f, 1.0f));
        }
        const float drift_raw = (abs_v > 6.5f)
            ? clamp_val((std::fabs(lateral_vel) / 4.2f) + (handbrake && std::fabs(str) > 0.18f ? 0.45f : 0.0f), 0.0f, 1.0f)
            : 0.0f;
        drift_intensity = lerp_f(drift_intensity, drift_raw, clamp_val(dt * 10.0f, 0.0f, 1.0f));

        // Integrate position with glancing axis-separated collision against city blocks & perimeter
        const Vec3 fwd = forward_dir();
        const Vec3 rgt = right_dir();
        const Vec3 vel = fwd * speed + rgt * lateral_vel;
        const float nx = local_pos.x + vel.x * dt;
        const float nz = local_pos.z + vel.z * dt;

        if (is_drivable_point(nx, nz)) {
            local_pos.x = nx;
            local_pos.z = nz;
        } else if (is_drivable_point(nx, local_pos.z)) {
            local_pos.x = nx;
            speed *= 0.84f;
            ev.camera_shake = std::fmax(ev.camera_shake, clamp_val(abs_v * 0.014f, 0.0f, 0.25f));
        } else if (is_drivable_point(local_pos.x, nz)) {
            local_pos.z = nz;
            speed *= 0.84f;
            ev.camera_shake = std::fmax(ev.camera_shake, clamp_val(abs_v * 0.014f, 0.0f, 0.25f));
        } else {
            speed *= -0.25f;
            lateral_vel = 0.0f;
            ev.camera_shake = std::fmax(ev.camera_shake, 0.28f);
        }

        // Smooth Exit 8 ramp elevation & barrier/Ascension trigger!
        local_pos.y = urban_layout::sample_exit8_ramp_y(local_pos.x, local_pos.z);
        if (local_pos.z >= urban_layout::kExit8TriggerZ && std::fabs(local_pos.x) <= 7.5f) {
            if (exit8_unlocked) {
                ev.entered_exit8_ascension = true;
            } else {
                // Fog barrier gently rebounds vehicle before 7/7 clues are gathered
                local_pos.z = urban_layout::kExit8TriggerZ - 0.8f;
                speed = std::fmin(speed, -3.5f);
                if (barrier_cooldown <= 0.0f) {
                    ev.hit_exit8_barrier = true;
                    barrier_cooldown = 1.6f;
                }
            }
        }

        // Speed bump detection -> suspension jolt, camera shake & mild bladder bump!
        if (speed_bump_cooldown <= 0.0f && abs_v > 3.0f) {
            for (const auto& sb : urban_layout::kSpeedBumps) {
                if (std::fabs(local_pos.x - sb.cx) <= sb.half_x + 0.9f &&
                    std::fabs(local_pos.z - sb.cz) <= sb.half_z + 0.9f) {
                    ev.hit_speed_bump = true;
                    const float j = clamp_val(abs_v / 18.0f, 0.25f, 1.0f);
                    pitch_vel += 1.65f * j;
                    ev.camera_shake = std::fmax(ev.camera_shake, 0.30f * j);
                    ev.bladder_pressure_bump += 0.015f * j;
                    speed_bump_cooldown = 0.90f;
                    break;
                }
            }
        }

        // Hard braking & sustained drifting add lively shake + mild bladder pressure!
        const float decel = (prev_speed - speed) / std::fmax(dt, 1e-4f);
        if (decel > 14.0f && abs_v > 4.0f) {
            ev.camera_shake = std::fmax(ev.camera_shake, 0.14f);
            ev.bladder_pressure_bump += 0.012f * dt;
        }
        if (drift_intensity > 0.30f) {
            ev.emit_drift_particles = true;
            ev.camera_shake = std::fmax(ev.camera_shake, 0.10f * drift_intensity);
            ev.bladder_pressure_bump += 0.008f * drift_intensity * dt;
        }

        // Chassis body roll/pitch spring dynamics + wheel spin + engine RPM
        const float target_roll = clamp_val(yaw_rate * (abs_v / 22.0f) * 0.065f, -0.10f, 0.10f);
        body_roll = lerp_f(body_roll, target_roll, clamp_val(dt * 9.0f, 0.0f, 1.0f));
        const float accel_now = (speed - prev_speed) / std::fmax(dt, 1e-4f);
        const float target_pitch = clamp_val(-accel_now * 0.0032f, -0.08f, 0.08f);
        pitch_vel += ((target_pitch - body_pitch) * 65.0f - pitch_vel * 8.5f) * dt;
        body_pitch = clamp_val(body_pitch + pitch_vel * dt, -0.14f, 0.14f);

        wheel_spin += (speed / 0.34f) * dt;
        const float gear_rpm = std::fmod(abs_v * 0.135f, 0.72f);
        const float target_rpm = clamp_val(0.10f + (abs_v / 27.5f) * 0.55f + gear_rpm * 0.35f + (thr > 0.1f ? 0.12f : 0.0f), 0.08f, 1.0f);
        rpm_norm = lerp_f(rpm_norm, target_rpm, clamp_val(dt * 10.0f, 0.0f, 1.0f));
    }
};

} // namespace gp
