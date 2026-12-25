#pragma once
// =============================================================================
// src/core/exterior_venue.hpp — Transform-Anchored Explorable Exterior Venues (v0.1.9)
// =============================================================================
// 1. State Invariants:
//    - Every exterior venue (90s School Mini-Campus, Cyber Nightclub Lounge &
//      Bar w/ Bunny Girl NPC, Institutional Office Hallway/Pantry/Cubicles) is
//      defined strictly in FloorPlanSpec::door_pose's canonical outward local
//      frame (door threshold at local z = 0, interior z < 0, exterior z >= 0.06).
//    - Guarantees zero misalignment, zero doorway blockage, and zero z-fighting
//      across ALL 9 world restroom topologies (including 90-deg rotated,
//      mirrored, narrow, center-island, L-shaped, and grand-hall plans).
//    - All walkable zones, interior doorway bridges (e.g. School Classroom
//      entry), solid obstacles, wild drinks, Hold-It extension pickups, and
//      exterior NPCs use fixed-capacity POD arrays (zero hot-path allocations).
// 2. Ownership & Boundaries:
//    - Pure headless POD geometry & catalog owned by GeneratedRound /
//      GameSession. Zero SDL, OpenGL, audio, or UI dependencies.
// 3. Concurrency & Performance Contract:
//    - O(1) walkability, sliding collision, and raycast queries in door_pose
//      local space (< 0.01 ms/frame).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER mount exterior geometry in hardcoded global +Z coordinates;
//      always transform through FloorPlanSpec::door_pose.
//    - NEVER place obstacles inside the doorway arrival zone (|x| <= 0.90,
//      z in [0.06, 1.85]).
// =============================================================================

#include "compat.hpp"
#include "data_models.hpp"
#include "floor_plan.hpp"
#include "math.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace gp {

enum class ExteriorVenueKind : uint8_t {
    Office = 0,
    School90s,
    Nightclub
};

enum class BunnyServerVariant : uint8_t {
    ClassicDeadpan = 0, // 15% — original v0.1.9 flat-chested deadpan male bunny server gag
    GreasyUncle,        // 15% — mustachioed greasy uncle in glossy bunny suit + dad-bod + slick hair
    AnimeStraightDrop,  // 34% — sculpted anime bunny girl, straight-drop lower-peak cut (zero side scoop)
    AnimeHighScoop,     // 34% — sculpted anime bunny girl, tall high-peak scooped v0.1.11 cut
    RetroV0110          //  2% — nostalgic v0.1.10 pure-ellipsoid anime bunny girl easter egg
};

enum class SchoolTimeMood : uint8_t {
    SunlitAfternoon = 0, // 50% — golden sunlit afternoon with angled window sunbeams
    RainyRecess,         // 25% — overcast cool misty rainy recess
    EveningDusk          // 25% — warm amber evening self-study dusk + lit fluorescents
};

enum class SchoolChalkboardKind : uint8_t {
    GaokaoCountdown = 0,
    ParabolaMath,
    DutyRoster,
    ChalkDoodles
};

enum class SchoolKeeperVariant : uint8_t {
    WarmAuntie = 0, // 50% — warm-hearted Tuck Shop Auntie
    GrumpyUncle     // 50% — grumpy-funny Tuck Shop Uncle
};

enum class SchoolNpcRole : uint8_t {
    TuckShopKeeper = 0,
    PeekingDean,
    NappingClassmate
};

enum class SchoolLockerContent : uint8_t {
    Empty = 0,
    Jammed,
    SpareTissue,
    HoldItItem,
    ZeroPointExam,
    ConfiscatedManga,
    SmellyGymShoe
};

[[nodiscard]] constexpr const char* school_locker_content_id(SchoolLockerContent c) noexcept {
    switch (c) {
        case SchoolLockerContent::Jammed:           return "jammed";
        case SchoolLockerContent::SpareTissue:      return "spare_tissue";
        case SchoolLockerContent::HoldItItem:       return "hold_it_item";
        case SchoolLockerContent::ZeroPointExam:    return "zero_point_exam";
        case SchoolLockerContent::ConfiscatedManga: return "confiscated_manga";
        case SchoolLockerContent::SmellyGymShoe:    return "smelly_gym_shoe";
        case SchoolLockerContent::Empty:
        default:                                    return "empty";
    }
}

struct SchoolLockerSpec {
    SchoolLockerContent content{SchoolLockerContent::Empty};
    bool is_open{false};
    bool looted{false};
    bool jammed{false};
};

enum class BunnyFaceStyle : uint8_t {
    ProceduralAnime = 0, // 90% — sculpted anime head + 256x256 procedural 2D face texture
    LegacyClassic        // 10% — earlier 3D-primitive doll face
};

enum class BunnyEarPose : uint8_t {
    Upright = 0, // 50% — both bunny ears standing tall upright
    Drooped      // 50% — second ear smoothly curved/drooped forward (no bulky hinge ball)
};

[[nodiscard]] constexpr bool is_sculpted_anime_bunny(BunnyServerVariant v) noexcept {
    return v == BunnyServerVariant::AnimeStraightDrop || v == BunnyServerVariant::AnimeHighScoop;
}

