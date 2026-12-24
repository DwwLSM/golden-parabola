#pragma once
// =============================================================================
// src/core/data_models.hpp — Schema-Versioned Data-Driven Content Models
// =============================================================================
// 1. State Invariants:
//    - Every catalog entry carries a stable English semantic ID (never array
//      indices or localized display strings as persistence/network keys).
//    - AnomalyMask bit indices map 1:1 to the 15 canonical v1 anomaly IDs via
//      anomaly_id_to_bit(), enabling O(1) hot-path queries without string hashing.
//    - All loaded configs validate schema_version >= 1.
// 2. Ownership & Boundaries:
//    - Owned by GameConfig / LocalizationCatalog at startup; read-only during
//      active gameplay simulation.
// 3. Concurrency & Performance Contract:
//    - Simulation reads only POD values and bitmasks (zero heap allocation or
//      string lookups on the 120Hz physics hot path).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER key saves, codex entries, or URLs on localized strings or raw
//      vector indices.
//    - Do NOT hardcode gameplay balance values in rendering or platform code.
// =============================================================================

#include "compat.hpp"
#include "gesture_rhythm.hpp"
#include "math.hpp"
#include "piano.hpp"
#include "urinal_sdf.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gp {

enum class AnomalyBit : uint32_t {
    None                  = 0,
    FaultySoundLight      = 1u << 0,
    WetFreshTiles         = 1u << 1,
    ReversedExhaustFan    = 1u << 2,
    RunawayFlushSensor    = 1u << 3,
    MorningSplitStream    = 1u << 4,
    OverpressuredHold     = 1u << 5,
    HiccupPulsingStream   = 1u << 6,
    AwakenedFlySticker    = 1u << 7,
    ChattyBossNeighbor    = 1u << 8,
    FirehoseNeighbor      = 1u << 9,
    SideEyePeeker         = 1u << 10,
    LaggingMirrorSelf     = 1u << 11,
    WatermelonWasher      = 1u << 12,
    InvertedCeilingUrinal = 1u << 13,
    SquareDanceDryer      = 1u << 14
};

using AnomalyMask = uint32_t;

[[nodiscard]] constexpr bool has_anomaly(AnomalyMask mask, AnomalyBit bit) noexcept {
    return (mask & static_cast<uint32_t>(bit)) != 0u;
}

[[nodiscard]] constexpr AnomalyMask set_anomaly(AnomalyMask mask, AnomalyBit bit) noexcept {
    return mask | static_cast<uint32_t>(bit);
}

[[nodiscard]] constexpr AnomalyBit anomaly_id_to_bit(std::string_view id) noexcept {
    if (id == "faulty_sound_light")      return AnomalyBit::FaultySoundLight;
    if (id == "wet_fresh_tiles")         return AnomalyBit::WetFreshTiles;
    if (id == "reversed_exhaust_fan")    return AnomalyBit::ReversedExhaustFan;
    if (id == "runaway_flush_sensor")    return AnomalyBit::RunawayFlushSensor;
    if (id == "morning_split_stream")    return AnomalyBit::MorningSplitStream;
    if (id == "overpressured_hold")      return AnomalyBit::OverpressuredHold;
    if (id == "hiccup_pulsing_stream")   return AnomalyBit::HiccupPulsingStream;
    if (id == "awakened_fly_sticker")    return AnomalyBit::AwakenedFlySticker;
    if (id == "chatty_boss_neighbor")    return AnomalyBit::ChattyBossNeighbor;
    if (id == "firehose_neighbor")       return AnomalyBit::FirehoseNeighbor;
    if (id == "side_eye_peeker")         return AnomalyBit::SideEyePeeker;
    if (id == "lagging_mirror_self")     return AnomalyBit::LaggingMirrorSelf;
    if (id == "watermelon_washer")       return AnomalyBit::WatermelonWasher;
    if (id == "inverted_ceiling_urinal") return AnomalyBit::InvertedCeilingUrinal;
    if (id == "square_dance_dryer")      return AnomalyBit::SquareDanceDryer;
    return AnomalyBit::None;
}

enum class StreamSkin : uint8_t {
    ClearWater = 0,
    LemonFizz,
    AmberGold,
    RainbowPrism,
    BubbleSoda,
    Count
};

enum class UrinalStyle : uint8_t {
    StandardPorcelain = 0,
    VintageTrough,
    TallOrLowMount,
    StainlessSteel,
    Count
};

