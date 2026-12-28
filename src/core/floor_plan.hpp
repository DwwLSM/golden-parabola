#pragma once
// =============================================================================
// src/core/floor_plan.hpp — Transform-Driven World Restroom Topologies (v0.1.8)
// =============================================================================
// 1. State Invariants:
//    - Single source of truth for room geometry, walkable multi-AABB unions,
//      solid interior obstacles (center island, stalls, piano, fixtures),
//      urinal slot poses, privacy divider poses, stall banks, exterior windows,
//      exit door + hallway frames, auntie patrol paths, and ceiling spots.
//    - Supports 9 structurally distinct world restroom floor plans with Classic
//      holding the highest single probability (~32%).
//    - Spawn point is strictly walkable and always oriented INTO the restroom.
//    - InvertedCeilingUrinal candidate spots always lie inside a valid ceiling
//      zone (never floating in an L-shaped cutout void).
// 2. Ownership & Boundaries:
//    - Pure headless POD/value geometry & deterministic builder in src/core/.
//      Zero SDL, OpenGL, audio, or UI dependencies.
// 3. Concurrency & Performance Contract:
//    - Fixed-capacity inline arrays (zero heap allocations on hot paths);
//      walkable collision and ray queries run in O(1) microseconds.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER hardcode global -Z urinals, +Z door, or -X sink outside this spec;
//      all gameplay, collision, raycasts, and 3D rendering derive from here.
//    - NEVER allow walking into an L-shaped cutout corner or through a center
//      island core.
// =============================================================================

#include "compat.hpp"
#include "data_models.hpp"
#include "math.hpp"
#include "piano.hpp"
#include "prng.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

struct FloorZone {
    float min_x{-3.40f};
    float max_x{ 3.40f};
    float min_z{-0.60f};
    float max_z{ 3.60f};
    float floor_y{0.0f};
    float ceiling_y{3.0f};

    [[nodiscard]] constexpr bool contains_xz(float x, float z, float margin = 0.0f) const noexcept {
        return x >= (min_x + margin) && x <= (max_x - margin) &&
               z >= (min_z + margin) && z <= (max_z - margin);
    }
};

struct SolidObstacle2D {
    float min_x{0.0f};
    float max_x{0.0f};
    float min_z{0.0f};
    float max_z{0.0f};
    float y_max{2.0f};
    bool is_island{false};
    float y_min{0.0f};
};

enum class WallOpeningKind : uint8_t {
    None = 0,
    Doorway,
    ScenicWindow
};

// Wall segment in wall-local frame: lies on local z=0, x in [-half_len, +half_len], y in [0, 3.0],
// with local +Z pointing INWARD into the room and local -Z pointing OUTWARD.
struct WallSegment {
    Pose2D pose{};
    float half_len{3.40f};
    bool secondary_tile{false};
    WallOpeningKind opening{WallOpeningKind::None};
    float open_u_center{0.0f};
    float open_u_half{0.55f};
    float open_y0{0.0f};
    float open_y1{2.20f};
};

struct UrinalDividerSpec {
    Pose2D pose{};
    bool broken{false};
    float tilt_z{0.0f};
    float drop_y{0.0f};
};

struct HeaderPipeSpec {
    Pose2D pose{};
    float half_len{2.60f};
    float height_y{1.85f};
};

struct FloorPlanSpec {
    static constexpr std::size_t kMaxZones = 2;
    static constexpr std::size_t kMaxWalls = 8;
    static constexpr std::size_t kMaxObstacles = 8;
    static constexpr std::size_t kMaxUrinals = 6;
    static constexpr std::size_t kMaxDividers = 7;
    static constexpr std::size_t kMaxStalls = 3;
    static constexpr std::size_t kMaxHeaderPipes = 2;
    static constexpr std::size_t kMaxCeilingSpots = 5;

    FloorPlanKind kind{FloorPlanKind::Classic};
    float ceiling_y{3.0f};
    float reverb_scale{1.0f}; // Scales tiled room reverb in ProceduralAudioEngine

    std::array<FloorZone, kMaxZones> zones{};
    uint8_t zone_count{1};

    std::array<WallSegment, kMaxWalls> walls{};
    uint8_t wall_count{0};

    std::array<SolidObstacle2D, kMaxObstacles> obstacles{};
    uint8_t obstacle_count{0};

    // Player spawn strictly inside a walkable zone facing INTO the room
    Vec3 spawn_pos{0.0f, 1.62f, 2.35f};
    float spawn_yaw{0.0f};

    // Urinal slots (each slot has its own canonical Pose2D: local back wall z=-0.60, faces local +Z)
    std::array<Pose2D, kMaxUrinals> urinal_poses{};
    std::array<uint8_t, kMaxUrinals> urinal_bank_id{}; // 0 = primary bank, 1 = rear face of CenterIsland
    uint8_t urinal_count{3};
    float urinal_spacing{1.05f};
    bool ultra_dense_urinals{false};
    DividerState divider_state{DividerState::Normal};

    std::array<UrinalDividerSpec, kMaxDividers> dividers{};
    uint8_t divider_count{0};

    std::array<HeaderPipeSpec, kMaxHeaderPipes> header_pipes{};
    uint8_t header_pipe_count{0};

    // Core fixtures in canonical local frames (local z=0 is mount wall, local +Z faces into room;
    // EXCEPT door_pose where local -Z faces into room and local +Z faces OUT into exterior hallway!)
    Pose2D door_pose{{0.0f, 0.0f, 3.60f}, 0.0f};
    Pose2D sink_pose{{-3.40f, 0.0f, 1.35f}, kPi * 0.5f};
    Pose2D board_pose{{-3.40f, 0.0f, 2.75f}, kPi * 0.5f};
    Pose2D vending_pose{{3.40f, 0.0f, 2.45f}, -kPi * 0.5f};
    Pose2D dryer_pose{{3.40f, 0.0f, 0.95f}, -kPi * 0.5f};

    // Composable enclosed toilet stalls (0..3 stalls along stall_bank_pose, local z in [0, 1.15])
    Pose2D stall_bank_pose{{3.40f, 0.0f, 0.98f}, -kPi * 0.5f};
    uint8_t stall_count{0};
    bool has_window{false};
    bool has_center_island{false};
    SolidObstacle2D island_box{};

    // Optional Upright or Concert Grand Piano
    PianoPlacement piano{};

    // Cleaning Auntie patrol endpoints (strictly inside walkable space clear of obstacles)
    Vec3 auntie_patrol_a{-2.05f, 0.0f, 1.06f};
    Vec3 auntie_patrol_b{ 2.05f, 0.0f, 1.06f};

    // Wet Floor sign & valid InvertedCeilingUrinal candidate spots
    Vec3 wet_sign_pos{-1.15f, 0.0f, 1.45f};
    std::array<Vec3, kMaxCeilingSpots> ceiling_spots{};
    uint8_t ceiling_spot_count{0};

    // Axis-aligned floor bounds for fallback/debug
    float bounds_min_x{-3.40f};
    float bounds_max_x{ 3.40f};
    float bounds_min_z{-0.60f};
    float bounds_max_z{ 3.60f};

