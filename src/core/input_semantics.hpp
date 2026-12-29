#pragma once
// =============================================================================
// src/core/input_semantics.hpp — Platform-Agnostic Semantic Input Layer
// =============================================================================
// 1. State Invariants:
//    - Gameplay logic ONLY reads SemanticInputFrame; ZERO raw SDL/DOM keycodes
//      ever enter src/core/.
//    - Desktop anti-slip (`slip_counter_axis` via A/D) and split-stream
//      secondary control (`split_steer_axis` via Q/E) are strictly separate axes
//      and can be held simultaneously without conflict.
//    - Pointer Lock loss on Desktop/Web immediately sets `pointer_lock_lost`
//      so GameSession auto-pauses cleanly until user resumes via gesture.
// 2. Ownership & Boundaries:
//    - Produced by platform shell (SDL3 / Touch / Gamepad) each frame and
//      consumed by GameSession.
// 3. Concurrency & Performance Contract:
//    - Plain POD struct (< 96 bytes), zero heap allocations, trivially copyable.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER branch on SDL_SCANCODE_* or DOM key strings inside src/core/.
//    - Do NOT share one axis for both wet-tile balance (A/D) and split-stream (Q/E).
// =============================================================================

#include "compat.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

enum class InputMode : uint8_t {
    Desktop = 0,
    Touch
};

// Pure headless bounce-free mouse look filter (zero SDL/DOM dependencies):
//   - Discards relative motion deltas for 2 rendered frames after any Pointer Lock
//     acquisition or release to absorb browser/OS cursor-recentering glitches.
//   - Rejects unphysical single-event spikes (|dx| or |dy| > 160 px) while keeping
//     fast intentional flicks responsive.
//   - Prevents a single LMB press requesting Pointer Lock from simultaneously
//     feeding unlocked drag deltas during async lock handoff.
struct MouseLookFilter {
    static constexpr float kDefaultSpikeThresholdPx = 160.0f;
    static constexpr uint8_t kDefaultWarmupFrames = 2u;

    bool last_locked{false};
    uint8_t warmup_frames_left{0u};
    bool skip_decrement_this_frame{false};
    bool drag_suppressed_until_up{false};

    void reset(bool locked = false) noexcept {
        last_locked = locked;
        warmup_frames_left = 0u;
        skip_decrement_this_frame = false;
        drag_suppressed_until_up = false;
    }

    void on_lock_transition(bool now_locked, bool during_frame = false,
                            uint8_t warmup_frames = kDefaultWarmupFrames) noexcept {
        if (now_locked != last_locked) {
            last_locked = now_locked;
            warmup_frames_left = warmup_frames;
            if (during_frame) skip_decrement_this_frame = true;
            if (now_locked) drag_suppressed_until_up = false;
        }
    }

    void trigger_warmup(bool during_frame = false,
                        uint8_t warmup_frames = kDefaultWarmupFrames) noexcept {
        if (warmup_frames > warmup_frames_left) warmup_frames_left = warmup_frames;
        if (during_frame) skip_decrement_this_frame = true;
    }

    void on_mouse_button_down(bool requesting_lock) noexcept {
        if (requesting_lock) {
            drag_suppressed_until_up = true;
            trigger_warmup(true, kDefaultWarmupFrames);
        }
    }

    void on_mouse_button_up() noexcept {
        drag_suppressed_until_up = false;
    }

    void begin_frame(bool authoritative_locked) noexcept {
        skip_decrement_this_frame = false;
        if (authoritative_locked != last_locked) {
            last_locked = authoritative_locked;
            warmup_frames_left = kDefaultWarmupFrames;
            if (authoritative_locked) drag_suppressed_until_up = false;
        }
    }

    void end_frame() noexcept {
        if (skip_decrement_this_frame) {
            skip_decrement_this_frame = false;
            return;
        }
        if (warmup_frames_left > 0u) {
            --warmup_frames_left;
        }
    }

    [[nodiscard]] bool filter_motion(
        float dx,
        float dy,
        bool authoritative_locked,
        bool lmb_held,
        float& out_dx,
        float& out_dy,
        float spike_threshold_px = kDefaultSpikeThresholdPx) noexcept
    {
        out_dx = 0.0f;
        out_dy = 0.0f;
        if (authoritative_locked != last_locked) {
            last_locked = authoritative_locked;
            warmup_frames_left = kDefaultWarmupFrames;
            skip_decrement_this_frame = true;
            if (authoritative_locked) drag_suppressed_until_up = false;
            return false;
        }
        if (!authoritative_locked) {
            if (!lmb_held || drag_suppressed_until_up) return false;
        }
        if (warmup_frames_left > 0u) {
            return false;
        }
        if (!std::isfinite(dx) || !std::isfinite(dy) ||
            std::fabs(dx) > spike_threshold_px || std::fabs(dy) > spike_threshold_px) {
            return false;
        }
        out_dx = dx;
        out_dy = dy;
        return true;
    }
};

