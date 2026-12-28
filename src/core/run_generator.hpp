#pragma once
// =============================================================================
// src/core/run_generator.hpp — Bit-Exact Round, Anomaly & Daily Seed Generator
// =============================================================================
// 1. State Invariants:
//    - Given identical (rule_version, seed, round_index, config), generated
//      urinal count (3..5), per-slot anomalies, safe urinal index, and global
//      anomalies are 100% bit-exact across Windows, Linux, macOS, and Wasm.
//    - Budget formula strictly obeys B(k) = min(10, 2 + floor(1.4 * (k - 1))).
//    - No generated anomaly set ever violates `conflicts_with`.
//    - Every generated restroom guarantees at least ONE low-risk safe urinal.
// 2. Ownership & Boundaries:
//    - Stateless generator functions reading GameConfig and mutating only a
//      local Pcg32. Zero UI/platform dependencies.
// 3. Concurrency & Performance Contract:
//    - Runs once per round transition (cold path); fully re-entrant & thread-safe.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::uniform_int_distribution, std::shuffle, or std::hash
//      (all are implementation-defined across standard libraries).
//    - NEVER encode unstable array indices into `?v=1&seed=` share links.
// =============================================================================

#include "compat.hpp"
#include "data_models.hpp"
#include "exterior_venue.hpp"
#include "floor_plan.hpp"
#include "prng.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp {

inline constexpr uint32_t kCurrentRuleVersion = 1;

struct ShareLinkParams {
    uint32_t rule_version{kCurrentRuleVersion};
    uint64_t seed{0};
    std::string drink_id{"tap_water"};
    bool has_seed{false};
    bool is_daily{false};
};

struct UrinalSlotSpec {
    uint8_t slot_index{0};
    bool is_safe_urinal{false};
    bool has_neighbor_left{false};
    bool has_neighbor_right{false};
    AnomalyMask local_anomalies{0};
    float combined_multiplier{1.0f};
    std::vector<std::string> local_anomaly_ids;

    // v0.1.4/v0.1.5 Procedural Urinal Styles, Patchwork Replacements, Porcelain Sizes, Malfunctions & Props
    UrinalStyle style{UrinalStyle::StandardPorcelain};
    PorcelainSizeVariant porcelain_size{PorcelainSizeVariant::Classic};
    float mount_y_offset{0.0f};
    UrinalCondition condition{UrinalCondition::Working};
    float clogged_init_level{0.0f};
    bool exposed_to_open_door{false};
    BasinPropMask basin_props{0};
    float pen_init_x{0.0f};
    float pen_init_yaw{0.35f};
    float sticker_side_sign{1.0f};
};

struct FloorTissueSpec {
    float x{0.0f};
    float z{0.0f};
    float yaw{0.0f};
    float scale{1.0f};
};

struct GeneratedRound {
    uint32_t rule_version{kCurrentRuleVersion};
    uint64_t seed{0};
    uint32_t round_index{1};
    int32_t budget{2};
    uint8_t urinal_count{3};
    uint8_t safe_urinal_index{0};
    AnomalyMask global_anomalies{0};
    std::vector<std::string> global_anomaly_ids;
    std::vector<UrinalSlotSpec> urinals;
    std::vector<FloorTissueSpec> floor_tissues;
    std::string theme_id{"institutional_office_v1"};
    bool door_is_push{true};
    bool daily_challenge{false};
    bool open_door_event{false};
    bool mopping_auntie_event{false};

    // v0.1.6/v0.1.8/v0.1.9 Architectural Floor Plan, Explorable Exterior Venue & Weighted Ceiling Placement
    FloorPlanSpec floor_plan{};
    ExteriorVenueSpec exterior_venue{};
    RestroomLayout layout{RestroomLayout::Classic};
    uint8_t stall_count{0};
    bool has_window{false};
    Vec3 ceiling_urinal_pos{0.0f, 3.05f, 1.45f};
    uint8_t ceiling_urinal_spot_index{0};

    // v0.1.7 Playable Upright/Grand Piano & Random Restroom Speaker Music
    PianoStyle piano_style{PianoStyle::None};
    PianoPlacement piano{};
    SpeakerMusicMode speaker_music_mode{SpeakerMusicMode::None};
    uint8_t speaker_track_id{0};
    float speaker_sudden_trigger_sec{4.8f};
};

[[nodiscard]] constexpr int32_t compute_round_budget(uint32_t round_index) noexcept {
    const uint32_t k = round_index < 1u ? 1u : round_index;
    // B(k) = min(10, 2 + floor(1.4 * (k - 1))) using exact integer math: (14 * (k - 1)) / 10
    const int32_t raw = 2 + static_cast<int32_t>((14u * (k - 1u)) / 10u);
    return raw > 10 ? 10 : raw;
}

