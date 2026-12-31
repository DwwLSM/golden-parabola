#pragma once
// =============================================================================
// src/core/game_session.hpp — Complete 4-Beat Diegetic Restroom Loop & 15 Anomalies
// =============================================================================
// 1. State Invariants:
//    - Seamless 4-beat cycle: Lobby -> Approach -> Aiming -> FinalDrop ->
//      ExitFaucet -> ExitStealthWash -> ExitDoor -> ExhibitionSummary -> Lobby.
//    - Hold-It Tension climbs in Lobby (including passing by the mirror!) and
//      pauses ONLY while actively inside MirrorSettings or HygieneBoard states.
//    - Sneeze Telegraph (1.2s) is strictly scheduled so it NEVER overlaps with
//      Final Drop Metaphysics (tau < 0.14 suppresses new sneezes).
//    - All 15 anomalies, 5 drinks, 4 deadpan Cringe Endings, Daily Seed, and
//      Emergency Cleaner Rescue (0.7s anti-misclick lock) have real physical,
//      acoustic, or gameplay effects — zero TODO placeholders.
// 2. Ownership & Boundaries:
//    - Pure headless state machine owning FluidSimulator, StyleMeter,
//      AcousticMaskingScheduler, and SaveData. Zero SDL/GL/audio dependencies.
// 3. Concurrency & Performance Contract:
//    - Accumulates frame dt and advances physics strictly at 1/120s fixed steps.
//    - Capable of running 50+ full headless automated rounds in milliseconds
//      with zero memory leaks or dangling state.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER pause Hold-It Tension merely because the camera looks at the mirror
//      while walking past; only explicit MirrorSettings/HygieneBoard pause it.
//    - NEVER trigger ads during Beat 3 (Aiming / FinalDrop).
// =============================================================================

#include "acoustics.hpp"
#include "ad_service.hpp"
#include "compat.hpp"
#include "config_loader.hpp"
#include "data_models.hpp"
#include "exhibition_card.hpp"
#include "fluid_sim.hpp"
#include "gesture_rhythm.hpp"
#include "input_semantics.hpp"
#include "math.hpp"
#include "piano.hpp"
#include "prng.hpp"
#include "run_generator.hpp"
#include "save_system.hpp"
#include "style_meter.hpp"
#include "urban_circuit.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace gp {

enum class GameBeat : uint8_t {
    Lobby = 0,
    MirrorSettings,     // Tension paused
    HygieneBoard,       // Tension paused (Daily Seed, Codex, High Scores)
    VendingMachine,     // Pick Drink Build (Tension paused while picking)
    Approach,           // Walking / Rushing toward chosen urinal
    Aiming,             // Core physics gameplay (Beat 3)
    FinalDrop,          // Last-drop timing metaphysics (0.3s..1.2s hidden drop)
    ExitFaucet,         // Beat 4a: Tsundere sensor faucet
    ExitStealthWash,    // Beat 4b: Phantom handwash stealth
    ExitDoor,           // Beat 4c: Push/Pull sign door check
    ExhibitionSummary,  // CPU art card + share query + next seamless loop
    CringeEnding,       // 4 deadpan non-death social embarrassment freeze-frames
    PausedPointerLost,  // Auto-pause on Esc / Pointer Lock loss during Aiming
    PausedMenu,         // Cohesive Esc pause menu (Lobby or Aiming)
    WeddingEnding,      // Secret "Restroom Romance" hand-holding exit & chapel ending
    PianoRhythm,        // 4-lane (D F J K) restroom piano rhythm mini-game
    DawnAscension       // Exit 8 True Golden Parabola sunrise coastal overpass finale
};

enum class LobbyTarget : uint8_t {
    None = 0,
    Urinal,
    VendingMachine,
    Mirror,
    HygieneBoard,
    ExitDoor,
    StallDoor,
    Toilet,
    Sink,
    TissueDispenser,
    PianoKey,
    PianoBody,
    CleaningAuntie,
    ExteriorPickup,
    BunnyGirlNpc,
    SchoolNpc,
    HandDryer,
    SchoolLocker,
    ComicConCoser,
    RaceCar,
    CornerRestroom,
    UrbanClue,
    SuccubusGuide
};

enum class CringeEndingType : uint8_t {
    VanishSmoke = 0,
    FuriousMop,
    EternalWash,
    WetFloorAvalanche,
    SinkCoverUp
};

[[nodiscard]] constexpr const char* cringe_ending_loc_key(CringeEndingType t) noexcept {
    switch (t) {
        case CringeEndingType::VanishSmoke:       return "cringe.vanish_smoke";
        case CringeEndingType::FuriousMop:        return "cringe.furious_mop";
        case CringeEndingType::EternalWash:       return "cringe.eternal_wash";
        case CringeEndingType::WetFloorAvalanche: return "cringe.wet_floor_avalanche";
        case CringeEndingType::SinkCoverUp:       return "cringe.sink_cover_up";
        default:                                  return "cringe.vanish_smoke";
    }
}

struct AudioCueEvents {
    bool cough_triggered{false};
    bool sneeze_telegraph_started{false};
    bool sneeze_fired{false};
    bool final_drop_shake{false};
    bool final_drop_perfect_ding{false};
    bool final_drop_shoe_slap{false};
    bool door_bonk{false};
    bool door_clean_open{false};
    bool faucet_burst{false};
    bool fizz_pop{false};
    bool fly_bullet_time_ping{false};
    bool cringe_triggered{false};
    bool qte_success{false};
    bool qte_fail{false};
    bool ceiling_anomaly_discovered{false};
    bool out_of_order_buzz{false};
    bool prop_pen_clack{false};
    bool ice_hiss{false};
    bool hallway_passerby{false};
    bool wedding_organ_oops{false};
    bool tremble_started{false};
    bool wet_pants_splash{false};
    bool door_jammed{false};
    bool tissue_grab{false};
    bool tissue_stick_dry{false};
    bool tissue_stick_wet{false};
    bool gesture_hit_perfect{false};
    bool gesture_hit_great{false};
    bool gesture_miss{false};
    bool speaker_music_kicked_in{false};
    uint8_t piano_note_midi{0};     // 21..108 = exact 88-key MIDI pitch played this frame
    uint8_t piano_note_velocity{0};
    bool piano_rhythm_miss{false};
    bool pickup_drink{false};
    bool pickup_extension{false};
    bool bunny_girl_chime{false};
    bool hand_dryer_blast{false};
    bool locker_creak{false};
    bool car_door_thud{false};
    bool car_speed_bump{false};
    bool clue_discovered{false};
    bool ascension_chime{false};
};

struct SessionSnapshot {
    GameBeat beat{GameBeat::Lobby};
    uint32_t round_index{1};
    uint64_t seed{0};
    int64_t score{0};
    float hold_it_tension{0.0f};      // [0, 1]
    float embarrassment{0.0f};        // [0, 100]
    float tau_remaining{1.0f};        // [0, 1]
    float breath_remaining{1.0f};     // [0, 1]
    float screen_shake{0.0f};         // Visual feedback
    float light_level{1.0f};          // Drops to 0.12 when Faulty Sound Light blacks out
    bool sound_light_dark{false};
    bool sneeze_telegraphing{false};
    float sneeze_countdown{0.0f};
    bool boss_qte_active{false};
    float boss_qte_timer{0.0f};
    bool side_eye_active{false};
    float side_eye_timer{0.0f};
    bool ceiling_urinal_spotted{false};
    float ceiling_urinal_flash{0.0f};
    bool bullet_time_active{false};
    bool rescue_button_ready{false};  // True only after 0.7s anti-misclick lock
    bool rescue_used_this_run{false};
    bool daily_challenge{false};
    bool door_is_push{true};
    CringeEndingType cringe_type{CringeEndingType::VanishSmoke};
    AcousticSample acoustics{};
    StyleRank style_rank{StyleRank::D};
    float style_gauge{0.0f};
    const char* latest_combo_key{""};
    uint32_t combo_event_seq{0};
    const char* banter_loc_key{""};
    uint32_t banter_event_seq{0};
    std::string ad_status_loc_key;
    uint8_t selected_urinal{0};
    LobbyTarget hovered_target{LobbyTarget::None};
    int8_t hovered_urinal_index{-1};
    bool approach_rushing{false};
    AnomalyMask active_anomalies{0};
    Vec3 player_pos{0.0f, 1.62f, 2.5f};
    float player_yaw{0.0f};
    float player_pitch{0.0f};
    float lateral_slip_x{0.0f};
    float stance_z_offset{0.0f};
    float aim_yaw{0.0f};
    float aim_pitch{-0.22f};
    float split_yaw_offset{0.0f};
    float final_drop_ring_phase{0.0f};
    float exit_progress{0.0f};
    bool stealth_passerby_looking{false};

    // v0.1.4 Active Urinal Style, Porcelain Size, Malfunction & Interactive Basin Props State
    UrinalStyle active_urinal_style{UrinalStyle::StandardPorcelain};
    PorcelainSizeVariant active_porcelain_size{PorcelainSizeVariant::Classic};
    UrinalCondition active_urinal_condition{UrinalCondition::Working};
    float active_mount_y_offset{0.0f};
    float clogged_water_level{0.0f};
    BasinPropMask active_basin_props{0};
    float pen_x{0.0f};
    float pen_z{-0.35f};
    float pen_yaw{0.35f};
    float pen_spin_vel{0.0f};
    bool pen_interacted{false};
    float ice_remaining{0.0f};
    bool ice_melted_completely{false};
    float sticker_flash{0.0f};
    bool sticker_interacted{false};
    bool cake_interacted{false};

    // v0.1.5 / v0.1.8 Dynamic Social-Cringe Events, Talkable Auntie & Secret Wedding Ending State
    bool open_door_active{false};
    float passerby_x{3.4f};
    bool passerby_in_doorway{false};
    bool open_door_exposed_now{false};
    bool auntie_active{false};
    float auntie_x{-0.85f};
    Vec3 auntie_pos{-0.85f, 0.0f, 1.06f};
    float auntie_yaw{0.0f};
    float auntie_dir{1.0f};
    float auntie_mop_phase{0.0f};
    bool auntie_talking{false};
    bool auntie_reply_active{false};
    float auntie_reply_timer{0.0f};
    bool gay_prompt_active{false};
    float gay_prompt_timer{0.0f};
    bool wedding_funeral_gag{false};
    float wedding_elapsed_sec{0.0f};
    bool wedding_in_chapel{false};
    WeddingMusicState wedding_music{WeddingMusicState::Off};
    bool wedding_oops_caption{false};

    // v0.1.6 / v0.1.8 3-Stage Hold-It Comedy, World Floor Plans, Dividers, Interactive Doors & Wet-Tissue Sandbox State
    HoldItStage hold_it_stage{HoldItStage::Climbing};
    float tremble_remaining_sec{0.0f};
    bool wet_pants{false};
    Vec3 wet_pants_puddle_pos{0.0f, 0.005f, 2.35f};
    FloorPlanKind floor_plan_kind{FloorPlanKind::Classic};
    DividerState divider_state{DividerState::Normal};
    bool ultra_dense_urinals{false};
    float room_reverb_scale{1.0f};
    RestroomLayout layout{RestroomLayout::Classic};
    uint8_t stall_count{0};
    bool has_window{false};
    Vec3 ceiling_urinal_pos{0.0f, 3.05f, 1.45f};
    bool lobby_door_open{false};
    float lobby_door_jam_wiggle{0.0f};
    std::array<bool, 3> stall_door_open{false, false, false};
    int8_t hovered_stall_index{-1};
    HeldTissueState held_tissue{HeldTissueState::None};
    uint32_t placed_tissue_count{0};
    uint32_t placed_dry_tissue_count{0};
    uint32_t placed_wet_tissue_count{0};
    float sink_wetting_flash{0.0f};

    // v0.1.7 Synced Final Drop, Free-Walk Sink/Exit, Speaker Gesture Rhythm & 88-Key Piano State
    FinalDropVerdict final_drop_verdict{FinalDropVerdict::Pending};
    float final_drop_verdict_timer{0.0f};
    float final_drop_target_sec{0.80f};
    float final_drop_jolt{0.0f};

    bool post_aim_phase{false};
    bool hands_washed{false};
    bool unwashed_escape{false};
    bool clean_wash_exit{false};

    bool speaker_music_active{false};
    uint8_t speaker_track_id{0};
    int32_t gesture_combo{0};
    RhythmVerdict gesture_verdict{RhythmVerdict::None};
    float gesture_verdict_timer{0.0f};
    std::array<VisibleGesturePrompt, AimGestureTrack::kMaxVisible> gesture_prompts{};
    uint8_t gesture_prompt_count{0};

    PianoStyle piano_style{PianoStyle::None};
    int8_t hovered_piano_key{-1}; // 0..87 when aiming at a specific key
    uint8_t last_piano_midi{0};
    float last_piano_freq{0.0f};
    uint8_t piano_song_index{0};
    int32_t piano_rhythm_combo{0};
    int32_t piano_rhythm_max_combo{0};
    int32_t piano_rhythm_score{0};
    int32_t piano_coins_earned_round{0};
    bool piano_rhythm_finished{false};
    RhythmVerdict piano_rhythm_verdict{RhythmVerdict::None};
    float piano_rhythm_verdict_timer{0.0f};
    std::array<float, 4> piano_lane_flash{0.0f, 0.0f, 0.0f, 0.0f};
    std::array<VisiblePianoNote, PianoRhythmGame::kMaxVisible> piano_visible_notes{};
    uint8_t piano_visible_note_count{0};

    // v0.1.9 Explorable Exterior Venues, Wild Drinks, Hold-It Extension Pickups & Bunny Girl NPC
    ExteriorVenueKind exterior_venue_kind{ExteriorVenueKind::Office};
    ExteriorEdition exterior_edition{ExteriorEdition::Classic};
    uint8_t exterior_floor_count{1};
    uint8_t exterior_rooms_per_wing{0};
    uint8_t exterior_accent_palette{0};
    float player_floor_y{0.0f};
    int8_t player_floor_level{1}; // 1=1F, 2=2F, 3=3F, 4=Rooftop
    bool player_outside_restroom{false};
    int8_t hovered_pickup_index{-1};
    float ext_duration_bonus{0.0f};
    float ext_score_mult_bonus{0.0f};
    float ext_recoil_scatter_bonus{0.0f};
    float ext_oscillation_bonus{0.0f};
    float ext_rhythm_combo_mult{1.0f};
    bool ext_has_tint_override{false};
    Vec4 ext_tint_override{0.96f, 0.85f, 0.28f, 0.92f};
    bool ext_wild_split_queued{false};
    uint8_t ext_wild_drinks_count{0};
    uint8_t ext_hold_items_count{0};
    float hold_it_pause_remaining{0.0f};
    float hold_it_rate_scale{1.0f};
    const char* last_pickup_name_key{""};

    bool bunny_girl_present{false};
    BunnyServerVariant bunny_server_variant{BunnyServerVariant::ClassicDeadpan};
    BunnyFaceStyle bunny_face_style{BunnyFaceStyle::ProceduralAnime};
    BunnyEarPose bunny_ear_pose{BunnyEarPose::Upright};
    Vec3 bunny_girl_pos{0.0f, 0.0f, 0.0f};
    float bunny_girl_yaw{0.0f};
    bool bunny_girl_talking{false};
    bool bunny_girl_reply_active{false};
    float bunny_girl_reply_timer{0.0f};
    bool bunny_girl_drink_claimed{false};

    // v0.1.13 90s School Randomized Atmosphere & Interactive Campus NPCs
    SchoolTimeMood school_mood{SchoolTimeMood::SunlitAfternoon};
    SchoolChalkboardKind school_chalkboard{SchoolChalkboardKind::ParabolaMath};
    uint8_t school_motto_variant{0};
    uint8_t school_hallway_flavor{0};
    SchoolKeeperVariant school_keeper_variant{SchoolKeeperVariant::WarmAuntie};
    int8_t hovered_school_npc{-1}; // 0=Keeper, 1=Dean, 2=Classmate
    bool school_keeper_present{false};
    Vec3 school_keeper_pos{};
    float school_keeper_yaw{0.0f};
    bool school_keeper_gift_claimed{false};
    bool school_dean_present{false};
    bool school_dean_at_window{true};
    Vec3 school_dean_pos{};
    float school_dean_yaw{0.0f};
    bool school_classmate_present{false};
    uint8_t school_classmate_desk{0};
    Vec3 school_classmate_pos{};
    float school_classmate_yaw{0.0f};
    bool school_classmate_helped{false};
    bool school_npc_reply_active{false};
    float school_npc_reply_timer{0.0f};
    SchoolNpcRole school_npc_reply_role{SchoolNpcRole::TuckShopKeeper};

    // v0.1.14.1 90s School 7 Openable Interactive Hallway Lockers + Hand Dryer
    int8_t hovered_school_locker{-1}; // 0..6 when hovering a school hallway locker
    std::array<bool, ExteriorVenueSpec::kSchoolLockerCount> school_locker_open{};
    std::array<bool, ExteriorVenueSpec::kSchoolLockerCount> school_locker_jammed{};
    std::array<bool, ExteriorVenueSpec::kSchoolLockerCount> school_locker_looted{};
    std::array<uint8_t, ExteriorVenueSpec::kSchoolLockerCount> school_locker_content{};
    float school_locker_jam_wiggle{0.0f};
    int8_t school_locker_jam_idx{-1};
    float hand_dryer_blast_timer{0.0f};

    // v0.1.15.0 Mega Comic-Con Data-Driven CoserSlot Runtime State
    int8_t hovered_coser_slot{-1};
    uint8_t coser_count{0};
    std::array<Vec3, ExteriorVenueSpec::kMaxCoserSlots> coser_pos{};
    std::array<float, ExteriorVenueSpec::kMaxCoserSlots> coser_yaw{};
    std::array<bool, ExteriorVenueSpec::kMaxCoserSlots> coser_talking{};
    std::array<bool, ExteriorVenueSpec::kMaxCoserSlots> coser_drink_claimed{};
    bool coser_reply_active{false};
    float coser_reply_timer{0.0f};
    int8_t coser_reply_slot{-1};

    // Urban Circuit Drivable Arcade Race Car, Progressive Anomaly (0->1), 7 Clues, Succubus & Dawn Ascension
    bool in_vehicle{false};
    bool car_present{false};
    Vec3 car_world_pos{};
    float car_world_yaw{0.0f};
    float car_speed{0.0f};
    float car_steer_angle{0.0f};
    float car_wheel_spin{0.0f};
    float car_body_roll{0.0f};
    float car_body_pitch{0.0f};
    float car_drift_intensity{0.0f};
    float car_rpm_norm{0.0f};
    bool car_braking{false};
    bool car_headlights{true};
    bool car_radio_static{false};
    const char* car_radio_key{""};
    uint32_t car_drift_emit_seq{0};

    float anomaly_level{0.0f};       // [0.0..1.0] (exact 0.0 on fresh start!)
    float npr_2d_mix{0.0f};          // [0.0..1.0] live probabilistic 2D comic/uncanny blend (Option A + B)
    bool npr_2d_round_active{false}; // True if Option A rolled 2D-Active for current round
    bool npr_2d_slip_active{false};  // True during an Option B reality-slip / flicker episode
    Npr2dOverrideMode npr_2d_override{Npr2dOverrideMode::Auto};
    float anomaly_zone_prox{0.0f};   // [0.0..1.0] proximity to clue site / Exit 8 mist
    int anomaly_stage{0};            // 0=Normal, 1=Subtle, 2=3D->2D Uncanny, 3=Peak/Exit 8
    uint8_t urban_clues_found_count{0};
    bool exit8_unlocked{false};
    int8_t hovered_urban_clue{-1};   // 0..6 when aiming at a Seven Deadly Sins clue vignette
    bool succubus_present{false};
    Vec3 succubus_pos{};
    float succubus_yaw{0.0f};
    bool succubus_talking{false};
    bool succubus_reply_active{false};
    float succubus_reply_timer{0.0f};

    // Seven Deadly Sins Ghost Girls Urban Circuit Haunting State (indexed 0..6 = UrbanSinKind)
    std::array<bool, kUrbanClueCount> sin_ghost_present{};
    std::array<Vec3, kUrbanClueCount> sin_ghost_pos{};
    std::array<float, kUrbanClueCount> sin_ghost_yaw{};
    std::array<bool, kUrbanClueCount> sin_ghost_greeted{};
    uint8_t active_sin_ghost_count{0};
    HauntOverrideMode haunt_override{HauntOverrideMode::Auto};

    float dawn_mix{0.0f};            // [0..1] 1.0 during GameBeat::DawnAscension
    float dawn_elapsed_sec{0.0f};
    bool dawn_parabola_active{false};
    float dawn_parabola_progress{0.0f};
    bool dawn_epilogue_ready{false};
    uint8_t dawn_farewell_line{0};

    // v0.1.12 Lobby / Exterior Hold-Shift Crouch State
    bool player_crouching{false};
    float player_eye_height{1.62f};
};

class GameSession {
public:
    static constexpr std::size_t kMaxPlacedTissues = 64;

    void init(GameConfig cfg, SaveData save, IAdService* ad_service = nullptr) {
        cfg_ = std::move(cfg);
        save_ = std::move(save);
        ad_service_ = ad_service ? ad_service : &default_desktop_ads_;
        current_drink_id_ = "tap_water";
        if (save_.settings.equipped_theme_id.empty()) {
            save_.settings.equipped_theme_id = kRandomThemeId;
        } else if (save_.settings.equipped_theme_id != kRandomThemeId &&
                   cfg_.find_theme(save_.settings.equipped_theme_id) == nullptr) {
            save_.settings.equipped_theme_id = cfg_.themes.empty() ? std::string(kRandomThemeId) : cfg_.themes.front().id;
        }
        start_new_run(88421ULL, 1u, false, kCurrentRuleVersion);
    }

    void select_theme(std::string_view theme_id) {
        if (theme_id == kRandomThemeId || theme_id.empty()) {
            save_.settings.equipped_theme_id = kRandomThemeId;
        } else if (const RestroomTheme* th = cfg_.find_theme(theme_id)) {
            save_.settings.equipped_theme_id = th->id;
        } else {
            return;
        }
        // Refresh lobby urinal styles, malfunctions & props deterministically when switching theme before Aiming
        if (!round_.urinals.empty() &&
            (snap_.beat == GameBeat::Lobby || snap_.beat == GameBeat::MirrorSettings ||
             snap_.beat == GameBeat::HygieneBoard || snap_.beat == GameBeat::VendingMachine)) {
            populate_round_environment(round_, cfg_, save_.settings.equipped_theme_id, forced_venue_edition_);
            snap_.open_door_active = round_.open_door_event;
            snap_.lobby_door_open = round_.open_door_event;
            snap_.auntie_active = round_.mopping_auntie_event;
            snap_.floor_plan_kind = round_.floor_plan.kind;
            snap_.divider_state = round_.floor_plan.divider_state;
            snap_.ultra_dense_urinals = round_.floor_plan.ultra_dense_urinals;
            snap_.room_reverb_scale = round_.floor_plan.reverb_scale;
            snap_.layout = round_.layout;
            snap_.stall_count = round_.stall_count;
            snap_.has_window = round_.has_window;
            snap_.ceiling_urinal_pos = round_.ceiling_urinal_pos;
            snap_.piano_style = round_.piano_style;
            sync_exterior_venue_snapshot();
        }
    }

    [[nodiscard]] const RestroomTheme& current_theme() const noexcept {
        const RestroomTheme* th = cfg_.find_theme(round_.theme_id);
        return th ? *th : cfg_.themes.front();
    }

    [[nodiscard]] std::string_view theme_preference() const noexcept {
        return save_.settings.equipped_theme_id;
    }

    void apply_share_link(const ShareLinkParams& params) {
        if (!params.drink_id.empty() && cfg_.find_drink(params.drink_id) != nullptr) {
            current_drink_id_ = params.drink_id;
        }
        const uint64_t s = params.has_seed ? params.seed : 88421ULL;
        start_new_run(s, 1u, params.is_daily, params.rule_version);
    }

    void start_daily_toilet(int32_t year, int32_t month, int32_t day) {
        current_drink_id_ = "tap_water"; // Pure skill standard for Daily Toilet
        start_new_run(compute_daily_seed(year, month, day), 1u, true, kCurrentRuleVersion);
    }

    void start_new_run(
        uint64_t seed,
        uint32_t round_index = 1u,
        bool daily = false,
        uint32_t rule_ver = kCurrentRuleVersion,
        int forced_floor_plan = -1,
        int forced_venue_edition = -2)
    {
        if (forced_venue_edition >= -1 && forced_venue_edition <= 2) {
            forced_venue_edition_ = forced_venue_edition;
        }
        base_seed_ = seed;
        rule_version_ = rule_ver;
        daily_challenge_ = daily;
        round_ = generate_round(cfg_, base_seed_, round_index, daily_challenge_, rule_version_,
                                save_.settings.equipped_theme_id, forced_floor_plan, forced_venue_edition_);
        rng_.reseed(seed ^ (static_cast<uint64_t>(round_index) * 0x517CC1B727220A95ULL), 0x100B1E55ULL);

        const auto& fp = round_.floor_plan;
        snap_ = SessionSnapshot{};
        snap_.beat = GameBeat::Lobby;
        snap_.round_index = round_.round_index;
        snap_.seed = round_.seed;
        snap_.daily_challenge = daily_challenge_;
        snap_.door_is_push = round_.door_is_push;
        snap_.open_door_active = round_.open_door_event;
        snap_.lobby_door_open = round_.open_door_event;
        snap_.auntie_active = round_.mopping_auntie_event;
        snap_.floor_plan_kind = fp.kind;
        snap_.divider_state = fp.divider_state;
        snap_.ultra_dense_urinals = fp.ultra_dense_urinals;
        snap_.room_reverb_scale = fp.reverb_scale;
        snap_.layout = round_.layout;
        snap_.stall_count = round_.stall_count;
        snap_.has_window = round_.has_window;
        snap_.ceiling_urinal_pos = round_.ceiling_urinal_pos;
        snap_.piano_style = round_.piano_style;
        snap_.speaker_music_active = (round_.speaker_music_mode == SpeakerMusicMode::FromStart);
        snap_.speaker_track_id = round_.speaker_track_id;
        snap_.stall_door_open = {false, false, false};
        snap_.passerby_x = 3.4f;
        auntie_patrol_t_ = 0.25f;
        snap_.auntie_pos = lerp_v3(fp.auntie_patrol_a, fp.auntie_patrol_b, auntie_patrol_t_);
        snap_.auntie_x = snap_.auntie_pos.x;
        snap_.auntie_dir = 1.0f;
        snap_.auntie_mop_phase = 0.0f;
        snap_.auntie_talking = false;
        snap_.auntie_reply_active = false;
        snap_.auntie_reply_timer = 0.0f;
        auntie_talking_timer_ = 0.0f;
        auntie_replied_this_round_ = false;
        auntie_talk_count_ = 0u;
        row_modifier_banter_done_ = false;
        snap_.active_anomalies = round_.global_anomalies;
        snap_.selected_urinal = round_.safe_urinal_index;
        snap_.player_pos = fp.spawn_pos;
        snap_.player_yaw = fp.spawn_yaw;
        snap_.player_pitch = 0.0f;

        sync_exterior_venue_snapshot();
        bunny_talking_timer_ = 0.0f;
        bunny_replied_this_round_ = false;
        bunny_talk_count_ = 0u;
        wild_split_timer_ = 0.0f;
        pending_pickup_drink_cue_ = false;
        pending_pickup_ext_cue_ = false;
        pending_bunny_chime_cue_ = false;
        pending_hand_dryer_cue_ = false;
        pending_locker_creak_cue_ = false;
        effective_drink_ = current_drink();

        placed_tissues_ = {};
        placed_tissue_cursor_ = 0u;
        wet_tissue_banter_done_ = false;
        tissue_grab_banter_done_ = false;
        tremble_half_banter_done_ = false;
        pending_door_jammed_cue_ = false;
        pending_door_toggle_cue_ = false;
        pending_faucet_cue_ = false;
        pending_tissue_grab_cue_ = false;
        pending_tissue_stick_dry_cue_ = false;
        pending_tissue_stick_wet_cue_ = false;
        pending_piano_midi_ = 0u;
        pending_piano_lane_ = {false, false, false, false};
        piano_key_press_.fill(0.0f);
        piano_coins_this_round_ = 0;
        piano_freeplay_notes_ = 0;
        piano_rhythm_.start_song(0u, 0);
        gesture_track_.reset();
        speaker_sudden_fired_ = false;
        est_aim_duration_ = 24.0f;

        physics_accum_ = 0.0f;
        aim_elapsed_sec_ = 0.0f;
        score_float_ = 0.0;
        breath_sec_ = active_feel().breath_hold_max_sec;
        slip_velocity_x_ = 0.0f;
        sneeze_scheduled_sec_ = -1.0f;
        sneeze_triggered_ = false;
        sneeze_kick_rad_ = 0.0f;
        sound_light_timer_ = 5.0f;
        boss_qte_done_count_ = 0;
        side_eye_cooldown_ = 4.0f;
        bullet_time_timer_ = 0.0f;
        final_drop_hidden_sec_ = 0.65f;
        final_drop_elapsed_ = 0.0f;
        final_drop_shakes_ = 0;
        cringe_lock_timer_ = 0.0f;
        exit_timer_ = 0.0f;
        exit_faucet_waves_ = 0;
        exit_stealth_water_ = 0.0f;
        last_input_mode_ = InputMode::Desktop;
        pre_pause_beat_ = GameBeat::Lobby;
        banter_cooldown_sec_ = 0.0f;
        firehose_banter_count_ = 0;
        fly_banter_cooldown_ = 2.0f;
        out_of_order_cooldown_ = 0.0f;
        pending_out_of_order_cue_ = false;
        pen_vel_x_ = 0.0f;
        pen_clack_cooldown_ = 0.0f;
        ice_hiss_cooldown_ = 0.0f;
        ice_start_banter_done_ = false;
        clogged_banter_stage_ = 0;
        clogged_spill_timer_ = 0.0f;
        clogged_overflow_banter_done_ = false;
        passerby_cycle_t_ = 1.8f; // First passerby enters smoothly ~2s into round if OpenDoor active
        passerby_dir_ = 1.0f;
        passerby_cue_fired_ = false;
        open_door_banter_done_ = false;
        auntie_banter_cooldown_ = 2.0f;
        gay_prompt_eligible_ = false;
        gay_prompt_shown_ = false;
        gay_prompt_trigger_sec_ = -1.0f;
        wedding_oops_fired_ = false;
        active_sdf_ = cfg_.urinal_sdf;
        fluid_.clear_splats();

        card_dots_.clear();
        card_db_wave_.clear();
        card_dots_.reserve(256);
        card_db_wave_.reserve(256);
        card_ready_ = false;

        style_.reset();
        discover_round_anomalies_in_codex(round_.global_anomaly_ids);
    }