    // Check if XZ point lies inside the multi-AABB walkable floor union (with wall margin) and outside solid obstacles
    [[nodiscard]] bool is_point_walkable(float x, float z, float wall_margin = 0.36f, float obs_pad = 0.24f) const noexcept {
        bool in_zone = false;
        for (uint8_t i = 0; i < zone_count; ++i) {
            if (zones[i].contains_xz(x, z, wall_margin)) {
                in_zone = true;
                break;
            }
        }
        // For L-shaped junctions where two zones meet along an open shared edge, also allow points
        // inside either unshrunk zone as long as they stay >= wall_margin from every REAL exterior wall!
        if (!in_zone && zone_count > 1u) {
            bool inside_raw = false;
            for (uint8_t i = 0; i < zone_count; ++i) {
                if (zones[i].contains_xz(x, z, 0.0f)) {
                    inside_raw = true;
                    break;
                }
            }
            if (inside_raw) {
                bool too_close_to_wall = false;
                for (uint8_t w = 0; w < wall_count; ++w) {
                    const Vec3 lp = walls[w].pose.to_local({x, 0.0f, z});
                    if (std::fabs(lp.x) <= walls[w].half_len + wall_margin * 0.5f &&
                        lp.z < wall_margin && lp.z > -0.60f) {
                        too_close_to_wall = true;
                        break;
                    }
                }
                if (!too_close_to_wall) in_zone = true;
            }
        }
        if (!in_zone) return false;

        for (uint8_t i = 0; i < obstacle_count; ++i) {
            const auto& ob = obstacles[i];
            if (x > ob.min_x - obs_pad && x < ob.max_x + obs_pad &&
                z > ob.min_z - obs_pad && z < ob.max_z + obs_pad) {
                return false;
            }
        }
        return true;
    }

    // Check if an XZ point sits strictly beneath a valid ceiling zone (for InvertedCeilingUrinal placement)
    [[nodiscard]] bool is_under_valid_ceiling(float x, float z, float margin = 0.45f) const noexcept {
        for (uint8_t i = 0; i < zone_count; ++i) {
            if (zones[i].contains_xz(x, z, margin)) return true;
        }
        return false;
    }

    // Smooth sliding collision resolution from prev -> desired inside multi-AABB walkable union + solid obstacles
    [[nodiscard]] Vec3 resolve_walk_position(Vec3 prev, Vec3 desired, float wall_margin = 0.38f, float obs_pad = 0.24f) const noexcept {
        if (is_point_walkable(desired.x, desired.z, wall_margin, obs_pad)) {
            return desired;
        }
        // Try axis-separated sliding along X then Z for crisp wall & L-corner gliding!
        if (is_point_walkable(desired.x, prev.z, wall_margin, obs_pad)) {
            return {desired.x, desired.y, prev.z};
        }
        if (is_point_walkable(prev.x, desired.z, wall_margin, obs_pad)) {
            return {prev.x, desired.y, desired.z};
        }
        // If previous was somehow invalid (e.g. spawn/teleport), gently pull toward spawn
        if (is_point_walkable(prev.x, prev.z, wall_margin, obs_pad)) {
            return prev;
        }
        return {spawn_pos.x, desired.y, spawn_pos.z};
    }

    // World position directly in front of urinal slot i where the player stands when Aiming / Approaching
    [[nodiscard]] Vec3 urinal_stand_pos(uint8_t slot_index, float dist_z = 0.34f, float eye_y = 1.60f) const noexcept {
        if (slot_index >= urinal_count) slot_index = 0u;
        return urinal_poses[slot_index].to_world({0.0f, eye_y, dist_z});
    }

    // Player look yaw facing straight into urinal slot i (player fwd = {sin(py), 0, -cos(py)} == pose.dir_to_world({0,0,-1}))
    [[nodiscard]] float urinal_look_yaw(uint8_t slot_index) const noexcept {
        if (slot_index >= urinal_count) slot_index = 0u;
        return -urinal_poses[slot_index].yaw;
    }

    // Check if an open doorway has clear line-of-sight to a world point (blocked by island or L-corner walls!)
    [[nodiscard]] bool is_exposed_to_open_door(Vec3 world_pt) const noexcept {
        const Vec3 dl = door_pose.to_local(world_pt);
        // Must sit inside the room (dl.z < 0) and within doorway viewing cone (|dl.x| <= 1.25)
        if (dl.z >= -0.25f || std::fabs(dl.x) > 1.25f) return false;

        // Ray-sample from door center to point to verify no interior obstacle (e.g., center island) or L-cutout blocks sight
        const Vec3 p0 = door_pose.to_world({0.0f, 1.35f, -0.15f});
        const Vec3 p1{world_pt.x, 1.35f, world_pt.z};
        constexpr int kSamples = 12;
        for (int s = 1; s < kSamples; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(kSamples);
            const Vec3 p = lerp_v3(p0, p1, t);
            // Must remain inside at least one floor zone (checks L-shaped blind corner occlusion!)
            bool in_any = false;
            for (uint8_t zi = 0; zi < zone_count; ++zi) {
                if (zones[zi].contains_xz(p.x, p.z, -0.02f)) {
                    in_any = true;
                    break;
                }
            }
            if (!in_any) return false;
            // Blocked by center island wall!
            if (has_center_island &&
                p.x >= island_box.min_x && p.x <= island_box.max_x &&
                p.z >= island_box.min_z && p.z <= island_box.max_z) {
                return false;
            }
        }
        return true;
    }

    // Stall door hinge & toilet world poses for stall index s in [0, stall_count)
    [[nodiscard]] float stall_local_x0(uint8_t s) const noexcept {
        const float start = -0.5f * static_cast<float>(stall_count) * 0.86f;
        return start + static_cast<float>(s) * 0.86f;
    }

    [[nodiscard]] Pose2D stall_door_hinge_pose(uint8_t s) const noexcept {
        const float lx = stall_local_x0(s) + 0.03f;
        return {stall_bank_pose.to_world({lx, 0.0f, 1.15f}), stall_bank_pose.yaw};
    }

    [[nodiscard]] Pose2D stall_toilet_pose(uint8_t s) const noexcept {
        const float lxc = stall_local_x0(s) + 0.43f;
        return {stall_bank_pose.to_world({lxc, 0.0f, 0.34f}), stall_bank_pose.yaw};
    }

    void add_wall(Pose2D pose, float half_len, bool secondary,
                  WallOpeningKind opening = WallOpeningKind::None,
                  float open_u_center = 0.0f, float open_u_half = 0.55f,
                  float open_y0 = 0.0f, float open_y1 = 2.20f) noexcept {
        if (wall_count >= kMaxWalls) return;
        walls[wall_count++] = WallSegment{
            pose, half_len, secondary, opening, open_u_center, open_u_half, open_y0, open_y1
        };
    }