// Bit-exact Daily Toilet seed from YYYY-MM-DD (zero server required)
[[nodiscard]] constexpr uint64_t compute_daily_seed(int32_t year, int32_t month, int32_t day) noexcept {
    const uint64_t date_key =
        static_cast<uint64_t>(year) * 10000ULL +
        static_cast<uint64_t>(month) * 100ULL +
        static_cast<uint64_t>(day);
    return splitmix64(date_key ^ 0x601D349A8AB01A01ULL);
}

// Parse query string such as "?v=1&seed=88421&drink=sparkling_soda"
[[nodiscard]] inline ShareLinkParams parse_share_query(std::string_view query) {
    ShareLinkParams out{};
    if (!query.empty() && query.front() == '?') {
        query.remove_prefix(1);
    }
    while (!query.empty()) {
        const std::size_t amp = query.find('&');
        const std::string_view pair = (amp == std::string_view::npos) ? query : query.substr(0, amp);
        if (amp == std::string_view::npos) {
            query = {};
        } else {
            query.remove_prefix(amp + 1);
        }
        const std::size_t eq = pair.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view k = pair.substr(0, eq);
        const std::string_view v = pair.substr(eq + 1);

        auto parse_u64 = [](std::string_view s, uint64_t& dst) -> bool {
            if (s.empty()) return false;
            uint64_t acc = 0;
            for (char c : s) {
                if (c < '0' || c > '9') return false;
                acc = acc * 10ULL + static_cast<uint64_t>(c - '0');
            }
            dst = acc;
            return true;
        };

        if (k == "v") {
            uint64_t ver = 1;
            if (parse_u64(v, ver) && ver >= 1 && ver <= 999) {
                out.rule_version = static_cast<uint32_t>(ver);
            }
        } else if (k == "seed") {
            uint64_t sd = 0;
            if (parse_u64(v, sd)) {
                out.seed = sd;
                out.has_seed = true;
            }
        } else if (k == "drink" && !v.empty()) {
            out.drink_id = std::string(v);
        } else if (k == "daily" && (v == "1" || v == "true")) {
            out.is_daily = true;
        }
    }
    return out;
}

[[nodiscard]] inline std::string format_share_query(uint32_t rule_version, uint64_t seed, std::string_view drink_id) {
    std::string q = "?v=" + std::to_string(rule_version) + "&seed=" + std::to_string(seed);
    if (!drink_id.empty()) {
        q += "&drink=" + std::string(drink_id);
    }
    return q;
}

namespace detail {

[[nodiscard]] inline bool conflicts_with_any(
    const AnomalyDef& candidate,
    const std::vector<std::string>& picked_ids,
    const GameConfig& cfg) noexcept
{
    for (const auto& pid : picked_ids) {
        if (pid == candidate.id) return true;
        for (const auto& c : candidate.conflicts_with) {
            if (c == pid) return true;
        }
        if (const auto* existing = cfg.find_anomaly(pid)) {
            for (const auto& c : existing->conflicts_with) {
                if (c == candidate.id) return true;
            }
        }
    }
    return false;
}

[[nodiscard]] inline bool is_global_mount(std::string_view mount) noexcept {
    return mount == "global_lighting" || mount == "floor" || mount == "lobby_mirror" ||
           mount == "sink" || mount == "ceiling" || mount == "hand_dryer" || mount == "emitter";
}

} // namespace detail

[[nodiscard]] inline uint64_t hash_theme_id_fnv1a(std::string_view id) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (char c : id) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= 1099511628211ULL;
    }
    return h;
}

// Deterministically resolves "random" (weighted: Office 50% > 90s School 32% > Nightclub 18%) or explicit theme ID
[[nodiscard]] inline std::string resolve_round_theme_id(
    const GameConfig& cfg,
    std::string_view preferred_theme_id,
    uint64_t seed,
    uint32_t round_index,
    uint32_t rule_version = kCurrentRuleVersion)
{
    if (cfg.themes.empty()) return "institutional_office_v1";
    if (!preferred_theme_id.empty() && preferred_theme_id != kRandomThemeId) {
        const RestroomTheme* exact = cfg.find_theme(preferred_theme_id);
        return exact ? exact->id : cfg.themes.front().id;
    }

    const uint64_t th_seed = splitmix64(
        seed ^
        (static_cast<uint64_t>(round_index) * 0xA0761D6478BD642FULL) ^
        (static_cast<uint64_t>(rule_version) << 40U) ^
        0x74E3E001ULL);
    Pcg32 trng(th_seed, 0x74E3E5E1ULL);

    float total_w = 0.0f;
    for (const auto& t : cfg.themes) {
        total_w += std::fmax(0.0f, t.random_weight);
    }
    if (total_w <= 1e-6f) return cfg.themes.front().id;

    float pick = trng.next_float01() * total_w;
    for (const auto& t : cfg.themes) {
        const float wt = std::fmax(0.0f, t.random_weight);
        if (pick < wt) return t.id;
        pick -= wt;
    }
    return cfg.themes.back().id;
}

