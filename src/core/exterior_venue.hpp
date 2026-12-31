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
#include "prng.hpp"
#include "urban_circuit.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace gp {

enum class ExteriorVenueKind : uint8_t {
    Office = 0,
    School90s,
    Nightclub,
    ComicCon,
    UrbanCircuit
};

enum class ExteriorEdition : uint8_t {
    Classic = 0, // 1/3 — Original compact v0.1.9-v0.1.14 exterior untouched
    MegaA,       // 1/3 — First large procedural Mega archetype
    MegaB        // 1/3 — Second distinct large procedural Mega archetype
};

[[nodiscard]] constexpr const char* exterior_edition_id(ExteriorEdition e) noexcept {
    switch (e) {
        case ExteriorEdition::MegaA: return "mega_a";
        case ExteriorEdition::MegaB: return "mega_b";
        case ExteriorEdition::Classic:
        default:                     return "classic";
    }
}

[[nodiscard]] constexpr const char* exterior_edition_loc_key(ExteriorVenueKind k, ExteriorEdition e) noexcept {
    if (k == ExteriorVenueKind::ComicCon)     return "venue.comic_con.mega";
    if (k == ExteriorVenueKind::UrbanCircuit) return "venue.urban_circuit.name";
    if (k == ExteriorVenueKind::School90s) {
        if (e == ExteriorEdition::MegaA) return "venue.school.mega_a";
        if (e == ExteriorEdition::MegaB) return "venue.school.mega_b";
        return "venue.school.classic";
    }
    if (k == ExteriorVenueKind::Nightclub) {
        if (e == ExteriorEdition::MegaA) return "venue.nightclub.mega_a";
        if (e == ExteriorEdition::MegaB) return "venue.nightclub.mega_b";
        return "venue.nightclub.classic";
    }
    if (e == ExteriorEdition::MegaA) return "venue.office.mega_a";
    if (e == ExteriorEdition::MegaB) return "venue.office.mega_b";
    return "venue.office.classic";
}

enum class MegaFacilityKind : uint8_t {
    None = 0,
    // Mega 90s School campus rooms
    Classroom,
    ScienceLab,
    ComputerRoom,
    Library,
    MusicArtRoom,
    TeachersOffice,
    Infirmary,
    CampusCanteen,
    // Mega Cyber Nightclub lounges/booths
    CocktailBar,
    RetroArcade,
    ChampagneVip,
    DjGearRoom,
    ChilloutSofa,
    NeonPhotoBooth,
    // Mega Institutional Office departments
    OpenCubicles,
    GlassConference,
    DirectorOffice,
    ServerRoom,
    ArchiveRoom,
    OfficePantry,
    PrintCopyRoom
};

[[nodiscard]] constexpr const char* mega_facility_id(MegaFacilityKind f) noexcept {
    switch (f) {
        case MegaFacilityKind::Classroom:       return "classroom";
        case MegaFacilityKind::ScienceLab:      return "science_lab";
        case MegaFacilityKind::ComputerRoom:    return "computer_room";
        case MegaFacilityKind::Library:         return "library";
        case MegaFacilityKind::MusicArtRoom:    return "music_art_room";
        case MegaFacilityKind::TeachersOffice:  return "teachers_office";
        case MegaFacilityKind::Infirmary:       return "infirmary";
        case MegaFacilityKind::CampusCanteen:   return "campus_canteen";
        case MegaFacilityKind::CocktailBar:     return "cocktail_bar";
        case MegaFacilityKind::RetroArcade:     return "retro_arcade";
        case MegaFacilityKind::ChampagneVip:    return "champagne_vip";
        case MegaFacilityKind::DjGearRoom:      return "dj_gear_room";
        case MegaFacilityKind::ChilloutSofa:    return "chillout_sofa";
        case MegaFacilityKind::NeonPhotoBooth:  return "neon_photo_booth";
        case MegaFacilityKind::OpenCubicles:    return "open_cubicles";
        case MegaFacilityKind::GlassConference: return "glass_conference";
        case MegaFacilityKind::DirectorOffice:  return "director_office";
        case MegaFacilityKind::ServerRoom:      return "server_room";
        case MegaFacilityKind::ArchiveRoom:     return "archive_room";
        case MegaFacilityKind::OfficePantry:    return "office_pantry";
        case MegaFacilityKind::PrintCopyRoom:   return "print_copy_room";
        case MegaFacilityKind::None:
        default:                                return "none";
    }
}

struct StairRamp {
    float min_x{0.0f};
    float max_x{0.0f};
    float min_z{0.0f};
    float max_z{0.0f};
    float y0{0.0f}; // Elevation at min_z (if along_z) or min_x (if !along_z)
    float y1{3.8f}; // Elevation at max_z (if along_z) or max_x (if !along_z)
    bool along_z{true};

    [[nodiscard]] constexpr float sample_t(float lx, float lz) const noexcept {
        const float span = along_z ? (max_z - min_z) : (max_x - min_x);
        if (span <= 1e-4f) return 0.0f;
        return clamp_val((along_z ? (lz - min_z) : (lx - min_x)) / span, 0.0f, 1.0f);
    }

    [[nodiscard]] constexpr float sample_y(float lx, float lz) const noexcept {
        return y0 + (y1 - y0) * sample_t(lx, lz);
    }

    [[nodiscard]] constexpr bool contains_xz(
        float lx, float lz, float end_pad = 0.28f, float side_margin = 0.18f) const noexcept
    {
        if (along_z) {
            return lx >= (min_x + side_margin) && lx <= (max_x - side_margin) &&
                   lz >= (min_z - end_pad) && lz <= (max_z + end_pad);
        }
        return lx >= (min_x - end_pad) && lx <= (max_x + end_pad) &&
               lz >= (min_z + side_margin) && lz <= (max_z - side_margin);
    }
};

struct MegaRoomRecord {
    float min_x{0.0f};
    float max_x{0.0f};
    float min_z{0.0f};
    float max_z{0.0f};
    float floor_y{0.0f};
    float ceiling_y{3.5f};
    float door_x{0.0f};
    float door_z{0.0f};
    uint8_t door_side{0};    // 0=-Z, 1=+Z, 2=-X, 3=+X
    uint8_t floor_index{0};  // 0=1F, 1=2F, 2=3F
    uint8_t wing_index{0};   // 0=West, 1=East, 2=North/South
    MegaFacilityKind facility{MegaFacilityKind::None};
};

enum class CoserZoneId : uint8_t {
    RestroomCorridor = 0,
    GrandConcourse,
    CommercialHall,
    ArtistAlley,
    CenterStagePlaza,
    FoodAndRest
};

enum class CoserPoseTag : uint8_t {
    IdleWave = 0,
    PhotoPose,
    TrayServe,
    ArmsCrossed,
    StageIdol,
    QueueWait
};

[[nodiscard]] constexpr const char* coser_zone_id(CoserZoneId z) noexcept {
    switch (z) {
        case CoserZoneId::GrandConcourse:   return "grand_concourse";
        case CoserZoneId::CommercialHall:   return "commercial_hall";
        case CoserZoneId::ArtistAlley:      return "artist_alley";
        case CoserZoneId::CenterStagePlaza: return "center_stage_plaza";
        case CoserZoneId::FoodAndRest:      return "food_and_rest";
        case CoserZoneId::RestroomCorridor:
        default:                            return "restroom_corridor";
    }
}

[[nodiscard]] constexpr const char* coser_pose_id(CoserPoseTag p) noexcept {
    switch (p) {
        case CoserPoseTag::PhotoPose:   return "photo_pose";
        case CoserPoseTag::TrayServe:   return "tray_serve";
        case CoserPoseTag::ArmsCrossed: return "arms_crossed";
        case CoserPoseTag::StageIdol:   return "stage_idol";
        case CoserPoseTag::QueueWait:   return "queue_wait";
        case CoserPoseTag::IdleWave:
        default:                        return "idle_wave";
    }
}

// Zero-coupling data-driven Coser placement entry (references CharacterRegistry ID)
struct CoserSlotSpec {
    const char* character_id{"anime_straight_drop"};
    const char* hover_key{"hover.coser.generic"};
    const char* dialogue_key{"banter.coser.generic.0"};
    const char* dialogue_alt_key{"banter.coser.generic.1"};
    const char* reply_prompt_key{"hud.coser_reply_generic"};
    const char* reply_banter_key{"banter.coser.reply.0"};
    CoserZoneId zone{CoserZoneId::GrandConcourse};
    CoserPoseTag pose{CoserPoseTag::IdleWave};
    Vec3 local_pos{0.0f, 0.0f, 12.0f};
    float default_yaw{kPi};
    bool is_crossdresser_gag{false};
    bool offers_drink_buff{false};
    const char* drink_gift_banter_key{""};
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
        case ExteriorVenueKind::School90s:    return "school_90s";
        case ExteriorVenueKind::Nightclub:    return "nightclub";
        case ExteriorVenueKind::ComicCon:     return "comic_con";
        case ExteriorVenueKind::UrbanCircuit: return "urban_circuit";
        case ExteriorVenueKind::Office:
        default:                              return "office";
    }
}

