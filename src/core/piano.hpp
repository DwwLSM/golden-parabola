#pragma once
// =============================================================================
// src/core/piano.hpp — 88-Key Equal-Temperament Piano Geometry, Raycast & 4-Lane Mini-Game
// =============================================================================
// 1. State Invariants:
//    - Full 88-key piano layout: MIDI 21 (A0 = 27.5 Hz) through MIDI 108
//      (C8 ≈ 4186.01 Hz), comprising exactly 52 white keys and 36 black keys
//      in authentic octave grouping.
//    - Equal-temperament pitch formula: f(midi) = 440 * 2^((midi - 69) / 12).
//    - 3D raycast strictly prioritizes raised black keys over underlying white
//      keys so every black key is crisp and reliable to click.
//    - Dual interaction rule is strictly enforced: clicking any individual key
//      plays its exact pitch in Lobby free-play mode without entering the
//      mini-game; clicking the non-key body or pressing E enters PianoRhythm.
// 2. Ownership & Boundaries:
//    - Pure headless geometry, raycast, and 4-lane rhythm state machine in
//      src/core/. Zero SDL, OpenGL, or audio backend dependencies.
// 3. Concurrency & Performance Contract:
//    - Fixed-size pre-allocated arrays (88 keys, 48 chart notes); zero heap
//      allocations during Lobby raycast or 120Hz rhythm updates.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER test white key boxes before black key boxes in raycast_piano().
//    - NEVER allow uncapped Dignity Coin farming in a single round.
// =============================================================================

#include "compat.hpp"
#include "math.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

inline constexpr int kPianoKeyCount = 88;
inline constexpr int kPianoMidiMin = 21;  // A0
inline constexpr int kPianoMidiMax = 108; // C8
inline constexpr int kPianoWhiteKeyCount = 52;
inline constexpr int kPianoBlackKeyCount = 36;
inline constexpr int kPianoMaxCoinsPerRound = 45;

enum class PianoStyle : uint8_t {
    None = 0,
    Upright,
    Grand
};

[[nodiscard]] constexpr const char* piano_style_id(PianoStyle s) noexcept {
    switch (s) {
        case PianoStyle::Upright: return "upright";
        case PianoStyle::Grand:   return "grand";
        case PianoStyle::None:
        default:                  return "none";
    }
}