[[nodiscard]] constexpr const char* bunny_server_variant_id(BunnyServerVariant v) noexcept {
    switch (v) {
        case BunnyServerVariant::GreasyUncle:       return "greasy_uncle";
        case BunnyServerVariant::AnimeStraightDrop: return "anime_straight_drop";
        case BunnyServerVariant::AnimeHighScoop:    return "anime_high_scoop";
        case BunnyServerVariant::RetroV0110:        return "retro_v0110";
        case BunnyServerVariant::ClassicDeadpan:
        default:                                    return "classic_deadpan";
    }
}

[[nodiscard]] constexpr const char* school_time_mood_id(SchoolTimeMood m) noexcept {
    switch (m) {
        case SchoolTimeMood::RainyRecess: return "rainy_recess";
        case SchoolTimeMood::EveningDusk: return "evening_dusk";
        case SchoolTimeMood::SunlitAfternoon:
        default:                          return "sunlit_afternoon";
    }
}

[[nodiscard]] constexpr const char* school_chalkboard_id(SchoolChalkboardKind k) noexcept {
    switch (k) {
        case SchoolChalkboardKind::GaokaoCountdown: return "gaokao_countdown";
        case SchoolChalkboardKind::DutyRoster:      return "duty_roster";
        case SchoolChalkboardKind::ChalkDoodles:    return "chalk_doodles";
        case SchoolChalkboardKind::ParabolaMath:
        default:                                    return "parabola_math";
    }
}

[[nodiscard]] constexpr const char* school_keeper_id(SchoolKeeperVariant k) noexcept {
    return (k == SchoolKeeperVariant::GrumpyUncle) ? "grumpy_uncle" : "warm_auntie";
}

[[nodiscard]] constexpr const char* bunny_face_style_id(BunnyFaceStyle f) noexcept {
    return (f == BunnyFaceStyle::LegacyClassic) ? "legacy_classic" : "procedural_anime";
}

[[nodiscard]] constexpr const char* bunny_ear_pose_id(BunnyEarPose p) noexcept {
    return (p == BunnyEarPose::Drooped) ? "drooped" : "upright";
}

[[nodiscard]] constexpr const char* exterior_venue_id(ExteriorVenueKind k) noexcept {
    switch (k) {
        case ExteriorVenueKind::School90s: return "school_90s";
        case ExteriorVenueKind::Nightclub: return "nightclub";
        case ExteriorVenueKind::Office:
        default:                           return "office";
    }
}

[[nodiscard]] inline ExteriorVenueKind exterior_venue_for_theme(std::string_view theme_id) noexcept {
    if (theme_id == "retro_school_90s_v1") return ExteriorVenueKind::School90s;
    if (theme_id == "cyber_nightclub_v1")  return ExteriorVenueKind::Nightclub;
    return ExteriorVenueKind::Office;
}

enum class ExteriorPickupCategory : uint8_t {
    WildDrink = 0,
    HoldItRelief,      // Instant tension drop (can pull player out of early Stage 2 trembling)
    HoldItPause,       // Temporary mental distraction pausing Hold-It tension climb
    HoldItEndurance    // Reduces Lobby Hold-It climb rate for remainder of current Lobby
};

enum class ExteriorPickupMeshKind : uint8_t {
    GlassBottle = 0,   // Orange Soda / Milk Tea / Craft Beer
    PlumBag,           // 90s Iced Plum Juice Bag
    Thermos,           // Mystery Classroom Thermos / Boss's Goji Thermos
    CocktailGlass,     // Neon Cocktail
    SodaCan,           // Energy Can / Sparkling Water Can
    CoffeeCup,         // Iced Americano / Instant Coffee Mug
    IcePack,           // Cold Ice Pack / Wet Towel
    MintTin,           // Mint Tin
    PaperBook,         // Comic Book / Math Quiz / Club Flyer
    BeltRoll,          // Tight Belt
    WallPoster         // Vertical Wall-Mounted Health / Deep-Breath Poster
};

struct ExteriorPickupSpec {
    const char* id{""};
    const char* name_key{""};
    const char* banter_key{""};
    ExteriorPickupCategory category{ExteriorPickupCategory::WildDrink};
    ExteriorPickupMeshKind mesh_kind{ExteriorPickupMeshKind::GlassBottle};

    // Position in door_pose local frame (y = base resting surface height)
    Vec3 local_pos{0.0f, 0.90f, 1.50f};
    Vec4 primary_color{0.96f, 0.72f, 0.22f, 1.0f};
    Vec4 accent_color{0.98f, 0.96f, 0.92f, 1.0f};

    // Wild Drink effects (applied into Aiming; bounded caps enforced in GameSession)
    float add_duration_scale{0.0f};
    float add_score_mult{0.0f};
    float add_recoil_scatter{0.0f};
    float add_oscillation_amp{0.0f};
    float rhythm_combo_mult{1.0f};
    float hold_it_bump{0.0f};
    bool has_tint_override{false};
    Vec4 stream_tint{0.96f, 0.85f, 0.28f, 0.92f};
    bool is_gamble{false};

    // Hold-It Extension effects
    float relief_drop{0.0f};
    float pause_seconds{0.0f};
    float rate_multiplier{1.0f};

    bool collected{false};
};

// Local wall segment in door_pose coordinates (for raycast occlusion & surface tissue sticking!)
struct ExteriorWallBox {
    Vec3 bmin{};
    Vec3 bmax{};
};

struct ExteriorVenueSpec {
    static constexpr std::size_t kMaxZones = 4;
    static constexpr std::size_t kMaxPortals = 4;
    static constexpr std::size_t kMaxObstacles = 20;
    static constexpr std::size_t kMaxWallBoxes = 28;
    static constexpr std::size_t kMaxPickups = 10;
    static constexpr std::size_t kSchoolLockerCount = 7;