[[nodiscard]] inline ExteriorVenueKind exterior_venue_for_theme(std::string_view theme_id) noexcept {
    if (theme_id == "retro_school_90s_v1") return ExteriorVenueKind::School90s;
    if (theme_id == "cyber_nightclub_v1")  return ExteriorVenueKind::Nightclub;
    if (theme_id == "comic_con_v1")        return ExteriorVenueKind::ComicCon;
    if (theme_id == "urban_circuit_v1")    return ExteriorVenueKind::UrbanCircuit;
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
    bool queue_wild_split{false};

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

// Fixed-capacity 2D Uniform Spatial Grid for O(1) collision queries in mega-scale venues
struct ObstacleGrid2D {
    static constexpr int kCellsX = 24;
    static constexpr int kCellsZ = 24;
    static constexpr int kCellCap = 24;

    float min_x{-44.0f};
    float min_z{0.0f};
    float inv_cell_x{static_cast<float>(kCellsX) / 88.0f};
    float inv_cell_z{static_cast<float>(kCellsZ) / 84.0f};
    bool built{false};
    bool overflowed{false};
    std::array<uint8_t, static_cast<std::size_t>(kCellsX * kCellsZ)> counts{};
    std::array<uint8_t, static_cast<std::size_t>(kCellsX * kCellsZ * kCellCap)> indices{};

    void clear() noexcept {
        built = false;
        overflowed = false;
        counts.fill(0u);
    }

    [[nodiscard]] int cell_x(float x) const noexcept {
        const int c = static_cast<int>(std::floor((x - min_x) * inv_cell_x));
        return (c < 0) ? 0 : ((c >= kCellsX) ? (kCellsX - 1) : c);
    }

    [[nodiscard]] int cell_z(float z) const noexcept {
        const int c = static_cast<int>(std::floor((z - min_z) * inv_cell_z));
        return (c < 0) ? 0 : ((c >= kCellsZ) ? (kCellsZ - 1) : c);
    }

    void insert(uint8_t obs_idx, const SolidObstacle2D& ob, float max_pad = 0.35f) noexcept {
        const int x0 = cell_x(ob.min_x - max_pad);
        const int x1 = cell_x(ob.max_x + max_pad);
        const int z0 = cell_z(ob.min_z - max_pad);
        const int z1 = cell_z(ob.max_z + max_pad);
        for (int cz = z0; cz <= z1; ++cz) {
            for (int cx = x0; cx <= x1; ++cx) {
                const std::size_t cid = static_cast<std::size_t>(cz * kCellsX + cx);
                if (counts[cid] < kCellCap) {
                    indices[cid * kCellCap + counts[cid]] = obs_idx;
                    ++counts[cid];
                } else {
                    overflowed = true;
                }
            }
        }
    }
};

struct ExteriorVenueSpec {
    static constexpr std::size_t kMaxZones = 48;
    static constexpr std::size_t kMaxPortals = 48;
    static constexpr std::size_t kMaxStairs = 16;
    static constexpr std::size_t kMaxObstacles = 240;
    static constexpr std::size_t kMaxWallBoxes = 160;
    static constexpr std::size_t kMaxPickups = 24;
    static constexpr std::size_t kMaxCoserSlots = 16;
    static constexpr std::size_t kMaxRooms = 40;
    static constexpr std::size_t kSchoolLockerCount = 7;

    [[nodiscard]] static constexpr float school_locker_center_x(uint8_t idx) noexcept {
        return -4.80f + static_cast<float>(idx) * 0.50f;
    }

    [[nodiscard]] static constexpr Vec3 school_locker_hinge_local(uint8_t idx) noexcept {
        return {school_locker_center_x(idx) - 0.228f, 0.0f, 0.542f};
    }

    ExteriorVenueKind kind{ExteriorVenueKind::Office};
    ExteriorEdition edition{ExteriorEdition::Classic};
    uint64_t mega_seed{0};
    uint8_t mega_accent_palette{0}; // 0..2 neon palette / office sky lighting mood
    uint8_t mega_floor_count{1};
    uint8_t mega_rooms_per_wing{3}; // 3, 4, or 5 rolled deterministically per seed
    float ceiling_y{3.0f};

    // Multi-AABB walkable zones in door_pose local XZ (with per-zone floor_y & ceiling_y!)
    std::array<FloorZone, kMaxZones> zones{};
    uint8_t zone_count{0};

    // Open interior portal strips connecting adjacent zones cleanly at matching floor_y
    std::array<FloorZone, kMaxPortals> portals{};
    uint8_t portal_count{0};

    // Walkable multi-floor stair ramps connecting floor levels smoothly
    std::array<StairRamp, kMaxStairs> stairs{};
    uint8_t stair_count{0};

    // Solid furniture/fixture obstacles in door_pose local XZ + vertical [y_min, y_max]
    std::array<SolidObstacle2D, kMaxObstacles> obstacles{};
    uint8_t obstacle_count{0};

    // Solid architectural wall boxes in door_pose local XYZ for exact raycast occlusion & tissue sticking
    std::array<ExteriorWallBox, kMaxWallBoxes> wall_boxes{};
    uint8_t wall_box_count{0};

    // Scavengable wild drinks & Hold-It extension pickups in door_pose local space
    std::array<ExteriorPickupSpec, kMaxPickups> pickups{};
    uint8_t pickup_count{0};

    // v0.1.15.0 Data-driven Comic-Con CoserSlot table (zero-coupling CharacterRegistry IDs!)
    std::array<CoserSlotSpec, kMaxCoserSlots> coser_slots{};
    uint8_t coser_slot_count{0};

    // v0.1.15.1 Seed-driven procedural Mega room / facility table (single source of truth for 3D + tests!)
    std::array<MegaRoomRecord, kMaxRooms> rooms{};
    uint8_t room_count{0};

    // Fixed-capacity 2D spatial grid accelerating obstacle collision queries for mega-scale venues
    ObstacleGrid2D obstacle_grid{};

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

    [[nodiscard]] bool is_mega_edition() const noexcept {
        return kind != ExteriorVenueKind::ComicCon &&
               kind != ExteriorVenueKind::UrbanCircuit &&
               edition != ExteriorEdition::Classic;
    }

    void add_zone(float min_x, float max_x, float min_z, float max_z,
                  float floor_y = 0.0f, float ceil_y = 3.5f) noexcept {
        if (zone_count >= kMaxZones) return;
        zones[zone_count++] = FloorZone{min_x, max_x, min_z, max_z, floor_y, ceil_y};
    }

    void add_portal(float min_x, float max_x, float min_z, float max_z,
                    float floor_y = 0.0f, float ceil_y = 3.5f) noexcept {
        if (portal_count >= kMaxPortals) return;
        portals[portal_count++] = FloorZone{min_x, max_x, min_z, max_z, floor_y, ceil_y};
    }

    void add_stair(float min_x, float max_x, float min_z, float max_z,
                   float y0, float y1, bool along_z = true) noexcept {
        if (stair_count >= kMaxStairs) return;
        stairs[stair_count++] = StairRamp{min_x, max_x, min_z, max_z, y0, y1, along_z};
    }

    void add_obstacle(float min_x, float max_x, float min_z, float max_z,
                      float y_max = 1.2f, float y_min = 0.0f) noexcept {
        if (obstacle_count >= kMaxObstacles) return;
        obstacles[obstacle_count++] = SolidObstacle2D{min_x, max_x, min_z, max_z, y_max, false, y_min};
    }

    void add_wall_box(Vec3 bmin, Vec3 bmax) noexcept {
        if (wall_box_count >= kMaxWallBoxes) return;
        wall_boxes[wall_box_count++] = ExteriorWallBox{bmin, bmax};
    }

    void add_pickup(const ExteriorPickupSpec& p) noexcept {
        if (pickup_count >= kMaxPickups) return;
        pickups[pickup_count++] = p;
    }

    void add_coser_slot(const CoserSlotSpec& slot) noexcept {
        if (coser_slot_count >= kMaxCoserSlots) return;
        coser_slots[coser_slot_count++] = slot;
    }

    void add_room(const MegaRoomRecord& r) noexcept {
        if (room_count >= kMaxRooms) return;
        rooms[room_count++] = r;
    }

    void finalize_spatial_grid() noexcept {
        obstacle_grid.clear();
        if (obstacle_count == 0u || zone_count == 0u) return;
        float bx0 = zones[0].min_x, bx1 = zones[0].max_x;
        float bz0 = zones[0].min_z, bz1 = zones[0].max_z;
        for (uint8_t i = 1u; i < zone_count; ++i) {
            bx0 = std::fmin(bx0, zones[i].min_x);
            bx1 = std::fmax(bx1, zones[i].max_x);
            bz0 = std::fmin(bz0, zones[i].min_z);
            bz1 = std::fmax(bz1, zones[i].max_z);
        }
        for (uint8_t i = 0u; i < stair_count; ++i) {
            bx0 = std::fmin(bx0, stairs[i].min_x);
            bx1 = std::fmax(bx1, stairs[i].max_x);
            bz0 = std::fmin(bz0, stairs[i].min_z);
            bz1 = std::fmax(bz1, stairs[i].max_z);
        }
        const float span_x = std::fmax(4.0f, (bx1 - bx0) + 2.0f);
        const float span_z = std::fmax(4.0f, (bz1 - bz0) + 2.0f);
        obstacle_grid.min_x = bx0 - 1.0f;
        obstacle_grid.min_z = bz0 - 1.0f;
        obstacle_grid.inv_cell_x = static_cast<float>(ObstacleGrid2D::kCellsX) / span_x;
        obstacle_grid.inv_cell_z = static_cast<float>(ObstacleGrid2D::kCellsZ) / span_z;
        for (uint8_t i = 0u; i < obstacle_count; ++i) {
            obstacle_grid.insert(i, obstacles[i], 0.36f);
        }
        obstacle_grid.built = !obstacle_grid.overflowed;
    }

    // Multi-elevation 3D walkability query in door_pose local coordinates (supports floors & smooth stairs!)
    [[nodiscard]] bool query_local_floor_y(
        float lx, float lz, float cur_floor_y, float& out_floor_y,
        float wall_margin = 0.34f, float obs_pad = 0.22f) const noexcept
    {
        bool found = false;
        float best_y = cur_floor_y;
        float best_diff = 1e9f;
        bool on_active_stair = false;

        // 1. Walkable stair ramps (takes precedence when strictly inside ramp span within step tolerance!)
        for (uint8_t i = 0u; i < stair_count; ++i) {
            const auto& st = stairs[i];
            if (!st.contains_xz(lx, lz, 0.30f, 0.18f)) continue;
            const float sy = st.sample_y(lx, lz);
            const float diff = std::fabs(sy - cur_floor_y);
            if (diff <= 0.92f) {
                const float t = st.sample_t(lx, lz);
                const bool interior_ramp = (t > 0.005f && t < 0.995f);
                if (!found || (interior_ramp && !on_active_stair) ||
                    (interior_ramp == on_active_stair && diff < best_diff)) {
                    found = true;
                    best_y = sy;
                    best_diff = diff;
                    on_active_stair = interior_ramp;
                }
            }
        }

        // 2. Elevated floor zones & connecting doorway portals
        if (!on_active_stair) {
            for (uint8_t i = 0u; i < zone_count; ++i) {
                const auto& z = zones[i];
                if (!z.contains_xz(lx, lz, wall_margin)) continue;
                const float diff = std::fabs(z.floor_y - cur_floor_y);
                if (diff <= 0.78f && (!found || diff < best_diff)) {
                    found = true;
                    best_y = z.floor_y;
                    best_diff = diff;
                }
            }
            for (uint8_t i = 0u; i < portal_count; ++i) {
                const auto& p = portals[i];
                if (!p.contains_xz(lx, lz, 0.0f)) continue;
                const float diff = std::fabs(p.floor_y - cur_floor_y);
                if (diff <= 0.78f && (!found || diff < best_diff)) {
                    found = true;
                    best_y = p.floor_y;
                    best_diff = diff;
                }
            }
        }

        if (!found) return false;

        // 3. Vertical-band obstacle check (obstacles on Floor 2 never block Floor 1!)
        const float ply_lo = best_y + 0.08f;
        const float ply_hi = best_y + 1.75f;
        auto blocks = [&](const SolidObstacle2D& ob) noexcept -> bool {
            if (ob.y_max <= ply_lo || ob.y_min >= ply_hi) return false;
            return lx > ob.min_x - obs_pad && lx < ob.max_x + obs_pad &&
                   lz > ob.min_z - obs_pad && lz < ob.max_z + obs_pad;
        };

        if (obstacle_grid.built && obs_pad <= 0.36f) {
            const int cx = obstacle_grid.cell_x(lx);
            const int cz = obstacle_grid.cell_z(lz);
            const std::size_t cid = static_cast<std::size_t>(cz * ObstacleGrid2D::kCellsX + cx);
            const uint8_t cnt = obstacle_grid.counts[cid];
            const std::size_t base = cid * ObstacleGrid2D::kCellCap;
            for (uint8_t k = 0u; k < cnt; ++k) {
                if (blocks(obstacles[obstacle_grid.indices[base + k]])) return false;
            }
            out_floor_y = best_y;
            return true;
        }

        for (uint8_t i = 0u; i < obstacle_count; ++i) {
            if (blocks(obstacles[i])) return false;
        }
        out_floor_y = best_y;
        return true;
    }

    // Backward-compatible 2D check at ground floor (y = 0)
    [[nodiscard]] bool is_local_walkable(float lx, float lz, float wall_margin = 0.34f, float obs_pad = 0.22f) const noexcept {
        float dummy_y = 0.0f;
        return query_local_floor_y(lx, lz, 0.0f, dummy_y, wall_margin, obs_pad);
    }

    // Multi-elevation world check across (Restroom Interior y=0) U (Open Doorway Bridge) U (Multi-Floor Exterior)
    [[nodiscard]] bool is_world_walkable_3d(
        const FloorPlanSpec& fp,
        bool door_open,
        float wx,
        float wz,
        float cur_floor_y,
        float& out_floor_y,
        float wall_margin = 0.36f,
        float obs_pad = 0.24f) const noexcept
    {
        const Vec3 dl = fp.door_pose.to_local({wx, 0.0f, wz});

        // 1. Inside restroom side (dl.z <= 0.02): strictly ground floor (y = 0)
        if (dl.z <= 0.02f) {
            if (std::fabs(cur_floor_y) > 0.78f) return false;
            if (fp.is_point_walkable(wx, wz, wall_margin, obs_pad)) {
                out_floor_y = 0.0f;
                return true;
            }
            if (door_open && std::fabs(dl.x) <= 0.36f && dl.z >= -0.58f) {
                for (uint8_t i = 0; i < fp.obstacle_count; ++i) {
                    const auto& ob = fp.obstacles[i];
                    if (wx > ob.min_x - obs_pad && wx < ob.max_x + obs_pad &&
                        wz > ob.min_z - obs_pad && wz < ob.max_z + obs_pad) {
                        return false;
                    }
                }
                out_floor_y = 0.0f;
                return true;
            }
            return false;
        }

        // 2. Exterior venue side (dl.z > 0.02): doorway bridge on 1F + multi-floor exterior
        if (door_open && std::fabs(cur_floor_y) <= 0.60f && std::fabs(dl.x) <= 0.36f && dl.z <= 0.56f) {
            out_floor_y = 0.0f;
            return true;
        }
        return query_local_floor_y(dl.x, dl.z, cur_floor_y, out_floor_y, 0.34f, 0.22f);
    }

    [[nodiscard]] bool is_world_walkable(
        const FloorPlanSpec& fp,
        bool door_open,
        float wx,
        float wz,
        float wall_margin = 0.36f,
        float obs_pad = 0.24f) const noexcept
    {
        float dummy_y = 0.0f;
        return is_world_walkable_3d(fp, door_open, wx, wz, 0.0f, dummy_y, wall_margin, obs_pad);
    }

    // Smooth 3D sliding collision across restroom + open doorway + multi-floor exterior + stairs!
    [[nodiscard]] Vec3 resolve_combined_walk_3d(
        const FloorPlanSpec& fp,
        bool door_open,
        Vec3 prev,
        Vec3 desired,
        float cur_floor_y,
        float& out_floor_y,
        float wall_margin = 0.38f,
        float obs_pad = 0.24f) const noexcept
    {
        out_floor_y = cur_floor_y;
        const Vec3 dl_prev = fp.door_pose.to_local(prev);
        const Vec3 dl_des  = fp.door_pose.to_local(desired);
        if (!door_open && std::fabs(cur_floor_y) <= 0.65f &&
            ((dl_prev.z <= 0.02f && dl_des.z > 0.02f) ||
             (dl_prev.z > 0.02f && dl_des.z <= 0.02f))) {
            const Vec3 slide_local{dl_des.x, desired.y, dl_prev.z};
            const Vec3 slide_world = fp.door_pose.to_world(slide_local);
            float fy = cur_floor_y;
            if (is_world_walkable_3d(fp, door_open, slide_world.x, slide_world.z, cur_floor_y, fy, wall_margin, obs_pad)) {
                out_floor_y = fy;
                return {slide_world.x, desired.y, slide_world.z};
            }
            return prev;
        }

        float fy = cur_floor_y;
        if (is_world_walkable_3d(fp, door_open, desired.x, desired.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return desired;
        }
        if (is_world_walkable_3d(fp, door_open, desired.x, prev.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return {desired.x, desired.y, prev.z};
        }
        if (is_world_walkable_3d(fp, door_open, prev.x, desired.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return {prev.x, desired.y, desired.z};
        }
        const Vec3 slide_lx = fp.door_pose.to_world({dl_des.x, desired.y, dl_prev.z});
        if (is_world_walkable_3d(fp, door_open, slide_lx.x, slide_lx.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return {slide_lx.x, desired.y, slide_lx.z};
        }
        const Vec3 slide_lz = fp.door_pose.to_world({dl_prev.x, desired.y, dl_des.z});
        if (is_world_walkable_3d(fp, door_open, slide_lz.x, slide_lz.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return {slide_lz.x, desired.y, slide_lz.z};
        }
        if (is_world_walkable_3d(fp, door_open, prev.x, prev.z, cur_floor_y, fy, wall_margin, obs_pad)) {
            out_floor_y = fy;
            return prev;
        }
        out_floor_y = 0.0f;
        return {fp.spawn_pos.x, desired.y, fp.spawn_pos.z};
    }

    // Backward-compatible 2D wrapper
    [[nodiscard]] Vec3 resolve_combined_walk(
        const FloorPlanSpec& fp,
        bool door_open,
        Vec3 prev,
        Vec3 desired,
        float wall_margin = 0.38f,
        float obs_pad = 0.24f) const noexcept
    {
        float dummy_y = 0.0f;
        return resolve_combined_walk_3d(fp, door_open, prev, desired, 0.0f, dummy_y, wall_margin, obs_pad);
    }
};

// Build complete, collision-verified ExteriorVenueSpec for any theme & edition!
// (Classic preserves original compact exterior untouched; MegaA/MegaB build procedural mega layouts!)
[[nodiscard]] inline ExteriorVenueSpec build_exterior_venue_spec(
    std::string_view theme_id,
    ExteriorEdition edition = ExteriorEdition::Classic,
    uint64_t mega_seed = 0ULL) noexcept;

} // namespace gp

#include "mega_venue_layout.hpp"

namespace gp {

[[nodiscard]] inline ExteriorVenueSpec build_exterior_venue_spec(
    std::string_view theme_id,
    ExteriorEdition edition,
    uint64_t mega_seed) noexcept
{
    ExteriorVenueSpec v{};
    v.kind = exterior_venue_for_theme(theme_id);
    v.edition = (v.kind == ExteriorVenueKind::ComicCon || v.kind == ExteriorVenueKind::UrbanCircuit)
        ? ExteriorEdition::Classic
        : edition;
    v.mega_seed = mega_seed;

    if (v.kind != ExteriorVenueKind::ComicCon &&
        v.kind != ExteriorVenueKind::UrbanCircuit &&
        edition != ExteriorEdition::Classic) {
        if (v.kind == ExteriorVenueKind::School90s) {
            detail_mega_layout::populate_mega_school_layout(v, edition, mega_seed);
        } else if (v.kind == ExteriorVenueKind::Nightclub) {
            detail_mega_layout::populate_mega_nightclub_layout(v, edition, mega_seed);
        } else {
            detail_mega_layout::populate_mega_office_layout(v, edition, mega_seed);
        }
        v.finalize_spatial_grid();
        return v;
    }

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

        case ExteriorVenueKind::ComicCon: {
            // =================================================================
            // MEGA COMIC-CON EXHIBITION HALL (84m x 82m footprint, 14.5m ceiling!)
            //   Zone 5: Restroom Wing Corridor      x in [-10, 10], z in [0.06, 8.60]
            //   Zone 1: Grand Concourse & Check-In  x in [-42, 42], z in [8.50, 22.0]
            //   Zone 2: Main Exhibition Hall        x in [-42, 42], z in [22.0, 56.0]
            //           (West Commercial A1-A4 + East Artist Alley B1-B6)
            //   Zone 3: Center Stage & Photo Plaza  x in [-24, 24], z in [56.0, 82.0]
            //   Zone 4: Food Court & Rest Wall      x in [-42,-24] & [24,42], z in [56, 82]
            // =================================================================
            v.ceiling_y = 14.5f;
            v.add_zone(-10.0f, 10.0f,  0.06f,  8.65f); // Zone 5: Convention Restroom Wing
            v.add_zone(-42.0f, 42.0f,  8.50f, 82.00f); // Mega Exhibition Hall Main Floor
            v.add_portal(-7.20f, 7.20f, 7.50f, 9.60f); // Wide Grand Portal connecting Corridor <-> Mega Hall

            // --- Zone 5 Obstacles: Restroom Queue & Luggage Rack (doorway |x|<=2.2 100% clear!) ---
            v.add_obstacle( 2.60f,  8.40f,  1.80f,  5.20f, 1.85f); // Restroom Stanchion Queue + Waiting Attendees
            v.add_obstacle(-9.20f, -5.60f,  1.20f,  4.80f, 1.95f); // Cosplay Prop & Luggage Drop Rack

            // --- Zone 1 Obstacles: Grand Concourse, Entry Arch, Ticket Gates, Weapon Check, Lockers, Swag ---
            v.add_obstacle( -6.80f,  -5.20f, 13.70f, 15.30f, 7.80f); // Welcome Arch West Pier
            v.add_obstacle(  5.20f,   6.80f, 13.70f, 15.30f, 7.80f); // Welcome Arch East Pier
            v.add_obstacle(-10.20f,  -8.60f, 12.10f, 13.10f, 2.60f); // West Map Directory Kiosk
            v.add_obstacle(  8.60f,  10.20f, 12.10f, 13.10f, 2.60f); // East Map Directory Kiosk
            v.add_obstacle(-34.50f, -18.50f, 11.40f, 16.40f, 1.35f); // Ticket Turnstile Gates & Zig-Zag Queue
            v.add_obstacle(-15.50f,  -9.60f, 17.80f, 20.10f, 1.10f); // Bag-Check & Prop Weapon Inspection Desk
            v.add_obstacle( 15.00f,  30.00f,  8.60f, 10.60f, 2.20f); // Cosplay Luggage Locker Bank
            v.add_obstacle( 16.50f,  28.50f, 16.80f, 19.20f, 1.00f); // Freebie / Swag-Bag Distribution Tables

            // --- Structural Steel I-Beam Columns (14m Grid; central promenade x in [-4, 4] stays wide open!) ---
            for (float cz : {22.0f, 38.0f, 54.0f, 68.0f}) {
                for (float cx : {-28.0f, -14.0f, 14.0f, 28.0f}) {
                    // Skip columns that would crowd the stage front-view at ( +-14, 68 )
                    if (cz > 65.0f && std::fabs(cx) < 16.0f) continue;
                    v.add_obstacle(cx - 0.55f, cx + 0.55f, cz - 0.55f, cz + 0.55f, 14.5f);
                }
            }

            // --- Zone 2W Obstacles: Commercial Booth Islands (A1-A4, generous 4.5m+ walkable aisles!) ---
            v.add_obstacle(-35.20f, -24.80f, 25.40f, 34.60f, 4.80f); // A1: Mecha & Figure Vitrine Pavilion
            v.add_obstacle(-20.40f,  -9.60f, 25.40f, 34.60f, 2.40f); // A2: Gacha / Capsule-Machine Corner
            v.add_obstacle(-35.20f, -24.80f, 40.40f, 50.60f, 3.60f); // A3: Indie Game Demo Island
            v.add_obstacle(-19.60f,  -9.00f, 40.40f, 49.60f, 3.40f); // A4: Maid-Cafe & Energy Sponsor Stall

            // --- Zone 2E Obstacles: Artist Alley / Doujin Rows (B1-B6: 6 double-sided blocks = 24 tables!) ---
            v.add_obstacle(  8.80f,  19.60f, 25.40f, 30.20f, 2.60f); // B1 Doujin Block
            v.add_obstacle( 24.40f,  35.60f, 25.40f, 30.20f, 2.60f); // B2 Doujin Block
            v.add_obstacle(  8.80f,  19.60f, 35.40f, 40.20f, 2.60f); // B3 Doujin Block
            v.add_obstacle( 24.40f,  35.60f, 35.40f, 40.20f, 2.60f); // B4 Doujin Block
            v.add_obstacle(  8.80f,  19.60f, 45.40f, 50.20f, 2.60f); // B5 Doujin Block
            v.add_obstacle( 24.40f,  35.60f, 45.40f, 50.20f, 2.60f); // B6 Doujin Block

            // --- Zone 3 Obstacles: Grand Center Stage, Speaker Towers, Crowd Barriers & Photo Tripods ---
            v.add_obstacle(-15.20f,  15.20f, 68.80f, 80.60f, 10.5f); // Elevated Main Stage Deck + Backdrop
            v.add_obstacle(-18.20f, -15.60f, 69.40f, 72.60f,  8.5f); // Left Line-Array Speaker Tower
            v.add_obstacle( 15.60f,  18.20f, 69.40f, 72.60f,  8.5f); // Right Line-Array Speaker Tower
            v.add_obstacle(-13.80f,  -2.20f, 65.80f, 66.50f,  1.25f); // Front Stage Crowd Barrier Left
            v.add_obstacle(  2.20f,  13.80f, 65.80f, 66.50f,  1.25f); // Front Stage Crowd Barrier Right
            v.add_obstacle( -9.60f,  -8.40f, 58.60f, 59.80f,  2.20f); // Photo Plaza Left Softbox & Tripod
            v.add_obstacle(  8.40f,   9.60f, 58.60f, 59.80f,  2.20f); // Photo Plaza Right Softbox & Tripod

            // --- Zone 4 Obstacles: West Food Court + East Vending Alley & Tired-Attendee Rest Wall ---
            v.add_obstacle(-41.80f, -37.20f, 57.60f, 63.20f, 3.20f); // Bubble Tea Stall
            v.add_obstacle(-41.80f, -37.20f, 64.60f, 70.20f, 3.20f); // Takoyaki Grill Stall
            v.add_obstacle(-41.80f, -37.20f, 71.60f, 77.20f, 3.20f); // Ramen Express Stall
            v.add_obstacle(-31.80f, -29.00f, 59.30f, 61.70f, 0.90f); // Food Court Dining Table 1
            v.add_obstacle(-31.80f, -29.00f, 66.30f, 68.70f, 0.90f); // Food Court Dining Table 2
            v.add_obstacle(-31.80f, -29.00f, 73.30f, 75.70f, 0.90f); // Food Court Dining Table 3
            v.add_obstacle( 39.40f,  41.80f, 57.60f, 70.20f, 2.25f); // Vending Alley (6 Glowing Machines)
            v.add_obstacle( 26.50f,  39.00f, 79.20f, 81.80f, 1.40f); // Tired-Attendee Rest Benches & Merch Bags

            // --- Architectural Wall Boxes for Raycast Occlusion & Surface Tissue Sticking ---
            v.add_wall_box({-10.00f, 0.0f,  0.04f}, { -0.55f,  4.2f,  0.08f}); // Restroom-side wall left
            v.add_wall_box({  0.55f, 0.0f,  0.04f}, { 10.00f,  4.2f,  0.08f}); // Restroom-side wall right
            v.add_wall_box({-10.08f, 0.0f,  0.06f}, { -9.96f,  4.2f,  8.65f}); // Corridor west wall
            v.add_wall_box({  9.96f, 0.0f,  0.06f}, { 10.08f,  4.2f,  8.65f}); // Corridor east wall
            v.add_wall_box({-42.00f, 0.0f,  8.42f}, { -7.50f, 14.5f,  8.56f}); // Main Hall south-west wall
            v.add_wall_box({  7.50f, 0.0f,  8.42f}, { 42.00f, 14.5f,  8.56f}); // Main Hall south-east wall
            v.add_wall_box({-42.10f, 0.0f,  8.50f}, {-41.96f, 14.5f, 82.00f}); // Main Hall west perimeter wall
            v.add_wall_box({ 41.96f, 0.0f,  8.50f}, { 42.10f, 14.5f, 82.00f}); // Main Hall east perimeter wall
            v.add_wall_box({-42.00f, 0.0f, 81.96f}, { 42.00f, 14.5f, 82.10f}); // Main Hall north perimeter wall

            // --- 8 Data-Driven Comic-Con CoserSlots (3 Existing Showcase/Bunny + 5 Original Comic-Con Cosers!) ---
            auto add_coser = [&](const CoserSlotSpec& slot) {
                v.add_coser_slot(slot);
                v.add_obstacle(slot.local_pos.x - 0.34f, slot.local_pos.x + 0.34f,
                               slot.local_pos.z - 0.34f, slot.local_pos.z + 0.34f, 1.85f);
            };
            // Slot 0: Suyue (Existing Showcase Coser) welcoming guests at Grand Concourse!
            add_coser({
                "suyue_sapphire",
                "hover.coser.suyue",
                "banter.coser.suyue.0",
                "banter.coser.suyue.1",
                "hud.coser_reply_photo",
                "banter.coser.suyue.reply",
                CoserZoneId::GrandConcourse,
                CoserPoseTag::IdleWave,
                {-2.80f, 0.0f, 12.20f},
                kPi - 0.25f,
                false, false, ""
            });
            // Slot 1: Seifuku Crossdresser "Senpai Kev" near Restroom Wing Queue!
            add_coser({
                "coser_sailor_bro",
                "hover.coser.sailor_bro",
                "banter.coser.sailor_bro.0",
                "banter.coser.sailor_bro.1",
                "hud.coser_reply_crossdresser",
                "banter.coser.sailor_bro.reply",
                CoserZoneId::RestroomCorridor,
                CoserPoseTag::QueueWait,
                {-3.20f, 0.0f, 5.40f},
                kPi + 0.40f,
                true, false, ""
            });
            // Slot 2: Cyber-Mecha Ronin "Zero-Blade" at Commercial A1 Mecha Pavilion!
            add_coser({
                "coser_cyber_swordsman",
                "hover.coser.cyber_ronin",
                "banter.coser.cyber_ronin.0",
                "banter.coser.cyber_ronin.1",
                "hud.coser_reply_weapon",
                "banter.coser.cyber_ronin.reply",
                CoserZoneId::CommercialHall,
                CoserPoseTag::ArmsCrossed,
                {-22.40f, 0.0f, 30.00f},
                kHalfPi,
                false, false, ""
            });
            // Slot 3: Maid-Cafe Crossdresser "Big Bro Sakura" at A4 Maid-Cafe Pop-Up (serves Moe Energy drink!)
            add_coser({
                "coser_maid_crossdresser",
                "hover.coser.maid_bro",
                "banter.coser.maid_bro.0",
                "banter.coser.maid_bro.1",
                "hud.coser_reply_maid",
                "banter.coser.maid_bro.reply",
                CoserZoneId::CommercialHall,
                CoserPoseTag::TrayServe,
                {-7.60f, 0.0f, 45.00f},
                kHalfPi,
                true, true, "banter.coser.maid_bro.gift"
            });
            // Slot 4: Linglong (Existing Showcase Coser) gracing the Artist Alley Central Promenade!
            add_coser({
                "linglong_azure",
                "hover.coser.linglong",
                "banter.coser.linglong.0",
                "banter.coser.linglong.1",
                "hud.coser_reply_photo",
                "banter.coser.linglong.reply",
                CoserZoneId::ArtistAlley,
                CoserPoseTag::PhotoPose,
                {6.80f, 0.0f, 37.80f},
                -kHalfPi,
                false, false, ""
            });
            // Slot 5: Silver-Haired Anime Bunny Girl (Existing Featured Coser) at Photography Plaza West!
            add_coser({
                "anime_straight_drop",
                "hover.coser.bunny_expo",
                "banter.coser.bunny_expo.0",
                "banter.coser.bunny_expo.1",
                "hud.coser_reply_photo",
                "banter.coser.bunny_expo.reply",
                CoserZoneId::CenterStagePlaza,
                CoserPoseTag::PhotoPose,
                {-5.20f, 0.0f, 60.80f},
                kPi + 0.25f,
                false, false, ""
            });
            // Slot 6: Magical-Girl Crossdresser "Uncle Starlight" at Photography Plaza East!
            add_coser({
                "coser_magical_uncle",
                "hover.coser.magical_uncle",
                "banter.coser.magical_uncle.0",
                "banter.coser.magical_uncle.1",
                "hud.coser_reply_crossdresser",
                "banter.coser.magical_uncle.reply",
                CoserZoneId::CenterStagePlaza,
                CoserPoseTag::PhotoPose,
                {5.20f, 0.0f, 60.80f},
                kPi - 0.25f,
                true, false, ""
            });
            // Slot 7: Starlight Neko Idol "Mimi" (New NPR Idol Coser) fronting the Grand Center Stage!
            add_coser({
                "coser_neko_idol",
                "hover.coser.neko_idol",
                "banter.coser.neko_idol.0",
                "banter.coser.neko_idol.1",
                "hud.coser_reply_idol",
                "banter.coser.neko_idol.reply",
                CoserZoneId::CenterStagePlaza,
                CoserPoseTag::StageIdol,
                {0.00f, 0.0f, 63.80f},
                kPi,
                false, false, ""
            });

            // --- 10 Collectible Comic-Con Wild Drinks & Hold-It Extension Pickups across All Zones! ---
            {
                ExteriorPickupSpec p{};
                p.id = "expo_moe_energy";
                p.name_key = "pickup.expo_moe_energy.name";
                p.banter_key = "banter.pickup.expo_moe_energy";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {-9.05f, 1.05f, 43.20f}; // A4 Maid-Cafe Counter
                p.primary_color = {1.00f, 0.42f, 0.74f, 1.0f};
                p.accent_color  = {1.00f, 0.96f, 0.98f, 1.0f};
                p.add_duration_scale = 0.42f;
                p.add_score_mult = 0.34f;
                p.rhythm_combo_mult = 1.35f;
                p.hold_it_bump = 0.12f;
                p.has_tint_override = true;
                p.stream_tint = {1.00f, 0.48f, 0.78f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "expo_bubble_tea";
                p.name_key = "pickup.expo_bubble_tea.name";
                p.banter_key = "banter.pickup.expo_bubble_tea";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {-37.25f, 1.04f, 60.40f}; // Food Court Bubble Tea Stall
                p.primary_color = {0.88f, 0.70f, 0.46f, 1.0f};
                p.accent_color  = {0.18f, 0.12f, 0.10f, 1.0f};
                p.add_duration_scale = 0.50f;
                p.add_score_mult = 0.24f;
                p.hold_it_bump = 0.15f;
                p.has_tint_override = true;
                p.stream_tint = {0.92f, 0.74f, 0.42f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "expo_ramune_soda";
                p.name_key = "pickup.expo_ramune_soda.name";
                p.banter_key = "banter.pickup.expo_ramune_soda";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {-37.25f, 1.04f, 67.40f}; // Food Court Takoyaki Stall
                p.primary_color = {0.26f, 0.86f, 0.98f, 1.0f};
                p.accent_color  = {0.98f, 0.99f, 1.00f, 1.0f};
                p.add_duration_scale = 0.36f;
                p.add_score_mult = 0.28f;
                p.add_recoil_scatter = 0.009f;
                p.hold_it_bump = 0.10f;
                p.has_tint_override = true;
                p.stream_tint = {0.36f, 0.90f, 1.00f, 0.92f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "expo_gacha_elixir";
                p.name_key = "pickup.expo_gacha_elixir.name";
                p.banter_key = "banter.pickup.expo_gacha_elixir";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CocktailGlass;
                p.local_pos = {-9.65f, 1.02f, 30.00f}; // A2 Gacha Prize Counter
                p.primary_color = {0.98f, 0.78f, 0.16f, 1.0f};
                p.accent_color  = {0.72f, 0.28f, 0.98f, 1.0f};
                p.add_duration_scale = 0.44f;
                p.add_score_mult = 0.42f;
                p.hold_it_bump = 0.11f;
                p.is_gamble = true;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "expo_vending_matcha";
                p.name_key = "pickup.expo_vending_matcha.name";
                p.banter_key = "banter.pickup.expo_vending_matcha";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {39.25f, 0.86f, 64.00f}; // East Vending Alley
                p.primary_color = {0.28f, 0.76f, 0.34f, 1.0f};
                p.accent_color  = {0.96f, 0.98f, 0.90f, 1.0f};
                p.add_duration_scale = 0.38f;
                p.add_score_mult = 0.22f;
                p.hold_it_bump = 0.08f;
                p.has_tint_override = true;
                p.stream_tint = {0.42f, 0.88f, 0.40f, 0.94f};
                v.add_pickup(p);
            }
            // 5 Hold-It Extension Pickups (Relief, Distraction Pause, Endurance!)
            {
                ExteriorPickupSpec p{};
                p.id = "ext_expo_cooling_patch";
                p.name_key = "pickup.ext_expo_cooling_patch.name";
                p.banter_key = "banter.pickup.ext_expo_cooling_patch";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::IcePack;
                p.local_pos = {22.50f, 0.94f, 17.90f}; // Zone 1 Swag-Bag Table
                p.primary_color = {0.30f, 0.84f, 1.00f, 1.0f};
                p.accent_color  = {0.96f, 0.99f, 1.00f, 1.0f};
                p.relief_drop = 0.28f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_expo_doujin_book";
                p.name_key = "pickup.ext_expo_doujin_book.name";
                p.banter_key = "banter.pickup.ext_expo_doujin_book";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
                p.local_pos = {14.20f, 0.84f, 25.55f}; // B1 Artist Alley Table
                p.primary_color = {0.96f, 0.34f, 0.56f, 1.0f};
                p.accent_color  = {1.00f, 0.94f, 0.36f, 1.0f};
                p.pause_seconds = 7.5f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_expo_map_pamphlet";
                p.name_key = "pickup.ext_expo_map_pamphlet.name";
                p.banter_key = "banter.pickup.ext_expo_map_pamphlet";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
                p.local_pos = {-12.50f, 1.04f, 18.80f}; // Prop Weapon Inspection Desk
                p.primary_color = {0.20f, 0.64f, 0.98f, 1.0f};
                p.accent_color  = {0.98f, 0.98f, 0.96f, 1.0f};
                p.pause_seconds = 6.5f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_expo_cosplay_belt";
                p.name_key = "pickup.ext_expo_cosplay_belt.name";
                p.banter_key = "banter.pickup.ext_expo_cosplay_belt";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
                p.local_pos = {33.00f, 0.62f, 79.40f}; // East Rest Wall Bench
                p.primary_color = {0.24f, 0.20f, 0.30f, 1.0f};
                p.accent_color  = {0.98f, 0.82f, 0.24f, 1.0f};
                p.rate_multiplier = 0.64f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_expo_mint_tin";
                p.name_key = "pickup.ext_expo_mint_tin.name";
                p.banter_key = "banter.pickup.ext_expo_mint_tin";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::MintTin;
                p.local_pos = {-30.40f, 0.84f, 67.50f}; // Food Court Dining Table 2
                p.primary_color = {0.22f, 0.94f, 0.72f, 1.0f};
                p.accent_color  = {0.96f, 0.99f, 0.99f, 1.0f};
                p.relief_drop = 0.26f;
                v.add_pickup(p);
            }
            break;
        }

        case ExteriorVenueKind::UrbanCircuit: {
            // =================================================================
            // 5th VENUE: "URBAN CIRCUIT" — Expanded 210m x 195m Metropolis
            //   - Restroom Entry Plaza:       x in [-22, 22], z in [0.06, 12.2]
            //   - 4 Wide Main Avenues (~26m ROW: 16m 4-lane asphalt + 5-6m sidewalks):
            //       South Ave: x in [-104, 104], z in [7.0, 33.0]
            //       North Ave: x in [-104, 104], z in [162.0, 193.0]
            //       West Ave:  x in [-104, -77], z in [7.0, 193.0]
            //       East Blvd: x in [77, 104],   z in [7.0, 193.0]
            //   - Central Cross-Plaza Promenades (18m wide):
            //       N-S Promenade: x in [-9.0, 9.0],   z in [31.5, 163.5]
            //       E-W Promenade: x in [-78.5, 78.5], z in [88.5, 106.5]
            //   - N-S Pedestrian Overpass over South Ave (y = 4.80m, zero pillars in traffic!)
            //   - Exit 8 Elevated Overpass Ramp: x in [-7.6, 7.6], z in [192.0, 224.0]
            //   - 8 Seamlessly Enterable Ground-Floor Shops carved into block podiums!
            // =================================================================
            v.ceiling_y = 160.0f; // Open metropolis sky for 85-145m skyscrapers!
            v.add_zone( -22.0f,  22.0f,   0.06f,  12.20f, 0.0f, 160.0f); // Restroom Entry Plaza
            v.add_zone(-104.0f, 104.0f,   7.00f,  33.00f, 0.0f, 160.0f); // South Avenue + Sidewalks
            v.add_zone(-104.0f, 104.0f, 162.00f, 193.00f, 0.0f, 160.0f); // North Avenue + Promenade
            v.add_zone(-104.0f, -77.0f,   7.00f, 193.00f, 0.0f, 160.0f); // West Avenue + Sidewalks
            v.add_zone(  77.0f, 104.0f,   7.00f, 193.00f, 0.0f, 160.0f); // East Boulevard + Sidewalks
            v.add_zone(  -9.0f,   9.0f,  31.50f, 163.50f, 0.0f, 160.0f); // Central N-S Promenade
            v.add_zone( -78.5f,  78.5f,  88.50f, 106.50f, 0.0f, 160.0f); // Central E-W Promenade
            v.add_zone(  -3.2f,   3.2f,   8.80f,  31.20f, 4.80f, 160.0f); // South Ave N-S Pedestrian Overpass Deck

            // Street-to-Promenade / Plaza / Overpass / Exit 8 connecting portals (zero wall-margin snags!)
            v.add_portal(-21.0f,  21.0f,   6.20f,  13.00f, 0.0f, 160.0f);
            v.add_portal( -8.4f,   8.4f,  30.50f,  34.50f, 0.0f, 160.0f);
            v.add_portal( -8.4f,   8.4f, 160.50f, 164.50f, 0.0f, 160.0f);
            v.add_portal(-80.0f, -75.5f,  89.20f, 105.80f, 0.0f, 160.0f);
            v.add_portal( 75.5f,  80.0f,  89.20f, 105.80f, 0.0f, 160.0f);
            v.add_portal( -7.8f,   7.8f, 191.00f, 194.20f, 0.0f, 160.0f);
            v.add_portal( -3.6f,  -2.4f,   9.00f,  11.20f, 4.80f, 160.0f);
            v.add_portal(  2.4f,   3.6f,  28.80f,  31.00f, 4.80f, 160.0f);

            // 8 Seamlessly Enterable Ground-Floor Shop Zones & Open Doorway Portals (Single Source of Truth!)
            for (const auto& sh : urban_layout::kUrbanShops) {
                v.add_zone(sh.min_x, sh.max_x, sh.min_z, sh.max_z, 0.0f, sh.ceil_y);
                v.add_portal(sh.portal_min_x, sh.portal_max_x, sh.portal_min_z, sh.portal_max_z, 0.0f, sh.ceil_y);
            }

            // Walkable Stair Ramps: Sidewalk-mounted Overpass Stairs (zero road blockage!) + Exit 8 Ramp
            v.add_stair(-11.5f, -3.2f,   8.80f,  11.40f, 0.0f, 4.80f, false); // South Entry Plaza Stair (up +X)
            v.add_stair(  3.2f, 11.5f,  28.60f,  31.20f, 4.80f, 0.0f, false); // Inner South Sidewalk Stair (down +X)
            v.add_stair( -7.6f,  7.6f, 192.00f, 224.00f, 0.0f, 5.20f, true);  // Exit 8 Elevated Overpass Ramp!

            // Street-level landmark & clue obstacles (doorway |x|<=3.0, z in [0.06, 8.2] strictly clear!)
            v.add_obstacle( 100.8f, 103.8f,  52.0f,  60.0f, 3.2f); // Bus Stop Shelter (East Blvd)
            v.add_obstacle(  41.8f,  46.2f, 187.0f, 191.0f, 3.4f); // Corner Pit-Stop Restroom Kiosk (North Ave)
            v.add_obstacle(  -8.4f,  -5.8f,  60.6f,  63.4f, 2.2f); // Clue 0: Gluttony Spilled Soda Vending Pile
            v.add_obstacle(  36.2f,  39.8f,  96.0f,  99.0f, 1.8f); // Clue 1: Greed Fenced Golden Coin Pit
            v.add_obstacle( -39.6f, -36.4f,  96.2f,  98.8f, 2.6f); // Clue 2: Pride Gilded Vanity Mirror Stall
            v.add_obstacle(-103.6f,-101.4f, 144.4f, 147.6f, 2.6f); // Clue 4: Sloth Brick Wall & Dead-End Escalator
            v.add_obstacle( 101.2f, 102.6f, 141.1f, 142.9f, 2.6f); // Clue 5: Envy '+1' Arcade Cabinet

            // Parked Static Street Cars along outer curbs (wide 16m 4-lane asphalt stays open & drivable!)
            v.add_obstacle(-66.0f, -61.6f,   9.6f,  11.7f, 1.5f);
            v.add_obstacle( 56.0f,  60.4f,   9.6f,  11.7f, 1.5f);
            v.add_obstacle(-58.0f, -53.6f, 183.4f, 185.5f, 1.5f);
            v.add_obstacle( 56.0f,  60.4f, 183.4f, 185.5f, 1.5f);
            v.add_obstacle(-100.4f, -98.3f,  74.0f,  78.4f, 1.5f);
            v.add_obstacle(  98.3f, 100.4f,  74.0f,  78.4f, 1.5f);

            // Interior Furniture & Counter Obstacles across all 8 Enterable Shops
            // Shop 0: PARABOLA MART 24H
            v.add_obstacle(-108.6f, -106.6f,  55.2f,  57.6f, 1.05f); // Checkout counter
            v.add_obstacle(-112.4f, -110.8f,  48.2f,  51.0f, 1.65f); // Snack aisle 1
            v.add_obstacle(-112.4f, -110.8f,  53.0f,  55.8f, 1.65f); // Snack aisle 2
            v.add_obstacle(-114.9f, -113.8f,  47.0f,  57.0f, 2.25f); // Refrigerated drink wall
            // Shop 1: NEON NOODLE LAB
            v.add_obstacle(-111.6f, -109.8f, 116.5f, 124.2f, 1.08f); // Ramen bar counter back
            v.add_obstacle(-109.8f, -106.8f, 122.8f, 124.2f, 1.08f); // Ramen bar counter wing
            // Shop 2: ARCADE 88
            v.add_obstacle( 106.5f,  114.5f, 126.4f, 127.8f, 2.05f); // North arcade cabinet bank
            v.add_obstacle( 106.5f,  114.5f, 114.2f, 115.6f, 2.05f); // South crane/claw machines
            v.add_obstacle( 109.6f,  112.4f, 119.0f, 123.0f, 1.95f); // Center cabinet & token island
            // Shop 3: DRIP & DRIFT CAFE
            v.add_obstacle( -19.4f,  -17.4f,  42.0f,  50.0f, 1.08f); // Espresso bar & pastry case
            v.add_obstacle( -13.4f,  -12.0f,  41.2f,  42.6f, 0.85f); // South window table
            v.add_obstacle( -13.4f,  -12.0f,  49.4f,  50.8f, 0.85f); // North window table
            // Shop 4: RELIEF PHARMACY
            v.add_obstacle(  17.4f,   19.4f,  42.2f,  49.8f, 1.05f); // Bright pharmacy counter
            v.add_obstacle(  12.5f,   14.5f,  41.8f,  43.2f, 1.60f); // South medicine aisle
            v.add_obstacle(  12.5f,   14.5f,  48.8f,  50.2f, 1.60f); // North medicine aisle
            // Shop 5: APEX DRIFT GARAGE
            v.add_obstacle(  64.4f,   66.4f, 122.0f, 131.5f, 1.05f); // Red tool chest & workbench
            v.add_obstacle(  68.5f,   72.5f, 120.4f, 122.0f, 1.50f); // South slick tire stack
            v.add_obstacle(  68.5f,   72.5f, 132.0f, 133.6f, 1.50f); // North slick tire stack
            // Shop 6: AKIBA CAPSULE & FIGURES
            v.add_obstacle( -19.6f,  -11.4f, 130.6f, 131.8f, 1.85f); // Capsule gachapon bank
            v.add_obstacle( -16.6f,  -14.8f, 123.0f, 124.8f, 1.65f); // South glass figure pedestal
            v.add_obstacle( -16.6f,  -14.8f, 127.2f, 129.0f, 1.65f); // North glass figure pedestal
            v.add_obstacle( -20.4f,  -18.8f, 121.0f, 125.2f, 1.05f); // Checkout counter
            // Shop 7: EXIT 8 BOOKS & VINYL
            v.add_obstacle( -25.6f,  -24.2f, 194.5f, 201.5f, 2.35f); // West walnut bookshelves
            v.add_obstacle( -15.8f,  -14.4f, 194.5f, 201.5f, 2.35f); // East walnut bookshelves
            v.add_obstacle( -22.6f,  -17.4f, 200.4f, 202.0f, 1.05f); // Vinyl listening counter

            // Architectural wall boxes for crisp raycast occlusion & surface tissue sticking
            v.add_wall_box({ -22.0f, 0.0f,   0.04f}, { -0.55f,  4.8f,   0.08f});
            v.add_wall_box({   0.55f, 0.0f,  0.04f}, { 22.0f,   4.8f,   0.08f});
            v.add_wall_box({ -77.0f, 0.0f,  33.0f}, { -21.0f,  58.0f,  88.5f}); // SW Inner Block Core
            v.add_wall_box({  21.0f, 0.0f,  33.0f}, {  77.0f,  68.0f,  88.5f}); // SE Inner Block Core
            v.add_wall_box({ -77.0f, 0.0f, 106.5f}, { -21.0f,  76.0f, 162.0f}); // NW Inner Block Core
            v.add_wall_box({   9.0f, 0.0f, 106.5f}, {  64.0f,  84.0f, 162.0f}); // NE Inner Block Core

            // =================================================================
            // 16 Interactive Gameplay Supplies Placed Inside All 8 Enterable Shops!
            // =================================================================
            // --- Shop 0: PARABOLA MART 24H (3 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_mart_coffee";
                p.name_key = "pickup.urban_mart_coffee.name";
                p.banter_key = "banter.pickup.urban_mart_coffee";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {-107.20f, 1.04f, 55.35f};
                p.primary_color = {0.22f, 0.14f, 0.09f, 1.0f};
                p.accent_color  = {0.16f, 0.84f, 0.62f, 1.0f};
                p.add_duration_scale = 0.36f;
                p.add_score_mult = 0.34f;
                p.hold_it_bump = 0.12f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "urban_mart_electrolyte";
                p.name_key = "pickup.urban_mart_electrolyte.name";
                p.banter_key = "banter.pickup.urban_mart_electrolyte";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {-113.65f, 1.02f, 51.80f};
                p.primary_color = {0.24f, 0.78f, 0.98f, 1.0f};
                p.accent_color  = {0.98f, 0.99f, 1.00f, 1.0f};
                p.add_duration_scale = 0.56f;
                p.add_score_mult = 0.22f;
                p.hold_it_bump = 0.14f;
                p.has_tint_override = true;
                p.stream_tint = {0.42f, 0.88f, 1.00f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_mart_gum";
                p.name_key = "pickup.ext_urban_mart_gum.name";
                p.banter_key = "banter.pickup.ext_urban_mart_gum";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::MintTin;
                p.local_pos = {-106.75f, 1.04f, 56.50f};
                p.primary_color = {0.22f, 0.94f, 0.72f, 1.0f};
                p.accent_color  = {0.98f, 0.99f, 1.00f, 1.0f};
                p.rate_multiplier = 0.68f;
                v.add_pickup(p);
            }
            // --- Shop 1: NEON NOODLE LAB (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_ramen_broth";
                p.name_key = "pickup.urban_ramen_broth.name";
                p.banter_key = "banter.pickup.urban_ramen_broth";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::Thermos;
                p.local_pos = {-109.65f, 1.06f, 119.20f};
                p.primary_color = {0.92f, 0.44f, 0.14f, 1.0f};
                p.accent_color  = {0.98f, 0.90f, 0.42f, 1.0f};
                p.add_duration_scale = 0.52f;
                p.add_score_mult = 0.40f;
                p.hold_it_bump = 0.15f;
                p.has_tint_override = true;
                p.stream_tint = {0.98f, 0.68f, 0.20f, 0.95f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_oolong_tea";
                p.name_key = "pickup.ext_urban_oolong_tea.name";
                p.banter_key = "banter.pickup.ext_urban_oolong_tea";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {-108.20f, 1.06f, 122.65f};
                p.primary_color = {0.58f, 0.34f, 0.14f, 1.0f};
                p.accent_color  = {0.96f, 0.88f, 0.62f, 1.0f};
                p.relief_drop = 0.26f;
                v.add_pickup(p);
            }
            // --- Shop 2: ARCADE 88 (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_arcade_energy";
                p.name_key = "pickup.urban_arcade_energy.name";
                p.banter_key = "banter.pickup.urban_arcade_energy";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {109.45f, 1.02f, 120.20f};
                p.primary_color = {0.16f, 0.92f, 0.98f, 1.0f};
                p.accent_color  = {0.98f, 0.22f, 0.72f, 1.0f};
                p.add_duration_scale = 0.32f;
                p.add_score_mult = 0.38f;
                p.rhythm_combo_mult = 1.40f;
                p.hold_it_bump = 0.11f;
                p.has_tint_override = true;
                p.stream_tint = {0.30f, 0.94f, 1.00f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "urban_arcade_soda";
                p.name_key = "pickup.urban_arcade_soda.name";
                p.banter_key = "banter.pickup.urban_arcade_soda";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {109.45f, 1.02f, 122.00f};
                p.primary_color = {0.98f, 0.34f, 0.62f, 1.0f};
                p.accent_color  = {0.98f, 0.94f, 0.32f, 1.0f};
                p.add_duration_scale = 0.26f;
                p.add_score_mult = 0.32f;
                p.hold_it_bump = 0.09f;
                v.add_pickup(p);
            }
            // --- Shop 3: DRIP & DRIFT CAFE (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_cafe_espresso";
                p.name_key = "pickup.urban_cafe_espresso.name";
                p.banter_key = "banter.pickup.urban_cafe_espresso";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {-17.25f, 1.06f, 45.20f};
                p.primary_color = {0.20f, 0.11f, 0.08f, 1.0f};
                p.accent_color  = {0.92f, 0.72f, 0.42f, 1.0f};
                p.add_duration_scale = 0.24f;
                p.add_score_mult = 0.48f;
                p.hold_it_bump = 0.11f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "urban_cafe_matcha";
                p.name_key = "pickup.urban_cafe_matcha.name";
                p.banter_key = "banter.pickup.urban_cafe_matcha";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
                p.local_pos = {-17.25f, 1.06f, 47.40f};
                p.primary_color = {0.36f, 0.74f, 0.40f, 1.0f};
                p.accent_color  = {0.96f, 0.94f, 0.86f, 1.0f};
                p.add_duration_scale = 0.30f;
                p.add_score_mult = 0.26f;
                p.add_recoil_scatter = -0.008f;
                p.add_oscillation_amp = -0.015f;
                p.hold_it_bump = 0.08f;
                p.has_tint_override = true;
                p.stream_tint = {0.48f, 0.88f, 0.46f, 0.94f};
                v.add_pickup(p);
            }
            // --- Shop 4: RELIEF PHARMACY (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_pharm_lozenges";
                p.name_key = "pickup.ext_urban_pharm_lozenges.name";
                p.banter_key = "banter.pickup.ext_urban_pharm_lozenges";
                p.category = ExteriorPickupCategory::HoldItPause;
                p.mesh_kind = ExteriorPickupMeshKind::MintTin;
                p.local_pos = {17.25f, 1.04f, 45.00f};
                p.primary_color = {0.16f, 0.80f, 0.56f, 1.0f};
                p.accent_color  = {0.98f, 0.99f, 1.00f, 1.0f};
                p.pause_seconds = 8.5f;
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_pharm_patch";
                p.name_key = "pickup.ext_urban_pharm_patch.name";
                p.banter_key = "banter.pickup.ext_urban_pharm_patch";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::IcePack;
                p.local_pos = {17.25f, 1.04f, 47.20f};
                p.primary_color = {0.32f, 0.82f, 1.00f, 1.0f};
                p.accent_color  = {0.98f, 0.99f, 1.00f, 1.0f};
                p.relief_drop = 0.34f;
                v.add_pickup(p);
            }
            // --- Shop 5: APEX DRIFT GARAGE (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_garage_nitro";
                p.name_key = "pickup.urban_garage_nitro.name";
                p.banter_key = "banter.pickup.urban_garage_nitro";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
                p.local_pos = {66.55f, 1.04f, 125.60f};
                p.primary_color = {0.98f, 0.24f, 0.16f, 1.0f};
                p.accent_color  = {0.98f, 0.84f, 0.18f, 1.0f};
                p.add_duration_scale = 0.34f;
                p.add_score_mult = 0.45f;
                p.hold_it_bump = 0.13f;
                p.queue_wild_split = true;
                p.has_tint_override = true;
                p.stream_tint = {1.00f, 0.48f, 0.16f, 0.95f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_garage_towel";
                p.name_key = "pickup.ext_urban_garage_towel.name";
                p.banter_key = "banter.pickup.ext_urban_garage_towel";
                p.category = ExteriorPickupCategory::HoldItRelief;
                p.mesh_kind = ExteriorPickupMeshKind::IcePack;
                p.local_pos = {66.55f, 1.04f, 128.40f};
                p.primary_color = {0.26f, 0.68f, 0.94f, 1.0f};
                p.accent_color  = {0.94f, 0.96f, 0.98f, 1.0f};
                p.relief_drop = 0.28f;
                v.add_pickup(p);
            }
            // --- Shop 6: AKIBA CAPSULE & FIGURES (2 supplies) ---
            {
                ExteriorPickupSpec p{};
                p.id = "urban_akiba_ramune";
                p.name_key = "pickup.urban_akiba_ramune.name";
                p.banter_key = "banter.pickup.urban_akiba_ramune";
                p.category = ExteriorPickupCategory::WildDrink;
                p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
                p.local_pos = {-18.65f, 1.04f, 123.00f};
                p.primary_color = {0.30f, 0.88f, 1.00f, 1.0f};
                p.accent_color  = {1.00f, 0.42f, 0.76f, 1.0f};
                p.add_duration_scale = 0.42f;
                p.add_score_mult = 0.36f;
                p.hold_it_bump = 0.10f;
                p.has_tint_override = true;
                p.stream_tint = {0.42f, 0.90f, 1.00f, 0.94f};
                v.add_pickup(p);
            }
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_akiba_charm";
                p.name_key = "pickup.ext_urban_akiba_charm.name";
                p.banter_key = "banter.pickup.ext_urban_akiba_charm";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
                p.local_pos = {-14.65f, 1.04f, 128.00f};
                p.primary_color = {0.98f, 0.34f, 0.56f, 1.0f};
                p.accent_color  = {1.00f, 0.86f, 0.24f, 1.0f};
                p.rate_multiplier = 0.64f;
                v.add_pickup(p);
            }
            // --- Shop 7: EXIT 8 BOOKS & VINYL (1 supply + uncanny archive tie-in) ---
            {
                ExteriorPickupSpec p{};
                p.id = "ext_urban_books_tea";
                p.name_key = "pickup.ext_urban_books_tea.name";
                p.banter_key = "banter.pickup.ext_urban_books_tea";
                p.category = ExteriorPickupCategory::HoldItEndurance;
                p.mesh_kind = ExteriorPickupMeshKind::Thermos;
                p.local_pos = {-20.00f, 1.04f, 200.25f};
                p.primary_color = {0.88f, 0.72f, 0.34f, 1.0f};
                p.accent_color  = {0.46f, 0.30f, 0.18f, 1.0f};
                p.rate_multiplier = 0.58f;
                v.add_pickup(p);
            }
            break;
        }
    }

    v.finalize_spatial_grid();
    return v;
}

} // namespace gp