[[nodiscard]] constexpr bool piano_midi_is_black(int midi) noexcept {
    const int pc = ((midi % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

[[nodiscard]] constexpr bool piano_key_is_black(int key_idx) noexcept {
    return piano_midi_is_black(kPianoMidiMin + key_idx);
}

[[nodiscard]] inline float piano_midi_to_freq(int midi) noexcept {
    return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f);
}

[[nodiscard]] inline float piano_key_to_freq(int key_idx) noexcept {
    const int clamped = (key_idx < 0) ? 0 : (key_idx >= kPianoKeyCount ? (kPianoKeyCount - 1) : key_idx);
    return piano_midi_to_freq(kPianoMidiMin + clamped);
}

struct PianoKeyBounds {
    Vec3 bmin{};
    Vec3 bmax{};
    bool is_black{false};
    int8_t key_idx{0}; // 0..87
    uint8_t midi{21};  // 21..108
};

// Shared placement frame for both Upright and Grand pianos.
// In piano-local coordinates (transformed to world via `pose`), the keyboard faces local -Z
// so a player standing in front of it looking +Z sees A0 bass on their LEFT (+X) and C8 treble on their RIGHT (-X).
struct PianoPlacement {
    PianoStyle style{PianoStyle::None};
    Pose2D pose{{0.0f, 0.0f, 0.0f}, 0.0f};
    Vec3 keybed_center{0.0f, 0.74f, 0.0f}; // Piano-local center of keyboard front lip
    Vec3 body_min{-0.76f, 0.0f, -0.06f};
    Vec3 body_max{ 0.76f, 1.24f,  0.54f};
    Vec3 bench_min{-0.40f, 0.0f, -0.38f};
    Vec3 bench_max{ 0.40f, 0.48f, -0.12f};
};

[[nodiscard]] constexpr PianoPlacement make_piano_placement_at(PianoStyle style, Pose2D pose) noexcept {
    PianoPlacement p{};
    p.style = style;
    p.pose = pose;
    if (style == PianoStyle::Upright) {
        p.keybed_center = {0.0f, 0.74f, 0.0f};
        p.body_min      = {-0.76f, 0.00f, -0.06f};
        p.body_max      = { 0.76f, 1.24f,  0.54f};
        p.bench_min     = {-0.40f, 0.00f, -0.38f};
        p.bench_max     = { 0.40f, 0.48f, -0.12f};
    } else if (style == PianoStyle::Grand) {
        p.keybed_center = {0.0f, 0.74f, 0.0f};
        p.body_min      = {-0.76f, 0.00f, -0.07f};
        p.body_max      = { 0.76f, 1.68f,  1.69f};
        p.bench_min     = {-0.42f, 0.00f, -0.49f};
        p.bench_max     = { 0.42f, 0.48f, -0.21f};
    }
    return p;
}

[[nodiscard]] constexpr PianoPlacement make_piano_placement(PianoStyle style, float room_front_z = 3.60f) noexcept {
    if (style == PianoStyle::Upright) {
        return make_piano_placement_at(style, {{-1.92f, 0.0f, room_front_z - 0.56f}, 0.0f});
    }
    if (style == PianoStyle::Grand) {
        return make_piano_placement_at(style, {{-2.92f, 0.0f, 2.25f}, 0.0f});
    }
    return PianoPlacement{};
}

// Compute exact piano-local AABB for any of the 88 individual keys (0=A0 on player's left/+X .. 87=C8 on player's right/-X)
// World-space bounds are obtained via pl.pose.to_world().
[[nodiscard]] constexpr PianoKeyBounds compute_piano_key_bounds(const PianoPlacement& pl, int key_idx) noexcept {
    constexpr float kWhiteW = 0.024f;      // 52 * 0.024 = 1.248 m authentic full-size keyboard width
    constexpr float kWhiteGap = 0.0014f;
    constexpr float kWhiteDepth = 0.148f;
    constexpr float kWhiteH = 0.022f;
    constexpr float kBlackW = 0.0145f;
    constexpr float kBlackFrontOff = 0.052f;
    constexpr float kBlackDepth = 0.096f;
    constexpr float kBlackH = 0.015f;
    constexpr float kTotalW = static_cast<float>(kPianoWhiteKeyCount) * kWhiteW;

    const int clamped = (key_idx < 0) ? 0 : (key_idx >= kPianoKeyCount ? (kPianoKeyCount - 1) : key_idx);
    const int midi = kPianoMidiMin + clamped;
    const bool is_blk = piano_midi_is_black(midi);

    // Count how many white keys appear strictly to the left (lower pitch) of this key
    int white_before = 0;
    for (int m = kPianoMidiMin; m < midi; ++m) {
        if (!piano_midi_is_black(m)) ++white_before;
    }

    // Looking toward +Z (at the keyboard), player's LEFT is +X and player's RIGHT is -X!
    const float left_edge_x = pl.keybed_center.x + kTotalW * 0.5f;
    const float y0 = pl.keybed_center.y;
    const float z0 = pl.keybed_center.z;

    PianoKeyBounds kb{};
    kb.is_black = is_blk;
    kb.key_idx = static_cast<int8_t>(clamped);
    kb.midi = static_cast<uint8_t>(midi);

    if (!is_blk) {
        const float x_hi = left_edge_x - static_cast<float>(white_before) * kWhiteW - kWhiteGap * 0.5f;
        const float x_lo = x_hi - (kWhiteW - kWhiteGap);
        kb.bmin = {x_lo, y0, z0};
        kb.bmax = {x_hi, y0 + kWhiteH, z0 + kWhiteDepth};
    } else {
        // Sits squarely on the seam between white_before-1 (left) and white_before (right)
        // with subtle authentic acoustic grouping nudge
        const int pc = ((midi % 12) + 12) % 12;
        float nudge = 0.0f;
        if (pc == 1 || pc == 6) nudge = +0.0014f;      // C#, F# slightly toward left (+X)
        else if (pc == 3 || pc == 10) nudge = -0.0014f; // D#, A# slightly toward right (-X)
        const float seam_x = left_edge_x - static_cast<float>(white_before) * kWhiteW + nudge;
        kb.bmin = {seam_x - kBlackW * 0.5f, y0 + kWhiteH, z0 + kBlackFrontOff};
        kb.bmax = {seam_x + kBlackW * 0.5f, y0 + kWhiteH + kBlackH, z0 + kBlackFrontOff + kBlackDepth};
    }
    return kb;
}

enum class PianoHitKind : uint8_t {
    None = 0,
    Key,
    Body
};

struct PianoRaycastResult {
    PianoHitKind kind{PianoHitKind::None};
    int8_t key_idx{-1}; // 0..87 when kind == Key
    float t{9.0f};
};

namespace piano_detail {

[[nodiscard]] inline bool ray_box(Vec3 o, Vec3 d, Vec3 bmin, Vec3 bmax, float& out_t, bool allow_inside = false) noexcept {
    float tmin = 0.0f;
    float tmax = 9.0f;
    const float oo[3] = {o.x, o.y, o.z};
    const float dd[3] = {d.x, d.y, d.z};
    const float mn[3] = {bmin.x, bmin.y, bmin.z};
    const float mx[3] = {bmax.x, bmax.y, bmax.z};
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dd[i]) < 1e-6f) {
            if (oo[i] < mn[i] || oo[i] > mx[i]) return false;
        } else {
            const float inv = 1.0f / dd[i];
            float t1 = (mn[i] - oo[i]) * inv;
            float t2 = (mx[i] - oo[i]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }
    if (allow_inside) {
        if (tmax < 0.02f) return false;
        out_t = (tmin >= 0.02f) ? tmin : tmax;
        return true;
    }
    if (tmin < 0.05f) return false;
    out_t = tmin;
    return true;
}

} // namespace piano_detail

// Exact 88-Key Piano Raycaster (supports arbitrary Pose2D orientation!):
//   1. Transform world ray into piano-local space via pl.pose
//   2. Quick broad-phase test on piano envelope (allows player camera standing inside envelope!)
//   3. Test ALL 36 BLACK keys first (raised upper keys always win cleanly over underlying white keys!)
//   4. Test ALL 52 WHITE keys next
//   5. Test non-key piano body & bench last -> triggers PianoRhythm mini-game on click!
[[nodiscard]] inline PianoRaycastResult raycast_piano(
    const PianoPlacement& pl,
    Vec3 world_origin,
    Vec3 world_dir) noexcept
{
    PianoRaycastResult res{};
    if (pl.style == PianoStyle::None) return res;

    const Vec3 origin = pl.pose.to_local(world_origin);
    const Vec3 dir = pl.pose.dir_to_local(world_dir);

    // Broad-phase outer envelope spanning cabinet, bench, and keys
    const Vec3 env_min{
        std::fmin(pl.body_min.x, pl.bench_min.x) - 0.06f,
        0.0f,
        std::fmin(pl.body_min.z, pl.bench_min.z) - 0.06f
    };
    const Vec3 env_max{
        std::fmax(pl.body_max.x, pl.bench_max.x) + 0.06f,
        pl.body_max.y + 0.06f,
        std::fmax(pl.body_max.z, pl.bench_max.z) + 0.06f
    };
    float env_t = 0.0f;
    if (!piano_detail::ray_box(origin, dir, env_min, env_max, env_t, true)) {
        return res;
    }

    // Keybed slab broad-phase (all 88 keys sit inside this thin volume)
    constexpr float kKeyHalfW = 0.5f * static_cast<float>(kPianoWhiteKeyCount) * 0.024f + 0.02f;
    const Vec3 kb_min{pl.keybed_center.x - kKeyHalfW, pl.keybed_center.y - 0.01f, pl.keybed_center.z - 0.01f};
    const Vec3 kb_max{pl.keybed_center.x + kKeyHalfW, pl.keybed_center.y + 0.045f, pl.keybed_center.z + 0.16f};
    float kb_t = 0.0f;
    if (piano_detail::ray_box(origin, dir, kb_min, kb_max, kb_t, true)) {
        // Priority 1: Raised BLACK keys FIRST!
        float best_black_t = 9.0f;
        int8_t best_black_idx = -1;
        for (int k = 0; k < kPianoKeyCount; ++k) {
            if (!piano_key_is_black(k)) continue;
            const auto b = compute_piano_key_bounds(pl, k);
            float t = 0.0f;
            if (piano_detail::ray_box(origin, dir, b.bmin, b.bmax, t) && t < best_black_t) {
                best_black_t = t;
                best_black_idx = static_cast<int8_t>(k);
            }
        }
        if (best_black_idx >= 0) {
            res.kind = PianoHitKind::Key;
            res.key_idx = best_black_idx;
            res.t = best_black_t;
            return res;
        }

        // Priority 2: Exposed WHITE keys!
        float best_white_t = 9.0f;
        int8_t best_white_idx = -1;
        for (int k = 0; k < kPianoKeyCount; ++k) {
            if (piano_key_is_black(k)) continue;
            const auto b = compute_piano_key_bounds(pl, k);
            float t = 0.0f;
            if (piano_detail::ray_box(origin, dir, b.bmin, b.bmax, t) && t < best_white_t) {
                best_white_t = t;
                best_white_idx = static_cast<int8_t>(k);
            }
        }
        if (best_white_idx >= 0) {
            res.kind = PianoHitKind::Key;
            res.key_idx = best_white_idx;
            res.t = best_white_t;
            return res;
        }
    }

    // Priority 3: Non-key piano body (cabinet, propped lid, music stand, legs) or bench
    float best_body_t = 9.0f;
    bool hit_body = false;
    float t_b = 0.0f;
    if (piano_detail::ray_box(origin, dir, pl.body_min, pl.body_max, t_b) && t_b < best_body_t) {
        best_body_t = t_b;
        hit_body = true;
    }
    if (piano_detail::ray_box(origin, dir, pl.bench_min, pl.bench_max, t_b) && t_b < best_body_t) {
        best_body_t = t_b;
        hit_body = true;
    }
    if (hit_body) {
        res.kind = PianoHitKind::Body;
        res.key_idx = -1;
        res.t = best_body_t;
    }
    return res;
}

// =============================================================================
// 4-Lane (D F J K) Public-Domain Piano Rhythm Mini-Game Engine
// =============================================================================

enum class RhythmVerdict : uint8_t {
    None = 0,
    Perfect,
    Great,
    Miss
};

struct PianoRhythmNote {
    float hit_time_sec{0.0f};
    uint8_t lane{0};   // 0=D, 1=F, 2=J, 3=K
    uint8_t midi{60};  // Exact MIDI pitch played on hit!
    uint8_t state{0};  // 0=Pending, 1=Perfect, 2=Great, 3=Miss
};

struct VisiblePianoNote {
    uint8_t lane{0};
    float norm_y{0.0f}; // 0.0 = top spawn edge, 1.0 = hit judgment line
    uint8_t state{0};
};

struct PianoSongSummary {
    const char* id;
    const char* name_loc_key;
    float bpm;
};

inline constexpr std::array<PianoSongSummary, 3> kPianoSongs = {{
    {"fur_elise",       "piano.song.fur_elise",       128.0f},
    {"twinkle_star",    "piano.song.twinkle_star",    116.0f},
    {"wedding_funeral", "piano.song.wedding_funeral", 120.0f}
}};

class PianoRhythmGame {
public:
    static constexpr std::size_t kMaxNotes = 48;
    static constexpr std::size_t kMaxVisible = 16;
    static constexpr float kScrollWindowSec = 1.65f;
    static constexpr float kPerfectWindowSec = 0.105f;
    static constexpr float kGreatWindowSec = 0.215f;

    struct StepOutcome {
        bool hit{false};
        bool missed{false};
        RhythmVerdict verdict{RhythmVerdict::None};
        uint8_t hit_midi{0};
        int32_t coins_awarded{0};
        const char* milestone_banter_key{nullptr};
    };

    void start_song(uint8_t song_idx, int32_t coins_already_earned_this_round) noexcept {
        song_idx_ = (song_idx < 3u) ? song_idx : 0u;
        elapsed_ = 0.0f;
        combo_ = 0;
        max_combo_ = 0;
        score_ = 0;
        hits_ = 0;
        misses_ = 0;
        finished_ = false;
        verdict_ = RhythmVerdict::None;
        verdict_timer_ = 0.0f;
        coins_this_round_ = coins_already_earned_this_round;
        milestones_hit_ = 0u;
        lane_flash_ = {0.0f, 0.0f, 0.0f, 0.0f};
        note_count_ = 0;

        auto push_seq = [&](const uint8_t* midis, const uint8_t* lanes, std::size_t n, float step_sec, float lead_sec) {
            float t = lead_sec;
            for (std::size_t i = 0; i < n && note_count_ < kMaxNotes; ++i) {
                notes_[note_count_++] = PianoRhythmNote{t, lanes[i], midis[i], 0u};
                t += step_sec;
            }
        };

        if (song_idx_ == 0u) {
            // Für Elise (Beethoven, public domain): E5 D#5 E5 D#5 E5 B4 D5 C5 A4 ...
            static constexpr uint8_t kM[32] = {
                76, 75, 76, 75, 76, 71, 74, 72,  69, 60, 64, 69, 71, 64, 68, 71,
                72, 64, 76, 75, 76, 75, 76, 71,  74, 72, 69, 60, 64, 69, 71, 72
            };
            static constexpr uint8_t kL[32] = {
                3, 2, 3, 2, 3, 1, 2, 1,  0, 0, 1, 2, 3, 1, 2, 3,
                2, 1, 3, 2, 3, 2, 3, 1,  2, 1, 0, 0, 1, 2, 3, 2
            };
            push_seq(kM, kL, 32u, 0.36f, 1.35f);
        } else if (song_idx_ == 1u) {
            // Twinkle Twinkle Little Star (public domain): C5 C5 G5 G5 A5 A5 G5 ...
            static constexpr uint8_t kM[28] = {
                60, 60, 67, 67, 69, 69, 67,  65, 65, 64, 64, 62, 62, 60,
                67, 67, 65, 65, 64, 64, 62,  67, 67, 65, 65, 64, 64, 62
            };
            static constexpr uint8_t kL[28] = {
                0, 0, 2, 2, 3, 3, 2,  1, 1, 1, 1, 0, 0, 0,
                3, 3, 2, 2, 1, 1, 0,  3, 3, 2, 2, 1, 1, 0
            };
            push_seq(kM, kL, 28u, 0.42f, 1.35f);
        } else {
            // Wedding / Funeral March Medley (Chopin somber motif -> playful switch -> Mendelssohn Wedding March!)
            static constexpr uint8_t kM[30] = {
                // Chopin Funeral March opening (A minor)
                57, 57, 57, 57, 60, 59, 59, 57, 57, 56, 57, 57,
                // Abrupt upbeat pivot into Mendelssohn Wedding March!
                72, 72, 72, 77, 77, 77, 72, 76, 79, 81, 79, 76, 74, 72, 67, 72, 76, 79
            };
            static constexpr uint8_t kL[30] = {
                0, 0, 1, 0, 2, 1, 1, 0, 0, 1, 0, 0,
                1, 1, 1, 3, 3, 3, 1, 2, 3, 3, 2, 1, 2, 1, 0, 1, 2, 3
            };
            push_seq(kM, kL, 30u, 0.39f, 1.35f);
        }
    }

    StepOutcome step(float dt, const std::array<bool, 4>& lane_pressed) noexcept {
        StepOutcome out{};
        if (verdict_timer_ > 0.0f) verdict_timer_ = std::fmax(0.0f, verdict_timer_ - dt);
        for (float& fl : lane_flash_) fl = std::fmax(0.0f, fl - dt * 5.0f);
        if (finished_) return out;

        elapsed_ += dt;

        // 1. Evaluate discrete lane presses against closest pending note in that lane
        for (uint8_t lane = 0; lane < 4u; ++lane) {
            if (!lane_pressed[lane]) continue;
            lane_flash_[lane] = 1.0f;

            std::size_t best_idx = kMaxNotes;
            float best_abs = 999.0f;
            for (std::size_t i = 0; i < note_count_; ++i) {
                if (notes_[i].state != 0u || notes_[i].lane != lane) continue;
                const float ad = std::fabs(notes_[i].hit_time_sec - elapsed_);
                if (ad <= kGreatWindowSec && ad < best_abs) {
                    best_abs = ad;
                    best_idx = i;
                }
            }

            if (best_idx < note_count_) {
                const bool perfect = (best_abs <= kPerfectWindowSec);
                notes_[best_idx].state = perfect ? 1u : 2u;
                out.hit = true;
                out.hit_midi = notes_[best_idx].midi;
                out.verdict = perfect ? RhythmVerdict::Perfect : RhythmVerdict::Great;
                verdict_ = out.verdict;
                verdict_timer_ = 0.55f;
                ++combo_;
                ++hits_;
                if (combo_ > max_combo_) max_combo_ = combo_;
                score_ += perfect ? (120 + combo_ * 10) : (70 + combo_ * 5);

                // Combo milestones (8, 16, 24) trigger amused applause banter + capped Dignity Coins!
                const int milestone_thresholds[3] = {8, 16, 24};
                static constexpr const char* kMilestoneKeys[3] = {
                    "banter.piano_applause.0",
                    "banter.piano_applause.1",
                    "banter.piano_applause.2"
                };
                for (uint8_t m = 0; m < 3u; ++m) {
                    if (combo_ >= milestone_thresholds[m] && (milestones_hit_ & (1u << m)) == 0u) {
                        milestones_hit_ |= (1u << m);
                        out.milestone_banter_key = kMilestoneKeys[m];
                        if (coins_this_round_ < kPianoMaxCoinsPerRound) {
                            const int32_t grant = std::min<int32_t>(15, kPianoMaxCoinsPerRound - coins_this_round_);
                            coins_this_round_ += grant;
                            out.coins_awarded += grant;
                        }
                    }
                }
            } else {
                // Free-play fallback note so tapping an empty lane still sounds musical without harsh punishment
                static constexpr uint8_t kLaneFallback[4] = {60, 64, 67, 72};
                out.hit_midi = kLaneFallback[lane];
            }
        }

        // 2. Expire notes passed beyond the late window
        bool any_pending = false;
        for (std::size_t i = 0; i < note_count_; ++i) {
            if (notes_[i].state != 0u) continue;
            if (elapsed_ - notes_[i].hit_time_sec > kGreatWindowSec) {
                notes_[i].state = 3u;
                combo_ = 0;
                ++misses_;
                verdict_ = RhythmVerdict::Miss;
                verdict_timer_ = 0.45f;
                out.missed = true;
                out.verdict = RhythmVerdict::Miss;
            } else {
                any_pending = true;
            }
        }

        if (!any_pending && note_count_ > 0u &&
            elapsed_ >= notes_[note_count_ - 1u].hit_time_sec + 0.65f) {
            finished_ = true;
        }
        return out;
    }

    [[nodiscard]] std::size_t collect_visible_notes(std::array<VisiblePianoNote, kMaxVisible>& dst) const noexcept {
        std::size_t n = 0;
        for (std::size_t i = 0; i < note_count_ && n < kMaxVisible; ++i) {
            if (notes_[i].state == 1u || notes_[i].state == 2u) continue;
            const float dt_rem = notes_[i].hit_time_sec - elapsed_;
            if (dt_rem > kScrollWindowSec || dt_rem < -0.25f) continue;
            const float ny = 1.0f - (dt_rem / kScrollWindowSec);
            dst[n++] = VisiblePianoNote{notes_[i].lane, ny, notes_[i].state};
        }
        return n;
    }

    [[nodiscard]] uint8_t song_index() const noexcept { return song_idx_; }
    [[nodiscard]] int32_t combo() const noexcept { return combo_; }
    [[nodiscard]] int32_t max_combo() const noexcept { return max_combo_; }
    [[nodiscard]] int32_t score() const noexcept { return score_; }
    [[nodiscard]] int32_t hits() const noexcept { return hits_; }
    [[nodiscard]] int32_t misses() const noexcept { return misses_; }
    [[nodiscard]] bool finished() const noexcept { return finished_; }
    [[nodiscard]] RhythmVerdict verdict() const noexcept { return verdict_; }
    [[nodiscard]] float verdict_timer() const noexcept { return verdict_timer_; }
    [[nodiscard]] int32_t coins_this_round() const noexcept { return coins_this_round_; }
    [[nodiscard]] const std::array<float, 4>& lane_flash() const noexcept { return lane_flash_; }
    [[nodiscard]] float elapsed() const noexcept { return elapsed_; }
    [[nodiscard]] std::size_t note_count() const noexcept { return note_count_; }
    [[nodiscard]] const PianoRhythmNote& note(std::size_t i) const noexcept { return notes_[i]; }

private:
    std::array<PianoRhythmNote, kMaxNotes> notes_{};
    std::size_t note_count_{0};
    uint8_t song_idx_{0};
    float elapsed_{0.0f};
    int32_t combo_{0};
    int32_t max_combo_{0};
    int32_t score_{0};
    int32_t hits_{0};
    int32_t misses_{0};
    bool finished_{false};
    RhythmVerdict verdict_{RhythmVerdict::None};
    float verdict_timer_{0.0f};
    int32_t coins_this_round_{0};
    uint8_t milestones_hit_{0};
    std::array<float, 4> lane_flash_{0.0f, 0.0f, 0.0f, 0.0f};
};

} // namespace gp