// Deterministically rolls urinal styles, malfunctions, basin props, dividers & ceiling placement weighted by theme
inline void populate_round_environment(
    GeneratedRound& round,
    const GameConfig& cfg,
    std::string_view theme_id = "",
    int forced_venue_edition = -1)
{
    const std::string resolved_id = resolve_round_theme_id(
        cfg, theme_id, round.seed, round.round_index, round.rule_version);
    const RestroomTheme* th = cfg.find_theme(resolved_id);
    const ThemeEnvironmentWeights w = th ? th->env_weights : ThemeEnvironmentWeights{};
    round.theme_id = th ? th->id : std::string("institutional_office_v1");

    // v0.1.15.1 Deterministic 1:2 Classic-to-Mega spawn ratio (exact 1/3 Classic, 1/3 MegaA, 1/3 MegaB)
    const ExteriorVenueKind vk = exterior_venue_for_theme(round.theme_id);
    const uint64_t ed_seed = splitmix64(
        round.seed ^
        (static_cast<uint64_t>(round.round_index) * 0xD6E8FEB86659FD93ULL) ^
        (static_cast<uint64_t>(round.rule_version) << 44U) ^
        hash_theme_id_fnv1a(round.theme_id) ^
        0x3E6A12000115ULL);
    Pcg32 ed_rng(ed_seed, 0x1151ED17ULL);
    ExteriorEdition edition = ExteriorEdition::Classic;
    if (vk != ExteriorVenueKind::ComicCon) {
        if (forced_venue_edition >= 0 && forced_venue_edition <= 2) {
            edition = static_cast<ExteriorEdition>(forced_venue_edition);
        } else {
            edition = static_cast<ExteriorEdition>(ed_rng.next_bounded(3u));
        }
    }
    const uint64_t mega_seed = splitmix64(ed_seed ^ ed_rng.next_u64());
    round.exterior_venue = build_exterior_venue_spec(round.theme_id, edition, mega_seed);
    {
        // Deterministic 15/15/34/34/2 Nightclub Bunny Server variant, 90/10 face style & 50/50 ear pose
        const uint64_t bseed = splitmix64(
            round.seed ^
            (static_cast<uint64_t>(round.round_index) * 0x9E3779B97F4A7C15ULL) ^
            (static_cast<uint64_t>(round.rule_version) << 44U) ^
            0xB0441E55A11CE001ULL);
        Pcg32 bunny_rng(bseed, 0x5EEDB044ULL);
        const float vr = bunny_rng.next_float01();
        if (vr < 0.15f) {
            round.exterior_venue.bunny_variant = BunnyServerVariant::ClassicDeadpan;
        } else if (vr < 0.30f) {
            round.exterior_venue.bunny_variant = BunnyServerVariant::GreasyUncle;
        } else if (vr < 0.64f) {
            round.exterior_venue.bunny_variant = BunnyServerVariant::AnimeStraightDrop;
        } else if (vr < 0.98f) {
            round.exterior_venue.bunny_variant = BunnyServerVariant::AnimeHighScoop;
        } else {
            round.exterior_venue.bunny_variant = BunnyServerVariant::RetroV0110;
        }
        round.exterior_venue.bunny_face_style = bunny_rng.next_bool(0.90f)
            ? BunnyFaceStyle::ProceduralAnime
            : BunnyFaceStyle::LegacyClassic;
        round.exterior_venue.bunny_ear_pose = bunny_rng.next_bool(0.50f)
            ? BunnyEarPose::Drooped
            : BunnyEarPose::Upright;
    }
    if (round.exterior_venue.kind == ExteriorVenueKind::School90s) {
        // Deterministic per-round 90s School randomness (time-of-day mood, chalkboard, motto,
        // Tuck Shop keeper 50/50 Auntie vs Uncle, Peeking Dean & Napping Classmate encounters!)
        const uint64_t sseed = splitmix64(
            round.seed ^
            (static_cast<uint64_t>(round.round_index) * 0xBF58476D1CE4E5B9ULL) ^
            (static_cast<uint64_t>(round.rule_version) << 42U) ^
            0x5C40019090CAFE01ULL);
        Pcg32 sch_rng(sseed, 0x905C4001ULL);

        // 50% Sunlit Afternoon / 25% Rainy Recess / 25% Evening Self-Study Dusk
        const float mr = sch_rng.next_float01();
        if (mr < 0.50f) {
            round.exterior_venue.school_mood = SchoolTimeMood::SunlitAfternoon;
        } else if (mr < 0.75f) {
            round.exterior_venue.school_mood = SchoolTimeMood::RainyRecess;
        } else {
            round.exterior_venue.school_mood = SchoolTimeMood::EveningDusk;
        }
        round.exterior_venue.school_chalkboard = static_cast<SchoolChalkboardKind>(sch_rng.next_bounded(4u));
        round.exterior_venue.school_motto_variant = static_cast<uint8_t>(sch_rng.next_bounded(3u));
        round.exterior_venue.school_hallway_flavor = static_cast<uint8_t>(sch_rng.next_bounded(3u));
        round.exterior_venue.school_pa_variant = static_cast<uint8_t>(sch_rng.next_bounded(3u));
        round.exterior_venue.school_prop_seed = sch_rng.next_u32();

        // 50% Warm Auntie vs 50% Grumpy-Funny Uncle behind Tuck Shop counter
        round.exterior_venue.school_has_keeper = true;
        round.exterior_venue.school_keeper_variant = sch_rng.next_bool(0.50f)
            ? SchoolKeeperVariant::GrumpyUncle
            : SchoolKeeperVariant::WarmAuntie;

        // Per-round Campus Encounters: spawn 1..2 of (Peeking Homeroom Dean, Napping/Tissue Classmate)
        const bool spawn_dean = sch_rng.next_bool(0.72f);
        const bool spawn_mate = sch_rng.next_bool(0.72f) || !spawn_dean;
        round.exterior_venue.school_has_dean = spawn_dean;
        round.exterior_venue.school_has_classmate = spawn_mate;
        round.exterior_venue.school_dean_at_window = sch_rng.next_bool(0.65f);
        if (round.exterior_venue.edition == ExteriorEdition::Classic) {
            if (round.exterior_venue.school_dean_at_window) {
                // Classic high-school horror-comedy: peering right through the newly open interior window!
                round.exterior_venue.school_dean_local_pos = {-0.60f, 0.0f, 3.18f};
                round.exterior_venue.school_dean_default_yaw = kPi;
            } else {
                // Standing sternly in the hallway near lockers
                round.exterior_venue.school_dean_local_pos = {-3.95f, 0.0f, 1.55f};
                round.exterior_venue.school_dean_default_yaw = kHalfPi;
            }

            // Pick a desk that doesn't collide with the comic book (0) or math quiz (3) if possible, or any of the 6!
            static constexpr uint8_t kSafeMateDesks[4] = {1u, 2u, 4u, 5u};
            const uint8_t desk_idx = kSafeMateDesks[sch_rng.next_bounded(4u)];
            round.exterior_venue.school_classmate_desk = desk_idx;
            static constexpr Vec3 kDeskCenters[6] = {
                {-2.85f, 0.0f, 4.02f}, {-0.95f, 0.0f, 4.02f},
                {-2.85f, 0.0f, 5.32f}, {-0.95f, 0.0f, 5.32f},
                {-2.85f, 0.0f, 6.62f}, {-0.95f, 0.0f, 6.62f}
            };
            const Vec3 dc = kDeskCenters[desk_idx];
            round.exterior_venue.school_classmate_local_pos = {dc.x + 0.30f, 0.0f, dc.z};
            round.exterior_venue.school_classmate_default_yaw = -kHalfPi;
        }

        // v0.1.14.1 Deterministically populate all 7 Hallway Lockers with 1-2 useful pickups,
        // 3 comedic inspectable 90s-school props, 1 jammed locker, and 1-2 empty lockers!
        std::array<SchoolLockerContent, ExteriorVenueSpec::kSchoolLockerCount> pool = {
            SchoolLockerContent::HoldItItem,
            sch_rng.next_bool(0.75f) ? SchoolLockerContent::SpareTissue : SchoolLockerContent::Empty,
            SchoolLockerContent::ZeroPointExam,
            SchoolLockerContent::ConfiscatedManga,
            SchoolLockerContent::SmellyGymShoe,
            SchoolLockerContent::Jammed,
            SchoolLockerContent::Empty
        };
        for (int i = static_cast<int>(ExteriorVenueSpec::kSchoolLockerCount) - 1; i > 0; --i) {
            const uint32_t j = sch_rng.next_bounded(static_cast<uint32_t>(i + 1));
            const auto tmp = pool[static_cast<std::size_t>(i)];
            pool[static_cast<std::size_t>(i)] = pool[static_cast<std::size_t>(j)];
            pool[static_cast<std::size_t>(j)] = tmp;
        }
        for (std::size_t li = 0; li < ExteriorVenueSpec::kSchoolLockerCount; ++li) {
            SchoolLockerSpec ls{};
            ls.content = pool[li];
            ls.is_open = false;
            ls.looted = false;
            ls.jammed = (pool[li] == SchoolLockerContent::Jammed);
            round.exterior_venue.school_lockers[li] = ls;
        }
    }

    const auto& fp = round.floor_plan;
    round.stall_count = fp.stall_count;
    round.has_window = fp.has_window;
    round.piano_style = fp.piano.style;
    round.piano = fp.piano;
    // Map FloorPlanKind + modifiers into legacy RestroomLayout field for any older callers
    if (fp.kind == FloorPlanKind::GrandHall) {
        round.layout = fp.has_window ? RestroomLayout::GrandHallWindow : RestroomLayout::GrandHall;
    } else if (fp.stall_count > 0u && fp.has_window) {
        round.layout = RestroomLayout::StallsAndWindow;
    } else if (fp.stall_count > 0u) {
        round.layout = RestroomLayout::StallsOnly;
    } else if (fp.has_window) {
        round.layout = RestroomLayout::ScenicWindowOnly;
    } else {
        round.layout = RestroomLayout::Classic;
    }

    const uint64_t env_seed = splitmix64(
        round.seed ^
        (static_cast<uint64_t>(round.round_index) * 0x9E3779B97F4A7C15ULL) ^
        (static_cast<uint64_t>(round.rule_version) << 48U) ^
        hash_theme_id_fnv1a(round.theme_id) ^
        0xE471B055ULL);
    Pcg32 env_rng(env_seed, 0x900DF00DULL);

    const float w_std = std::fmax(0.0f, w.style_standard_porcelain);
    const float w_tr  = std::fmax(0.0f, w.style_vintage_trough);
    const float w_tl  = std::fmax(0.0f, w.style_tall_or_low_mount);
    const float w_ss  = std::fmax(0.0f, w.style_stainless_steel);
    const float w_sum = w_std + w_tr + w_tl + w_ss;
    const float tr_ratio = (w_sum > 1e-6f) ? (w_tr / w_sum) : 0.0f;

    // 1. Coherent VintageTrough section (skipped on ultra-dense 0.46m micro-urinal rows!)
    uint8_t trough_span = 0u;
    const uint8_t n_slots = static_cast<uint8_t>(round.urinals.size());
    if (!fp.ultra_dense_urinals && tr_ratio > 0.001f && n_slots > 0u) {
        // Count how many slots share bank 0 so trough never bridges across opposite sides of CenterIsland!
        uint8_t bank0_count = 0u;
        for (uint8_t i = 0; i < n_slots && i < FloorPlanSpec::kMaxUrinals; ++i) {
            if (fp.urinal_bank_id[i] == 0u) ++bank0_count;
            else break;
        }
        const float p_full = clamp_val(tr_ratio * 0.65f, 0.0f, 0.80f);
        const float p_part = clamp_val(tr_ratio * 0.55f, 0.0f, 0.70f);
        if (env_rng.next_bool(p_full)) {
            trough_span = bank0_count;
        } else if (bank0_count >= 3u && env_rng.next_bool(p_part)) {
            trough_span = static_cast<uint8_t>(2u + env_rng.next_bounded(static_cast<uint32_t>(bank0_count - 2u)));
        }
    }

    // 2. Realistic "Patchwork Replacement" Wall Row
    const float wall_base_sum = w_std + w_ss;
    const UrinalStyle row_baseline = (wall_base_sum > 1e-6f && env_rng.next_float01() * wall_base_sum >= w_std)
        ? UrinalStyle::StainlessSteel
        : UrinalStyle::StandardPorcelain;

    const float wall_all_sum = w_std + w_tl + w_ss;
    auto roll_wall_slot_style = [&]() noexcept -> UrinalStyle {
        if (wall_all_sum <= 1e-6f) return UrinalStyle::StandardPorcelain;
        if (env_rng.next_bool(0.68f)) {
            return row_baseline;
        }
        const float alt_mat_w = (row_baseline == UrinalStyle::StandardPorcelain) ? w_ss : w_std;
        const float swap_sum = w_tl + alt_mat_w;
        if (swap_sum <= 1e-6f) return row_baseline;
        if (env_rng.next_float01() * swap_sum < w_tl) {
            return UrinalStyle::TallOrLowMount;
        }
        return (row_baseline == UrinalStyle::StandardPorcelain)
            ? UrinalStyle::StainlessSteel
            : UrinalStyle::StandardPorcelain;
    };

    const float sz_c = std::fmax(0.0f, w.porcelain_classic_weight);
    const float sz_s = std::fmax(0.0f, w.porcelain_compact_weight);
    const float sz_l = std::fmax(0.0f, w.porcelain_oversized_weight);
    const float sz_sum = sz_c + sz_s + sz_l;
    auto roll_porcelain_size = [&]() noexcept -> PorcelainSizeVariant {
        if (sz_sum <= 1e-6f) return PorcelainSizeVariant::Classic;
        const float r = env_rng.next_float01() * sz_sum;
        if (r < sz_c) return PorcelainSizeVariant::Classic;
        if (r < sz_c + sz_s) return PorcelainSizeVariant::Compact;
        return PorcelainSizeVariant::Oversized;
    };

    bool has_out_of_order = false;
    UrinalStyle slot_styles[FloorPlanSpec::kMaxUrinals]{};
    PorcelainSizeVariant slot_sizes[FloorPlanSpec::kMaxUrinals]{};
    for (uint8_t idx = 0u; idx < n_slots; ++idx) {
        auto& slot = round.urinals[idx];
        float mult = 1.0f;
        for (const auto& gid : round.global_anomaly_ids) {
            if (const auto* ga = cfg.find_anomaly(gid)) mult *= ga->score_multiplier;
        }
        for (const auto& lid : slot.local_anomaly_ids) {
            if (const auto* la = cfg.find_anomaly(lid)) mult *= la->score_multiplier;
        }

        if (fp.ultra_dense_urinals) {
            // Ultra-dense shoulder-to-shoulder micro-urinals stay strictly compact so bowls never clip!
            slot.style = UrinalStyle::StandardPorcelain;
            slot.porcelain_size = PorcelainSizeVariant::Compact;
            slot.mount_y_offset = 0.0f;
            mult *= 1.12f;
        } else {
            slot.style = (idx < trough_span) ? UrinalStyle::VintageTrough : roll_wall_slot_style();
            slot.porcelain_size = PorcelainSizeVariant::Classic;
            if (slot.style == UrinalStyle::StandardPorcelain) {
                slot.porcelain_size = roll_porcelain_size();
                if (slot.porcelain_size == PorcelainSizeVariant::Compact) {
                    mult *= 1.08f;
                }
            }
            if (slot.style == UrinalStyle::TallOrLowMount) {
                slot.mount_y_offset = env_rng.next_bool(0.5f) ? 0.15f : -0.15f;
                mult *= 1.12f;
            } else {
                slot.mount_y_offset = 0.0f;
            }
        }
        if (idx < FloorPlanSpec::kMaxUrinals) {
            slot_styles[idx] = slot.style;
            slot_sizes[idx] = slot.porcelain_size;
        }

        slot.condition = UrinalCondition::Working;
        slot.clogged_init_level = 0.0f;
        if (!slot.is_safe_urinal && n_slots >= 2u) {
            if (!has_out_of_order && env_rng.next_bool(clamp_val(w.out_of_order_prob, 0.0f, 0.85f))) {
                slot.condition = UrinalCondition::OutOfOrder;
                has_out_of_order = true;
            } else if (env_rng.next_bool(clamp_val(w.clogged_prob, 0.0f, 0.85f))) {
                slot.condition = UrinalCondition::CloggedOverflow;
                slot.clogged_init_level = env_rng.next_range_f(0.40f, 0.78f);
                mult *= 1.25f;
            }
        }
        if (fp.divider_state == DividerState::None && (slot.has_neighbor_left || slot.has_neighbor_right)) {
            mult *= 1.10f; // Extra bravery multiplier for zero-divider social exposure!
        }
        slot.combined_multiplier = mult;

        slot.basin_props = 0u;
        if (slot.condition != UrinalCondition::OutOfOrder) {
            if (env_rng.next_bool(clamp_val(w.prop_ballpoint_pen, 0.0f, 1.0f))) {
                slot.basin_props = set_basin_prop(slot.basin_props, BasinPropBit::BallpointPen);
            }
            if (env_rng.next_bool(clamp_val(w.prop_urinal_sticker, 0.0f, 1.0f))) {
                slot.basin_props = set_basin_prop(slot.basin_props, BasinPropBit::UrinalSticker);
            }
            if (env_rng.next_bool(clamp_val(w.prop_ice_cubes, 0.0f, 1.0f))) {
                slot.basin_props = set_basin_prop(slot.basin_props, BasinPropBit::IceCubes);
            }
            if (env_rng.next_bool(clamp_val(w.prop_urinal_cake, 0.0f, 1.0f))) {
                slot.basin_props = set_basin_prop(slot.basin_props, BasinPropBit::UrinalCake);
            }
        }
        float pen_span = 0.07f;
        if (slot.style == UrinalStyle::VintageTrough) pen_span = 0.16f;
        else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Compact) pen_span = 0.042f;
        else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Oversized) pen_span = 0.11f;
        slot.pen_init_x = env_rng.next_range_f(-pen_span, pen_span);
        slot.pen_init_yaw = env_rng.next_range_f(-0.95f, 0.95f);
        slot.sticker_side_sign = env_rng.next_bool(0.5f) ? 1.0f : -1.0f;
    }

    // Populate privacy dividers (Normal / Broken / None) matched strictly to non-trough wall slots & exact sizes!
    populate_floor_plan_dividers(round.floor_plan, slot_styles, n_slots, env_rng, slot_sizes);

    // Keep social neighbors on the SAME bank and never standing in front of an OutOfOrder urinal!
    for (uint8_t idx = 0u; idx < n_slots; ++idx) {
        auto& slot = round.urinals[idx];
        const uint8_t bank = (idx < FloorPlanSpec::kMaxUrinals) ? round.floor_plan.urinal_bank_id[idx] : 0u;
        auto valid_neighbor = [&](int other) noexcept -> bool {
            if (other < 0 || other >= static_cast<int>(n_slots)) return false;
            const uint8_t oi = static_cast<uint8_t>(other);
            if (oi < FloorPlanSpec::kMaxUrinals && round.floor_plan.urinal_bank_id[oi] != bank) return false;
            return round.urinals[oi].condition != UrinalCondition::OutOfOrder;
        };
        if (slot.has_neighbor_left && !valid_neighbor(static_cast<int>(idx) - 1)) {
            slot.has_neighbor_left = false;
            if (valid_neighbor(static_cast<int>(idx) + 1)) slot.has_neighbor_right = true;
        }
        if (slot.has_neighbor_right && !valid_neighbor(static_cast<int>(idx) + 1)) {
            slot.has_neighbor_right = false;
            if (valid_neighbor(static_cast<int>(idx) - 1)) slot.has_neighbor_left = true;
        }
    }

    // Room-wide stray floor tissues placed strictly inside walkable zones of the active FloorPlanSpec!
    round.floor_tissues.clear();
    const float tissue_p = clamp_val(w.prop_floor_tissues, 0.0f, 1.0f);
    if (env_rng.next_bool(tissue_p)) {
        const uint32_t max_count = (tissue_p >= 0.55f) ? 7u : 3u;
        const uint32_t min_count = (tissue_p >= 0.55f) ? 3u : 1u;
        const uint32_t count = min_count + env_rng.next_bounded(max_count - min_count + 1u);
        round.floor_tissues.reserve(count);
        for (uint32_t i = 0; i < count; ++i) {
            for (int attempt = 0; attempt < 16; ++attempt) {
                const float tx = env_rng.next_range_f(round.floor_plan.bounds_min_x + 0.55f,
                                                      round.floor_plan.bounds_max_x - 0.55f);
                const float tz = env_rng.next_range_f(round.floor_plan.bounds_min_z + 0.55f,
                                                      round.floor_plan.bounds_max_z - 0.55f);
                if (round.floor_plan.is_point_walkable(tx, tz, 0.48f, 0.30f)) {
                    FloorTissueSpec ts{};
                    ts.x = tx;
                    ts.z = tz;
                    ts.yaw = env_rng.next_range_f(0.0f, kTwoPi);
                    ts.scale = env_rng.next_range_f(0.82f, 1.28f);
                    round.floor_tissues.push_back(ts);
                    break;
                }
            }
        }
    }

    // Low-probability real-life social-cringe environmental events (OpenDoorPassersby & MoppingAuntie)
    round.open_door_event = env_rng.next_bool(clamp_val(w.open_door_prob, 0.0f, 0.85f));
    round.mopping_auntie_event = env_rng.next_bool(clamp_val(w.mopping_auntie_prob, 0.0f, 0.85f));

    // Tag urinal slots with genuine geometric doorway line-of-sight (blocked by L-corners & center island!)
    for (uint8_t idx = 0u; idx < n_slots; ++idx) {
        const Vec3 stand = round.floor_plan.urinal_stand_pos(idx, 0.34f, 1.35f);
        round.urinals[idx].exposed_to_open_door =
            round.open_door_event && round.floor_plan.is_exposed_to_open_door(stand);
    }
}