enum class PorcelainSizeVariant : uint8_t {
    Classic = 0,   // ~72% — standard balanced mid-size porcelain bowl
    Compact,       // ~14% — noticeably narrower, shallower bowl (tighter aim)
    Oversized      // ~14% — roomier wide & deep basin
};

[[nodiscard]] constexpr const char* porcelain_size_id(PorcelainSizeVariant sz) noexcept {
    switch (sz) {
        case PorcelainSizeVariant::Compact:   return "compact";
        case PorcelainSizeVariant::Oversized: return "oversized";
        case PorcelainSizeVariant::Classic:
        default:                              return "classic";
    }
}

[[nodiscard]] constexpr const char* urinal_style_id(UrinalStyle style) noexcept {
    switch (style) {
        case UrinalStyle::StandardPorcelain: return "standard_porcelain";
        case UrinalStyle::VintageTrough:     return "vintage_trough";
        case UrinalStyle::TallOrLowMount:    return "tall_or_low_mount";
        case UrinalStyle::StainlessSteel:    return "stainless_steel";
        default:                             return "standard_porcelain";
    }
}

[[nodiscard]] constexpr const char* urinal_style_loc_key(
    UrinalStyle style,
    float mount_y_offset,
    PorcelainSizeVariant porcelain_size = PorcelainSizeVariant::Classic) noexcept
{
    switch (style) {
        case UrinalStyle::StandardPorcelain:
            if (porcelain_size == PorcelainSizeVariant::Compact) return "urinal.style.porcelain_compact";
            if (porcelain_size == PorcelainSizeVariant::Oversized) return "urinal.style.porcelain_oversized";
            return "urinal.style.standard_porcelain";
        case UrinalStyle::VintageTrough:     return "urinal.style.vintage_trough";
        case UrinalStyle::TallOrLowMount:
            return (mount_y_offset >= 0.0f) ? "urinal.style.high_mount" : "urinal.style.low_mount";
        case UrinalStyle::StainlessSteel:    return "urinal.style.stainless_steel";
        default:                             return "urinal.style.standard_porcelain";
    }
}

enum class UrinalCondition : uint8_t {
    Working = 0,
    OutOfOrder,
    CloggedOverflow
};

[[nodiscard]] constexpr const char* urinal_condition_id(UrinalCondition c) noexcept {
    switch (c) {
        case UrinalCondition::Working:         return "working";
        case UrinalCondition::OutOfOrder:      return "out_of_order";
        case UrinalCondition::CloggedOverflow: return "clogged_overflow";
        default:                               return "working";
    }
}

enum class BasinPropBit : uint32_t {
    None          = 0,
    BallpointPen  = 1u << 0,
    UrinalSticker = 1u << 1,
    IceCubes      = 1u << 2,
    UrinalCake    = 1u << 3
};

using BasinPropMask = uint32_t;

[[nodiscard]] constexpr bool has_basin_prop(BasinPropMask mask, BasinPropBit bit) noexcept {
    return (mask & static_cast<uint32_t>(bit)) != 0u;
}

[[nodiscard]] constexpr BasinPropMask set_basin_prop(BasinPropMask mask, BasinPropBit bit) noexcept {
    return mask | static_cast<uint32_t>(bit);
}

struct PropDef {
    std::string id;
    std::string name_key;
    std::string mount_zone{"basin"};
    int32_t score_bonus{0};
    float style_bonus{0.0f};
    bool interactive{true};
};

inline constexpr const char* kRandomThemeId = "random";

// v0.1.8 World Restroom Floor-Plan Topologies (9 structurally distinct plans; Classic highest single weight)
enum class FloorPlanKind : uint8_t {
    Classic = 0,          // ~32% baseline: familiar straight rectangular restroom
    SideDoorRightUrinals, // ~10%: enter from -X side wall, urinals run along +X right wall
    MirroredClassic,      // ~9%:  full left-right mirrored fixture layout
    LShaped,              // ~10%: true 2-AABB L-shaped floor plan with interior blind corner
    NarrowCorridor,       // ~9%:  tight elongated subway/old-mall strip with boomy tile reverb
    CenterIsland,         // ~8%:  freestanding back-to-back central island with 360-deg loop
    CompactMixed,         // ~7%:  cozy cafe/school alcove combining 1-2 urinals + stall toilet
    GrandHall,            // ~8%:  spacious salon accommodating the Concert Grand Piano
    OpenScenic,           // ~7%:  wide panoramic exterior scenic window / breezeway
    Count
};