    void add_obstacle_local(Pose2D pose, Vec3 bmin, Vec3 bmax, bool is_island = false) noexcept {
        if (obstacle_count >= kMaxObstacles) return;
        // Transform all 4 XZ corners to get tight world-space AABB
        const Vec3 c0 = pose.to_world({bmin.x, 0.0f, bmin.z});
        const Vec3 c1 = pose.to_world({bmax.x, 0.0f, bmin.z});
        const Vec3 c2 = pose.to_world({bmax.x, 0.0f, bmax.z});
        const Vec3 c3 = pose.to_world({bmin.x, 0.0f, bmax.z});
        SolidObstacle2D ob{};
        ob.min_x = std::fmin(std::fmin(c0.x, c1.x), std::fmin(c2.x, c3.x));
        ob.max_x = std::fmax(std::fmax(c0.x, c1.x), std::fmax(c2.x, c3.x));
        ob.min_z = std::fmin(std::fmin(c0.z, c1.z), std::fmin(c2.z, c3.z));
        ob.max_z = std::fmax(std::fmax(c0.z, c1.z), std::fmax(c2.z, c3.z));
        ob.y_max = bmax.y;
        ob.is_island = is_island;
        obstacles[obstacle_count++] = ob;
    }

    void recompute_bounds() noexcept {
        if (zone_count == 0u) return;
        bounds_min_x = zones[0].min_x;
        bounds_max_x = zones[0].max_x;
        bounds_min_z = zones[0].min_z;
        bounds_max_z = zones[0].max_z;
        for (uint8_t i = 1u; i < zone_count; ++i) {
            bounds_min_x = std::fmin(bounds_min_x, zones[i].min_x);
            bounds_max_x = std::fmax(bounds_max_x, zones[i].max_x);
            bounds_min_z = std::fmin(bounds_min_z, zones[i].min_z);
            bounds_max_z = std::fmax(bounds_max_z, zones[i].max_z);
        }
    }
};

// Deterministically select FloorPlanKind with Classic highest single weight (32%)
[[nodiscard]] inline FloorPlanKind roll_floor_plan_kind(Pcg32& rng) noexcept {
    const float r = rng.next_float01();
    if (r < 0.32f) return FloorPlanKind::Classic;
    if (r < 0.42f) return FloorPlanKind::SideDoorRightUrinals;
    if (r < 0.51f) return FloorPlanKind::MirroredClassic;
    if (r < 0.61f) return FloorPlanKind::LShaped;
    if (r < 0.70f) return FloorPlanKind::NarrowCorridor;
    if (r < 0.78f) return FloorPlanKind::CenterIsland;
    if (r < 0.85f) return FloorPlanKind::CompactMixed;
    if (r < 0.93f) return FloorPlanKind::GrandHall;
    return FloorPlanKind::OpenScenic;
}