    void advance_to_next_round() {
        const uint32_t next_idx = round_.round_index + 1u;
        if (ad_service_) {
            ad_service_->maybe_show_interstitial(save_.total_rounds_completed);
        }
        start_new_run(base_seed_, next_idx, daily_challenge_, rule_version_);
    }

    // Pause-menu "Restart Round" — cleanly starts a fresh Lobby round (resets timers, Hold-It,
    // pickups, wet-pants/tissues, splats, crouch & beat) without triggering interstitial ads!
    void restart_round() {
        const uint32_t next_idx = daily_challenge_ ? 1u : (round_.round_index + 1u);
        start_new_run(base_seed_, next_idx, daily_challenge_, rule_version_);
    }

    void select_drink(std::string_view drink_id) {
        const DrinkDef* d = cfg_.find_drink(drink_id);
        if (!d) return;
        if (daily_challenge_ && !d->free_forever) return; // Pure standard in Daily
        if (d->free_forever || save_.has_drink(d->id)) {
            current_drink_id_ = d->id;
        } else if (save_.dignity_coins >= d->cost_dignity) {
            save_.dignity_coins -= d->cost_dignity;
            save_.unlock_drink(d->id);
            current_drink_id_ = d->id;
        }
    }

    void request_vending_sponsored_drink(std::string_view drink_id) {
        if (!ad_service_) return;
        const DrinkDef* d = cfg_.find_drink(drink_id);
        if (!d) return;
        ad_service_->show_rewarded(AdPlacement::VendingMachineDrink, daily_challenge_,
            [this, id = d->id](AdResult res) {
                if (res.outcome == AdOutcome::Rewarded) {
                    current_drink_id_ = id;
                    snap_.ad_status_loc_key.clear();
                } else {
                    snap_.ad_status_loc_key = res.fallback_loc_key;
                }
            });
    }

    void request_emergency_cleaner_rescue() {
        if (snap_.beat != GameBeat::CringeEnding) return;
        if (!snap_.rescue_button_ready || snap_.rescue_used_this_run) return;
        if (daily_challenge_) {
            snap_.ad_status_loc_key = "hud.ad_offline_fallback";
            return;
        }
        if (!ad_service_) return;
        ad_service_->show_rewarded(AdPlacement::CleanerEmergencyRescue, daily_challenge_,
            [this](AdResult res) {
                if (res.outcome == AdOutcome::Rewarded) {
                    snap_.rescue_used_this_run = true;
                    snap_.embarrassment = 35.0f;
                    snap_.hold_it_tension = std::fmin(snap_.hold_it_tension, 0.72f);
                    snap_.beat = (pre_cringe_beat_ == GameBeat::Aiming) ? GameBeat::Aiming : GameBeat::Lobby;
                    snap_.ad_status_loc_key.clear();
                } else {
                    snap_.ad_status_loc_key = res.fallback_loc_key;
                }
            });
    }

    void toggle_mirror_settings() {
        if (snap_.beat == GameBeat::Lobby || snap_.beat == GameBeat::PausedMenu ||
            snap_.beat == GameBeat::PausedPointerLost) {
            pre_modal_beat_ = (snap_.beat == GameBeat::Lobby) ? GameBeat::Lobby : pre_pause_beat_;
            snap_.beat = GameBeat::MirrorSettings;
        } else if (snap_.beat == GameBeat::MirrorSettings) {
            snap_.beat = (pre_modal_beat_ == GameBeat::Aiming || pre_modal_beat_ == GameBeat::FinalDrop)
                ? GameBeat::PausedMenu : GameBeat::Lobby;
        }
    }

    void toggle_hygiene_board() {
        if (snap_.beat == GameBeat::Lobby) {
            pre_modal_beat_ = GameBeat::Lobby;
            snap_.beat = GameBeat::HygieneBoard;
        } else if (snap_.beat == GameBeat::HygieneBoard) {
            snap_.beat = GameBeat::Lobby;
        }
    }

    void toggle_vending_machine() {
        if (snap_.beat == GameBeat::Lobby) {
            pre_modal_beat_ = GameBeat::Lobby;
            snap_.beat = GameBeat::VendingMachine;
        } else if (snap_.beat == GameBeat::VendingMachine) {
            snap_.beat = GameBeat::Lobby;
        }
    }

    void close_active_modal() {
        if (snap_.beat == GameBeat::MirrorSettings) {
            snap_.beat = (pre_modal_beat_ == GameBeat::Aiming || pre_modal_beat_ == GameBeat::FinalDrop)
                ? GameBeat::PausedMenu : GameBeat::Lobby;
        } else if (snap_.beat == GameBeat::HygieneBoard || snap_.beat == GameBeat::VendingMachine ||
                   snap_.beat == GameBeat::PianoRhythm) {
            snap_.beat = GameBeat::Lobby;
        } else if (snap_.beat == GameBeat::PausedMenu || snap_.beat == GameBeat::PausedPointerLost) {
            snap_.beat = pre_pause_beat_;
        }
    }

    void open_pause_menu() {
        if (snap_.beat == GameBeat::PausedMenu || snap_.beat == GameBeat::PausedPointerLost) return;
        if (snap_.beat == GameBeat::MirrorSettings || snap_.beat == GameBeat::HygieneBoard ||
            snap_.beat == GameBeat::VendingMachine || snap_.beat == GameBeat::PianoRhythm) {
            close_active_modal();
            return;
        }
        pre_pause_beat_ = snap_.beat;
        snap_.beat = GameBeat::PausedMenu;
    }

    void resume_from_pause() {
        if (snap_.beat == GameBeat::PausedPointerLost || snap_.beat == GameBeat::PausedMenu) {
            snap_.beat = pre_pause_beat_;
        }
    }

