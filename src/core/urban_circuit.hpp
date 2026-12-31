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
inline constexpr std::size_t kUrbanShopCount = 8u;

enum class Npr2dOverrideMode : uint8_t {
    Auto = 0,
    Force2D = 1,
    Force3D = 2
};

enum class HauntOverrideMode : uint8_t {
    Auto = 0,
    ForceAll = 1,
    ForceNone = 2
};

[[nodiscard]] constexpr const char* haunt_override_id(HauntOverrideMode m) noexcept {
    switch (m) {
        case HauntOverrideMode::ForceAll:  return "all";
        case HauntOverrideMode::ForceNone: return "none";
        case HauntOverrideMode::Auto:
        default:                           return "auto";
    }
}

[[nodiscard]] constexpr const char* npr2d_override_id(Npr2dOverrideMode m) noexcept {
    switch (m) {
        case Npr2dOverrideMode::Force2D: return "force_2d";
        case Npr2dOverrideMode::Force3D: return "force_3d";
        case Npr2dOverrideMode::Auto:
        default:                         return "auto";
    }
}

// =============================================================================
// Probabilistic 2D-ization Controller (Option A Per-Round Roll + Option B
//   Intermittent In-Round Reality-Slip Episodes)
//   - Decouples macro progression `anomaly_level` from live 2D blend `npr_2d_mix`.
//   - At anomaly_level < 0.20 (including fresh 0.0): exact 0% chance & mix = 0.0.
//   - Option A caps round-level 2D activation at 80% even at anomaly_level = 1.0.
//   - Option B triggers smooth fade-in (~0.45s) / hold (3.5..8.0s) / fade-out
//     (~0.65s) episodes (and occasional 3D reality flickers on 2D-active rounds).
// =============================================================================
[[nodiscard]] constexpr float compute_round_2d_probability(float anomaly_level) noexcept {
    if (anomaly_level < 0.20f) return 0.0f;
    if (anomaly_level < 0.25f) {
        const float t = (anomaly_level - 0.20f) / 0.05f;
        return 0.12f * t;
    }
    if (anomaly_level < 0.50f) {
        const float t = (anomaly_level - 0.25f) / 0.25f;
        return 0.12f + (0.35f - 0.12f) * t;
    }
    if (anomaly_level < 0.80f) {
        const float t = (anomaly_level - 0.50f) / 0.30f;
        return 0.35f + (0.65f - 0.35f) * t;
    }
    const float t = clamp_val((anomaly_level - 0.80f) / 0.20f, 0.0f, 1.0f);
    return clamp_val(0.65f + (0.80f - 0.65f) * t, 0.0f, 0.80f);
}

struct Probabilistic2dController {
    Pcg32 rng{0x2D514F7BULL, 0xA0B1C2D3ULL};
    bool round_2d_active{false};
    float round_base_mix{0.0f};
    float current_mix{0.0f};
    float target_mix{0.0f};
    bool slip_active{false};
    bool slip_is_3d_flicker{false};
    float slip_timer{0.0f};
    float check_timer{5.5f};
    float peak_mix{0.0f};
    float last_anomaly_level{0.0f};

    void reset_for_round(uint64_t seed, uint32_t round_index, float anomaly_level,
                         Npr2dOverrideMode override_mode = Npr2dOverrideMode::Auto) noexcept {
        rng.reseed(splitmix64(seed ^ (static_cast<uint64_t>(round_index) * 0x9E3779B97F4A7C15ULL) ^ 0x2D2DA001ULL),
                   0x51C0FFEEULL);
        slip_active = false;
        slip_is_3d_flicker = false;
        slip_timer = 0.0f;
        peak_mix = 0.0f;
        last_anomaly_level = anomaly_level;

        if (anomaly_level < 0.20f) {
            round_2d_active = false;
            round_base_mix = 0.0f;
            check_timer = 6.0f;
        } else {
            const float prob = compute_round_2d_probability(anomaly_level);
            round_2d_active = rng.next_bool(prob);
            const float lvl_t = clamp_val((anomaly_level - 0.20f) / 0.80f, 0.0f, 1.0f);
            round_base_mix = round_2d_active ? lerp_f(0.46f, 0.78f, lvl_t) : 0.0f;
            check_timer = rng.next_range_f(4.8f, 7.6f);
        }

        if (override_mode == Npr2dOverrideMode::Force2D) {
            target_mix = 1.0f;
            current_mix = 1.0f;
        } else if (override_mode == Npr2dOverrideMode::Force3D) {
            target_mix = 0.0f;
            current_mix = 0.0f;
        } else {
            target_mix = round_base_mix;
            current_mix = round_base_mix;
        }
    }