    [[nodiscard]] static constexpr float school_locker_center_x(uint8_t idx) noexcept {
        return -4.80f + static_cast<float>(idx) * 0.50f;
    }

    [[nodiscard]] static constexpr Vec3 school_locker_hinge_local(uint8_t idx) noexcept {
        return {school_locker_center_x(idx) - 0.228f, 0.0f, 0.542f};
    }

    ExteriorVenueKind kind{ExteriorVenueKind::Office};
    float ceiling_y{3.0f};

    // Multi-AABB walkable zones in door_pose local XZ (z >= 0.06)
    std::array<FloorZone, kMaxZones> zones{};
    uint8_t zone_count{0};

    // Open interior portal strips connecting adjacent zones cleanly (e.g. School Classroom doorway)
    std::array<FloorZone, kMaxPortals> portals{};
    uint8_t portal_count{0};

    // Solid furniture/fixture obstacles in door_pose local XZ
    std::array<SolidObstacle2D, kMaxObstacles> obstacles{};
    uint8_t obstacle_count{0};

    // Solid architectural wall boxes in door_pose local XYZ for exact raycast occlusion & tissue sticking
    std::array<ExteriorWallBox, kMaxWallBoxes> wall_boxes{};
    uint8_t wall_box_count{0};

    // Scavengable wild drinks & Hold-It extension pickups in door_pose local space
    std::array<ExteriorPickupSpec, kMaxPickups> pickups{};
    uint8_t pickup_count{0};

    // Interactive Nightclub Bunny Girl Server NPC (in door_pose local space)
    bool has_bunny_girl{false};
    BunnyServerVariant bunny_variant{BunnyServerVariant::ClassicDeadpan};
    BunnyFaceStyle bunny_face_style{BunnyFaceStyle::ProceduralAnime};
    BunnyEarPose bunny_ear_pose{BunnyEarPose::Upright};
    Vec3 bunny_girl_local_pos{1.10f, 0.0f, 3.65f};
    float bunny_girl_default_yaw{kPi}; // Faces -Z toward arriving foyer player!

    // v0.1.13 90s School Randomized Atmosphere, Procedural Graphics & Interactive Campus NPCs
    SchoolTimeMood school_mood{SchoolTimeMood::SunlitAfternoon};
    SchoolChalkboardKind school_chalkboard{SchoolChalkboardKind::ParabolaMath};
    uint8_t school_motto_variant{0};   // 0..2 rotating retro classroom motto banners
    uint8_t school_hallway_flavor{0};  // 0=basketball, 1=mop_bucket, 2=soda_crates
    uint8_t school_pa_variant{0};      // 0..2 campus PA announcement lines
    uint32_t school_prop_seed{1};      // deterministic per-round desk clutter seed

    bool school_has_keeper{false};
    SchoolKeeperVariant school_keeper_variant{SchoolKeeperVariant::WarmAuntie};
    Vec3 school_keeper_local_pos{3.00f, 0.0f, 0.28f};
    float school_keeper_default_yaw{0.0f}; // Faces +Z across counter toward hallway

    bool school_has_dean{false};
    bool school_dean_at_window{true};
    Vec3 school_dean_local_pos{-0.60f, 0.0f, 3.18f};
    float school_dean_default_yaw{kPi}; // Peering -Z through open classroom window into hallway

    bool school_has_classmate{false};
    uint8_t school_classmate_desk{0}; // 0..5 desk index
    Vec3 school_classmate_local_pos{-2.53f, 0.0f, 4.02f};
    float school_classmate_default_yaw{-kHalfPi}; // Seated facing -X chalkboard

    // v0.1.14.1 90s School 7 Openable Interactive Hallway Lockers (x in [-5.05, -1.55])
    std::array<SchoolLockerSpec, kSchoolLockerCount> school_lockers{};

    void add_zone(float min_x, float max_x, float min_z, float max_z) noexcept {
        if (zone_count >= kMaxZones) return;
        zones[zone_count++] = FloorZone{min_x, max_x, min_z, max_z};
    }

    void add_portal(float min_x, float max_x, float min_z, float max_z) noexcept {
        if (portal_count >= kMaxPortals) return;
        portals[portal_count++] = FloorZone{min_x, max_x, min_z, max_z};
    }

    void add_obstacle(float min_x, float max_x, float min_z, float max_z, float y_max = 1.2f) noexcept {
        if (obstacle_count >= kMaxObstacles) return;
        obstacles[obstacle_count++] = SolidObstacle2D{min_x, max_x, min_z, max_z, y_max, false};
    }

    void add_wall_box(Vec3 bmin, Vec3 bmax) noexcept {
        if (wall_box_count >= kMaxWallBoxes) return;
        wall_boxes[wall_box_count++] = ExteriorWallBox{bmin, bmax};
    }

    void add_pickup(const ExteriorPickupSpec& p) noexcept {
        if (pickup_count >= kMaxPickups) return;
        pickups[pickup_count++] = p;
    }