    bool trigger_approach_urinal(uint8_t slot_index, bool rush = false) {
        if (snap_.post_aim_phase) {
            out_of_order_cooldown_ = 0.85f;
            emit_banter("banter.post_aim_urinal.0", true);
            const Vec3 back = round_.floor_plan.urinal_stand_pos(slot_index < round_.urinal_count ? slot_index : 0u, 0.72f, 1.62f);
            snap_.player_pos = round_.floor_plan.resolve_walk_position(snap_.player_pos, back);
            return false;
        }
        if (snap_.hold_it_stage == HoldItStage::WetPants) {
            out_of_order_cooldown_ = 0.85f;
            emit_banter("banter.wet_pants_urinal.0", true);
            const Vec3 back = round_.floor_plan.urinal_stand_pos(slot_index < round_.urinal_count ? slot_index : 0u, 0.72f, 1.62f);
            snap_.player_pos = round_.floor_plan.resolve_walk_position(snap_.player_pos, back);
            return false;
        }
        if (slot_index >= round_.urinal_count) slot_index = round_.safe_urinal_index;
        if (round_.urinals[slot_index].condition == UrinalCondition::OutOfOrder) {
            if (snap_.hold_it_stage == HoldItStage::Climbing) {
                snap_.hold_it_tension = clamp_val(snap_.hold_it_tension + 0.055f, 0.0f, 1.0f);
            } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
                snap_.tremble_remaining_sec = std::fmax(0.05f, snap_.tremble_remaining_sec - 0.75f);
            }
            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.22f);
            pending_out_of_order_cue_ = true;
            out_of_order_cooldown_ = 0.90f;
            emit_banter((rng_.next_bounded(2u) == 0u) ? "banter.out_of_order.0" : "banter.out_of_order.1", true);
            const Vec3 back = round_.floor_plan.urinal_stand_pos(slot_index, 0.76f, 1.62f);
            snap_.player_pos = round_.floor_plan.resolve_walk_position(snap_.player_pos, back);
            return false;
        }
        snap_.selected_urinal = slot_index;
        snap_.beat = GameBeat::Approach;
        approach_rushing_ = rush;
        snap_.approach_rushing = rush;
        return true;
    }

    // Interactive Lobby Exit Door:
    //   - Post-Aiming free-walk: interacting with the exit door enters Beat 4 Push/Pull check & ExhibitionSummary!
    //   - Pre-Aiming Lobby: normal rounds toggle open/closed; OpenDoorPassersby stays jammed open!
    bool interact_lobby_door(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby) return false;
        if (snap_.post_aim_phase) {
            enter_exit_door();
            return true;
        }
        if (round_.open_door_event) {
            snap_.lobby_door_open = true;
            snap_.lobby_door_jam_wiggle = 1.0f;
            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.16f);
            if (out_cues) out_cues->door_jammed = true;
            else pending_door_jammed_cue_ = true;
            emit_banter("banter.door_jammed.0", true);
            return false;
        }
        snap_.lobby_door_open = !snap_.lobby_door_open;
        if (out_cues) out_cues->door_clean_open = true;
        else pending_door_toggle_cue_ = true;
        return true;
    }

    // Interactive Enclosed Stall Door toggle (supports 0..3 stalls!)
    bool interact_stall_door(uint8_t idx, AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || idx >= round_.stall_count || idx >= 3u) return false;
        snap_.stall_door_open[idx] = !snap_.stall_door_open[idx];
        if (out_cues) out_cues->door_clean_open = true;
        else pending_door_toggle_cue_ = true;
        return true;
    }

    // Talkable Cleaning Auntie interaction (Click / E when aiming at patrolling Auntie in Lobby!)
    bool interact_cleaning_auntie(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || !snap_.auntie_active) return false;

        // Pause patrol stride and turn Auntie directly toward the player!
        auntie_talking_timer_ = 5.5f;
        snap_.auntie_talking = true;
        const Vec3 to_player = snap_.player_pos - snap_.auntie_pos;
        if (length_sq({to_player.x, 0.0f, to_player.z}) > 1e-4f) {
            // Auntie mesh front faces +Z in local space; Pose2D::dir_to_world({0,0,1}) = {sin(yaw), 0, cos(yaw)}
            snap_.auntie_yaw = std::atan2(to_player.x, to_player.z);
        }

        // Count active floor splats for live context-aware reaction
        int active_splats = 0;
        for (const auto& sp : fluid_.splats()) {
            if (sp.active) ++active_splats;
        }

        const char* line_key = "banter.auntie_talk.polite.0";
        if (snap_.wet_pants) {
            line_key = "banter.auntie_talk.wet_pants";
        } else if (snap_.placed_wet_tissue_count > 0u) {
            line_key = "banter.auntie_talk.wet_tissue";
        } else if (active_splats > 0) {
            line_key = "banter.auntie_talk.splashed";
        } else if (round_.piano_style == PianoStyle::Grand) {
            line_key = "banter.auntie_talk.grand_piano";
        } else if (has_anomaly(round_.global_anomalies, AnomalyBit::InvertedCeilingUrinal)) {
            line_key = "banter.auntie_talk.ceiling_urinal";
        } else if (round_.floor_plan.divider_state == DividerState::None || round_.floor_plan.ultra_dense_urinals) {
            line_key = "banter.auntie_talk.no_dividers";
        } else {
            line_key = ((auntie_talk_count_ & 1u) == 0u)
                ? "banter.auntie_talk.polite.0"
                : "banter.auntie_talk.polite.1";
        }
        ++auntie_talk_count_;
        emit_banter(line_key, true);

        // Open quick optional [Space] "Sorry, Auntie!" reply prompt!
        snap_.auntie_reply_active = true;
        snap_.auntie_reply_timer = 5.0f;
        if (out_cues) out_cues->qte_success = true;
        return true;
    }

    // Quick [Space] apology/reply to Auntie: defuses embarrassment & awards +10 Dignity Coins (capped once/round)
    bool reply_to_cleaning_auntie(AudioCueEvents* out_cues = nullptr) {
        if (!snap_.auntie_reply_active || !snap_.auntie_active) return false;
        snap_.auntie_reply_active = false;
        snap_.auntie_reply_timer = 0.0f;
        snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - 20.0f);
        if (!auntie_replied_this_round_) {
            auntie_replied_this_round_ = true;
            save_.dignity_coins += 10;
            emit_banter("banter.auntie_reply.0", true);
        } else {
            emit_banter("banter.auntie_reply.1", true);
        }
        auntie_talking_timer_ = std::fmin(auntie_talking_timer_, 1.5f);
        if (out_cues) out_cues->qte_success = true;
        return true;
    }

    // Force-enable Cleaning Auntie in Lobby (for deterministic showcase/testing)
    void debug_enable_auntie() noexcept {
        round_.mopping_auntie_event = true;
        snap_.auntie_active = true;
        auntie_patrol_t_ = 0.45f;
        snap_.auntie_pos = lerp_v3(round_.floor_plan.auntie_patrol_a, round_.floor_plan.auntie_patrol_b, auntie_patrol_t_);
        snap_.auntie_x = snap_.auntie_pos.x;
    }

    // =========================================================================
    // v0.1.9 Exterior Venue Wild Drinks, Hold-It Extension Pickups & Bunny Girl NPC
    // =========================================================================
    [[nodiscard]] DrinkDef effective_drink() const noexcept {
        DrinkDef d = current_drink();
        d.duration_scale = clamp_val(d.duration_scale + snap_.ext_duration_bonus, 0.75f, 2.50f);
        d.score_multiplier = clamp_val(d.score_multiplier + snap_.ext_score_mult_bonus, 1.0f, 3.00f);
        d.recoil_scatter = clamp_val(d.recoil_scatter + snap_.ext_recoil_scatter_bonus, 0.0f, 0.045f);
        d.oscillation_amp = clamp_val(d.oscillation_amp + snap_.ext_oscillation_bonus, 0.0f, 0.16f);
        if (snap_.ext_has_tint_override) {
            d.stream_color_rgba = snap_.ext_tint_override;
        }
        return d;
    }

    bool collect_exterior_pickup(uint8_t idx, AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || idx >= round_.exterior_venue.pickup_count) return false;
        auto& p = round_.exterior_venue.pickups[idx];
        if (p.collected) return false;

        p.collected = true;
        snap_.last_pickup_name_key = p.name_key;

        if (p.category == ExteriorPickupCategory::WildDrink) {
            apply_wild_drink_effects(
                p.add_duration_scale, p.add_score_mult, p.add_recoil_scatter,
                p.add_oscillation_amp, p.rhythm_combo_mult, p.hold_it_bump,
                p.has_tint_override, p.stream_tint, p.is_gamble, p.banter_key, out_cues,
                p.queue_wild_split);
        } else if (p.category == ExteriorPickupCategory::HoldItRelief) {
            ++snap_.ext_hold_items_count;
            if (snap_.hold_it_stage == HoldItStage::Climbing) {
                snap_.hold_it_tension = clamp_val(snap_.hold_it_tension - p.relief_drop, 0.0f, 1.0f);
            } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
                // Instant Relief rescues player out of early Stage 2 trembling back to Climbing!
                if (snap_.tremble_remaining_sec >= 2.5f) {
                    snap_.hold_it_stage = HoldItStage::Climbing;
                    snap_.hold_it_tension = clamp_val(1.0f - p.relief_drop, 0.55f, 0.86f);
                    snap_.tremble_remaining_sec = 0.0f;
                    tremble_half_banter_done_ = false;
                } else {
                    snap_.tremble_remaining_sec = clamp_val(snap_.tremble_remaining_sec + 4.5f, 0.0f, 10.0f);
                }
            }
            if (out_cues) out_cues->pickup_extension = true;
            else pending_pickup_ext_cue_ = true;
            emit_banter(p.banter_key, true);
        } else if (p.category == ExteriorPickupCategory::HoldItPause) {
            ++snap_.ext_hold_items_count;
            snap_.hold_it_pause_remaining = clamp_val(snap_.hold_it_pause_remaining + p.pause_seconds, 0.0f, 14.0f);
            if (out_cues) out_cues->pickup_extension = true;
            else pending_pickup_ext_cue_ = true;
            emit_banter(p.banter_key, true);
        } else if (p.category == ExteriorPickupCategory::HoldItEndurance) {
            ++snap_.ext_hold_items_count;
            snap_.hold_it_rate_scale = clamp_val(snap_.hold_it_rate_scale * p.rate_multiplier, 0.45f, 1.0f);
            if (out_cues) out_cues->pickup_extension = true;
            else pending_pickup_ext_cue_ = true;
            emit_banter(p.banter_key, true);
        }
        return true;
    }

    // Interactive Nightclub Bunny Girl Server NPC: turns to player, grants complimentary House Special once/round,
    // delivers context-aware Stage-2/Stage-3/wet-tissue dialogue, and opens non-blocking [Space] quick-reply!
    bool interact_bunny_girl(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || !snap_.bunny_girl_present) return false;

        bunny_talking_timer_ = 6.0f;
        snap_.bunny_girl_talking = true;
        const Vec3 to_p = snap_.player_pos - snap_.bunny_girl_pos;
        if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
            snap_.bunny_girl_yaw = std::atan2(to_p.x, to_p.z);
        }

        const bool is_classic = (snap_.bunny_server_variant == BunnyServerVariant::ClassicDeadpan);
        const bool is_uncle   = (snap_.bunny_server_variant == BunnyServerVariant::GreasyUncle);
        const char* line_key = is_uncle
            ? "banter.bunny_uncle.chat.0"
            : (is_classic ? "banter.bunny_classic.chat.0" : "banter.bunny.chat.0");
        if (snap_.hold_it_stage == HoldItStage::WetPants || snap_.wet_pants) {
            line_key = is_uncle ? "banter.bunny_uncle.wet_pants" : "banter.bunny.wet_pants";
        } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
            line_key = is_uncle ? "banter.bunny_uncle.trembling" : "banter.bunny.trembling";
        } else if (snap_.held_tissue == HeldTissueState::Wet || snap_.placed_wet_tissue_count > 0u) {
            line_key = is_uncle ? "banter.bunny_uncle.wet_tissue" : "banter.bunny.wet_tissue";
        } else if (!snap_.bunny_girl_drink_claimed) {
            snap_.bunny_girl_drink_claimed = true;
            snap_.last_pickup_name_key = "pickup.club_bunny_special.name";
            const char* gift_key = is_uncle
                ? "banter.bunny_uncle.drink_gift"
                : (is_classic ? "banter.bunny_classic.drink_gift" : "banter.bunny.drink_gift");
            apply_wild_drink_effects(
                0.42f, 0.38f, 0.0f, 0.015f, 1.35f, 0.10f,
                true, {1.00f, 0.54f, 0.78f, 0.94f}, false,
                gift_key, out_cues);
            line_key = nullptr; // Already emitted gift banter!
        } else {
            if (is_uncle) {
                line_key = ((bunny_talk_count_ & 1u) == 0u)
                    ? "banter.bunny_uncle.chat.0"
                    : "banter.bunny_uncle.chat.1";
            } else {
                line_key = ((bunny_talk_count_ & 1u) == 0u)
                    ? (is_classic ? "banter.bunny_classic.chat.0" : "banter.bunny.chat.0")
                    : "banter.bunny.chat.1";
            }
        }

        // Also allow claiming the complimentary tray drink on a follow-up talk if player wasn't WetPants
        if (!snap_.bunny_girl_drink_claimed &&
            snap_.hold_it_stage != HoldItStage::WetPants &&
            snap_.hold_it_stage != HoldItStage::Trembling &&
            line_key != nullptr) {
            snap_.bunny_girl_drink_claimed = true;
            snap_.last_pickup_name_key = "pickup.club_bunny_special.name";
            apply_wild_drink_effects(
                0.42f, 0.38f, 0.0f, 0.015f, 1.35f, 0.10f,
                true, {1.00f, 0.54f, 0.78f, 0.94f}, false, nullptr, out_cues);
        }

        ++bunny_talk_count_;
        if (line_key) emit_banter(line_key, true);

        snap_.bunny_girl_reply_active = true;
        snap_.bunny_girl_reply_timer = 5.5f;
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    // Quick [Space] comedic exchange with Bunny Girl NPC (stays cleanly in Lobby — never triggers Rush!)
    bool reply_to_bunny_girl(AudioCueEvents* out_cues = nullptr) {
        if (!snap_.bunny_girl_reply_active || !snap_.bunny_girl_present) return false;
        snap_.bunny_girl_reply_active = false;
        snap_.bunny_girl_reply_timer = 0.0f;
        snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - 15.0f);
        if (snap_.hold_it_stage == HoldItStage::Climbing) {
            snap_.hold_it_tension = std::fmax(0.0f, snap_.hold_it_tension - 0.08f);
        }
        const bool is_uncle = (snap_.bunny_server_variant == BunnyServerVariant::GreasyUncle);
        if (!bunny_replied_this_round_) {
            bunny_replied_this_round_ = true;
            save_.dignity_coins += 10;
            emit_banter(is_uncle ? "banter.bunny_uncle.reply.0" : "banter.bunny.reply.0", true);
        } else {
            emit_banter(is_uncle ? "banter.bunny_uncle.reply.1" : "banter.bunny.reply.1", true);
        }
        bunny_talking_timer_ = std::fmin(bunny_talking_timer_, 1.5f);
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    // Deterministic helper for tests & visual frame capture: opens door & moves player into door_pose local coords
    void debug_move_in_door_frame(
        float lx, float lz, float yaw_from_door_outward, float pitch = 0.0f,
        bool open_door = true, float local_floor_y = 0.0f) noexcept
    {
        if (open_door) snap_.lobby_door_open = true;
        const auto& fp = round_.floor_plan;
        snap_.player_floor_y = local_floor_y;
        snap_.player_floor_level = (local_floor_y >= 10.2f) ? 4 :
                                   ((local_floor_y >= 6.4f) ? 3 :
                                   ((local_floor_y >= 2.6f) ? 2 : 1));
        snap_.player_pos = fp.door_pose.to_world({lx, local_floor_y + snap_.player_eye_height, lz});
        // player_yaw = -fp.door_pose.yaw faces local -Z (into restroom); adding kPi faces local +Z (outward into venue!)
        snap_.player_yaw = -fp.door_pose.yaw + kPi + yaw_from_door_outward;
        snap_.player_pitch = clamp_val(pitch, -1.15f, 1.25f);
        snap_.player_outside_restroom = (lz > 0.06f);
        update_lobby_raycast();
    }

    // =========================================================================
    // Urban Circuit Drivable Arcade Race Car, 7 Clues, Succubus & Dawn Ascension
    // =========================================================================
    bool toggle_vehicle(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || !car_.present) return false;
        const auto& fp = round_.floor_plan;
        if (snap_.in_vehicle) {
            snap_.in_vehicle = false;
            car_.speed *= 0.25f;
            car_.lateral_vel = 0.0f;
            car_.drift_intensity = 0.0f;
            snap_.car_radio_static = false;
            snap_.car_radio_key = "";
            const Vec3 exit_local = car_.driver_door_local_pos();
            snap_.player_floor_y = exit_local.y;
            snap_.player_pos = fp.door_pose.to_world({exit_local.x, exit_local.y + snap_.player_eye_height, exit_local.z});
            snap_.player_outside_restroom = true;
            sync_vehicle_snapshot();
            if (out_cues) out_cues->car_door_thud = true;
            else pending_car_door_cue_ = true;
            return true;
        }
        // Check proximity to race car in door_pose local coordinates (generous 6.0m reach)
        const Vec3 pl = fp.door_pose.to_local(snap_.player_pos);
        const float dist_xz = std::hypot(pl.x - car_.local_pos.x, pl.z - car_.local_pos.z);
        if (dist_xz > 6.5f && snap_.hovered_target != LobbyTarget::RaceCar) return false;
        snap_.in_vehicle = true;
        snap_.lobby_door_open = true;
        snap_.player_outside_restroom = true;
        sync_vehicle_snapshot();
        if (out_cues) out_cues->car_door_thud = true;
        else pending_car_door_cue_ = true;
        emit_banter("banter.urban.car_enter", true);
        return true;
    }

    bool reset_vehicle_upright() noexcept {
        if (!car_.present) return false;
        car_.reset_upright();
        sync_vehicle_snapshot();
        emit_banter("banter.urban.car_reset", true);
        return true;
    }

    bool interact_corner_restroom(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || snap_.exterior_venue_kind != ExteriorVenueKind::UrbanCircuit) return false;
        const auto& fp = round_.floor_plan;
        if (snap_.in_vehicle) {
            snap_.in_vehicle = false;
            car_.speed = 0.0f;
            car_.lateral_vel = 0.0f;
            car_.drift_intensity = 0.0f;
            sync_vehicle_snapshot();
        }
        snap_.player_floor_y = 0.0f;
        snap_.player_floor_level = 1;
        snap_.player_pos = {fp.spawn_pos.x, snap_.player_eye_height, fp.spawn_pos.z};
        snap_.player_yaw = fp.spawn_yaw;
        snap_.player_pitch = 0.0f;
        snap_.player_outside_restroom = false;
        if (out_cues) out_cues->door_clean_open = true;
        else pending_door_toggle_cue_ = true;
        emit_banter("banter.urban.corner_restroom", true);
        return true;
    }

    bool discover_urban_clue_by_index(uint8_t idx, AudioCueEvents* out_cues = nullptr) {
        if (idx >= kUrbanClueCount) return false;
        const auto& clue = kUrbanClues[idx];
        const bool newly_found = save_.discover_urban_clue(clue.id);
        if (newly_found) {
            score_float_ += 300.0;
            snap_.score = static_cast<int64_t>(score_float_);
            save_.dignity_coins += 15;
            if (out_cues) out_cues->clue_discovered = true;
            else pending_clue_cue_ = true;
        } else {
            if (out_cues) out_cues->qte_success = true;
        }
        refresh_anomaly_state();
        emit_banter(clue.discover_banter_key, true);
        return newly_found;
    }

    bool interact_succubus_guide(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || !snap_.succubus_present) return false;
        succubus_talking_timer_ = 6.5f;
        snap_.succubus_talking = true;
        const Vec3 to_p = snap_.player_pos - snap_.succubus_pos;
        if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
            snap_.succubus_yaw = std::atan2(to_p.x, to_p.z);
        }
        const char* line_key = "banter.succubus.tease.0";
        if (snap_.exit8_unlocked) {
            line_key = "banter.succubus.exit8_ready";
        } else {
            // Hint playfully toward the first undiscovered Seven Deadly Sins clue!
            static constexpr const char* kHintKeys[kUrbanClueCount] = {
                "banter.succubus.hint.gluttony",
                "banter.succubus.hint.greed",
                "banter.succubus.hint.pride",
                "banter.succubus.hint.wrath",
                "banter.succubus.hint.sloth",
                "banter.succubus.hint.envy",
                "banter.succubus.hint.lust"
            };
            bool found_hint = false;
            for (std::size_t i = 0; i < kUrbanClueCount; ++i) {
                if (!save_.has_urban_clue(kUrbanClues[i].id)) {
                    line_key = kHintKeys[i];
                    found_hint = true;
                    break;
                }
            }
            if (!found_hint) line_key = "banter.succubus.tease.1";
        }
        emit_banter(line_key, true);
        snap_.succubus_reply_active = true;
        snap_.succubus_reply_timer = 5.5f;
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    bool reply_to_succubus_guide(AudioCueEvents* out_cues = nullptr) {
        if (!snap_.succubus_reply_active || !snap_.succubus_present) return false;
        snap_.succubus_reply_active = false;
        snap_.succubus_reply_timer = 0.0f;
        snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - 15.0f);
        emit_banter("banter.succubus.reply.0", true);
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    void set_debug_anomaly_level(float lvl) noexcept {
        debug_anomaly_override_ = (lvl < 0.0f) ? -1.0f : clamp_val(lvl, 0.0f, 1.0f);
        refresh_anomaly_state();
    }

    [[nodiscard]] bool is_debug_anomaly_overridden() const noexcept {
        return debug_anomaly_override_ >= 0.0f;
    }

    void set_debug_npr_2d_override(Npr2dOverrideMode mode) noexcept {
        npr2d_override_ = mode;
        snap_.npr_2d_override = mode;
        if (mode == Npr2dOverrideMode::Force2D) {
            npr2d_.current_mix = 1.0f;
            npr2d_.target_mix = 1.0f;
        } else if (mode == Npr2dOverrideMode::Force3D) {
            npr2d_.current_mix = 0.0f;
            npr2d_.target_mix = 0.0f;
            npr2d_.slip_active = false;
        } else {
            npr2d_.reset_for_round(round_.seed, round_.round_index, snap_.anomaly_level, mode);
        }
        sync_npr2d_snapshot();
    }

    [[nodiscard]] Npr2dOverrideMode debug_npr_2d_override() const noexcept {
        return npr2d_override_;
    }

    void set_debug_haunt_override(HauntOverrideMode mode) noexcept {
        haunt_override_ = mode;
        snap_.haunt_override = mode;
        refresh_sin_haunts();
    }

    [[nodiscard]] HauntOverrideMode debug_haunt_override() const noexcept {
        return haunt_override_;
    }

    void reset_urban_clues() noexcept {
        save_.discovered_urban_clue_ids.clear();
        refresh_anomaly_state();
    }

    int discover_next_urban_clue(AudioCueEvents* out_cues = nullptr) {
        for (uint8_t i = 0; i < static_cast<uint8_t>(kUrbanClueCount); ++i) {
            if (!save_.has_urban_clue(kUrbanClues[i].id)) {
                (void)discover_urban_clue_by_index(i, out_cues);
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int unlock_all_urban_clues(AudioCueEvents* out_cues = nullptr) {
        int added = 0;
        for (uint8_t i = 0; i < static_cast<uint8_t>(kUrbanClueCount); ++i) {
            if (!save_.has_urban_clue(kUrbanClues[i].id)) {
                if (discover_urban_clue_by_index(i, out_cues)) ++added;
            }
        }
        refresh_anomaly_state();
        return added;
    }

    // Dev Console instant car toggle (works anywhere in Urban Circuit Lobby without proximity check!)
    bool force_toggle_vehicle(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || !car_.present) return false;
        if (snap_.in_vehicle) return toggle_vehicle(out_cues);
        snap_.in_vehicle = true;
        snap_.lobby_door_open = true;
        snap_.player_outside_restroom = true;
        sync_vehicle_snapshot();
        if (out_cues) out_cues->car_door_thud = true;
        else pending_car_door_cue_ = true;
        emit_banter("banter.urban.car_enter", true);
        return true;
    }

    void trigger_dawn_ascension(AudioCueEvents* out_cues = nullptr) noexcept {
        snap_.in_vehicle = false;
        car_.speed = 0.0f;
        car_.lateral_vel = 0.0f;
        car_.drift_intensity = 0.0f;
        snap_.beat = GameBeat::DawnAscension;
        snap_.dawn_mix = 1.0f;
        snap_.dawn_elapsed_sec = 0.0f;
        snap_.dawn_parabola_active = false;
        snap_.dawn_parabola_progress = 0.0f;
        snap_.dawn_epilogue_ready = false;
        snap_.dawn_farewell_line = 0u;
        snap_.embarrassment = 0.0f;
        snap_.hold_it_tension = 0.0f;
        snap_.player_pos = {0.0f, 1.62f, 0.0f};
        snap_.player_yaw = 0.0f;
        snap_.player_pitch = 0.06f;
        snap_.succubus_present = true;
        snap_.succubus_pos = {1.55f, 0.0f, -1.85f};
        snap_.succubus_yaw = -0.58f;
        if (out_cues) out_cues->ascension_chime = true;
        else pending_ascension_cue_ = true;
        emit_banter("banter.dawn.farewell.0", true);
    }

    [[nodiscard]] const ArcadeRaceCar& race_car() const noexcept { return car_; }

    void set_forced_venue_edition(int ed) noexcept {
        forced_venue_edition_ = (ed >= -1 && ed <= 2) ? ed : -1;
    }

    // Deterministic helper for tests & visual inspection of Bunny Server variants, face styles & ear poses
    void debug_set_bunny_variant(
        BunnyServerVariant variant,
        BunnyEarPose ear_pose,
        BunnyFaceStyle face_style = BunnyFaceStyle::ProceduralAnime) noexcept
    {
        round_.exterior_venue.bunny_variant = variant;
        round_.exterior_venue.bunny_ear_pose = ear_pose;
        round_.exterior_venue.bunny_face_style = face_style;
        snap_.bunny_server_variant = variant;
        snap_.bunny_ear_pose = ear_pose;
        snap_.bunny_face_style = face_style;
    }

    // Interactive 90s School Campus NPCs (Tuck Shop Keeper, Peeking Dean, Napping/Tissue Classmate)
    bool interact_school_npc(SchoolNpcRole role, AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || snap_.exterior_venue_kind != ExteriorVenueKind::School90s) return false;
        const bool is_wet = (snap_.hold_it_stage == HoldItStage::WetPants || snap_.wet_pants);
        const bool is_trem = (snap_.hold_it_stage == HoldItStage::Trembling);

        if (role == SchoolNpcRole::TuckShopKeeper) {
            if (!snap_.school_keeper_present) return false;
            const bool is_uncle = (snap_.school_keeper_variant == SchoolKeeperVariant::GrumpyUncle);
            const Vec3 to_p = snap_.player_pos - snap_.school_keeper_pos;
            if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                snap_.school_keeper_yaw = std::atan2(to_p.x, to_p.z);
            }
            const char* lk = is_uncle ? "banter.school_keeper_uncle.chat.0" : "banter.school_keeper_auntie.chat.0";
            if (is_wet) {
                lk = is_uncle ? "banter.school_keeper_uncle.wet" : "banter.school_keeper_auntie.wet";
            } else if (!snap_.school_keeper_gift_claimed) {
                snap_.school_keeper_gift_claimed = true;
                ++snap_.ext_hold_items_count;
                if (snap_.hold_it_stage == HoldItStage::Climbing) {
                    snap_.hold_it_tension = clamp_val(snap_.hold_it_tension - 0.18f, 0.0f, 1.0f);
                } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
                    snap_.tremble_remaining_sec = clamp_val(snap_.tremble_remaining_sec + 3.0f, 0.0f, 10.0f);
                }
                snap_.ext_score_mult_bonus = clamp_val(snap_.ext_score_mult_bonus + 0.15f, 0.0f, 1.15f);
                lk = is_uncle ? "banter.school_keeper_uncle.gift" : "banter.school_keeper_auntie.gift";
            }
            emit_banter(lk, true);
            snap_.school_npc_reply_active = true;
            snap_.school_npc_reply_timer = 5.5f;
            snap_.school_npc_reply_role = SchoolNpcRole::TuckShopKeeper;
            if (out_cues) out_cues->pickup_extension = true;
            else pending_pickup_ext_cue_ = true;
            return true;
        }

        if (role == SchoolNpcRole::PeekingDean) {
            if (!snap_.school_dean_present) return false;
            const Vec3 to_p = snap_.player_pos - snap_.school_dean_pos;
            if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                snap_.school_dean_yaw = std::atan2(to_p.x, to_p.z);
            }
            const char* lk = snap_.school_dean_at_window ? "banter.school_dean.window" : "banter.school_dean.hallway";
            if (is_wet) lk = "banter.school_dean.wet";
            else if (is_trem) lk = "banter.school_dean.trembling";
            else if (snap_.held_tissue == HeldTissueState::Wet || snap_.placed_wet_tissue_count > 0u) lk = "banter.school_dean.tissue";
            emit_banter(lk, true);
            snap_.school_npc_reply_active = true;
            snap_.school_npc_reply_timer = 5.5f;
            snap_.school_npc_reply_role = SchoolNpcRole::PeekingDean;
            if (out_cues) out_cues->qte_success = true;
            return true;
        }

        if (role == SchoolNpcRole::NappingClassmate) {
            if (!snap_.school_classmate_present) return false;
            const char* lk = "banter.school_classmate.chat.0";
            if (is_wet) {
                lk = "banter.school_classmate.wet";
            } else if (!snap_.school_classmate_helped) {
                snap_.school_classmate_helped = true;
                ++snap_.ext_hold_items_count;
                snap_.hold_it_pause_remaining = clamp_val(snap_.hold_it_pause_remaining + 4.0f, 0.0f, 14.0f);
                if (snap_.held_tissue == HeldTissueState::None) {
                    snap_.held_tissue = HeldTissueState::Dry;
                    if (out_cues) out_cues->tissue_grab = true;
                    else pending_tissue_grab_cue_ = true;
                    lk = "banter.school_classmate.tissue_gift";
                } else {
                    lk = "banter.school_classmate.tip";
                }
            }
            emit_banter(lk, true);
            snap_.school_npc_reply_active = true;
            snap_.school_npc_reply_timer = 5.5f;
            snap_.school_npc_reply_role = SchoolNpcRole::NappingClassmate;
            if (out_cues) out_cues->pickup_extension = true;
            else pending_pickup_ext_cue_ = true;
            return true;
        }
        return false;
    }

    bool reply_to_school_npc(AudioCueEvents* out_cues = nullptr) {
        if (!snap_.school_npc_reply_active || snap_.exterior_venue_kind != ExteriorVenueKind::School90s) return false;
        snap_.school_npc_reply_active = false;
        snap_.school_npc_reply_timer = 0.0f;
        snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - 12.0f);
        if (!school_npc_replied_this_round_) {
            school_npc_replied_this_round_ = true;
            save_.dignity_coins += 10;
            const char* rk = "banter.school_npc.reply_keeper";
            if (snap_.school_npc_reply_role == SchoolNpcRole::PeekingDean) rk = "banter.school_npc.reply_dean";
            else if (snap_.school_npc_reply_role == SchoolNpcRole::NappingClassmate) rk = "banter.school_npc.reply_classmate";
            emit_banter(rk, true);
        } else {
            emit_banter("banter.school_npc.reply_again", true);
        }
        if (out_cues) out_cues->qte_success = true;
        return true;
    }

    void debug_set_school_config(
        SchoolTimeMood mood,
        SchoolChalkboardKind chalkboard,
        uint8_t motto,
        SchoolKeeperVariant keeper,
        bool has_dean = true,
        bool dean_at_window = true,
        bool has_classmate = true) noexcept
    {
        auto& ev = round_.exterior_venue;
        ev.school_mood = mood;
        ev.school_chalkboard = chalkboard;
        ev.school_motto_variant = motto % 3u;
        ev.school_keeper_variant = keeper;
        ev.school_has_keeper = true;
        ev.school_has_dean = has_dean;
        ev.school_dean_at_window = dean_at_window;
        ev.school_dean_local_pos = dean_at_window ? Vec3{-0.60f, 0.0f, 3.18f} : Vec3{-3.95f, 0.0f, 1.55f};
        ev.school_dean_default_yaw = dean_at_window ? kPi : kHalfPi;
        ev.school_has_classmate = has_classmate;
        sync_exterior_venue_snapshot();
    }

    // v0.1.15.0 Interactive Mega Comic-Con CoserSlot NPCs (Data-Driven Zero-Coupling!)
    bool interact_comic_con_coser(uint8_t slot_idx, AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby ||
            snap_.exterior_venue_kind != ExteriorVenueKind::ComicCon ||
            slot_idx >= snap_.coser_count ||
            slot_idx >= round_.exterior_venue.coser_slot_count) {
            return false;
        }
        const auto& slot = round_.exterior_venue.coser_slots[slot_idx];
        coser_talking_timer_[slot_idx] = 6.0f;
        snap_.coser_talking[slot_idx] = true;
        const Vec3 to_p = snap_.player_pos - snap_.coser_pos[slot_idx];
        if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
            snap_.coser_yaw[slot_idx] = std::atan2(to_p.x, to_p.z);
        }

        const bool is_wet = (snap_.hold_it_stage == HoldItStage::WetPants || snap_.wet_pants);
        const bool is_trem = (snap_.hold_it_stage == HoldItStage::Trembling);
        const char* line_key = ((coser_talk_count_[slot_idx] & 1u) == 0u)
            ? slot.dialogue_key
            : slot.dialogue_alt_key;

        if (is_wet) {
            line_key = slot.is_crossdresser_gag ? "banter.coser.wet_crossdresser" : "banter.coser.wet_general";
        } else if (is_trem) {
            line_key = slot.is_crossdresser_gag ? "banter.coser.tremble_crossdresser" : "banter.coser.tremble_general";
        } else if (slot.offers_drink_buff && !snap_.coser_drink_claimed[slot_idx]) {
            snap_.coser_drink_claimed[slot_idx] = true;
            snap_.last_pickup_name_key = "pickup.expo_maid_special.name";
            apply_wild_drink_effects(
                0.44f, 0.40f, 0.0f, 0.014f, 1.38f, 0.08f,
                true, {1.00f, 0.48f, 0.78f, 0.94f}, false,
                slot.drink_gift_banter_key, out_cues);
            line_key = nullptr;
        } else if (!snap_.coser_drink_claimed[slot_idx] && !slot.offers_drink_buff) {
            // First chat with any non-vendor Coser grants a small photo-op morale Hold-It relief!
            snap_.coser_drink_claimed[slot_idx] = true;
            if (snap_.hold_it_stage == HoldItStage::Climbing) {
                snap_.hold_it_tension = clamp_val(snap_.hold_it_tension - 0.08f, 0.0f, 1.0f);
            }
        }

        ++coser_talk_count_[slot_idx];
        if (line_key) emit_banter(line_key, true);

        snap_.coser_reply_active = true;
        snap_.coser_reply_timer = 5.5f;
        snap_.coser_reply_slot = static_cast<int8_t>(slot_idx);
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    bool reply_to_comic_con_coser(AudioCueEvents* out_cues = nullptr) {
        if (!snap_.coser_reply_active ||
            snap_.exterior_venue_kind != ExteriorVenueKind::ComicCon ||
            snap_.coser_reply_slot < 0 ||
            snap_.coser_reply_slot >= static_cast<int8_t>(round_.exterior_venue.coser_slot_count)) {
            return false;
        }
        const uint8_t idx = static_cast<uint8_t>(snap_.coser_reply_slot);
        const auto& slot = round_.exterior_venue.coser_slots[idx];
        snap_.coser_reply_active = false;
        snap_.coser_reply_timer = 0.0f;
        snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - 15.0f);
        if (snap_.hold_it_stage == HoldItStage::Climbing) {
            snap_.hold_it_tension = std::fmax(0.0f, snap_.hold_it_tension - 0.07f);
        }
        if (!coser_replied_this_round_) {
            coser_replied_this_round_ = true;
            save_.dignity_coins += 10;
            emit_banter(slot.reply_banter_key, true);
        } else {
            emit_banter("banter.coser.reply_again", true);
        }
        coser_talking_timer_[idx] = std::fmin(coser_talking_timer_[idx], 1.5f);
        if (out_cues) out_cues->bunny_girl_chime = true;
        else pending_bunny_chime_cue_ = true;
        return true;
    }

    // Interactive Sink:
    //   - Post-Aiming free-walk: launches voluntary animated faucet wash (awards Hygiene Bonus -> clears unwashed flag!)
    //   - Pre-Aiming WetPants: triggers Sink Cover-Up Ending
    //   - Holding Dry tissue: wets tissue into Wet tissue
    void interact_sink(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby) return;
        if (snap_.hold_it_stage == HoldItStage::WetPants) {
            AudioCueEvents local_cues{};
            trigger_sink_cover_up_ending(out_cues ? *out_cues : local_cues);
            if (!out_cues) pending_faucet_cue_ = true;
            return;
        }
        if (snap_.held_tissue == HeldTissueState::Dry) {
            snap_.held_tissue = HeldTissueState::Wet;
            snap_.sink_wetting_flash = 0.85f;
            if (out_cues) out_cues->faucet_burst = true;
            else pending_faucet_cue_ = true;
            emit_banter("banter.tissue_wet.0", false);
            return;
        }
        if (snap_.post_aim_phase && !snap_.hands_washed) {
            enter_exit_faucet();
            if (out_cues) out_cues->faucet_burst = true;
            else pending_faucet_cue_ = true;
            return;
        }
        snap_.sink_wetting_flash = 0.65f;
        if (out_cues) out_cues->faucet_burst = true;
        else pending_faucet_cue_ = true;
        if (snap_.post_aim_phase && snap_.hands_washed) {
            emit_banter("banter.washed_hands.0", false);
        }
    }

    // Interactive Flush Hand Dryer air-blast gag (works in Lobby!)
    bool interact_hand_dryer(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby) return false;
        snap_.hand_dryer_blast_timer = 1.15f;
        if (out_cues) out_cues->hand_dryer_blast = true;
        else pending_hand_dryer_cue_ = true;
        if (snap_.hold_it_stage == HoldItStage::WetPants) {
            emit_banter("banter.hand_dryer.wet_pants", true);
        } else if (snap_.hands_washed) {
            score_float_ += 40.0;
            snap_.score = static_cast<int64_t>(score_float_);
            emit_banter("banter.hand_dryer.washed", true);
        } else {
            emit_banter("banter.hand_dryer.blast", true);
        }
        return true;
    }

    // 90s School 7 Openable Interactive Hallway Lockers (x in [-5.05, -1.55])
    bool interact_school_locker(uint8_t idx, AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby) return false;
        if (round_.exterior_venue.kind != ExteriorVenueKind::School90s) return false;
        if (idx >= ExteriorVenueSpec::kSchoolLockerCount) return false;

        auto& lk = round_.exterior_venue.school_lockers[idx];
        if (lk.jammed || lk.content == SchoolLockerContent::Jammed) {
            snap_.school_locker_jam_wiggle = 1.0f;
            snap_.school_locker_jam_idx = static_cast<int8_t>(idx);
            if (out_cues) out_cues->door_jammed = true;
            else pending_door_jammed_cue_ = true;
            emit_banter("banter.school_locker.jammed", true);
            return false;
        }

        lk.is_open = !lk.is_open;
        snap_.school_locker_open[idx] = lk.is_open;
        if (out_cues) out_cues->locker_creak = true;
        else pending_locker_creak_cue_ = true;

        if (!lk.is_open) {
            return true;
        }

        // Opening the locker reveals its deterministic 90s-school content!
        const bool first_open = !lk.looted;
        switch (lk.content) {
            case SchoolLockerContent::SpareTissue: {
                if (first_open) {
                    lk.looted = true;
                    snap_.school_locker_looted[idx] = true;
                    if (snap_.held_tissue == HeldTissueState::None) {
                        snap_.held_tissue = HeldTissueState::Dry;
                    } else {
                        save_.dignity_coins += 10;
                        if (snap_.hold_it_stage == HoldItStage::Climbing) {
                            snap_.hold_it_tension = std::fmax(0.0f, snap_.hold_it_tension - 0.12f);
                        }
                    }
                    ++snap_.ext_hold_items_count;
                    if (out_cues) out_cues->pickup_extension = true;
                    else pending_pickup_ext_cue_ = true;
                    emit_banter("banter.school_locker.tissue", true);
                } else {
                    emit_banter("banter.school_locker.already_empty", true);
                }
                break;
            }
            case SchoolLockerContent::HoldItItem: {
                if (first_open) {
                    lk.looted = true;
                    snap_.school_locker_looted[idx] = true;
                    ++snap_.ext_hold_items_count;
                    if (snap_.hold_it_stage == HoldItStage::Trembling) {
                        snap_.hold_it_stage = HoldItStage::Climbing;
                        snap_.hold_it_tension = 0.78f;
                        snap_.tremble_remaining_sec = 0.0f;
                    } else if (snap_.hold_it_stage == HoldItStage::Climbing) {
                        snap_.hold_it_tension = std::fmax(0.0f, snap_.hold_it_tension - 0.22f);
                    }
                    if (out_cues) out_cues->pickup_extension = true;
                    else pending_pickup_ext_cue_ = true;
                    emit_banter("banter.school_locker.hold_item", true);
                } else {
                    emit_banter("banter.school_locker.already_empty", true);
                }
                break;
            }
            case SchoolLockerContent::ZeroPointExam: {
                if (first_open) {
                    lk.looted = true;
                    snap_.school_locker_looted[idx] = true;
                    score_float_ += 80.0;
                    snap_.score = static_cast<int64_t>(score_float_);
                }
                emit_banter("banter.school_locker.exam", true);
                break;
            }
            case SchoolLockerContent::ConfiscatedManga: {
                if (first_open) {
                    lk.looted = true;
                    snap_.school_locker_looted[idx] = true;
                    score_float_ += 80.0;
                    snap_.score = static_cast<int64_t>(score_float_);
                    if (!snap_.post_aim_phase && snap_.hold_it_stage != HoldItStage::WetPants) {
                        snap_.hold_it_pause_remaining = std::fmax(snap_.hold_it_pause_remaining, 3.5f);
                    }
                }
                emit_banter("banter.school_locker.manga", true);
                break;
            }
            case SchoolLockerContent::SmellyGymShoe: {
                if (first_open) {
                    lk.looted = true;
                    snap_.school_locker_looted[idx] = true;
                    score_float_ += 100.0;
                    snap_.score = static_cast<int64_t>(score_float_);
                    snap_.embarrassment = clamp_val(snap_.embarrassment + 4.0f, 0.0f, 90.0f);
                }
                emit_banter("banter.school_locker.shoe", true);
                break;
            }
            case SchoolLockerContent::Empty:
            default: {
                lk.looted = true;
                snap_.school_locker_looted[idx] = true;
                emit_banter("banter.school_locker.empty", true);
                break;
            }
        }
        return true;
    }

    // Direct Click on any of the 88 individual white/black piano keys: plays exact pitch in Lobby free-play mode!
    bool strike_piano_key(int key_idx, AudioCueEvents* out_cues = nullptr) {
        if (round_.piano_style == PianoStyle::None || key_idx < 0 || key_idx >= kPianoKeyCount) return false;
        const uint8_t midi = static_cast<uint8_t>(kPianoMidiMin + key_idx);
        piano_key_press_[static_cast<std::size_t>(key_idx)] = 1.0f;
        snap_.last_piano_midi = midi;
        snap_.last_piano_freq = piano_midi_to_freq(midi);
        ++piano_freeplay_notes_;
        if (out_cues) {
            out_cues->piano_note_midi = midi;
            out_cues->piano_note_velocity = 112u;
        } else {
            pending_piano_midi_ = midi;
        }
        if (piano_freeplay_notes_ == 5u) {
            emit_banter("banter.piano_freeplay.0", false);
        }
        return true;
    }

    // Enter 4-lane (D F J K) Piano Rhythm Mini-Game (triggered by clicking non-key piano body OR pressing E!)
    bool open_piano_rhythm(uint8_t song_idx = 255u) {
        if (round_.piano_style == PianoStyle::None) return false;
        if (snap_.beat != GameBeat::Lobby && snap_.beat != GameBeat::PianoRhythm) return false;
        const uint8_t chosen = (song_idx < 3u) ? song_idx : snap_.piano_song_index;
        piano_rhythm_.start_song(chosen, piano_coins_this_round_);
        snap_.beat = GameBeat::PianoRhythm;
        snap_.piano_song_index = piano_rhythm_.song_index();
        sync_piano_rhythm_snapshot();
        return true;
    }

    void select_piano_song(uint8_t song_idx) {
        if (round_.piano_style == PianoStyle::None || song_idx >= 3u) return;
        snap_.piano_song_index = song_idx;
        if (snap_.beat == GameBeat::PianoRhythm) {
            piano_rhythm_.start_song(song_idx, piano_coins_this_round_);
            sync_piano_rhythm_snapshot();
        }
    }

    void trigger_piano_lane(uint8_t lane) {
        if (snap_.beat != GameBeat::PianoRhythm || lane >= 4u) return;
        pending_piano_lane_[lane] = true;
    }

    [[nodiscard]] const std::array<float, kPianoKeyCount>& piano_key_press() const noexcept {
        return piano_key_press_;
    }

    // Deterministic force-trigger helper for testing/showcase of Speaker Music & Gesture Track
    void debug_force_speaker_music(uint8_t track_id = 0u) {
        round_.speaker_music_mode = SpeakerMusicMode::FromStart;
        round_.speaker_track_id = track_id % 3u;
        snap_.speaker_music_active = true;
        snap_.speaker_track_id = round_.speaker_track_id;
        if (snap_.beat == GameBeat::Aiming) {
            gesture_track_.activate(rng_, aim_elapsed_sec_, est_aim_duration_, round_.speaker_track_id);
        }
    }

    // Tissue Dispenser: grabs a Dry tissue (unlimited refills) or puts back currently held tissue
    void interact_tissue_dispenser(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby) return;
        if (snap_.held_tissue == HeldTissueState::None) {
            snap_.held_tissue = HeldTissueState::Dry;
            if (out_cues) out_cues->tissue_grab = true;
            else pending_tissue_grab_cue_ = true;
            if (!tissue_grab_banter_done_) {
                tissue_grab_banter_done_ = true;
                emit_banter("banter.tissue_grab.0", false);
            }
        } else {
            snap_.held_tissue = HeldTissueState::None;
            if (out_cues) out_cues->tissue_grab = true;
            else pending_tissue_grab_cue_ = true;
        }
    }

    // Stick held Dry or Wet tissue onto ANY solid surface along current camera look ray (zero-alloc fixed 64 pool)
    bool try_stick_held_tissue_along_view(AudioCueEvents* out_cues = nullptr) {
        if (snap_.beat != GameBeat::Lobby || snap_.held_tissue == HeldTissueState::None) return false;
        const float cp = std::cos(snap_.player_pitch);
        const Vec3 dir = normalize_safe({
            std::sin(snap_.player_yaw) * cp,
            std::sin(snap_.player_pitch),
            -std::cos(snap_.player_yaw) * cp
        }, {0.0f, 0.0f, -1.0f});

        Vec3 hit_pos{};
        Vec3 hit_norm{0.0f, 0.0f, 1.0f};
        int8_t attached_door = -1;
        if (!raycast_room_surface(snap_.player_pos, dir, hit_pos, hit_norm, attached_door)) {
            return false;
        }

        // Convert door-attached hits into hinge-local coordinates so tissues swing seamlessly WITH any rotated door!
        const auto& fp = round_.floor_plan;
        if (attached_door == 0) {
            const float ang = snap_.lobby_door_open ? 1.68f : 0.0f;
            const Pose2D door_leaf_pose{fp.door_pose.to_world({-0.55f, 0.0f, -0.04f}), fp.door_pose.yaw + ang};
            hit_pos = door_leaf_pose.to_local(hit_pos);
            hit_norm = normalize_safe(door_leaf_pose.dir_to_local(hit_norm), {0.0f, 0.0f, -1.0f});
        } else if (attached_door >= 1 && attached_door <= 3) {
            const uint8_t s = static_cast<uint8_t>(attached_door - 1);
            const float ang = snap_.stall_door_open[s] ? -1.48f : 0.0f;
            const Pose2D hinge = fp.stall_door_hinge_pose(s);
            const Pose2D leaf_pose{hinge.pos, hinge.yaw + ang};
            hit_pos = leaf_pose.to_local(hit_pos);
            hit_norm = normalize_safe(leaf_pose.dir_to_local(hit_norm), {0.0f, 0.0f, 1.0f});
        }

        const bool is_wet = (snap_.held_tissue == HeldTissueState::Wet);
        auto& slot = placed_tissues_[placed_tissue_cursor_];
        placed_tissue_cursor_ = (placed_tissue_cursor_ + 1u) % kMaxPlacedTissues;
        slot.active = true;
        slot.is_wet = is_wet;
        slot.attached_door = attached_door;
        slot.position = hit_pos;
        slot.normal = hit_norm;
        slot.yaw_twist = rng_.next_range_f(-0.45f, 0.45f);
        slot.scale = rng_.next_range_f(0.88f, 1.15f);

        uint32_t total_c = 0u, dry_c = 0u, wet_c = 0u;
        for (const auto& t : placed_tissues_) {
            if (!t.active) continue;
            ++total_c;
            if (t.is_wet) ++wet_c;
            else ++dry_c;
        }
        snap_.placed_tissue_count = total_c;
        snap_.placed_dry_tissue_count = dry_c;
        snap_.placed_wet_tissue_count = wet_c;
        snap_.held_tissue = HeldTissueState::None;

        if (is_wet) {
            if (out_cues) out_cues->tissue_stick_wet = true;
            else pending_tissue_stick_wet_cue_ = true;
            if (!wet_tissue_banter_done_) {
                wet_tissue_banter_done_ = true;
                emit_banter("banter.tissue_stick_wet.0", true);
            }
        } else {
            if (out_cues) out_cues->tissue_stick_dry = true;
            else pending_tissue_stick_dry_cue_ = true;
        }
        return true;
    }

    [[nodiscard]] const std::array<PlacedTissueDecal, kMaxPlacedTissues>& placed_tissues() const noexcept {
        return placed_tissues_;
    }

    // Main per-frame entry point (accumulates fixed 1/120s simulation ticks)
    AudioCueEvents update(float frame_dt, const SemanticInputFrame& in) {
        AudioCueEvents cues{};
        last_input_mode_ = in.mode;
        const float clamped_dt = clamp_val(frame_dt, 0.0f, 0.10f);

        // Pointer Lock loss auto-pause (PROPOSAL Section 5) & Cohesive Esc Pause Menu
        if (in.pointer_lock_lost &&
            (snap_.beat == GameBeat::Aiming || snap_.beat == GameBeat::FinalDrop)) {
            pre_pause_beat_ = snap_.beat;
            snap_.beat = GameBeat::PausedPointerLost;
            return cues;
        }
        if (in.pause_pressed) {
            if (snap_.beat == GameBeat::MirrorSettings || snap_.beat == GameBeat::HygieneBoard ||
                snap_.beat == GameBeat::VendingMachine || snap_.beat == GameBeat::PianoRhythm) {
                close_active_modal();
                return cues;
            }
            if (snap_.beat == GameBeat::PausedMenu || snap_.beat == GameBeat::PausedPointerLost) {
                resume_from_pause();
                return cues;
            }
            if (snap_.beat == GameBeat::Lobby || snap_.beat == GameBeat::Approach ||
                snap_.beat == GameBeat::Aiming || snap_.beat == GameBeat::FinalDrop ||
                snap_.beat == GameBeat::ExitFaucet || snap_.beat == GameBeat::ExitStealthWash ||
                snap_.beat == GameBeat::ExitDoor) {
                pre_pause_beat_ = snap_.beat;
                snap_.beat = GameBeat::PausedMenu;
                return cues;
            }
        }
        if (snap_.beat == GameBeat::PausedPointerLost || snap_.beat == GameBeat::PausedMenu) {
            if (in.pulse_pressed || in.interact_pressed) {
                resume_from_pause();
            }
            return cues;
        }

        // Decay screen shake smoothly
        snap_.screen_shake = std::fmax(0.0f, snap_.screen_shake - clamped_dt * 3.5f);

        // Micro bullet-time scale (Energy Drink hitting fly)
        float time_scale = 1.0f;
        if (bullet_time_timer_ > 0.0f) {
            bullet_time_timer_ = std::fmax(0.0f, bullet_time_timer_ - clamped_dt);
            time_scale = 0.38f;
            snap_.bullet_time_active = true;
        } else {
            snap_.bullet_time_active = false;
        }

        physics_accum_ += clamped_dt * time_scale;
        int substeps = 0;
        while (physics_accum_ >= FluidSimulator::kFixedDt && substeps < 12) {
            step_fixed(FluidSimulator::kFixedDt, in, cues, substeps == 0);
            physics_accum_ -= FluidSimulator::kFixedDt;
            ++substeps;
        }
        return cues;
    }

    [[nodiscard]] const SessionSnapshot& snapshot() const noexcept { return snap_; }
    [[nodiscard]] const GeneratedRound& current_round() const noexcept { return round_; }
    [[nodiscard]] const FluidSimulator& fluid() const noexcept { return fluid_; }
    [[nodiscard]] FluidSimulator& fluid_mut() noexcept { return fluid_; }
    [[nodiscard]] const GameConfig& config() const noexcept { return cfg_; }
    [[nodiscard]] GameConfig& config_mut() noexcept { return cfg_; }
    [[nodiscard]] const SaveData& save_data() const noexcept { return save_; }
    [[nodiscard]] SaveData& save_data_mut() noexcept { return save_; }
    [[nodiscard]] const DrinkDef& current_drink() const noexcept {
        const DrinkDef* d = cfg_.find_drink(current_drink_id_);
        return d ? *d : cfg_.drinks.front();
    }
    [[nodiscard]] const FeelProfile& active_feel() const noexcept {
        return (last_input_mode_ == InputMode::Touch) ? cfg_.touch_feel : cfg_.desktop_feel;
    }
    [[nodiscard]] bool has_exhibition_card() const noexcept { return card_ready_; }
    [[nodiscard]] const RgbaImage& exhibition_card() const noexcept { return last_card_; }
    [[nodiscard]] const ExhibitionArtMeta& exhibition_art_meta() const noexcept { return last_art_meta_; }
    [[nodiscard]] std::string share_query() const {
        return format_share_query(rule_version_, round_.seed, current_drink_id_);
    }

    // World Pose2D of urinal slot index (single source of truth from FloorPlanSpec!)
    [[nodiscard]] Pose2D urinal_pose(uint8_t slot_index) const noexcept {
        if (slot_index >= round_.floor_plan.urinal_count) slot_index = 0u;
        return round_.floor_plan.urinal_poses[slot_index];
    }

    // World X coordinate of urinal slot index (compatibility helper)
    [[nodiscard]] float urinal_world_x(uint8_t slot_index) const noexcept {
        return urinal_pose(slot_index).pos.x;
    }

    [[nodiscard]] const FloorPlanSpec& floor_plan() const noexcept {
        return round_.floor_plan;
    }