    void on_anomaly_level_changed(uint64_t seed, uint32_t round_index, float new_level,
                                  Npr2dOverrideMode override_mode) noexcept {
        if (new_level < 0.20f) {
            round_2d_active = false;
            round_base_mix = 0.0f;
            slip_active = false;
            slip_is_3d_flicker = false;
            slip_timer = 0.0f;
            if (override_mode == Npr2dOverrideMode::Auto) {
                target_mix = 0.0f;
                current_mix = 0.0f;
            }
            last_anomaly_level = new_level;
            return;
        }
        // If crossing upward from dormant (<0.20) to active (>=0.20), evaluate Option A cleanly!
        if (last_anomaly_level < 0.20f) {
            const uint64_t lvl_tag = static_cast<uint64_t>(std::lround(new_level * 100.0f)) * 0x2545F4914F6CDD1DULL;
            reset_for_round(seed ^ lvl_tag, round_index, new_level, override_mode);
            return;
        }
        const float lvl_t = clamp_val((new_level - 0.20f) / 0.80f, 0.0f, 1.0f);
        round_base_mix = round_2d_active ? lerp_f(0.46f, 0.78f, lvl_t) : 0.0f;
        last_anomaly_level = new_level;
        if (override_mode == Npr2dOverrideMode::Force2D) {
            target_mix = 1.0f;
            current_mix = 1.0f;
        } else if (override_mode == Npr2dOverrideMode::Force3D) {
            target_mix = 0.0f;
            current_mix = 0.0f;
        } else if (!slip_active) {
            target_mix = round_base_mix;
        }
    }

    void step(float dt, float anomaly_level, float zone_prox, float dawn_mix,
              Npr2dOverrideMode override_mode) noexcept {
        if (dawn_mix >= 0.05f) {
            slip_active = false;
            target_mix = 0.0f;
            current_mix = 0.0f;
            return;
        }
        if (override_mode == Npr2dOverrideMode::Force3D) {
            slip_active = false;
            target_mix = 0.0f;
            current_mix = 0.0f;
            return;
        }
        if (override_mode == Npr2dOverrideMode::Force2D) {
            target_mix = 1.0f;
            current_mix = 1.0f;
            return;
        }
        if (anomaly_level < 0.20f) {
            round_2d_active = false;
            round_base_mix = 0.0f;
            slip_active = false;
            target_mix = 0.0f;
            current_mix = 0.0f;
            return;
        }

        const float lvl_t = clamp_val((anomaly_level - 0.20f) / 0.80f, 0.0f, 1.0f);
        round_base_mix = round_2d_active ? lerp_f(0.46f, 0.78f, lvl_t) : 0.0f;

        if (slip_active) {
            slip_timer -= dt;
            if (slip_timer <= 0.0f) {
                slip_active = false;
                slip_is_3d_flicker = false;
                const float an_b = clamp_val((anomaly_level - 0.25f) / 0.75f, 0.0f, 1.0f);
                check_timer = lerp_f(8.0f, 4.8f, an_b) * rng.next_range_f(0.84f, 1.16f);
            }
        } else if (anomaly_level >= 0.25f) {
            check_timer -= dt;
            if (check_timer <= 0.0f) {
                const float an_b = clamp_val((anomaly_level - 0.25f) / 0.75f, 0.0f, 1.0f);
                check_timer = lerp_f(8.0f, 4.8f, an_b) * rng.next_range_f(0.85f, 1.15f);
                const float trigger_prob = clamp_val(lerp_f(0.14f, 0.56f, an_b) + zone_prox * 0.26f, 0.0f, 0.78f);
                if (rng.next_bool(trigger_prob)) {
                    slip_active = true;
                    if (round_2d_active) {
                        // On 2D-Active rounds: alternate between brief 3D reality flickers & peak comic surges!
                        slip_is_3d_flicker = rng.next_bool(0.45f);
                        if (slip_is_3d_flicker) {
                            slip_timer = rng.next_range_f(2.4f, 4.5f);
                            peak_mix = 0.0f;
                        } else {
                            slip_timer = rng.next_range_f(3.5f, 6.5f);
                            peak_mix = clamp_val(round_base_mix + 0.24f + zone_prox * 0.12f, 0.72f, 1.0f);
                        }
                    } else {
                        // On Normal 3D rounds: intermittent 3.5..8.0s 2D reality slip!
                        slip_is_3d_flicker = false;
                        slip_timer = rng.next_range_f(3.5f, 8.0f);
                        peak_mix = clamp_val(lerp_f(0.56f, 0.94f, an_b) + zone_prox * 0.14f, 0.50f, 1.0f);
                    }
                }
            }
        }

        target_mix = slip_active ? (slip_is_3d_flicker ? 0.0f : peak_mix) : round_base_mix;

        // Smooth fade-in (~0.45s) and fade-out (~0.65s) so shifts feel dreamlike, never snapping harshly
        if (target_mix > current_mix) {
            current_mix = std::fmin(target_mix, current_mix + dt / 0.45f);
        } else if (target_mix < current_mix) {
            current_mix = std::fmax(target_mix, current_mix - dt / 0.65f);
        }
        if (target_mix <= 0.001f && current_mix < 0.002f) {
            current_mix = 0.0f;
        }
    }
};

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