// Build complete, collision-verified FloorPlanSpec for ANY of the 9 world restroom topologies!
[[nodiscard]] inline FloorPlanSpec build_floor_plan_spec(
    FloorPlanKind kind,
    Pcg32& rng,
    uint8_t requested_urinals = 4u) noexcept
{
    FloorPlanSpec fp{};
    fp.kind = kind;
    fp.ceiling_y = 3.0f;

    // Roll divider state (~72% Normal, ~14% Broken, ~14% None) and ultra-dense micro-urinal row (~13%)
    const float dr = rng.next_float01();
    if (dr < 0.72f)      fp.divider_state = DividerState::Normal;
    else if (dr < 0.86f) fp.divider_state = DividerState::Broken;
    else                 fp.divider_state = DividerState::None;

    fp.ultra_dense_urinals = rng.next_bool(0.13f);
    if (fp.ultra_dense_urinals) {
        // Shoulder-to-shoulder cramped row of 5..6 micro-urinals (zero dividers!)
        fp.divider_state = DividerState::None;
        fp.urinal_spacing = 0.46f;
    } else {
        fp.urinal_spacing = 1.05f;
    }

    auto populate_single_urinal_bank = [&](Pose2D bank_wall_pose, uint8_t count, float spacing, uint8_t bank_id, float pipe_y) {
        const float half_span = 0.5f * static_cast<float>(count > 0u ? (count - 1u) : 0u) * spacing;
        for (uint8_t i = 0; i < count && fp.urinal_count < FloorPlanSpec::kMaxUrinals; ++i) {
            const float lx = static_cast<float>(i) * spacing - half_span;
            // Urinal local origin sits 0.60m inward (+Z) from wall plane so local z=-0.60 touches the wall!
            const Vec3 wpos = bank_wall_pose.to_world({lx, 0.0f, 0.60f});
            fp.urinal_poses[fp.urinal_count] = Pose2D{wpos, bank_wall_pose.yaw};
            fp.urinal_bank_id[fp.urinal_count] = bank_id;
            ++fp.urinal_count;
        }
        if (fp.header_pipe_count < FloorPlanSpec::kMaxHeaderPipes) {
            const float pipe_hl = std::fmax(0.75f, half_span + 0.55f);
            fp.header_pipes[fp.header_pipe_count++] = HeaderPipeSpec{
                Pose2D{bank_wall_pose.to_world({0.0f, 0.0f, 0.05f}), bank_wall_pose.yaw},
                pipe_hl,
                pipe_y
            };
        }
    };

    const bool opt_window = rng.next_bool(0.32f);
    const bool opt_stalls = rng.next_bool(0.42f);
    const bool opt_upright = rng.next_bool(0.24f);
    const uint8_t opt_stall_n = opt_stalls ? (rng.next_bool(0.55f) ? 2u : 1u) : 0u;
    const uint8_t std_n = clamp_val<uint8_t>(requested_urinals, 3u, 5u);
    const uint8_t dense_n = rng.next_bool(0.52f) ? 6u : 5u;

    fp.urinal_count = 0u;
    fp.wall_count = 0u;
    fp.obstacle_count = 0u;
    fp.header_pipe_count = 0u;

    switch (kind) {
        case FloorPlanKind::Classic: {
            fp.reverb_scale = 1.00f;
            fp.zone_count = 1u;
            fp.zones[0] = {-3.40f, 3.40f, -0.60f, 3.60f};
            fp.has_window = opt_window;
            fp.stall_count = opt_stall_n;

            fp.add_wall({{0.0f, 0.0f, -0.60f}, 0.0f}, 3.40f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        0.0f, 1.65f, 1.95f, 2.82f);
            fp.add_wall({{0.0f, 0.0f,  3.60f}, kPi}, 3.40f, true,
                        WallOpeningKind::Doorway, 0.0f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-3.40f, 0.0f, 1.50f},  kPi * 0.5f}, 2.10f, true);
            fp.add_wall({{ 3.40f, 0.0f, 1.50f}, -kPi * 0.5f}, 2.10f, false);

            fp.door_pose = {{0.0f, 0.0f, 3.60f}, 0.0f};
            fp.spawn_pos = {0.0f, 1.62f, 2.35f};
            fp.spawn_yaw = 0.0f;

            populate_single_urinal_bank({{0.0f, 0.0f, -0.60f}, 0.0f},
                                        fp.ultra_dense_urinals ? dense_n : std_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose    = {{-3.40f, 0.0f, 1.35f},  kPi * 0.5f};
            fp.board_pose   = {{-3.40f, 0.0f, 2.75f},  kPi * 0.5f};
            fp.vending_pose = {{ 3.40f, 0.0f, 2.45f}, -kPi * 0.5f};
            fp.stall_bank_pose = {{3.40f, 0.0f, 0.98f}, -kPi * 0.5f};
            fp.dryer_pose   = (fp.stall_count == 0u)
                ? Pose2D{{3.40f, 0.0f, 0.95f}, -kPi * 0.5f}
                : Pose2D{{1.45f, 0.0f, 3.60f}, kPi};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{-1.92f, 0.0f, 3.04f}, 0.0f});
            }
            fp.auntie_patrol_a = {-2.05f, 0.0f, 1.06f};
            fp.auntie_patrol_b = {fp.stall_count > 0u ? 1.45f : 2.05f, 0.0f, 1.06f};
            fp.wet_sign_pos = {-1.15f, 0.0f, 1.45f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f, 1.45f},
                Vec3{-1.35f, 3.05f, 0.55f},
                Vec3{ 1.35f, 3.05f, 0.55f},
                Vec3{-1.75f, 3.05f, 1.65f},
                Vec3{ 0.00f, 3.05f, 2.85f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::SideDoorRightUrinals: {
            fp.reverb_scale = 1.06f;
            fp.zone_count = 1u;
            fp.zones[0] = {-3.40f, 3.40f, -2.60f, 2.60f};
            fp.has_window = opt_window;
            fp.stall_count = opt_stall_n;

            // Door on Left (-X) wall at Z=+1.35 (local u along wall from Z=+2.6 to Z=-2.6: u = -z -> u = -1.35)
            // Wall center (x=-3.4, z=0), yaw=+pi/2 -> local +X is -Z! So world z=+1.35 is local u = -1.35!
            fp.add_wall({{0.0f, 0.0f, -2.60f}, 0.0f}, 3.40f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        1.25f, 1.25f, 1.95f, 2.82f);
            fp.add_wall({{0.0f, 0.0f,  2.60f}, kPi}, 3.40f, true);
            fp.add_wall({{-3.40f, 0.0f, 0.0f},  kPi * 0.5f}, 2.60f, true,
                        WallOpeningKind::Doorway, -1.35f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{ 3.40f, 0.0f, 0.0f}, -kPi * 0.5f}, 2.60f, false);

            // Door faces outward -X (door_pose yaw = -pi/2 so local +Z = -X hallway, local -Z = +X room!)
            fp.door_pose = {{-3.40f, 0.0f, 1.35f}, -kPi * 0.5f};
            fp.spawn_pos = {-2.25f, 1.62f, 1.35f};
            fp.spawn_yaw = kPi * 0.5f; // Look straight +X into the restroom toward the right-wall urinals!

            // Urinal row runs along Right (+X) wall facing -X!
            const uint8_t side_n = fp.ultra_dense_urinals ? dense_n : std::min<uint8_t>(std_n, 4u);
            populate_single_urinal_bank({{3.40f, 0.0f, 0.0f}, -kPi * 0.5f}, side_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose       = {{-0.60f, 0.0f, -2.60f}, 0.0f};
            fp.board_pose      = {{ 1.25f, 0.0f, -2.60f}, 0.0f};
            fp.vending_pose    = {{ 1.15f, 0.0f,  2.60f}, kPi};
            fp.stall_bank_pose = {{-3.40f, 0.0f, -1.20f}, kPi * 0.5f};
            fp.dryer_pose      = {{ 2.25f, 0.0f, -2.60f}, 0.0f};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{-1.05f, 0.0f, 2.04f}, 0.0f});
            }
            fp.auntie_patrol_a = {0.85f, 0.0f, -1.20f};
            fp.auntie_patrol_b = {0.85f, 0.0f,  1.20f};
            fp.wet_sign_pos = {-0.65f, 0.0f, 0.35f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f,  0.00f},
                Vec3{ 1.35f, 3.05f, -0.95f},
                Vec3{ 1.35f, 3.05f,  0.95f},
                Vec3{-0.60f, 3.05f, -1.25f},
                Vec3{-1.45f, 3.05f,  0.70f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::MirroredClassic: {
            fp.reverb_scale = 1.00f;
            fp.zone_count = 1u;
            fp.zones[0] = {-3.40f, 3.40f, -0.60f, 3.60f};
            fp.has_window = opt_window;
            fp.stall_count = opt_stall_n;

            // Front wall yaw=pi -> local +X is -X! So world x=+0.55 is local u = -0.55!
            fp.add_wall({{0.0f, 0.0f, -0.60f}, 0.0f}, 3.40f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        0.0f, 1.65f, 1.95f, 2.82f);
            fp.add_wall({{0.0f, 0.0f,  3.60f}, kPi}, 3.40f, true,
                        WallOpeningKind::Doorway, -0.55f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-3.40f, 0.0f, 1.50f},  kPi * 0.5f}, 2.10f, false);
            fp.add_wall({{ 3.40f, 0.0f, 1.50f}, -kPi * 0.5f}, 2.10f, true);

            fp.door_pose = {{0.55f, 0.0f, 3.60f}, 0.0f};
            fp.spawn_pos = {0.55f, 1.62f, 2.35f};
            fp.spawn_yaw = 0.0f;

            populate_single_urinal_bank({{0.0f, 0.0f, -0.60f}, 0.0f},
                                        fp.ultra_dense_urinals ? dense_n : std_n, fp.urinal_spacing, 0u, 1.85f);

            // Full left-right mirror: Sink & Board on +X, Vending & Stalls on -X!
            fp.sink_pose       = {{ 3.40f, 0.0f, 1.35f}, -kPi * 0.5f};
            fp.board_pose      = {{ 3.40f, 0.0f, 2.75f}, -kPi * 0.5f};
            fp.vending_pose    = {{-3.40f, 0.0f, 2.45f},  kPi * 0.5f};
            fp.stall_bank_pose = {{-3.40f, 0.0f, 0.98f},  kPi * 0.5f};
            fp.dryer_pose      = (fp.stall_count == 0u)
                ? Pose2D{{-3.40f, 0.0f, 0.95f}, kPi * 0.5f}
                : Pose2D{{-1.45f, 0.0f, 3.60f}, kPi};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{-1.35f, 0.0f, 3.04f}, 0.0f});
            }
            fp.auntie_patrol_a = {fp.stall_count > 0u ? -1.45f : -2.05f, 0.0f, 1.06f};
            fp.auntie_patrol_b = {2.05f, 0.0f, 1.06f};
            fp.wet_sign_pos = {1.15f, 0.0f, 1.45f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f, 1.45f},
                Vec3{ 1.35f, 3.05f, 0.55f},
                Vec3{-1.35f, 3.05f, 0.55f},
                Vec3{ 1.75f, 3.05f, 1.65f},
                Vec3{ 0.45f, 3.05f, 2.85f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::LShaped: {
            // True 2-AABB L-shaped floor plan with a REAL exterior blind corner cutout at X > 0.40 && Z > 2.40!
            fp.reverb_scale = 1.22f;
            fp.zone_count = 2u;
            fp.zones[0] = {-3.20f, 3.20f, -0.80f, 2.40f}; // Wing A: Urinal hall
            fp.zones[1] = {-3.20f, 0.40f,  2.40f, 6.20f}; // Wing B: Entry / Sink / Stalls leg
            fp.has_window = opt_window;
            fp.stall_count = rng.next_bool(0.55f) ? 2u : 1u;

            // 6 exterior walls enclosing Wing A U Wing B cleanly
            fp.add_wall({{ 0.00f, 0.0f, -0.80f}, 0.0f}, 3.20f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        0.0f, 1.65f, 1.95f, 2.82f);                                        // Wing A back (-Z)
            fp.add_wall({{ 3.20f, 0.0f,  0.80f}, -kPi * 0.5f}, 1.60f, false);              // Wing A right (+X)
            fp.add_wall({{ 1.80f, 0.0f,  2.40f},  kPi}, 1.40f, true);                      // Inner blind corner horizontal
            fp.add_wall({{ 0.40f, 0.0f,  4.30f}, -kPi * 0.5f}, 1.90f, true);               // Inner blind corner vertical
            fp.add_wall({{-1.40f, 0.0f,  6.20f},  kPi}, 1.80f, true,
                        WallOpeningKind::Doorway, 0.0f, 0.55f, 0.0f, 2.20f);               // Wing B entrance (+Z)
            fp.add_wall({{-3.20f, 0.0f,  2.70f},  kPi * 0.5f}, 3.50f, true);               // Full left wall (-X)

            fp.door_pose = {{-1.40f, 0.0f, 6.20f}, 0.0f};
            fp.spawn_pos = {-1.40f, 1.62f, 5.05f};
            fp.spawn_yaw = 0.0f; // Faces -Z down Wing B straight toward the L-bend!

            populate_single_urinal_bank({{0.0f, 0.0f, -0.80f}, 0.0f},
                                        fp.ultra_dense_urinals ? dense_n : std_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose       = {{-3.20f, 0.0f, 3.70f},  kPi * 0.5f};
            fp.board_pose      = {{-3.20f, 0.0f, 5.25f},  kPi * 0.5f};
            fp.stall_bank_pose = {{ 0.40f, 0.0f, 4.15f}, -kPi * 0.5f};
            fp.vending_pose    = {{ 3.20f, 0.0f, 0.80f}, -kPi * 0.5f};
            fp.dryer_pose      = {{-3.20f, 0.0f, 1.25f},  kPi * 0.5f};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{1.80f, 0.0f, 1.84f}, 0.0f});
            }
            fp.auntie_patrol_a = {-2.10f, 0.0f, 0.80f};
            fp.auntie_patrol_b = { 1.35f, 0.0f, 0.80f};
            fp.wet_sign_pos = {-1.40f, 0.0f, 2.30f};
            fp.ceiling_spots = {
                Vec3{-1.40f, 3.05f, 1.10f},
                Vec3{ 1.15f, 3.05f, 0.85f},
                Vec3{-1.40f, 3.05f, 3.15f},
                Vec3{-1.40f, 3.05f, 3.85f},
                Vec3{ 0.00f, 3.05f, 0.65f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::NarrowCorridor: {
            // Elongated Hong Kong mall / subway alley strip with boomy tile echo!
            fp.reverb_scale = 1.48f;
            fp.zone_count = 1u;
            fp.zones[0] = {-1.60f, 1.60f, -3.60f, 3.80f};
            fp.has_window = false; // Authentic subterranean subway corridor
            fp.stall_count = rng.next_bool(0.55f) ? 2u : 1u;

            fp.add_wall({{ 0.00f, 0.0f, -3.60f}, 0.0f}, 1.60f, false);
            fp.add_wall({{ 0.00f, 0.0f,  3.80f}, kPi},  1.60f, true,
                        WallOpeningKind::Doorway, 0.0f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-1.60f, 0.0f,  0.10f},  kPi * 0.5f}, 3.70f, true);
            fp.add_wall({{ 1.60f, 0.0f,  0.10f}, -kPi * 0.5f}, 3.70f, false);

            fp.door_pose = {{0.0f, 0.0f, 3.80f}, 0.0f};
            fp.spawn_pos = {0.0f, 1.62f, 2.75f};
            fp.spawn_yaw = 0.0f;

            // Urinals hugging the long Right (+X) wall
            const uint8_t corr_n = fp.ultra_dense_urinals ? dense_n : std::min<uint8_t>(std_n, 4u);
            populate_single_urinal_bank({{1.60f, 0.0f, -0.15f}, -kPi * 0.5f}, corr_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose       = {{-1.60f, 0.0f, -0.35f},  kPi * 0.5f};
            fp.board_pose      = {{-1.60f, 0.0f,  1.25f},  kPi * 0.5f};
            fp.vending_pose    = {{-1.60f, 0.0f,  2.55f},  kPi * 0.5f};
            fp.stall_bank_pose = {{ 0.00f, 0.0f, -3.60f},  0.0f};
            fp.dryer_pose      = {{ 1.60f, 0.0f,  2.45f}, -kPi * 0.5f};

            fp.auntie_patrol_a = {0.0f, 0.0f, -1.75f};
            fp.auntie_patrol_b = {0.0f, 0.0f,  1.65f};
            fp.wet_sign_pos = {0.0f, 0.0f, 0.85f};
            fp.ceiling_spots = {
                Vec3{0.0f, 3.05f,  0.00f},
                Vec3{0.0f, 3.05f, -1.35f},
                Vec3{0.0f, 3.05f,  1.45f},
                Vec3{0.0f, 3.05f, -2.10f},
                Vec3{0.0f, 3.05f,  3.15f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::CenterIsland: {
            // Spacious mall/stadium restroom with freestanding back-to-back central plumbing island!
            fp.reverb_scale = 1.30f;
            fp.zone_count = 1u;
            fp.zones[0] = {-4.20f, 4.20f, -3.30f, 3.60f};
            fp.has_window = opt_window;
            fp.stall_count = rng.next_bool(0.50f) ? 3u : 2u;
            fp.has_center_island = true;
            fp.island_box = {-1.80f, 1.80f, -0.22f, 0.22f, 1.92f, true};

            fp.add_wall({{ 0.00f, 0.0f, -3.30f}, 0.0f}, 4.20f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        2.55f, 1.15f, 1.95f, 2.82f);
            fp.add_wall({{ 0.00f, 0.0f,  3.60f}, kPi}, 4.20f, true,
                        WallOpeningKind::Doorway, 0.0f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-4.20f, 0.0f,  0.15f},  kPi * 0.5f}, 3.45f, true);
            fp.add_wall({{ 4.20f, 0.0f,  0.15f}, -kPi * 0.5f}, 3.45f, false);

            fp.door_pose = {{0.0f, 0.0f, 3.60f}, 0.0f};
            fp.spawn_pos = {0.0f, 1.62f, 2.55f};
            fp.spawn_yaw = 0.0f;

            // Back-to-back urinals mounted on BOTH faces of the freestanding central island!
            if (fp.ultra_dense_urinals) {
                populate_single_urinal_bank({{0.0f, 0.0f,  0.22f}, 0.0f}, 4u, fp.urinal_spacing, 0u, 1.85f);
                populate_single_urinal_bank({{0.0f, 0.0f, -0.22f}, kPi},  2u, fp.urinal_spacing, 1u, 1.85f);
            } else {
                populate_single_urinal_bank({{0.0f, 0.0f,  0.22f}, 0.0f}, 3u, fp.urinal_spacing, 0u, 1.85f);
                populate_single_urinal_bank({{0.0f, 0.0f, -0.22f}, kPi},  2u, fp.urinal_spacing, 1u, 1.85f);
            }

            fp.sink_pose       = {{-4.20f, 0.0f,  0.80f},  kPi * 0.5f};
            fp.board_pose      = {{-4.20f, 0.0f,  2.40f},  kPi * 0.5f};
            fp.vending_pose    = {{ 4.20f, 0.0f,  1.85f}, -kPi * 0.5f};
            fp.stall_bank_pose = {{-0.55f, 0.0f, -3.30f},  0.0f};
            fp.dryer_pose      = {{ 4.20f, 0.0f, -0.45f}, -kPi * 0.5f};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{-2.35f, 0.0f, 3.04f}, 0.0f});
            }
            fp.auntie_patrol_a = {-2.65f, 0.0f, 1.65f};
            fp.auntie_patrol_b = { 2.65f, 0.0f, 1.65f};
            fp.wet_sign_pos = {-2.55f, 0.0f, 0.0f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f,  1.75f},
                Vec3{-2.85f, 3.05f,  0.30f},
                Vec3{ 2.85f, 3.05f,  0.30f},
                Vec3{ 0.00f, 3.05f, -1.45f},
                Vec3{ 0.00f, 3.05f,  2.95f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::CompactMixed: {
            // Cozy cafe/school mini-restroom: 2 urinals (or 5 dense micro-urinals) right beside an enclosed stall!
            fp.reverb_scale = 0.85f;
            fp.zone_count = 1u;
            fp.zones[0] = {-2.40f, 2.40f, -0.80f, 2.60f};
            fp.has_window = opt_window;
            fp.stall_count = 1u; // Always includes its signature enclosed stall!

            // Front wall yaw=pi -> world x=-0.95 is local u = +0.95!
            fp.add_wall({{ 0.00f, 0.0f, -0.80f}, 0.0f}, 2.40f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        -0.45f, 1.15f, 1.95f, 2.82f);
            fp.add_wall({{ 0.00f, 0.0f,  2.60f}, kPi}, 2.40f, true,
                        WallOpeningKind::Doorway, 0.95f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-2.40f, 0.0f,  0.90f},  kPi * 0.5f}, 1.70f, true);
            fp.add_wall({{ 2.40f, 0.0f,  0.90f}, -kPi * 0.5f}, 1.70f, false);

            fp.door_pose = {{-0.95f, 0.0f, 2.60f}, 0.0f};
            fp.spawn_pos = {-0.95f, 1.62f, 1.68f};
            fp.spawn_yaw = 0.0f;

            const uint8_t cm_n = fp.ultra_dense_urinals ? 5u : 2u;
            populate_single_urinal_bank({{-0.52f, 0.0f, -0.80f}, 0.0f}, cm_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose       = {{-2.40f, 0.0f, 0.90f},  kPi * 0.5f};
            fp.stall_bank_pose = {{ 2.40f, 0.0f, 0.05f}, -kPi * 0.5f};
            fp.board_pose      = {{ 2.40f, 0.0f, 1.25f}, -kPi * 0.5f};
            fp.vending_pose    = {{ 1.18f, 0.0f, 2.60f},  kPi};
            fp.dryer_pose      = {{ 0.22f, 0.0f, 2.60f},  kPi};

            fp.auntie_patrol_a = {-1.15f, 0.0f, 0.85f};
            fp.auntie_patrol_b = { 0.55f, 0.0f, 0.85f};
            fp.wet_sign_pos = {-0.30f, 0.0f, 0.95f};
            fp.ceiling_spots = {
                Vec3{-0.35f, 3.05f, 0.90f},
                Vec3{-0.95f, 3.05f, 0.20f},
                Vec3{ 0.35f, 3.05f, 0.35f},
                Vec3{-0.95f, 3.05f, 1.95f},
                Vec3{ 0.25f, 3.05f, 1.95f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::GrandHall: {
            // Spacious Grand Piano Salon with full walking clearance around the Concert Grand Piano!
            fp.reverb_scale = 1.36f;
            fp.zone_count = 1u;
            fp.zones[0] = {-5.20f, 3.40f, -0.60f, 4.40f};
            fp.has_window = opt_window;
            fp.stall_count = opt_stall_n;

            // Back wall center X=-0.90, half_len=4.30 -> world X=0 is local u = +0.90!
            // Front wall center X=-0.90, yaw=pi -> local +X is -X -> world X=0 is local u = -0.90!
            fp.add_wall({{-0.90f, 0.0f, -0.60f}, 0.0f}, 4.30f, false,
                        fp.has_window ? WallOpeningKind::ScenicWindow : WallOpeningKind::None,
                        0.90f, 1.65f, 1.95f, 2.82f);
            fp.add_wall({{-0.90f, 0.0f,  4.40f}, kPi}, 4.30f, true,
                        WallOpeningKind::Doorway, -0.90f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-5.20f, 0.0f,  1.90f},  kPi * 0.5f}, 2.50f, true);
            fp.add_wall({{ 3.40f, 0.0f,  1.90f}, -kPi * 0.5f}, 2.50f, false);

            fp.door_pose = {{0.0f, 0.0f, 4.40f}, 0.0f};
            fp.spawn_pos = {0.0f, 1.62f, 2.95f};
            fp.spawn_yaw = 0.0f;

            populate_single_urinal_bank({{0.0f, 0.0f, -0.60f}, 0.0f},
                                        fp.ultra_dense_urinals ? dense_n : std_n, fp.urinal_spacing, 0u, 1.85f);

            fp.sink_pose       = {{-5.20f, 0.0f, 1.35f},  kPi * 0.5f};
            fp.board_pose      = {{-5.20f, 0.0f, 2.85f},  kPi * 0.5f};
            fp.vending_pose    = {{ 3.40f, 0.0f, 2.55f}, -kPi * 0.5f};
            fp.stall_bank_pose = {{ 3.40f, 0.0f, 0.98f}, -kPi * 0.5f};
            fp.dryer_pose      = (fp.stall_count == 0u)
                ? Pose2D{{3.40f, 0.0f, 0.95f}, -kPi * 0.5f}
                : Pose2D{{1.45f, 0.0f, 4.40f}, kPi};

            fp.piano = make_piano_placement_at(PianoStyle::Grand, {{-2.92f, 0.0f, 2.25f}, 0.0f});
            fp.auntie_patrol_a = {-1.35f, 0.0f, 1.06f};
            fp.auntie_patrol_b = {fp.stall_count > 0u ? 1.45f : 2.05f, 0.0f, 1.06f};
            fp.wet_sign_pos = {-1.15f, 0.0f, 1.45f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f, 1.45f},
                Vec3{-2.65f, 3.05f, 1.10f},
                Vec3{ 1.35f, 3.05f, 0.55f},
                Vec3{-2.90f, 3.05f, 3.15f},
                Vec3{ 0.00f, 3.05f, 3.55f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }

        case FloorPlanKind::OpenScenic:
        default: {
            // Wide panoramic exterior scenic window / breezy gallery overlooking theme skyline/courtyard!
            fp.reverb_scale = 0.78f;
            fp.zone_count = 1u;
            fp.zones[0] = {-3.80f, 3.80f, -0.60f, 3.60f};
            fp.has_window = true; // Guaranteed wide panoramic scenic window!
            fp.stall_count = opt_stall_n;

            // Extra-wide panoramic window opening X in [-2.60, +2.60], Y in [1.56, 2.86]!
            fp.add_wall({{ 0.00f, 0.0f, -0.60f}, 0.0f}, 3.80f, false,
                        WallOpeningKind::ScenicWindow, 0.0f, 2.60f, 1.56f, 2.86f);
            fp.add_wall({{ 0.00f, 0.0f,  3.60f}, kPi}, 3.80f, true,
                        WallOpeningKind::Doorway, 0.0f, 0.55f, 0.0f, 2.20f);
            fp.add_wall({{-3.80f, 0.0f,  1.50f},  kPi * 0.5f}, 2.10f, true);
            fp.add_wall({{ 3.80f, 0.0f,  1.50f}, -kPi * 0.5f}, 2.10f, false);

            fp.door_pose = {{0.0f, 0.0f, 3.60f}, 0.0f};
            fp.spawn_pos = {0.0f, 1.62f, 2.35f};
            fp.spawn_yaw = 0.0f;

            // Lower supply pipe cleanly to y=1.51m right below panoramic window sill!
            populate_single_urinal_bank({{0.0f, 0.0f, -0.60f}, 0.0f},
                                        fp.ultra_dense_urinals ? dense_n : std_n, fp.urinal_spacing, 0u, 1.51f);

            fp.sink_pose       = {{-3.80f, 0.0f, 1.35f},  kPi * 0.5f};
            fp.board_pose      = {{-3.80f, 0.0f, 2.75f},  kPi * 0.5f};
            fp.vending_pose    = {{ 3.80f, 0.0f, 2.45f}, -kPi * 0.5f};
            fp.stall_bank_pose = {{ 3.80f, 0.0f, 0.98f}, -kPi * 0.5f};
            fp.dryer_pose      = (fp.stall_count == 0u)
                ? Pose2D{{3.80f, 0.0f, 0.95f}, -kPi * 0.5f}
                : Pose2D{{1.65f, 0.0f, 3.60f}, kPi};

            if (opt_upright) {
                fp.piano = make_piano_placement_at(PianoStyle::Upright, {{-2.05f, 0.0f, 3.04f}, 0.0f});
            }
            fp.auntie_patrol_a = {-2.35f, 0.0f, 1.06f};
            fp.auntie_patrol_b = {fp.stall_count > 0u ? 1.85f : 2.35f, 0.0f, 1.06f};
            fp.wet_sign_pos = {-1.25f, 0.0f, 1.45f};
            fp.ceiling_spots = {
                Vec3{ 0.00f, 3.05f, 1.45f},
                Vec3{-1.60f, 3.05f, 0.55f},
                Vec3{ 1.60f, 3.05f, 0.55f},
                Vec3{-2.05f, 3.05f, 1.65f},
                Vec3{ 0.00f, 3.05f, 2.85f}
            };
            fp.ceiling_spot_count = 5u;
            break;
        }
    }

    // Register solid interior obstacles directly from canonical fixture frames so collision matches visuals 1:1
    if (fp.has_center_island) {
        fp.obstacles[fp.obstacle_count++] = fp.island_box;
    }
    // Sink counter depth [0.0..0.58], Vending depth [0.0..0.72]
    fp.add_obstacle_local(fp.sink_pose,    {-0.95f, 0.0f, 0.0f}, {0.95f, 0.90f, 0.58f});
    fp.add_obstacle_local(fp.vending_pose, {-0.52f, 0.0f, 0.0f}, {0.52f, 2.10f, 0.72f});
    if (fp.stall_count > 0u) {
        const float shw = 0.5f * static_cast<float>(fp.stall_count) * 0.86f;
        fp.add_obstacle_local(fp.stall_bank_pose, {-shw, 0.0f, 0.0f}, {shw, 2.15f, 1.16f});
    }
    if (fp.piano.style != PianoStyle::None) {
        fp.add_obstacle_local(fp.piano.pose, fp.piano.body_min, fp.piano.body_max);
    }

    fp.recompute_bounds();
    return fp;
}