// Pure headless Lobby Look-vs-Interact Disambiguator (zero SDL/DOM dependencies):
//   - Ignores touch-synthesized mouse events (SDL_TOUCH_MOUSEID = 0xFFFFFFFFu)
//     during gameplay so phones & touchscreen laptops never double-fire or
//     prematurely trigger interaction before a drag begins.
//   - For unlocked-pointer mouse presses and touch fingers in Lobby, NEVER fires
//     interaction on pointer-down; tracks displacement from press point and fires
//     interaction ONLY on pointer-up when displacement stays strictly below
//     kDefaultTapMaxPx (8.5 px). Any drag >= 8.5 px rotates the camera smoothly
//     with ZERO accidental interaction even when staring directly at a fixture/NPC.
struct LobbyPointerTapFilter {
    static constexpr float kDefaultTapMaxPx = 8.5f;
    static constexpr uint32_t kTouchSynthesizedMouseId = 0xFFFFFFFFu;

    struct MouseReleaseOutcome {
        bool fire_interact{false};
        bool request_pointer_lock{false};
    };

    bool mouse_active{false};
    float mouse_down_x{0.0f};
    float mouse_down_y{0.0f};
    float mouse_max_dist_px{0.0f};
    bool mouse_dragged{false};
    bool mouse_had_target{false};

    bool finger_active{false};
    int64_t finger_id{0};
    float finger_down_x{0.0f};
    float finger_down_y{0.0f};
    float finger_max_dist_px{0.0f};
    bool finger_dragged{false};
    bool finger_had_target{false};

    [[nodiscard]] static constexpr bool is_touch_synthesized_mouse(uint32_t mouse_id) noexcept {
        return mouse_id == kTouchSynthesizedMouseId;
    }

    void reset() noexcept {
        mouse_active = false;
        mouse_max_dist_px = 0.0f;
        mouse_dragged = false;
        mouse_had_target = false;
        finger_active = false;
        finger_id = 0;
        finger_max_dist_px = 0.0f;
        finger_dragged = false;
        finger_had_target = false;
    }

    // Returns true ONLY for immediate locked-pointer desktop clicks with a target.
    // Unlocked presses & touch-synthesized mouse presses ALWAYS return false on down!
    [[nodiscard]] bool on_mouse_down(
        float x_px,
        float y_px,
        bool pointer_locked,
        bool has_target,
        bool is_touch_synthesized) noexcept
    {
        if (is_touch_synthesized) {
            return false;
        }
        if (pointer_locked) {
            mouse_active = false;
            mouse_dragged = false;
            mouse_max_dist_px = 0.0f;
            mouse_had_target = false;
            return has_target;
        }
        mouse_active = true;
        mouse_down_x = x_px;
        mouse_down_y = y_px;
        mouse_max_dist_px = 0.0f;
        mouse_dragged = false;
        mouse_had_target = has_target;
        return false;
    }

    void on_mouse_move(
        float x_px,
        float y_px,
        float rel_dx,
        float rel_dy,
        float tap_threshold_px = kDefaultTapMaxPx) noexcept
    {
        if (!mouse_active) return;
        const float dx = x_px - mouse_down_x;
        const float dy = y_px - mouse_down_y;
        const float abs_dist = std::hypot(dx, dy);
        const float step_dist = std::hypot(rel_dx, rel_dy);
        mouse_max_dist_px = std::fmax(mouse_max_dist_px, std::fmax(abs_dist, step_dist));
        if (mouse_max_dist_px >= tap_threshold_px) {
            mouse_dragged = true;
        }
    }

    [[nodiscard]] MouseReleaseOutcome on_mouse_up(
        float x_px,
        float y_px,
        bool has_target_now,
        bool touch_mode,
        bool is_touch_synthesized,
        float tap_threshold_px = kDefaultTapMaxPx) noexcept
    {
        if (is_touch_synthesized || !mouse_active) {
            return {};
        }
        const float dist = std::hypot(x_px - mouse_down_x, y_px - mouse_down_y);
        mouse_max_dist_px = std::fmax(mouse_max_dist_px, dist);
        const bool is_tap = !mouse_dragged && (mouse_max_dist_px < tap_threshold_px);
        const bool had_target = mouse_had_target;
        mouse_active = false;
        mouse_dragged = false;
        mouse_max_dist_px = 0.0f;
        mouse_had_target = false;
        if (!is_tap) {
            return {false, false};
        }
        // Desktop unlocked cursor (!touch_mode): clicking the 3D canvas ALWAYS locks
        // the pointer first and NEVER fires an immediate interaction on that click,
        // even when the crosshair happens to rest over a urinal/door/pickup/locker/NPC.
        if (!touch_mode) {
            return {false, true};
        }
        if (had_target || has_target_now) {
            return {true, false};
        }
        return {false, false};
    }

