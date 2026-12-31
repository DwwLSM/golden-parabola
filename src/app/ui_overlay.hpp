#pragma once
// =============================================================================
// src/app/ui_overlay.hpp — Flagship Desktop In-Viewport HUD, Menus & Art Card UI
// =============================================================================
// 1. State Invariants:
//    - Renders 100% inside the OpenGL viewport using FontAtlasRenderer
//      (`assets/fonts/gp_ui_subset.ttf`) + solid 2D quads + Exhibition Card
//      RGBA8 TextureHandle — ZERO OS title-bar fallback and ZERO Dear ImGui
//      dependency (works identically in Release windowed and F11 fullscreen).
//    - All buttons, sliders, and panels are both mouse-clickable and keyboard-
//      friendly; UI actions emit clean DesktopUiActions processed by main.cpp.
// 2. Ownership & Boundaries:
//    - Owned on heap inside AppState; reads GameSession + LocalizationCatalog
//      and submits triangles to rhi::IRenderBackend.
// 3. Concurrency & Performance Contract:
//    - Main render thread only; pre-reserved solid quad buffer and fixed 6-slot
//      floating combo popup pool keep frame time < 0.3 ms.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER display raw internal IDs (`tap_water`) to players; always resolve
//      through LocalizationCatalog.
//    - NEVER leave any modal button unimplemented or silently no-op.
// =============================================================================

#include "app/font_atlas.hpp"
#include "core/game_session.hpp"
#include "core/math.hpp"
#include "rhi/rhi.hpp"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp::app {

struct UiPointerState {
    float mouse_x{0.0f};
    float mouse_y{0.0f};
    bool mouse_down{false};
    bool mouse_clicked{false};
};

struct DesktopUiActions {
    bool resume_clicked{false};
    bool restart_round_clicked{false};
    bool open_mirror_clicked{false};
    bool toggle_fullscreen_clicked{false};
    bool quit_clicked{false};
    bool close_modal_clicked{false};
    bool daily_toilet_clicked{false};
    bool save_card_clicked{false};
    bool next_round_clicked{false};
    bool rescue_clicked{false};
    std::string select_drink_id;
    std::string select_locale_id;
    std::string select_skin_id;
    std::string select_theme_id;
    bool volumes_changed{false};
    float new_master_vol{0.85f};
    float new_bgm_vol{0.65f};
    float new_sfx_vol{0.90f};
    bool sensitivity_changed{false};
    float new_sensitivity{1.0f};
    int8_t piano_select_song{-1};
    std::array<bool, 4> piano_lane_clicked{false, false, false, false};
    // Phase 4: In-Game Dev Console Actions
    std::string dev_console_cmd;
    bool dev_console_close_clicked{false};
};

struct DesktopDevConsoleView {
    bool open{false};
    std::string_view input_buffer;
    std::span<const std::string> log_lines;
};

class DesktopUiOverlay {
public:
    void init(rhi::IRenderBackend& rhi, const std::string& subset_font_path) {
        (void)font_.init(rhi, subset_font_path);
        solid_verts_.reserve(4096);
        // Placeholder 1x1 texture for exhibition card until first round completes
        const uint8_t px[4] = {244, 241, 232, 255};
        card_tex_ = rhi.create_texture_rgba8(1, 1, px, true);
    }

    void push_toast(std::string text, float duration_sec = 2.4f) {
        toast_text_ = std::move(text);
        toast_timer_ = duration_sec;
    }

    void push_combo_popup(std::string text, Vec4 color) {
        auto& p = popups_[popup_cursor_];
        popup_cursor_ = (popup_cursor_ + 1u) % popups_.size();
        p.text = std::move(text);
        p.color = color;
        p.life = 1.65f;
        p.max_life = 1.65f;
    }

    void trigger_rank_bounce() noexcept {
        rank_bounce_ = 1.0f;
    }

    void tick_animations(float dt, const GameSession& session, const LocalizationCatalog& loc) {
        if (toast_timer_ > 0.0f) toast_timer_ = std::fmax(0.0f, toast_timer_ - dt);
        if (banter_timer_ > 0.0f) banter_timer_ = std::fmax(0.0f, banter_timer_ - dt);
        if (rank_bounce_ > 0.0f) rank_bounce_ = std::fmax(0.0f, rank_bounce_ - dt * 2.8f);

        for (auto& p : popups_) {
            if (p.life > 0.0f) p.life = std::fmax(0.0f, p.life - dt);
        }

        const auto& sn = session.snapshot();
        if (sn.style_rank > prev_rank_ && sn.beat == GameBeat::Aiming) {
            rank_bounce_ = 1.0f;
        }
        prev_rank_ = sn.style_rank;

        if (sn.combo_event_seq != last_combo_seq_ && sn.latest_combo_key && sn.latest_combo_key[0] != '\0') {
            last_combo_seq_ = sn.combo_event_seq;
            push_combo_popup(std::string(loc.get(sn.latest_combo_key)), {1.0f, 0.88f, 0.28f, 1.0f});
        }
        if (sn.banter_event_seq != last_banter_seq_ && sn.banter_loc_key && sn.banter_loc_key[0] != '\0') {
            last_banter_seq_ = sn.banter_event_seq;
            banter_text_ = std::string(loc.get(sn.banter_loc_key));
            banter_timer_ = 3.5f;
        }
    }

