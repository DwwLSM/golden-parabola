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

    void build_and_draw(
        rhi::IRenderBackend& rhi,
        const SessionSnapshot& snap,
        int vp_w,
        int vp_h,
        bool portrait_safe_preview,
        float time_sec,
        float perfect_flash = 0.0f) noexcept
    {
        count_ = 0;
        const float w = static_cast<float>(vp_w > 0 ? vp_w : 1);
        const float h = static_cast<float>(vp_h > 0 ? vp_h : 1);

        // 0. Perfect Final Drop golden celebratory flash!
        if (perfect_flash > 0.01f) {
            const float a = clamp_val(perfect_flash, 0.0f, 1.0f);
            const Vec4 g{1.0f, 0.88f, 0.30f, a * 0.28f};
            add_rect(0, 0, w, h, g);
            const float b = 18.0f + a * 26.0f;
            const Vec4 edge{1.0f, 0.90f, 0.35f, a * 0.55f};
            add_rect(0, 0, w, b, edge);
            add_rect(0, h - b, w, b, edge);
            add_rect(0, b, b, h - 2.0f * b, edge);
            add_rect(w - b, b, b, h - 2.0f * b, edge);
        }

        // 1. Sneeze Telegraph edge-shrink vignette (comedic "Ah... ah..." squeeze!)
        if (snap.sneeze_telegraphing) {
            const float pulse = 1.0f - clamp_val(snap.sneeze_countdown / 1.2f, 0.0f, 1.0f);
            const float border = 26.0f + pulse * 58.0f;
            const Vec4 vig{0.98f, 0.84f, 0.25f, 0.20f + pulse * 0.25f};
            add_rect(0, 0, w, border, vig);
            add_rect(0, h - border, w, border, vig);
            add_rect(0, border, border, h - 2.0f * border, vig);
            add_rect(w - border, border, border, h - 2.0f * border, vig);
        }

        // 2. Top-left: Hold-It Tension gauge (Lobby / Approach) or Remaining Flow tau (Aiming)
        //    On Web, #hud-top sits at y=12..48px and #hud-hold-wrap renders the crisp Hold-It gauge cleanly below it.
        const float bar_w = clamp_val(w * 0.22f, 140.0f, 260.0f);
        const float bar_h = 14.0f;
        const float pad = 22.0f;
#if defined(__EMSCRIPTEN__) || defined(GP_PLATFORM_WEB)
        const float bar_top = 60.0f;
#else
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
            } else if (snap.hold_it_stage == HoldItStage::Trembling) {
                fill = {1.0f, 0.18f, 0.16f, 0.65f + 0.35f * pulse};
                frac = clamp_val(snap.tremble_remaining_sec / 10.0f, 0.0f, 1.0f);
            } else if (snap.hold_it_tension > 0.75f) {
                fill = {0.98f, 0.24f * pulse, 0.18f, 0.96f};
            }
            add_rect(pad, bar_top, bar_w, bar_h, bg);
            add_rect(pad + 2, bar_top + 2, (bar_w - 4) * frac, bar_h - 4, fill);