// Canonical 7 Seven Deadly Sins Hidden Environmental Clues across Expanded 210m x 195m Urban Circuit
inline constexpr std::array<UrbanClueSpec, kUrbanClueCount> kUrbanClues = {{
    {
        UrbanSinKind::Gluttony,
        "sin_gluttony",
        "urban.clue.gluttony.title",
        "urban.clue.gluttony.desc",
        "urban.clue.gluttony.inscription",
        "banter.urban.clue.gluttony",
        "hover.urban.clue.gluttony",
        {-6.80f, 0.90f, 62.00f},
        3.8f
    },
    {
        UrbanSinKind::Greed,
        "sin_greed",
        "urban.clue.greed.title",
        "urban.clue.greed.desc",
        "urban.clue.greed.inscription",
        "banter.urban.clue.greed",
        "hover.urban.clue.greed",
        {38.00f, 0.70f, 97.50f},
        4.2f
    },
    {
        UrbanSinKind::Pride,
        "sin_pride",
        "urban.clue.pride.title",
        "urban.clue.pride.desc",
        "urban.clue.pride.inscription",
        "banter.urban.clue.pride",
        "hover.urban.clue.pride",
        {-38.00f, 1.25f, 97.50f},
        4.0f
    },
    {
        UrbanSinKind::Wrath,
        "sin_wrath",
        "urban.clue.wrath.title",
        "urban.clue.wrath.desc",
        "urban.clue.wrath.inscription",
        "banter.urban.clue.wrath",
        "hover.urban.clue.wrath",
        {101.40f, 1.80f, 44.00f},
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
        {-101.80f, 1.15f, 146.00f},
        4.4f
    },
    {
        UrbanSinKind::Envy,
        "sin_envy",
        "urban.clue.envy.title",
        "urban.clue.envy.desc",
        "urban.clue.envy.inscription",
        "banter.urban.clue.envy",
        "hover.urban.clue.envy",
        {101.40f, 1.25f, 142.00f},
        4.2f
    },
    {
        UrbanSinKind::Lust,
        "sin_lust",
        "urban.clue.lust.title",
        "urban.clue.lust.desc",
        "urban.clue.lust.inscription",
        "banter.urban.clue.lust",
        "hover.urban.clue.lust",
        {-2.40f, 5.80f, 20.00f},
        4.0f
    }
}};

