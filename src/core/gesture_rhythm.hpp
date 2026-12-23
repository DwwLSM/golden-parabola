#pragma once
// =============================================================================
// src/core/gesture_rhythm.hpp — Stream-Gesture Recognizer & Speaker Rhythm Track
// =============================================================================
// 1. State Invariants:
//    - Fixed 72-sample sliding ring buffer (~0.60s at 120 Hz); strictly ZERO
//      heap allocation on every aim delta or gesture evaluation.
//    - Classifies all 7 parabola gestures deterministically:
//      Left (←), Right (→), Up (↑), Down (↓), Vee (V), Caret (∧), Circle (O).
//    - Idle jitter / small tremor below displacement & path-length thresholds
//      ALWAYS evaluates to StreamGesture::None (zero false positives).
//    - Missing a rhythm prompt never hard-fails a round; hitting on-beat
//      rewards score, Style Rank boost, and golden rhythmic sparks.
// 2. Ownership & Boundaries:
//    - Pure headless recognizer & beat scheduler owned by GameSession.
//      Consumes aim deltas (mouse, touch, or gamepad stick) identically.
// 3. Concurrency & Performance Contract:
//    - Runs at 120 Hz on the simulation hot path; O(72) flat array scan
//      (< 0.01 ms/tick) with zero dynamic memory.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER depend on raw screen pixel coordinates; operate strictly in
//      normalized aiming radians (aim_delta_yaw, aim_delta_pitch).
//    - NEVER use std::vector or heap containers inside push_sample/classify.
// =============================================================================

#include "compat.hpp"
#include "math.hpp"
#include "piano.hpp"
#include "prng.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

enum class StreamGesture : uint8_t {
    None = 0,
    Left,   // ←
    Right,  // →
    Up,     // ↑
    Down,   // ↓
    Vee,    // V (down-then-up dip)
    Caret,  // ∧ (up-then-down arch)
    Circle  // O (CW or CCW circular swirl)
};

[[nodiscard]] constexpr const char* stream_gesture_symbol(StreamGesture g) noexcept {
    switch (g) {
        case StreamGesture::Left:   return "\xE2\x86\x90"; // ←
        case StreamGesture::Right:  return "\xE2\x86\x92"; // →
        case StreamGesture::Up:     return "\xE2\x86\x91"; // ↑
        case StreamGesture::Down:   return "\xE2\x86\x93"; // ↓
        case StreamGesture::Vee:    return "V";
        case StreamGesture::Caret:  return "\xE2\x88\xA7"; // ∧
        case StreamGesture::Circle: return "O";
        case StreamGesture::None:
        default:                    return "";
    }
}

[[nodiscard]] constexpr const char* stream_gesture_id(StreamGesture g) noexcept {
    switch (g) {
        case StreamGesture::Left:   return "left";
        case StreamGesture::Right:  return "right";
        case StreamGesture::Up:     return "up";
        case StreamGesture::Down:   return "down";
        case StreamGesture::Vee:    return "V";
        case StreamGesture::Caret:  return "caret";
        case StreamGesture::Circle: return "O";
        case StreamGesture::None:
        default:                    return "none";
    }
}

enum class SpeakerMusicMode : uint8_t {
    None = 0,
    FromStart,    // Playing right from round start in Lobby & Aiming
    SuddenMidAim  // Suddenly kicks on mid-Aiming as an absurd PA surprise!
};

class StreamGestureRecognizer {
public:
    static constexpr std::size_t kCapacity = 72; // 0.60s at 120Hz

    void reset() noexcept {
        count_ = 0;
        head_ = 0;
        cur_x_ = 0.0f;
        cur_y_ = 0.0f;
        total_time_ = 0.0f;
    }

    // Push aim delta in radians (+dx = aim right, +dy = aim up)
    void push_sample(float dt, float dx, float dy) noexcept {
        total_time_ += dt;
        cur_x_ += dx;
        cur_y_ += dy;
        ring_[head_] = Sample{total_time_, cur_x_, cur_y_};
        head_ = (head_ + 1u) % kCapacity;
        if (count_ < kCapacity) ++count_;
    }

    // Standalone multi-class classifier (priority: O > V / ∧ > ←↑↓→)
    [[nodiscard]] StreamGesture classify() const noexcept {
        if (count_ < 6u) return StreamGesture::None;
        if (matches_circle()) return StreamGesture::Circle;
        const StreamGesture inf = match_v_or_caret();
        if (inf != StreamGesture::None) return inf;
        return match_cardinal();
    }

