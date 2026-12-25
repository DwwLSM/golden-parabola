#pragma once
// =============================================================================
// src/app/hud_renderer.hpp — Minimalist Zero-Alloc 2D HUD & Portrait Safe-Frame
// =============================================================================
// 1. State Invariants:
//    - Pre-allocated vertex array (`kMaxVerts = 4096`); ZERO heap allocations
//      per frame.
//    - Renders crisp geometric indicators: Hold-It Tension bar, Embarrassment
//      gauge, Style Meter, Acoustic Masking pulse banner, Sneeze edge-shrink
//      vignette, Final Drop rhythm ring, and F9 / --portrait 9:16 safe-frame.
// 2. Ownership & Boundaries:
//    - Consumes SessionSnapshot (read-only) and submits 2D triangles to
//      `rhi::IRenderBackend::draw_hud_triangles()`.
// 3. Concurrency & Performance Contract:
//    - Main render thread only; O(1) vertex emission (< 0.05 ms/frame).
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT clutter the aiming viewport with bulky opaque menu boxes.
// =============================================================================

#include "core/game_session.hpp"
#include "core/math.hpp"
#include "rhi/rhi.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace gp::app {

class HudRenderer {
public:
    static constexpr std::size_t kMaxVerts = 4096;

    // Shared CSS top-offset helper so Web HUD layout and WebGL 2D gauges stay 100% synchronized
    [[nodiscard]] static constexpr float compute_web_bar_top_css(float top_inset_css) noexcept {
        const float padded = top_inset_css + 10.0f;
        return padded > 64.0f ? padded : 64.0f;
    }