// Key Urban Circuit Landmarks, 8 Enterable Ground-Floor Shops & Sightlines (door_pose local coords)
namespace urban_layout {
inline constexpr Vec3 kCornerRestroomPos{44.00f, 0.0f, 189.00f};
inline constexpr Vec3 kExit8RampStart{0.0f, 0.0f, 192.00f};
inline constexpr Vec3 kExit8RampEnd{0.0f, 5.20f, 224.00f};
inline constexpr float kExit8TriggerZ = 207.00f;
inline constexpr Vec3 kCarSpawnPos{6.50f, 0.0f, 15.50f};
inline constexpr float kCarSpawnYaw = kHalfPi; // Faces +X down South Avenue!

// Expanded 210m x 195m District Bounds
inline constexpr float kDistrictMinX = -104.0f;
inline constexpr float kDistrictMaxX =  104.0f;
inline constexpr float kDistrictMinZ =    7.0f;
inline constexpr float kDistrictMaxZ =  193.0f;

// 8 Seamlessly Enterable Ground-Floor Shops (Single Source of Truth for Walk Zones, Portals, 3D & Tests)
struct UrbanShopSpec {
    const char* id{""};
    const char* name_key{""};
    float min_x{0.0f};
    float max_x{0.0f};
    float min_z{0.0f};
    float max_z{0.0f};
    float ceil_y{4.4f};
    // Wide snag-free open doorway portal bridging street sidewalk & shop interior
    float portal_min_x{0.0f};
    float portal_max_x{0.0f};
    float portal_min_z{0.0f};
    float portal_max_z{0.0f};
    // Street-facing doorway side: 0=+X, 1=-X, 2=-Z, 3=+Z
    uint8_t open_side{0};
    Vec3 street_probe{};   // Guaranteed walkable sidewalk point right outside doorway
    Vec3 interior_probe{}; // Guaranteed walkable floor point inside shop
};

inline constexpr std::array<UrbanShopSpec, kUrbanShopCount> kUrbanShops = {{
    // 0: PARABOLA MART 24H — West Avenue outer podium (faces +X)
    {
        "parabola_mart", "shop.parabola_mart.name",
        -115.0f, -104.0f, 46.0f, 58.0f, 4.4f,
        -105.0f, -103.0f, 50.0f, 54.0f, 0u,
        {-101.5f, 0.0f, 52.0f}, {-107.0f, 0.0f, 52.0f}
    },
    // 1: NEON NOODLE LAB — West Avenue outer podium (faces +X)
    {
        "neon_noodle_lab", "shop.neon_noodle_lab.name",
        -114.0f, -104.0f, 114.0f, 126.0f, 4.2f,
        -105.0f, -103.0f, 118.1f, 121.9f, 0u,
        {-101.5f, 0.0f, 120.0f}, {-107.5f, 0.0f, 120.0f}
    },
    // 2: ARCADE 88 — East Boulevard outer podium (faces -X)
    {
        "arcade_88", "shop.arcade_88.name",
        104.0f, 116.0f, 114.0f, 128.0f, 4.6f,
        103.0f, 105.0f, 118.9f, 123.1f, 1u,
        {101.5f, 0.0f, 121.0f}, {107.5f, 0.0f, 121.0f}
    },
    // 3: DRIP & DRIFT CAFE — SW Inner Block podium (faces +X onto Central N-S Promenade)
    {
        "drip_drift_cafe", "shop.drip_drift_cafe.name",
        -21.0f, -9.0f, 40.0f, 52.0f, 4.5f,
        -10.0f, -8.0f, 44.1f, 47.9f, 0u,
        {-6.5f, 0.0f, 46.0f}, {-15.0f, 0.0f, 46.0f}
    },
    // 4: RELIEF PHARMACY — SE Inner Block podium (faces -X onto Central N-S Promenade)
    {
        "relief_pharmacy", "shop.relief_pharmacy.name",
        9.0f, 21.0f, 40.0f, 52.0f, 4.4f,
        8.0f, 10.0f, 44.1f, 47.9f, 1u,
        {6.5f, 0.0f, 46.0f}, {15.5f, 0.0f, 46.0f}
    },
    // 5: APEX DRIFT GARAGE — NE Inner Block podium (faces +X onto East Inner Sidewalk, wide 5.6m shutter bay!)
    {
        "apex_drift_garage", "shop.apex_drift_garage.name",
        64.0f, 77.0f, 120.0f, 134.0f, 4.8f,
        76.0f, 78.0f, 124.2f, 129.8f, 0u,
        {79.5f, 0.0f, 127.0f}, {70.5f, 0.0f, 127.0f}
    },
    // 6: AKIBA CAPSULE & FIGURES — NW Inner Block podium (faces +X onto Central N-S Promenade)
    {
        "akiba_capsule", "shop.akiba_capsule.name",
        -21.0f, -9.0f, 120.0f, 132.0f, 4.5f,
        -10.0f, -8.0f, 124.0f, 128.0f, 0u,
        {-6.5f, 0.0f, 126.0f}, {-12.5f, 0.0f, 126.0f}
    },
    // 7: EXIT 8 BOOKS & VINYL — North Avenue outer podium (faces -Z onto North Promenade near Exit 8!)
    {
        "exit8_books", "shop.exit8_books.name",
        -26.0f, -14.0f, 193.0f, 203.0f, 4.4f,
        -21.9f, -18.1f, 192.0f, 194.0f, 2u,
        {-20.0f, 0.0f, 190.5f}, {-20.0f, 0.0f, 197.5f}
    }
}};

struct SpeedBumpSpec {
    float cx{0.0f};
    float cz{0.0f};
    float half_x{1.0f};
    float half_z{1.0f};
};

inline constexpr std::array<SpeedBumpSpec, 4> kSpeedBumps = {{
    {-44.0f,  20.0f, 0.70f, 7.6f},  // South Avenue West
    { 90.0f,  97.5f, 7.6f,  0.70f}, // East Boulevard Mid
    { 44.0f, 175.0f, 0.70f, 7.6f},  // North Avenue East
    {-90.0f,  97.5f, 7.6f,  0.70f}  // West Avenue Mid
}};

struct SuccubusSpotSpec {
    Vec3 local_pos{};
    float yaw{kPi};
};

// Stage 2+ Lilith Urban Anomaly sightline perches
inline constexpr std::array<SuccubusSpotSpec, 3> kSuccubusSpots = {{
    {{   1.60f, 4.80f,  20.00f}, kPi},       // South Avenue Pedestrian Overpass overlooking Entry Plaza
    {{ -99.50f, 0.00f,  70.00f}, kHalfPi},   // West Avenue Promenade beside Parabola Mart 24H
    {{   5.80f, 2.40f, 205.50f}, kPi}        // Exit 8 Overpass Ramp fog edge
}};

struct SinHauntSpotSpec {
    UrbanSinKind sin{UrbanSinKind::Gluttony};
    const char* character_id{""};
    const char* encounter_banter_key{""};
    Vec3 local_pos{};
    float yaw{0.0f};
};

// Canonical 7 Seven Deadly Sins Ghost Girl Haunt Anchors across Expanded 210m x 195m Urban Circuit
// (Indexed 0..6 matching UrbanSinKind: Gluttony, Greed, Pride, Wrath, Sloth, Envy, Lust)
inline constexpr std::array<SinHauntSpotSpec, kUrbanClueCount> kSinHauntSpots = {{
    {UrbanSinKind::Gluttony, "sin_gluttony_guru",  "banter.urban.ghost.gluttony", {-101.20f, 0.00f,  54.20f},  kHalfPi}, // Outside Parabola Mart 24H
    {UrbanSinKind::Greed,    "sin_greed_aurea",    "banter.urban.ghost.greed",    { 101.20f, 0.00f, 123.50f}, -kHalfPi}, // Outside Arcade 88
    {UrbanSinKind::Pride,    "sin_pride_narcissa", "banter.urban.ghost.pride",    {  -6.20f, 0.00f,  48.60f},  kHalfPi}, // Outside Drip & Drift Cafe
    {UrbanSinKind::Wrath,    "sin_wrath_ignis",    "banter.urban.ghost.wrath",    {  79.80f, 0.00f, 129.60f},  kHalfPi}, // Outside Apex Drift Garage
    {UrbanSinKind::Sloth,    "sin_sloth_mian",     "banter.urban.ghost.sloth",    { -99.80f, 0.00f, 145.00f},  kHalfPi}, // Beside Dead-End Escalator
    {UrbanSinKind::Envy,     "sin_envy_cangtong",  "banter.urban.ghost.envy",     {  -6.20f, 0.00f, 128.40f},  kHalfPi}, // Outside Akiba Capsule & Figures
    {UrbanSinKind::Lust,     "succubus_anomaly",   "banter.urban.ghost.lust",     {   1.60f, 4.80f,  20.00f},  kPi}      // South Overpass / Exit 8 edge
}};

[[nodiscard]] constexpr float sample_exit8_ramp_y(float lx, float lz) noexcept {
    if (lz <= kExit8RampStart.z || lx < -8.5f || lx > 8.5f) return 0.0f;
    const float t = clamp_val((lz - kExit8RampStart.z) / (kExit8RampEnd.z - kExit8RampStart.z), 0.0f, 1.0f);
    return t * kExit8RampEnd.y;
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
    if (door_local_pos.z > 176.0f && std::fabs(door_local_pos.x) < 22.0f) {
        const float ep = clamp_val((door_local_pos.z - 176.0f) / 30.0f, 0.0f, 1.0f);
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

    // `R` quick unstuck / upright reset onto nearest clear 4-lane avenue centerline!
    void reset_upright() noexcept {
        const float x = local_pos.x;
        const float z = local_pos.z;
        // Pick nearest of the 4 expanded avenue centerlines (South z=20, North z=175, East x=90, West x=-90)
        const float d_south = std::fabs(z - 20.0f);
        const float d_north = std::fabs(z - 175.0f);
        const float d_east  = std::fabs(x - 90.0f);
        const float d_west  = std::fabs(x + 90.0f);
        const float m = std::fmin(std::fmin(d_south, d_north), std::fmin(d_east, d_west));
        if (m == d_south) {
            local_pos = {clamp_val(x, -90.0f, 90.0f), 0.0f, 20.0f};
            yaw = kHalfPi;
        } else if (m == d_north) {
            local_pos = {clamp_val(x, -90.0f, 90.0f), 0.0f, 175.0f};
            yaw = -kHalfPi;
        } else if (m == d_east) {
            local_pos = {90.0f, 0.0f, clamp_val(z, 20.0f, 175.0f)};
            yaw = 0.0f;
        } else {
            local_pos = {-90.0f, 0.0f, clamp_val(z, 20.0f, 175.0f)};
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
        // Left-side driver door offset 1.75 m clear of chassis
        const Vec3 left = right_dir() * -1.0f;
        Vec3 p = local_pos + left * 1.75f;
        p.x = clamp_val(p.x, -102.5f, 102.5f);
        p.z = clamp_val(p.z, 2.5f, 218.0f);
        // Never spawn driver inside the 4 solid inner city block podiums!
        const bool in_inner_block =
            (p.z > 32.2f && p.z < 162.8f && (p.z < 89.2f || p.z > 105.8f)) &&
            (std::fabs(p.x) > 8.2f && std::fabs(p.x) < 77.8f);
        if (in_inner_block) {
            p = local_pos + right_dir() * 1.75f;
        }
        p.y = urban_layout::sample_exit8_ramp_y(p.x, p.z);
        return p;
    }

    [[nodiscard]] bool is_drivable_point(float x, float z) const noexcept {
        // Exit 8 elevated ramp corridor (aligned with visible concrete jersey barriers at x = +-8.0)
        if (z >= 190.5f && z <= 223.0f && std::fabs(x) <= 6.8f) return true;
        // Entry plaza curb apron (let player pull up right beside the restroom plaza!)
        if (z >= 7.6f && z <= 13.5f && std::fabs(x) <= 15.5f) return true;
        // Outer physical curb bounds of the expanded 4-avenue city circuit (sidewalk curbs at +-98, 12, 183)
        if (x < -96.8f || x > 96.8f || z < 13.2f || z > 181.8f) return false;
        // Solid central city district (cars stay on 4-lane avenues; cross promenades & shops are pedestrian-only!)
        if (x > -80.8f && x < 80.8f && z > 29.2f && z < 165.8f) return false;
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