    // Target-aware matcher used by the beat lane so a 'V' stroke is never falsely eaten as 'Down'
    [[nodiscard]] bool matches_target(StreamGesture expected) const noexcept {
        if (expected == StreamGesture::None || count_ < 6u) return false;
        switch (expected) {
            case StreamGesture::Circle:
                return matches_circle();
            case StreamGesture::Vee:
                return match_v_or_caret() == StreamGesture::Vee;
            case StreamGesture::Caret:
                return match_v_or_caret() == StreamGesture::Caret;
            case StreamGesture::Left:
            case StreamGesture::Right:
            case StreamGesture::Up:
            case StreamGesture::Down:
                return match_cardinal() == expected;
            default:
                return false;
        }
    }

private:
    struct Sample {
        float t{0.0f};
        float x{0.0f};
        float y{0.0f};
    };

    // Retrieve chronological sample i in [0, count_) where 0 = oldest, count_-1 = newest
    [[nodiscard]] const Sample& at_chrono(std::size_t i) const noexcept {
        const std::size_t oldest = (count_ == kCapacity) ? head_ : 0u;
        return ring_[(oldest + i) % kCapacity];
    }

    // Find oldest index within `window_sec` of the newest sample
    [[nodiscard]] std::size_t window_start(float window_sec) const noexcept {
        if (count_ == 0u) return 0u;
        const float t_end = at_chrono(count_ - 1u).t;
        const float t_min = t_end - window_sec;
        for (std::size_t i = 0; i < count_; ++i) {
            if (at_chrono(i).t >= t_min) return i;
        }
        return count_ - 1u;
    }

    [[nodiscard]] bool matches_circle() const noexcept {
        const std::size_t s0 = window_start(0.60f);
        const std::size_t n = count_ - s0;
        if (n < 12u) return false;

        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        float path_len = 0.0f;
        for (std::size_t i = s0; i < count_; ++i) {
            const auto& p = at_chrono(i);
            if (p.x < min_x) min_x = p.x;
            if (p.x > max_x) max_x = p.x;
            if (p.y < min_y) min_y = p.y;
            if (p.y > max_y) max_y = p.y;
            if (i > s0) {
                const auto& prev = at_chrono(i - 1u);
                const float ddx = p.x - prev.x;
                const float ddy = p.y - prev.y;
                path_len += std::sqrt(ddx * ddx + ddy * ddy);
            }
        }
        const float sx = max_x - min_x;
        const float sy = max_y - min_y;
        const float min_span = std::fmin(sx, sy);
        const float max_span = std::fmax(sx, sy);
        if (min_span < 0.085f || max_span < 0.10f || path_len < 0.38f) return false;
        if (min_span / max_span < 0.35f) return false;

        const float cx = 0.5f * (min_x + max_x);
        const float cy = 0.5f * (min_y + max_y);
        const float r_min = min_span * 0.18f;

        float sweep = 0.0f;
        bool has_prev_ang = false;
        float prev_ang = 0.0f;
        for (std::size_t i = s0; i < count_; ++i) {
            const auto& p = at_chrono(i);
            const float rx = p.x - cx;
            const float ry = p.y - cy;
            if (rx * rx + ry * ry < r_min * r_min) continue;
            const float ang = std::atan2(ry, rx);
            if (has_prev_ang) {
                float da = ang - prev_ang;
                while (da > kPi) da -= kTwoPi;
                while (da < -kPi) da += kTwoPi;
                sweep += da;
            }
            prev_ang = ang;
            has_prev_ang = true;
        }
        // Require BOTH >= 270 deg signed sweep AND closure back toward start (cleanly separates O from open V / ∧!)
        const auto& p_start = at_chrono(s0);
        const auto& p_end = at_chrono(count_ - 1u);
        const float close_dx = p_end.x - p_start.x;
        const float close_dy = p_end.y - p_start.y;
        const float close_dist = std::sqrt(close_dx * close_dx + close_dy * close_dy);
        return (std::fabs(sweep) >= 4.712f) && (close_dist <= max_span * 0.72f);
    }