[[nodiscard]] inline GeneratedRound generate_round(
    const GameConfig& cfg,
    uint64_t base_seed,
    uint32_t round_index,
    bool daily_challenge = false,
    uint32_t rule_version = kCurrentRuleVersion,
    std::string_view theme_id = "",
    int forced_floor_plan = -1,
    int forced_venue_edition = -1)
{
    GeneratedRound round{};
    round.rule_version = rule_version;
    round.seed = base_seed;
    round.round_index = round_index < 1u ? 1u : round_index;
    round.budget = compute_round_budget(round.round_index);
    round.daily_challenge = daily_challenge;

    const uint64_t round_seed = splitmix64(base_seed ^ (static_cast<uint64_t>(round.round_index) * 0x9E3779B97F4A7C15ULL) ^
                                           (static_cast<uint64_t>(rule_version) << 48U));
    Pcg32 rng(round_seed, 0xD00D1E55ULL);

    // Deterministic architectural floor plan & modifiers (9 world restroom topologies; Classic highest weight!)
    const uint8_t req_urinals = static_cast<uint8_t>(3u + rng.next_bounded(3u));
    {
        const uint64_t arch_seed = splitmix64(
            round.seed ^
            (static_cast<uint64_t>(round.round_index) * 0x517CC1B727220A95ULL) ^
            (static_cast<uint64_t>(round.rule_version) << 44U) ^
            0xA7C01801ULL);
        Pcg32 arch_rng(arch_seed, 0x601D0180ULL);

        const FloorPlanKind kind = (forced_floor_plan >= 0 && forced_floor_plan < static_cast<int>(FloorPlanKind::Count))
            ? static_cast<FloorPlanKind>(forced_floor_plan)
            : roll_floor_plan_kind(arch_rng);
        round.floor_plan = build_floor_plan_spec(kind, arch_rng, req_urinals);

        // Randomized InvertedCeilingUrinal placement strictly inside valid ceiling spots (spot 0 = 55% baseline)
        const float cr = arch_rng.next_float01();
        uint8_t spot = 0u;
        if (cr < 0.55f)      spot = 0u;
        else if (cr < 0.67f) spot = 1u;
        else if (cr < 0.79f) spot = 2u;
        else if (cr < 0.90f) spot = 3u;
        else                 spot = 4u;
        if (spot >= round.floor_plan.ceiling_spot_count) spot = 0u;
        round.ceiling_urinal_spot_index = spot;
        round.ceiling_urinal_pos = round.floor_plan.ceiling_spots[spot];

        // Independent deterministic roll for random Restroom Speaker Music & Gesture Rhythm Track
        const uint64_t mus_seed = splitmix64(arch_seed ^ 0x50EA4E870017ULL);
        Pcg32 mus_rng(mus_seed, 0xB3A70170ULL);
        const float mr = mus_rng.next_float01();
        if (mr < 0.11f) {
            round.speaker_music_mode = SpeakerMusicMode::FromStart;
        } else if (mr < 0.26f) {
            round.speaker_music_mode = SpeakerMusicMode::SuddenMidAim;
        } else {
            round.speaker_music_mode = SpeakerMusicMode::None;
        }
        round.speaker_track_id = static_cast<uint8_t>(mus_rng.next_bounded(3u));
        round.speaker_sudden_trigger_sec = mus_rng.next_range_f(3.2f, 6.6f);
    }

    round.urinal_count = round.floor_plan.urinal_count;
    round.safe_urinal_index = static_cast<uint8_t>(rng.next_bounded(round.urinal_count));
    round.door_is_push = rng.next_bool(0.55f);

    // Build deterministic candidate index list and shuffle via PCG32
    std::vector<std::size_t> global_pool;
    std::vector<std::size_t> local_pool;
    for (std::size_t i = 0; i < cfg.anomalies.size(); ++i) {
        if (detail::is_global_mount(cfg.anomalies[i].mount_point)) {
            global_pool.push_back(i);
        } else {
            local_pool.push_back(i);
        }
    }
    rng.shuffle(std::span<std::size_t>(global_pool));
    rng.shuffle(std::span<std::size_t>(local_pool));

    // Spend ~60% of budget on global restroom / emitter anomalies
    int32_t global_budget = std::max<int32_t>(1, (round.budget * 6) / 10);
    int32_t spent_global = 0;
    for (std::size_t idx : global_pool) {
        const auto& a = cfg.anomalies[idx];
        if (spent_global + a.budget_cost > global_budget) continue;
        if (detail::conflicts_with_any(a, round.global_anomaly_ids, cfg)) continue;
        round.global_anomaly_ids.push_back(a.id);
        round.global_anomalies = set_anomaly(round.global_anomalies, a.bit);
        spent_global += a.budget_cost;
        if (spent_global >= global_budget) break;
    }

    // Populate each urinal slot; guarantee safe_urinal_index stays low-risk (no local hazards)
    round.urinals.resize(round.urinal_count);
    for (uint8_t s = 0; s < round.urinal_count; ++s) {
        auto& slot = round.urinals[s];
        slot.slot_index = s;
        slot.is_safe_urinal = (s == round.safe_urinal_index);
        slot.combined_multiplier = 1.0f;

        for (const auto& gid : round.global_anomaly_ids) {
            if (const auto* ga = cfg.find_anomaly(gid)) {
                slot.combined_multiplier *= ga->score_multiplier;
            }
        }

        if (slot.is_safe_urinal) {
            // Guaranteed safe urinal: no local hardware/social anomalies
            continue;
        }

        // Assign 1..2 local anomalies within remaining budget
        int32_t local_budget = std::max<int32_t>(2, round.budget - spent_global + 2);
        int32_t spent_local = 0;
        std::vector<std::string> combined_ids = round.global_anomaly_ids;

        std::vector<std::size_t> slot_pool = local_pool;
        rng.shuffle(std::span<std::size_t>(slot_pool));

        for (std::size_t idx : slot_pool) {
            const auto& a = cfg.anomalies[idx];
            if (spent_local + a.budget_cost > local_budget) continue;
            if (detail::conflicts_with_any(a, combined_ids, cfg)) continue;
            slot.local_anomaly_ids.push_back(a.id);
            combined_ids.push_back(a.id);
            slot.local_anomalies = set_anomaly(slot.local_anomalies, a.bit);
            slot.combined_multiplier *= a.score_multiplier;
            spent_local += a.budget_cost;
            if (slot.local_anomaly_ids.size() >= 2u) break;
        }

        // Social neighbor presence (Buffer Urinal Rule comedy)
        if (has_anomaly(slot.local_anomalies, AnomalyBit::ChattyBossNeighbor) ||
            has_anomaly(slot.local_anomalies, AnomalyBit::FirehoseNeighbor) ||
            has_anomaly(slot.local_anomalies, AnomalyBit::SideEyePeeker)) {
            if (s > 0) slot.has_neighbor_left = true;
            else slot.has_neighbor_right = true;
        }
    }

    populate_round_environment(round, cfg, theme_id, forced_venue_edition);
    return round;
}

} // namespace gp