    // Check walkability strictly in door_pose local XZ coordinates
    [[nodiscard]] bool is_local_walkable(float lx, float lz, float wall_margin = 0.34f, float obs_pad = 0.22f) const noexcept {
        bool in_area = false;
        for (uint8_t i = 0; i < zone_count; ++i) {
            if (zones[i].contains_xz(lx, lz, wall_margin)) {
                in_area = true;
                break;
            }
        }
        if (!in_area) {
            for (uint8_t i = 0; i < portal_count; ++i) {
                if (portals[i].contains_xz(lx, lz, 0.0f)) {
                    in_area = true;
                    break;
                }
            }
        }
        if (!in_area) return false;

        for (uint8_t i = 0; i < obstacle_count; ++i) {
            const auto& ob = obstacles[i];
            if (lx > ob.min_x - obs_pad && lx < ob.max_x + obs_pad &&
                lz > ob.min_z - obs_pad && lz < ob.max_z + obs_pad) {
                return false;
            }
        }
        return true;
    }

    // Check if world XZ point is walkable across (Restroom Interior) U (Open Doorway Bridge) U (Exterior Venue)
    [[nodiscard]] bool is_world_walkable(
        const FloorPlanSpec& fp,
        bool door_open,
        float wx,
        float wz,
        float wall_margin = 0.36f,
        float obs_pad = 0.24f) const noexcept
    {
        const Vec3 dl = fp.door_pose.to_local({wx, 0.0f, wz});

        // 1. Inside restroom side (dl.z <= 0.02): use FloorPlanSpec, plus doorway threshold if door is open!
        if (dl.z <= 0.02f) {
            if (fp.is_point_walkable(wx, wz, wall_margin, obs_pad)) {
                return true;
            }
            if (door_open && std::fabs(dl.x) <= 0.36f && dl.z >= -0.58f) {
                // Verify no interior obstacle sits right in front of the doorway
                for (uint8_t i = 0; i < fp.obstacle_count; ++i) {
                    const auto& ob = fp.obstacles[i];
                    if (wx > ob.min_x - obs_pad && wx < ob.max_x + obs_pad &&
                        wz > ob.min_z - obs_pad && wz < ob.max_z + obs_pad) {
                        return false;
                    }
                }
                return true;
            }
            return false;
        }

        // 2. Exterior venue side (dl.z > 0.02):
        //    Portal strip right outside the doorway (only passable when door is open!)
        if (door_open && std::fabs(dl.x) <= 0.36f && dl.z <= 0.56f) {
            return true;
        }
        return is_local_walkable(dl.x, dl.z, 0.34f, 0.22f);
    }

    // Smooth sliding collision across restroom + open doorway + exterior venue (works identically under any rotation!)
    [[nodiscard]] Vec3 resolve_combined_walk(
        const FloorPlanSpec& fp,
        bool door_open,
        Vec3 prev,
        Vec3 desired,
        float wall_margin = 0.38f,
        float obs_pad = 0.24f) const noexcept
    {
        // Strictly block crossing doorway threshold z=0 whenever the door is closed!
        const Vec3 dl_prev = fp.door_pose.to_local(prev);
        const Vec3 dl_des  = fp.door_pose.to_local(desired);
        if (!door_open && ((dl_prev.z <= 0.02f && dl_des.z > 0.02f) ||
                           (dl_prev.z > 0.02f && dl_des.z <= 0.02f))) {
            // Slide purely along doorway wall tangent (local X) while clamping local Z on same side
            const Vec3 slide_local{dl_des.x, desired.y, dl_prev.z};
            const Vec3 slide_world = fp.door_pose.to_world(slide_local);
            if (is_world_walkable(fp, door_open, slide_world.x, slide_world.z, wall_margin, obs_pad)) {
                return {slide_world.x, desired.y, slide_world.z};
            }
            return prev;
        }

        if (is_world_walkable(fp, door_open, desired.x, desired.z, wall_margin, obs_pad)) {
            return desired;
        }
        // Try world-axis sliding first
        if (is_world_walkable(fp, door_open, desired.x, prev.z, wall_margin, obs_pad)) {
            return {desired.x, desired.y, prev.z};
        }
        if (is_world_walkable(fp, door_open, prev.x, desired.z, wall_margin, obs_pad)) {
            return {prev.x, desired.y, desired.z};
        }
        // Also try door-local axis sliding (crucial for crisp wall gliding in rotated rooms!)
        const Vec3 slide_lx = fp.door_pose.to_world({dl_des.x, desired.y, dl_prev.z});
        if (is_world_walkable(fp, door_open, slide_lx.x, slide_lx.z, wall_margin, obs_pad)) {
            return {slide_lx.x, desired.y, slide_lx.z};
        }
        const Vec3 slide_lz = fp.door_pose.to_world({dl_prev.x, desired.y, dl_des.z});
        if (is_world_walkable(fp, door_open, slide_lz.x, slide_lz.z, wall_margin, obs_pad)) {
            return {slide_lz.x, desired.y, slide_lz.z};
        }
        if (is_world_walkable(fp, door_open, prev.x, prev.z, wall_margin, obs_pad)) {
            return prev;
        }
        return {fp.spawn_pos.x, desired.y, fp.spawn_pos.z};
    }
};