    [[nodiscard]] DesktopUiActions render(
        rhi::IRenderBackend& rhi,
        const GameSession& session,
        const LocalizationCatalog& loc,
        const UiPointerState& ptr,
        int vp_w,
        int vp_h,
        bool fullscreen,
        float time_sec,
        const DesktopDevConsoleView* dev_console = nullptr)
    {
        DesktopUiActions act{};
        if (!font_.ready()) return act;

        const float w = static_cast<float>(vp_w > 0 ? vp_w : 1);
        const float h = static_cast<float>(vp_h > 0 ? vp_h : 1);
        const auto& sn = session.snapshot();
        const auto& save = session.save_data();

        solid_verts_.clear();
        font_.begin_batch();

        // Sync Exhibition Art Card GPU texture once when entering ExhibitionSummary
        bool draw_card_texture = false;
        float card_x = 0, card_y = 0, card_w = 0, card_h = 0;
        if (sn.beat == GameBeat::ExhibitionSummary && session.has_exhibition_card()) {
            const auto& img = session.exhibition_card();
            if (uploaded_card_round_ != sn.round_index || uploaded_card_seed_ != sn.seed) {
                rhi.update_texture_rgba8(card_tex_, img.width, img.height, img.pixels.data());
                uploaded_card_round_ = sn.round_index;
                uploaded_card_seed_ = sn.seed;
            }
            draw_card_texture = true;
        }

        // =====================================================================
        // 0. Pure Dawn Ascension Finale Overlay (ZERO dB / Hold-It / Embarrassment HUD!)
        // =====================================================================
        if (sn.beat == GameBeat::DawnAscension) {
            draw_dawn_ascension_panel(session, loc, ptr, w, h, act);
            if (dev_console && dev_console->open) {
                draw_dev_console_panel(session, loc, ptr, w, h, *dev_console, act);
            }
            rhi.draw_hud_triangles(solid_verts_, vp_w, vp_h);
            font_.flush(rhi, vp_w, vp_h);
            return act;
        }

        // =====================================================================
        // 1. Top-Left & Top-Right In-Viewport HUD Pills (Windowed & Fullscreen)
        // =====================================================================
        const float pad = 18.0f;
        const float left_w = clamp_val(w * 0.29f, 250.0f, 360.0f);
        const float left_h = 84.0f;
        add_panel(pad, pad + 26.0f, left_w, left_h, {0.06f, 0.10f, 0.08f, 0.80f}, {0.68f, 0.80f, 0.72f, 0.35f});

        char buf[256];
        const std::string_view drink_name = loc.get(session.current_drink().name_key);
        const std::string_view plan_name = loc.get(floor_plan_loc_key(sn.floor_plan_kind));
        std::snprintf(buf, sizeof(buf), "R%u · %.*s · %.*s%s",
                      sn.round_index,
                      static_cast<int>(plan_name.size()), plan_name.data(),
                      static_cast<int>(drink_name.size()), drink_name.data(),
                      sn.daily_challenge ? " [DAILY]" : "");
        font_.draw_text(pad + 12.0f, pad + 34.0f, 17.0f, buf, {0.96f, 0.98f, 0.96f, 1.0f});

        const std::string_view coins_lbl = loc.get("hud.coins");
        const std::string_view codex_lbl = loc.get("hud.codex");
        std::snprintf(buf, sizeof(buf), "%.*s: %d  ·  %.*s: %zu/15",
                      static_cast<int>(coins_lbl.size()), coins_lbl.data(), save.dignity_coins,
                      static_cast<int>(codex_lbl.size()), codex_lbl.data(), save.discovered_anomaly_ids.size());
        font_.draw_text(pad + 12.0f, pad + 60.0f, 15.0f, buf, {0.76f, 0.88f, 0.80f, 0.95f});

        if (sn.beat == GameBeat::Aiming || sn.beat == GameBeat::FinalDrop) {
            const std::string_view vol_lbl = loc.get("hud.volume");
            const std::string_view br_lbl = loc.get("hud.breath");
            std::snprintf(buf, sizeof(buf), "%.*s %d%%  ·  %.*s %d%%",
                          static_cast<int>(vol_lbl.size()), vol_lbl.data(), static_cast<int>(sn.tau_remaining * 100.0f),
                          static_cast<int>(br_lbl.size()), br_lbl.data(), static_cast<int>(sn.breath_remaining * 100.0f));
            font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f, buf, {0.98f, 0.86f, 0.34f, 0.95f});
        } else if (sn.post_aim_phase) {
            font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f,
                            loc.get(sn.hands_washed ? "hud.post_aim_washed" : "hud.post_aim_unwashed"),
                            sn.hands_washed ? Vec4{0.38f, 0.96f, 0.58f, 1.0f} : Vec4{0.98f, 0.84f, 0.30f, 1.0f});
        } else if (sn.hold_it_stage == HoldItStage::WetPants) {
            font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f, loc.get("hud.wet_pants_short"), {0.42f, 0.92f, 0.98f, 1.0f});
        } else if (sn.hold_it_stage == HoldItStage::Trembling) {
            const std::string fmt(loc.get("hud.trembling_short"));
            std::snprintf(buf, sizeof(buf), fmt.c_str(), sn.tremble_remaining_sec);
            const float p = 0.65f + 0.35f * std::sin(time_sec * 16.0f);
            font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f, buf, {1.0f, 0.28f * p, 0.24f, 1.0f});
        } else {
            const std::string_view hold_lbl = loc.get("hud.hold_it");
            if (sn.hold_it_pause_remaining > 0.05f) {
                const std::string fmt(loc.get("hud.hold_paused_short"));
                std::snprintf(buf, sizeof(buf), fmt.c_str(), sn.hold_it_pause_remaining);
                font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f, buf, {0.32f, 0.94f, 0.98f, 1.0f});
            } else {
                std::snprintf(buf, sizeof(buf), "%.*s: %d%%",
                              static_cast<int>(hold_lbl.size()), hold_lbl.data(), static_cast<int>(sn.hold_it_tension * 100.0f));
                const Vec4 hc = sn.hold_it_tension > 0.75f ? Vec4{0.98f, 0.32f, 0.26f, 1.0f} : Vec4{0.98f, 0.84f, 0.30f, 0.95f};
                font_.draw_text(pad + 12.0f, pad + 84.0f, 14.0f, buf, hc);
            }
        }

        // Compact Unobstructed Active Exterior Buffs Badge (directly below top-left pill!)
        if (sn.ext_wild_drinks_count > 0u || sn.hold_it_pause_remaining > 0.05f || sn.hold_it_rate_scale < 0.99f) {
            std::string btxt;
            char bb[64];
            if (sn.ext_duration_bonus > 0.01f) {
                std::snprintf(bb, sizeof(bb), "+%d%% %.*s",
                              static_cast<int>(std::round(sn.ext_duration_bonus * 100.0f)),
                              static_cast<int>(loc.get("hud.buff_dur").size()), loc.get("hud.buff_dur").data());
                btxt += bb;
            }
            if (sn.ext_score_mult_bonus > 0.01f) {
                if (!btxt.empty()) btxt += " · ";
                std::snprintf(bb, sizeof(bb), "+%.2fx", sn.ext_score_mult_bonus);
                btxt += bb;
            }
            if (sn.hold_it_pause_remaining > 0.05f) {
                if (!btxt.empty()) btxt += " · ";
                std::snprintf(bb, sizeof(bb), "%.*s %.1fs",
                              static_cast<int>(loc.get("hud.buff_pause").size()), loc.get("hud.buff_pause").data(),
                              sn.hold_it_pause_remaining);
                btxt += bb;
            } else if (sn.hold_it_rate_scale < 0.99f) {
                if (!btxt.empty()) btxt += " · ";
                std::snprintf(bb, sizeof(bb), "%.*s %.2fx",
                              static_cast<int>(loc.get("hud.buff_slow").size()), loc.get("hud.buff_slow").data(),
                              sn.hold_it_rate_scale);
                btxt += bb;
            }
            if (!btxt.empty()) {
                const float bw = std::fmax(180.0f, font_.measure_width(btxt, 13.5f) + 24.0f);
                add_panel(pad, pad + 116.0f, bw, 28.0f, {0.06f, 0.12f, 0.11f, 0.86f}, {0.34f, 0.94f, 0.86f, 0.78f});
                font_.draw_text(pad + 11.0f, pad + 123.0f, 13.5f, btxt, {0.72f, 0.98f, 0.94f, 1.0f});
            }
        }

        // Top-Right Pill: Score + Reactive Style Rank Badge + Live dB
        const float right_w = clamp_val(w * 0.27f, 240.0f, 340.0f);
        const float rx = w - pad - right_w;
        add_panel(rx, pad + 26.0f, right_w, left_h, {0.06f, 0.10f, 0.08f, 0.80f}, {0.68f, 0.80f, 0.72f, 0.35f});

        const std::string_view score_lbl = loc.get("hud.score");
        std::snprintf(buf, sizeof(buf), "%.*s: %lld",
                      static_cast<int>(score_lbl.size()), score_lbl.data(), static_cast<long long>(sn.score));
        font_.draw_text(rx + 12.0f, pad + 34.0f, 19.0f, buf, {0.98f, 0.96f, 0.92f, 1.0f});

        const std::string_view db_lbl = loc.get("hud.db");
        const std::string_view raw_lbl = loc.get("hud.raw");
        std::snprintf(buf, sizeof(buf), "%.*s %.0f (%.*s %.0f)",
                      static_cast<int>(db_lbl.size()), db_lbl.data(), sn.acoustics.penalized_db,
                      static_cast<int>(raw_lbl.size()), raw_lbl.data(), sn.acoustics.raw_db);
        const Vec4 db_col = sn.acoustics.penalized_db <= 54.0f
            ? Vec4{0.42f, 0.96f, 0.60f, 1.0f}
            : Vec4{0.98f, 0.44f, 0.32f, 1.0f};
        font_.draw_text(rx + 12.0f, pad + 62.0f, 15.0f, buf, db_col);

        const std::string_view emb_lbl = loc.get("hud.embarrassment");
        std::snprintf(buf, sizeof(buf), "%.*s: %d%%",
                      static_cast<int>(emb_lbl.size()), emb_lbl.data(), static_cast<int>(sn.embarrassment));
        font_.draw_text(rx + 12.0f, pad + 84.0f, 14.0f, buf, {0.95f, 0.64f, 0.42f, 0.95f});

        // Reactive Animated Style Rank Badge (D -> SSS) with scale bounce & rank tier colors!
        const float bounce = 1.0f + 0.48f * rank_bounce_ * std::sin(rank_bounce_ * kPi);
        const float badge_sz = 46.0f * bounce;
        const float bx = rx + right_w - 64.0f - (badge_sz - 46.0f) * 0.5f;
        const float by = pad + 42.0f - (badge_sz - 46.0f) * 0.5f;
        const Vec4 rank_col = style_rank_color(sn.style_rank);
        add_panel(bx, by, badge_sz + 8.0f, badge_sz, {0.09f, 0.12f, 0.10f, 0.94f}, rank_col);
        font_.draw_text_centered(bx + (badge_sz + 8.0f) * 0.5f, by + badge_sz * 0.18f, 24.0f * bounce,
                                 style_rank_label(sn.style_rank), rank_col);

        // =====================================================================
        // 2. Comedic Top-Center Event Banner
        // =====================================================================
        std::string_view banner_text;
        std::string dyn_banner;
        Vec4 banner_border{0.98f, 0.82f, 0.22f, 0.92f};
        if ((sn.beat == GameBeat::Lobby || sn.beat == GameBeat::Approach) &&
            sn.hold_it_stage == HoldItStage::Trembling) {
            char tbuf[192];
            const std::string fmt(loc.get("hud.trembling_banner"));
            std::snprintf(tbuf, sizeof(tbuf), fmt.c_str(), sn.tremble_remaining_sec);
            dyn_banner = tbuf;
            banner_text = dyn_banner;
            banner_border = {1.0f, 0.26f, 0.22f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.succubus_reply_active) {
            banner_text = loc.get("hud.succubus_reply_prompt");
            banner_border = {0.92f, 0.28f, 0.56f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.in_vehicle && sn.car_radio_static &&
                   sn.car_radio_key && sn.car_radio_key[0] != '\0') {
            banner_text = loc.get(sn.car_radio_key);
            banner_border = {0.48f, 0.62f, 0.98f, 0.94f};
        } else if (sn.beat == GameBeat::Lobby && sn.coser_reply_active &&
                   sn.coser_reply_slot >= 0 &&
                   sn.coser_reply_slot < static_cast<int8_t>(session.current_round().exterior_venue.coser_slot_count)) {
            const auto& cs = session.current_round().exterior_venue.coser_slots[static_cast<std::size_t>(sn.coser_reply_slot)];
            banner_text = loc.get(cs.reply_prompt_key);
            banner_border = {0.26f, 0.90f, 1.00f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.school_npc_reply_active) {
            const char* rk = "hud.school_reply_keeper";
            if (sn.school_npc_reply_role == SchoolNpcRole::PeekingDean) rk = "hud.school_reply_dean";
            else if (sn.school_npc_reply_role == SchoolNpcRole::NappingClassmate) rk = "hud.school_reply_classmate";
            banner_text = loc.get(rk);
            banner_border = {0.98f, 0.84f, 0.30f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.bunny_girl_reply_active) {
            banner_text = loc.get("hud.bunny_reply_prompt");
            banner_border = {1.0f, 0.44f, 0.78f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.auntie_reply_active) {
            banner_text = loc.get("hud.auntie_reply_prompt");
            banner_border = {0.42f, 0.94f, 0.72f, 1.0f};
        } else if (sn.beat == GameBeat::Lobby && sn.hold_it_stage == HoldItStage::WetPants) {
            banner_text = loc.get("hud.wet_pants_banner");
            banner_border = {0.38f, 0.90f, 0.98f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.gay_prompt_active) {
            banner_text = loc.get("hud.gay_prompt");
            banner_border = {1.0f, 0.48f, 0.74f, 1.0f};
        } else if (sn.sneeze_telegraphing) {
            banner_text = loc.get("hud.sneeze_telegraph");
            banner_border = {1.0f, 0.72f, 0.16f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.open_door_exposed_now) {
            banner_text = loc.get("hud.open_door_exposed");
            banner_border = {1.0f, 0.30f, 0.28f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.acoustics.masking_phase == MaskingPhase::Telegraph) {
            banner_text = loc.get("hud.masking_incoming");
            banner_border = {0.36f, 0.88f, 0.98f, 0.95f};
        } else if (sn.beat == GameBeat::Aiming && sn.acoustics.masking_phase == MaskingPhase::Active) {
            banner_text = loc.get("hud.masking_active");
            banner_border = {1.0f, 0.84f, 0.18f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.acoustics.masking_phase == MaskingPhase::Fading) {
            banner_text = loc.get("hud.masking_fading");
            banner_border = {0.98f, 0.44f, 0.20f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.boss_qte_active) {
            banner_text = loc.get("hud.boss_qte");
            banner_border = {0.36f, 0.88f, 0.98f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.side_eye_active) {
            banner_text = loc.get("hud.side_eye");
            banner_border = {0.98f, 0.28f, 0.26f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming && sn.sound_light_dark) {
            banner_text = loc.get("hud.lights_out");
            banner_border = {0.20f, 0.92f, 0.44f, 1.0f};
        } else if (sn.beat == GameBeat::Aiming &&
                   sn.active_urinal_condition == UrinalCondition::CloggedOverflow &&
                   sn.clogged_water_level >= 0.65f) {
            banner_text = loc.get("hud.clogged_warning");
            banner_border = {0.98f, 0.64f, 0.16f, 1.0f};
        } else if (sn.beat == GameBeat::FinalDrop) {
            if (sn.final_drop_verdict == FinalDropVerdict::Perfect) {
                banner_text = loc.get("hud.final_drop_perfect");
                banner_border = {1.0f, 0.88f, 0.22f, 1.0f};
            } else if (sn.final_drop_verdict == FinalDropVerdict::ShoeSlap) {
                banner_text = loc.get("hud.final_drop_shoe_slap");
                banner_border = {1.0f, 0.30f, 0.24f, 1.0f};
            } else {
                banner_text = loc.get("hud.final_drop");
                banner_border = {1.0f, 0.84f, 0.22f, 1.0f};
            }
        } else if (sn.beat == GameBeat::Lobby && sn.post_aim_phase) {
            banner_text = loc.get(sn.hands_washed ? "hud.post_aim_banner_washed" : "hud.post_aim_banner_unwashed");
            banner_border = sn.hands_washed ? Vec4{0.34f, 0.96f, 0.56f, 1.0f} : Vec4{0.98f, 0.82f, 0.22f, 1.0f};
        } else if (sn.beat == GameBeat::ExitFaucet) {
            banner_text = loc.get("exit.faucet");
            banner_border = {0.36f, 0.88f, 0.98f, 1.0f};
        } else if (sn.beat == GameBeat::ExitStealthWash) {
            banner_text = loc.get("exit.stealth_wash");
            banner_border = sn.stealth_passerby_looking ? Vec4{0.98f, 0.30f, 0.26f, 1.0f} : Vec4{0.34f, 0.94f, 0.54f, 1.0f};
        } else if (sn.beat == GameBeat::ExitDoor) {
            banner_text = loc.get(sn.door_is_push ? "exit.door_push" : "exit.door_pull");
            banner_border = sn.door_is_push ? Vec4{0.22f, 0.92f, 0.54f, 1.0f} : Vec4{0.98f, 0.46f, 0.22f, 1.0f};
        }

        if (!banner_text.empty()) {
            const float bw = std::fmax(280.0f, font_.measure_width(banner_text, 19.0f) + 38.0f);
            const float pulse = 0.86f + 0.14f * std::sin(time_sec * 10.0f);
            add_panel((w - bw) * 0.5f, 44.0f, bw, 36.0f, {0.06f, 0.10f, 0.08f, 0.88f},
                      {banner_border.x, banner_border.y, banner_border.z, banner_border.w * pulse});
            font_.draw_text_centered(w * 0.5f, 51.0f, 19.0f, banner_text, banner_border);
        }

        // 2b. Unmistakable Centered Final Drop Result Callout (0.5s Perfect / Shoe Slap verdict!)
        if (sn.beat == GameBeat::FinalDrop && sn.final_drop_verdict != FinalDropVerdict::Pending) {
            const bool perf = (sn.final_drop_verdict == FinalDropVerdict::Perfect);
            const std::string_view vtxt = loc.get(perf ? "hud.final_drop_perfect" : "hud.final_drop_shoe_slap");
            const Vec4 vcol = perf ? Vec4{1.0f, 0.88f, 0.22f, 1.0f} : Vec4{1.0f, 0.30f, 0.24f, 1.0f};
            const float vw = std::fmax(340.0f, font_.measure_width(vtxt, 26.0f) + 56.0f);
            add_panel((w - vw) * 0.5f, h * 0.5f - 96.0f, vw, 54.0f,
                      perf ? Vec4{0.10f, 0.12f, 0.05f, 0.94f} : Vec4{0.16f, 0.04f, 0.04f, 0.94f}, vcol, 3.0f);
            font_.draw_text_centered(w * 0.5f, h * 0.5f - 83.0f, 26.0f, vtxt, vcol);
        }

        // 2c. Speaker Music Gesture Rhythm Track Labels & Live Judgment / Combo
        if (sn.beat == GameBeat::Aiming && sn.speaker_music_active) {
            const float lane_w = clamp_val(w * 0.38f, 320.0f, 480.0f);
            const float lx = (w - lane_w) * 0.5f;
            char gbuf[128];
            const std::string_view gtitle = loc.get("hud.gesture_track_title");
            if (sn.gesture_combo > 0) {
                std::snprintf(gbuf, sizeof(gbuf), "%.*s  ·  x%d",
                              static_cast<int>(gtitle.size()), gtitle.data(), sn.gesture_combo);
            } else {
                std::snprintf(gbuf, sizeof(gbuf), "%.*s", static_cast<int>(gtitle.size()), gtitle.data());
            }
            font_.draw_text(lx + 4.0f, 136.0f, 13.5f, gbuf, {0.68f, 0.94f, 0.98f, 0.95f});
            if (sn.gesture_verdict_timer > 0.0f && sn.gesture_verdict != RhythmVerdict::None) {
                const char* vkey = (sn.gesture_verdict == RhythmVerdict::Perfect) ? "rhythm.perfect"
                                 : (sn.gesture_verdict == RhythmVerdict::Great ? "rhythm.great" : "rhythm.miss");
                const Vec4 vc = (sn.gesture_verdict == RhythmVerdict::Perfect) ? Vec4{1.0f, 0.88f, 0.24f, 1.0f}
                              : (sn.gesture_verdict == RhythmVerdict::Great ? Vec4{0.36f, 0.94f, 1.0f, 1.0f}
                                                                            : Vec4{0.98f, 0.36f, 0.30f, 1.0f});
                font_.draw_text(lx + lane_w - 110.0f, 134.0f, 16.0f, loc.get(vkey), vc);
            }
        }

        // =====================================================================
        // 3. Floating Localized Combo Callouts (ULTRAKILL / Hi-Fi RUSH Juice!)
        // =====================================================================
        for (const auto& p : popups_) {
            if (p.life <= 0.0f || p.text.empty()) continue;
            const float t = 1.0f - (p.life / p.max_life);
            const float alpha = p.life < 0.45f ? (p.life / 0.45f) : 1.0f;
            const float pop_scale = t < 0.15f ? (1.0f + (1.0f - t / 0.15f) * 0.35f) : 1.0f;
            const float py = h * 0.38f - t * 62.0f;
            font_.draw_text_centered(w * 0.5f, py, 21.0f * pop_scale, p.text,
                                     {p.color.x, p.color.y, p.color.z, alpha});
        }

        // =====================================================================
        // 3b. Non-Intrusive Deadpan Neighbor / Anomaly Banter Bubble (Right Margin)
        // =====================================================================
        if (banter_timer_ > 0.0f && !banter_text_.empty() &&
            (sn.beat == GameBeat::Aiming || sn.beat == GameBeat::FinalDrop || sn.beat == GameBeat::Lobby)) {
            const float a = banter_timer_ < 0.45f ? (banter_timer_ / 0.45f) : 1.0f;
            const float bw = clamp_val(w * 0.27f, 250.0f, 350.0f);
            const float bx_b = w - pad - bw;
            const float by_b = pad + 118.0f;
            const float bh = 58.0f;
            add_panel(bx_b, by_b, bw, bh,
                      {0.07f, 0.11f, 0.10f, 0.86f * a},
                      {0.46f, 0.86f, 0.94f, 0.75f * a}, 1.5f);
            font_.draw_text_wrapped(bx_b + 12.0f, by_b + 10.0f, bw - 24.0f, 14.5f,
                                    banter_text_, {0.92f, 0.97f, 0.95f, a});
        }

        // =====================================================================
        // 4. Contextual Diegetic Lobby Hover Reticle Prompt & Control Legend
        // =====================================================================
        if (sn.beat == GameBeat::Lobby) {
            const std::string hover_str = build_hover_prompt(session, loc);
            if (!hover_str.empty()) {
                const float pw = font_.measure_width(hover_str, 17.0f) + 32.0f;
                add_panel((w - pw) * 0.5f, h * 0.55f, pw, 34.0f, {0.06f, 0.10f, 0.08f, 0.86f},
                          {0.98f, 0.84f, 0.24f, 0.88f});
                font_.draw_text_centered(w * 0.5f, h * 0.55f + 7.0f, 17.0f, hover_str, {0.98f, 0.92f, 0.64f, 1.0f});
            }
            const std::string_view hint = loc.get(sn.in_vehicle ? "hud.car_controls" : "hud.lobby_controls");
            const float hw = font_.measure_width(hint, 14.0f) + 28.0f;
            add_panel((w - hw) * 0.5f, h - 38.0f, hw, 26.0f, {0.05f, 0.08f, 0.07f, 0.72f}, {0.65f, 0.76f, 0.70f, 0.25f});
            font_.draw_text_centered(w * 0.5f, h - 33.0f, 14.0f, hint, {0.82f, 0.90f, 0.85f, 0.90f});

            // Compact Arcade Race Car Speedometer Pill (bottom-right while driving!)
            if (sn.in_vehicle && sn.car_present) {
                char spd_buf[64];
                const int kmh = static_cast<int>(std::round(std::fabs(sn.car_speed) * 3.6f));
                std::snprintf(spd_buf, sizeof(spd_buf), "%d km/h%s", kmh, sn.car_drift_intensity > 0.25f ? " · DRIFT" : "");
                const float sw = 186.0f;
                const Vec4 bd = (sn.car_drift_intensity > 0.25f) ? Vec4{0.98f, 0.42f, 0.78f, 0.95f} : Vec4{0.34f, 0.90f, 0.98f, 0.92f};
                add_panel(w - pad - sw, h - 86.0f, sw, 40.0f, {0.06f, 0.09f, 0.14f, 0.88f}, bd);
                font_.draw_text_centered(w - pad - sw * 0.5f, h - 76.0f, 19.0f, spd_buf, bd);
            }

            // Held Dry / Wet Tissue Visual Indicator Badge (bottom-right)
            if (sn.held_tissue != HeldTissueState::None) {
                const bool wet = (sn.held_tissue == HeldTissueState::Wet);
                const std::string_view tlbl = loc.get(wet ? "hud.holding_wet_tissue" : "hud.holding_dry_tissue");
                const float tw = std::fmax(240.0f, font_.measure_width(tlbl, 15.0f) + 32.0f);
                const Vec4 bd = wet ? Vec4{0.40f, 0.90f, 0.98f, 0.92f} : Vec4{0.98f, 0.98f, 0.94f, 0.92f};
                add_panel(w - pad - tw, h - 82.0f, tw, 34.0f, {0.07f, 0.11f, 0.10f, 0.88f}, bd);
                font_.draw_text_centered(w - pad - tw * 0.5f, h - 74.0f, 15.0f, tlbl, bd);
            }
        } else if (sn.beat == GameBeat::Aiming) {
            const std::string_view hint = loc.get("hud.aim_controls");
            const float hw = font_.measure_width(hint, 14.0f) + 28.0f;
            add_panel((w - hw) * 0.5f, h - 38.0f, hw, 26.0f, {0.05f, 0.08f, 0.07f, 0.65f}, {0.65f, 0.76f, 0.70f, 0.22f});
            font_.draw_text_centered(w * 0.5f, h - 33.0f, 14.0f, hint, {0.82f, 0.90f, 0.85f, 0.86f});
        }

        // =====================================================================
        // 5. Interactive In-Viewport Modals (Vending / Mirror / Board / Card / Cringe / Pause)
        // =====================================================================
        if (sn.beat == GameBeat::VendingMachine) {
            draw_vending_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::MirrorSettings) {
            draw_mirror_settings_panel(session, loc, ptr, w, h, fullscreen, act);
        } else if (sn.beat == GameBeat::HygieneBoard) {
            draw_hygiene_board_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::ExhibitionSummary) {
            draw_exhibition_panel(session, loc, ptr, w, h, card_x, card_y, card_w, card_h, act);
        } else if (sn.beat == GameBeat::CringeEnding) {
            draw_cringe_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::WeddingEnding) {
            draw_wedding_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::DawnAscension) {
            draw_dawn_ascension_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::PianoRhythm) {
            draw_piano_rhythm_panel(session, loc, ptr, w, h, act);
        } else if (sn.beat == GameBeat::PausedMenu || sn.beat == GameBeat::PausedPointerLost) {
            draw_pause_panel(sn.beat == GameBeat::PausedPointerLost, loc, ptr, w, h, act);
        }

        // Phase 4: In-Game Dev Console / Command Panel (drawn strictly on top of modals!)
        if (dev_console && dev_console->open) {
            draw_dev_console_panel(session, loc, ptr, w, h, *dev_console, act);
        }

        // Transient Toast Banner
        if (toast_timer_ > 0.0f && !toast_text_.empty()) {
            const float a = toast_timer_ < 0.4f ? (toast_timer_ / 0.4f) : 1.0f;
            const float tw = font_.measure_width(toast_text_, 17.0f) + 36.0f;
            add_panel((w - tw) * 0.5f, h - 82.0f, tw, 34.0f, {0.08f, 0.14f, 0.11f, 0.92f * a},
                      {0.34f, 0.94f, 0.56f, 0.90f * a});
            font_.draw_text_centered(w * 0.5f, h - 75.0f, 17.0f, toast_text_, {0.94f, 1.0f, 0.96f, a});
        }

        // Flush solid UI geometry first, then Exhibition Art Card texture (if open), then crisp CJK/ASCII text!
        rhi.draw_hud_triangles(solid_verts_, vp_w, vp_h);

        if (draw_card_texture && card_w > 1.0f && card_h > 1.0f) {
            const rhi::Vertex2DTex card_quad[6] = {
                {{card_x, card_y}, {0.0f, 0.0f}, {1, 1, 1, 1}},
                {{card_x + card_w, card_y}, {1.0f, 0.0f}, {1, 1, 1, 1}},
                {{card_x + card_w, card_y + card_h}, {1.0f, 1.0f}, {1, 1, 1, 1}},
                {{card_x, card_y}, {0.0f, 0.0f}, {1, 1, 1, 1}},
                {{card_x + card_w, card_y + card_h}, {1.0f, 1.0f}, {1, 1, 1, 1}},
                {{card_x, card_y + card_h}, {0.0f, 1.0f}, {1, 1, 1, 1}}
            };
            rhi.draw_textured_triangles(card_tex_, card_quad, vp_w, vp_h);
        }

        font_.flush(rhi, vp_w, vp_h);
        return act;
    }

    [[nodiscard]] std::string build_hover_prompt(const GameSession& session, const LocalizationCatalog& loc) const {
        const auto& sn = session.snapshot();
        if (sn.held_tissue != HeldTissueState::None) {
            if (sn.hovered_target == LobbyTarget::Sink) {
                if (sn.hold_it_stage == HoldItStage::WetPants) return std::string(loc.get("hover.sink_cover_up"));
                if (sn.held_tissue == HeldTissueState::Dry) return std::string(loc.get("hover.sink_wet_tissue"));
            }
            if (sn.hovered_target == LobbyTarget::TissueDispenser) {
                return std::string(loc.get("hover.tissue_drop"));
            }
            return std::string(loc.get(
                (sn.held_tissue == HeldTissueState::Wet) ? "hover.tissue_stick_wet" : "hover.tissue_stick_dry"));
        }

        if (sn.hovered_target == LobbyTarget::Sink) {
            if (sn.hold_it_stage == HoldItStage::WetPants) return std::string(loc.get("hover.sink_cover_up"));
            if (sn.post_aim_phase && !sn.hands_washed) return std::string(loc.get("hover.sink_wash_bonus"));
            return std::string(loc.get("hover.sink_rinse"));
        }
        if (sn.hovered_target == LobbyTarget::TissueDispenser) return std::string(loc.get("hover.tissue_grab"));
        if (sn.hovered_target == LobbyTarget::ExitDoor) {
            if (sn.post_aim_phase) {
                return std::string(loc.get(sn.hands_washed ? "hover.door_exit_washed" : "hover.door_exit_unwashed"));
            }
            if (sn.open_door_active) return std::string(loc.get("hover.door_jammed"));
            return std::string(loc.get(sn.lobby_door_open ? "hover.door_close" : "hover.door_open"));
        }
        if (sn.hovered_target == LobbyTarget::PianoKey && sn.hovered_piano_key >= 0) {
            static constexpr const char* kNoteNames[12] = {
                "C","C#","D","D#","E","F","F#","G","G#","A","A#","B"
            };
            const int midi = kPianoMidiMin + sn.hovered_piano_key;
            const int oct = (midi / 12) - 1;
            const char* nname = kNoteNames[midi % 12];
            const float freq = piano_midi_to_freq(midi);
            char pbuf[256];
            const std::string fmt(loc.get("hover.piano_key"));
            std::snprintf(pbuf, sizeof(pbuf), fmt.c_str(), nname, oct, freq);
            return std::string(pbuf);
        }
        if (sn.hovered_target == LobbyTarget::PianoBody) {
            return std::string(loc.get(
                sn.piano_style == PianoStyle::Grand ? "hover.piano_grand_body" : "hover.piano_upright_body"));
        }
        if (sn.hovered_target == LobbyTarget::CleaningAuntie) {
            return std::string(loc.get("hover.auntie_chat"));
        }
        if (sn.hovered_target == LobbyTarget::BunnyGirlNpc) {
            if (sn.bunny_server_variant == BunnyServerVariant::GreasyUncle) {
                return std::string(loc.get(sn.bunny_girl_drink_claimed ? "hover.bunny_uncle_chat" : "hover.bunny_uncle_drink"));
            }
            return std::string(loc.get(sn.bunny_girl_drink_claimed ? "hover.bunny_chat" : "hover.bunny_drink"));
        }
        if (sn.hovered_target == LobbyTarget::RaceCar) {
            return std::string(loc.get("hover.urban.race_car"));
        }
        if (sn.hovered_target == LobbyTarget::CornerRestroom) {
            return std::string(loc.get("hover.urban.corner_restroom"));
        }
        if (sn.hovered_target == LobbyTarget::SuccubusGuide) {
            return std::string(loc.get("hover.urban.succubus"));
        }
        if (sn.hovered_target == LobbyTarget::UrbanClue && sn.hovered_urban_clue >= 0 &&
            sn.hovered_urban_clue < static_cast<int8_t>(kUrbanClueCount)) {
            return std::string(loc.get(kUrbanClues[static_cast<std::size_t>(sn.hovered_urban_clue)].hover_key));
        }
        if (sn.hovered_target == LobbyTarget::ComicConCoser && sn.hovered_coser_slot >= 0 &&
            sn.hovered_coser_slot < static_cast<int8_t>(session.current_round().exterior_venue.coser_slot_count)) {
            const auto& cs = session.current_round().exterior_venue.coser_slots[static_cast<std::size_t>(sn.hovered_coser_slot)];
            return std::string(loc.get(cs.hover_key));
        }
        if (sn.hovered_target == LobbyTarget::SchoolNpc && sn.hovered_school_npc >= 0) {
            if (sn.hovered_school_npc == 0) {
                const bool is_u = (sn.school_keeper_variant == SchoolKeeperVariant::GrumpyUncle);
                return std::string(loc.get(is_u ? "hover.school_keeper_uncle" : "hover.school_keeper_auntie"));
            }
            if (sn.hovered_school_npc == 1) return std::string(loc.get("hover.school_dean"));
            return std::string(loc.get("hover.school_classmate"));
        }
        if (sn.hovered_target == LobbyTarget::SchoolLocker && sn.hovered_school_locker >= 0 &&
            sn.hovered_school_locker < static_cast<int8_t>(ExteriorVenueSpec::kSchoolLockerCount)) {
            const std::size_t li = static_cast<std::size_t>(sn.hovered_school_locker);
            const char* fmt_key = sn.school_locker_open[li] ? "hover.school_locker_close" : "hover.school_locker_open";
            char lbuf[160];
            const std::string fmt(loc.get(fmt_key));
            std::snprintf(lbuf, sizeof(lbuf), fmt.c_str(), static_cast<unsigned>(li + 1u));
            return std::string(lbuf);
        }
        if (sn.hovered_target == LobbyTarget::HandDryer) {
            return std::string(loc.get("hover.hand_dryer"));
        }
        if (sn.hovered_target == LobbyTarget::ExteriorPickup && sn.hovered_pickup_index >= 0 &&
            sn.hovered_pickup_index < static_cast<int8_t>(session.current_round().exterior_venue.pickup_count)) {
            const auto& pk = session.current_round().exterior_venue.pickups[static_cast<std::size_t>(sn.hovered_pickup_index)];
            const std::string_view pname = loc.get(pk.name_key);
            const char* fmt_key = (pk.category == ExteriorPickupCategory::WildDrink)
                ? "hover.pickup_drink" : "hover.pickup_extension";
            char pbuf[256];
            const std::string fmt(loc.get(fmt_key));
            std::snprintf(pbuf, sizeof(pbuf), fmt.c_str(), static_cast<int>(pname.size()), pname.data());
            return std::string(pbuf);
        }
        if (sn.hovered_target == LobbyTarget::StallDoor && sn.hovered_stall_index >= 0 && sn.hovered_stall_index < 3) {
            return std::string(loc.get(
                sn.stall_door_open[static_cast<std::size_t>(sn.hovered_stall_index)] ? "hover.stall_close" : "hover.stall_open"));
        }
        if (sn.hovered_target == LobbyTarget::Toilet) return std::string(loc.get("hover.toilet"));
        if (sn.hovered_target == LobbyTarget::VendingMachine) return std::string(loc.get("hover.vending"));
        if (sn.hovered_target == LobbyTarget::Mirror) return std::string(loc.get("hover.mirror"));
        if (sn.hovered_target == LobbyTarget::HygieneBoard) return std::string(loc.get("hover.board"));
        if (sn.hovered_target == LobbyTarget::Urinal && sn.hovered_urinal_index >= 0 &&
            sn.hovered_urinal_index < static_cast<int8_t>(session.current_round().urinals.size())) {
            const auto& slot = session.current_round().urinals[static_cast<std::size_t>(sn.hovered_urinal_index)];
            char out[288];
            if (slot.condition == UrinalCondition::OutOfOrder) {
                const std::string fmt(loc.get("hover.urinal_out_of_order"));
                std::snprintf(out, sizeof(out), fmt.c_str(), static_cast<unsigned>(slot.slot_index + 1u));
                return std::string(out);
            }

            // Build concise hardware style / condition descriptor tag when non-default
            std::string tag;
            if (slot.style != UrinalStyle::StandardPorcelain || slot.porcelain_size != PorcelainSizeVariant::Classic) {
                tag = std::string(loc.get(urinal_style_loc_key(slot.style, slot.mount_y_offset, slot.porcelain_size)));
            }
            if (slot.condition == UrinalCondition::CloggedOverflow) {
                if (!tag.empty()) tag += " / ";
                tag += std::string(loc.get("urinal.condition.clogged"));
            }
            if (slot.exposed_to_open_door) {
                if (!tag.empty()) tag += " / ";
                tag += std::string(loc.get("hover.urinal_exposed_door"));
            }

            char mult_buf[32];
            std::snprintf(mult_buf, sizeof(mult_buf), "%.2fx", slot.combined_multiplier);
            if (slot.is_safe_urinal || (slot.local_anomaly_ids.empty() && tag.empty())) {
                if (tag.empty()) {
                    const std::string fmt(loc.get("hover.urinal_safe"));
                    std::snprintf(out, sizeof(out), fmt.c_str(), static_cast<unsigned>(slot.slot_index + 1u), mult_buf);
                } else {
                    const std::string fmt(loc.get("hover.urinal_hazard"));
                    std::snprintf(out, sizeof(out), fmt.c_str(),
                                  static_cast<unsigned>(slot.slot_index + 1u), tag.c_str(), mult_buf);
                }
            } else {
                std::string desc;
                if (!slot.local_anomaly_ids.empty()) {
                    const auto* a = session.config().find_anomaly(slot.local_anomaly_ids.front());
                    desc = a ? std::string(loc.get(a->name_key)) : slot.local_anomaly_ids.front();
                }
                if (!tag.empty()) {
                    if (!desc.empty()) desc += " · ";
                    desc += tag;
                }
                const std::string fmt(loc.get("hover.urinal_hazard"));
                std::snprintf(out, sizeof(out), fmt.c_str(),
                              static_cast<unsigned>(slot.slot_index + 1u),
                              desc.c_str(), mult_buf);
            }
            return std::string(out);
        }
        return {};
    }

private:
    struct Popup {
        std::string text;
        Vec4 color{1, 1, 1, 1};
        float life{0.0f};
        float max_life{1.5f};
    };

    static Vec4 style_rank_color(StyleRank r) noexcept {
        switch (r) {
            case StyleRank::SSS: return {1.0f, 0.34f, 0.72f, 1.0f};
            case StyleRank::S:   return {1.0f, 0.84f, 0.20f, 1.0f};
            case StyleRank::A:   return {0.32f, 0.92f, 1.0f, 1.0f};
            case StyleRank::B:   return {0.36f, 0.94f, 0.56f, 1.0f};
            case StyleRank::C:   return {0.82f, 0.88f, 0.84f, 1.0f};
            case StyleRank::D:
            default:             return {0.62f, 0.68f, 0.65f, 1.0f};
        }
    }

    void push_tri(Vec2 a, Vec2 b, Vec2 c, Vec4 col) {
        solid_verts_.push_back({a, col});
        solid_verts_.push_back({b, col});
        solid_verts_.push_back({c, col});
    }

    void add_rect(float x, float y, float w, float h, Vec4 col) {
        if (w <= 0.0f || h <= 0.0f) return;
        push_tri({x, y}, {x + w, y}, {x + w, y + h}, col);
        push_tri({x, y}, {x + w, y + h}, {x, y + h}, col);
    }

    void add_panel(float x, float y, float w, float h, Vec4 bg, Vec4 border, float bw = 2.0f) {
        add_rect(x, y, w, h, bg);
        add_rect(x, y, w, bw, border);
        add_rect(x, y + h - bw, w, bw, border);
        add_rect(x, y, bw, h, border);
        add_rect(x + w - bw, y, bw, h, border);
    }

    bool draw_button(float x, float y, float w, float h, std::string_view label,
                     const UiPointerState& ptr, bool highlighted = false, bool enabled = true) {
        const bool hover = enabled && (ptr.mouse_x >= x && ptr.mouse_x <= x + w && ptr.mouse_y >= y && ptr.mouse_y <= y + h);
        Vec4 bg = highlighted ? Vec4{0.92f, 0.74f, 0.16f, 0.94f} : Vec4{0.11f, 0.17f, 0.14f, 0.92f};
        Vec4 bd = highlighted ? Vec4{1.0f, 0.90f, 0.42f, 1.0f} : Vec4{0.62f, 0.76f, 0.68f, 0.45f};
        Vec4 tc = highlighted ? Vec4{0.08f, 0.12f, 0.09f, 1.0f} : Vec4{0.94f, 0.98f, 0.95f, 1.0f};
        if (!enabled) {
            bg.w = 0.45f;
            tc = {0.58f, 0.64f, 0.60f, 0.75f};
        } else if (hover) {
            bg = highlighted ? Vec4{1.0f, 0.84f, 0.24f, 1.0f} : Vec4{0.18f, 0.28f, 0.22f, 0.96f};
            bd = {0.98f, 0.84f, 0.26f, 0.95f};
        }
        add_panel(x, y, w, h, bg, bd);
        font_.draw_text_centered(x + w * 0.5f, y + (h - 17.0f) * 0.5f, 16.5f, label, tc, !highlighted);
        return hover && ptr.mouse_clicked;
    }

    bool draw_slider(float x, float y, float w, float h, std::string_view label,
                     float value, float min_v, float max_v, const UiPointerState& ptr, float& out_val) {
        out_val = value;
        font_.draw_text(x, y, 16.0f, label, {0.88f, 0.94f, 0.90f, 1.0f});
        char vbuf[32];
        std::snprintf(vbuf, sizeof(vbuf), "%.0f%%", ((value - min_v) / std::fmax(0.001f, max_v - min_v)) * 100.0f);
        font_.draw_text(x + w - 46.0f, y, 15.0f, vbuf, {0.98f, 0.84f, 0.28f, 1.0f});

        const float ty = y + 24.0f;
        const float th = h - 24.0f;
        const float norm = clamp_val((value - min_v) / std::fmax(0.001f, max_v - min_v), 0.0f, 1.0f);
        add_panel(x, ty, w, th, {0.05f, 0.08f, 0.07f, 0.92f}, {0.58f, 0.72f, 0.64f, 0.45f}, 1.0f);
        add_rect(x + 2.0f, ty + 2.0f, (w - 4.0f) * norm, th - 4.0f, {0.96f, 0.78f, 0.20f, 0.92f});

        const bool over = (ptr.mouse_x >= x && ptr.mouse_x <= x + w && ptr.mouse_y >= ty - 4.0f && ptr.mouse_y <= ty + th + 4.0f);
        if (over && ptr.mouse_down) {
            const float n = clamp_val((ptr.mouse_x - x) / std::fmax(1.0f, w), 0.0f, 1.0f);
            out_val = min_v + n * (max_v - min_v);
            return true;
        }
        return false;
    }

    void draw_vending_panel(const GameSession& session, const LocalizationCatalog& loc,
                            const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        const float pw = clamp_val(w * 0.56f, 520.0f, 660.0f);
        const float ph = 490.0f;
        const float px = (w - pw) * 0.32f; // Offset slightly left so 3D vending machine glows on the right!
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.06f, 0.10f, 0.08f, 0.93f}, {0.98f, 0.82f, 0.22f, 0.85f});
        font_.draw_text(px + 22.0f, py + 18.0f, 22.0f, loc.get("hud.vending_title"), {0.98f, 0.84f, 0.26f, 1.0f});

        float ry = py + 62.0f;
        const auto& drinks = session.config().drinks;
        for (std::size_t i = 0; i < drinks.size(); ++i) {
            const auto& d = drinks[i];
            const bool equipped = (session.current_drink().id == d.id);
            const bool owned = d.free_forever || session.save_data().has_drink(d.id);
            const bool can_buy = owned || session.save_data().dignity_coins >= d.cost_dignity;

            const float rh = 68.0f;
            const bool hover = (ptr.mouse_x >= px + 20.0f && ptr.mouse_x <= px + pw - 20.0f &&
                                ptr.mouse_y >= ry && ptr.mouse_y <= ry + rh);
            Vec4 bg = equipped ? Vec4{0.16f, 0.26f, 0.19f, 0.95f}
                               : (hover ? Vec4{0.13f, 0.20f, 0.16f, 0.95f} : Vec4{0.09f, 0.13f, 0.11f, 0.90f});
            Vec4 bd = equipped ? Vec4{0.98f, 0.84f, 0.24f, 1.0f} : Vec4{0.58f, 0.72f, 0.64f, 0.35f};
            add_panel(px + 20.0f, ry, pw - 40.0f, rh, bg, bd);

            // Drink stream color swatch
            add_rect(px + 30.0f, ry + 14.0f, 12.0f, rh - 28.0f, d.stream_color_rgba);

            char header[192];
            const std::string_view dname = loc.get(d.name_key);
            std::snprintf(header, sizeof(header), "[%zu] %.*s  (%.2fx)",
                          i + 1u, static_cast<int>(dname.size()), dname.data(), d.score_multiplier);
            font_.draw_text(px + 54.0f, ry + 10.0f, 18.0f, header, {0.96f, 0.98f, 0.96f, 1.0f});
            font_.draw_text(px + 54.0f, ry + 36.0f, 14.0f, loc.get(d.desc_key), {0.74f, 0.84f, 0.78f, 0.95f});

            // Status pill on right
            std::string badge;
            if (equipped) badge = std::string(loc.get("vending.equipped"));
            else if (d.free_forever) badge = std::string(loc.get("vending.free"));
            else if (owned) badge = std::string(loc.get("vending.owned"));
            else {
                char cbuf[64];
                std::snprintf(cbuf, sizeof(cbuf), std::string(loc.get("vending.cost")).c_str(), d.cost_dignity);
                badge = cbuf;
            }
            const Vec4 bcol = equipped ? Vec4{0.34f, 0.96f, 0.56f, 1.0f}
                                       : (can_buy ? Vec4{0.98f, 0.84f, 0.26f, 1.0f} : Vec4{0.62f, 0.62f, 0.62f, 0.8f});
            font_.draw_text(px + pw - 135.0f, ry + 12.0f, 15.0f, badge, bcol);

            if (hover && ptr.mouse_clicked && can_buy) {
                act.select_drink_id = d.id;
            }
            ry += rh + 8.0f;
        }

        if (draw_button(px + pw - 230.0f, py + ph - 48.0f, 210.0f, 36.0f, loc.get("hud.close_hint"), ptr)) {
            act.close_modal_clicked = true;
        }
    }

    void draw_mirror_settings_panel(const GameSession& session, const LocalizationCatalog& loc,
                                    const UiPointerState& ptr, float w, float h,
                                    bool fullscreen, DesktopUiActions& act) {
        const float pw = clamp_val(w * 0.54f, 540.0f, 660.0f);
        const float ph = 580.0f;
        const float px = (w - pw) * 0.66f; // Offset slightly right while camera gazes at left-wall Mirror!
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.06f, 0.10f, 0.09f, 0.93f}, {0.58f, 0.86f, 0.94f, 0.85f});
        font_.draw_text(px + 22.0f, py + 18.0f, 21.0f, loc.get("hud.mirror_settings"), {0.72f, 0.92f, 0.98f, 1.0f});

        const auto& st = session.save_data().settings;
        float cy = py + 56.0f;

        // 1. Language Switcher
        font_.draw_text(px + 22.0f, cy + 6.0f, 16.0f, loc.get("settings.language"), {0.90f, 0.95f, 0.92f, 1.0f});
        const char* locs[3] = {"zh-CN", "zh-TW", "en-US"};
        const char* loc_labels[3] = {"简体中文", "繁體中文", "English"};
        for (int i = 0; i < 3; ++i) {
            if (draw_button(px + 170.0f + i * 116.0f, cy, 108.0f, 34.0f, loc_labels[i], ptr, st.locale == locs[i])) {
                act.select_locale_id = locs[i];
            }
        }
        cy += 46.0f;

        // 2. Volume & Sensitivity Sliders
        act.new_master_vol = st.master_volume;
        act.new_bgm_vol = st.bgm_volume;
        act.new_sfx_vol = st.sfx_volume;
        act.new_sensitivity = st.mouse_sensitivity;

        if (draw_slider(px + 22.0f, cy, pw - 44.0f, 40.0f, loc.get("settings.master_vol"), st.master_volume, 0.0f, 1.0f, ptr, act.new_master_vol)) {
            act.volumes_changed = true;
        }
        cy += 46.0f;
        if (draw_slider(px + 22.0f, cy, pw - 44.0f, 40.0f, loc.get("settings.bgm_vol"), st.bgm_volume, 0.0f, 1.0f, ptr, act.new_bgm_vol)) {
            act.volumes_changed = true;
        }
        cy += 46.0f;
        if (draw_slider(px + 22.0f, cy, pw - 44.0f, 40.0f, loc.get("settings.sfx_vol"), st.sfx_volume, 0.0f, 1.0f, ptr, act.new_sfx_vol)) {
            act.volumes_changed = true;
        }
        cy += 46.0f;
        if (draw_slider(px + 22.0f, cy, pw - 44.0f, 40.0f, loc.get("settings.sensitivity"), st.mouse_sensitivity, 0.25f, 2.50f, ptr, act.new_sensitivity)) {
            act.sensitivity_changed = true;
        }
        cy += 50.0f;

        // 3. Stream Skin Selector (5 skins)
        font_.draw_text(px + 22.0f, cy, 15.5f, loc.get("settings.skin"), {0.90f, 0.95f, 0.92f, 1.0f});
        cy += 24.0f;
        const float sw = (pw - 44.0f - 24.0f) / 5.0f;
        for (uint8_t i = 0; i < static_cast<uint8_t>(StreamSkin::Count); ++i) {
            const auto sk = static_cast<StreamSkin>(i);
            const char* sid = stream_skin_id(sk);
            const std::string lkey = std::string("skin.") + sid;
            if (draw_button(px + 22.0f + i * (sw + 6.0f), cy, sw, 32.0f, loc.get(lkey), ptr, st.equipped_skin_id == sid)) {
                act.select_skin_id = sid;
            }
        }
        cy += 44.0f;

        // 4. Data-Driven Restroom Theme Selector (Weighted Random default + 3 explicit themes)
        font_.draw_text(px + 22.0f, cy, 15.5f, loc.get("settings.theme"), {0.90f, 0.95f, 0.92f, 1.0f});
        cy += 24.0f;
        const auto& themes = session.config().themes;
        if (!themes.empty()) {
            const std::size_t total_btns = themes.size() + 1u;
            const float gap = 6.0f;
            const float tw = (pw - 44.0f - gap * static_cast<float>(total_btns - 1u)) / static_cast<float>(total_btns);
            const std::string_view pref_tid = session.theme_preference();
            if (draw_button(px + 22.0f, cy, tw, 34.0f, loc.get("theme.random.name"), ptr, pref_tid == kRandomThemeId)) {
                act.select_theme_id = kRandomThemeId;
            }
            for (std::size_t i = 0; i < themes.size(); ++i) {
                const auto& th = themes[i];
                if (draw_button(px + 22.0f + static_cast<float>(i + 1u) * (tw + gap), cy, tw, 34.0f,
                                loc.get(th.name_key), ptr, th.id == pref_tid)) {
                    act.select_theme_id = th.id;
                }
            }
        }
        cy += 46.0f;

        // 5. Full-width Borderless Fullscreen Toggle (9:16 Safe-Frame kept quietly on F9 only!)
        if (draw_button(px + 22.0f, cy, pw - 44.0f, 36.0f, loc.get("settings.fullscreen"), ptr, fullscreen)) {
            act.toggle_fullscreen_clicked = true;
        }

        if (draw_button(px + pw - 230.0f, py + ph - 48.0f, 210.0f, 36.0f, loc.get("hud.close_hint"), ptr)) {
            act.close_modal_clicked = true;
        }
    }

    void draw_hygiene_board_panel(const GameSession& session, const LocalizationCatalog& loc,
                                  const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        const float pw = clamp_val(w * 0.80f, 700.0f, 940.0f);
        const float ph = clamp_val(h * 0.82f, 540.0f, 640.0f);
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.06f, 0.10f, 0.08f, 0.95f}, {0.34f, 0.92f, 0.56f, 0.85f});
        font_.draw_text(px + 22.0f, py + 16.0f, 22.0f, loc.get("hud.board_codex"), {0.42f, 0.96f, 0.62f, 1.0f});

        // 2-Tab Codex Switcher: Restroom Anomalies (15) | Urban Anomalies (7 Seven Deadly Sins)
        if (draw_button(px + pw - 436.0f, py + 12.0f, 204.0f, 32.0f, loc.get("board.tab_restroom"), ptr, board_tab_ == 0)) {
            board_tab_ = 0;
        }
        if (draw_button(px + pw - 224.0f, py + 12.0f, 204.0f, 32.0f, loc.get("board.tab_urban"), ptr, board_tab_ == 1)) {
            board_tab_ = 1;
        }

        // Summary Stats Row
        const auto& sv = session.save_data();
        const auto& sn = session.snapshot();
        char sbuf[320];
        if (board_tab_ == 1) {
            std::snprintf(sbuf, sizeof(sbuf), "%.*s: %u/7   |   %.*s: %d%%   |   %.*s",
                          static_cast<int>(loc.get("board.urban_clues_lbl").size()), loc.get("board.urban_clues_lbl").data(),
                          static_cast<unsigned>(sn.urban_clues_found_count),
                          static_cast<int>(loc.get("board.anomaly_level_lbl").size()), loc.get("board.anomaly_level_lbl").data(),
                          static_cast<int>(std::round(sn.anomaly_level * 100.0f)),
                          static_cast<int>(loc.get(sn.exit8_unlocked ? "board.exit8_open" : "board.exit8_sealed").size()),
                          loc.get(sn.exit8_unlocked ? "board.exit8_open" : "board.exit8_sealed").data());
        } else {
            std::snprintf(sbuf, sizeof(sbuf), "%.*s: %lld   |   %.*s: %lld   |   %.*s: %u   |   %.*s: %u   |   %.*s: %d",
                          static_cast<int>(loc.get("board.best_desktop").size()), loc.get("board.best_desktop").data(), static_cast<long long>(sv.best_score_desktop),
                          static_cast<int>(loc.get("board.best_touch").size()), loc.get("board.best_touch").data(), static_cast<long long>(sv.best_score_touch),
                          static_cast<int>(loc.get("board.rounds").size()), loc.get("board.rounds").data(), sv.total_rounds_completed,
                          static_cast<int>(loc.get("board.streak").size()), loc.get("board.streak").data(), sv.best_streak,
                          static_cast<int>(loc.get("hud.coins").size()), loc.get("hud.coins").data(), sv.dignity_coins);
        }
        font_.draw_text(px + 22.0f, py + 52.0f, 15.0f, sbuf, {0.88f, 0.95f, 0.90f, 1.0f});

        const float gx = px + 20.0f;
        const float gy = py + 84.0f;
        if (board_tab_ == 1) {
            // 7 Hidden Urban Circuit Seven Deadly Sins Clue Cards (2 columns x 4 rows)
            const float cw = (pw - 48.0f) / 2.0f;
            const float ch = (ph - 154.0f) / 4.0f;
            const int64_t envy_target = std::max(sv.best_score_desktop, sv.best_score_touch) + 1;
            for (std::size_t i = 0; i < kUrbanClueCount; ++i) {
                const auto& c = kUrbanClues[i];
                const bool found = sv.has_urban_clue(c.id);
                const float cx = gx + static_cast<float>(i % 2u) * (cw + 8.0f);
                const float cy = gy + static_cast<float>(i / 2u) * (ch + 6.0f);
                add_panel(cx, cy, cw, ch - 4.0f,
                          found ? Vec4{0.12f, 0.10f, 0.20f, 0.95f} : Vec4{0.07f, 0.08f, 0.11f, 0.86f},
                          found ? Vec4{0.92f, 0.34f, 0.68f, 0.82f} : Vec4{0.40f, 0.44f, 0.56f, 0.34f}, 1.0f);
                if (found) {
                    font_.draw_text(cx + 10.0f, cy + 7.0f, 15.0f, loc.get(c.title_key), {1.0f, 0.82f, 0.38f, 1.0f});
                    std::string desc(loc.get(c.desc_key));
                    if (c.sin == UrbanSinKind::Envy) {
                        char ebuf[160];
                        std::snprintf(ebuf, sizeof(ebuf), "%s (#1: %lld)", desc.c_str(), static_cast<long long>(envy_target));
                        desc = ebuf;
                    }
                    font_.draw_text_wrapped(cx + 10.0f, cy + 28.0f, cw - 20.0f, 12.5f, desc, {0.86f, 0.90f, 0.98f, 0.94f}, false);
                } else {
                    font_.draw_text(cx + 10.0f, cy + 8.0f, 15.0f, loc.get("board.urban_locked_name"), {0.58f, 0.60f, 0.72f, 0.92f});
                    font_.draw_text_wrapped(cx + 10.0f, cy + 29.0f, cw - 20.0f, 12.0f, loc.get("board.urban_locked_desc"), {0.50f, 0.54f, 0.64f, 0.82f}, false);
                }
            }
        } else {
            // 15-Anomaly Codex Grid (3 columns x 5 rows)
            const float cw = (pw - 56.0f) / 3.0f;
            const float ch = (ph - 154.0f) / 5.0f;

            const auto& anomalies = session.config().anomalies;
            for (std::size_t i = 0; i < anomalies.size() && i < 15u; ++i) {
                const auto& a = anomalies[i];
                bool found = false;
                for (const auto& fid : sv.discovered_anomaly_ids) {
                    if (fid == a.id) { found = true; break; }
                }
                const float cx = gx + static_cast<float>(i % 3u) * (cw + 8.0f);
                const float cy = gy + static_cast<float>(i / 3u) * (ch + 6.0f);
                add_panel(cx, cy, cw, ch - 4.0f,
                          found ? Vec4{0.10f, 0.17f, 0.13f, 0.94f} : Vec4{0.07f, 0.09f, 0.08f, 0.85f},
                          found ? Vec4{0.94f, 0.80f, 0.24f, 0.65f} : Vec4{0.42f, 0.48f, 0.45f, 0.30f}, 1.0f);

                if (found) {
                    char nbuf[128];
                    const std::string_view an = loc.get(a.name_key);
                    std::snprintf(nbuf, sizeof(nbuf), "%.*s (%.2fx)", static_cast<int>(an.size()), an.data(), a.score_multiplier);
                    font_.draw_text(cx + 8.0f, cy + 6.0f, 14.5f, nbuf, {0.98f, 0.86f, 0.32f, 1.0f});
                    font_.draw_text_wrapped(cx + 8.0f, cy + 26.0f, cw - 16.0f, 12.5f, loc.get(a.desc_key), {0.82f, 0.90f, 0.85f, 0.92f}, false);
                } else {
                    font_.draw_text(cx + 8.0f, cy + 8.0f, 14.5f, loc.get("board.locked_name"), {0.54f, 0.60f, 0.57f, 0.90f});
                    font_.draw_text_wrapped(cx + 8.0f, cy + 28.0f, cw - 16.0f, 12.0f, loc.get("board.locked_desc"), {0.48f, 0.54f, 0.51f, 0.80f}, false);
                }
            }
        }

        // Bottom Bar: One-Click Daily Toilet + Close
        if (draw_button(px + 20.0f, py + ph - 50.0f, 240.0f, 38.0f, loc.get("hud.daily_toilet"), ptr, true)) {
            act.daily_toilet_clicked = true;
        }
        if (draw_button(px + pw - 230.0f, py + ph - 50.0f, 210.0f, 38.0f, loc.get("hud.close_hint"), ptr)) {
            act.close_modal_clicked = true;
        }
    }

    void draw_exhibition_panel(const GameSession& session, const LocalizationCatalog& loc,
                               const UiPointerState& ptr, float w, float h,
                               float& card_x, float& card_y, float& card_w, float& card_h,
                               DesktopUiActions& act) {
        const float pw = clamp_val(w * 0.74f, 680.0f, 840.0f);
        const float ph = clamp_val(h * 0.80f, 500.0f, 580.0f);
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.06f, 0.09f, 0.08f, 0.95f}, {0.98f, 0.82f, 0.22f, 0.92f});

        // Left: Live 480x640 CPU-Rendered Exhibition Art Card Texture Quad
        card_h = ph - 48.0f;
        card_w = card_h * (480.0f / 640.0f);
        card_x = px + 24.0f;
        card_y = py + 24.0f;
        add_panel(card_x - 3.0f, card_y - 3.0f, card_w + 6.0f, card_h + 6.0f, {0.15f, 0.18f, 0.16f, 1.0f}, {0.96f, 0.82f, 0.28f, 0.90f});

        // Right: Localized Curator Plaque & Actions
        const float rx = card_x + card_w + 28.0f;
        const float rw = (px + pw) - rx - 22.0f;
        const auto& meta = session.exhibition_art_meta();
        const auto& sn = session.snapshot();

        font_.draw_text(rx, py + 28.0f, 22.0f, loc.get("hud.exhibition_heading"), {0.98f, 0.84f, 0.26f, 1.0f});

        const std::string localized_title = std::string(loc.get(meta.title_loc_key)) + " No." + std::to_string(meta.catalog_number);
        float cy = font_.draw_text_wrapped(rx, py + 68.0f, rw, 19.0f, localized_title, {0.96f, 0.98f, 0.96f, 1.0f});
        cy = font_.draw_text_wrapped(rx, cy + 12.0f, rw, 15.5f, loc.get(meta.critique_loc_key), {0.78f, 0.88f, 0.82f, 0.96f});

        char sbuf[192];
        std::snprintf(sbuf, sizeof(sbuf), "%.*s: %lld   |   %.*s: %s",
                      static_cast<int>(loc.get("hud.score").size()), loc.get("hud.score").data(), static_cast<long long>(sn.score),
                      static_cast<int>(loc.get("hud.style").size()), loc.get("hud.style").data(), style_rank_label(sn.style_rank));
        font_.draw_text(rx, cy + 20.0f, 19.0f, sbuf, style_rank_color(sn.style_rank));

        const std::string qline = "Seed: " + session.share_query();
        font_.draw_text(rx, cy + 52.0f, 14.0f, qline, {0.66f, 0.78f, 0.72f, 0.92f});

        if (sn.unwashed_escape) {
            font_.draw_text(rx, cy + 78.0f, 15.5f, loc.get("exhibition.unwashed_badge"), {1.0f, 0.40f, 0.34f, 1.0f});
        } else if (sn.clean_wash_exit) {
            font_.draw_text(rx, cy + 78.0f, 15.5f, loc.get("exhibition.washed_badge"), {0.34f, 0.96f, 0.56f, 1.0f});
        }

        if (draw_button(rx, py + ph - 108.0f, rw, 40.0f, loc.get("hud.save_png"), ptr)) {
            act.save_card_clicked = true;
        }
        if (draw_button(rx, py + ph - 58.0f, rw, 42.0f, loc.get("hud.next_round"), ptr, true)) {
            act.next_round_clicked = true;
        }
    }

    void draw_cringe_panel(const GameSession& session, const LocalizationCatalog& loc,
                           const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        const auto& sn = session.snapshot();
        const bool is_coverup = (sn.cringe_type == CringeEndingType::SinkCoverUp);
        add_rect(0, 0, w, h, is_coverup ? Vec4{0.04f, 0.12f, 0.15f, 0.42f} : Vec4{0.16f, 0.03f, 0.04f, 0.42f});
        const float pw = clamp_val(w * 0.50f, 460.0f, 580.0f);
        const float ph = 290.0f;
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;
        const Vec4 bd = is_coverup ? Vec4{0.34f, 0.88f, 0.96f, 0.95f} : Vec4{0.94f, 0.28f, 0.26f, 0.95f};
        add_panel(px, py, pw, ph, {0.09f, 0.06f, 0.07f, 0.95f}, bd);
        font_.draw_text_centered(w * 0.5f, py + 24.0f, 25.0f,
                                 loc.get(is_coverup ? "hud.sink_cover_up_heading" : "hud.cringe_heading"), bd);

        font_.draw_text_wrapped(px + 28.0f, py + 76.0f, pw - 56.0f, 18.0f,
                                loc.get(cringe_ending_loc_key(sn.cringe_type)), {0.94f, 0.96f, 0.94f, 1.0f});

        if (!sn.ad_status_loc_key.empty()) {
            font_.draw_text_centered(w * 0.5f, py + 158.0f, 15.0f, loc.get(sn.ad_status_loc_key), {0.98f, 0.78f, 0.32f, 1.0f});
        }

        if (sn.rescue_button_ready) {
            if (draw_button(px + 28.0f, py + ph - 102.0f, pw - 56.0f, 38.0f, loc.get("hud.cringe_rescue"), ptr)) {
                act.rescue_clicked = true;
            }
        }
        if (draw_button(px + 28.0f, py + ph - 54.0f, pw - 56.0f, 40.0f, loc.get("hud.cringe_retry"), ptr, true)) {
            act.next_round_clicked = true;
        }
    }

    void draw_wedding_panel(const GameSession& session, const LocalizationCatalog& loc,
                            const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        // Bottom-docked plaque leaves the entire sunlit 3D Wedding Chapel & couple completely unobstructed!
        const float pw = clamp_val(w * 0.62f, 520.0f, 700.0f);
        const float ph = 156.0f;
        const float px = (w - pw) * 0.5f;
        const float py = h - ph - 22.0f;
        add_panel(px, py, pw, ph, {0.10f, 0.08f, 0.11f, 0.90f}, {0.98f, 0.78f, 0.34f, 0.95f});

        font_.draw_text_centered(w * 0.5f, py + 14.0f, 18.0f, loc.get("wedding.badge"), {1.0f, 0.84f, 0.34f, 1.0f});

        const auto& sn = session.snapshot();
        std::string_view cap = loc.get("wedding.chapel_caption");
        Vec4 cap_col{0.97f, 0.95f, 0.96f, 1.0f};
        if (!sn.wedding_in_chapel) {
            cap = loc.get("wedding.exit_caption");
        } else if (sn.wedding_oops_caption && (sn.wedding_music == WeddingMusicState::OopsPause || sn.wedding_elapsed_sec < 8.2f)) {
            cap = loc.get("wedding.oops_caption");
            cap_col = {1.0f, 0.86f, 0.30f, 1.0f};
        } else if (sn.wedding_music == WeddingMusicState::FuneralMarch) {
            cap = loc.get("wedding.funeral_caption");
            cap_col = {0.82f, 0.86f, 0.96f, 1.0f};
        }
        font_.draw_text_centered(w * 0.5f, py + 52.0f, 17.0f, cap, cap_col);

        if (draw_button(px + pw * 0.5f - 165.0f, py + ph - 54.0f, 330.0f, 40.0f, loc.get("wedding.next_round"), ptr, true)) {
            act.next_round_clicked = true;
        }
    }

    void draw_dawn_ascension_panel(const GameSession& session, const LocalizationCatalog& loc,
                                   const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        const auto& sn = session.snapshot();
        const float pw = clamp_val(w * 0.64f, 520.0f, 720.0f);
        const float ph = 152.0f;
        const float px = (w - pw) * 0.5f;
        const float py = h - ph - 22.0f;
        add_panel(px, py, pw, ph, {0.10f, 0.08f, 0.09f, 0.86f}, {1.00f, 0.84f, 0.36f, 0.94f});
        font_.draw_text_centered(w * 0.5f, py + 14.0f, 19.0f, loc.get("dawn.title"), {1.00f, 0.88f, 0.42f, 1.0f});
        const char* cap_key = sn.dawn_epilogue_ready
            ? "dawn.epilogue_caption"
            : (sn.dawn_parabola_active ? "dawn.parabola_caption"
                                       : (sn.dawn_farewell_line == 0u ? "banter.dawn.farewell.0" : "banter.dawn.farewell.1"));
        font_.draw_text_centered(w * 0.5f, py + 50.0f, 16.0f, loc.get(cap_key), {0.99f, 0.95f, 0.88f, 1.0f});
        if (sn.dawn_epilogue_ready) {
            if (draw_button(px + pw * 0.5f - 170.0f, py + ph - 52.0f, 340.0f, 38.0f, loc.get("dawn.return_btn"), ptr, true)) {
                act.next_round_clicked = true;
            }
        } else if (!sn.dawn_parabola_active) {
            font_.draw_text_centered(w * 0.5f, py + ph - 42.0f, 15.5f, loc.get("dawn.launch_hint"), {1.00f, 0.86f, 0.34f, 1.0f});
        }
    }

    // Dedicated 4-Lane (D F J K) Restroom Piano Rhythm Mini-Game Overlay (cursor unlocked, clickable lanes!)
    void draw_piano_rhythm_panel(const GameSession& session, const LocalizationCatalog& loc,
                                 const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        const auto& sn = session.snapshot();
        const float pw = clamp_val(w * 0.44f, 440.0f, 540.0f);
        const float ph = clamp_val(h * 0.78f, 480.0f, 570.0f);
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.06f, 0.08f, 0.10f, 0.92f}, {0.98f, 0.82f, 0.24f, 0.92f});

        font_.draw_text(px + 20.0f, py + 14.0f, 20.0f,
                        loc.get(sn.piano_style == PianoStyle::Grand ? "piano.title_grand" : "piano.title_upright"),
                        {0.98f, 0.84f, 0.26f, 1.0f});

        // 3 Public-Domain Song Selector Tabs
        const float tab_w = (pw - 52.0f) / 3.0f;
        for (uint8_t s = 0; s < 3u; ++s) {
            if (draw_button(px + 20.0f + static_cast<float>(s) * (tab_w + 6.0f), py + 48.0f, tab_w, 30.0f,
                            loc.get(kPianoSongs[s].name_loc_key), ptr, sn.piano_song_index == s)) {
                act.piano_select_song = static_cast<int8_t>(s);
            }
        }

        // Live Score / Combo / Dignity Coins Strip
        char sbuf[160];
        std::snprintf(sbuf, sizeof(sbuf), "%.*s: %d  ·  Combo x%d (Max %d)  ·  +%d/%d %.*s",
                      static_cast<int>(loc.get("hud.score").size()), loc.get("hud.score").data(), sn.piano_rhythm_score,
                      sn.piano_rhythm_combo, sn.piano_rhythm_max_combo,
                      sn.piano_coins_earned_round, kPianoMaxCoinsPerRound,
                      static_cast<int>(loc.get("hud.coins").size()), loc.get("hud.coins").data());
        font_.draw_text(px + 20.0f, py + 88.0f, 14.0f, sbuf, {0.82f, 0.94f, 0.88f, 1.0f});

        // 4 Scrolling Rhythm Lanes (D / F / J / K)
        const float gx = px + 24.0f;
        const float gy = py + 116.0f;
        const float gw = pw - 48.0f;
        const float gh = ph - 190.0f;
        const float lw = gw / 4.0f;
        const float hit_y = gy + gh - 46.0f;
        static constexpr const char* kLaneLabels[4] = {"D", "F", "J", "K"};
        static constexpr Vec4 kLaneColors[4] = {
            {0.34f, 0.88f, 0.98f, 0.96f},
            {0.38f, 0.96f, 0.56f, 0.96f},
            {0.98f, 0.84f, 0.24f, 0.96f},
            {0.98f, 0.46f, 0.78f, 0.96f}
        };

        add_panel(gx, gy, gw, gh, {0.04f, 0.06f, 0.08f, 0.95f}, {0.42f, 0.56f, 0.62f, 0.55f}, 1.5f);
        for (int l = 0; l < 4; ++l) {
            const float lx = gx + static_cast<float>(l) * lw;
            if (l > 0) add_rect(lx, gy, 1.5f, gh, {0.32f, 0.44f, 0.48f, 0.35f});
            const float fl = sn.piano_lane_flash[static_cast<std::size_t>(l)];
            if (fl > 0.02f) {
                add_rect(lx + 2.0f, gy + 2.0f, lw - 4.0f, gh - 4.0f,
                         {kLaneColors[l].x, kLaneColors[l].y, kLaneColors[l].z, 0.22f * fl});
            }
            // Clickable Lane Receptor Button at bottom (hit line!)
            const bool hit_btn = draw_button(lx + 6.0f, hit_y - 16.0f, lw - 12.0f, 38.0f, kLaneLabels[l], ptr, fl > 0.25f);
            if (hit_btn) act.piano_lane_clicked[static_cast<std::size_t>(l)] = true;
        }
        // Horizontal glowing judgment bar
        add_rect(gx + 2.0f, hit_y - 1.5f, gw - 4.0f, 3.0f, {1.0f, 0.88f, 0.28f, 0.85f});

        // Approaching Piano Notes
        for (uint8_t i = 0; i < sn.piano_visible_note_count && i < PianoRhythmGame::kMaxVisible; ++i) {
            const auto& vn = sn.piano_visible_notes[i];
            const float lx = gx + static_cast<float>(vn.lane) * lw;
            const float ny = gy + vn.norm_y * (hit_y - gy);
            if (ny < gy + 4.0f || ny > gy + gh - 8.0f) continue;
            const Vec4 nc = (vn.state == 3u) ? Vec4{0.62f, 0.20f, 0.20f, 0.72f} : kLaneColors[vn.lane];
            add_rect(lx + 10.0f, ny - 9.0f, lw - 20.0f, 18.0f, nc);
        }

        // Judgment Callout / Song Complete Banner
        if (sn.piano_rhythm_finished) {
            font_.draw_text_centered(px + pw * 0.5f, gy + gh * 0.42f, 22.0f, loc.get("piano.song_complete"), {1.0f, 0.88f, 0.28f, 1.0f});
        } else if (sn.piano_rhythm_verdict_timer > 0.0f && sn.piano_rhythm_verdict != RhythmVerdict::None) {
            const char* vk = (sn.piano_rhythm_verdict == RhythmVerdict::Perfect) ? "rhythm.perfect"
                           : (sn.piano_rhythm_verdict == RhythmVerdict::Great ? "rhythm.great" : "rhythm.miss");
            const Vec4 vc = (sn.piano_rhythm_verdict == RhythmVerdict::Perfect) ? Vec4{1.0f, 0.88f, 0.24f, 1.0f}
                          : (sn.piano_rhythm_verdict == RhythmVerdict::Great ? Vec4{0.34f, 0.94f, 1.0f, 1.0f}
                                                                             : Vec4{0.98f, 0.34f, 0.28f, 1.0f});
            font_.draw_text_centered(px + pw * 0.5f, gy + gh * 0.42f, 22.0f, loc.get(vk), vc);
        }

        if (draw_button(px + 24.0f, py + ph - 52.0f, 175.0f, 36.0f, loc.get("piano.replay"), ptr)) {
            act.piano_select_song = static_cast<int8_t>(sn.piano_song_index);
        }
        if (draw_button(px + pw - 234.0f, py + ph - 52.0f, 210.0f, 36.0f, loc.get("hud.close_hint"), ptr, true)) {
            act.close_modal_clicked = true;
        }
    }

    void draw_pause_panel(bool pointer_lost, const LocalizationCatalog& loc,
                          const UiPointerState& ptr, float w, float h, DesktopUiActions& act) {
        add_rect(0, 0, w, h, {0.02f, 0.04f, 0.03f, 0.56f});
        const float pw = 420.0f;
        const float ph = 368.0f;
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;
        add_panel(px, py, pw, ph, {0.07f, 0.11f, 0.09f, 0.96f}, {0.98f, 0.82f, 0.24f, 0.92f});

        font_.draw_text_centered(w * 0.5f, py + 22.0f, 23.0f, loc.get("pause.title"), {0.98f, 0.84f, 0.26f, 1.0f});
        if (pointer_lost) {
            font_.draw_text_centered(w * 0.5f, py + 56.0f, 14.0f, loc.get("pause.pointer_lost"), {0.82f, 0.90f, 0.85f, 0.92f});
        }

        const float bx = px + 34.0f;
        const float bw = pw - 68.0f;
        float by = py + 92.0f;
        if (draw_button(bx, by, bw, 42.0f, loc.get("pause.resume"), ptr, true)) act.resume_clicked = true;
        by += 52.0f;
        if (draw_button(bx, by, bw, 40.0f, loc.get("pause.restart"), ptr)) act.restart_round_clicked = true;
        by += 50.0f;
        if (draw_button(bx, by, bw, 40.0f, loc.get("pause.settings"), ptr)) act.open_mirror_clicked = true;
        by += 50.0f;
        if (draw_button(bx, by, bw, 40.0f, loc.get("pause.fullscreen"), ptr)) act.toggle_fullscreen_clicked = true;
        by += 50.0f;
        if (draw_button(bx, by, bw, 40.0f, loc.get("pause.quit"), ptr)) act.quit_clicked = true;
    }

    void draw_dev_console_panel(
        const GameSession& session, const LocalizationCatalog& loc,
        const UiPointerState& ptr, float w, float h,
        const DesktopDevConsoleView& dc, DesktopUiActions& act)
    {
        const auto& sn = session.snapshot();
        const float pw = clamp_val(w * 0.56f, 540.0f, 700.0f);
        const float ph = clamp_val(h * 0.72f, 440.0f, 540.0f);
        const float px = (w - pw) * 0.5f;
        const float py = (h - ph) * 0.5f;

        add_panel(px, py, pw, ph, {0.05f, 0.08f, 0.11f, 0.95f}, {0.32f, 0.90f, 0.96f, 0.92f}, 2.0f);
        font_.draw_text(px + 18.0f, py + 12.0f, 19.0f, loc.get("dev.console_title"), {0.34f, 0.92f, 0.98f, 1.0f});
        if (draw_button(px + pw - 96.0f, py + 10.0f, 80.0f, 28.0f, loc.get("dev.close"), ptr)) {
            act.dev_console_close_clicked = true;
        }

        // 1. Live anomaly_level slider + quick buttons + 2D override mode
        float cy = py + 50.0f;
        char abuf[128];
        std::snprintf(abuf, sizeof(abuf), "anomaly: %.2f (S%d, %s) | 2D mix: %.2f (%s)",
                      sn.anomaly_level, sn.anomaly_stage,
                      session.is_debug_anomaly_overridden() ? "Manual" : "Auto",
                      sn.npr_2d_mix, npr2d_override_id(sn.npr_2d_override));
        float an_out = sn.anomaly_level;
        if (draw_slider(px + 18.0f, cy, pw - 36.0f, 38.0f, abuf, sn.anomaly_level, 0.0f, 1.0f, ptr, an_out)) {
            char cbuf[48];
            std::snprintf(cbuf, sizeof(cbuf), "anomaly %.2f", an_out);
            act.dev_console_cmd = cbuf;
        }
        cy += 44.0f;
        const char* kAnomLabels[8] = {"0.0", "0.35", "0.65", "1.0", "Auto", "2D:Auto", "Force2D", "Force3D"};
        const char* kAnomCmds[8]   = {
            "anomaly 0.0", "anomaly 0.35", "anomaly 0.65", "anomaly 1.0", "anomaly auto",
            "npr2d auto", "npr2d force_2d", "npr2d force_3d"
        };
        const float aw = (pw - 36.0f - 42.0f) / 8.0f;
        for (int i = 0; i < 8; ++i) {
            const bool active =
                (i == 4 && !session.is_debug_anomaly_overridden()) ||
                (i == 5 && sn.npr_2d_override == Npr2dOverrideMode::Auto) ||
                (i == 6 && sn.npr_2d_override == Npr2dOverrideMode::Force2D) ||
                (i == 7 && sn.npr_2d_override == Npr2dOverrideMode::Force3D);
            if (draw_button(px + 18.0f + i * (aw + 6.0f), cy, aw, 26.0f, kAnomLabels[i], ptr, active)) {
                act.dev_console_cmd = kAnomCmds[i];
            }
        }

        // 2. Venue / Theme Switcher + Car Toggle
        cy += 38.0f;
        font_.draw_text(px + 18.0f, cy, 13.5f, loc.get("dev.venues_heading"), {0.76f, 0.88f, 0.94f, 0.95f});
        cy += 20.0f;
        const char* kVenLabels[6] = {"Office", "90s School", "Nightclub", "Comic-Con", "Urban", "Car"};
        const char* kVenCmds[6]   = {"venue office", "venue school", "venue nightclub", "venue comic_con", "venue urban", "car"};
        const float vw = (pw - 36.0f - 30.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const bool is_cur = (i < 5) && (static_cast<int>(sn.exterior_venue_kind) == i);
            if (draw_button(px + 18.0f + i * (vw + 6.0f), cy, vw, 28.0f, kVenLabels[i], ptr, is_cur || (i == 5 && sn.in_vehicle))) {
                act.dev_console_cmd = kVenCmds[i];
            }
        }

        // 3. Clues, Dawn Ascension & Character Studio Shortcuts
        cy += 38.0f;
        const char* kActLabels[5] = {"Next Clue", "All 7 Clues", "Reset Clues", "Dawn Exit 8", "Char Studio"};
        const char* kActCmds[5]   = {"clues next", "clues all", "clues reset", "dawn", "character"};
        const float qw = (pw - 36.0f - 24.0f) / 5.0f;
        for (int i = 0; i < 5; ++i) {
            if (draw_button(px + 18.0f + i * (qw + 6.0f), cy, qw, 30.0f, kActLabels[i], ptr, i >= 3)) {
                act.dev_console_cmd = kActCmds[i];
            }
        }

        // 4. Scrollable Recent Command Output Log
        cy += 42.0f;
        const float log_h = std::fmax(100.0f, (py + ph - 58.0f) - cy);
        add_panel(px + 18.0f, cy, pw - 36.0f, log_h, {0.03f, 0.05f, 0.07f, 0.94f}, {0.35f, 0.50f, 0.58f, 0.48f}, 1.0f);
        const std::size_t max_lines = static_cast<std::size_t>(std::max(1, static_cast<int>((log_h - 12.0f) / 17.0f)));
        const std::size_t start_l = (dc.log_lines.size() > max_lines) ? (dc.log_lines.size() - max_lines) : 0u;
        float ly = cy + 8.0f;
        for (std::size_t i = start_l; i < dc.log_lines.size(); ++i) {
            font_.draw_text(px + 26.0f, ly, 13.0f, dc.log_lines[i], {0.80f, 0.92f, 0.95f, 0.96f});
            ly += 17.0f;
        }

        // 5. Typed Command Input Bar
        const float iy = py + ph - 46.0f;
        add_panel(px + 18.0f, iy, pw - 36.0f, 32.0f, {0.02f, 0.04f, 0.06f, 0.98f}, {0.34f, 0.92f, 0.98f, 0.85f}, 1.5f);
        std::string prompt = "> ";
        prompt.append(dc.input_buffer);
        prompt.push_back('_');
        font_.draw_text(px + 26.0f, iy + 7.0f, 15.0f, prompt, {0.98f, 0.96f, 0.82f, 1.0f});
    }

    FontAtlasRenderer font_{};
    std::vector<rhi::Vertex2D> solid_verts_;
    rhi::TextureHandle card_tex_{};
    uint32_t uploaded_card_round_{0};
    uint64_t uploaded_card_seed_{0};

    std::string toast_text_;
    float toast_timer_{0.0f};
    std::string banter_text_;
    float banter_timer_{0.0f};
    uint32_t last_banter_seq_{0};
    float rank_bounce_{0.0f};
    StyleRank prev_rank_{StyleRank::D};
    uint32_t last_combo_seq_{0};
    std::array<Popup, 6> popups_{};
    std::size_t popup_cursor_{0};
    int board_tab_{0};
};

} // namespace gp::app