// Pure headless urinal half-width lookup matching mesh_builder.hpp 1:1
[[nodiscard]] inline float urinal_slot_half_width(
    UrinalStyle style,
    PorcelainSizeVariant size_variant) noexcept
{
    if (style == UrinalStyle::VintageTrough) return 0.385f;
    if (style == UrinalStyle::StandardPorcelain) {
        if (size_variant == PorcelainSizeVariant::Compact)   return 0.160f;
        if (size_variant == PorcelainSizeVariant::Oversized) return 0.290f;
    }
    return 0.225f;
}

// Compute exact world-space AABB for a privacy divider (normal or broken, pivoted at lower wall bracket y = 0.68 m)
inline void compute_divider_world_aabb(
    const UrinalDividerSpec& div,
    Vec3& out_min,
    Vec3& out_max) noexcept
{
    static constexpr float kPivotY = 0.68f;
    const float lx0 = -0.030f, lx1 = 0.030f;
    const float ly0 = div.broken ? 0.52f : 0.50f;
    const float ly1 = div.broken ? 1.58f : 1.66f;
    const float lz0 = -0.59f, lz1 = -0.04f;
    const float c = std::cos(div.tilt_z);
    const float s = std::sin(div.tilt_z);

    out_min = { 1e9f,  1e9f,  1e9f};
    out_max = {-1e9f, -1e9f, -1e9f};
    for (float lx : {lx0, lx1}) {
        for (float ly : {ly0, ly1}) {
            const float dy = ly - kPivotY;
            const float rx = lx * c - dy * s;
            const float ry = kPivotY + div.drop_y + lx * s + dy * c;
            for (float lz : {lz0, lz1}) {
                const Vec3 w = div.pose.to_world({rx, ry, lz});
                out_min.x = std::fmin(out_min.x, w.x);
                out_min.y = std::fmin(out_min.y, w.y);
                out_min.z = std::fmin(out_min.z, w.z);
                out_max.x = std::fmax(out_max.x, w.x);
                out_max.y = std::fmax(out_max.y, w.y);
                out_max.z = std::fmax(out_max.z, w.z);
            }
        }
    }
}