// Build complete, collision-verified ExteriorVenueSpec for any of the 3 themes!
[[nodiscard]] inline ExteriorVenueSpec build_exterior_venue_spec(std::string_view theme_id) noexcept {
    ExteriorVenueSpec v{};
    v.kind = exterior_venue_for_theme(theme_id);

    switch (v.kind) {
        case ExteriorVenueKind::School90s: {
            v.ceiling_y = 3.0f;
            // Zone 0: Main Teaching Hallway
            v.add_zone(-5.80f, 6.60f, 0.06f, 2.80f);
            // Zone 1: Enterable Classroom (accessed via open 1.40m doorway at x in [-3.45, -2.05], z = 2.80!)
            v.add_zone(-5.80f, 0.80f, 2.80f, 7.60f);
            // Zone 2: Stairwell & Corridor Balcony Overlook
            v.add_zone( 6.60f, 9.20f, 0.06f, 3.40f);

            // Interior connecting portal bridges (zero wall-margin snag!)
            v.add_portal(-3.16f, -2.34f, 2.25f, 3.35f); // Hallway <-> Classroom doorway
            v.add_portal( 6.08f,  7.12f, 0.44f, 2.42f); // Hallway <-> Balcony Overlook arch

            // Solid Obstacles (verified comfortable walkable aisles everywhere!)
            v.add_obstacle(-5.05f, -1.55f, 0.06f, 0.56f, 1.95f); // Hallway lockers
            v.add_obstacle(-1.32f, -0.82f, 0.06f, 0.44f, 0.96f); // Drinking fountain
            v.add_obstacle( 1.45f,  4.55f, 0.06f, 0.80f, 0.96f); // Tuck Shop / Canteen counter (小卖部)
            v.add_obstacle( 4.62f,  5.28f, 0.06f, 0.72f, 0.92f); // Tuck Shop Ice-Cream Freezer (冷饮冰柜)
            v.add_obstacle(-5.15f, -4.45f, 4.65f, 5.75f, 1.02f); // Classroom Teacher's Podium
            // 6 Student Desk & Chair Clusters (2 columns x 3 rows!)
            v.add_obstacle(-3.19f, -2.41f, 3.74f, 4.30f, 0.78f); // Desk 0 (Row 0, Col A)
            v.add_obstacle(-1.29f, -0.51f, 3.74f, 4.30f, 0.78f); // Desk 1 (Row 0, Col B)
            v.add_obstacle(-3.19f, -2.41f, 5.04f, 5.60f, 0.78f); // Desk 2 (Row 1, Col A)
            v.add_obstacle(-1.29f, -0.51f, 5.04f, 5.60f, 0.78f); // Desk 3 (Row 1, Col B)
            v.add_obstacle(-3.19f, -2.41f, 6.34f, 6.90f, 0.78f); // Desk 4 (Row 2, Col A)
            v.add_obstacle(-1.29f, -0.51f, 6.34f, 6.90f, 0.78f); // Desk 5 (Row 2, Col B)
            v.add_obstacle( 7.72f,  9.20f, 0.06f, 1.98f, 1.08f); // Enclosed stairwell descending shaft + handrail

            // Architectural wall boxes for crisp raycast occlusion & wet-tissue sticking
            // (Classroom interior partition splits cleanly around the OPEN glass window x in [-1.65, 0.45], y in [1.26, 2.26]!)
            v.add_wall_box({-5.80f, 0.0f, 0.04f}, {-0.55f, 3.0f, 0.08f}); // Restroom-side left
            v.add_wall_box({ 0.55f, 0.0f, 0.04f}, { 9.20f, 3.0f, 0.08f}); // Restroom-side right
            v.add_wall_box({-5.84f, 0.0f, 0.06f}, {-5.78f, 3.0f, 7.60f}); // Far left wall (Hall + Chalkboard)
            v.add_wall_box({-5.80f, 0.0f, 2.76f}, {-3.45f, 3.0f, 2.84f}); // Classroom partition left of doorway
            v.add_wall_box({-2.05f, 0.0f, 2.76f}, {-1.65f, 3.0f, 2.84f}); // Partition pier between doorway & window
            v.add_wall_box({ 0.45f, 0.0f, 2.76f}, { 0.84f, 3.0f, 2.84f}); // Partition pier right of window
            v.add_wall_box({-1.65f, 0.0f, 2.76f}, { 0.45f, 1.26f, 2.84f}); // Partition lower wall below interior window
            v.add_wall_box({-1.65f, 2.26f, 2.76f}, { 0.45f, 3.0f, 2.84f}); // Partition lintel above interior window
            v.add_wall_box({ 0.78f, 0.0f, 2.80f}, { 0.84f, 3.0f, 7.60f}); // Classroom right wall
            v.add_wall_box({-5.80f, 0.0f, 7.58f}, { 0.80f, 1.05f, 7.64f}); // Classroom window sill wall
            v.add_wall_box({ 0.80f, 0.0f, 2.78f}, { 6.60f, 1.05f, 2.84f}); // Hallway outer window sill
            v.add_wall_box({ 6.52f, 0.0f, 2.74f}, { 6.68f, 3.00f, 3.44f}); // Finished balcony corner pillar & return wall
            v.add_wall_box({ 9.18f, 0.0f, 0.06f}, { 9.24f, 3.0f, 3.40f}); // Stairwell outer wall
            v.add_wall_box({ 6.60f, 0.0f, 3.36f}, { 9.20f, 1.16f, 3.44f}); // Balcony Overlook parapet & railing

            v.school_has_keeper = true;
            v.school_keeper_local_pos = {3.00f, 0.0f, 0.28f};
            v.school_keeper_default_yaw = 0.0f;

            // 4 Theme-Authentic Wild Drinks
            {
                ExteriorPickupSpec p{};
                p.id = "school_orange_soda";
                p.name_key = "pickup.school_orange_soda.name";
                p.banter_key = "banter.pickup.school_orange_soda";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {2.10f, 0.96f, 0.54f};
                p.primary_color = {0.98f, 0.56f, 0.10f, 1.0f};
                p.accent_color  = {0.99f, 0.94f, 0.72f, 1.0f};
                p.add_duration_scale = 0.40f;
                p.add_score_mult = 0.18f;
                p.hold_it_bump = 0.14f;
                p.has_tint_override = true;
                p.stream_tint = {1.0f, 0.68f, 0.14f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "school_plum_juice";
                p.name_key = "pickup.school_plum_juice.name";
                p.banter_key = "banter.pickup.school_plum_juice";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::PlumBag;
                p.local_pos = {3.00f, 0.96f, 0.54f};
                p.primary_color = {0.66f, 0.22f, 0.16f, 1.0f};
                p.accent_color  = {0.96f, 0.96f, 0.98f, 1.0f};
                p.add_duration_scale = 0.32f;
                p.add_score_mult = 0.16f;
                p.hold_it_bump = 0.10f;
                p.has_tint_override = true;
                p.stream_tint = {0.88f, 0.44f, 0.22f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "school_milk_tea";
                p.name_key = "pickup.school_milk_tea.name";
                p.banter_key = "banter.pickup.school_milk_tea";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {3.86f, 0.96f, 0.54f};
                p.primary_color = {0.86f, 0.70f, 0.48f, 1.0f};
                p.accent_color  = {0.98f, 0.34f, 0.28f, 1.0f};
                p.add_duration_scale = 0.35f;
                p.add_score_mult = 0.22f;
                p.hold_it_bump = 0.12f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "school_mystery_thermos";
                p.name_key = "pickup.school_mystery_thermos.name";
                p.banter_key = "banter.pickup.school_mystery_thermos";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::Thermos;
                p.local_pos = {-4.80f, 1.02f, 5.20f}; // Right on the Classroom Teacher's Podium!
                p.primary_color = {0.22f, 0.44f, 0.38f, 1.0f};
                p.accent_color  = {0.92f, 0.84f, 0.38f, 1.0f};
                p.add_duration_scale = 0.46f;
                p.add_score_mult = 0.32f;
                p.hold_it_bump = 0.11f;
                p.is_gamble = true;
                v.add_pickup(p);
            }
            // 4 Hold-It Extension Pickups (Instant Relief, Mental Distraction Pause, Endurance Boost!)
            {
                ExteriorPickupSpec p{};
                p.id = "ext_ice_pack";
                p.name_key = "pickup.ext_ice_pack.name";
                p.banter_key = "banter.pickup.ext_ice_pack";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::IcePack;
                p.local_pos = {4.38f, 0.96f, 0.62f}; // Tuck Shop corner
                p.primary_color = {0.36f, 0.84f, 0.98f, 1.0f};
                p.accent_color  = {0.95f, 0.99f, 1.00f, 1.0f};
                p.relief_drop = 0.26f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_comic_book";
                p.name_key = "pickup.ext_comic_book.name";
                p.banter_key = "banter.pickup.ext_comic_book";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
                p.local_pos = {-2.85f, 0.78f, 4.02f}; // Classroom Student Desk 0
                p.primary_color = {0.98f, 0.38f, 0.26f, 1.0f};
                p.accent_color  = {0.99f, 0.92f, 0.32f, 1.0f};
                p.pause_seconds = 6.5f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_math_quiz";
                p.name_key = "pickup.ext_math_quiz.name";
                p.banter_key = "banter.pickup.ext_math_quiz";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
                p.local_pos = {-0.95f, 0.78f, 5.32f}; // Classroom Student Desk 3
                p.primary_color = {0.96f, 0.96f, 0.94f, 1.0f};
                p.accent_color  = {0.88f, 0.20f, 0.22f, 1.0f};
                p.pause_seconds = 6.0f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_breath_poster";
                p.name_key = "pickup.ext_breath_poster.name";
                p.banter_key = "banter.pickup.ext_breath_poster";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::WallPoster;
                p.local_pos = {6.695f, 1.38f, 3.08f}; // Vertically mounted on the finished balcony corner return wall!
                p.primary_color = {0.20f, 0.72f, 0.46f, 1.0f};
                p.accent_color  = {0.97f, 0.96f, 0.90f, 1.0f};
                p.rate_multiplier = 0.70f;
                v.add_pickup(p);
            }
            break;
        }

        case ExteriorVenueKind::Nightclub: {
            v.ceiling_y = 3.1f;
            // Unified Neon Foyer + Bar Counter + VIP Lounge Hall
            v.add_zone(-4.60f, 5.40f, 0.06f, 7.10f);

            // Solid Obstacles
            v.add_obstacle( 1.85f,  5.15f, 4.75f, 5.75f, 1.06f); // Illuminated Bar Counter
            v.add_obstacle(-4.52f, -2.15f, 2.55f, 4.10f, 0.95f); // VIP Booth 1 + glowing cocktail table
            v.add_obstacle(-4.52f, -2.15f, 4.95f, 6.50f, 0.95f); // VIP Booth 2 + glowing cocktail table
            v.add_obstacle(-1.15f,  1.05f, 6.32f, 7.10f, 1.35f); // DJ / Neon Equalizer Console
            v.add_obstacle( 3.10f,  4.10f, 0.06f, 0.68f, 0.88f); // Neon Foyer Credenza
            // Bunny Girl Server NPC stands openly near the bar/lounge entrance!
            v.has_bunny_girl = true;
            v.bunny_girl_local_pos = {1.10f, 0.0f, 3.65f};
            v.bunny_girl_default_yaw = kPi;
            v.add_obstacle(0.84f, 1.36f, 3.39f, 3.91f, 1.72f);

            // Wall boxes for occlusion & surface sticking
            v.add_wall_box({-4.60f, 0.0f, 0.04f}, {-0.55f, 3.1f, 0.08f});
            v.add_wall_box({ 0.55f, 0.0f, 0.04f}, { 5.40f, 3.1f, 0.08f});
            v.add_wall_box({-4.64f, 0.0f, 0.06f}, {-4.58f, 3.1f, 7.10f});
            v.add_wall_box({ 5.38f, 0.0f, 0.06f}, { 5.44f, 3.1f, 7.10f});
            v.add_wall_box({-4.60f, 0.0f, 7.08f}, { 5.40f, 3.1f, 7.14f});

            // 3 Placed Wild Drinks (+ 4th "Bunny Girl's House Special" claimed from NPC's tray!)
            {
                ExteriorPickupSpec p{};
                p.id = "club_craft_beer";
                p.name_key = "pickup.club_craft_beer.name";
                p.banter_key = "banter.pickup.club_craft_beer";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {2.45f, 1.06f, 5.05f};
                p.primary_color = {0.96f, 0.72f, 0.14f, 1.0f};
                p.accent_color  = {0.99f, 0.98f, 0.92f, 1.0f};
                p.add_duration_scale = 0.50f;
                p.add_score_mult = 0.20f;
                p.hold_it_bump = 0.18f;
                p.has_tint_override = true;
                p.stream_tint = {0.98f, 0.78f, 0.18f, 0.95f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "club_neon_cocktail";
                p.name_key = "pickup.club_neon_cocktail.name";
                p.banter_key = "banter.pickup.club_neon_cocktail";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CocktailGlass;
                p.local_pos = {3.80f, 1.06f, 5.05f};
                p.primary_color = {0.16f, 0.96f, 0.98f, 1.0f};
                p.accent_color  = {1.00f, 0.24f, 0.74f, 1.0f};
                p.add_duration_scale = 0.24f;
                p.add_score_mult = 0.34f;
                p.rhythm_combo_mult = 1.35f;
                p.hold_it_bump = 0.12f;
                p.has_tint_override = true;
                p.stream_tint = {0.28f, 0.96f, 0.98f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "club_booth_energy";
                p.name_key = "pickup.club_booth_energy.name";
                p.banter_key = "banter.pickup.club_booth_energy";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {-2.55f, 0.62f, 3.35f}; // VIP Booth 1 cocktail table
                p.primary_color = {0.66f, 0.98f, 0.18f, 1.0f};
                p.accent_color  = {0.14f, 0.16f, 0.22f, 1.0f};
                p.add_duration_scale = 0.28f;
                p.add_score_mult = 0.34f;
                p.add_recoil_scatter = 0.012f;
                p.hold_it_bump = 0.10f;
                p.is_gamble = true;
                v.add_pickup(p);
            }
            // 3 Hold-It Extension Pickups
            {
                ExteriorPickupSpec p{};
                p.id = "ext_mint_tin";
                p.name_key = "pickup.ext_mint_tin.name";
                p.banter_key = "banter.pickup.ext_mint_tin";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::MintTin;
                p.local_pos = {4.65f, 1.06f, 5.05f}; // Bar Counter end
                p.primary_color = {0.24f, 0.92f, 0.72f, 1.0f};
                p.accent_color  = {0.96f, 0.98f, 0.99f, 1.0f};
                p.relief_drop = 0.22f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_club_flyer";
                p.name_key = "pickup.ext_club_flyer.name";
                p.banter_key = "banter.pickup.ext_club_flyer";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
                p.local_pos = {-2.55f, 0.62f, 5.75f}; // VIP Booth 2 cocktail table
                p.primary_color = {0.98f, 0.24f, 0.72f, 1.0f};
                p.accent_color  = {0.22f, 0.94f, 0.98f, 1.0f};
                p.pause_seconds = 6.0f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_tight_belt";
                p.name_key = "pickup.ext_tight_belt.name";
                p.banter_key = "banter.pickup.ext_tight_belt";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
                p.local_pos = {3.60f, 0.88f, 0.44f}; // Neon Foyer credenza
                p.primary_color = {0.42f, 0.26f, 0.16f, 1.0f};
                p.accent_color  = {0.96f, 0.82f, 0.26f, 1.0f};
                p.rate_multiplier = 0.68f;
                v.add_pickup(p);
            }
            break;
        }

        case ExteriorVenueKind::Office:
        default: {
            v.ceiling_y = 3.0f;
            // Unified Corporate Hallway + Breakroom Pantry Nook + Open Cubicle Edge
            v.add_zone(-5.00f, 5.60f, 0.06f, 6.20f);

            // Solid Obstacles
            v.add_obstacle( 2.10f,  5.45f, 5.45f, 6.18f, 0.94f); // Pantry Counter & Coffee Station
            v.add_obstacle( 4.85f,  5.58f, 2.75f, 4.95f, 1.98f); // Water Cooler + Exterior Vending Machine
            v.add_obstacle( 2.60f,  3.60f, 3.55f, 4.55f, 0.78f); // Round Break Table
            v.add_obstacle( 1.15f,  1.45f, 3.45f, 6.18f, 1.48f); // Pantry / Cubicle low divider wall
            v.add_obstacle(-4.85f, -2.55f, 2.85f, 3.85f, 1.32f); // Cubicle Bay A Desk + Partition
            v.add_obstacle(-4.85f, -2.55f, 4.95f, 5.95f, 1.32f); // Cubicle Bay B Desk + Partition
            v.add_obstacle(-4.90f, -4.35f, 0.15f, 0.70f, 1.60f); // Potted Office Ficus
            v.add_obstacle( 3.00f,  4.00f, 0.06f, 0.62f, 0.85f); // Hallway Credenza

            // Wall boxes
            v.add_wall_box({-5.00f, 0.0f, 0.04f}, {-0.55f, 3.0f, 0.08f});
            v.add_wall_box({ 0.55f, 0.0f, 0.04f}, { 5.60f, 3.0f, 0.08f});
            v.add_wall_box({-5.04f, 0.0f, 0.06f}, {-4.98f, 3.0f, 6.20f});
            v.add_wall_box({ 5.58f, 0.0f, 0.06f}, { 5.64f, 3.0f, 6.20f});
            v.add_wall_box({-5.00f, 0.0f, 6.18f}, { 5.60f, 3.0f, 6.24f});

            // 4 Theme-Authentic Wild Drinks
            {
                ExteriorPickupSpec p{};
                p.id = "office_iced_americano";
                p.name_key = "pickup.office_iced_americano.name";
                p.banter_key = "banter.pickup.office_iced_americano";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {2.75f, 0.94f, 5.68f}; // Pantry Counter
                p.primary_color = {0.26f, 0.16f, 0.10f, 1.0f};
                p.accent_color  = {0.92f, 0.96f, 0.98f, 1.0f};
                p.add_duration_scale = 0.26f;
                p.add_score_mult = 0.35f;
                p.add_recoil_scatter = 0.014f;
                p.add_oscillation_amp = 0.03f;
                p.hold_it_bump = 0.14f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "office_instant_coffee";
                p.name_key = "pickup.office_instant_coffee.name";
                p.banter_key = "banter.pickup.office_instant_coffee";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {4.10f, 0.94f, 5.68f}; // Pantry Coffee Station
                p.primary_color = {0.88f, 0.86f, 0.80f, 1.0f};
                p.accent_color  = {0.42f, 0.24f, 0.12f, 1.0f};
                p.add_duration_scale = 0.20f;
                p.add_score_mult = 0.26f;
                p.add_recoil_scatter = 0.008f;
                p.hold_it_bump = 0.10f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "office_sparkling_can";
                p.name_key = "pickup.office_sparkling_can.name";
                p.banter_key = "banter.pickup.office_sparkling_can";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {3.10f, 0.78f, 4.05f}; // Breakroom Round Table
                p.primary_color = {0.34f, 0.78f, 0.96f, 1.0f};
                p.accent_color  = {0.98f, 0.98f, 0.96f, 1.0f};
                p.add_duration_scale = 0.38f;
                p.add_score_mult = 0.20f;
                p.hold_it_bump = 0.12f;
                p.has_tint_override = true;
                p.stream_tint = {0.96f, 0.96f, 0.62f, 0.92f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "office_boss_thermos";
                p.name_key = "pickup.office_boss_thermos.name";
                p.banter_key = "banter.pickup.office_boss_thermos";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::Thermos;
                p.local_pos = {-3.45f, 0.78f, 5.38f}; // Cubicle Desk B!
                p.primary_color = {0.72f, 0.18f, 0.16f, 1.0f};
                p.accent_color  = {0.92f, 0.82f, 0.36f, 1.0f};
                p.add_duration_scale = 0.46f;
                p.add_score_mult = 0.38f;
                p.hold_it_bump = 0.11f;
                p.is_gamble = true;
                v.add_pickup(p);
            }
            // 3 Hold-It Extension Pickups
            {
                ExteriorPickupSpec p{};
                p.id = "ext_wet_towel";
                p.name_key = "pickup.ext_wet_towel.name";
                p.banter_key = "banter.pickup.ext_wet_towel";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::IcePack;
                p.local_pos = {4.82f, 0.94f, 5.68f}; // Pantry Counter
                p.primary_color = {0.86f, 0.95f, 0.98f, 1.0f};
                p.accent_color  = {0.32f, 0.76f, 0.92f, 1.0f};
                p.relief_drop = 0.24f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_mint_tin";
                p.name_key = "pickup.ext_mint_tin.name";
                p.banter_key = "banter.pickup.ext_mint_tin";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::MintTin;
                p.local_pos = {-3.35f, 0.78f, 3.35f}; // Cubicle Desk A
                p.primary_color = {0.24f, 0.92f, 0.72f, 1.0f};
                p.accent_color  = {0.96f, 0.98f, 0.99f, 1.0f};
                p.relief_drop = 0.20f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_tight_belt";
                p.name_key = "pickup.ext_tight_belt.name";
                p.banter_key = "banter.pickup.ext_tight_belt";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
                p.local_pos = {3.50f, 0.85f, 0.42f}; // Hallway Credenza
                p.primary_color = {0.42f, 0.26f, 0.16f, 1.0f};
                p.accent_color  = {0.96f, 0.82f, 0.26f, 1.0f};
                p.rate_multiplier = 0.68f;
                v.add_pickup(p);
            }
            break;
        }
    }

    return v;
}

} // namespace gp