#endif
        } else if (snap.beat == GameBeat::Aiming || snap.beat == GameBeat::FinalDrop) {
            // Remaining Volume (tau) + Breath Hold stamina strip
            add_rect(pad, bar_top, bar_w, bar_h, {0.10f, 0.14f, 0.12f, 0.72f});
            add_rect(pad + 2, bar_top + 2, (bar_w - 4) * snap.tau_remaining, bar_h - 4, {0.98f, 0.84f, 0.22f, 0.94f});
            // Breath stamina directly underneath
            add_rect(pad, bar_top + 20.0f, bar_w * 0.72f, 7.0f, {0.10f, 0.14f, 0.12f, 0.65f});
            add_rect(pad + 1, bar_top + 21.0f, (bar_w * 0.72f - 2) * snap.breath_remaining, 5.0f, {0.42f, 0.86f, 0.96f, 0.90f});
        }

        // 3. Top-right: Social Embarrassment gauge + Style Meter gauge
        const float rx = w - pad - bar_w;
        add_rect(rx, bar_top, bar_w, bar_h, {0.10f, 0.14f, 0.12f, 0.72f});
        const float emb_n = clamp_val(snap.embarrassment / 100.0f, 0.0f, 1.0f);
        add_rect(rx + 2, bar_top + 2, (bar_w - 4) * emb_n, bar_h - 4,
                 emb_n > 0.70f ? Vec4{0.96f, 0.22f, 0.22f, 0.95f} : Vec4{0.92f, 0.56f, 0.26f, 0.90f});

        // Style Meter bar underneath
        add_rect(rx, bar_top + 20.0f, bar_w, 9.0f, {0.10f, 0.14f, 0.12f, 0.65f});
        add_rect(rx + 1, bar_top + 21.0f, (bar_w - 2) * (snap.style_gauge / 100.0f), 7.0f, {0.98f, 0.86f, 0.28f, 0.95f});

        // 4. Acoustic Masking Window Indicator (Center-top pulse bar)
        if (snap.beat == GameBeat::Aiming && snap.acoustics.masking_phase != MaskingPhase::Inactive) {
            const float mw = clamp_val(w * 0.34f, 200.0f, 380.0f);
            const float mx = (w - mw) * 0.5f;
            const float pulse = 0.78f + 0.22f * std::sin(time_sec * 16.0f);
            Vec4 col{0.98f, 0.82f, 0.18f, 0.90f * pulse};
            if (snap.acoustics.masking_phase == MaskingPhase::Telegraph) {
                col = {0.42f, 0.88f, 0.96f, 0.78f};
            } else if (snap.acoustics.masking_phase == MaskingPhase::Fading) {
                col = {0.98f, 0.42f, 0.18f, 0.92f * pulse};
            }
            add_rect(mx, pad, mw, 16.0f, col);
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
            const float r = (hovering || holding) ? 4.5f : 2.5f;
            add_rect(cx - r, cy - r, r * 2.0f, r * 2.0f, dot_col);
            if (hovering || holding) {
                add_arc(cx, cy, 11.0f, 13.5f, 0.0f, kTwoPi, 20, dot_col);
            }
        } else if (snap.beat == GameBeat::Aiming) {
            // Subtle crosshair
            const bool quiet = snap.acoustics.penalized_db <= 54.0f;
            const Vec4 ret_col = quiet ? Vec4{0.34f, 0.96f, 0.54f, 0.85f} : Vec4{0.98f, 0.40f, 0.24f, 0.90f};
            add_rect(cx - 10.0f, cy - 1.5f, 20.0f, 3.0f, ret_col);
            add_rect(cx - 1.5f, cy - 10.0f, 3.0f, 20.0f, ret_col);

            // Live dB Exposure Arc right around reticle
            const float db_norm = clamp_val((snap.acoustics.penalized_db - 28.0f) / 60.0f, 0.0f, 1.0f);
            add_arc(cx, cy, 28.0f, 33.0f, -kPi * 0.75f, -kPi * 0.75f + kPi * 1.5f * db_norm, 20, ret_col);

            // Chatty Boss QTE or Side-Eye Peeker flash bar
            if (snap.boss_qte_active) {
                add_rect(cx - 80.0f, cy + 52.0f, 160.0f * clamp_val(snap.boss_qte_timer / 2.0f, 0.0f, 1.0f), 10.0f,
                         {0.32f, 0.88f, 0.98f, 0.92f});
            }
            if (snap.side_eye_active) {
                add_rect(cx - 65.0f, cy - 58.0f, 130.0f, 8.0f, {0.98f, 0.24f, 0.24f, 0.90f});
            }
        } else if (snap.beat == GameBeat::FinalDrop) {
            // Expanding/contracting Final Drop rhythm ring
            const float r = 24.0f + (1.0f - snap.final_drop_ring_phase) * 58.0f;
            add_arc(cx, cy, r, r + 5.0f, 0.0f, kTwoPi, 32, {0.98f, 0.84f, 0.24f, 0.92f});
            add_arc(cx, cy, 34.0f, 37.0f, 0.0f, kTwoPi, 24, {0.32f, 0.96f, 0.56f, 0.80f});
        } else if (snap.beat == GameBeat::ExitFaucet || snap.beat == GameBeat::ExitStealthWash || snap.beat == GameBeat::ExitDoor) {
            // Beat 4 micro-game progress strip
            const float pw = 220.0f;
            add_rect(cx - pw * 0.5f, h - 72.0f, pw, 14.0f, {0.10f, 0.14f, 0.12f, 0.78f});
            const Vec4 col = snap.stealth_passerby_looking ? Vec4{0.96f, 0.26f, 0.24f, 0.94f} : Vec4{0.34f, 0.94f, 0.54f, 0.94f};
            add_rect(cx - pw * 0.5f + 2, h - 70.0f, (pw - 4) * snap.exit_progress, 10.0f, col);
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
            add_rect(side, 0.0f, 2.0f, h, guide);
            add_rect(w - side - 2.0f, 0.0f, 2.0f, h, guide);
            add_rect(side + 12.0f, 44.0f, p_w - 24.0f, 2.0f, {0.98f, 0.82f, 0.22f, 0.65f});
            add_rect(side + 12.0f, h - 34.0f, p_w - 24.0f, 2.0f, {0.98f, 0.82f, 0.22f, 0.65f});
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

    std::array<rhi::Vertex2D, kMaxVerts> verts_{};
    std::size_t count_{0};
};

} // namespace gp::app