[[nodiscard]] constexpr const char* floor_plan_id(FloorPlanKind kind) noexcept {
    switch (kind) {
        case FloorPlanKind::SideDoorRightUrinals: return "side_door_right_urinals";
        case FloorPlanKind::MirroredClassic:      return "mirrored_classic";
        case FloorPlanKind::LShaped:              return "l_shaped";
        case FloorPlanKind::NarrowCorridor:       return "narrow_corridor";
        case FloorPlanKind::CenterIsland:         return "center_island";
        case FloorPlanKind::CompactMixed:         return "compact_mixed";
        case FloorPlanKind::GrandHall:            return "grand_hall";
        case FloorPlanKind::OpenScenic:           return "open_scenic";
        case FloorPlanKind::Classic:
        default:                                  return "classic";
    }
}

[[nodiscard]] constexpr const char* floor_plan_loc_key(FloorPlanKind kind) noexcept {
    switch (kind) {
        case FloorPlanKind::SideDoorRightUrinals: return "floor_plan.side_door_right_urinals";
        case FloorPlanKind::MirroredClassic:      return "floor_plan.mirrored_classic";
        case FloorPlanKind::LShaped:              return "floor_plan.l_shaped";
        case FloorPlanKind::NarrowCorridor:       return "floor_plan.narrow_corridor";
        case FloorPlanKind::CenterIsland:         return "floor_plan.center_island";
        case FloorPlanKind::CompactMixed:         return "floor_plan.compact_mixed";
        case FloorPlanKind::GrandHall:            return "floor_plan.grand_hall";
        case FloorPlanKind::OpenScenic:           return "floor_plan.open_scenic";
        case FloorPlanKind::Classic:
        default:                                  return "floor_plan.classic";
    }
}

// Privacy divider conditions between wall-mounted urinals
enum class DividerState : uint8_t {
    Normal = 0, // ~72% baseline: straight standard privacy dividers
    Broken,     // ~14%: visibly tilted/crooked or dangling off loose bracket
    None        // ~14%: zero dividers at all (full exposure, +social cringe sensitivity)
};

[[nodiscard]] constexpr const char* divider_state_id(DividerState ds) noexcept {
    switch (ds) {
        case DividerState::Broken: return "broken";
        case DividerState::None:   return "none";
        case DividerState::Normal:
        default:                   return "normal";
    }
}

// Backwards-compatible RestroomLayout alias preserved for any existing callers
enum class RestroomLayout : uint8_t {
    Classic = 0,
    StallsOnly,
    ScenicWindowOnly,
    StallsAndWindow,
    GrandHall,
    GrandHallWindow
};

[[nodiscard]] constexpr const char* restroom_layout_id(RestroomLayout layout) noexcept {
    switch (layout) {
        case RestroomLayout::StallsOnly:       return "stalls_only";
        case RestroomLayout::ScenicWindowOnly: return "scenic_window_only";
        case RestroomLayout::StallsAndWindow:  return "stalls_and_window";
        case RestroomLayout::GrandHall:        return "grand_hall";
        case RestroomLayout::GrandHallWindow:  return "grand_hall_window";
        case RestroomLayout::Classic:
        default:                               return "classic";
    }
}

struct RoomDims {
    float min_x{-3.40f};
    float max_x{ 3.40f};
    float min_z{-0.60f};
    float max_z{ 3.60f};
    float left_dx{0.0f};
    float front_dz{0.0f};
};

[[nodiscard]] constexpr RoomDims room_dims_for_layout(RestroomLayout layout) noexcept {
    if (layout == RestroomLayout::GrandHall || layout == RestroomLayout::GrandHallWindow) {
        return RoomDims{-5.20f, 3.40f, -0.60f, 4.40f, -1.80f, 0.80f};
    }
    return RoomDims{-3.40f, 3.40f, -0.60f, 3.60f, 0.0f, 0.0f};
}

enum class FinalDropVerdict : uint8_t {
    Pending = 0,
    Perfect,
    ShoeSlap
};

enum class HoldItStage : uint8_t {
    Climbing = 0, // Stage 1: 0% -> 100% (~27.8s at 0.036/s)
    Trembling,    // Stage 2: 10.0s trembling grace window (still able to reach a working urinal)
    WetPants      // Stage 3: cartoon puddle at feet, free to roam Lobby, interact with Sink to cover up
};

[[nodiscard]] constexpr const char* hold_it_stage_id(HoldItStage st) noexcept {
    switch (st) {
        case HoldItStage::Trembling: return "trembling";
        case HoldItStage::WetPants:  return "wet_pants";
        case HoldItStage::Climbing:
        default:                     return "climbing";
    }
}