    void build_and_draw(
        rhi::IRenderBackend& rhi,
        const SessionSnapshot& snap,
        int vp_w,
        int vp_h,
        bool portrait_safe_preview,
        float time_sec,
        float perfect_flash = 0.0f,
        float dpi_scale = 1.0f,
        float top_inset_css = 54.0f) noexcept
    {
        count_ = 0;
        const float w = static_cast<float>(vp_w > 0 ? vp_w : 1);
        const float h = static_cast<float>(vp_h > 0 ? vp_h : 1);
        const float s = clamp_val(dpi_scale, 0.75f, 4.0f);

        // 0. Perfect Final Drop golden celebratory flash!
        if (perfect_flash > 0.01f) {
            const float a = clamp_val(perfect_flash, 0.0f, 1.0f);
            const Vec4 g{1.0f, 0.88f, 0.30f, a * 0.28f};
            add_rect(0, 0, w, h, g);
            const float b = (18.0f + a * 26.0f) * s;
            const Vec4 edge{1.0f, 0.90f, 0.35f, a * 0.55f};
            add_rect(0, 0, w, b, edge);
            add_rect(0, h - b, w, b, edge);
            add_rect(0, b, b, h - 2.0f * b, edge);
            add_rect(w - b, b, b, h - 2.0f * b, edge);
        }

        // 1. Sneeze Telegraph edge-shrink vignette (comedic "Ah... ah..." squeeze!)
        if (snap.sneeze_telegraphing) {
            const float pulse = 1.0f - clamp_val(snap.sneeze_countdown / 1.2f, 0.0f, 1.0f);
            const float border = (26.0f + pulse * 58.0f) * s;
            const Vec4 vig{0.98f, 0.84f, 0.25f, 0.20f + pulse * 0.25f};
            add_rect(0, 0, w, border, vig);
            add_rect(0, h - border, w, border, vig);
            add_rect(0, border, border, h - 2.0f * border, vig);
            add_rect(w - border, border, border, h - 2.0f * border, vig);
        }

        // 2. Top-left: Hold-It Tension gauge (Lobby / Approach) or Remaining Flow tau (Aiming)
        //    All gauge metrics are DPI-scaled by `s` (framebuffer_px / css_px) so 1.0x–2.0x HiDPI
        //    displays always place WebGL gauges cleanly BELOW HTML #hud-top pills with zero overlap!
        const float bar_w = clamp_val(w * 0.22f, 140.0f * s, 260.0f * s);
        const float bar_h = 14.0f * s;
        const float b1 = 1.0f * s;
        const float b2 = 2.0f * s;
#if defined(__EMSCRIPTEN__) || defined(GP_PLATFORM_WEB)
        const float pad = 16.0f * s;
        const float bar_top_css = compute_web_bar_top_css(top_inset_css);
        const float bar_top = bar_top_css * s;
#else
        (void)top_inset_css;
        const float pad = 22.0f * s;
        const float bar_top = pad;
#endif

        if (snap.beat == GameBeat::Lobby || snap.beat == GameBeat::Approach ||
            snap.beat == GameBeat::MirrorSettings || snap.beat == GameBeat::HygieneBoard ||
            snap.beat == GameBeat::VendingMachine) {
#if !defined(__EMSCRIPTEN__) && !defined(GP_PLATFORM_WEB)
            const Vec4 bg{0.10f, 0.14f, 0.12f, 0.78f};
            const float pulse = 0.65f + 0.35f * std::sin(time_sec * 16.0f);
            Vec4 fill{0.96f, 0.78f, 0.20f, 0.92f};
            float frac = snap.hold_it_tension;
            if (snap.hold_it_stage == HoldItStage::WetPants) {
                fill = {0.32f, 0.84f, 0.96f, 0.94f};
                frac = 1.0f;
            } else if (snap.hold_it_pause_remaining > 0.05f) {
                fill = {0.26f, 0.92f, 0.96f, 0.95f};
                if (snap.hold_it_stage == HoldItStage::Trembling) {
                    frac = clamp_val(snap.tremble_remaining_sec / 10.0f, 0.0f, 1.0f);
                }
            } else if (snap.hold_it_stage == HoldItStage::Trembling) {
                fill = {1.0f, 0.18f, 0.16f, 0.65f + 0.35f * pulse};
                frac = clamp_val(snap.tremble_remaining_sec / 10.0f, 0.0f, 1.0f);
            } else if (snap.hold_it_tension > 0.75f) {
                fill = {0.98f, 0.24f * pulse, 0.18f, 0.96f};
            } else if (snap.hold_it_rate_scale < 0.99f) {
                fill = {0.42f, 0.92f, 0.62f, 0.94f};
            }
            add_rect(pad, bar_top, bar_w, bar_h, bg);
            add_rect(pad + b2, bar_top + b2, (bar_w - 2.0f * b2) * frac, bar_h - 2.0f * b2, fill);
#endif
        } else if (snap.beat == GameBeat::Aiming || snap.beat == GameBeat::FinalDrop) {
            // Remaining Volume (tau) + Breath Hold stamina strip
            add_rect(pad, bar_top, bar_w, bar_h, {0.10f, 0.14f, 0.12f, 0.72f});
            add_rect(pad + b2, bar_top + b2, (bar_w - 2.0f * b2) * snap.tau_remaining, bar_h - 2.0f * b2, {0.98f, 0.84f, 0.22f, 0.94f});
            // Breath stamina directly underneath
            add_rect(pad, bar_top + 20.0f * s, bar_w * 0.72f, 7.0f * s, {0.10f, 0.14f, 0.12f, 0.65f});
            add_rect(pad + b1, bar_top + 21.0f * s, (bar_w * 0.72f - 2.0f * b1) * snap.breath_remaining, 5.0f * s, {0.42f, 0.86f, 0.96f, 0.90f});
        }

        // 3. Top-right: Social Embarrassment gauge + Style Meter gauge
        const float rx = w - pad - bar_w;
        add_rect(rx, bar_top, bar_w, bar_h, {0.10f, 0.14f, 0.12f, 0.72f});
        const float emb_n = clamp_val(snap.embarrassment / 100.0f, 0.0f, 1.0f);
        add_rect(rx + b2, bar_top + b2, (bar_w - 2.0f * b2) * emb_n, bar_h - 2.0f * b2,
                 emb_n > 0.70f ? Vec4{0.96f, 0.22f, 0.22f, 0.95f} : Vec4{0.92f, 0.56f, 0.26f, 0.90f});

        // Style Meter bar underneath
        add_rect(rx, bar_top + 20.0f * s, bar_w, 9.0f * s, {0.10f, 0.14f, 0.12f, 0.65f});
        add_rect(rx + b1, bar_top + 21.0f * s, (bar_w - 2.0f * b1) * (snap.style_gauge / 100.0f), 7.0f * s, {0.98f, 0.86f, 0.28f, 0.95f});

        // 4. Acoustic Masking Window Indicator (Center-top pulse bar cleanly below #hud-top on Web)
        if (snap.beat == GameBeat::Aiming && snap.acoustics.masking_phase != MaskingPhase::Inactive) {
            const float mw = clamp_val(w * 0.34f, 200.0f * s, 380.0f * s);
            const float mx = (w - mw) * 0.5f;
            const float pulse = 0.78f + 0.22f * std::sin(time_sec * 16.0f);
            Vec4 col{0.98f, 0.82f, 0.18f, 0.90f * pulse};
            if (snap.acoustics.masking_phase == MaskingPhase::Telegraph) {
                col = {0.42f, 0.88f, 0.96f, 0.78f};
            } else if (snap.acoustics.masking_phase == MaskingPhase::Fading) {
                col = {0.98f, 0.42f, 0.18f, 0.92f * pulse};
            }
            add_rect(mx, bar_top, mw, 14.0f * s, col);
        }

        // 5. Center Minimalist Reticle & Decibel Arc during Lobby / Aiming / Final Drop
        const float cx = w * 0.5f;
        const float cy = h * 0.5f;
        if (snap.beat == GameBeat::Lobby) {
            const bool holding = (snap.held_tissue != HeldTissueState::None);
            const bool hovering = (snap.hovered_target != LobbyTarget::None);
            Vec4 dot_col = hovering ? Vec4{0.98f, 0.84f, 0.24f, 0.95f} : Vec4{0.88f, 0.94f, 0.90f, 0.55f};
            if (holding) {
                dot_col = (snap.held_tissue == HeldTissueState::Wet)
                    ? Vec4{0.46f, 0.92f, 0.98f, 0.96f}
                    : Vec4{0.99f, 0.99f, 0.95f, 0.96f};
            }
            const float r = ((hovering || holding) ? 4.5f : 2.5f) * s;
            add_rect(cx - r, cy - r, r * 2.0f, r * 2.0f, dot_col);
            if (hovering || holding) {
                add_arc(cx, cy, 11.0f * s, 13.5f * s, 0.0f, kTwoPi, 20, dot_col);
            }
        } else if (snap.beat == GameBeat::Aiming) {
            // Subtle crosshair
            const bool quiet = snap.acoustics.penalized_db <= 54.0f;
            const Vec4 ret_col = quiet ? Vec4{0.34f, 0.96f, 0.54f, 0.85f} : Vec4{0.98f, 0.40f, 0.24f, 0.90f};
            add_rect(cx - 10.0f * s, cy - 1.5f * s, 20.0f * s, 3.0f * s, ret_col);
            add_rect(cx - 1.5f * s, cy - 10.0f * s, 3.0f * s, 20.0f * s, ret_col);

            // Live dB Exposure Arc right around reticle
            const float db_norm = clamp_val((snap.acoustics.penalized_db - 28.0f) / 60.0f, 0.0f, 1.0f);
            add_arc(cx, cy, 28.0f * s, 33.0f * s, -kPi * 0.75f, -kPi * 0.75f + kPi * 1.5f * db_norm, 20, ret_col);

            // Chatty Boss QTE or Side-Eye Peeker flash bar
            if (snap.boss_qte_active) {
                add_rect(cx - 80.0f * s, cy + 52.0f * s, 160.0f * s * clamp_val(snap.boss_qte_timer / 2.0f, 0.0f, 1.0f), 10.0f * s,
                         {0.32f, 0.88f, 0.98f, 0.92f});
            }
            if (snap.side_eye_active) {
                add_rect(cx - 65.0f * s, cy - 58.0f * s, 130.0f * s, 8.0f * s, {0.98f, 0.24f, 0.24f, 0.90f});
            }
        } else if (snap.beat == GameBeat::FinalDrop) {
            // 1:1 Synced Final Drop Ring: outer shrinking yellow ring touches fixed green ring at exact phase == 1.0!
            if (snap.final_drop_verdict == FinalDropVerdict::Pending) {
                const float p = snap.final_drop_ring_phase;
                float r_out_ring = 36.0f * s;
                Vec4 ring_col{0.98f, 0.84f, 0.24f, 0.95f};
                if (p <= 1.0f) {
                    r_out_ring = lerp_f(92.0f * s, 36.0f * s, p);
                    if (p >= 0.84f) ring_col = {0.72f, 1.0f, 0.34f, 0.98f};
                } else {
                    const float over = clamp_val((p - 1.0f) / 0.35f, 0.0f, 1.0f);
                    r_out_ring = lerp_f(36.0f * s, 20.0f * s, over);
                    ring_col = {0.98f, 0.36f, 0.22f, 0.94f};
                }
                // Fixed green target ring (exact match radius = 36.0f * s)
                add_arc(cx, cy, 33.5f * s, 38.5f * s, 0.0f, kTwoPi, 32, {0.28f, 0.96f, 0.52f, 0.90f});
                // Shrinking synced timing ring
                add_arc(cx, cy, r_out_ring - 2.5f * s, r_out_ring + 2.5f * s, 0.0f, kTwoPi, 36, ring_col);
            } else if (snap.final_drop_verdict == FinalDropVerdict::Perfect) {
                const float pop = 1.0f + 0.18f * std::sin(time_sec * 24.0f);
                add_arc(cx, cy, 34.0f * s * pop, 44.0f * s * pop, 0.0f, kTwoPi, 32, {1.0f, 0.88f, 0.22f, 0.98f});
            } else {
                add_arc(cx, cy, 30.0f * s, 39.0f * s, 0.0f, kTwoPi, 28, {0.98f, 0.24f, 0.20f, 0.95f});
            }
        } else if (snap.beat == GameBeat::ExitFaucet || snap.beat == GameBeat::ExitStealthWash || snap.beat == GameBeat::ExitDoor) {
            // Beat 4 micro-game progress strip
            const float pw = 220.0f * s;
            add_rect(cx - pw * 0.5f, h - 72.0f * s, pw, 14.0f * s, {0.10f, 0.14f, 0.12f, 0.78f});
            const Vec4 col = snap.stealth_passerby_looking ? Vec4{0.96f, 0.26f, 0.24f, 0.94f} : Vec4{0.34f, 0.94f, 0.54f, 0.94f};
            add_rect(cx - pw * 0.5f + b2, h - 70.0f * s, (pw - 2.0f * b2) * snap.exit_progress, 10.0f * s, col);
        }

        // 5b. Top-of-Screen Stream-Gesture Rhythm Track (← ↑ ↓ → V ∧ O) during Speaker Music Aiming!
        if (snap.beat == GameBeat::Aiming && snap.speaker_music_active) {
            const float lane_w = clamp_val(w * 0.38f, 320.0f * s, 480.0f * s);
            const float lane_h = 46.0f * s;
            const float lx = (w - lane_w) * 0.5f;
#if defined(__EMSCRIPTEN__) || defined(GP_PLATFORM_WEB)
            const float ly = (bar_top_css + 34.0f) * s;
#else
            const float ly = 86.0f * s;
#endif
            const float hit_x = lx + 42.0f * s;
            const float mid_y = ly + lane_h * 0.5f;

            // Sleek dark translucent track rail + glowing musical beat pulse
            add_rect(lx, ly, lane_w, lane_h, {0.06f, 0.09f, 0.11f, 0.82f});
            add_rect(lx, ly, lane_w, 2.0f * s, {0.36f, 0.92f, 0.98f, 0.75f});
            add_rect(lx, ly + lane_h - 2.0f * s, lane_w, 2.0f * s, {0.98f, 0.80f, 0.24f, 0.75f});
            add_rect(hit_x, mid_y - 1.5f * s, lane_w - 58.0f * s, 3.0f * s, {0.72f, 0.88f, 0.92f, 0.22f});

            // Glowing Judgment Ring on the left of the lane
            const float beat_p = 0.75f + 0.25f * std::sin(time_sec * 13.0f);
            Vec4 jcol{1.0f, 0.86f, 0.24f, 0.95f * beat_p};
            if (snap.gesture_verdict_timer > 0.0f) {
                if (snap.gesture_verdict == RhythmVerdict::Perfect) jcol = {0.32f, 1.0f, 0.60f, 1.0f};
                else if (snap.gesture_verdict == RhythmVerdict::Great) jcol = {0.36f, 0.92f, 1.0f, 1.0f};
                else if (snap.gesture_verdict == RhythmVerdict::Miss) jcol = {0.98f, 0.28f, 0.24f, 1.0f};
            }
            add_arc(hit_x, mid_y, 16.0f * s, 20.5f * s, 0.0f, kTwoPi, 24, jcol);

            // Scrolling Gesture Chips with crisp geometric vector symbols (← ↑ ↓ → V ∧ O)!
            const float travel = lane_w - 66.0f * s;
            for (uint8_t i = 0; i < snap.gesture_prompt_count && i < AimGestureTrack::kMaxVisible; ++i) {
                const auto& gp_n = snap.gesture_prompts[i];
                const float nx = hit_x + gp_n.lane_pos * travel;
                if (nx < lx + 12.0f * s || nx > lx + lane_w - 14.0f * s) continue;
                const bool missed = (gp_n.state == 3u);
                Vec4 chip_bg = missed ? Vec4{0.34f, 0.12f, 0.12f, 0.70f}
                                      : gesture_chip_color(gp_n.gesture);
                add_rect(nx - 17.0f * s, mid_y - 17.0f * s, 34.0f * s, 34.0f * s, chip_bg);
                add_rect(nx - 15.0f * s, mid_y - 15.0f * s, 30.0f * s, 30.0f * s, {0.08f, 0.11f, 0.13f, 0.90f});
                draw_gesture_glyph(nx, mid_y, 10.0f * s, gp_n.gesture,
                                   missed ? Vec4{0.75f, 0.40f, 0.40f, 0.85f} : Vec4{0.99f, 0.99f, 0.96f, 1.0f},
                                   1.9f * s);
            }
        }

        // 6. Portrait 9:16 Safe-Frame Preview (Desktop F9 or --portrait flag for future Android UI check!)
        if (portrait_safe_preview && w > h * 0.60f) {
            const float p_w = h * (9.0f / 16.0f);
            const float side = (w - p_w) * 0.5f;
            const Vec4 mask_c{0.02f, 0.04f, 0.03f, 0.72f};
            add_rect(0.0f, 0.0f, side, h, mask_c);
            add_rect(w - side, 0.0f, side, h, mask_c);
            // Safe-area notch & home indicator guides
            const Vec4 guide{0.35f, 0.95f, 0.55f, 0.75f};
            add_rect(side, 0.0f, 2.0f * s, h, guide);
            add_rect(w - side - 2.0f * s, 0.0f, 2.0f * s, h, guide);
            add_rect(side + 12.0f * s, 44.0f * s, p_w - 24.0f * s, 2.0f * s, {0.98f, 0.82f, 0.22f, 0.65f});
            add_rect(side + 12.0f * s, h - 34.0f * s, p_w - 24.0f * s, 2.0f * s, {0.98f, 0.82f, 0.22f, 0.65f});
        }

        rhi.draw_hud_triangles({verts_.data(), count_}, vp_w, vp_h);
    }

private:
    void push_tri(Vec2 a, Vec2 b, Vec2 c, Vec4 col) noexcept {
        if (count_ + 3u > kMaxVerts) return;
        verts_[count_++] = {a, col};
        verts_[count_++] = {b, col};
        verts_[count_++] = {c, col};
    }