[[nodiscard]] inline bool aabb_overlap_3d(Vec3 a0, Vec3 a1, Vec3 b0, Vec3 b1, float pad = 0.0f) noexcept {
    return (a0.x < b1.x + pad && a1.x > b0.x - pad &&
            a0.y < b1.y + pad && a1.y > b0.y - pad &&
            a0.z < b1.z + pad && a1.z > b0.z - pad);
}

inline void pose_box_world_aabb(Pose2D pose, Vec3 bmin, Vec3 bmax, Vec3& out_min, Vec3& out_max) noexcept {
    out_min = { 1e9f, bmin.y,  1e9f};
    out_max = {-1e9f, bmax.y, -1e9f};
    for (float lx : {bmin.x, bmax.x}) {
        for (float lz : {bmin.z, bmax.z}) {
            const Vec3 w = pose.to_world({lx, 0.0f, lz});
            out_min.x = std::fmin(out_min.x, w.x);
            out_min.z = std::fmin(out_min.z, w.z);
            out_max.x = std::fmax(out_max.x, w.x);
            out_max.z = std::fmax(out_max.z, w.z);
        }
    }
}

// Strict headless check verifying a divider never intersects ANY adjacent urinal, side wall,
// solid obstacle (sink/vending/stalls/piano), wall hygiene board, or hand dryer!
[[nodiscard]] inline bool divider_clears_room(
    const FloorPlanSpec& fp,
    const UrinalDividerSpec& div,
    const UrinalStyle* slot_styles,
    const PorcelainSizeVariant* slot_sizes,
    uint8_t slot_count) noexcept
{
    Vec3 dmin{}, dmax{};
    compute_divider_world_aabb(div, dmin, dmax);
    if (dmin.y < 0.25f || dmax.y > fp.ceiling_y - 0.15f) return false;

    // 1. Must stay clear of every urinal bowl on all banks!
    const uint8_t n = std::min<uint8_t>(slot_count, fp.urinal_count);
    for (uint8_t i = 0; i < n; ++i) {
        const UrinalStyle st = slot_styles ? slot_styles[i] : UrinalStyle::StandardPorcelain;
        const PorcelainSizeVariant sz = slot_sizes ? slot_sizes[i] : PorcelainSizeVariant::Oversized;
        const float hw = urinal_slot_half_width(st, sz);
        Vec3 umin{}, umax{};
        pose_box_world_aabb(fp.urinal_poses[i], {-hw, 0.30f, -0.59f}, {hw, 1.56f, -0.10f}, umin, umax);
        if (aabb_overlap_3d(dmin, dmax, umin, umax, 0.020f)) {
            return false;
        }
    }

    // 2. Must stay clear of every non-mount room wall (side/opposite walls)
    const Vec3 div_fwd = div.pose.dir_to_world({0.0f, 0.0f, 1.0f});
    for (uint8_t wi = 0; wi < fp.wall_count; ++wi) {
        const auto& ws = fp.walls[wi];
        const Vec3 wall_n = ws.pose.dir_to_world({0.0f, 0.0f, 1.0f});
        // Skip the urinal bank's own rear mounting wall (same facing normal)
        if (dot(wall_n, div_fwd) > 0.85f) continue;
        // Transform all 4 XZ corners of divider AABB into wall local frame
        for (float wx : {dmin.x, dmax.x}) {
            for (float wz : {dmin.z, dmax.z}) {
                const Vec3 lp = ws.pose.to_local({wx, 0.0f, wz});
                if (std::fabs(lp.x) <= ws.half_len + 0.04f && lp.z < 0.035f && lp.z > -0.45f) {
                    return false;
                }
            }
        }
    }

    // 3. Must stay clear of solid fixtures/stalls/piano (skip freestanding center island mount wall)
    for (uint8_t oi = 0; oi < fp.obstacle_count; ++oi) {
        const auto& ob = fp.obstacles[oi];
        if (ob.is_island) continue;
        if (aabb_overlap_3d(dmin, dmax,
                            {ob.min_x, 0.0f, ob.min_z},
                            {ob.max_x, ob.y_max, ob.max_z}, 0.025f)) {
            return false;
        }
    }

    // 4. Must stay clear of Wall Hygiene Board & Hand Dryer
    Vec3 bmin{}, bmax{};
    pose_box_world_aabb(fp.board_pose, {-0.45f, 1.08f, 0.0f}, {0.45f, 2.04f, 0.12f}, bmin, bmax);
    if (aabb_overlap_3d(dmin, dmax, bmin, bmax, 0.025f)) return false;

    Vec3 hmin{}, hmax{};
    pose_box_world_aabb(fp.dryer_pose, {-0.18f, 1.02f, 0.0f}, {0.18f, 1.52f, 0.22f}, hmin, hmax);
    if (aabb_overlap_3d(dmin, dmax, hmin, hmax, 0.025f)) return false;

    return true;
}