enum class HeldTissueState : uint8_t {
    None = 0,
    Dry,
    Wet
};

[[nodiscard]] constexpr const char* held_tissue_id(HeldTissueState st) noexcept {
    switch (st) {
        case HeldTissueState::Dry:  return "dry";
        case HeldTissueState::Wet:  return "wet";
        case HeldTissueState::None:
        default:                    return "none";
    }
}

struct PlacedTissueDecal {
    bool active{false};
    bool is_wet{false};
    int8_t attached_door{-1}; // -1 = static room/fixture, 0 = ExitDoor, 1 = StallDoor 0, 2 = StallDoor 1
    Vec3 position{};
    Vec3 normal{0.0f, 0.0f, 1.0f};
    float yaw_twist{0.0f};
    float scale{1.0f};
};

enum class WeddingMusicState : uint8_t {
    Off = 0,
    WeddingMarch,
    FuneralMarch,
    OopsPause
};

struct ThemeEnvironmentWeights {
    float style_standard_porcelain{0.62f};
    float style_vintage_trough{0.06f};
    float style_tall_or_low_mount{0.14f};
    float style_stainless_steel{0.18f};
    float porcelain_classic_weight{0.72f};
    float porcelain_compact_weight{0.14f};
    float porcelain_oversized_weight{0.14f};
    float out_of_order_prob{0.06f};
    float clogged_prob{0.16f};
    float open_door_prob{0.06f};
    float mopping_auntie_prob{0.10f};
    float prop_ballpoint_pen{0.14f};
    float prop_urinal_sticker{0.15f};
    float prop_ice_cubes{0.16f};
    float prop_urinal_cake{0.48f};
    float prop_floor_tissues{0.16f};
};

[[nodiscard]] constexpr const char* stream_skin_id(StreamSkin skin) noexcept {
    switch (skin) {
        case StreamSkin::ClearWater:   return "skin_clear_water";
        case StreamSkin::LemonFizz:    return "skin_lemon_fizz";
        case StreamSkin::AmberGold:    return "skin_amber_gold";
        case StreamSkin::RainbowPrism: return "skin_rainbow_prism";
        case StreamSkin::BubbleSoda:   return "skin_bubble_soda";
        default:                       return "skin_amber_gold";
    }
}

[[nodiscard]] constexpr Vec4 stream_skin_color(StreamSkin skin, float time_sec) noexcept {
    switch (skin) {
        case StreamSkin::ClearWater:   return {0.82f, 0.94f, 0.99f, 0.85f};
        case StreamSkin::LemonFizz:    return {0.98f, 0.94f, 0.42f, 0.92f};
        case StreamSkin::AmberGold:    return {0.96f, 0.76f, 0.18f, 0.95f};
        case StreamSkin::RainbowPrism: {
            // Smooth pastel spectrum cycle (constexpr-safe approx using triangle wave)
            const float p = time_sec * 1.4f;
            const float f = p - static_cast<float>(static_cast<int>(p));
            const float r = clamp_val(1.0f - (f < 0.5f ? f * 2.0f : (1.0f - f) * 2.0f) + 0.35f, 0.2f, 1.0f);
            const float g = clamp_val((f < 0.5f ? f * 2.0f : (1.0f - f) * 2.0f) + 0.25f, 0.2f, 1.0f);
            const float b = clamp_val(0.35f + (1.0f - r) * 0.8f, 0.2f, 1.0f);
            return {r, g, b, 0.94f};
        }
        case StreamSkin::BubbleSoda:   return {0.95f, 0.98f, 0.78f, 0.90f};
        default:                       return {0.96f, 0.76f, 0.18f, 0.95f};
    }
}

struct DrinkDef {
    std::string id;
    std::string name_key;
    std::string desc_key;
    bool free_forever{false};
    int32_t cost_dignity{0};
    float pressure_scale{1.0f};
    float duration_scale{1.0f};
    float decay_exponent{0.75f};
    float oscillation_amp{0.015f};
    float oscillation_freq{1.8f};
    float recoil_scatter{0.0f};
    float silent_angle_bonus_deg{0.0f};
    float score_multiplier{1.0f};
    float fizz_chain_bonus{0.0f};
    float fly_bullet_time_sec{0.0f};
    Vec4 stream_color_rgba{0.96f, 0.85f, 0.28f, 0.92f};
};