    void add_rect(float x, float y, float w, float h, Vec4 col) noexcept {
        if (w <= 0.0f || h <= 0.0f) return;
        push_tri({x, y}, {x + w, y}, {x + w, y + h}, col);
        push_tri({x, y}, {x + w, y + h}, {x, y + h}, col);
    }

    void add_arc(float cx, float cy, float r_in, float r_out, float a0, float a1, int segs, Vec4 col) noexcept {
        for (int i = 0; i < segs; ++i) {
            const float t0 = a0 + (a1 - a0) * (static_cast<float>(i) / static_cast<float>(segs));
            const float t1 = a0 + (a1 - a0) * (static_cast<float>(i + 1) / static_cast<float>(segs));
            const Vec2 p0{cx + std::cos(t0) * r_in,  cy + std::sin(t0) * r_in};
            const Vec2 p1{cx + std::cos(t0) * r_out, cy + std::sin(t0) * r_out};
            const Vec2 p2{cx + std::cos(t1) * r_out, cy + std::sin(t1) * r_out};
            const Vec2 p3{cx + std::cos(t1) * r_in,  cy + std::sin(t1) * r_in};
            push_tri(p0, p1, p2, col);
            push_tri(p0, p2, p3, col);
        }
    }

    static Vec4 gesture_chip_color(StreamGesture g) noexcept {
        switch (g) {
            case StreamGesture::Left:
            case StreamGesture::Right:  return {0.28f, 0.86f, 0.98f, 0.96f};
            case StreamGesture::Up:
            case StreamGesture::Down:   return {0.36f, 0.94f, 0.56f, 0.96f};
            case StreamGesture::Vee:
            case StreamGesture::Caret:  return {0.98f, 0.78f, 0.22f, 0.96f};
            case StreamGesture::Circle: return {0.98f, 0.42f, 0.78f, 0.96f};
            default:                    return {0.75f, 0.82f, 0.80f, 0.90f};
        }
    }