private:
    void step_fixed(float dt, const SemanticInputFrame& in, AudioCueEvents& cues, bool first_substep) {
        // Apply per-frame discrete inputs only on the first substep
        const bool pulse = first_substep && in.pulse_pressed;
        const bool secondary = first_substep && in.secondary_pressed;
        const bool interact = first_substep && in.interact_pressed;
        const bool primary_click = first_substep && in.primary_click_pressed;

        if (snap_.ceiling_urinal_flash > 0.0f) {
            snap_.ceiling_urinal_flash = std::fmax(0.0f, snap_.ceiling_urinal_flash - dt * 0.85f);
        }
        // Step Probabilistic 2D-ization (Option A baseline + Option B reality-slip episodes)
        const bool prev_slip = npr2d_.slip_active;
        npr2d_.step(dt, snap_.anomaly_level, snap_.anomaly_zone_prox, snap_.dawn_mix, npr2d_override_);
        sync_npr2d_snapshot();
        if (prev_slip != npr2d_.slip_active && snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit) {
            refresh_sin_haunts();
        }
        if (snap_.lobby_door_jam_wiggle > 0.0f) {
            snap_.lobby_door_jam_wiggle = std::fmax(0.0f, snap_.lobby_door_jam_wiggle - dt * 2.2f);
        }
        if (snap_.school_locker_jam_wiggle > 0.0f) {
            snap_.school_locker_jam_wiggle = std::fmax(0.0f, snap_.school_locker_jam_wiggle - dt * 2.6f);
        }
        if (snap_.hand_dryer_blast_timer > 0.0f) {
            snap_.hand_dryer_blast_timer = std::fmax(0.0f, snap_.hand_dryer_blast_timer - dt);
        }
        if (snap_.sink_wetting_flash > 0.0f) {
            snap_.sink_wetting_flash = std::fmax(0.0f, snap_.sink_wetting_flash - dt);
        }
        if (snap_.final_drop_jolt > 0.0f) {
            snap_.final_drop_jolt = std::fmax(0.0f, snap_.final_drop_jolt - dt * 7.5f);
        }
        for (float& kp : piano_key_press_) {
            if (kp > 0.0f) kp = std::fmax(0.0f, kp - dt * 5.2f);
        }
        if (pending_out_of_order_cue_) {
            cues.out_of_order_buzz = true;
            pending_out_of_order_cue_ = false;
        }
        if (pending_door_jammed_cue_) {
            cues.door_jammed = true;
            pending_door_jammed_cue_ = false;
        }
        if (pending_door_toggle_cue_) {
            cues.door_clean_open = true;
            pending_door_toggle_cue_ = false;
        }
        if (pending_faucet_cue_) {
            cues.faucet_burst = true;
            pending_faucet_cue_ = false;
        }
        if (pending_tissue_grab_cue_) {
            cues.tissue_grab = true;
            pending_tissue_grab_cue_ = false;
        }
        if (pending_tissue_stick_dry_cue_) {
            cues.tissue_stick_dry = true;
            pending_tissue_stick_dry_cue_ = false;
        }
        if (pending_tissue_stick_wet_cue_) {
            cues.tissue_stick_wet = true;
            pending_tissue_stick_wet_cue_ = false;
        }
        if (pending_piano_midi_ >= static_cast<uint8_t>(kPianoMidiMin)) {
            cues.piano_note_midi = pending_piano_midi_;
            cues.piano_note_velocity = 112u;
            pending_piano_midi_ = 0u;
        }
        if (pending_pickup_drink_cue_) {
            cues.pickup_drink = true;
            pending_pickup_drink_cue_ = false;
        }
        if (pending_pickup_ext_cue_) {
            cues.pickup_extension = true;
            pending_pickup_ext_cue_ = false;
        }
        if (pending_bunny_chime_cue_) {
            cues.bunny_girl_chime = true;
            pending_bunny_chime_cue_ = false;
        }
        if (pending_hand_dryer_cue_) {
            cues.hand_dryer_blast = true;
            pending_hand_dryer_cue_ = false;
        }
        if (pending_locker_creak_cue_) {
            cues.locker_creak = true;
            pending_locker_creak_cue_ = false;
        }
        if (pending_car_door_cue_) {
            cues.car_door_thud = true;
            pending_car_door_cue_ = false;
        }
        if (pending_clue_cue_) {
            cues.clue_discovered = true;
            pending_clue_cue_ = false;
        }
        if (pending_ascension_cue_) {
            cues.ascension_chime = true;
            pending_ascension_cue_ = false;
        }

        switch (snap_.beat) {
            case GameBeat::Lobby:
                step_lobby(dt, in, pulse, secondary, interact, primary_click, first_substep, cues);
                break;
            case GameBeat::MirrorSettings:
                // Tension PAUSED strictly inside explicit Mirror Settings state
                if (in.pause_pressed || interact || (first_substep && in.clicked_mirror_settings)) {
                    snap_.beat = GameBeat::Lobby;
                }
                break;
            case GameBeat::HygieneBoard:
                // Tension PAUSED strictly inside explicit Hygiene Board / Codex state
                if (in.pause_pressed || interact || (first_substep && in.clicked_hygiene_board)) {
                    snap_.beat = GameBeat::Lobby;
                }
                break;
            case GameBeat::VendingMachine:
                if (in.pause_pressed || interact || (first_substep && in.clicked_vending)) {
                    snap_.beat = GameBeat::Lobby;
                }
                break;
            case GameBeat::PianoRhythm:
                step_piano_rhythm(dt, in, first_substep, cues);
                break;
            case GameBeat::Approach:
                step_approach(dt, in, pulse, cues);
                break;
            case GameBeat::Aiming:
                step_aiming(dt, in, pulse, first_substep, cues);
                break;
            case GameBeat::FinalDrop:
                step_final_drop(dt, pulse, cues);
                break;
            case GameBeat::ExitFaucet:
                step_exit_faucet(dt, pulse, cues);
                break;
            case GameBeat::ExitStealthWash:
                step_exit_stealth_wash(dt, pulse, cues);
                break;
            case GameBeat::ExitDoor:
                step_exit_door(dt, pulse, secondary, cues);
                break;
            case GameBeat::ExhibitionSummary:
                if (pulse) advance_to_next_round();
                break;
            case GameBeat::CringeEnding:
                cringe_lock_timer_ += dt;
                snap_.rescue_button_ready = (snap_.cringe_type != CringeEndingType::SinkCoverUp) &&
                                            (cringe_lock_timer_ >= cfg_.ads.anti_misclick_lock_sec) &&
                                            !snap_.rescue_used_this_run &&
                                            !daily_challenge_ &&
                                            ad_service_ &&
                                            ad_service_->is_placement_available(AdPlacement::CleanerEmergencyRescue, daily_challenge_);
                if (pulse && cringe_lock_timer_ >= 1.0f) {
                    advance_to_next_round();
                }
                break;
            case GameBeat::WeddingEnding:
                step_wedding_ending(dt, pulse, cues);
                break;
            case GameBeat::DawnAscension:
                step_dawn_ascension(dt, in, pulse, primary_click, interact, first_substep, cues);
                break;
            case GameBeat::PausedPointerLost:
            case GameBeat::PausedMenu:
                break;
        }
    }

    static bool ray_hits_aabb_with_normal(
        Vec3 origin, Vec3 dir, Vec3 bmin, Vec3 bmax, float& out_t, Vec3& out_normal) noexcept
    {
        float tmin = 0.0f;
        float tmax = 9.0f;
        int hit_axis = -1;
        float hit_sign = 1.0f;
        const float o[3] = {origin.x, origin.y, origin.z};
        const float d[3] = {dir.x, dir.y, dir.z};
        const float mn[3] = {bmin.x, bmin.y, bmin.z};
        const float mx[3] = {bmax.x, bmax.y, bmax.z};
        for (int i = 0; i < 3; ++i) {
            if (std::fabs(d[i]) < 1e-6f) {
                if (o[i] < mn[i] || o[i] > mx[i]) return false;
            } else {
                const float inv = 1.0f / d[i];
                float t1 = (mn[i] - o[i]) * inv;
                float t2 = (mx[i] - o[i]) * inv;
                float s1 = -1.0f;
                if (t1 > t2) {
                    std::swap(t1, t2);
                    s1 = 1.0f;
                }
                if (t1 > tmin) {
                    tmin = t1;
                    hit_axis = i;
                    hit_sign = s1;
                }
                if (t2 < tmax) tmax = t2;
                if (tmin > tmax) return false;
            }
        }
        if (tmin < 0.08f) return false;
        out_t = tmin;
        out_normal = {0.0f, 0.0f, 1.0f};
        if (hit_axis == 0) out_normal = {hit_sign, 0.0f, 0.0f};
        else if (hit_axis == 1) out_normal = {0.0f, hit_sign, 0.0f};
        else if (hit_axis == 2) out_normal = {0.0f, 0.0f, hit_sign};
        return true;
    }

    static bool ray_hits_aabb(Vec3 origin, Vec3 dir, Vec3 bmin, Vec3 bmax, float& out_t) noexcept {
        Vec3 unused_n{};
        return ray_hits_aabb_with_normal(origin, dir, bmin, bmax, out_t, unused_n);
    }

    // Exact transform-driven surface raycast against EVERY solid wall, floor, ceiling, door, fixture,
    // stall, toilet, urinal, divider, island & piano from FloorPlanSpec (zero hardcoded global axes!)
    bool raycast_room_surface(
        Vec3 origin, Vec3 dir, Vec3& out_pos, Vec3& out_normal, int8_t& out_attached_door) const noexcept
    {
        float best_t = 9.5f;
        Vec3 best_n{0.0f, 0.0f, 1.0f};
        int8_t best_door = -1;
        bool found = false;

        auto test_box_world = [&](Vec3 bmin, Vec3 bmax, int8_t door_id = -1) noexcept {
            float t = 0.0f;
            Vec3 n{};
            if (ray_hits_aabb_with_normal(origin, dir, bmin, bmax, t, n) && t < best_t) {
                best_t = t;
                best_n = n;
                best_door = door_id;
                found = true;
            }
        };

        auto test_box_oriented = [&](Pose2D pose, Vec3 bmin, Vec3 bmax, int8_t door_id = -1) noexcept {
            const Vec3 lo = pose.to_local(origin);
            const Vec3 ld = pose.dir_to_local(dir);
            float t = 0.0f;
            Vec3 ln{};
            if (ray_hits_aabb_with_normal(lo, ld, bmin, bmax, t, ln) && t < best_t) {
                best_t = t;
                best_n = normalize_safe(pose.dir_to_world(ln), {0.0f, 0.0f, 1.0f});
                best_door = door_id;
                found = true;
            }
        };

        const auto& fp = round_.floor_plan;

        // 1. Floor & Ceiling planes across all FloorZones (supports multi-AABB L-shaped rooms!)
        for (uint8_t zi = 0; zi < fp.zone_count; ++zi) {
            const auto& z = fp.zones[zi];
            if (std::fabs(dir.y) > 1e-6f) {
                const float tf = (0.0f - origin.y) / dir.y;
                if (tf >= 0.12f && tf < best_t) {
                    const Vec3 p = origin + dir * tf;
                    if (z.contains_xz(p.x, p.z, -0.02f)) {
                        best_t = tf; best_n = {0.0f, 1.0f, 0.0f}; best_door = -1; found = true;
                    }
                }
                const float tc = (fp.ceiling_y - origin.y) / dir.y;
                if (tc >= 0.12f && tc < best_t) {
                    const Vec3 p = origin + dir * tc;
                    if (z.contains_xz(p.x, p.z, -0.02f)) {
                        best_t = tc; best_n = {0.0f, -1.0f, 0.0f}; best_door = -1; found = true;
                    }
                }
            }
        }

        // 2. All oriented room walls (respecting doorway cutouts!)
        for (uint8_t wi = 0; wi < fp.wall_count; ++wi) {
            const auto& ws = fp.walls[wi];
            const Vec3 lo = ws.pose.to_local(origin);
            const Vec3 ld = ws.pose.dir_to_local(dir);
            if (std::fabs(ld.z) < 1e-6f) continue;
            const float t = (0.0f - lo.z) / ld.z;
            if (t < 0.12f || t >= best_t) continue;
            const Vec3 lp = lo + ld * t;
            if (std::fabs(lp.x) > ws.half_len || lp.y < 0.0f || lp.y > fp.ceiling_y) continue;
            if (ws.opening == WallOpeningKind::Doorway &&
                std::fabs(lp.x - ws.open_u_center) <= ws.open_u_half &&
                lp.y >= ws.open_y0 && lp.y <= ws.open_y1) {
                continue; // Open doorway cutout -> ray passes to door leaf / hallway!
            }
            best_t = t;
            best_n = normalize_safe(ws.pose.dir_to_world({0.0f, 0.0f, 1.0f}), {0.0f, 0.0f, 1.0f});
            best_door = -1;
            found = true;
        }

        // 3. Exit Door Leaf (hinged in door_pose local frame) + Exterior Venue Floors, Ceilings, Walls & Obstacles
        {
            const float ang = snap_.lobby_door_open ? 1.68f : 0.0f;
            const Pose2D leaf_pose{fp.door_pose.to_world({-0.55f, 0.0f, -0.04f}), fp.door_pose.yaw + ang};
            test_box_oriented(leaf_pose, {0.0f, 0.0f, -0.04f}, {1.10f, 2.20f, 0.04f}, 0);
            if (snap_.lobby_door_open || snap_.player_outside_restroom) {
                const auto& ev = round_.exterior_venue;
                const Vec3 lo = fp.door_pose.to_local(origin);
                const Vec3 ld = fp.door_pose.dir_to_local(dir);
                if (std::fabs(ld.y) > 1e-6f) {
                    for (uint8_t zi = 0; zi < ev.zone_count; ++zi) {
                        const auto& zn = ev.zones[zi];
                        const float tf = (zn.floor_y - lo.y) / ld.y;
                        if (tf >= 0.12f && tf < best_t) {
                            const Vec3 lp = lo + ld * tf;
                            if (zn.contains_xz(lp.x, lp.z, -0.04f)) {
                                best_t = tf; best_n = {0.0f, 1.0f, 0.0f}; best_door = -1; found = true;
                            }
                        }
                        if (zn.ceiling_y < 20.0f) {
                            const float tc = (zn.ceiling_y - lo.y) / ld.y;
                            if (tc >= 0.12f && tc < best_t) {
                                const Vec3 lp = lo + ld * tc;
                                if (zn.contains_xz(lp.x, lp.z, -0.04f)) {
                                    best_t = tc; best_n = {0.0f, -1.0f, 0.0f}; best_door = -1; found = true;
                                }
                            }
                        }
                    }
                }
                for (uint8_t wi = 0; wi < ev.wall_box_count; ++wi) {
                    test_box_oriented(fp.door_pose, ev.wall_boxes[wi].bmin, ev.wall_boxes[wi].bmax);
                }
                for (uint8_t oi = 0; oi < ev.obstacle_count; ++oi) {
                    const auto& ob = ev.obstacles[oi];
                    test_box_oriented(fp.door_pose, {ob.min_x, ob.y_min, ob.min_z}, {ob.max_x, ob.y_max, ob.max_z});
                }
            }
        }

        // 4. Center Island freestanding plumbing wall (if present)
        if (fp.has_center_island) {
            test_box_world({fp.island_box.min_x, 0.0f, fp.island_box.min_z},
                           {fp.island_box.max_x, fp.island_box.y_max, fp.island_box.max_z});
        }

        // 5. Canonical Fixtures (Sink Counter, Mirror, Hygiene Board, Vending Machine, Hand Dryer, Piano)
        test_box_oriented(fp.sink_pose,    {-0.95f, 0.74f, 0.02f}, {0.95f, 0.90f, 0.58f});
        test_box_oriented(fp.sink_pose,    {-0.88f, 1.06f, 0.02f}, {0.88f, 2.18f, 0.08f});
        test_box_oriented(fp.board_pose,   {-0.42f, 1.11f, 0.01f}, {0.42f, 2.01f, 0.07f});
        test_box_oriented(fp.vending_pose, {-0.52f, 0.00f, 0.02f}, {0.52f, 2.10f, 0.72f});
        test_box_oriented(fp.dryer_pose,   {-0.18f, 1.06f, 0.02f}, {0.18f, 1.50f, 0.30f});
        if (fp.piano.style != PianoStyle::None) {
            test_box_oriented(fp.piano.pose, fp.piano.body_min, fp.piano.body_max);
            test_box_oriented(fp.piano.pose, fp.piano.bench_min, fp.piano.bench_max);
        }

        // 6. Modular Urinals & Privacy Dividers (Normal / Broken / None!)
        for (uint8_t i = 0; i < round_.urinal_count; ++i) {
            const auto& slot = round_.urinals[i];
            float hw = 0.22f;
            if (slot.style == UrinalStyle::VintageTrough) hw = 0.38f;
            else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Compact) hw = 0.155f;
            else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Oversized) hw = 0.285f;
            const float yo = slot.mount_y_offset;
            test_box_oriented(urinal_pose(i), {-hw, std::fmax(0.20f, 0.38f + yo), -0.59f}, {hw, 1.19f + yo, -0.15f});
        }
        for (uint8_t di = 0; di < fp.divider_count; ++di) {
            const auto& div = fp.dividers[di];
            test_box_oriented(div.pose, {-0.026f, 0.50f + div.drop_y, -0.60f}, {0.026f, 1.66f + div.drop_y, -0.04f});
        }

        // 7. Enclosed Toilet Stalls (0..3 stalls in stall_bank_pose local coordinates!)
        for (uint8_t s = 0; s < fp.stall_count && s < FloorPlanSpec::kMaxStalls; ++s) {
            const float x0 = fp.stall_local_x0(s);
            const float x1 = x0 + 0.86f;
            const float xc = 0.5f * (x0 + x1);
            test_box_oriented(fp.stall_bank_pose, {x0 - 0.022f, 0.18f, 0.0f}, {x0 + 0.022f, 2.12f, 1.15f});
            if (s + 1u == fp.stall_count) {
                test_box_oriented(fp.stall_bank_pose, {x1 - 0.022f, 0.18f, 0.0f}, {x1 + 0.022f, 2.12f, 1.15f});
            }
            const float ang = snap_.stall_door_open[s] ? -1.48f : 0.0f;
            const Pose2D hinge = fp.stall_door_hinge_pose(s);
            const Pose2D leaf_pose{hinge.pos, hinge.yaw + ang};
            test_box_oriented(leaf_pose, {0.0f, 0.20f, -0.022f}, {0.80f, 2.02f, 0.022f}, static_cast<int8_t>(1 + s));
            test_box_oriented(fp.stall_bank_pose, {xc - 0.22f, 0.0f, 0.04f}, {xc + 0.22f, 0.92f, 0.68f});
        }

        if (!found) return false;
        out_pos = origin + dir * best_t;
        out_normal = best_n;
        out_attached_door = best_door;
        return true;
    }

    void update_lobby_raycast() noexcept {
        const float cp = std::cos(snap_.player_pitch);
        const Vec3 dir = normalize_safe({
            std::sin(snap_.player_yaw) * cp,
            std::sin(snap_.player_pitch),
            -std::cos(snap_.player_yaw) * cp
        }, {0.0f, 0.0f, -1.0f});

        float best_t = 9.0f;
        LobbyTarget best = LobbyTarget::None;
        int8_t best_urinal = -1;
        int8_t best_stall = -1;
        int8_t best_piano_key = -1;
        int8_t best_pickup = -1;
        int8_t best_school_npc = -1;
        int8_t best_locker = -1;
        const auto& fp = round_.floor_plan;
        const auto& ev = round_.exterior_venue;

        // Occlude lobby hover raycast against solid architectural walls & CenterIsland core
        // so players never highlight a stall door or fixture through a solid wall or central island!
        if (fp.has_center_island) {
            float it = 0.0f;
            if (ray_hits_aabb(snap_.player_pos, dir,
                              {fp.island_box.min_x, 0.0f, fp.island_box.min_z},
                              {fp.island_box.max_x, fp.island_box.y_max, fp.island_box.max_z}, it) &&
                it < best_t) {
                best_t = it;
            }
        }
        for (uint8_t wi = 0; wi < fp.wall_count; ++wi) {
            const auto& ws = fp.walls[wi];
            const Vec3 lo = ws.pose.to_local(snap_.player_pos);
            const Vec3 ld = ws.pose.dir_to_local(dir);
            if (std::fabs(ld.z) > 1e-6f) {
                const float tw = -lo.z / ld.z;
                if (tw >= 0.08f && tw < best_t - 0.05f) {
                    const Vec3 lp = lo + ld * tw;
                    if (std::fabs(lp.x) <= ws.half_len && lp.y >= 0.0f && lp.y <= fp.ceiling_y) {
                        const bool in_door = (ws.opening == WallOpeningKind::Doorway &&
                            std::fabs(lp.x - ws.open_u_center) <= ws.open_u_half &&
                            lp.y >= ws.open_y0 && lp.y <= ws.open_y1);
                        if (!in_door) {
                            best_t = tw + 0.04f; // Allows surface-mounted fixtures on this wall, blocks behind it!
                        }
                    }
                }
            }
        }

        // Also occlude against exterior venue solid partition walls so classroom/corridor pickups don't highlight through walls!
        {
            const Vec3 elo = fp.door_pose.to_local(snap_.player_pos);
            const Vec3 eld = fp.door_pose.dir_to_local(dir);
            for (uint8_t wi = 0; wi < ev.wall_box_count; ++wi) {
                float wt = 0.0f;
                if (ray_hits_aabb(elo, eld, ev.wall_boxes[wi].bmin, ev.wall_boxes[wi].bmax, wt) && wt < best_t) {
                    best_t = wt;
                }
            }
        }

        auto test_box_world = [&](Vec3 bmin, Vec3 bmax, LobbyTarget kind, int8_t u_idx, int8_t s_idx = -1, int8_t p_idx = -1) {
            float t = 0.0f;
            if (ray_hits_aabb(snap_.player_pos, dir, bmin, bmax, t) && t < best_t) {
                best_t = t;
                best = kind;
                best_urinal = u_idx;
                best_stall = s_idx;
                best_piano_key = -1;
                best_pickup = p_idx;
            }
        };

        auto test_box_oriented = [&](Pose2D pose, Vec3 bmin, Vec3 bmax, LobbyTarget kind, int8_t u_idx, int8_t s_idx = -1, int8_t p_idx = -1) {
            const Vec3 lo = pose.to_local(snap_.player_pos);
            const Vec3 ld = pose.dir_to_local(dir);
            float t = 0.0f;
            if (ray_hits_aabb(lo, ld, bmin, bmax, t) && t < best_t) {
                best_t = t;
                best = kind;
                best_urinal = u_idx;
                best_stall = s_idx;
                best_piano_key = -1;
                best_pickup = p_idx;
            }
        };

        // 1. All modular urinals in FloorPlanSpec (supports rotated walls, CenterIsland & ultra-dense 0.46m spacing!)
        for (uint8_t i = 0; i < round_.urinal_count; ++i) {
            const auto& slot = round_.urinals[i];
            float half_x = fp.ultra_dense_urinals ? 0.205f : 0.30f;
            if (!fp.ultra_dense_urinals) {
                if (slot.style == UrinalStyle::VintageTrough) half_x = 0.42f;
                else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Compact) half_x = 0.22f;
                else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Oversized) half_x = 0.35f;
            }
            const float y_off = slot.mount_y_offset;
            test_box_oriented(urinal_pose(i),
                              {-half_x, std::fmax(0.10f, 0.35f + y_off), -0.64f},
                              { half_x, 1.56f + y_off, -0.08f},
                              LobbyTarget::Urinal, static_cast<int8_t>(i));
        }

        // 2. Vending Machine, Mirror, Sink, Tissue Dispenser & Hygiene Board (all transform-driven!)
        test_box_oriented(fp.vending_pose, {-0.56f, 0.0f, -0.02f}, {0.56f, 2.15f, 0.78f}, LobbyTarget::VendingMachine, -1);
        test_box_oriented(fp.sink_pose,    {-0.92f, 1.06f, -0.02f}, {0.92f, 2.28f, 0.48f}, LobbyTarget::Mirror, -1);
        test_box_oriented(fp.sink_pose,    {-0.42f, 0.70f, -0.02f}, {0.42f, 1.12f, 0.64f}, LobbyTarget::Sink, -1);
        test_box_oriented(fp.sink_pose,    { 0.44f, 0.86f,  0.08f}, {0.90f, 1.12f, 0.52f}, LobbyTarget::TissueDispenser, -1);
        test_box_oriented(fp.board_pose,   {-0.46f, 1.05f, -0.02f}, {0.46f, 2.08f, 0.28f}, LobbyTarget::HygieneBoard, -1);
        test_box_oriented(fp.dryer_pose,   {-0.20f, 1.04f,  0.00f}, {0.20f, 1.54f, 0.24f}, LobbyTarget::HandDryer, -1);

        // 3. Interactive Restroom Exit Door (closed or swung open in door_pose frame!)
        {
            const float ang = snap_.lobby_door_open ? 1.68f : 0.0f;
            const Pose2D leaf_pose{fp.door_pose.to_world({-0.55f, 0.0f, -0.04f}), fp.door_pose.yaw + ang};
            test_box_oriented(leaf_pose, {-0.04f, 0.0f, -0.12f}, {1.14f, 2.24f, 0.12f}, LobbyTarget::ExitDoor, -1);
            if (snap_.lobby_door_open) {
                test_box_oriented(fp.door_pose, {-0.58f, 0.0f, -0.16f}, {0.58f, 2.24f, 0.12f}, LobbyTarget::ExitDoor, -1);
            }
        }

        // 4. Enclosed Toilet Stalls (0..3 stalls: hinged stall doors & decorative ceramic toilets!)
        for (uint8_t s = 0; s < fp.stall_count && s < FloorPlanSpec::kMaxStalls; ++s) {
            const float ang = snap_.stall_door_open[s] ? -1.48f : 0.0f;
            const Pose2D hinge = fp.stall_door_hinge_pose(s);
            const Pose2D leaf_pose{hinge.pos, hinge.yaw + ang};
            test_box_oriented(leaf_pose, {-0.02f, 0.16f, -0.08f}, {0.82f, 2.04f, 0.08f},
                              LobbyTarget::StallDoor, -1, static_cast<int8_t>(s));
            if (snap_.stall_door_open[s]) {
                const float xc = fp.stall_local_x0(s) + 0.43f;
                test_box_oriented(fp.stall_bank_pose, {xc - 0.26f, 0.0f, 0.02f}, {xc + 0.26f, 1.02f, 0.76f},
                                  LobbyTarget::Toilet, -1, static_cast<int8_t>(s));
            }
        }

        // 5. Full 88-Key Upright / Grand Restroom Piano (Black keys strictly prioritized before White keys!)
        if (fp.piano.style != PianoStyle::None) {
            const PianoRaycastResult pres = raycast_piano(fp.piano, snap_.player_pos, dir);
            if (pres.kind != PianoHitKind::None && pres.t < best_t) {
                best_t = pres.t;
                best = (pres.kind == PianoHitKind::Key) ? LobbyTarget::PianoKey : LobbyTarget::PianoBody;
                best_urinal = -1;
                best_stall = -1;
                best_piano_key = pres.key_idx;
            }
        }

        // 6. Talkable Patrolling Cleaning Auntie (MoppingAuntie)!
        if (snap_.auntie_active) {
            test_box_world(
                {snap_.auntie_pos.x - 0.30f, 0.00f, snap_.auntie_pos.z - 0.30f},
                {snap_.auntie_pos.x + 0.30f, 1.72f, snap_.auntie_pos.z + 0.30f},
                LobbyTarget::CleaningAuntie, -1);
        }

        // 7. v0.1.9 Exterior Venue Wild Drinks & Hold-It Extension Pickups (within comfortable 4.2m reach)
        for (uint8_t pi = 0; pi < ev.pickup_count; ++pi) {
            const auto& pk = ev.pickups[pi];
            if (pk.collected) continue;
            const Vec3 p = pk.local_pos;
            const Vec3 lo = fp.door_pose.to_local(snap_.player_pos);
            const Vec3 ld = fp.door_pose.dir_to_local(dir);
            float t = 0.0f;
            if (ray_hits_aabb(lo, ld,
                              {p.x - 0.26f, p.y - 0.04f, p.z - 0.26f},
                              {p.x + 0.26f, p.y + 0.36f, p.z + 0.26f}, t) &&
                t < best_t && t <= 4.2f) {
                best_t = t;
                best = LobbyTarget::ExteriorPickup;
                best_urinal = -1;
                best_stall = -1;
                best_piano_key = -1;
                best_pickup = static_cast<int8_t>(pi);
            }
        }

        // 8. v0.1.9 Nightclub Interactive Bunny Girl Server NPC (within comfortable 4.8m reach)
        if (snap_.bunny_girl_present) {
            float t = 0.0f;
            if (ray_hits_aabb(snap_.player_pos, dir,
                              {snap_.bunny_girl_pos.x - 0.34f, 0.00f, snap_.bunny_girl_pos.z - 0.34f},
                              {snap_.bunny_girl_pos.x + 0.34f, 1.82f, snap_.bunny_girl_pos.z + 0.34f}, t) &&
                t < best_t && t <= 4.8f) {
                best_t = t;
                best = LobbyTarget::BunnyGirlNpc;
                best_urinal = -1;
                best_stall = -1;
                best_piano_key = -1;
                best_pickup = -1;
                best_school_npc = -1;
            }
        }

        // 9. v0.1.13 90s School Interactive Campus NPCs (Tuck Shop Keeper, Peeking Dean, Classmate)
        if (snap_.exterior_venue_kind == ExteriorVenueKind::School90s) {
            auto test_school_npc = [&](bool present, Vec3 pos, float max_y, float reach, int8_t role_id) {
                if (!present) return;
                float t = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {pos.x - 0.36f, 0.00f, pos.z - 0.36f},
                                  {pos.x + 0.36f, max_y, pos.z + 0.36f}, t) &&
                    t < best_t && t <= reach) {
                    best_t = t;
                    best = LobbyTarget::SchoolNpc;
                    best_urinal = -1;
                    best_stall = -1;
                    best_piano_key = -1;
                    best_pickup = -1;
                    best_school_npc = role_id;
                }
            };
            test_school_npc(snap_.school_keeper_present, snap_.school_keeper_pos, 1.76f, 4.4f, 0);
            test_school_npc(snap_.school_dean_present, snap_.school_dean_pos, 1.82f, 5.0f, 1);
            test_school_npc(snap_.school_classmate_present, snap_.school_classmate_pos, 1.38f, 4.2f, 2);

            // 9b. v0.1.14.1 7 Openable Interactive 90s School Hallway Lockers (within 3.8m reach)
            const Vec3 elo = fp.door_pose.to_local(snap_.player_pos);
            const Vec3 eld = fp.door_pose.dir_to_local(dir);
            for (uint8_t li = 0; li < ExteriorVenueSpec::kSchoolLockerCount; ++li) {
                const float lx = ExteriorVenueSpec::school_locker_center_x(li);
                float lt = 0.0f;
                if (ray_hits_aabb(elo, eld,
                                  {lx - 0.24f, 0.04f, 0.10f},
                                  {lx + 0.24f, 1.90f, 0.60f}, lt) &&
                    lt < best_t && lt <= 3.8f) {
                    best_t = lt;
                    best = LobbyTarget::SchoolLocker;
                    best_urinal = -1;
                    best_stall = -1;
                    best_piano_key = -1;
                    best_pickup = -1;
                    best_school_npc = -1;
                    best_locker = static_cast<int8_t>(li);
                }
            }
        }

        // 10. v0.1.15.0 Mega Comic-Con Data-Driven CoserSlots (within comfortable 5.2m reach)
        int8_t best_coser = -1;
        if (snap_.exterior_venue_kind == ExteriorVenueKind::ComicCon) {
            for (uint8_t ci = 0; ci < snap_.coser_count && ci < ExteriorVenueSpec::kMaxCoserSlots; ++ci) {
                const Vec3 cp = snap_.coser_pos[ci];
                float ct = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {cp.x - 0.38f, 0.00f, cp.z - 0.38f},
                                  {cp.x + 0.38f, 1.92f, cp.z + 0.38f}, ct) &&
                    ct < best_t && ct <= 5.2f) {
                    best_t = ct;
                    best = LobbyTarget::ComicConCoser;
                    best_urinal = -1;
                    best_stall = -1;
                    best_piano_key = -1;
                    best_pickup = -1;
                    best_school_npc = -1;
                    best_locker = -1;
                    best_coser = static_cast<int8_t>(ci);
                }
            }
        }

        // 11. Urban Circuit: Drivable Race Car, Corner Pit-Stop Restroom, 7 Seven Deadly Sins Clues & Succubus Guide!
        int8_t best_urban_clue = -1;
        if (snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit) {
            if (car_.present && !snap_.in_vehicle) {
                const Vec3 cw = snap_.car_world_pos;
                float ct = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {cw.x - 2.35f, cw.y, cw.z - 2.35f},
                                  {cw.x + 2.35f, cw.y + 1.55f, cw.z + 2.35f}, ct) &&
                    ct < best_t && ct <= 6.2f) {
                    best_t = ct;
                    best = LobbyTarget::RaceCar;
                    best_urinal = -1; best_stall = -1; best_piano_key = -1;
                    best_pickup = -1; best_school_npc = -1; best_locker = -1; best_coser = -1;
                }
            }
            {
                const Vec3 cr = fp.door_pose.to_world(urban_layout::kCornerRestroomPos);
                float rt = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {cr.x - 2.35f, 0.0f, cr.z - 2.35f},
                                  {cr.x + 2.35f, 3.30f, cr.z + 2.35f}, rt) &&
                    rt < best_t && rt <= 5.5f) {
                    best_t = rt;
                    best = LobbyTarget::CornerRestroom;
                    best_urinal = -1; best_stall = -1; best_piano_key = -1;
                    best_pickup = -1; best_school_npc = -1; best_locker = -1; best_coser = -1;
                }
            }
            for (uint8_t ci = 0; ci < kUrbanClueCount; ++ci) {
                const Vec3 cw = fp.door_pose.to_world(kUrbanClues[ci].local_pos);
                float ct = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {cw.x - 1.45f, std::fmax(0.0f, cw.y - 1.10f), cw.z - 1.45f},
                                  {cw.x + 1.45f, cw.y + 1.55f, cw.z + 1.45f}, ct) &&
                    ct < best_t && ct <= kUrbanClues[ci].inspect_radius + 1.2f) {
                    best_t = ct;
                    best = LobbyTarget::UrbanClue;
                    best_urinal = -1; best_stall = -1; best_piano_key = -1;
                    best_pickup = -1; best_school_npc = -1; best_locker = -1; best_coser = -1;
                    best_urban_clue = static_cast<int8_t>(ci);
                }
            }
            if (snap_.succubus_present) {
                const Vec3 sp = snap_.succubus_pos;
                float st = 0.0f;
                if (ray_hits_aabb(snap_.player_pos, dir,
                                  {sp.x - 0.44f, sp.y, sp.z - 0.44f},
                                  {sp.x + 0.44f, sp.y + 1.95f, sp.z + 0.44f}, st) &&
                    st < best_t && st <= 5.5f) {
                    best_t = st;
                    best = LobbyTarget::SuccubusGuide;
                    best_urinal = -1; best_stall = -1; best_piano_key = -1;
                    best_pickup = -1; best_school_npc = -1; best_locker = -1; best_coser = -1;
                    best_urban_clue = -1;
                }
            }
        }

        snap_.hovered_target = best;
        snap_.hovered_urinal_index = best_urinal;
        snap_.hovered_stall_index = best_stall;
        snap_.hovered_piano_key = best_piano_key;
        snap_.hovered_pickup_index = best_pickup;
        snap_.hovered_school_npc = best_school_npc;
        snap_.hovered_school_locker = best_locker;
        snap_.hovered_coser_slot = best_coser;
        snap_.hovered_urban_clue = best_urban_clue;
    }

    void advance_hold_it_tension(float dt, float rate, AudioCueEvents& cues) noexcept {
        // Mental Distraction Hold-It Pause (e.g. Comic Book / Math Quiz / Club Flyer) pauses climb & trembling!
        if (snap_.hold_it_pause_remaining > 0.0f) {
            snap_.hold_it_pause_remaining = std::fmax(0.0f, snap_.hold_it_pause_remaining - dt);
            return;
        }
        const float eff_rate = rate * clamp_val(snap_.hold_it_rate_scale, 0.45f, 1.0f);
        if (snap_.hold_it_stage == HoldItStage::Climbing) {
            snap_.hold_it_tension = clamp_val(snap_.hold_it_tension + dt * eff_rate, 0.0f, 1.0f);
            if (snap_.hold_it_tension >= 1.0f) {
                snap_.hold_it_stage = HoldItStage::Trembling;
                snap_.tremble_remaining_sec = 10.0f;
                cues.tremble_started = true;
                emit_banter("banter.tremble.0", true);
            }
        } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
            snap_.tremble_remaining_sec = std::fmax(0.0f, snap_.tremble_remaining_sec - dt);
            if (!tremble_half_banter_done_ && snap_.tremble_remaining_sec <= 5.0f && snap_.tremble_remaining_sec > 0.1f) {
                tremble_half_banter_done_ = true;
                emit_banter("banter.tremble.1", true);
            }
            if (snap_.tremble_remaining_sec <= 0.0f) {
                snap_.hold_it_stage = HoldItStage::WetPants;
                snap_.wet_pants = true;
                snap_.wet_pants_puddle_pos = {snap_.player_pos.x, 0.005f, snap_.player_pos.z};
                snap_.screen_shake = std::fmax(snap_.screen_shake, 0.42f);
                cues.wet_pants_splash = true;
                if (snap_.player_outside_restroom) {
                    // Extra-embarrassing exterior venue Wet Pants comedy (never soft-locks; hurry back inside to sink!)
                    snap_.embarrassment = clamp_val(snap_.embarrassment + 22.0f, 0.0f, 92.0f);
                    const char* vk = "banter.wet_pants_office";
                    if (snap_.exterior_venue_kind == ExteriorVenueKind::School90s) vk = "banter.wet_pants_school";
                    else if (snap_.exterior_venue_kind == ExteriorVenueKind::Nightclub) vk = "banter.wet_pants_nightclub";
                    else if (snap_.exterior_venue_kind == ExteriorVenueKind::ComicCon) vk = "banter.wet_pants_comic_con";
                    emit_banter(vk, true);
                } else {
                    emit_banter("banter.wet_pants.0", true);
                }
                if (snap_.beat == GameBeat::Approach) {
                    snap_.beat = GameBeat::Lobby;
                    snap_.approach_rushing = false;
                }
            }
        }
    }

    void step_dynamic_room_events(float dt, AudioCueEvents& cues) noexcept {
        if (banter_cooldown_sec_ > 0.0f) {
            banter_cooldown_sec_ = std::fmax(0.0f, banter_cooldown_sec_ - dt);
        }

        // 1. OpenDoorPassersby: lit exterior hallway passerby sweeps past the propped-open doorway
        if (snap_.open_door_active) {
            constexpr float kCycleSec = 7.0f;
            constexpr float kWalkSec = 3.4f;
            passerby_cycle_t_ += dt;
            if (passerby_cycle_t_ >= kCycleSec) {
                passerby_cycle_t_ -= kCycleSec;
                passerby_dir_ = -passerby_dir_;
                passerby_cue_fired_ = false;
            }
            if (passerby_cycle_t_ <= kWalkSec) {
                const float u = passerby_cycle_t_ / kWalkSec;
                snap_.passerby_x = lerp_f(-2.5f * passerby_dir_, 2.5f * passerby_dir_, u);
                snap_.passerby_in_doorway = (std::fabs(snap_.passerby_x) <= 0.85f);
                if (!passerby_cue_fired_ && std::fabs(snap_.passerby_x) <= 1.55f) {
                    passerby_cue_fired_ = true;
                    cues.hallway_passerby = true;
                }
            } else {
                snap_.passerby_x = 3.4f * passerby_dir_;
                snap_.passerby_in_doorway = false;
            }
        } else {
            snap_.passerby_x = 3.4f;
            snap_.passerby_in_doorway = false;
        }

        // 2. MoppingAuntie: unfazed cleaning auntie patrolling FloorPlanSpec segment (pauses & faces player when talking!)
        if (snap_.auntie_active) {
            const auto& fp = round_.floor_plan;
            if (snap_.auntie_reply_active) {
                snap_.auntie_reply_timer = std::fmax(0.0f, snap_.auntie_reply_timer - dt);
                if (snap_.auntie_reply_timer <= 0.0f) {
                    snap_.auntie_reply_active = false;
                }
            }
            if (auntie_talking_timer_ > 0.0f) {
                auntie_talking_timer_ = std::fmax(0.0f, auntie_talking_timer_ - dt);
                snap_.auntie_talking = (auntie_talking_timer_ > 0.0f);
                const Vec3 to_p = snap_.player_pos - snap_.auntie_pos;
                if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                    snap_.auntie_yaw = std::atan2(to_p.x, to_p.z);
                }
            } else {
                snap_.auntie_talking = false;
                const Vec3 seg = fp.auntie_patrol_b - fp.auntie_patrol_a;
                const float seg_len = std::fmax(0.5f, length(seg));
                const float dt_t = (0.56f * dt) / seg_len;
                auntie_patrol_t_ += snap_.auntie_dir * dt_t;
                if (auntie_patrol_t_ >= 1.0f) {
                    auntie_patrol_t_ = 1.0f;
                    snap_.auntie_dir = -1.0f;
                } else if (auntie_patrol_t_ <= 0.0f) {
                    auntie_patrol_t_ = 0.0f;
                    snap_.auntie_dir = 1.0f;
                }
                snap_.auntie_pos = lerp_v3(fp.auntie_patrol_a, fp.auntie_patrol_b, auntie_patrol_t_);
                snap_.auntie_x = snap_.auntie_pos.x;
                const Vec3 move_dir = seg * snap_.auntie_dir;
                snap_.auntie_yaw = std::atan2(move_dir.x, move_dir.z);
                snap_.auntie_mop_phase += dt * 5.2f;
            }
            if (auntie_banter_cooldown_ > 0.0f) {
                auntie_banter_cooldown_ = std::fmax(0.0f, auntie_banter_cooldown_ - dt);
            } else if (!snap_.auntie_talking) {
                const Vec3 ref_p = (snap_.beat == GameBeat::Aiming)
                    ? fp.urinal_stand_pos(snap_.selected_urinal, 0.34f, 0.0f)
                    : Vec3{snap_.player_pos.x, 0.0f, snap_.player_pos.z};
                if (distance({snap_.auntie_pos.x, 0.0f, snap_.auntie_pos.z}, ref_p) <= 1.35f) {
                    const char* k = (rng_.next_bounded(2u) == 0u) ? "banter.auntie.0" : "banter.auntie.2";
                    if (emit_banter(k, false)) {
                        auntie_banter_cooldown_ = 8.5f;
                    }
                }
            }
        }

        // 3. Nightclub Bunny Girl Server NPC dialogue & smooth player-facing update
        if (snap_.bunny_girl_present) {
            if (snap_.bunny_girl_reply_active) {
                snap_.bunny_girl_reply_timer = std::fmax(0.0f, snap_.bunny_girl_reply_timer - dt);
                if (snap_.bunny_girl_reply_timer <= 0.0f) {
                    snap_.bunny_girl_reply_active = false;
                }
            }
            if (bunny_talking_timer_ > 0.0f) {
                bunny_talking_timer_ = std::fmax(0.0f, bunny_talking_timer_ - dt);
                snap_.bunny_girl_talking = (bunny_talking_timer_ > 0.0f);
                const Vec3 to_p = snap_.player_pos - snap_.bunny_girl_pos;
                if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                    snap_.bunny_girl_yaw = std::atan2(to_p.x, to_p.z);
                }
            } else {
                snap_.bunny_girl_talking = false;
                const float def_yaw = round_.floor_plan.door_pose.yaw + round_.exterior_venue.bunny_girl_default_yaw;
                float dy = def_yaw - snap_.bunny_girl_yaw;
                while (dy >  kPi) dy -= kTwoPi;
                while (dy < -kPi) dy += kTwoPi;
                snap_.bunny_girl_yaw += dy * clamp_val(dt * 3.5f, 0.0f, 1.0f);
            }
        }

        // 4. v0.1.13 90s School NPC quick-reply timer
        if (snap_.school_npc_reply_active) {
            snap_.school_npc_reply_timer = std::fmax(0.0f, snap_.school_npc_reply_timer - dt);
            if (snap_.school_npc_reply_timer <= 0.0f) {
                snap_.school_npc_reply_active = false;
            }
        }

        // 5. v0.1.15.0 Mega Comic-Con CoserSlot smooth facing & reply timer
        if (snap_.exterior_venue_kind == ExteriorVenueKind::ComicCon) {
            if (snap_.coser_reply_active) {
                snap_.coser_reply_timer = std::fmax(0.0f, snap_.coser_reply_timer - dt);
                if (snap_.coser_reply_timer <= 0.0f) {
                    snap_.coser_reply_active = false;
                }
            }
            const auto& fp_c = round_.floor_plan;
            const auto& ev_c = round_.exterior_venue;
            for (uint8_t ci = 0; ci < snap_.coser_count && ci < ev_c.coser_slot_count; ++ci) {
                if (coser_talking_timer_[ci] > 0.0f) {
                    coser_talking_timer_[ci] = std::fmax(0.0f, coser_talking_timer_[ci] - dt);
                    snap_.coser_talking[ci] = (coser_talking_timer_[ci] > 0.0f);
                    const Vec3 to_p = snap_.player_pos - snap_.coser_pos[ci];
                    if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                        snap_.coser_yaw[ci] = std::atan2(to_p.x, to_p.z);
                    }
                } else {
                    snap_.coser_talking[ci] = false;
                    const float def_yaw = fp_c.door_pose.yaw + ev_c.coser_slots[ci].default_yaw;
                    float dy = def_yaw - snap_.coser_yaw[ci];
                    while (dy >  kPi) dy -= kTwoPi;
                    while (dy < -kPi) dy += kTwoPi;
                    snap_.coser_yaw[ci] += dy * clamp_val(dt * 3.2f, 0.0f, 1.0f);
                }
            }
        }
    }

    void step_lobby(float dt, const SemanticInputFrame& in, bool pulse, bool secondary, bool interact, bool primary_click, bool first_substep, AudioCueEvents& cues) {
        step_dynamic_room_events(dt, cues);
        if (snap_.open_door_active && !open_door_banter_done_ && snap_.passerby_in_doorway) {
            if (emit_banter("banter.open_door.1", false)) open_door_banter_done_ = true;
        }
        // 3-Stage Hold-It Progression (stops once player has finished urinating in post_aim_phase!)
        // In massive exterior worlds (Comic-Con / Urban Circuit), slow tension pace while exploring outside so players
        // can genuinely tour booths, drive the circuit, hunt clues & scavenge drinks before dashing back!
        if (!snap_.post_aim_phase) {
            const float expo_pace = ((snap_.exterior_venue_kind == ExteriorVenueKind::ComicCon ||
                                      snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit) &&
                                     snap_.player_outside_restroom) ? 0.38f : 1.0f;
            advance_hold_it_tension(dt, 0.036f * expo_pace, cues);
        }

        // Update Succubus urban guide reply/facing timers & 7 Seven Deadly Sins Ghost Girl encounters!
        if (snap_.succubus_present) {
            if (snap_.succubus_reply_active) {
                snap_.succubus_reply_timer = std::fmax(0.0f, snap_.succubus_reply_timer - dt);
                if (snap_.succubus_reply_timer <= 0.0f) snap_.succubus_reply_active = false;
            }
            if (succubus_talking_timer_ > 0.0f) {
                succubus_talking_timer_ = std::fmax(0.0f, succubus_talking_timer_ - dt);
                snap_.succubus_talking = (succubus_talking_timer_ > 0.0f);
                const Vec3 to_p = snap_.player_pos - snap_.succubus_pos;
                if (length_sq({to_p.x, 0.0f, to_p.z}) > 1e-4f) {
                    snap_.succubus_yaw = std::atan2(to_p.x, to_p.z);
                    snap_.sin_ghost_yaw[static_cast<std::size_t>(UrbanSinKind::Lust)] = snap_.succubus_yaw;
                }
            } else {
                snap_.succubus_talking = false;
            }
        }
        if (snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit && snap_.active_sin_ghost_count > 0u) {
            const float trigger_r = snap_.in_vehicle ? 7.2f : 4.8f;
            const float trigger_r2 = trigger_r * trigger_r;
            for (std::size_t gi = 0; gi < kUrbanClueCount; ++gi) {
                if (!snap_.sin_ghost_present[gi]) continue;
                const Vec3 dp = snap_.player_pos - snap_.sin_ghost_pos[gi];
                const float d2 = dp.x * dp.x + dp.z * dp.z;
                if (d2 < 81.0f && d2 > 1e-4f && std::fabs(dp.y) < 6.0f) {
                    // Subtle uncanny tracking: nearby ghost girls smoothly turn to watch the player!
                    const float target_yaw = std::atan2(dp.x, dp.z);
                    float diff = target_yaw - snap_.sin_ghost_yaw[gi];
                    while (diff >  kPi) diff -= kTwoPi;
                    while (diff < -kPi) diff += kTwoPi;
                    snap_.sin_ghost_yaw[gi] += diff * clamp_val(dt * 3.5f, 0.0f, 1.0f);
                    if (gi == static_cast<std::size_t>(UrbanSinKind::Lust)) {
                        snap_.succubus_yaw = snap_.sin_ghost_yaw[gi];
                    }
                }
                if (!snap_.sin_ghost_greeted[gi] && d2 <= trigger_r2 && std::fabs(dp.y) < 5.5f) {
                    snap_.sin_ghost_greeted[gi] = true;
                    const auto& haunt = urban_layout::kSinHauntSpots[gi];
                    emit_banter(haunt.encounter_banter_key, true);
                    // Subtle sin-themed atmospheric feedback (once per ghost per round)
                    switch (haunt.sin) {
                        case UrbanSinKind::Gluttony:
                            if (snap_.ext_wild_drinks_count > 0u && !snap_.post_aim_phase) {
                                snap_.hold_it_tension = std::fmin(0.95f, snap_.hold_it_tension + 0.035f);
                            }
                            cues.bunny_girl_chime = true;
                            break;
                        case UrbanSinKind::Sloth:
                            snap_.hold_it_pause_remaining = std::fmax(snap_.hold_it_pause_remaining, 2.5f);
                            cues.bunny_girl_chime = true;
                            break;
                        case UrbanSinKind::Wrath:
                            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.14f);
                            cues.bunny_girl_chime = true;
                            break;
                        default:
                            cues.bunny_girl_chime = true;
                            break;
                    }
                }
            }
        }

        // Vehicle Enter/Exit (`F` key) & Unstuck Reset (`R` key) in Urban Circuit
        if (first_substep && in.vehicle_toggle_pressed && car_.present) {
            (void)toggle_vehicle(&cues);
            return;
        }
        if (first_substep && in.vehicle_reset_pressed && snap_.in_vehicle) {
            (void)reset_vehicle_upright();
        }

        // Active Driving Mode inside Urban Circuit Arcade Race Car!
        if (snap_.in_vehicle && car_.present) {
            if (interact) {
                (void)toggle_vehicle(&cues);
                return;
            }
            VehicleStepEvents vev{};
            car_.step(dt, in.move_forward, in.move_strafe, in.crouch_held, snap_.exit8_unlocked, vev);
            sync_vehicle_snapshot();

            const auto& fp_v = round_.floor_plan;
            snap_.player_floor_y = car_.local_pos.y;
            snap_.player_pos = fp_v.door_pose.to_world({car_.local_pos.x, car_.local_pos.y + 1.26f, car_.local_pos.z});
            snap_.player_yaw = -fp_v.door_pose.yaw + kPi - car_.yaw;
            snap_.player_pitch = -0.06f;
            snap_.player_outside_restroom = true;
            snap_.hovered_target = LobbyTarget::None;

            if (vev.camera_shake > 0.0f) {
                snap_.screen_shake = std::fmax(snap_.screen_shake, vev.camera_shake);
            }
            if (vev.hit_speed_bump) {
                cues.car_speed_bump = true;
            }
            if (vev.emit_drift_particles) {
                ++snap_.car_drift_emit_seq;
            }
            if (vev.bladder_pressure_bump > 0.0f && !snap_.post_aim_phase &&
                snap_.hold_it_stage == HoldItStage::Climbing) {
                snap_.hold_it_tension = clamp_val(snap_.hold_it_tension + vev.bladder_pressure_bump, 0.0f, 0.99f);
            }
            if (vev.hit_exit8_barrier) {
                cues.door_jammed = true;
                emit_banter("banter.urban.exit8_locked", true);
            }
            if (vev.entered_exit8_ascension) {
                trigger_dawn_ascension(&cues);
                return;
            }

            // Stage 1+ subtle car radio static & uncanny snippets while cruising
            if (snap_.anomaly_level >= 0.25f) {
                radio_timer_ += dt;
                const float cycle = std::fmod(radio_timer_, 14.0f);
                if (cycle > 10.5f && cycle < 13.6f) {
                    static constexpr const char* kRadioKeys[4] = {
                        "urban.radio.0", "urban.radio.1", "urban.radio.2", "urban.radio.3"
                    };
                    snap_.car_radio_static = true;
                    snap_.car_radio_key = kRadioKeys[static_cast<std::size_t>(radio_timer_ / 14.0f) & 3u];
                } else {
                    snap_.car_radio_static = false;
                    snap_.car_radio_key = "";
                }
            } else {
                snap_.car_radio_static = false;
                snap_.car_radio_key = "";
            }
            snap_.anomaly_zone_prox = compute_anomaly_zone_proximity(car_.local_pos, snap_.anomaly_level);
            return;
        }

        // Apply per-frame relative mouse/touch look delta exactly once per rendered frame
        // (respecting saved mouse_sensitivity for Desktop free-look consistently with Aiming!)
        if (first_substep) {
            const float look_sens = (in.mode == InputMode::Desktop)
                ? clamp_val(save_.settings.mouse_sensitivity, 0.25f, 2.50f)
                : 1.0f;
            snap_.player_yaw += in.look_delta_x * 0.0025f * look_sens;
            snap_.player_pitch = clamp_val(snap_.player_pitch + in.look_delta_y * 0.0025f * look_sens, -1.15f, 1.25f);
        }

        if (out_of_order_cooldown_ > 0.0f) {
            out_of_order_cooldown_ = std::fmax(0.0f, out_of_order_cooldown_ - dt);
        }

        // Spot Inverted Ceiling Urinal anomaly using upward pitch + view-ray alignment toward actual rolled position!
        if (has_anomaly(round_.global_anomalies, AnomalyBit::InvertedCeilingUrinal) && !snap_.ceiling_urinal_spotted) {
            const float cp = std::cos(snap_.player_pitch);
            const Vec3 view_dir = normalize_safe({
                std::sin(snap_.player_yaw) * cp,
                std::sin(snap_.player_pitch),
                -std::cos(snap_.player_yaw) * cp
            }, {0.0f, 0.0f, -1.0f});
            const Vec3 to_cu = normalize_safe(round_.ceiling_urinal_pos - snap_.player_pos, {0.0f, 1.0f, 0.0f});
            if (snap_.player_pitch > 0.42f && dot(view_dir, to_cu) > 0.74f) {
                snap_.ceiling_urinal_spotted = true;
                snap_.ceiling_urinal_flash = 1.0f;
                save_.discover_anomaly("inverted_ceiling_urinal");
                score_float_ += 250.0;
                snap_.score = static_cast<int64_t>(score_float_);
                cues.ceiling_anomaly_discovered = true;
                style_.on_prop_bonus(8.0f, "style.ceiling_spotted");
                snap_.style_rank = style_.rank();
                snap_.style_gauge = style_.gauge();
                snap_.latest_combo_key = style_.latest_combo_key();
                snap_.combo_event_seq = style_.combo_event_seq();
                emit_banter("banter.ceiling_urinal.0", true);
            }
        }

        // Smooth Hold-Shift Crouch during Lobby & exterior exploration (1.62 m standing <-> 1.00 m crouched)
        static constexpr float kStandEyeY = 1.62f;
        static constexpr float kCrouchEyeY = 1.00f;
        snap_.player_crouching = in.crouch_held;
        const float target_eye_y = in.crouch_held ? kCrouchEyeY : kStandEyeY;
        const float crouch_ease = 1.0f - std::exp(-dt * 13.0f);
        snap_.player_eye_height = lerp_f(snap_.player_eye_height, target_eye_y, crouch_ease);
        if (std::fabs(snap_.player_eye_height - target_eye_y) < 0.0015f) {
            snap_.player_eye_height = target_eye_y;
        }
        snap_.player_pos.y = snap_.player_eye_height;

        const auto& fp = round_.floor_plan;
        const float crouch_t = clamp_val((kStandEyeY - snap_.player_eye_height) / (kStandEyeY - kCrouchEyeY), 0.0f, 1.0f);
        const bool in_mega_hall = ((snap_.exterior_venue_kind == ExteriorVenueKind::ComicCon ||
                                    snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit ||
                                    snap_.exterior_edition != ExteriorEdition::Classic) &&
                                   snap_.player_outside_restroom);
        const float walk_speed = in_mega_hall ? lerp_f(5.4f, 2.20f, crouch_t) : lerp_f(2.6f, 1.50f, crouch_t);
        const float sy = std::sin(snap_.player_yaw);
        const float cy = std::cos(snap_.player_yaw);
        const Vec3 fwd{sy, 0.0f, -cy};
        const Vec3 right{cy, 0.0f, sy};
        const Vec3 desired_pos = snap_.player_pos + (fwd * in.move_forward + right * in.move_strafe) * (walk_speed * dt);
        float target_floor_y = snap_.player_floor_y;
        snap_.player_pos = round_.exterior_venue.resolve_combined_walk_3d(
            fp, snap_.lobby_door_open, snap_.player_pos, desired_pos, snap_.player_floor_y, target_floor_y);
        const float elev_ease = 1.0f - std::exp(-dt * 24.0f);
        snap_.player_floor_y = lerp_f(snap_.player_floor_y, target_floor_y, elev_ease);
        if (std::fabs(snap_.player_floor_y - target_floor_y) < 0.002f) {
            snap_.player_floor_y = target_floor_y;
        }
        snap_.player_floor_level = (snap_.player_floor_y >= 10.2f) ? 4 :
                                   ((snap_.player_floor_y >= 6.4f) ? 3 :
                                   ((snap_.player_floor_y >= 2.6f) ? 2 : 1));
        snap_.player_pos.y = snap_.player_floor_y + snap_.player_eye_height;
        const Vec3 door_local = fp.door_pose.to_local(snap_.player_pos);
        snap_.player_outside_restroom = (door_local.z > 0.06f);
        // Trigger retro 90s School PA bell/announcement subtitle once when first stepping into the school hallway
        if (snap_.player_outside_restroom && !school_pa_banter_done_ &&
            snap_.exterior_venue_kind == ExteriorVenueKind::School90s && !snap_.post_aim_phase) {
            school_pa_banter_done_ = true;
            static constexpr const char* kPaKeys[3] = {
                "banter.school_pa.0", "banter.school_pa.1", "banter.school_pa.2"
            };
            emit_banter(kPaKeys[round_.exterior_venue.school_pa_variant % 3u], false);
        }

        // Automatic post-aiming exit when walking straight out through the open entrance door
        // (works across all 9 topologies for both washed & unwashed branches; never fires pre-aiming!)
        if (snap_.post_aim_phase && snap_.lobby_door_open && door_local.z > 0.65f) {
            enter_exit_door();
            return;
        }

        // Urban Circuit on-foot Exit 8 ramp check & live anomaly zone proximity
        if (snap_.exterior_venue_kind == ExteriorVenueKind::UrbanCircuit) {
            snap_.anomaly_zone_prox = compute_anomaly_zone_proximity(door_local, snap_.anomaly_level);
            if (door_local.z >= urban_layout::kExit8TriggerZ && std::fabs(door_local.x) <= 7.5f) {
                if (snap_.exit8_unlocked) {
                    trigger_dawn_ascension(&cues);
                    return;
                } else {
                    const Vec3 back_w = fp.door_pose.to_world({door_local.x, snap_.player_pos.y, urban_layout::kExit8TriggerZ - 1.0f});
                    snap_.player_pos.x = back_w.x;
                    snap_.player_pos.z = back_w.z;
                    emit_banter("banter.urban.exit8_locked", false);
                }
            }
        } else {
            snap_.anomaly_zone_prox = 0.0f;
        }

        // Update contextual diegetic raycast hover target
        update_lobby_raycast();

        // Quick [Space] replies to Succubus, Comic-Con Cosers, Cleaning Auntie, Nightclub Bunny Girl, OR School NPCs!
        if (pulse && snap_.succubus_reply_active) {
            (void)reply_to_succubus_guide(&cues);
            return;
        }
        if (pulse && snap_.coser_reply_active) {
            (void)reply_to_comic_con_coser(&cues);
            return;
        }
        if (pulse && snap_.school_npc_reply_active) {
            (void)reply_to_school_npc(&cues);
            return;
        }
        if (pulse && snap_.bunny_girl_reply_active) {
            (void)reply_to_bunny_girl(&cues);
            return;
        }
        if (pulse && snap_.auntie_reply_active) {
            (void)reply_to_cleaning_auntie(&cues);
            return;
        }

        // Right-click in Lobby drops currently held tissue cleanly
        if (secondary && snap_.held_tissue != HeldTissueState::None) {
            snap_.held_tissue = HeldTissueState::None;
            cues.tissue_grab = true;
            return;
        }

        // Diegetic lobby shortcuts
        if (in.clicked_mirror_settings) {
            toggle_mirror_settings();
            return;
        }
        if (in.clicked_hygiene_board) {
            toggle_hygiene_board();
            return;
        }
        if (in.clicked_vending) {
            toggle_vending_machine();
            return;
        }

        if (in.clicked_urinal_index >= 0 && in.clicked_urinal_index < static_cast<int8_t>(round_.urinal_count)) {
            if (!trigger_approach_urinal(static_cast<uint8_t>(in.clicked_urinal_index), in.rush_pressed)) {
                if (pending_out_of_order_cue_) {
                    cues.out_of_order_buzz = true;
                    pending_out_of_order_cue_ = false;
                }
            }
            return;
        }

        // Dual Piano Interaction Rule (strictly enforced!):
        //   - Direct Click on any individual white/black key -> strike that exact pitch & stay in Lobby free-play!
        //   - Direct Click on non-key piano body OR pressing E while aiming at ANY part of the piano -> open PianoRhythm!
        if (snap_.held_tissue == HeldTissueState::None) {
            if (primary_click && snap_.hovered_target == LobbyTarget::PianoKey && snap_.hovered_piano_key >= 0) {
                (void)strike_piano_key(snap_.hovered_piano_key, &cues);
                return;
            }
            if ((primary_click && snap_.hovered_target == LobbyTarget::PianoBody) ||
                (interact && (snap_.hovered_target == LobbyTarget::PianoKey || snap_.hovered_target == LobbyTarget::PianoBody))) {
                (void)open_piano_rhythm();
                return;
            }
        }

        // Contextual [E / Click] interact with hovered diegetic station OR stick held Dry/Wet tissue onto any surface!
        if (interact || primary_click) {
            if (snap_.held_tissue != HeldTissueState::None) {
                if (snap_.hovered_target == LobbyTarget::RaceCar) {
                (void)toggle_vehicle(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::CornerRestroom) {
                (void)interact_corner_restroom(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::UrbanClue && snap_.hovered_urban_clue >= 0) {
                (void)discover_urban_clue_by_index(static_cast<uint8_t>(snap_.hovered_urban_clue), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::SuccubusGuide) {
                (void)interact_succubus_guide(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::ComicConCoser && snap_.hovered_coser_slot >= 0) {
                    (void)interact_comic_con_coser(static_cast<uint8_t>(snap_.hovered_coser_slot), &cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::SchoolNpc && snap_.hovered_school_npc >= 0) {
                    (void)interact_school_npc(static_cast<SchoolNpcRole>(snap_.hovered_school_npc), &cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::BunnyGirlNpc) {
                    (void)interact_bunny_girl(&cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::CleaningAuntie) {
                    (void)interact_cleaning_auntie(&cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::ExteriorPickup && snap_.hovered_pickup_index >= 0) {
                    (void)collect_exterior_pickup(static_cast<uint8_t>(snap_.hovered_pickup_index), &cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::Sink) {
                    if (snap_.hold_it_stage == HoldItStage::WetPants || snap_.held_tissue == HeldTissueState::Dry) {
                        interact_sink(&cues);
                        return;
                    }
                    // Already holding Wet tissue: let player stick it onto the sink if they want!
                    (void)try_stick_held_tissue_along_view(&cues);
                    return;
                }
                if (snap_.hovered_target == LobbyTarget::TissueDispenser) {
                    interact_tissue_dispenser(&cues);
                    return;
                }
                if (try_stick_held_tissue_along_view(&cues)) {
                    return;
                }
            }

            if (snap_.hovered_target == LobbyTarget::RaceCar) {
                (void)toggle_vehicle(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::CornerRestroom) {
                (void)interact_corner_restroom(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::UrbanClue && snap_.hovered_urban_clue >= 0) {
                (void)discover_urban_clue_by_index(static_cast<uint8_t>(snap_.hovered_urban_clue), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::SuccubusGuide) {
                (void)interact_succubus_guide(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::ComicConCoser && snap_.hovered_coser_slot >= 0) {
                (void)interact_comic_con_coser(static_cast<uint8_t>(snap_.hovered_coser_slot), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::SchoolNpc && snap_.hovered_school_npc >= 0) {
                (void)interact_school_npc(static_cast<SchoolNpcRole>(snap_.hovered_school_npc), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::SchoolLocker && snap_.hovered_school_locker >= 0) {
                (void)interact_school_locker(static_cast<uint8_t>(snap_.hovered_school_locker), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::HandDryer) {
                (void)interact_hand_dryer(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::BunnyGirlNpc) {
                (void)interact_bunny_girl(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::ExteriorPickup && snap_.hovered_pickup_index >= 0) {
                (void)collect_exterior_pickup(static_cast<uint8_t>(snap_.hovered_pickup_index), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::CleaningAuntie) {
                (void)interact_cleaning_auntie(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::Sink) {
                interact_sink(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::TissueDispenser) {
                interact_tissue_dispenser(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::ExitDoor) {
                (void)interact_lobby_door(&cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::StallDoor && snap_.hovered_stall_index >= 0) {
                (void)interact_stall_door(static_cast<uint8_t>(snap_.hovered_stall_index), &cues);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::Toilet) {
                emit_banter((rng_.next_bounded(2u) == 0u) ? "banter.toilet_quip.0" : "banter.toilet_quip.1", true);
                return;
            }
            if (snap_.hovered_target == LobbyTarget::VendingMachine) {
                toggle_vending_machine();
                return;
            }
            if (snap_.hovered_target == LobbyTarget::Mirror) {
                toggle_mirror_settings();
                return;
            }
            if (snap_.hovered_target == LobbyTarget::HygieneBoard) {
                toggle_hygiene_board();
                return;
            }
            if (snap_.hovered_target == LobbyTarget::Urinal && snap_.hovered_urinal_index >= 0) {
                if (!trigger_approach_urinal(static_cast<uint8_t>(snap_.hovered_urinal_index), false)) {
                    if (pending_out_of_order_cue_) {
                        cues.out_of_order_buzz = true;
                        pending_out_of_order_cue_ = false;
                    }
                }
                return;
            }
        }

        if (in.rush_pressed) {
            if (snap_.post_aim_phase) {
                emit_banter("banter.post_aim_urinal.0", false);
                return;
            }
            if (snap_.hold_it_stage == HoldItStage::WetPants) {
                emit_banter("banter.wet_pants_urinal.0", true);
                return;
            }
            // Rush straight to hovered urinal if aiming at one, else nearest WORKING urinal in 3D XZ!
            uint8_t best = round_.safe_urinal_index;
            if (snap_.hovered_target == LobbyTarget::Urinal && snap_.hovered_urinal_index >= 0) {
                best = static_cast<uint8_t>(snap_.hovered_urinal_index);
            } else {
                float best_d = 999.0f;
                for (uint8_t i = 0; i < round_.urinal_count; ++i) {
                    if (round_.urinals[i].condition == UrinalCondition::OutOfOrder) continue;
                    const float d = distance(snap_.player_pos, fp.urinal_stand_pos(i, 0.34f, 1.62f));
                    if (d < best_d) { best_d = d; best = i; }
                }
            }
            if (!trigger_approach_urinal(best, true)) {
                if (pending_out_of_order_cue_) {
                    cues.out_of_order_buzz = true;
                    pending_out_of_order_cue_ = false;
                }
            }
            return;
        }

        // Entering trigger zone in front of ANY urinal on ANY rotated wall smoothly locks into Approach!
        if (!snap_.post_aim_phase) {
            int8_t trig_slot = -1;
            float best_d = 999.0f;
            const float half_trig_x = fp.ultra_dense_urinals ? 0.22f : 0.42f;
            for (uint8_t i = 0; i < round_.urinal_count; ++i) {
                const Vec3 lp = urinal_pose(i).to_local(snap_.player_pos);
                if (std::fabs(lp.x) <= half_trig_x && lp.z > -0.10f && lp.z < 0.36f) {
                    const float d = std::fabs(lp.x) + std::fabs(lp.z);
                    if (d < best_d) {
                        best_d = d;
                        trig_slot = static_cast<int8_t>(i);
                    }
                }
            }
            if (trig_slot >= 0) {
                const uint8_t nearest = static_cast<uint8_t>(trig_slot);
                if (snap_.hold_it_stage == HoldItStage::WetPants) {
                    if (out_of_order_cooldown_ <= 0.0f) {
                        (void)trigger_approach_urinal(nearest, false);
                    } else {
                        const Vec3 back = fp.urinal_stand_pos(nearest, 0.65f, 1.62f);
                        snap_.player_pos = fp.resolve_walk_position(snap_.player_pos, back);
                    }
                    return;
                }
                if (round_.urinals[nearest].condition == UrinalCondition::OutOfOrder) {
                    if (out_of_order_cooldown_ <= 0.0f) {
                        (void)trigger_approach_urinal(nearest, false);
                        cues.out_of_order_buzz = true;
                        pending_out_of_order_cue_ = false;
                    } else {
                        const Vec3 back = fp.urinal_stand_pos(nearest, 0.65f, 1.62f);
                        snap_.player_pos = fp.resolve_walk_position(snap_.player_pos, back);
                    }
                } else {
                    (void)trigger_approach_urinal(nearest, false);
                }
            }
        }
    }

    void step_approach(float dt, const SemanticInputFrame& in, bool pulse, AudioCueEvents& cues) {
        (void)pulse;
        step_dynamic_room_events(dt, cues);
        if (in.rush_pressed) {
            approach_rushing_ = true;
            snap_.approach_rushing = true;
        }
        // Smoothly stand back up if approaching a urinal from crouched Lobby exploration
        snap_.player_crouching = false;
        snap_.player_eye_height = lerp_f(snap_.player_eye_height, 1.62f, 1.0f - std::exp(-dt * 12.0f));
        advance_hold_it_tension(dt, 0.024f, cues);
        if (snap_.beat != GameBeat::Approach) return; // WetPants gracefully returns player to Lobby!

        const auto& fp = round_.floor_plan;
        const float speed = approach_rushing_ ? 4.8f : 2.2f;

        // If rushing back from the exterior venue, route cleanly through open doorway(s) first (never clip walls!)
        const Vec3 dl = fp.door_pose.to_local(snap_.player_pos);
        if (dl.z > -0.15f) {
            snap_.lobby_door_open = true;
            const float rush_mult = (round_.exterior_venue.is_mega_edition() ||
                                     round_.exterior_venue.kind == ExteriorVenueKind::ComicCon) ? 2.4f : 1.0f;
            Vec3 door_way = (dl.z > 0.35f)
                ? fp.door_pose.to_world({0.0f, 1.62f, 0.15f})
                : fp.door_pose.to_world({0.0f, 1.62f, -0.45f});
            if (round_.exterior_venue.kind == ExteriorVenueKind::School90s &&
                round_.exterior_venue.edition == ExteriorEdition::Classic && dl.z > 2.95f) {
                door_way = fp.door_pose.to_world({-2.75f, 1.62f, 2.45f});
            }
            const Vec3 d = door_way - snap_.player_pos;
            const float dd = length(d);
            if (dd > 0.05f) {
                const Vec3 step_v = normalize_safe(d) * std::fmin(dd, speed * rush_mult * dt);
                snap_.player_pos += step_v;
                snap_.player_floor_y = std::fmax(0.0f, snap_.player_pos.y - snap_.player_eye_height);
                snap_.player_outside_restroom = (fp.door_pose.to_local(snap_.player_pos).z > 0.06f);
                const float wyaw = std::atan2(d.x, -d.z);
                float dyaw = wyaw - snap_.player_yaw;
                while (dyaw >  kPi) dyaw -= kTwoPi;
                while (dyaw < -kPi) dyaw += kTwoPi;
                snap_.player_yaw += dyaw * clamp_val(dt * 8.0f, 0.0f, 1.0f);
                return;
            }
        }
        snap_.player_floor_y = 0.0f;
        snap_.player_floor_level = 1;
        snap_.player_outside_restroom = false;

        const Vec3 target = fp.urinal_stand_pos(snap_.selected_urinal, 0.28f, 1.62f);
        const float target_yaw = fp.urinal_look_yaw(snap_.selected_urinal);
        const Vec3 delta = target - snap_.player_pos;
        const float dist = length(delta);

        if (dist <= speed * dt + 0.05f) {
            snap_.player_pos = target;
            snap_.player_yaw = target_yaw;
            snap_.player_pitch = -0.35f;
            begin_aiming();
        } else {
            snap_.player_pos += normalize_safe(delta) * (speed * dt);
            // Shortest angular interpolation toward rotated urinal facing yaw!
            float dyaw = target_yaw - snap_.player_yaw;
            while (dyaw >  kPi) dyaw -= kTwoPi;
            while (dyaw < -kPi) dyaw += kTwoPi;
            snap_.player_yaw += dyaw * clamp_val(dt * 7.0f, 0.0f, 1.0f);
            snap_.player_pitch = lerp_f(snap_.player_pitch, -0.32f, clamp_val(dt * 7.0f, 0.0f, 1.0f));
        }
    }

    void begin_aiming() {
        const auto& slot = round_.urinals[snap_.selected_urinal];
        snap_.active_anomalies = round_.global_anomalies | slot.local_anomalies;
        discover_round_anomalies_in_codex(slot.local_anomaly_ids);

        effective_drink_ = effective_drink();
        const DrinkDef& drink = effective_drink_;
        const FeelProfile& feel = active_feel();
        wild_split_timer_ = snap_.ext_wild_split_queued ? 4.5f : 0.0f;
        snap_.player_outside_restroom = false;
        snap_.bunny_girl_reply_active = false;
        snap_.bunny_girl_reply_timer = 0.0f;

        // Populate v0.1.4/v0.1.5 Urinal Style, Porcelain Size, Condition & Interactive Basin Prop state
        snap_.active_urinal_style = slot.style;
        snap_.active_porcelain_size = slot.porcelain_size;
        snap_.active_urinal_condition = slot.condition;
        snap_.active_mount_y_offset = slot.mount_y_offset;
        snap_.clogged_water_level = (slot.condition == UrinalCondition::CloggedOverflow)
            ? clamp_val(slot.clogged_init_level, 0.40f, 0.78f) : 0.0f;
        snap_.active_basin_props = slot.basin_props;
        snap_.open_door_exposed_now = false;
        snap_.gay_prompt_active = false;
        snap_.gay_prompt_timer = 0.0f;
        clogged_spill_timer_ = 0.0f;
        clogged_overflow_banter_done_ = false;

        // Low-probability crowded/occupied stall "Are you Gay?" comedy prompt
        const bool crowded_stall = slot.has_neighbor_left || slot.has_neighbor_right;
        gay_prompt_eligible_ = crowded_stall && rng_.next_bool(0.28f);
        gay_prompt_shown_ = false;
        gay_prompt_trigger_sec_ = gay_prompt_eligible_ ? rng_.next_range_f(2.0f, 4.2f) : -1.0f;

        active_sdf_ = make_styled_urinal_sdf(
            cfg_.urinal_sdf, static_cast<uint8_t>(slot.style), slot.mount_y_offset,
            snap_.clogged_water_level, static_cast<uint8_t>(slot.porcelain_size));

        snap_.pen_x = slot.pen_init_x;
        snap_.pen_z = active_sdf_.water_pit_center.z;
        snap_.pen_yaw = slot.pen_init_yaw;
        snap_.pen_spin_vel = 0.0f;
        snap_.pen_interacted = false;
        pen_vel_x_ = 0.0f;
        pen_clack_cooldown_ = 0.0f;

        snap_.ice_remaining = has_basin_prop(slot.basin_props, BasinPropBit::IceCubes) ? 1.0f : 0.0f;
        snap_.ice_melted_completely = false;
        ice_hiss_cooldown_ = 0.0f;
        ice_start_banter_done_ = false;
        snap_.sticker_flash = 0.0f;
        snap_.sticker_interacted = false;
        snap_.cake_interacted = false;
        clogged_banter_stage_ = 0;

        fluid_.reset(active_sdf_, drink, feel, snap_.active_anomalies, snap_.hold_it_tension,
                     round_.seed ^ (static_cast<uint64_t>(snap_.selected_urinal) << 8U));

        const float est_dur = fluid_.tuning().base_duration_sec * drink.duration_scale;
        est_aim_duration_ = est_dur;
        masking_.schedule_for_run(
            rng_, est_dur,
            has_anomaly(snap_.active_anomalies, AnomalyBit::SquareDanceDryer),
            has_anomaly(snap_.active_anomalies, AnomalyBit::RunawayFlushSensor),
            has_anomaly(snap_.active_anomalies, AnomalyBit::FirehoseNeighbor));

        // Activate Restroom Speaker Music & Gesture Rhythm Track if rolling FromStart
        speaker_sudden_fired_ = false;
        if (round_.speaker_music_mode == SpeakerMusicMode::FromStart) {
            snap_.speaker_music_active = true;
            gesture_track_.activate(rng_, 0.0f, est_dur, round_.speaker_track_id);
        } else {
            snap_.speaker_music_active = false;
            gesture_track_.reset();
        }
        snap_.gesture_combo = 0;
        snap_.gesture_verdict = RhythmVerdict::None;
        snap_.gesture_verdict_timer = 0.0f;
        snap_.gesture_prompt_count = static_cast<uint8_t>(
            gesture_track_.collect_visible(0.0f, snap_.gesture_prompts));

        // Schedule 1 comedic Sneeze Telegraph well before Final Drop window
        sneeze_scheduled_sec_ = rng_.next_range_f(6.5f, std::fmax(8.0f, est_dur * 0.58f));
        sneeze_triggered_ = false;
        sneeze_kick_rad_ = 0.0f;

        snap_.beat = GameBeat::Aiming;
        snap_.aim_yaw = 0.0f;
        snap_.aim_pitch = -0.20f;
        snap_.split_yaw_offset = 0.0f;
        snap_.lateral_slip_x = 0.0f;
        snap_.stance_z_offset = 0.0f;
        snap_.light_level = 1.0f;
        snap_.sound_light_dark = false;
        sound_light_timer_ = 4.2f;
        aim_elapsed_sec_ = 0.0f;
        breath_sec_ = feel.breath_hold_max_sec;
        boss_qte_done_count_ = 0;
        side_eye_cooldown_ = 4.5f;
        snap_.auntie_reply_active = false;
        snap_.auntie_reply_timer = 0.0f;

        if (!row_modifier_banter_done_) {
            if (round_.floor_plan.ultra_dense_urinals) {
                row_modifier_banter_done_ = emit_banter("banter.ultra_dense.0", false);
            } else if (round_.floor_plan.divider_state == DividerState::None) {
                row_modifier_banter_done_ = emit_banter("banter.no_dividers.0", false);
            } else if (round_.floor_plan.divider_state == DividerState::Broken) {
                row_modifier_banter_done_ = emit_banter("banter.broken_dividers.0", false);
            }
        }
    }

    void step_aiming(float dt, const SemanticInputFrame& in, bool pulse, bool first_substep, AudioCueEvents& cues) {
        aim_elapsed_sec_ += dt;
        step_dynamic_room_events(dt, cues);
        const FeelProfile& feel = active_feel();
        const DrinkDef& drink = effective_drink_;
        const auto& slot = round_.urinals[snap_.selected_urinal];
        if (wild_split_timer_ > 0.0f) {
            wild_split_timer_ = std::fmax(0.0f, wild_split_timer_ - dt);
        }

        // 1. Primary aim + Desktop stance lean + Breath Hold
        if (first_substep) {
            snap_.aim_yaw = clamp_val(snap_.aim_yaw + in.aim_delta_yaw, -0.78f, 0.78f);
            snap_.aim_pitch = clamp_val(snap_.aim_pitch + in.aim_delta_pitch, -1.12f, 0.42f);
        }
        // Strictly separated secondary stream axis (Q/E on Desktop, 2nd finger on Touch)
        snap_.split_yaw_offset = clamp_val(snap_.split_yaw_offset + in.split_steer_axis * dt * 1.15f, -0.45f, 0.45f);

        if (feel.allow_stance_lean) {
            snap_.stance_z_offset = clamp_val(snap_.stance_z_offset + in.stance_lean_axis * dt * 0.45f, -0.12f, 0.28f);
        } else {
            snap_.stance_z_offset = 0.0f;
        }

        const bool holding_breath = in.hold_breath && breath_sec_ > 0.05f;
        if (holding_breath) {
            breath_sec_ = std::fmax(0.0f, breath_sec_ - dt);
        } else {
            breath_sec_ = std::fmin(feel.breath_hold_max_sec, breath_sec_ + dt * 0.45f);
        }
        snap_.breath_remaining = breath_sec_ / std::fmax(0.1f, feel.breath_hold_max_sec);

        // 2. Wet Fresh Tiles anomaly OR MoppingAuntie freshly-mopped floor (low friction lateral drift; counter via A/D)
        const bool wet_anomaly = has_anomaly(snap_.active_anomalies, AnomalyBit::WetFreshTiles);
        if (wet_anomaly || snap_.auntie_active) {
            const float amp = wet_anomaly ? 0.42f : 0.30f;
            const float drift_force = amp * std::sin(aim_elapsed_sec_ * 1.1f + 0.7f);
            const float counter_force = in.slip_counter_axis * 1.05f;
            slip_velocity_x_ += (drift_force + counter_force) * dt;
            slip_velocity_x_ *= (1.0f - (0.35f + feel.slip_auto_damping * 1.4f) * dt);
            snap_.lateral_slip_x = clamp_val(snap_.lateral_slip_x + slip_velocity_x_ * dt, -0.28f, 0.28f);
        } else {
            snap_.lateral_slip_x = lerp_f(snap_.lateral_slip_x, 0.0f, clamp_val(dt * 4.0f, 0.0f, 1.0f));
        }

        // 2b. Crowded/Occupied Urinal "Are you Gay?" -> [Space] Yes prompt (never overlaps Boss QTE, Sneeze, or Lights Out!)
        bool pulse_consumed = false;
        if (gay_prompt_eligible_ && !gay_prompt_shown_ && aim_elapsed_sec_ >= gay_prompt_trigger_sec_ &&
            !snap_.boss_qte_active && !snap_.sneeze_telegraphing && !snap_.sound_light_dark && fluid_.tau_remaining() > 0.20f) {
            gay_prompt_shown_ = true;
            snap_.gay_prompt_active = true;
            snap_.gay_prompt_timer = 5.0f;
        }
        if (snap_.gay_prompt_active) {
            snap_.gay_prompt_timer -= dt;
            if (pulse) {
                snap_.gay_prompt_active = false;
                pulse_consumed = true;
                if (rng_.next_bool(0.60f)) {
                    trigger_wedding_ending(cues);
                    return;
                } else {
                    score_float_ += 100.0;
                    snap_.score = static_cast<int64_t>(score_float_);
                    emit_banter("banter.gay_shrug.0", true);
                }
            } else if (snap_.gay_prompt_timer <= 0.0f) {
                snap_.gay_prompt_active = false;
            }
        }
        const bool eff_pulse = pulse && !pulse_consumed;

        // 3. Faulty Sound-Sensor Light anomaly (blacks out; Space/tap coughs for 3s light, or blind-fire for extra mult)
        if (has_anomaly(snap_.active_anomalies, AnomalyBit::FaultySoundLight)) {
            sound_light_timer_ -= dt;
            if (eff_pulse && !snap_.boss_qte_active) {
                sound_light_timer_ = 3.0f;
                cues.cough_triggered = true;
            }
            snap_.sound_light_dark = (sound_light_timer_ <= 0.0f);
            snap_.light_level = snap_.sound_light_dark ? 0.10f : 1.0f;
        } else {
            snap_.sound_light_dark = false;
            snap_.light_level = 1.0f;
        }

        // 4. Sneeze Telegraph (1.2s countdown, NEVER overlaps Final Drop when tau < 0.14)
        sneeze_kick_rad_ *= std::exp(-dt * 7.5f);
        if (!sneeze_triggered_ && sneeze_scheduled_sec_ > 0.0f && fluid_.tau_remaining() > 0.14f) {
            const float until = sneeze_scheduled_sec_ - aim_elapsed_sec_;
            if (until <= 1.2f && until > 0.0f) {
                if (!snap_.sneeze_telegraphing) cues.sneeze_telegraph_started = true;
                snap_.sneeze_telegraphing = true;
                snap_.sneeze_countdown = until;
            } else if (until <= 0.0f) {
                snap_.sneeze_telegraphing = false;
                snap_.sneeze_countdown = 0.0f;
                sneeze_triggered_ = true;
                sneeze_kick_rad_ = 0.44f; // Huge upward recoil — pros pre-flick downward!
                snap_.screen_shake = std::fmax(snap_.screen_shake, 0.65f);
                cues.sneeze_fired = true;
            }
        } else {
            snap_.sneeze_telegraphing = false;
        }

        // 5. Chatty Boss Neighbor anomaly (2 harmless small-talk QTEs + deadpan banter)
        if (fly_banter_cooldown_ > 0.0f) {
            fly_banter_cooldown_ = std::fmax(0.0f, fly_banter_cooldown_ - dt);
        }
        if (has_anomaly(snap_.active_anomalies, AnomalyBit::ChattyBossNeighbor)) {
            if (!snap_.boss_qte_active && boss_qte_done_count_ < 2) {
                const float trigger_t = (boss_qte_done_count_ == 0) ? 5.2f : 12.6f;
                if (aim_elapsed_sec_ >= trigger_t) {
                    snap_.boss_qte_active = true;
                    snap_.boss_qte_timer = 2.0f;
                    emit_banter((boss_qte_done_count_ == 0) ? "banter.boss.0" : "banter.boss.1", true);
                }
            }
            if (snap_.boss_qte_active) {
                snap_.boss_qte_timer -= dt;
                if (eff_pulse) {
                    snap_.boss_qte_active = false;
                    ++boss_qte_done_count_;
                    score_float_ += 180.0;
                    cues.qte_success = true;
                    emit_banter("banter.boss.2", false);
                } else if (snap_.boss_qte_timer <= 0.0f) {
                    snap_.boss_qte_active = false;
                    ++boss_qte_done_count_;
                    snap_.embarrassment += 18.0f;
                    cues.qte_fail = true;
                }
            }
        }

        // 6. Side-Eye Peeker anomaly (must keep yaw centered near grout line while warned!)
        if (has_anomaly(snap_.active_anomalies, AnomalyBit::SideEyePeeker)) {
            side_eye_cooldown_ -= dt;
            if (!snap_.side_eye_active && side_eye_cooldown_ <= 0.0f) {
                snap_.side_eye_active = true;
                snap_.side_eye_timer = 2.1f;
                emit_banter((rng_.next_bounded(2u) == 0u) ? "banter.peeker.0" : "banter.peeker.1", true);
            }
            if (snap_.side_eye_active) {
                snap_.side_eye_timer -= dt;
                if (std::fabs(snap_.aim_yaw) > 0.30f) {
                    snap_.embarrassment += dt * 32.0f; // Critical awkward eye-contact cringe!
                }
                if (snap_.side_eye_timer <= 0.0f) {
                    snap_.side_eye_active = false;
                    side_eye_cooldown_ = 6.2f;
                }
            }
        }

        // 7. Firehose Neighbor lateral splash pressure zone (forces angled aim away from neighbor)
        if (has_anomaly(snap_.active_anomalies, AnomalyBit::FirehoseNeighbor)) {
            const float danger_side = slot.has_neighbor_left ? -0.14f : 0.14f;
            const bool near_danger = (danger_side < 0.0f && snap_.aim_yaw < -0.22f) ||
                                     (danger_side > 0.0f && snap_.aim_yaw > 0.22f);
            if (near_danger) {
                snap_.embarrassment += dt * 11.0f;
            }
            if (firehose_banter_count_ < 2 && (aim_elapsed_sec_ >= 3.0f || near_danger)) {
                const char* key = (firehose_banter_count_ == 0) ? "banter.firehose.0" : "banter.firehose.1";
                if (emit_banter(key, false)) {
                    ++firehose_banter_count_;
                }
            }
        }

        // 7b. Random Restroom Speaker Music Sudden Mid-Aiming Surprise Event!
        if (round_.speaker_music_mode == SpeakerMusicMode::SuddenMidAim &&
            !speaker_sudden_fired_ &&
            aim_elapsed_sec_ >= round_.speaker_sudden_trigger_sec &&
            fluid_.tau_remaining() > 0.28f) {
            speaker_sudden_fired_ = true;
            snap_.speaker_music_active = true;
            gesture_track_.activate(rng_, aim_elapsed_sec_, est_aim_duration_, round_.speaker_track_id);
            cues.speaker_music_kicked_in = true;
            emit_banter("banter.speaker_sudden.0", true);
        }

        // 8. Step Fixed-Timestep Fluid Physics & Style/Condition-Modulated Acoustics
        auto mq = masking_.evaluate(aim_elapsed_sec_);
        if (snap_.speaker_music_active) {
            // Loud PA speaker blasts upbeat music -> grants natural acoustic masking so players can whip the stream!
            mq.strength = 1.0f;
            mq.phase = MaskingPhase::Active;
            mq.source = MaskingSource::SpeakerMusic;
        }
        AcousticParams eff_acoustics = acoustic_params_;
        if (slot.style == UrinalStyle::StainlessSteel) {
            eff_acoustics.k_mat_silent_side *= 1.32f;
            eff_acoustics.k_mat_rim_lip *= 1.25f;
        } else if (slot.style == UrinalStyle::VintageTrough) {
            eff_acoustics.k_mat_water_pit *= 1.18f;
            eff_acoustics.k_mat_silent_side *= 1.12f;
        }
        if (slot.condition == UrinalCondition::CloggedOverflow) {
            eff_acoustics.k_mat_water_pit *= (1.0f + snap_.clogged_water_level * 1.55f);
        }

        FluidStepInput fin{};
        fin.aim_yaw = snap_.aim_yaw;
        fin.aim_pitch = snap_.aim_pitch;
        fin.split_yaw_offset = snap_.split_yaw_offset;
        fin.pressure_mod = in.pressure_throttle;
        fin.stance_z_offset = snap_.stance_z_offset;
        fin.lateral_x_offset = snap_.lateral_slip_x;
        fin.sneeze_pitch_kick = sneeze_kick_rad_;
        fin.holding_breath = holding_breath;
        fin.firing = true;
        fin.force_split_stream = (wild_split_timer_ > 0.0f);

        const FluidStepOutput fout = fluid_.step(fin, eff_acoustics, mq);
        snap_.tau_remaining = fout.tau_remaining;
        snap_.acoustics = fout.combined_acoustics;

        // 8b. CloggedOverflow dynamic water rise + SDF synchronization
        const auto& p_hit_pre = fluid_.primary_chain().impact;
        const auto& s_hit_pre = fluid_.secondary_chain().impact;
        if (slot.condition == UrinalCondition::CloggedOverflow) {
            const bool hitting_basin =
                (p_hit_pre.hit && p_hit_pre.zone != HitZone::FloorOut && p_hit_pre.zone != HitZone::RimLip) ||
                (s_hit_pre.hit && s_hit_pre.zone != HitZone::FloorOut && s_hit_pre.zone != HitZone::RimLip);
            if (hitting_basin) {
                const float flow_norm = clamp_val(fout.pressure / std::fmax(0.5f, fluid_.tuning().p_max), 0.35f, 1.60f);
                const float drain = (in.pressure_throttle < 0.72f) ? 0.018f : 0.004f;
                snap_.clogged_water_level = clamp_val(
                    snap_.clogged_water_level + (0.048f * flow_norm - drain) * dt, 0.22f, 1.0f);
            } else {
                snap_.clogged_water_level = clamp_val(snap_.clogged_water_level - 0.012f * dt, 0.22f, 1.0f);
            }
            active_sdf_ = make_styled_urinal_sdf(
                cfg_.urinal_sdf, static_cast<uint8_t>(slot.style), slot.mount_y_offset,
                snap_.clogged_water_level, static_cast<uint8_t>(slot.porcelain_size));
            fluid_.set_urinal_sdf(active_sdf_);

            if (snap_.clogged_water_level > 0.72f) {
                snap_.embarrassment += dt * 14.0f * ((snap_.clogged_water_level - 0.72f) / 0.28f);
            }
            // Automatic floor wet-splat spillover when brimming water crests near overflow (>= 0.90)
            if (snap_.clogged_water_level >= 0.90f && hitting_basin) {
                clogged_spill_timer_ += dt;
                if (clogged_spill_timer_ >= 0.36f) {
                    clogged_spill_timer_ = 0.0f;
                    const Vec3 spill_pt{
                        rng_.next_range_f(-0.14f, 0.14f),
                        0.004f,
                        rng_.next_range_f(-0.08f, 0.10f)
                    };
                    fluid_.record_external_splat(spill_pt, {0.0f, 1.0f, 0.0f}, 0.068f, 0.88f);
                    snap_.embarrassment += 4.5f;
                    if (!clogged_overflow_banter_done_) {
                        if (emit_banter("banter.clogged_overflow.0", true)) clogged_overflow_banter_done_ = true;
                    }
                }
            }
            if (clogged_banter_stage_ == 0 && snap_.clogged_water_level >= 0.56f) {
                if (emit_banter("banter.clogged.0", false)) clogged_banter_stage_ = 1;
            } else if (clogged_banter_stage_ < 2 && snap_.clogged_water_level >= 0.84f) {
                if (emit_banter("banter.clogged.1", true)) clogged_banter_stage_ = 2;
            }
        }

        // 8b2. OpenDoorPassersby exposure window (throttling down <= 0.72 or holding breath shields you!)
        if (slot.exposed_to_open_door && snap_.passerby_in_doorway) {
            const bool stealth_shielded = (in.pressure_throttle <= 0.72f) || holding_breath;
            if (!stealth_shielded) {
                snap_.open_door_exposed_now = true;
                snap_.embarrassment += dt * 26.0f;
                if (!open_door_banter_done_) {
                    if (emit_banter("banter.open_door.0", true)) open_door_banter_done_ = true;
                }
            } else {
                snap_.open_door_exposed_now = false;
            }
        } else {
            snap_.open_door_exposed_now = false;
        }

        // 8c. Interactive Basin Props (Ballpoint Pen, Melting Ice Cubes, Cheeky Sticker, Deodorizer Cake)
        if (pen_clack_cooldown_ > 0.0f) pen_clack_cooldown_ = std::fmax(0.0f, pen_clack_cooldown_ - dt);
        if (ice_hiss_cooldown_ > 0.0f) ice_hiss_cooldown_ = std::fmax(0.0f, ice_hiss_cooldown_ - dt);
        if (snap_.sticker_flash > 0.0f) snap_.sticker_flash = std::fmax(0.0f, snap_.sticker_flash - dt * 2.4f);

        auto test_stream_hit_near = [&](Vec3 target, float radius, Vec3& out_hit) noexcept -> bool {
            if (p_hit_pre.hit && distance(p_hit_pre.point, target) <= radius) {
                out_hit = p_hit_pre.point;
                return true;
            }
            if (s_hit_pre.hit && distance(s_hit_pre.point, target) <= radius) {
                out_hit = s_hit_pre.point;
                return true;
            }
            return false;
        };

        if (has_basin_prop(slot.basin_props, BasinPropBit::BallpointPen)) {
            float max_x = 0.11f;
            if (slot.style == UrinalStyle::VintageTrough) max_x = 0.26f;
            else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Compact) max_x = 0.072f;
            else if (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Oversized) max_x = 0.165f;
            snap_.pen_yaw += snap_.pen_spin_vel * dt;
            snap_.pen_spin_vel *= std::exp(-dt * 2.8f);
            snap_.pen_x += pen_vel_x_ * dt;
            if (snap_.pen_x < -max_x || snap_.pen_x > max_x) {
                snap_.pen_x = clamp_val(snap_.pen_x, -max_x, max_x);
                pen_vel_x_ *= -0.45f;
            }
            pen_vel_x_ *= std::exp(-dt * 4.5f);

            const Vec3 pen_pos{snap_.pen_x, active_sdf_.water_pit_y + 0.015f, snap_.pen_z};
            const float pen_r = (slot.style == UrinalStyle::VintageTrough) ? 0.125f : 0.105f;
            Vec3 hit_pt{};
            if (test_stream_hit_near(pen_pos, pen_r, hit_pt)) {
                const float dx = hit_pt.x - snap_.pen_x;
                const float dir_s = (dx >= 0.0f) ? 1.0f : -1.0f;
                snap_.pen_spin_vel = clamp_val(snap_.pen_spin_vel + dir_s * 18.0f * dt * 8.0f, -15.0f, 15.0f);
                pen_vel_x_ = clamp_val(pen_vel_x_ - dir_s * 0.42f * dt * 10.0f, -0.55f, 0.55f);

                if (!snap_.pen_interacted) {
                    snap_.pen_interacted = true;
                    const auto* pdef = cfg_.find_prop("ballpoint_pen");
                    score_float_ += static_cast<double>(pdef ? pdef->score_bonus : 150);
                    style_.on_prop_bonus(pdef ? pdef->style_bonus : 8.0f, "style.pen_spin");
                    cues.prop_pen_clack = true;
                    pen_clack_cooldown_ = 0.65f;
                    emit_banter((rng_.next_bounded(2u) == 0u) ? "banter.pen.0" : "banter.pen.1", false);
                } else {
                    score_float_ += 45.0 * dt;
                    if (pen_clack_cooldown_ <= 0.0f) {
                        cues.prop_pen_clack = true;
                        pen_clack_cooldown_ = 0.85f;
                    }
                }
            }
        }

        if (has_basin_prop(slot.basin_props, BasinPropBit::IceCubes) && snap_.ice_remaining > 0.0f) {
            Vec3 hit_pt{};
            if (test_stream_hit_near(active_sdf_.water_pit_center, 0.145f, hit_pt)) {
                const float melt_rate = 0.28f * clamp_val(fout.pressure / 3.2f, 0.55f, 1.65f);
                snap_.ice_remaining = std::fmax(0.0f, snap_.ice_remaining - melt_rate * dt);
                if (ice_hiss_cooldown_ <= 0.0f) {
                    cues.ice_hiss = true;
                    ice_hiss_cooldown_ = 0.36f;
                }
                if (!ice_start_banter_done_ && snap_.ice_remaining <= 0.78f) {
                    ice_start_banter_done_ = true;
                    emit_banter("banter.ice.0", false);
                }
                if (snap_.ice_remaining <= 0.02f && !snap_.ice_melted_completely) {
                    snap_.ice_remaining = 0.0f;
                    snap_.ice_melted_completely = true;
                    const auto* pdef = cfg_.find_prop("ice_cubes");
                    score_float_ += static_cast<double>(pdef ? pdef->score_bonus : 180);
                    style_.on_prop_bonus(pdef ? pdef->style_bonus : 9.0f, "style.ice_melt");
                    emit_banter("banter.ice.1", false);
                }
            }
        }

        if (has_basin_prop(slot.basin_props, BasinPropBit::UrinalSticker)) {
            const float sticker_x = (slot.style == UrinalStyle::StandardPorcelain && slot.porcelain_size == PorcelainSizeVariant::Compact)
                ? 0.058f : 0.088f;
            const Vec3 sticker_pos{
                slot.sticker_side_sign * sticker_x,
                active_sdf_.fly_center.y + 0.11f,
                active_sdf_.back_wall_z + 0.044f
            };
            Vec3 hit_pt{};
            if (test_stream_hit_near(sticker_pos, 0.072f, hit_pt)) {
                snap_.sticker_flash = 1.0f;
                if (!snap_.sticker_interacted) {
                    snap_.sticker_interacted = true;
                    const auto* pdef = cfg_.find_prop("urinal_sticker");
                    score_float_ += static_cast<double>(pdef ? pdef->score_bonus : 120);
                    style_.on_prop_bonus(pdef ? pdef->style_bonus : 6.0f, "style.sticker_hit");
                    emit_banter((slot.sticker_side_sign > 0.0f) ? "banter.sticker.0" : "banter.sticker.1", false);
                }
            }
        }

        if (has_basin_prop(slot.basin_props, BasinPropBit::UrinalCake) && !snap_.cake_interacted) {
            const Vec3 cake_pos{
                (slot.pen_init_x >= 0.0f ? -0.055f : 0.055f),
                active_sdf_.water_pit_y + 0.012f,
                active_sdf_.water_pit_center.z - 0.02f
            };
            Vec3 hit_pt{};
            if (test_stream_hit_near(cake_pos, 0.085f, hit_pt)) {
                snap_.cake_interacted = true;
                const auto* pdef = cfg_.find_prop("urinal_cake");
                score_float_ += static_cast<double>(pdef ? pdef->score_bonus : 60);
                style_.on_prop_bonus(pdef ? pdef->style_bonus : 3.0f, nullptr);
                emit_banter("banter.cake.0", false);
            }
        }

        // 8d. Stream-Gesture Rhythm Track evaluation (← ↑ ↓ → V ∧ O) while PA Speaker Music plays!
        if (snap_.speaker_music_active && gesture_track_.active()) {
            const float gdx = first_substep ? in.aim_delta_yaw : 0.0f;
            const float gdy = first_substep ? in.aim_delta_pitch : 0.0f;
            const auto gr = gesture_track_.tick(dt, aim_elapsed_sec_, gdx, gdy);
            if (gr.hit) {
                const bool perf = (gr.verdict == RhythmVerdict::Perfect);
                const float rmult = clamp_val(snap_.ext_rhythm_combo_mult, 1.0f, 1.65f);
                score_float_ += (perf ? 320.0 : 180.0) * static_cast<double>(rmult);
                style_.on_prop_bonus((perf ? 10.0f : 6.0f) * rmult, perf ? "style.gesture_perfect" : "style.gesture_great");
                if (perf) cues.gesture_hit_perfect = true;
                else cues.gesture_hit_great = true;
                snap_.screen_shake = std::fmax(snap_.screen_shake, perf ? 0.16f : 0.09f);
            } else if (gr.missed) {
                // Missing a prompt never hard-fails the round — just a light off-beat wobble!
                snap_.screen_shake = std::fmax(snap_.screen_shake, 0.08f);
                cues.gesture_miss = true;
            }
            snap_.gesture_combo = gesture_track_.combo();
            snap_.gesture_verdict = gesture_track_.verdict();
            snap_.gesture_verdict_timer = gesture_track_.verdict_timer();
            snap_.gesture_prompt_count = static_cast<uint8_t>(
                gesture_track_.collect_visible(aim_elapsed_sec_, snap_.gesture_prompts));
        } else {
            snap_.gesture_prompt_count = 0u;
            snap_.gesture_verdict_timer = 0.0f;
        }

        // 9. Evaluate Scoring, Style Meter, Drink Passives & Embarrassment
        const auto& p_hit = fluid_.primary_chain().impact;
        const auto& s_hit = fluid_.secondary_chain().impact;
        const float silent_max_deg = feel.silent_incidence_max_deg + drink.silent_angle_bonus_deg;

        const bool primary_silent = (p_hit.hit && p_hit.zone == HitZone::SilentSide && p_hit.incidence_deg <= silent_max_deg);
        const bool primary_fly = (p_hit.hit && p_hit.zone == HitZone::TargetFly);
        const bool primary_bonus = (p_hit.hit && p_hit.zone == HitZone::BonusRing && mq.phase == MaskingPhase::Active);
        const bool primary_floor = (p_hit.hit && p_hit.zone == HitZone::FloorOut);

        const bool split_on = has_anomaly(snap_.active_anomalies, AnomalyBit::MorningSplitStream) || (wild_split_timer_ > 0.0f);
        const bool secondary_clean = split_on && s_hit.hit &&
            ((s_hit.zone == HitZone::SilentSide && s_hit.incidence_deg <= silent_max_deg + 4.0f) ||
             s_hit.zone == HitZone::TargetFly || s_hit.zone == HitZone::BonusRing);
        const bool secondary_floor = split_on && s_hit.hit && s_hit.zone == HitZone::FloorOut;

        // Awakened Fly Sticker banter when the darting fly dodges near the impact point
        if (has_anomaly(snap_.active_anomalies, AnomalyBit::AwakenedFlySticker) &&
            fly_banter_cooldown_ <= 0.0f && p_hit.hit && !primary_fly) {
            const float fly_dist = distance(p_hit.point, fout.fly_position);
            if (fly_dist < 0.12f) {
                const char* fkey = (rng_.next_bounded(2u) == 0u) ? "banter.fly.0" : "banter.fly.1";
                if (emit_banter(fkey, false)) {
                    fly_banter_cooldown_ = 7.5f;
                }
            }
        }

        // Energy Drink: hitting fly triggers 0.4s micro bullet-time
        if (primary_fly && drink.fly_bullet_time_sec > 0.0f && bullet_time_timer_ <= 0.0f) {
            bullet_time_timer_ = drink.fly_bullet_time_sec;
            cues.fly_bullet_time_ping = true;
        }

        // Sparkling Soda: Fizz Chain burst on bonus ring
        const bool fizz_chain = primary_bonus && (drink.fizz_chain_bonus > 0.0f);
        if (fizz_chain && (static_cast<uint32_t>(aim_elapsed_sec_ * 120.0f) % 24u == 0u)) {
            cues.fizz_pop = true;
        }

        style_.tick(
            dt,
            primary_silent,
            primary_bonus,
            split_on && (primary_silent || primary_fly || primary_bonus) && secondary_clean,
            snap_.sound_light_dark && primary_silent,
            primary_fly,
            primary_floor || secondary_floor,
            fizz_chain);

        snap_.style_rank = style_.rank();
        snap_.style_gauge = style_.gauge();
        snap_.latest_combo_key = style_.latest_combo_key();
        snap_.combo_event_seq = style_.combo_event_seq();

        // Multipliers: Hold-It Tension bonus + Distance sniper bonus + Slot/Anomalies + Drink + Style + Blind-Fire
        const float tension_mult = 1.0f + snap_.hold_it_tension * 0.50f;
        const float sniper_mult = 1.0f + std::fmax(0.0f, snap_.stance_z_offset) * 1.45f;
        const float blind_mult = (snap_.sound_light_dark && primary_silent) ? 1.35f : 1.0f;
        const float ceiling_mult = snap_.ceiling_urinal_spotted ? 1.25f : 1.0f;
        const float total_mult = slot.combined_multiplier * drink.score_multiplier *
                                 tension_mult * sniper_mult * blind_mult * ceiling_mult * style_.rank_multiplier();

        if (primary_bonus) {
            const float fizz = fizz_chain ? drink.fizz_chain_bonus : 1.0f;
            score_float_ += 420.0 * static_cast<double>(total_mult * fizz) * dt;
            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.14f);
        } else if (primary_fly) {
            const float fly_mult = has_anomaly(snap_.active_anomalies, AnomalyBit::AwakenedFlySticker) ? 2.1f : 1.4f;
            score_float_ += 340.0 * static_cast<double>(total_mult * fly_mult) * dt;
        } else if (primary_silent) {
            score_float_ += 210.0 * static_cast<double>(total_mult) * dt;
        } else if (p_hit.hit && p_hit.zone == HitZone::SilentSide) {
            score_float_ += 110.0 * static_cast<double>(total_mult) * dt;
        }

        // Embarrassment rises from exposed dB (>58 dB) or floor splatter (amplified when zero privacy dividers + neighbor!)
        const float no_div_mult = (round_.floor_plan.divider_state == DividerState::None &&
                                   (slot.has_neighbor_left || slot.has_neighbor_right))
            ? 1.28f : 1.0f;
        if (fout.combined_acoustics.penalized_db > 58.0f) {
            const float excess = (fout.combined_acoustics.penalized_db - 58.0f) / 30.0f;
            snap_.embarrassment += dt * (5.0f + excess * 18.0f) * no_div_mult;
        } else {
            snap_.embarrassment = std::fmax(0.0f, snap_.embarrassment - dt * 1.8f);
        }
        if (primary_floor || secondary_floor) {
            snap_.embarrassment += dt * (snap_.auntie_active ? 48.0f : 24.0f);
            if (snap_.auntie_active && auntie_banter_cooldown_ <= 2.5f) {
                if (emit_banter("banter.auntie.1", true)) {
                    auntie_banter_cooldown_ = 6.0f;
                }
            }
        }
        if (p_hit.hit && p_hit.zone == HitZone::RimLip) {
            snap_.embarrassment += dt * 9.0f;
        }
        snap_.score = static_cast<int64_t>(score_float_);

        // Record exhibition card samples (~10 Hz, capped cleanly at 256 samples)
        if ((static_cast<uint32_t>(aim_elapsed_sec_ * 120.0f) % 12u == 0u) && card_dots_.size() < 256u) {
            if (p_hit.hit) {
                const float nx = clamp_val((p_hit.point.x + 0.25f) / 0.50f, 0.0f, 1.0f);
                const float ny = clamp_val(1.0f - (p_hit.point.y - 0.35f) / 0.80f, 0.0f, 1.0f);
                card_dots_.push_back(CardTrajectoryDot{nx, ny, p_hit.zone, mq.phase == MaskingPhase::Active});
            }
            card_db_wave_.push_back(CardDecibelSample{
                fout.combined_acoustics.raw_db, fout.combined_acoustics.penalized_db, mq.phase == MaskingPhase::Active});
        }

        // Check social cringe wipeout
        if (snap_.embarrassment >= 100.0f) {
            trigger_cringe(cues);
            return;
        }

        // Smooth handoff to 1:1 Synced Final Drop Metaphysics once tau < 0.03
        if (fout.entered_final_drop) {
            snap_.beat = GameBeat::FinalDrop;
            snap_.sneeze_telegraphing = false;
            snap_.gesture_prompt_count = 0u;
            final_drop_hidden_sec_ = rng_.next_range_f(0.45f, 1.25f);
            final_drop_elapsed_ = 0.0f;
            final_drop_shakes_ = 0;
            snap_.final_drop_target_sec = final_drop_hidden_sec_;
            snap_.final_drop_ring_phase = 0.0f;
            snap_.final_drop_verdict = FinalDropVerdict::Pending;
            snap_.final_drop_verdict_timer = 0.0f;
            snap_.final_drop_jolt = 0.0f;
        }
    }

    void step_final_drop(float dt, bool pulse, AudioCueEvents& cues) {
        // Hold briefly (~0.52s) to display unmistakable PERFECT / SHOE SLAP verdict before returning free-walk control!
        if (snap_.final_drop_verdict != FinalDropVerdict::Pending) {
            snap_.final_drop_verdict_timer = std::fmax(0.0f, snap_.final_drop_verdict_timer - dt);
            if (snap_.final_drop_verdict_timer <= 0.0f) {
                enter_post_aim_roam();
            }
            return;
        }

        final_drop_elapsed_ += dt;
        // 1:1 truthful sync: outer shrinking yellow ring touches fixed green ring at exact phase == 1.0!
        snap_.final_drop_ring_phase = clamp_val(
            final_drop_elapsed_ / std::fmax(0.15f, final_drop_hidden_sec_), 0.0f, 1.35f);

        if (pulse) {
            ++final_drop_shakes_;
            cues.final_drop_shake = true;
            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.24f);
            snap_.final_drop_jolt = 1.0f;

            const bool in_perfect_window =
                (final_drop_elapsed_ >= final_drop_hidden_sec_ - 0.16f) &&
                (final_drop_elapsed_ <= final_drop_hidden_sec_ + 0.22f);
            if (in_perfect_window) {
                score_float_ += 450.0;
                style_.on_final_drop(true);
                cues.final_drop_perfect_ding = true;
                snap_.final_drop_verdict = FinalDropVerdict::Perfect;
                snap_.final_drop_verdict_timer = 0.52f;
            } else {
                // Too early or too late -> playful red SHOE SLAP! (-80, never ruins the run!)
                score_float_ = std::fmax(0.0, score_float_ - 80.0);
                style_.on_final_drop(false);
                cues.final_drop_shoe_slap = true;
                snap_.screen_shake = std::fmax(snap_.screen_shake, 0.42f);
                snap_.final_drop_verdict = FinalDropVerdict::ShoeSlap;
                snap_.final_drop_verdict_timer = 0.52f;
            }
            snap_.score = static_cast<int64_t>(score_float_);
            snap_.style_rank = style_.rank();
            snap_.style_gauge = style_.gauge();
            return;
        }

        // Missed completely past the late grace window -> playful SHOE SLAP verdict!
        if (final_drop_elapsed_ >= final_drop_hidden_sec_ + 0.36f) {
            score_float_ = std::fmax(0.0, score_float_ - 80.0);
            style_.on_final_drop(false);
            cues.final_drop_shoe_slap = true;
            snap_.screen_shake = std::fmax(snap_.screen_shake, 0.36f);
            snap_.final_drop_verdict = FinalDropVerdict::ShoeSlap;
            snap_.final_drop_verdict_timer = 0.52f;
            snap_.score = static_cast<int64_t>(score_float_);
            snap_.style_rank = style_.rank();
            snap_.style_gauge = style_.gauge();
        }
    }

    // Player-Driven Free-Walk Post-Aiming Roam (NO forced auto-teleport to sink or door!)
    void enter_post_aim_roam() {
        snap_.beat = GameBeat::Lobby;
        snap_.post_aim_phase = true;
        snap_.hands_washed = false;
        snap_.hold_it_tension = 0.0f;
        snap_.hold_it_stage = HoldItStage::Climbing;
        snap_.tremble_remaining_sec = 0.0f;
        snap_.sound_light_dark = false;
        snap_.light_level = 1.0f;
        snap_.sneeze_telegraphing = false;
        snap_.boss_qte_active = false;
        snap_.side_eye_active = false;
        snap_.gay_prompt_active = false;
        snap_.open_door_exposed_now = false;
        snap_.gesture_prompt_count = 0u;
        snap_.acoustics = AcousticSample{};
        // Return first-person control standing cleanly right in front of the urinal just used!
        const auto& fp = round_.floor_plan;
        snap_.player_pos = fp.resolve_walk_position(
            fp.urinal_stand_pos(snap_.selected_urinal, 0.68f, 1.62f),
            fp.urinal_stand_pos(snap_.selected_urinal, 0.68f, 1.62f));
        snap_.player_yaw = fp.urinal_look_yaw(snap_.selected_urinal);
        snap_.player_pitch = -0.10f;
        emit_banter("banter.post_aim_freewalk.0", true);
    }

    void enter_exit_faucet() {
        snap_.beat = GameBeat::ExitFaucet;
        exit_timer_ = 0.0f;
        exit_faucet_waves_ = 0;
        snap_.exit_progress = 0.0f;
    }

    // Voluntary Interactive Sensor Faucet Wash -> awards Hygiene Bonus & returns player to free-walk Lobby!
    void step_exit_faucet(float dt, bool pulse, AudioCueEvents& cues) {
        const float max_time = has_anomaly(snap_.active_anomalies, AnomalyBit::WatermelonWasher) ? 2.2f : 2.8f;
        exit_timer_ += dt;
        if (pulse) {
            ++exit_faucet_waves_;
            cues.faucet_burst = true;
        }
        snap_.exit_progress = clamp_val(
            std::fmax(static_cast<float>(exit_faucet_waves_) / 2.0f, exit_timer_ / max_time), 0.0f, 1.0f);
        if (exit_faucet_waves_ >= 2 || exit_timer_ >= max_time) {
            const bool active_wash = (exit_faucet_waves_ >= 1);
            score_float_ += active_wash ? 250.0 : 120.0;
            snap_.score = static_cast<int64_t>(score_float_);
            style_.on_exit_bonus(active_wash ? 6.0f : 3.0f);
            snap_.style_rank = style_.rank();
            snap_.style_gauge = style_.gauge();
            snap_.hands_washed = true;
            snap_.beat = GameBeat::Lobby;
            snap_.post_aim_phase = true;
            const auto& fp = round_.floor_plan;
            const Vec3 sink_ret = fp.sink_pose.to_world({0.0f, 1.62f, 1.05f});
            snap_.player_pos = fp.resolve_walk_position(sink_ret, sink_ret);
            snap_.player_yaw = -(fp.sink_pose.yaw + kPi); // Look away from sink into the room!
            snap_.player_pitch = -0.04f;
            emit_banter("banter.washed_hands.0", true);
        }
    }

    void enter_exit_stealth_wash() {
        snap_.beat = GameBeat::ExitStealthWash;
        exit_timer_ = 0.0f;
        exit_stealth_water_ = 0.0f;
        snap_.exit_progress = 0.0f;
    }

    // Beat 4b: Phantom Handwash Stealth (wet fingertips while passerby looks away)
    void step_exit_stealth_wash(float dt, bool pulse, AudioCueEvents& cues) {
        exit_timer_ += dt;
        snap_.stealth_passerby_looking = (std::fmod(exit_timer_, 1.4f) > 0.85f);
        if (pulse) {
            if (!snap_.stealth_passerby_looking) {
                exit_stealth_water_ += 0.55f;
                cues.faucet_burst = true;
            } else {
                snap_.embarrassment = clamp_val(snap_.embarrassment + 10.0f, 0.0f, 99.0f);
                cues.qte_fail = true;
            }
        }
        snap_.exit_progress = clamp_val(exit_stealth_water_, 0.0f, 1.0f);
        if (exit_stealth_water_ >= 1.0f) {
            score_float_ += 150.0;
            style_.on_exit_bonus(4.0f);
            enter_exit_door();
        } else if (exit_timer_ >= 2.8f) {
            enter_exit_door();
        }
    }

    void enter_exit_door() {
        snap_.beat = GameBeat::ExitDoor;
        exit_timer_ = 0.0f;
        snap_.exit_progress = 0.0f;
    }

    // Beat 4c: Push/Pull Door Sign Check (bonk deducts small elegance score)
    void step_exit_door(float dt, bool pulse, bool secondary, AudioCueEvents& cues) {
        exit_timer_ += dt;
        snap_.exit_progress = clamp_val(exit_timer_ / 2.6f, 0.0f, 1.0f);
        if (pulse || secondary) {
            const bool chose_push = pulse;
            if (chose_push == round_.door_is_push) {
                score_float_ += 200.0;
                style_.on_exit_bonus(5.0f);
                cues.door_clean_open = true;
            } else {
                score_float_ = std::fmax(0.0, score_float_ - 75.0);
                style_.on_exit_bonus(-5.0f);
                snap_.screen_shake = 0.45f;
                cues.door_bonk = true;
            }
            finish_round_to_exhibition();
            return;
        }
        if (exit_timer_ >= 2.6f) {
            cues.door_clean_open = true;
            finish_round_to_exhibition();
        }
    }

    void sync_piano_rhythm_snapshot() noexcept {
        snap_.piano_song_index = piano_rhythm_.song_index();
        snap_.piano_rhythm_combo = piano_rhythm_.combo();
        snap_.piano_rhythm_max_combo = piano_rhythm_.max_combo();
        snap_.piano_rhythm_score = piano_rhythm_.score();
        snap_.piano_coins_earned_round = piano_coins_this_round_;
        snap_.piano_rhythm_finished = piano_rhythm_.finished();
        snap_.piano_rhythm_verdict = piano_rhythm_.verdict();
        snap_.piano_rhythm_verdict_timer = piano_rhythm_.verdict_timer();
        snap_.piano_lane_flash = piano_rhythm_.lane_flash();
        snap_.piano_visible_note_count = static_cast<uint8_t>(
            piano_rhythm_.collect_visible_notes(snap_.piano_visible_notes));
    }

    void step_piano_rhythm(float dt, const SemanticInputFrame& in, bool first_substep, AudioCueEvents& cues) {
        step_dynamic_room_events(dt, cues);
        std::array<bool, 4> lanes{false, false, false, false};
        if (first_substep) {
            for (std::size_t i = 0; i < 4u; ++i) {
                lanes[i] = in.piano_lane_pressed[i] || pending_piano_lane_[i];
                pending_piano_lane_[i] = false;
            }
        }
        const auto res = piano_rhythm_.step(dt, lanes);
        if (res.hit_midi >= static_cast<uint8_t>(kPianoMidiMin) &&
            res.hit_midi <= static_cast<uint8_t>(kPianoMidiMax)) {
            cues.piano_note_midi = res.hit_midi;
            cues.piano_note_velocity = res.hit ? 118u : 74u;
            const int kidx = static_cast<int>(res.hit_midi) - kPianoMidiMin;
            piano_key_press_[static_cast<std::size_t>(kidx)] = 1.0f;
            snap_.last_piano_midi = res.hit_midi;
            snap_.last_piano_freq = piano_midi_to_freq(res.hit_midi);
        }
        if (res.missed) {
            cues.piano_rhythm_miss = true;
        }
        if (res.coins_awarded > 0) {
            piano_coins_this_round_ += res.coins_awarded;
            save_.dignity_coins += res.coins_awarded;
        }
        if (res.milestone_banter_key) {
            emit_banter(res.milestone_banter_key, true);
        }
        sync_piano_rhythm_snapshot();
    }

    void finish_round_to_exhibition() {
        // Voluntary Wash vs Unwashed-Hands Escape Comedy Branch!
        if (snap_.hands_washed) {
            score_float_ += 200.0;
            snap_.clean_wash_exit = true;
            snap_.unwashed_escape = false;
        } else {
            snap_.clean_wash_exit = false;
            snap_.unwashed_escape = true;
            emit_banter("banter.unwashed_escape.0", true);
        }

        snap_.score = static_cast<int64_t>(score_float_);
        snap_.style_rank = style_.rank();
        snap_.style_gauge = style_.gauge();
        snap_.beat = GameBeat::ExhibitionSummary;

        // Update save data & earn Dignity Coins
        ++save_.total_rounds_completed;
        if (round_.round_index > save_.best_streak) save_.best_streak = round_.round_index;
        const int32_t coins_earned = std::max<int32_t>(10, static_cast<int32_t>(snap_.score / 250));
        save_.dignity_coins += coins_earned;

        if (last_input_mode_ == InputMode::Touch) {
            if (snap_.score > save_.best_score_touch) save_.best_score_touch = snap_.score;
        } else {
            if (snap_.score > save_.best_score_desktop) save_.best_score_desktop = snap_.score;
        }

        // Render Contemporary Fluid Art Exhibition Card on CPU
        last_art_meta_ = style_.generate_art_meta(round_.seed, round_.round_index);
        ExhibitionCardInput cin{};
        cin.seed = round_.seed;
        cin.round_index = round_.round_index;
        cin.score = snap_.score;
        cin.rank = snap_.style_rank;
        cin.fair_tag = active_feel().fair_tag;
        cin.drink_id = current_drink_id_;
        cin.sponsored_stamp = snap_.rescue_used_this_run;
        cin.daily_toilet = daily_challenge_;
        cin.unwashed_escape = snap_.unwashed_escape;
        cin.clean_wash_exit = snap_.clean_wash_exit;
        cin.stream_color = current_drink().stream_color_rgba;
        cin.art_meta = last_art_meta_;
        cin.dots = card_dots_;
        cin.db_wave = card_db_wave_;
        last_card_ = render_exhibition_card_cpu(cin);
        card_ready_ = true;
    }

    void trigger_wedding_ending(AudioCueEvents& cues) {
        (void)cues;
        snap_.beat = GameBeat::WeddingEnding;
        snap_.gay_prompt_active = false;
        snap_.sneeze_telegraphing = false;
        snap_.boss_qte_active = false;
        snap_.side_eye_active = false;
        snap_.open_door_exposed_now = false;
        snap_.acoustics = AcousticSample{};
        snap_.wedding_elapsed_sec = 0.0f;
        snap_.wedding_in_chapel = false;
        snap_.wedding_funeral_gag = rng_.next_bool(0.50f);
        snap_.wedding_music = WeddingMusicState::Off;
        snap_.wedding_oops_caption = false;
        wedding_oops_fired_ = false;
        score_float_ += 1000.0;
        snap_.score = static_cast<int64_t>(score_float_);
        save_.unlock_achievement("secret_wedding_restroom_romance");
    }

    void step_wedding_ending(float dt, bool pulse, AudioCueEvents& cues) {
        snap_.wedding_elapsed_sec += dt;
        // Phase 0 (0.0..2.8s): Hand-holding walk out the restroom door
        // Phase 1 (>= 2.8s): Low-poly Wedding Chapel with 50/50 Funeral-to-Wedding March gag!
        if (snap_.wedding_elapsed_sec >= 2.8f) {
            snap_.wedding_in_chapel = true;
            if (!snap_.wedding_funeral_gag) {
                snap_.wedding_music = WeddingMusicState::WeddingMarch;
            } else {
                const float ct = snap_.wedding_elapsed_sec - 2.8f;
                if (ct < 2.8f) {
                    snap_.wedding_music = WeddingMusicState::FuneralMarch;
                } else if (ct < 3.6f) {
                    snap_.wedding_music = WeddingMusicState::OopsPause;
                    snap_.wedding_oops_caption = true;
                    if (!wedding_oops_fired_) {
                        wedding_oops_fired_ = true;
                        cues.wedding_organ_oops = true;
                    }
                } else {
                    snap_.wedding_music = WeddingMusicState::WeddingMarch;
                }
            }
        }
        if (pulse && snap_.wedding_elapsed_sec >= 3.2f) {
            advance_to_next_round();
        }
    }

    void trigger_sink_cover_up_ending(AudioCueEvents& cues) {
        pre_cringe_beat_ = GameBeat::Lobby;
        snap_.beat = GameBeat::CringeEnding;
        snap_.cringe_type = CringeEndingType::SinkCoverUp;
        snap_.sink_wetting_flash = 0.85f;
        snap_.held_tissue = HeldTissueState::None;
        cringe_lock_timer_ = 0.0f;
        snap_.rescue_button_ready = false;
        cues.faucet_burst = true;
        cues.cringe_triggered = true;
        save_.last_wipeout_ghost = GhostMark{true, snap_.wet_pants_puddle_pos.x, snap_.wet_pants_puddle_pos.z, round_.round_index};
    }

    void trigger_cringe(AudioCueEvents& cues) {
        pre_cringe_beat_ = snap_.beat;
        snap_.beat = GameBeat::CringeEnding;
        snap_.cringe_type = static_cast<CringeEndingType>(rng_.next_bounded(4u));
        cringe_lock_timer_ = 0.0f;
        snap_.rescue_button_ready = false;
        cues.cringe_triggered = true;

        // Record predecessor ghost chalk mark for next round!
        save_.last_wipeout_ghost = GhostMark{true, snap_.player_pos.x, snap_.player_pos.z, round_.round_index};
    }

    bool emit_banter(const char* loc_key, bool priority) noexcept {
        if (!loc_key || loc_key[0] == '\0') return false;
        if (!priority && banter_cooldown_sec_ > 0.0f) return false;
        snap_.banter_loc_key = loc_key;
        ++snap_.banter_event_seq;
        banter_cooldown_sec_ = 3.6f;
        return true;
    }

    void step_dawn_ascension(float dt, const SemanticInputFrame& in, bool pulse, bool primary_click,
                             bool interact, bool first_substep, AudioCueEvents& cues) {
        snap_.dawn_mix = 1.0f;
        snap_.dawn_elapsed_sec += dt;
        snap_.anomaly_zone_prox = 0.0f;
        snap_.car_radio_static = false;

        // Gentle free-look over the golden sunrise ocean (no panic, no tremor, no hold-it!)
        if (first_substep) {
            const float look_sens = (in.mode == InputMode::Desktop)
                ? clamp_val(save_.settings.mouse_sensitivity, 0.25f, 2.50f)
                : 1.0f;
            snap_.player_yaw = clamp_val(snap_.player_yaw + in.look_delta_x * 0.0020f * look_sens, -1.05f, 1.05f);
            snap_.player_pitch = clamp_val(snap_.player_pitch + in.look_delta_y * 0.0020f * look_sens, -0.45f, 0.55f);
        }

        // Warm peaceful farewell monologue progression from Lilith
        if (snap_.dawn_farewell_line == 0u && snap_.dawn_elapsed_sec >= 3.2f) {
            snap_.dawn_farewell_line = 1u;
            emit_banter("banter.dawn.farewell.1", true);
        }

        if (!snap_.dawn_parabola_active) {
            if ((pulse || primary_click || interact) && snap_.dawn_elapsed_sec >= 0.15f) {
                snap_.dawn_parabola_active = true;
                snap_.dawn_parabola_progress = 0.0f;
                cues.ascension_chime = true;
                emit_banter("banter.dawn.parabola_launch", true);
            }
        } else {
            snap_.dawn_parabola_progress = clamp_val(snap_.dawn_parabola_progress + dt * 0.22f, 0.0f, 1.0f);
            if (snap_.dawn_parabola_progress >= 0.85f && !snap_.dawn_epilogue_ready) {
                snap_.dawn_epilogue_ready = true;
                save_.dawn_ascension_completed = true;
                save_.unlock_achievement("exit8_dawn_ascension");
                save_.dignity_coins += 100;
                emit_banter("banter.dawn.epilogue", true);
            }
            if (snap_.dawn_epilogue_ready && (pulse || interact) && snap_.dawn_parabola_progress >= 0.99f) {
                snap_.dawn_mix = 0.0f;
                advance_to_next_round();
            }
        }
    }

    void sync_vehicle_snapshot() noexcept {
        const auto& fp = round_.floor_plan;
        snap_.car_present = car_.present;
        if (car_.present) {
            snap_.car_world_pos = fp.door_pose.to_world(car_.local_pos);
            snap_.car_world_yaw = fp.door_pose.yaw + car_.yaw;
            snap_.car_speed = car_.speed;
            snap_.car_steer_angle = car_.steer_angle;
            snap_.car_wheel_spin = car_.wheel_spin;
            snap_.car_body_roll = car_.body_roll;
            snap_.car_body_pitch = car_.body_pitch;
            snap_.car_drift_intensity = car_.drift_intensity;
            snap_.car_rpm_norm = car_.rpm_norm;
            snap_.car_braking = car_.braking;
            snap_.car_headlights = car_.headlights_on;
        } else {
            snap_.car_speed = 0.0f;
            snap_.car_drift_intensity = 0.0f;
            snap_.car_rpm_norm = 0.0f;
            snap_.car_braking = false;
        }
    }

    void sync_npr2d_snapshot() noexcept {
        snap_.npr_2d_mix = (snap_.dawn_mix >= 0.05f) ? 0.0f : clamp_val(npr2d_.current_mix, 0.0f, 1.0f);
        snap_.npr_2d_round_active = npr2d_.round_2d_active;
        snap_.npr_2d_slip_active = npr2d_.slip_active;
        snap_.npr_2d_override = npr2d_override_;
    }

    void refresh_sin_haunts(bool reset_greetings = false) noexcept {
        snap_.haunt_override = haunt_override_;
        if (reset_greetings) {
            snap_.sin_ghost_greeted.fill(false);
        }
        snap_.sin_ghost_present.fill(false);
        snap_.active_sin_ghost_count = 0u;
        snap_.succubus_present = false;

        if (snap_.beat == GameBeat::DawnAscension ||
            snap_.dawn_mix >= 0.05f ||
            snap_.exterior_venue_kind != ExteriorVenueKind::UrbanCircuit ||
            haunt_override_ == HauntOverrideMode::ForceNone) {
            return;
        }

        const auto& fp = round_.floor_plan;
        // Resolve canonical world positions for all 7 Seven Deadly Sins Ghost Girls
        for (std::size_t i = 0; i < kUrbanClueCount; ++i) {
            Vec3 loc = urban_layout::kSinHauntSpots[i].local_pos;
            float yaw = urban_layout::kSinHauntSpots[i].yaw;
            if (i == static_cast<std::size_t>(UrbanSinKind::Lust)) {
                const std::size_t spot_idx = snap_.exit8_unlocked
                    ? 2u
                    : static_cast<std::size_t>((round_.round_index > 0u ? (round_.round_index - 1u) : 0u) %
                                               urban_layout::kSuccubusSpots.size());
                loc = urban_layout::kSuccubusSpots[spot_idx].local_pos;
                yaw = urban_layout::kSuccubusSpots[spot_idx].yaw;
            }
            snap_.sin_ghost_pos[i] = fp.door_pose.to_world(loc);
            if (!snap_.sin_ghost_greeted[i]) {
                snap_.sin_ghost_yaw[i] = fp.door_pose.yaw + yaw;
            }
        }

        if (haunt_override_ == HauntOverrideMode::ForceAll) {
            snap_.sin_ghost_present.fill(true);
            snap_.active_sin_ghost_count = static_cast<uint8_t>(kUrbanClueCount);
        } else {
            // Pure comedy baseline: zero ghost girls spawn below anomaly_level 0.25!
            if (snap_.anomaly_level < 0.25f) return;

            const bool slip_2d_boost = (npr2d_.slip_active && !npr2d_.slip_is_3d_flicker);
            const bool round_2d_boost = npr2d_.round_2d_active;
            int target_count = 0;
            if (snap_.anomaly_level >= 0.80f) {
                target_count = static_cast<int>(kUrbanClueCount); // All 7 haunting simultaneously at peak!
            } else if (snap_.anomaly_level >= 0.60f) {
                target_count = 4 + (round_2d_boost ? 1 : 0) + (slip_2d_boost ? 2 : 0);
            } else if (snap_.anomaly_level >= 0.45f) {
                target_count = 2 + (round_2d_boost ? 1 : 0) + (slip_2d_boost ? 1 : 0);
            } else if (snap_.anomaly_level >= 0.35f) {
                target_count = 1 + (round_2d_boost ? 1 : 0) + (slip_2d_boost ? 1 : 0);
            } else if (slip_2d_boost) {
                target_count = 1;
            }
            target_count = clamp_val(target_count, 0, static_cast<int>(kUrbanClueCount));
            if (target_count <= 0) return;

            // Deterministic round-seeded shuffle of the 7 sins (prioritizing Lust once anomaly_level >= 0.45!)
            std::array<std::size_t, kUrbanClueCount> order = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
            Pcg32 hrng(splitmix64(round_.seed ^ (static_cast<uint64_t>(round_.round_index) * 0x517CC1B727220A95ULL) ^ 0x777514ULL),
                       0x605717ULL);
            for (std::size_t i = kUrbanClueCount - 1u; i > 0u; --i) {
                const std::size_t j = static_cast<std::size_t>(hrng.next_u32() % static_cast<uint32_t>(i + 1u));
                std::swap(order[i], order[j]);
            }
            if (snap_.anomaly_level >= 0.45f) {
                for (std::size_t i = 0; i < kUrbanClueCount; ++i) {
                    if (order[i] == static_cast<std::size_t>(UrbanSinKind::Lust)) {
                        std::swap(order[0], order[i]);
                        break;
                    }
                }
            }
            for (int k = 0; k < target_count; ++k) {
                snap_.sin_ghost_present[order[static_cast<std::size_t>(k)]] = true;
            }
            snap_.active_sin_ghost_count = static_cast<uint8_t>(target_count);
        }

        // Sync legacy Lust (Lilith) interaction hooks 1:1 with sin slot 6
        constexpr std::size_t kLustIdx = static_cast<std::size_t>(UrbanSinKind::Lust);
        snap_.succubus_present = snap_.sin_ghost_present[kLustIdx];
        if (snap_.succubus_present) {
            snap_.succubus_pos = snap_.sin_ghost_pos[kLustIdx];
            snap_.succubus_yaw = snap_.sin_ghost_yaw[kLustIdx];
        }
    }

    void refresh_anomaly_state(bool roll_round_2d = false) noexcept {
        const float nat = compute_natural_anomaly_level(save_);
        snap_.anomaly_level = (debug_anomaly_override_ >= 0.0f) ? debug_anomaly_override_ : nat;
        snap_.anomaly_stage = anomaly_stage_from_level(snap_.anomaly_level);
        snap_.urban_clues_found_count = static_cast<uint8_t>(std::min<std::size_t>(save_.discovered_urban_clue_ids.size(), kUrbanClueCount));
        snap_.exit8_unlocked = (snap_.urban_clues_found_count >= kUrbanClueCount);
        if (roll_round_2d) {
            npr2d_.reset_for_round(round_.seed, round_.round_index, snap_.anomaly_level, npr2d_override_);
        } else {
            npr2d_.on_anomaly_level_changed(round_.seed, round_.round_index, snap_.anomaly_level, npr2d_override_);
        }
        sync_npr2d_snapshot();
        if (snap_.beat != GameBeat::DawnAscension) {
            snap_.dawn_mix = 0.0f;
            refresh_sin_haunts(roll_round_2d);
        }
    }

    void sync_exterior_venue_snapshot() noexcept {
        const auto& fp = round_.floor_plan;
        const auto& ev = round_.exterior_venue;
        snap_.exterior_venue_kind = ev.kind;
        snap_.exterior_edition = ev.edition;
        snap_.exterior_floor_count = ev.mega_floor_count;
        snap_.exterior_rooms_per_wing = ev.mega_rooms_per_wing;
        snap_.exterior_accent_palette = ev.mega_accent_palette;
        snap_.player_floor_y = 0.0f;
        snap_.player_floor_level = 1;
        snap_.player_outside_restroom = (fp.door_pose.to_local(snap_.player_pos).z > 0.06f);
        snap_.hovered_pickup_index = -1;
        snap_.ext_duration_bonus = 0.0f;
        snap_.ext_score_mult_bonus = 0.0f;
        snap_.ext_recoil_scatter_bonus = 0.0f;
        snap_.ext_oscillation_bonus = 0.0f;
        snap_.ext_rhythm_combo_mult = 1.0f;
        snap_.ext_has_tint_override = false;
        snap_.ext_wild_split_queued = false;
        snap_.ext_wild_drinks_count = 0u;
        snap_.ext_hold_items_count = 0u;
        snap_.hold_it_pause_remaining = 0.0f;
        snap_.hold_it_rate_scale = 1.0f;
        snap_.last_pickup_name_key = "";
        snap_.bunny_girl_present = ev.has_bunny_girl;
        snap_.bunny_server_variant = ev.bunny_variant;
        snap_.bunny_face_style = ev.bunny_face_style;
        snap_.bunny_ear_pose = ev.bunny_ear_pose;
        snap_.bunny_girl_pos = ev.has_bunny_girl ? fp.door_pose.to_world(ev.bunny_girl_local_pos) : Vec3{};
        snap_.bunny_girl_yaw = fp.door_pose.yaw + ev.bunny_girl_default_yaw;
        snap_.bunny_girl_talking = false;
        snap_.bunny_girl_reply_active = false;
        snap_.bunny_girl_reply_timer = 0.0f;
        snap_.bunny_girl_drink_claimed = false;

        // Sync 90s School randomized atmosphere & interactive campus NPCs
        snap_.school_mood = ev.school_mood;
        snap_.school_chalkboard = ev.school_chalkboard;
        snap_.school_motto_variant = ev.school_motto_variant;
        snap_.school_hallway_flavor = ev.school_hallway_flavor;
        snap_.school_keeper_variant = ev.school_keeper_variant;
        snap_.hovered_school_npc = -1;
        snap_.school_keeper_present = ev.school_has_keeper;
        snap_.school_keeper_pos = ev.school_has_keeper ? fp.door_pose.to_world(ev.school_keeper_local_pos) : Vec3{};
        snap_.school_keeper_yaw = fp.door_pose.yaw + ev.school_keeper_default_yaw;
        snap_.school_keeper_gift_claimed = false;
        snap_.school_dean_present = ev.school_has_dean;
        snap_.school_dean_at_window = ev.school_dean_at_window;
        snap_.school_dean_pos = ev.school_has_dean ? fp.door_pose.to_world(ev.school_dean_local_pos) : Vec3{};
        snap_.school_dean_yaw = fp.door_pose.yaw + ev.school_dean_default_yaw;
        snap_.school_classmate_present = ev.school_has_classmate;
        snap_.school_classmate_desk = ev.school_classmate_desk;
        snap_.school_classmate_pos = ev.school_has_classmate ? fp.door_pose.to_world(ev.school_classmate_local_pos) : Vec3{};
        snap_.school_classmate_yaw = fp.door_pose.yaw + ev.school_classmate_default_yaw;
        snap_.school_classmate_helped = false;
        snap_.school_npc_reply_active = false;
        snap_.school_npc_reply_timer = 0.0f;
        school_npc_replied_this_round_ = false;
        school_pa_banter_done_ = false;
        snap_.hovered_school_locker = -1;
        snap_.school_locker_jam_wiggle = 0.0f;
        snap_.school_locker_jam_idx = -1;
        for (std::size_t li = 0; li < ExteriorVenueSpec::kSchoolLockerCount; ++li) {
            const auto& lk = ev.school_lockers[li];
            snap_.school_locker_open[li] = lk.is_open;
            snap_.school_locker_jammed[li] = lk.jammed;
            snap_.school_locker_looted[li] = lk.looted;
            snap_.school_locker_content[li] = static_cast<uint8_t>(lk.content);
        }

        // Sync v0.1.15.0 Mega Comic-Con CoserSlots
        snap_.hovered_coser_slot = -1;
        snap_.coser_count = ev.coser_slot_count;
        snap_.coser_reply_active = false;
        snap_.coser_reply_timer = 0.0f;
        snap_.coser_reply_slot = -1;
        coser_replied_this_round_ = false;
        coser_talking_timer_.fill(0.0f);
        coser_talk_count_.fill(0u);
        for (std::size_t ci = 0; ci < ExteriorVenueSpec::kMaxCoserSlots; ++ci) {
            if (ci < ev.coser_slot_count) {
                const auto& cs = ev.coser_slots[ci];
                snap_.coser_pos[ci] = fp.door_pose.to_world(cs.local_pos);
                snap_.coser_yaw[ci] = fp.door_pose.yaw + cs.default_yaw;
            } else {
                snap_.coser_pos[ci] = {};
                snap_.coser_yaw[ci] = 0.0f;
            }
            snap_.coser_talking[ci] = false;
            snap_.coser_drink_claimed[ci] = false;
        }

        // Sync Urban Circuit Drivable Arcade Race Car, Anomaly Progression & Succubus Guide
        snap_.in_vehicle = false;
        snap_.car_radio_static = false;
        snap_.car_radio_key = "";
        snap_.hovered_urban_clue = -1;
        snap_.succubus_talking = false;
        snap_.succubus_reply_active = false;
        snap_.succubus_reply_timer = 0.0f;
        succubus_talking_timer_ = 0.0f;
        radio_timer_ = 0.0f;
        if (ev.kind == ExteriorVenueKind::UrbanCircuit) {
            car_.reset_to_spawn();
        } else {
            car_.present = false;
        }
        sync_vehicle_snapshot();
        refresh_anomaly_state(true);
    }

    void apply_wild_drink_effects(
        float add_dur,
        float add_score,
        float add_recoil,
        float add_osc,
        float rhythm_mult,
        float hold_bump,
        bool has_tint,
        Vec4 tint,
        bool is_gamble,
        const char* banter_key,
        AudioCueEvents* out_cues,
        bool force_wild_split = false) noexcept
    {
        ++snap_.ext_wild_drinks_count;
        const char* final_banter = banter_key;
        if (is_gamble) {
            // Deterministic 50/50 freebie gamble: either huge duration+score jackpots OR quirky 4.5s split-stream + score!
            if (rng_.next_bool(0.50f)) {
                snap_.ext_duration_bonus = clamp_val(snap_.ext_duration_bonus + add_dur, 0.0f, 1.20f);
                snap_.ext_score_mult_bonus = clamp_val(snap_.ext_score_mult_bonus + add_score, 0.0f, 1.15f);
            } else {
                snap_.ext_duration_bonus = clamp_val(snap_.ext_duration_bonus + add_dur * 0.45f, 0.0f, 1.20f);
                snap_.ext_score_mult_bonus = clamp_val(snap_.ext_score_mult_bonus + add_score * 0.78f, 0.0f, 1.15f);
                snap_.ext_wild_split_queued = true;
                final_banter = "banter.pickup.gamble_split";
            }
        } else {
            snap_.ext_duration_bonus = clamp_val(snap_.ext_duration_bonus + add_dur, 0.0f, 1.20f);
            snap_.ext_score_mult_bonus = clamp_val(snap_.ext_score_mult_bonus + add_score, 0.0f, 1.15f);
            if (force_wild_split) {
                snap_.ext_wild_split_queued = true;
            }
        }
        snap_.ext_recoil_scatter_bonus = clamp_val(snap_.ext_recoil_scatter_bonus + add_recoil, -0.015f, 0.025f);
        snap_.ext_oscillation_bonus = clamp_val(snap_.ext_oscillation_bonus + add_osc, -0.030f, 0.06f);
        if (rhythm_mult > 1.0f) {
            snap_.ext_rhythm_combo_mult = clamp_val(snap_.ext_rhythm_combo_mult * rhythm_mult, 1.0f, 1.65f);
        }
        if (has_tint) {
            snap_.ext_has_tint_override = true;
            snap_.ext_tint_override = tint;
        }
        // Immediate Hold-It tension bump (risk-reward for foraging!)
        if (hold_bump > 0.0f && !snap_.post_aim_phase) {
            if (snap_.hold_it_stage == HoldItStage::Climbing) {
                snap_.hold_it_tension = clamp_val(snap_.hold_it_tension + hold_bump, 0.0f, 0.99f);
            } else if (snap_.hold_it_stage == HoldItStage::Trembling) {
                snap_.tremble_remaining_sec = std::fmax(0.5f, snap_.tremble_remaining_sec - hold_bump * 8.0f);
            }
        }
        if (out_cues) out_cues->pickup_drink = true;
        else pending_pickup_drink_cue_ = true;
        if (final_banter) emit_banter(final_banter, true);
    }

    void discover_round_anomalies_in_codex(const std::vector<std::string>& ids) {
        for (const auto& id : ids) {
            if (id != "inverted_ceiling_urinal") { // Ceiling urinal discovered by looking up!
                save_.discover_anomaly(id);
            }
        }
    }

    GameConfig cfg_{};
    SaveData save_{};
    DesktopZeroAdService default_desktop_ads_{};
    IAdService* ad_service_{&default_desktop_ads_};
    std::string current_drink_id_{"tap_water"};

    uint64_t base_seed_{88421ULL};
    uint32_t rule_version_{kCurrentRuleVersion};
    bool daily_challenge_{false};
    GeneratedRound round_{};
    Pcg32 rng_{};

    FluidSimulator fluid_{};
    AcousticParams acoustic_params_{};
    AcousticMaskingScheduler masking_{};
    StyleMeter style_{};
    SessionSnapshot snap_{};

    float physics_accum_{0.0f};
    float aim_elapsed_sec_{0.0f};
    double score_float_{0.0};
    float breath_sec_{3.5f};
    float slip_velocity_x_{0.0f};
    float sneeze_scheduled_sec_{-1.0f};
    bool sneeze_triggered_{false};
    float sneeze_kick_rad_{0.0f};
    float sound_light_timer_{5.0f};
    int boss_qte_done_count_{0};
    float side_eye_cooldown_{4.5f};
    float bullet_time_timer_{0.0f};
    bool approach_rushing_{false};
    float final_drop_hidden_sec_{0.65f};
    float final_drop_elapsed_{0.0f};
    int final_drop_shakes_{0};
    float cringe_lock_timer_{0.0f};
    float exit_timer_{0.0f};
    int exit_faucet_waves_{0};
    float exit_stealth_water_{0.0f};
    float banter_cooldown_sec_{0.0f};
    int firehose_banter_count_{0};
    float fly_banter_cooldown_{2.0f};
    float out_of_order_cooldown_{0.0f};
    bool pending_out_of_order_cue_{false};
    float pen_vel_x_{0.0f};
    float pen_clack_cooldown_{0.0f};
    float ice_hiss_cooldown_{0.0f};
    bool ice_start_banter_done_{false};
    int clogged_banter_stage_{0};
    float clogged_spill_timer_{0.0f};
    bool clogged_overflow_banter_done_{false};
    float passerby_cycle_t_{1.8f};
    float passerby_dir_{1.0f};
    bool passerby_cue_fired_{false};
    bool open_door_banter_done_{false};
    float auntie_banter_cooldown_{2.0f};
    float auntie_patrol_t_{0.25f};
    float auntie_talking_timer_{0.0f};
    bool auntie_replied_this_round_{false};
    uint32_t auntie_talk_count_{0};
    bool row_modifier_banter_done_{false};
    bool gay_prompt_eligible_{false};
    bool gay_prompt_shown_{false};
    float gay_prompt_trigger_sec_{-1.0f};
    bool wedding_oops_fired_{false};
    std::array<PlacedTissueDecal, kMaxPlacedTissues> placed_tissues_{};
    std::size_t placed_tissue_cursor_{0};
    bool wet_tissue_banter_done_{false};
    bool tissue_grab_banter_done_{false};
    bool tremble_half_banter_done_{false};
    bool pending_door_jammed_cue_{false};
    bool pending_door_toggle_cue_{false};
    bool pending_faucet_cue_{false};
    bool pending_tissue_grab_cue_{false};
    bool pending_tissue_stick_dry_cue_{false};
    bool pending_tissue_stick_wet_cue_{false};
    uint8_t pending_piano_midi_{0};
    std::array<bool, 4> pending_piano_lane_{false, false, false, false};
    std::array<float, kPianoKeyCount> piano_key_press_{};
    int32_t piano_coins_this_round_{0};
    uint32_t piano_freeplay_notes_{0};
    PianoRhythmGame piano_rhythm_{};
    AimGestureTrack gesture_track_{};
    bool speaker_sudden_fired_{false};
    float est_aim_duration_{24.0f};
    UrinalSdfParams active_sdf_{};
    DrinkDef effective_drink_{};
    float wild_split_timer_{0.0f};
    float bunny_talking_timer_{0.0f};
    bool bunny_replied_this_round_{false};
    uint32_t bunny_talk_count_{0};
    bool pending_pickup_drink_cue_{false};
    bool pending_pickup_ext_cue_{false};
    bool pending_bunny_chime_cue_{false};
    bool pending_hand_dryer_cue_{false};
    bool pending_locker_creak_cue_{false};
    bool pending_car_door_cue_{false};
    bool pending_clue_cue_{false};
    bool pending_ascension_cue_{false};
    ArcadeRaceCar car_{};
    float debug_anomaly_override_{-1.0f};
    Probabilistic2dController npr2d_{};
    Npr2dOverrideMode npr2d_override_{Npr2dOverrideMode::Auto};
    HauntOverrideMode haunt_override_{HauntOverrideMode::Auto};
    float succubus_talking_timer_{0.0f};
    float radio_timer_{0.0f};
    bool school_npc_replied_this_round_{false};
    bool school_pa_banter_done_{false};
    std::array<float, ExteriorVenueSpec::kMaxCoserSlots> coser_talking_timer_{};
    std::array<uint32_t, ExteriorVenueSpec::kMaxCoserSlots> coser_talk_count_{};
    bool coser_replied_this_round_{false};
    InputMode last_input_mode_{InputMode::Desktop};
    GameBeat pre_pause_beat_{GameBeat::Lobby};
    GameBeat pre_modal_beat_{GameBeat::Lobby};
    GameBeat pre_cringe_beat_{GameBeat::Aiming};

    std::vector<CardTrajectoryDot> card_dots_;
    std::vector<CardDecibelSample> card_db_wave_;
    RgbaImage last_card_{};
    ExhibitionArtMeta last_art_meta_{};
    bool card_ready_{false};
    int forced_venue_edition_{-1};
};

} // namespace gp