struct AnomalyDef {
    std::string id;
    std::string name_key;
    std::string desc_key;
    std::string category;
    std::string mount_point;
    int32_t budget_cost{1};
    float score_multiplier{1.15f};
    AnomalyBit bit{AnomalyBit::None};
    std::vector<std::string> conflicts_with;
};

struct FeelProfile {
    std::string fair_tag{"[Desktop]"};
    float aim_sensitivity{0.0022f};
    float silent_incidence_max_deg{18.0f};
    float fly_radius_scale{1.0f};
    float fly_magnet_strength{0.0f};
    float slip_auto_damping{0.0f};
    bool allow_stance_lean{true};
    bool split_dual_touch{false};
    float breath_hold_max_sec{3.5f};
    float breath_steadiness_scale{0.25f};
};

struct RestroomTheme {
    std::string id{"institutional_office_v1"};
    std::string name_key{"theme.institutional_office_v1.name"};
    float random_weight{0.33f};
    Vec3 tile_primary_rgb{0.76f, 0.84f, 0.78f};
    Vec3 tile_secondary_rgb{0.68f, 0.77f, 0.71f};
    Vec3 floor_tile_rgb{0.58f, 0.62f, 0.60f};
    Vec3 porcelain_rgb{0.95f, 0.96f, 0.97f};
    Vec3 pipe_chrome_rgb{0.78f, 0.82f, 0.86f};
    Vec3 fluorescent_light_rgb{0.93f, 0.97f, 1.0f};
    Vec3 ambient_rgb{0.26f, 0.30f, 0.28f};
    Vec3 bg_clear_rgb{0.14f, 0.18f, 0.16f};
    Vec3 exit_emergency_rgb{0.12f, 0.92f, 0.36f};
    Vec3 caution_sign_rgb{0.98f, 0.82f, 0.12f};
    ThemeEnvironmentWeights env_weights{};
};

struct AdPlacementDef {
    std::string id;
    std::string reward_type;
    bool enabled_desktop{false};
    bool enabled_web_portal{true};
    bool enabled_android{true};
};

struct AdConfig {
    uint32_t schema_version{1};
    float anti_misclick_lock_sec{0.70f};
    int32_t max_rescues_per_run{1};
    int32_t interstitial_every_n_rounds{4};
    bool allow_in_daily_seed{false};
    std::string sponsor_stamp_key{"stamp.property_sponsored"};
    std::vector<AdPlacementDef> placements;
};

struct GameConfig {
    uint32_t schema_version{1};
    UrinalSdfParams urinal_sdf{};
    std::vector<DrinkDef> drinks;
    std::vector<AnomalyDef> anomalies;
    FeelProfile desktop_feel{};
    FeelProfile touch_feel{};
    std::vector<RestroomTheme> themes;
    std::vector<PropDef> props;
    AdConfig ads{};

    [[nodiscard]] const DrinkDef* find_drink(std::string_view id) const noexcept {
        for (const auto& d : drinks) {
            if (d.id == id) return &d;
        }
        return drinks.empty() ? nullptr : &drinks.front();
    }

    [[nodiscard]] const AnomalyDef* find_anomaly(std::string_view id) const noexcept {
        for (const auto& a : anomalies) {
            if (a.id == id) return &a;
        }
        return nullptr;
    }

    [[nodiscard]] const AnomalyDef* find_anomaly_by_bit(AnomalyBit bit) const noexcept {
        for (const auto& a : anomalies) {
            if (a.bit == bit) return &a;
        }
        return nullptr;
    }

    [[nodiscard]] const RestroomTheme* find_theme(std::string_view id) const noexcept {
        for (const auto& t : themes) {
            if (t.id == id) return &t;
        }
        return themes.empty() ? nullptr : &themes.front();
    }

    [[nodiscard]] const PropDef* find_prop(std::string_view id) const noexcept {
        for (const auto& p : props) {
            if (p.id == id) return &p;
        }
        return nullptr;
    }
};

class LocalizationCatalog {
public:
    void set_locale_table(std::string locale_id, std::unordered_map<std::string, std::string> strings) {
        locale_ = std::move(locale_id);
        strings_ = std::move(strings);
    }

    [[nodiscard]] std::string_view get(std::string_view key) const noexcept {
        const auto it = strings_.find(std::string(key));
        if (it != strings_.end()) return it->second;
        return key;
    }

    [[nodiscard]] std::string_view locale() const noexcept { return locale_; }
    [[nodiscard]] std::size_t size() const noexcept { return strings_.size(); }

private:
    std::string locale_{"zh-CN"};
    std::unordered_map<std::string, std::string> strings_;
};

} // namespace gp