// Populate privacy divider specs AFTER urinal styles & sizes are known, strictly clamping broken tilts inside bay envelope!
inline void populate_floor_plan_dividers(
    FloorPlanSpec& fp,
    const UrinalStyle* slot_styles,
    uint8_t slot_count,
    Pcg32& rng,
    const PorcelainSizeVariant* slot_sizes = nullptr) noexcept
{
    fp.divider_count = 0u;
    if (fp.divider_state == DividerState::None || fp.ultra_dense_urinals || slot_count == 0u) {
        return;
    }
    const uint8_t n = std::min<uint8_t>(slot_count, fp.urinal_count);
    bool made_any_broken = false;

    for (uint8_t i = 0; i < n && fp.divider_count < FloorPlanSpec::kMaxDividers; ++i) {
        const bool same_next = (i + 1u < n) && (fp.urinal_bank_id[i] == fp.urinal_bank_id[i + 1u]);
        if (same_next) {
            const bool both_trough = (slot_styles[i] == UrinalStyle::VintageTrough &&
                                      slot_styles[i + 1u] == UrinalStyle::VintageTrough);
            if (!both_trough) {
                UrinalDividerSpec ds{};
                ds.pose.pos = (fp.urinal_poses[i].pos + fp.urinal_poses[i + 1u].pos) * 0.5f;
                ds.pose.yaw = fp.urinal_poses[i].yaw;
                if (fp.divider_state == DividerState::Broken && (rng.next_bool(0.65f) || !made_any_broken)) {
                    ds.broken = true;
                    const float sign = rng.next_bool(0.5f) ? 1.0f : -1.0f;
                    const float target_tilt = sign * rng.next_range_f(0.11f, 0.19f);
                    ds.drop_y = rng.next_range_f(-0.09f, -0.04f);

                    // Compute strict lateral bay clearance to both adjacent urinals around lower pivot y = 0.68 m!
                    const float sp = length(fp.urinal_poses[i + 1u].pos - fp.urinal_poses[i].pos);
                    const PorcelainSizeVariant sz_l = slot_sizes ? slot_sizes[i] : PorcelainSizeVariant::Oversized;
                    const PorcelainSizeVariant sz_r = slot_sizes ? slot_sizes[i + 1u] : PorcelainSizeVariant::Oversized;
                    const float hw_l = urinal_slot_half_width(slot_styles[i], sz_l);
                    const float hw_r = urinal_slot_half_width(slot_styles[i + 1u], sz_r);
                    // Positive tilt_z leans top (dy = +0.90) toward -X (slot i); negative leans top toward +X (slot i+1)
                    const float top_gap = (sign > 0.0f)
                        ? std::fmax(0.0f, 0.5f * sp - hw_l - 0.055f)
                        : std::fmax(0.0f, 0.5f * sp - hw_r - 0.055f);
                    const float max_sin = clamp_val(top_gap / 0.91f, 0.0f, 0.24f);
                    const float max_tilt = std::asin(max_sin);
                    ds.tilt_z = sign * std::fmin(std::fabs(target_tilt), max_tilt);

                    // Final full-room AABB verification (shrinks tilt smoothly if any side wall/board/stall is close)
                    for (int iter = 0; iter < 8; ++iter) {
                        if (divider_clears_room(fp, ds, slot_styles, slot_sizes, n)) break;
                        ds.tilt_z *= 0.65f;
                    }
                    if (!divider_clears_room(fp, ds, slot_styles, slot_sizes, n)) {
                        ds.tilt_z = 0.0f;
                        ds.drop_y = -0.05f;
                    }
                    made_any_broken = true;
                }
                fp.dividers[fp.divider_count++] = ds;
            }
        }
    }
}

} // namespace gp
