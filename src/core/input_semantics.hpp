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
#include <cstdint>

namespace gp {

enum class InputMode : uint8_t {
    Desktop = 0,
    Touch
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
    bool pulse_pressed{false};      // Space / Gamepad A / Touch tap: cough light, final drop, QTE, rush, push door
    bool secondary_pressed{false};  // RMB / Pull door / Alt interact
    bool interact_pressed{false};   // E key: interact with fixture OR open PianoRhythm on piano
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