    [[nodiscard]] StreamGesture match_v_or_caret() const noexcept {
        const std::size_t s0 = window_start(0.56f);
        const std::size_t n = count_ - s0;
        if (n < 10u) return StreamGesture::None;

        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        std::size_t idx_min_y = s0;
        std::size_t idx_max_y = s0;
        float path_len = 0.0f;

        for (std::size_t i = s0; i < count_; ++i) {
            const auto& p = at_chrono(i);
            if (p.x < min_x) min_x = p.x;
            if (p.x > max_x) max_x = p.x;
            if (p.y < min_y) { min_y = p.y; idx_min_y = i; }
            if (p.y > max_y) { max_y = p.y; idx_max_y = i; }
            if (i > s0) {
                const auto& prev = at_chrono(i - 1u);
                const float ddx = p.x - prev.x;
                const float ddy = p.y - prev.y;
                path_len += std::sqrt(ddx * ddx + ddy * ddy);
            }
        }

        const float span_x = max_x - min_x;
        const float span_y = max_y - min_y;
        if (span_x < 0.075f || span_y < 0.085f || path_len < 0.22f) return StreamGesture::None;

        // Require horizontal progression (not purely oscillating back-and-forth on X like a circle)
        const float net_x = std::fabs(at_chrono(count_ - 1u).x - at_chrono(s0).x);
        if (net_x < span_x * 0.45f) return StreamGesture::None;

        const std::size_t margin = std::max<std::size_t>(2u, n / 6u);

        // Evaluate Vee ('V'): clear down-then-up dip with vertex cleanly inside the interior
        float vee_score = 0.0f;
        if (idx_min_y >= s0 + margin && idx_min_y <= count_ - 1u - margin) {
            float left_max_y = -1e9f;
            float right_max_y = -1e9f;
            for (std::size_t i = s0; i < idx_min_y; ++i) left_max_y = std::fmax(left_max_y, at_chrono(i).y);
            for (std::size_t i = idx_min_y + 1u; i < count_; ++i) right_max_y = std::fmax(right_max_y, at_chrono(i).y);
            const float drop = left_max_y - min_y;
            const float rise = right_max_y - min_y;
            if (drop >= 0.080f && rise >= 0.080f) {
                vee_score = std::fmin(drop, rise);
            }
        }

        // Evaluate Caret ('∧'): clear up-then-down arch with peak cleanly inside the interior
        float caret_score = 0.0f;
        if (idx_max_y >= s0 + margin && idx_max_y <= count_ - 1u - margin) {
            float left_min_y = 1e9f;
            float right_min_y = 1e9f;
            for (std::size_t i = s0; i < idx_max_y; ++i) left_min_y = std::fmin(left_min_y, at_chrono(i).y);
            for (std::size_t i = idx_max_y + 1u; i < count_; ++i) right_min_y = std::fmin(right_min_y, at_chrono(i).y);
            const float rise = max_y - left_min_y;
            const float drop = max_y - right_min_y;
            if (rise >= 0.080f && drop >= 0.080f) {
                caret_score = std::fmin(rise, drop);
            }
        }

        if (vee_score > 0.0f && vee_score >= caret_score) return StreamGesture::Vee;
        if (caret_score > 0.0f) return StreamGesture::Caret;
        return StreamGesture::None;
    }

    [[nodiscard]] StreamGesture match_cardinal() const noexcept {
        const std::size_t s0 = window_start(0.28f);
        const std::size_t n = count_ - s0;
        if (n < 4u) return StreamGesture::None;

        const auto& a = at_chrono(s0);
        const auto& b = at_chrono(count_ - 1u);
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float adx = std::fabs(dx);
        const float ady = std::fabs(dy);

        if (adx >= 0.095f && adx >= ady * 1.15f) {
            return (dx > 0.0f) ? StreamGesture::Right : StreamGesture::Left;
        }
        if (ady >= 0.085f && ady >= adx * 1.15f) {
            return (dy > 0.0f) ? StreamGesture::Up : StreamGesture::Down;
        }
        return StreamGesture::None;
    }

    std::array<Sample, kCapacity> ring_{};
    std::size_t count_{0};
    std::size_t head_{0};
    float cur_x_{0.0f};
    float cur_y_{0.0f};
    float total_time_{0.0f};
};

// =============================================================================
// Top-of-Screen Aiming Gesture Rhythm Track Scheduler
// =============================================================================

struct GesturePromptNote {
    float hit_time_sec{0.0f};
    StreamGesture gesture{StreamGesture::Right};
    uint8_t state{0}; // 0=Upcoming, 1=Perfect, 2=Great, 3=Miss
};

struct VisibleGesturePrompt {
    StreamGesture gesture{StreamGesture::None};
    float lane_pos{1.0f}; // 0.0 = judgment ring, 1.0 = right spawn edge
    uint8_t state{0};
};

class AimGestureTrack {
public:
    static constexpr std::size_t kMaxNotes = 24;
    static constexpr std::size_t kMaxVisible = 6;
    static constexpr float kApproachSec = 2.25f;
    static constexpr float kPerfectWindowSec = 0.17f;
    static constexpr float kGreatWindowSec = 0.36f;

    struct TickResult {
        bool hit{false};
        bool missed{false};
        RhythmVerdict verdict{RhythmVerdict::None};
        StreamGesture gesture{StreamGesture::None};
    };