    void on_finger_down(int64_t id, float x_px, float y_px, bool has_target) noexcept {
        if (finger_active) return;
        finger_active = true;
        finger_id = id;
        finger_down_x = x_px;
        finger_down_y = y_px;
        finger_max_dist_px = 0.0f;
        finger_dragged = false;
        finger_had_target = has_target;
    }

    void on_finger_move(
        int64_t id,
        float x_px,
        float y_px,
        float dx_px,
        float dy_px,
        float tap_threshold_px = kDefaultTapMaxPx) noexcept
    {
        if (!finger_active || finger_id != id) return;
        const float dist = std::hypot(x_px - finger_down_x, y_px - finger_down_y);
        const float step = std::hypot(dx_px, dy_px);
        finger_max_dist_px = std::fmax(finger_max_dist_px, std::fmax(dist, step));
        if (finger_max_dist_px >= tap_threshold_px) {
            finger_dragged = true;
        }
    }

    [[nodiscard]] bool on_finger_up(
        int64_t id,
        float x_px,
        float y_px,
        bool has_target_now,
        float tap_threshold_px = kDefaultTapMaxPx) noexcept
    {
        if (!finger_active || finger_id != id) return false;
        const float dist = std::hypot(x_px - finger_down_x, y_px - finger_down_y);
        finger_max_dist_px = std::fmax(finger_max_dist_px, dist);
        const bool is_tap = !finger_dragged && (finger_max_dist_px < tap_threshold_px);
        const bool had_target = finger_had_target;
        finger_active = false;
        finger_id = 0;
        finger_dragged = false;
        finger_max_dist_px = 0.0f;
        finger_had_target = false;
        return is_tap && (had_target || has_target_now);
    }
};

struct SemanticInputFrame {
    InputMode mode{InputMode::Desktop};

    // Lobby locomotion & camera look
    float move_forward{0.0f};       // W/S or auto-walk [-1, 1]
    float move_strafe{0.0f};        // A/D in lobby [-1, 1]
    float look_delta_x{0.0f};       // Mouse dx or single-finger look swipe
    float look_delta_y{0.0f};       // Mouse dy or vertical aim drag

    // Aiming & dual-stream control (strictly separated axes!)
    float aim_delta_yaw{0.0f};      // Primary stream yaw delta (rad)
    float aim_delta_pitch{0.0f};    // Primary stream pitch delta (rad)
    float split_steer_axis{0.0f};   // Desktop Q/E or Touch 2nd-finger horizontal delta
    float slip_counter_axis{0.0f};  // Desktop A/D or Touch gyroscope tilt [-1, 1]
    float stance_lean_axis{0.0f};   // Desktop W/S lean forward (-1) / sniper back (+1)
    float pressure_throttle{1.0f};  // Scroll / LMB depth / Touch right-hand slider [0.55, 1.25]

    // Semantic discrete / hold actions
    bool hold_breath{false};        // RMB / LT / Touch breath button
    bool crouch_held{false};        // Left/Right Shift in Lobby & exterior exploration
    bool pulse_pressed{false};      // Space / Gamepad A / Touch tap: cough light, final drop, QTE, rush, push door
    bool secondary_pressed{false};  // RMB / Pull door / Alt interact
    bool interact_pressed{false};   // E key: interact with fixture OR open PianoRhythm on piano
    bool vehicle_toggle_pressed{false}; // F key (or mobile Enter/Exit Car button)
    bool vehicle_reset_pressed{false};  // R key: unstuck/upright car on nearest avenue centerline
    bool primary_click_pressed{false}; // LMB in Lobby: strikes individual piano key directly OR interacts with station
    bool rush_pressed{false};       // Rush sprint to selected urinal
    bool pause_pressed{false};      // Esc / Pause button
    bool pointer_lock_lost{false};  // Triggered when Web/Desktop loses Pointer Lock unexpectedly

    // 4-Lane Piano Rhythm Mini-Game discrete lane triggers (D, F, J, K / touch taps)
    std::array<bool, 4> piano_lane_pressed{false, false, false, false};

    // Click-to-approach urinal shortcut (-1 = none, 0..4 = urinal index)
    int8_t clicked_urinal_index{-1};
    // Diegetic lobby target clicks
    bool clicked_vending{false};
    bool clicked_mirror_settings{false};
    bool clicked_hygiene_board{false};
};

} // namespace gp