    void add_thick_line(Vec2 a, Vec2 b, float half_t, Vec4 col) noexcept {
        const Vec2 d{b.x - a.x, b.y - a.y};
        const float len = std::sqrt(d.x * d.x + d.y * d.y);
        if (len < 1e-4f) return;
        const Vec2 p{(-d.y / len) * half_t, (d.x / len) * half_t};
        push_tri({a.x - p.x, a.y - p.y}, {b.x - p.x, b.y - p.y}, {b.x + p.x, b.y + p.y}, col);
        push_tri({a.x - p.x, a.y - p.y}, {b.x + p.x, b.y + p.y}, {a.x + p.x, a.y + p.y}, col);
    }

    // Razor-sharp vector icons for all 7 parabola gestures (← ↑ ↓ → V ∧ O)!
    void draw_gesture_glyph(float cx, float cy, float r, StreamGesture g, Vec4 col, float half_thick = 1.9f) noexcept {
        const float t = half_thick;
        switch (g) {
            case StreamGesture::Left:
                add_thick_line({cx + r, cy}, {cx - r, cy}, t, col);
                add_thick_line({cx - r, cy}, {cx - r * 0.2f, cy - r * 0.65f}, t, col);
                add_thick_line({cx - r, cy}, {cx - r * 0.2f, cy + r * 0.65f}, t, col);
                break;
            case StreamGesture::Right:
                add_thick_line({cx - r, cy}, {cx + r, cy}, t, col);
                add_thick_line({cx + r, cy}, {cx + r * 0.2f, cy - r * 0.65f}, t, col);
                add_thick_line({cx + r, cy}, {cx + r * 0.2f, cy + r * 0.65f}, t, col);
                break;
            case StreamGesture::Up:
                add_thick_line({cx, cy + r}, {cx, cy - r}, t, col);
                add_thick_line({cx, cy - r}, {cx - r * 0.65f, cy - r * 0.2f}, t, col);
                add_thick_line({cx, cy - r}, {cx + r * 0.65f, cy - r * 0.2f}, t, col);
                break;
            case StreamGesture::Down:
                add_thick_line({cx, cy - r}, {cx, cy + r}, t, col);
                add_thick_line({cx, cy + r}, {cx - r * 0.65f, cy + r * 0.2f}, t, col);
                add_thick_line({cx, cy + r}, {cx + r * 0.65f, cy + r * 0.2f}, t, col);
                break;
            case StreamGesture::Vee:
                add_thick_line({cx - r * 0.78f, cy - r * 0.72f}, {cx, cy + r * 0.78f}, t * 1.05f, col);
                add_thick_line({cx, cy + r * 0.78f}, {cx + r * 0.78f, cy - r * 0.72f}, t * 1.05f, col);
                break;
            case StreamGesture::Caret:
                add_thick_line({cx - r * 0.78f, cy + r * 0.72f}, {cx, cy - r * 0.78f}, t * 1.05f, col);
                add_thick_line({cx, cy - r * 0.78f}, {cx + r * 0.78f, cy + r * 0.72f}, t * 1.05f, col);
                break;
            case StreamGesture::Circle:
                add_arc(cx, cy, r * 0.56f, r * 0.94f, 0.0f, kTwoPi, 16, col);
                break;
            default:
                break;
        }
    }

    std::array<rhi::Vertex2D, kMaxVerts> verts_{};
    std::size_t count_{0};
};

} // namespace gp::app