    void reset() noexcept {
        active_ = false;
        note_count_ = 0;
        combo_ = 0;
        verdict_ = RhythmVerdict::None;
        verdict_timer_ = 0.0f;
        recognizer_.reset();
    }

    void activate(Pcg32& rng, float start_elapsed_sec, float est_duration_sec, uint8_t track_id) noexcept {
        reset();
        active_ = true;
        track_id_ = track_id % 3u;

        // Pattern cycles cleanly through all 7 signature parabola gestures (← ↑ ↓ → V ∧ O)
        static constexpr StreamGesture kAllSeven[7] = {
            StreamGesture::Left,
            StreamGesture::Right,
            StreamGesture::Up,
            StreamGesture::Down,
            StreamGesture::Vee,
            StreamGesture::Caret,
            StreamGesture::Circle
        };

        const float stride = (track_id_ == 1u) ? 1.55f : 1.75f;
        float t = start_elapsed_sec + 2.05f;
        const float stop_t = std::fmax(t + stride * 3.0f, est_duration_sec - 2.0f);

        uint32_t offset = rng.next_bounded(7u);
        while (t <= stop_t && note_count_ < kMaxNotes) {
            const StreamGesture g = kAllSeven[(offset + note_count_) % 7u];
            notes_[note_count_++] = GesturePromptNote{t, g, 0u};
            t += stride;
        }
    }

    TickResult tick(float dt, float aim_elapsed_sec, float aim_dx, float aim_dy) noexcept {
        TickResult out{};
        if (verdict_timer_ > 0.0f) verdict_timer_ = std::fmax(0.0f, verdict_timer_ - dt);
        if (!active_) return out;

        recognizer_.push_sample(dt, aim_dx, aim_dy);

        // Find earliest pending note inside the active judgment window
        for (std::size_t i = 0; i < note_count_; ++i) {
            auto& n = notes_[i];
            if (n.state != 0u) continue;
            const float diff = aim_elapsed_sec - n.hit_time_sec;
            if (diff < -kGreatWindowSec) {
                break; // Notes are chronologically ordered
            }
            if (diff <= kGreatWindowSec) {
                if (recognizer_.matches_target(n.gesture)) {
                    const bool perf = (std::fabs(diff) <= kPerfectWindowSec);
                    n.state = perf ? 1u : 2u;
                    ++combo_;
                    verdict_ = perf ? RhythmVerdict::Perfect : RhythmVerdict::Great;
                    verdict_timer_ = 0.70f;
                    recognizer_.reset(); // Prevent one flick double-hitting adjacent prompt
                    out.hit = true;
                    out.verdict = verdict_;
                    out.gesture = n.gesture;
                    return out;
                }
                break;
            } else {
                // Missed past late edge — never hard-fails the round!
                n.state = 3u;
                combo_ = 0;
                verdict_ = RhythmVerdict::Miss;
                verdict_timer_ = 0.55f;
                out.missed = true;
                out.verdict = RhythmVerdict::Miss;
                out.gesture = n.gesture;
            }
        }
        return out;
    }

    [[nodiscard]] std::size_t collect_visible(
        float aim_elapsed_sec,
        std::array<VisibleGesturePrompt, kMaxVisible>& dst) const noexcept
    {
        if (!active_) return 0u;
        std::size_t n = 0;
        for (std::size_t i = 0; i < note_count_ && n < kMaxVisible; ++i) {
            if (notes_[i].state == 1u || notes_[i].state == 2u) continue;
            const float rem = notes_[i].hit_time_sec - aim_elapsed_sec;
            if (rem > kApproachSec || rem < -0.35f) continue;
            dst[n++] = VisibleGesturePrompt{notes_[i].gesture, rem / kApproachSec, notes_[i].state};
        }
        return n;
    }

    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] uint8_t track_id() const noexcept { return track_id_; }
    [[nodiscard]] int32_t combo() const noexcept { return combo_; }
    [[nodiscard]] RhythmVerdict verdict() const noexcept { return verdict_; }
    [[nodiscard]] float verdict_timer() const noexcept { return verdict_timer_; }
    [[nodiscard]] std::size_t note_count() const noexcept { return note_count_; }
    [[nodiscard]] const GesturePromptNote& note(std::size_t i) const noexcept { return notes_[i]; }

private:
    bool active_{false};
    uint8_t track_id_{0};
    std::array<GesturePromptNote, kMaxNotes> notes_{};
    std::size_t note_count_{0};
    int32_t combo_{0};
    RhythmVerdict verdict_{RhythmVerdict::None};
    float verdict_timer_{0.0f};
    StreamGestureRecognizer recognizer_{};
};

} // namespace gp
