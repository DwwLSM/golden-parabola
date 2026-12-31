// =============================================================================
// src/app/main.cpp — Golden Parabola Flagship Desktop & Emscripten Shell
// =============================================================================
// Responsibilities:
//   - Owns heap-allocated AppState, SDL3 window, OpenGL 3.3/4.1 Core / WebGL 2
//     context, GlRenderBackend, ProceduralAudioEngine, GameSession,
//     FluidParticleSystem, DesktopUiOverlay (SIL OFL subset font + textured
//     Exhibition Art Card), and optional Dev-only Dear ImGui.
//   - Translates raw SDL3 mouse/keyboard/gamepad/touch events into semantic
//     inputs (keeping A/D anti-slip strictly separate from Q/E split stream).
//   - Drives smooth diegetic camera easing, 3D PUSH/PULL door signage, raycast
//     fixture highlights, FOV kick, 50ms Perfect Final Drop hitstop + golden
//     flash, SDL3 gamepad haptics, F11/Alt+Enter fullscreen, and full Web C ABI.
// =============================================================================

#include "app/character_studio.hpp"
#include "app/comic_con/comic_con_graphics.hpp"
#include "app/comic_con/comic_con_types.hpp"
#include "app/exterior_mesh_builder.hpp"
#include "app/hud_renderer.hpp"
#include "app/mega_venues/interior_mapping.hpp"
#include "app/mega_venues/mega_venue_graphics.hpp"
#include "app/mega_venues/mega_venue_types.hpp"
#include "app/mesh_builder.hpp"
#include "app/particle_system.hpp"
#include "app/platform_bridge.hpp"
#include "app/school_graphics.hpp"
#include "app/ui_overlay.hpp"
#include "app/urban_circuit/urban_circuit_builder.hpp"
#include "audio/audio_engine.hpp"
#include "core/config_loader.hpp"
#include "core/dev_console.hpp"
#include "core/game_session.hpp"
#include "rhi/rhi_gl.hpp"

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#if GP_HAS_IMGUI
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace {

struct TouchFinger {
    SDL_FingerID id{0};
    float x{0.0f};
    float y{0.0f};
    bool active{false};
};

struct AppState {
    SDL_Window* window{nullptr};
    SDL_GLContext gl_ctx{nullptr};
    SDL_Gamepad* gamepad{nullptr};
    gp::rhi::GlRenderBackend rhi{};
    gp::audio::ProceduralAudioEngine audio{};
    gp::GameSession session{};
    gp::LocalizationCatalog loc{};
    gp::app::HudRenderer hud{};
    gp::app::DesktopUiOverlay desktop_ui{};
    gp::app::FluidRibbonBuilder ribbon_primary{};
    gp::app::FluidRibbonBuilder ribbon_secondary{};
    gp::app::WetSplatBuilder splat_builder{};
    gp::app::PlacedTissueBuilder placed_tissue_builder{};
    gp::app::PianoKeyboardBuilder piano_keys_builder{};
    gp::app::FluidParticleSystem particles{};

    // Static & dynamic GPU meshes
    gp::rhi::MeshHandle mesh_room{};
    gp::rhi::MeshHandle mesh_exterior_venue{};
    gp::rhi::MeshHandle mesh_bunny_girl_tray{};
    gp::rhi::MeshHandle mesh_bunny_girl_empty{};
    gp::rhi::MeshHandle mesh_bunny_uncle_tray{};
    gp::rhi::MeshHandle mesh_bunny_uncle_empty{};
    gp::rhi::MeshHandle mesh_bunny_anime{};
    gp::rhi::MeshHandle mesh_bunny_retro{};
    gp::rhi::TextureHandle tex_bunny_face{};
    gp::rhi::TextureHandle tex_bunny_face_sdf{};
    gp::rhi::TextureHandle tex_uncle_face{};
    gp::rhi::TextureHandle tex_studio_alt_face{};
    gp::rhi::TextureHandle tex_studio_face2{};
    gp::rhi::TextureHandle tex_succubus_face{};
    gp::rhi::TextureHandle tex_succubus_classic_face{};
    gp::rhi::TextureHandle tex_shiden_face{};
    gp::rhi::TextureHandle tex_shiden_classic_face{};
    std::array<gp::rhi::TextureHandle, 6> tex_sin_ghost_faces{};         // face_variant 5..10 (Gluttony..Envy)
    std::array<gp::rhi::TextureHandle, 6> tex_sin_ghost_classic_faces{}; // ClassicAnime A/B faces for Studio
    gp::rhi::TextureHandle tex_nextgen_face{};
    gp::rhi::TextureHandle tex_nextgen_alt_face{};
    gp::rhi::TextureHandle tex_school_atlas{};
    gp::rhi::TextureHandle tex_comic_con_atlas{};
    std::array<gp::rhi::MeshHandle, gp::app::comic_con::kChunkCount> mesh_comic_con_chunks{};
    std::array<gp::app::comic_con::Aabb3, gp::app::comic_con::kChunkCount> comic_con_chunk_aabbs{};
    std::array<float, gp::app::comic_con::kChunkCount> comic_con_chunk_gloss{};
    std::array<gp::rhi::MeshHandle, gp::app::CharacterRegistry::count()> mesh_registry_chars{};
    bool comic_con_built{false};
    // v0.1.15.1 Procedural Mega Editions (School / Nightclub / Office) + Interior Mapping Skyline
    static constexpr std::size_t kMaxMegaChunks = 8;
    std::array<gp::rhi::MeshHandle, kMaxMegaChunks> mesh_mega_chunks{};
    std::array<gp::app::mega_venues::Aabb3, kMaxMegaChunks> mega_chunk_aabbs{};
    std::array<float, kMaxMegaChunks> mega_chunk_gloss{};
    std::array<gp::app::mega_venues::MegaChunkPass, kMaxMegaChunks> mega_chunk_pass{};
    std::size_t mega_chunk_count{0};
    gp::Vec3 mega_sky_color{0.58f, 0.78f, 0.96f};
    float mega_skyline_night_mix{0.20f};
    gp::rhi::TextureHandle tex_interior_map_atlas{};
    gp::rhi::TextureHandle tex_mega_signage_atlas{};
    bool cached_mega_built{false};
    gp::ExteriorVenueKind cached_mega_kind{gp::ExteriorVenueKind::Office};
    gp::ExteriorEdition cached_mega_edition{gp::ExteriorEdition::Classic};
    uint64_t cached_mega_seed{0ULL};
    gp::SchoolTimeMood cached_mega_school_mood{gp::SchoolTimeMood::SunlitAfternoon};
    // 5th Venue "Urban Circuit" + Sleek Arcade Race Car + Dawn Coastal Overpass + Lilith Succubus
    std::array<gp::rhi::MeshHandle, kMaxMegaChunks> mesh_urban_chunks{};
    std::array<gp::app::mega_venues::Aabb3, kMaxMegaChunks> urban_chunk_aabbs{};
    std::array<float, kMaxMegaChunks> urban_chunk_gloss{};
    std::array<gp::app::mega_venues::MegaChunkPass, kMaxMegaChunks> urban_chunk_pass{};
    std::size_t urban_chunk_count{0};
    gp::rhi::TextureHandle tex_urban_signage_atlas{};
    gp::rhi::MeshHandle mesh_car_chassis{};
    gp::rhi::MeshHandle mesh_car_headlights{};
    gp::rhi::MeshHandle mesh_car_brakelights{};
    gp::rhi::MeshHandle mesh_car_wheel{};
    gp::rhi::MeshHandle mesh_dawn_overpass{};
    gp::rhi::MeshHandle mesh_succubus_guide{};
    std::array<gp::rhi::MeshHandle, gp::kUrbanClueCount> mesh_sin_ghosts{}; // 0..5 new sin ghosts, 6 = Lilith
    bool urban_built{false};
    uint64_t cached_urban_seed{0ULL};
    uint32_t last_drift_emit_seq{0u};
    gp::rhi::MeshHandle mesh_school_panels{};
    gp::rhi::MeshHandle mesh_school_glass{};
    gp::rhi::MeshHandle mesh_school_fan{};
    gp::rhi::MeshHandle mesh_school_locker_door_a{};
    gp::rhi::MeshHandle mesh_school_locker_door_b{};
    std::array<gp::rhi::MeshHandle, 7> mesh_school_locker_props{};
    gp::rhi::MeshHandle mesh_school_keeper_auntie{};
    gp::rhi::MeshHandle mesh_school_keeper_uncle{};
    gp::rhi::MeshHandle mesh_school_dean{};
    gp::rhi::MeshHandle mesh_school_classmate{};
    gp::SchoolTimeMood cached_school_mood{gp::SchoolTimeMood::SunlitAfternoon};
    gp::SchoolChalkboardKind cached_school_chalk{gp::SchoolChalkboardKind::ParabolaMath};
    uint8_t cached_school_motto{255u};
    uint8_t cached_school_flavor{255u};
    uint32_t cached_school_prop_seed{0u};
    bool cached_school_built{false};
    gp::BunnyServerVariant cached_anime_variant{gp::BunnyServerVariant::AnimeStraightDrop};
    gp::BunnyFaceStyle cached_anime_face{gp::BunnyFaceStyle::ProceduralAnime};
    gp::BunnyEarPose cached_anime_ear{gp::BunnyEarPose::Upright};
    bool cached_anime_drink{true};
    bool cached_anime_built{false};
    gp::BunnyEarPose cached_retro_ear{gp::BunnyEarPose::Upright};
    bool cached_retro_drink{true};
    bool cached_retro_built{false};
    std::array<gp::rhi::MeshHandle, gp::ExteriorVenueSpec::kMaxPickups> mesh_ext_pickups{};
    gp::rhi::MeshHandle mesh_stall_enclosure{};
    gp::rhi::MeshHandle mesh_stall_door{};
    gp::rhi::MeshHandle mesh_toilet{};
    gp::rhi::MeshHandle mesh_tissue_dispenser{};
    gp::rhi::MeshHandle mesh_held_tissue_dry{};
    gp::rhi::MeshHandle mesh_held_tissue_wet{};
    gp::rhi::MeshHandle mesh_piano_upright{};
    gp::rhi::MeshHandle mesh_piano_grand{};
    gp::rhi::MeshHandle mesh_piano_keys{};
    gp::rhi::MeshHandle mesh_mirror{};
    gp::rhi::MeshHandle mesh_board{};
    gp::rhi::MeshHandle mesh_hand_dryer{};
    gp::rhi::MeshHandle mesh_vending{};
    gp::rhi::MeshHandle mesh_exit_door{};
    gp::rhi::MeshHandle mesh_door_sign_push{};
    gp::rhi::MeshHandle mesh_door_sign_pull{};
    gp::rhi::MeshHandle mesh_urinal{};
    gp::rhi::MeshHandle mesh_urinal_compact{};
    gp::rhi::MeshHandle mesh_urinal_oversized{};
    gp::rhi::MeshHandle mesh_urinal_trough{};
    gp::rhi::MeshHandle mesh_trough_bridge{};
    gp::rhi::MeshHandle mesh_trough_endcap{};
    gp::rhi::MeshHandle mesh_urinal_steel{};
    gp::rhi::MeshHandle mesh_privacy_divider{};
    gp::rhi::MeshHandle mesh_broken_divider{};
    gp::rhi::MeshHandle mesh_pipe_riser{};
    gp::rhi::MeshHandle mesh_out_of_order{};
    gp::rhi::MeshHandle mesh_clogged_water{};
    gp::rhi::MeshHandle mesh_clogged_trough_water{};
    gp::rhi::MeshHandle mesh_prop_pen{};
    gp::rhi::MeshHandle mesh_prop_sticker{};
    gp::rhi::MeshHandle mesh_prop_ice{};
    gp::rhi::MeshHandle mesh_prop_cake{};
    gp::rhi::MeshHandle mesh_floor_tissue{};
    gp::rhi::MeshHandle mesh_passerby_woman{};
    gp::rhi::MeshHandle mesh_mopping_auntie{};
    gp::rhi::MeshHandle mesh_mop_bucket{};
    gp::rhi::MeshHandle mesh_wedding_couple{};
    gp::rhi::MeshHandle mesh_wedding_chapel{};
    gp::rhi::MeshHandle mesh_wet_sign{};
    gp::rhi::MeshHandle mesh_neighbor_boss{};
    gp::rhi::MeshHandle mesh_neighbor_fire{};
    gp::rhi::MeshHandle mesh_neighbor_peek{};
    gp::rhi::MeshHandle mesh_watermelon_guy{};
    gp::rhi::MeshHandle mesh_fan{};
    gp::rhi::MeshHandle mesh_fly{};
    gp::rhi::MeshHandle mesh_bonus_ring{};
    gp::rhi::MeshHandle mesh_stream_primary{};
    gp::rhi::MeshHandle mesh_stream_secondary{};
    gp::rhi::MeshHandle mesh_particles{};
    gp::rhi::MeshHandle mesh_splats{};
    gp::rhi::MeshHandle mesh_placed_tissues_dry{};
    gp::rhi::MeshHandle mesh_placed_tissues_wet{};

    bool running{true};
    bool ready{false};
    bool door_opened{true};
    bool fullscreen{false};
    bool portrait_preview{false};
    bool pointer_locked{false};
    bool web_pointer_locked{false};
    bool touch_mode{false};
    float time_sec{0.0f};
    uint64_t last_ticks_ns{0};
    float throttle_val{1.0f};
    gp::StreamSkin equipped_skin{gp::StreamSkin::AmberGold};
    std::string assets_dir{"assets"};
    std::string cached_hud_json;
    std::string cached_share_query;
    gp::GameBeat prev_beat{gp::GameBeat::Lobby};

    // Smooth Diegetic Camera & Arcade Juice State
    bool cam_initialized{false};
    gp::Vec3 cam_eye_smooth{0.0f, 1.62f, 2.35f};
    gp::Vec3 cam_target_smooth{0.0f, 1.60f, 1.35f};
    float fov_deg_smooth{66.0f};
    float station_return_timer{0.0f};
    float hud_top_inset_css{54.0f};
    float last_dpi_scale{1.0f};
    gp::MouseLookFilter mouse_filter{};
    gp::LobbyPointerTapFilter lobby_tap_filter{};
    float recent_touch_suppress_mouse_sec{0.0f};
    float hitstop_timer{0.0f};
    float perfect_flash{0.0f};
    float particle_emit_accum{0.0f};
    float faucet_flow_timer{0.0f};
    float masking_rumble_cooldown{0.0f};
    float web_modal_esc_debounce{0.0f};
    std::string active_theme_id;
    bool active_has_window{false};
    uint8_t active_stall_count{0};
    gp::FloorPlanKind active_floor_plan{gp::FloorPlanKind::Classic};
    uint64_t active_room_seed{0};
    uint32_t active_room_round{0};
    float lobby_door_angle_smooth{0.0f};
    std::array<float, 3> stall_door_angle_smooth{0.0f, 0.0f, 0.0f};
    std::array<float, gp::ExteriorVenueSpec::kSchoolLockerCount> school_locker_angle_smooth{};

    // Desktop Mouse Pointer State for Interactive In-Viewport Menus
    gp::app::UiPointerState ui_ptr{};

    // Multi-touch tracking + Virtual Mobile Touch Controls (WebAssembly Portrait & Landscape!)
    TouchFinger fingers[4]{};
    float touch_move_strafe{0.0f};
    float touch_move_forward{0.0f};
    float touch_look_dx{0.0f};
    float touch_look_dy{0.0f};
    bool touch_crouch_toggled{false};
    bool touch_interact_queued{false};

    // Pending one-shot frame inputs accumulated from SDL events
    gp::SemanticInputFrame frame_input{};

    // Interactive Character Studio mode (v0.1.14.3 — shared Wasm binary, zero Pointer Lock!)
    bool studio_mode{false};
    int studio_vp_w{0};
    int studio_vp_h{0};
    gp::app::CharacterStudioController studio{};

    // Phase 4: In-Game Dev Console State (Desktop & Web parity!)
    bool dev_console_open{false};
    std::string dev_console_input;
    std::vector<std::string> dev_console_log;
    std::string cached_dev_cmd_json;
};

std::unique_ptr<AppState> g_app_owner;
AppState* g_app = nullptr;

std::string resolve_assets_dir() {
#if defined(__EMSCRIPTEN__)
    return "/assets";
#else
    if (const char* base = SDL_GetBasePath()) {
        std::string p = std::string(base) + "assets";
        std::string probe = p + "/data/anomalies.json";
        if (std::FILE* fp = std::fopen(probe.c_str(), "rb")) {
            std::fclose(fp);
            return p;
        }
    }
    return "assets";
#endif
}

gp::StreamSkin skin_from_id(std::string_view id) noexcept {
    for (uint8_t i = 0; i < static_cast<uint8_t>(gp::StreamSkin::Count); ++i) {
        const auto s = static_cast<gp::StreamSkin>(i);
        if (id == gp::stream_skin_id(s)) return s;
    }
    return gp::StreamSkin::AmberGold;
}

bool is_modal_or_pause_beat(gp::GameBeat b) noexcept {
    return b == gp::GameBeat::MirrorSettings ||
           b == gp::GameBeat::HygieneBoard ||
           b == gp::GameBeat::VendingMachine ||
           b == gp::GameBeat::ExhibitionSummary ||
           b == gp::GameBeat::CringeEnding ||
           b == gp::GameBeat::WeddingEnding ||
           b == gp::GameBeat::PianoRhythm ||
           b == gp::GameBeat::PausedMenu ||
           b == gp::GameBeat::PausedPointerLost;
}

bool is_station_camera_beat(gp::GameBeat b) noexcept {
    return b == gp::GameBeat::VendingMachine ||
           b == gp::GameBeat::MirrorSettings ||
           b == gp::GameBeat::HygieneBoard ||
           b == gp::GameBeat::PianoRhythm ||
           b == gp::GameBeat::ExitFaucet ||
           b == gp::GameBeat::ExitStealthWash ||
           b == gp::GameBeat::ExitDoor ||
           b == gp::GameBeat::Approach;
}

bool is_pointer_locked_authoritative(const AppState& app) noexcept {
    if (!app.window) return false;
#if defined(__EMSCRIPTEN__)
    return SDL_GetWindowRelativeMouseMode(app.window) || app.web_pointer_locked;
#else
    return SDL_GetWindowRelativeMouseMode(app.window);
#endif
}

void set_pointer_lock(AppState& app, bool lock) {
    if (!app.window) return;
    if (app.touch_mode || app.dev_console_open || is_modal_or_pause_beat(app.session.snapshot().beat)) {
        lock = false;
    }

    const bool sdl_locked = SDL_GetWindowRelativeMouseMode(app.window);
    const bool any_locked = sdl_locked || app.pointer_locked || app.web_pointer_locked;
    if (!lock) {
        if (sdl_locked || app.pointer_locked || app.web_pointer_locked) {
            SDL_SetWindowRelativeMouseMode(app.window, false);
        }
        if (!SDL_CursorVisible() || any_locked) {
            SDL_ShowCursor();
        }
        app.web_pointer_locked = false;
        app.pointer_locked = SDL_GetWindowRelativeMouseMode(app.window);
        if (any_locked) {
            app.mouse_filter.on_lock_transition(false, true);
        }
#if defined(__EMSCRIPTEN__)
        EM_ASM({
            if (document.pointerLockElement && typeof document.exitPointerLock === 'function') {
                try { document.exitPointerLock(); } catch (e) {}
            }
        });
#endif
        return;
    }

    if (!sdl_locked) {
        SDL_SetWindowRelativeMouseMode(app.window, true);
    }
    app.pointer_locked = is_pointer_locked_authoritative(app);
    if (!any_locked || app.pointer_locked) {
        app.mouse_filter.trigger_warmup(true);
        app.mouse_filter.on_lock_transition(app.pointer_locked, true);
    }
}

void toggle_fullscreen(AppState& app) {
#if !defined(__EMSCRIPTEN__)
    app.fullscreen = !app.fullscreen;
    SDL_SetWindowFullscreen(app.window, app.fullscreen);
#else
    (void)app;
#endif
}

void switch_locale(AppState& app, std::string_view locale_id) {
    if (auto lr = gp::load_localization(app.assets_dir, locale_id)) {
        app.loc = std::move(lr.value());
        app.session.save_data_mut().settings.locale = std::string(locale_id);
        gp::app::save_progress_platform(app.session.save_data());
    }
}

void apply_audio_settings(AppState& app) {
    const auto& st = app.session.save_data().settings;
    app.audio.set_volumes(st.master_volume, st.bgm_volume, st.sfx_volume);
}

void ensure_comic_con_assets(AppState& app) {
    if (app.comic_con_built) return;
    const auto cc = gp::app::comic_con::build_all_comic_con_meshes();
    for (std::size_t ci = 0; ci < gp::app::comic_con::kChunkCount; ++ci) {
        const auto& ch = cc.chunks[ci];
        app.comic_con_chunk_aabbs[ci] = ch.local_aabb;
        app.comic_con_chunk_gloss[ci] = ch.glossiness;
        if (!ch.mesh.indices.empty()) {
            app.mesh_comic_con_chunks[ci] = app.rhi.create_static_mesh(ch.mesh.vertices, ch.mesh.indices);
        }
    }
    const auto atlas = gp::app::comic_con::generate_comic_con_atlas(app.assets_dir + "/fonts/gp_ui_subset.ttf");
    app.tex_comic_con_atlas = app.rhi.create_texture_rgba8(atlas.width, atlas.height, atlas.pixels.data(), true);

    if (!app.tex_studio_alt_face.valid()) {
        const auto alt_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::linglong::face_recipe());
        app.tex_studio_alt_face = app.rhi.create_texture_rgba8(alt_img.width, alt_img.height, alt_img.pixels.data(), true);
    }
    if (!app.tex_studio_face2.valid()) {
        const auto f2_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::suyue::face_recipe());
        app.tex_studio_face2 = app.rhi.create_texture_rgba8(f2_img.width, f2_img.height, f2_img.pixels.data(), true);
    }
    if (!app.tex_succubus_face.valid()) {
        const auto sf_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::succubus::face_recipe());
        app.tex_succubus_face = app.rhi.create_texture_rgba8(sf_img.width, sf_img.height, sf_img.pixels.data(), true);
    }
    if (!app.tex_shiden_face.valid()) {
        const auto sh_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::shiden_empress::face_recipe());
        app.tex_shiden_face = app.rhi.create_texture_rgba8(sh_img.width, sh_img.height, sh_img.pixels.data(), true);
    }

    // Lazily build & cache every CharacterRegistry entry referenced by Comic-Con CoserSlots ONCE!
    // Share ONE baked SDF torso across all NPR characters (Bunny, Linglong, Suyue, Neko Idol) for fast load!
    const gp::app::MeshData shared_sdf_base = gp::app::bunny_sdf::bake_body_surface_nets();
    const auto& ev = app.session.current_round().exterior_venue;
    const auto all_specs = gp::app::CharacterRegistry::all();
    for (uint8_t si = 0; si < ev.coser_slot_count; ++si) {
        const auto* spec = gp::app::CharacterRegistry::find(ev.coser_slots[si].character_id);
        if (!spec) continue;
        const std::size_t idx = static_cast<std::size_t>(spec - all_specs.data());
        if (idx >= app.mesh_registry_chars.size() || app.mesh_registry_chars[idx].valid()) continue;
        gp::app::CharacterBuildContext ctx{};
        ctx.holding_drink = true;
        ctx.cached_sdf_base = &shared_sdf_base;
        const auto md = gp::app::CharacterRegistry::build_mesh(*spec, ctx);
        if (!md.indices.empty()) {
            app.mesh_registry_chars[idx] = app.rhi.create_static_mesh(md.vertices, md.indices);
        }
    }
    app.comic_con_built = true;
}

void ensure_mega_venue_assets(AppState& app, const gp::ExteriorVenueSpec& ev) {
    if (!ev.is_mega_edition()) return;
    if (app.cached_mega_built &&
        app.cached_mega_kind == ev.kind &&
        app.cached_mega_edition == ev.edition &&
        app.cached_mega_seed == ev.mega_seed &&
        (ev.kind != gp::ExteriorVenueKind::School90s || app.cached_mega_school_mood == ev.school_mood)) {
        return;
    }

    if (!app.tex_interior_map_atlas.valid()) {
        const auto im = gp::app::mega_venues::generate_interior_mapping_atlas();
        app.tex_interior_map_atlas = app.rhi.create_texture_rgba8(im.width, im.height, im.pixels.data(), true);
    }

    gp::app::mega_venues::MegaVenueBundle bundle{};
    if (ev.kind == gp::ExteriorVenueKind::School90s) {
        bundle = gp::app::mega_venues::build_mega_school_meshes(ev);
    } else if (ev.kind == gp::ExteriorVenueKind::Nightclub) {
        bundle = gp::app::mega_venues::build_mega_nightclub_meshes(ev);
    } else {
        bundle = gp::app::mega_venues::build_mega_office_meshes(ev);
    }

    app.mega_sky_color = bundle.sky_color;
    app.mega_skyline_night_mix = bundle.skyline_night_mix;
    app.mega_chunk_count = std::min(bundle.chunks.size(), AppState::kMaxMegaChunks);
    for (std::size_t ci = 0; ci < app.mega_chunk_count; ++ci) {
        const auto& ch = bundle.chunks[ci];
        app.mega_chunk_aabbs[ci] = ch.local_aabb;
        app.mega_chunk_gloss[ci] = ch.glossiness;
        app.mega_chunk_pass[ci] = ch.pass;
        if (ch.mesh.indices.empty()) continue;
        if (app.mesh_mega_chunks[ci].valid()) {
            app.rhi.replace_static_mesh(app.mesh_mega_chunks[ci], ch.mesh.vertices, ch.mesh.indices);
        } else {
            app.mesh_mega_chunks[ci] = app.rhi.create_static_mesh(ch.mesh.vertices, ch.mesh.indices);
        }
    }

    const auto sign_tex = gp::app::mega_venues::generate_mega_venue_signage_atlas(
        ev.kind, ev.mega_accent_palette, app.assets_dir + "/fonts/gp_ui_subset.ttf");
    if (app.tex_mega_signage_atlas.valid()) {
        app.rhi.update_texture_rgba8(app.tex_mega_signage_atlas, sign_tex.width, sign_tex.height, sign_tex.pixels.data());
    } else {
        app.tex_mega_signage_atlas = app.rhi.create_texture_rgba8(sign_tex.width, sign_tex.height, sign_tex.pixels.data(), true);
    }

    app.cached_mega_built = true;
    app.cached_mega_kind = ev.kind;
    app.cached_mega_edition = ev.edition;
    app.cached_mega_seed = ev.mega_seed;
    app.cached_mega_school_mood = ev.school_mood;
}

void ensure_succubus_guide_assets(AppState& app) {
    if (!app.tex_succubus_face.valid()) {
        const auto sf_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::succubus::face_recipe());
        app.tex_succubus_face = app.rhi.create_texture_rgba8(sf_img.width, sf_img.height, sf_img.pixels.data(), true);
    }
    if (!app.tex_shiden_face.valid()) {
        const auto sh_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::shiden_empress::face_recipe());
        app.tex_shiden_face = app.rhi.create_texture_rgba8(sh_img.width, sh_img.height, sh_img.pixels.data(), true);
    }
    if (!app.mesh_succubus_guide.valid()) {
        if (const auto* spec = gp::app::CharacterRegistry::find("succubus_anomaly")) {
            gp::app::CharacterBuildContext ctx{};
            const auto md = gp::app::CharacterRegistry::build_mesh(*spec, ctx);
            if (!md.indices.empty()) {
                app.mesh_succubus_guide = app.rhi.create_static_mesh(md.vertices, md.indices);
                app.mesh_sin_ghosts[static_cast<std::size_t>(gp::UrbanSinKind::Lust)] = app.mesh_succubus_guide;
            }
        }
    }
    // Lazily generate the 6 remaining Seven Deadly Sins Ghost Girl face textures & meshes (reusing 1 SDF bake!)
    bool need_any_ghost = false;
    for (std::size_t gi = 0; gi < 6u; ++gi) {
        if (!app.tex_sin_ghost_faces[gi].valid()) {
            const auto img = gp::app::bunny_head::generate_anime_face_texture(
                gp::app::sin_ghost_face_recipe(gi));
            app.tex_sin_ghost_faces[gi] = app.rhi.create_texture_rgba8(img.width, img.height, img.pixels.data(), true);
        }
        if (!app.mesh_sin_ghosts[gi].valid()) need_any_ghost = true;
    }
    if (need_any_ghost) {
        const auto default_gp = gp::app::make_succubus_default_geom();
        const auto shared_sdf = gp::app::bunny_sdf::bake_body_surface_nets(nullptr, default_gp);
        for (std::size_t gi = 0; gi < 6u; ++gi) {
            if (app.mesh_sin_ghosts[gi].valid()) continue;
            const char* cid = gp::urban_layout::kSinHauntSpots[gi].character_id;
            if (const auto* spec = gp::app::CharacterRegistry::find(cid)) {
                gp::app::CharacterBuildContext ctx{};
                ctx.geom = &default_gp;
                ctx.cached_sdf_base = &shared_sdf;
                ctx.compression_bands = spec->compression_bands;
                const auto md = gp::app::CharacterRegistry::build_mesh(*spec, ctx);
                if (!md.indices.empty()) {
                    app.mesh_sin_ghosts[gi] = app.rhi.create_static_mesh(md.vertices, md.indices);
                }
            }
        }
    }
    if (!app.mesh_dawn_overpass.valid()) {
        const auto dm = gp::app::urban_circuit::build_dawn_overpass_mesh();
        app.mesh_dawn_overpass = app.rhi.create_static_mesh(dm.vertices, dm.indices);
    }
}

void ensure_urban_circuit_assets(AppState& app, const gp::ExteriorVenueSpec& ev, uint64_t seed) {
    ensure_succubus_guide_assets(app);
    if (!app.tex_interior_map_atlas.valid()) {
        const auto im = gp::app::mega_venues::generate_interior_mapping_atlas();
        app.tex_interior_map_atlas = app.rhi.create_texture_rgba8(im.width, im.height, im.pixels.data(), true);
    }
    if (!app.tex_urban_signage_atlas.valid()) {
        const auto st = gp::app::urban_circuit::generate_urban_signage_atlas();
        app.tex_urban_signage_atlas = app.rhi.create_texture_rgba8(st.width, st.height, st.pixels.data(), true);
    }
    if (!app.mesh_car_chassis.valid()) {
        const auto car = gp::app::urban_circuit::build_arcade_race_car_meshes();
        app.mesh_car_chassis     = app.rhi.create_static_mesh(car.chassis_body.vertices, car.chassis_body.indices);
        app.mesh_car_headlights  = app.rhi.create_static_mesh(car.headlights.vertices, car.headlights.indices);
        app.mesh_car_brakelights = app.rhi.create_static_mesh(car.brake_lights.vertices, car.brake_lights.indices);
        app.mesh_car_wheel       = app.rhi.create_static_mesh(car.wheel.vertices, car.wheel.indices);
    }
    if (app.urban_built && app.cached_urban_seed == seed) return;

    const auto bundle = gp::app::urban_circuit::build_urban_circuit_bundle(ev, seed);
    app.mega_sky_color = bundle.sky_color;
    app.mega_skyline_night_mix = bundle.skyline_night_mix;
    app.urban_chunk_count = std::min(bundle.chunks.size(), AppState::kMaxMegaChunks);
    for (std::size_t ci = 0; ci < app.urban_chunk_count; ++ci) {
        const auto& ch = bundle.chunks[ci];
        app.urban_chunk_aabbs[ci] = ch.local_aabb;
        app.urban_chunk_gloss[ci] = ch.glossiness;
        app.urban_chunk_pass[ci] = ch.pass;
        if (ch.mesh.indices.empty()) continue;
        if (app.mesh_urban_chunks[ci].valid()) {
            app.rhi.replace_static_mesh(app.mesh_urban_chunks[ci], ch.mesh.vertices, ch.mesh.indices);
        } else {
            app.mesh_urban_chunks[ci] = app.rhi.create_static_mesh(ch.mesh.vertices, ch.mesh.indices);
        }
    }
    app.urban_built = true;
    app.cached_urban_seed = seed;
}

void apply_active_theme(AppState& app) {
    const auto& theme = app.session.current_theme();
    const auto& rnd = app.session.current_round();
    const auto& fp = rnd.floor_plan;
    const bool theme_changed = (app.active_theme_id != theme.id);
    const auto& ev_cur = rnd.exterior_venue;
    const bool school_changed = (ev_cur.kind == gp::ExteriorVenueKind::School90s) && (
        !app.cached_school_built ||
        app.cached_school_mood != ev_cur.school_mood ||
        app.cached_school_chalk != ev_cur.school_chalkboard ||
        app.cached_school_motto != ev_cur.school_motto_variant ||
        app.cached_school_flavor != ev_cur.school_hallway_flavor ||
        app.cached_school_prop_seed != ev_cur.school_prop_seed);
    const bool mega_changed = ev_cur.is_mega_edition() && (
        !app.cached_mega_built ||
        app.cached_mega_kind != ev_cur.kind ||
        app.cached_mega_edition != ev_cur.edition ||
        app.cached_mega_seed != ev_cur.mega_seed ||
        (ev_cur.kind == gp::ExteriorVenueKind::School90s && app.cached_mega_school_mood != ev_cur.school_mood));
    if (app.active_theme_id == theme.id &&
        app.active_has_window == fp.has_window &&
        app.active_stall_count == fp.stall_count &&
        app.active_floor_plan == fp.kind &&
        app.active_room_seed == rnd.seed &&
        app.active_room_round == rnd.round_index &&
        !school_changed &&
        !mega_changed) {
        return;
    }
    const bool room_switched = (app.active_floor_plan != fp.kind ||
                                app.active_room_seed != rnd.seed ||
                                app.active_room_round != rnd.round_index);
    app.active_theme_id = theme.id;
    app.active_has_window = fp.has_window;
    app.active_stall_count = fp.stall_count;
    app.active_floor_plan = fp.kind;
    app.active_room_seed = rnd.seed;
    app.active_room_round = rnd.round_index;
    if (room_switched) {
        app.cam_initialized = false;
        app.lobby_door_angle_smooth = rnd.open_door_event ? 1.68f : 0.0f;
        app.stall_door_angle_smooth = {0.0f, 0.0f, 0.0f};
        app.school_locker_angle_smooth.fill(0.0f);
    }
    auto replace = [&](gp::rhi::MeshHandle h, const gp::app::MeshData& md) {
        if (h.valid()) app.rhi.replace_static_mesh(h, md.vertices, md.indices);
    };
    replace(app.mesh_room, gp::app::build_floor_plan_room_mesh(theme, fp));
    if (fp.stall_count > 0u) {
        replace(app.mesh_stall_enclosure, gp::app::build_stall_enclosure_mesh(theme, fp.stall_count));
    }
    if (theme_changed || school_changed || mega_changed) {
        app.school_locker_angle_smooth.fill(0.0f);
        if (ev_cur.is_mega_edition()) {
            ensure_mega_venue_assets(app, ev_cur);
        } else {
            replace(app.mesh_exterior_venue, gp::app::build_exterior_venue_mesh(rnd.exterior_venue));
            if (ev_cur.kind == gp::ExteriorVenueKind::ComicCon) {
                ensure_comic_con_assets(app);
            } else if (ev_cur.kind == gp::ExteriorVenueKind::UrbanCircuit) {
                ensure_urban_circuit_assets(app, ev_cur, rnd.seed);
            } else if (ev_cur.kind == gp::ExteriorVenueKind::School90s) {
                replace(app.mesh_school_glass, gp::app::build_school_glass_mesh(ev_cur.school_mood));
                const auto atlas = gp::app::school_gfx::generate_school_atlas(
                    ev_cur.school_mood, ev_cur.school_chalkboard, ev_cur.school_motto_variant,
                    app.assets_dir + "/fonts/gp_ui_subset.ttf");
                if (app.tex_school_atlas.valid()) {
                    app.rhi.update_texture_rgba8(app.tex_school_atlas, atlas.width, atlas.height, atlas.pixels.data());
                } else {
                    app.tex_school_atlas = app.rhi.create_texture_rgba8(atlas.width, atlas.height, atlas.pixels.data(), true);
                }
                app.cached_school_mood = ev_cur.school_mood;
                app.cached_school_chalk = ev_cur.school_chalkboard;
                app.cached_school_motto = ev_cur.school_motto_variant;
                app.cached_school_flavor = ev_cur.school_hallway_flavor;
                app.cached_school_prop_seed = ev_cur.school_prop_seed;
                app.cached_school_built = true;
            }
        }
        for (uint8_t pi = 0; pi < rnd.exterior_venue.pickup_count && pi < gp::ExteriorVenueSpec::kMaxPickups; ++pi) {
            const auto& pk = rnd.exterior_venue.pickups[pi];
            replace(app.mesh_ext_pickups[pi],
                    gp::app::build_exterior_pickup_mesh(pk.mesh_kind, pk.primary_color, pk.accent_color));
        }
    }
    if (theme_changed) {
        replace(app.mesh_stall_door, gp::app::build_stall_door_mesh(theme));
        replace(app.mesh_toilet, gp::app::build_toilet_mesh(theme));
        replace(app.mesh_tissue_dispenser, gp::app::build_tissue_dispenser_mesh(theme));
        replace(app.mesh_mirror, gp::app::build_mirror_fixture_mesh(theme));
        replace(app.mesh_hand_dryer, gp::app::build_hand_dryer_mesh(theme));
        replace(app.mesh_exit_door, gp::app::build_exit_door_mesh(theme));
        replace(app.mesh_urinal, gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Classic));
        replace(app.mesh_urinal_compact, gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Compact));
        replace(app.mesh_urinal_oversized, gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Oversized));
        replace(app.mesh_urinal_trough, gp::app::build_urinal_trough_mesh(theme));
        replace(app.mesh_trough_bridge, gp::app::build_trough_bridge_mesh(theme));
        replace(app.mesh_trough_endcap, gp::app::build_trough_endcap_mesh(theme));
        replace(app.mesh_urinal_steel, gp::app::build_urinal_steel_mesh(theme));
        replace(app.mesh_privacy_divider, gp::app::build_privacy_divider_mesh(theme));
        replace(app.mesh_broken_divider, gp::app::build_broken_divider_mesh(theme));
        replace(app.mesh_pipe_riser, gp::app::build_pipe_riser_mesh(theme));
        replace(app.mesh_out_of_order, gp::app::build_out_of_order_mesh(theme));
        replace(app.mesh_wet_sign, gp::app::build_wet_floor_sign_mesh(theme));
    }
}

void trigger_gamepad_haptics(AppState& app, const gp::SessionSnapshot& sn, const gp::AudioCueEvents& cues, float dt) {
    if (!app.gamepad) return;
    if (app.masking_rumble_cooldown > 0.0f) {
        app.masking_rumble_cooldown = std::fmax(0.0f, app.masking_rumble_cooldown - dt);
    }
    if (cues.sneeze_fired) {
        SDL_RumbleGamepad(app.gamepad, 0x9000, 0x7000, 220);
    } else if (cues.final_drop_perfect_ding || cues.ceiling_anomaly_discovered) {
        SDL_RumbleGamepad(app.gamepad, 0x2600, 0x9800, 140);
    } else if (cues.out_of_order_buzz) {
        SDL_RumbleGamepad(app.gamepad, 0x6200, 0x2800, 150);
    } else if (cues.door_bonk || cues.cringe_triggered) {
        SDL_RumbleGamepad(app.gamepad, 0xA000, 0x5000, 260);
    } else if (sn.beat == gp::GameBeat::Aiming &&
               sn.acoustics.masking_phase == gp::MaskingPhase::Active &&
               app.masking_rumble_cooldown <= 0.0f) {
        SDL_RumbleGamepad(app.gamepad, 0x1600, 0x3400, 95);
        app.masking_rumble_cooldown = 0.22f;
    }
}

#if !defined(__EMSCRIPTEN__)
void set_desktop_dev_console_open(AppState& app, bool open) {
    if (app.dev_console_open == open) return;
    app.dev_console_open = open;
    if (open) {
        set_pointer_lock(app, false);
        if (app.window) SDL_StartTextInput(app.window);
        if (app.dev_console_log.empty()) {
            app.dev_console_log.push_back("Golden Parabola Dev Console ready. Type 'help' or click quick controls.");
        }
    } else {
        if (app.window) SDL_StopTextInput(app.window);
    }
}

void run_desktop_dev_command(AppState& app, std::string_view cmd) {
    if (cmd.empty()) return;
    app.dev_console_log.push_back(std::string("> ") + std::string(cmd));
    const auto res = gp::execute_dev_command(app.session, cmd);
    if (res.clear_log) {
        app.dev_console_log.clear();
    }
    if (res.theme_changed) {
        app.particles.reset();
        app.cam_initialized = false;
        apply_active_theme(app);
    }
    if (res.open_character_studio) {
        if (!SDL_OpenURL("http://localhost:8080/character/")) {
            app.dev_console_log.push_back("Run `python tools/serve_local.py` or launch with `--character-studio`.");
        }
    }
    if (!res.output.empty()) {
        std::size_t pos = 0;
        while (pos <= res.output.size()) {
            const std::size_t nl = res.output.find('\n', pos);
            app.dev_console_log.push_back(res.output.substr(pos, nl == std::string::npos ? nl : (nl - pos)));
            if (nl == std::string::npos) break;
            pos = nl + 1u;
        }
    }
    if (app.dev_console_log.size() > 64u) {
        app.dev_console_log.erase(app.dev_console_log.begin(),
                                  app.dev_console_log.begin() + static_cast<std::ptrdiff_t>(app.dev_console_log.size() - 64u));
    }
    gp::app::save_progress_platform(app.session.save_data());
}
#endif

void poll_events(AppState& app) {
    app.frame_input = gp::SemanticInputFrame{};
    app.frame_input.mode = app.touch_mode ? gp::InputMode::Touch : gp::InputMode::Desktop;
    app.frame_input.pressure_throttle = app.throttle_val;
    app.ui_ptr.mouse_clicked = false;
    if (app.window) {
        app.pointer_locked = is_pointer_locked_authoritative(app);
    }
    app.mouse_filter.begin_frame(app.pointer_locked);
    if (app.session.snapshot().beat != gp::GameBeat::Lobby) {
        app.lobby_tap_filter.reset();
    }

    const auto& feel = app.session.active_feel();
    const float sens = feel.aim_sensitivity * app.session.save_data().settings.mouse_sensitivity;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
#if GP_HAS_IMGUI
        ImGui_ImplSDL3_ProcessEvent(&ev);
#endif
        switch (ev.type) {
            case SDL_EVENT_QUIT:
                app.running = false;
                break;

            case SDL_EVENT_TEXT_INPUT: {
#if !defined(__EMSCRIPTEN__)
                if (app.dev_console_open && ev.text.text) {
                    const char* s = ev.text.text;
                    if (s[0] != '`' && s[0] != '~' && app.dev_console_input.size() < 96u) {
                        app.dev_console_input.append(s);
                    }
                }
#endif
                break;
            }

            case SDL_EVENT_KEY_DOWN: {
#if !defined(__EMSCRIPTEN__)
                if (ev.key.scancode == SDL_SCANCODE_GRAVE || ev.key.scancode == SDL_SCANCODE_F10) {
                    if (!ev.key.repeat) set_desktop_dev_console_open(app, !app.dev_console_open);
                    break;
                }
                if (app.dev_console_open) {
                    if (ev.key.scancode == SDL_SCANCODE_ESCAPE) {
                        set_desktop_dev_console_open(app, false);
                    } else if (ev.key.scancode == SDL_SCANCODE_BACKSPACE) {
                        if (!app.dev_console_input.empty()) app.dev_console_input.pop_back();
                    } else if (ev.key.scancode == SDL_SCANCODE_RETURN || ev.key.scancode == SDL_SCANCODE_KP_ENTER) {
                        std::string cmd = app.dev_console_input;
                        app.dev_console_input.clear();
                        run_desktop_dev_command(app, cmd);
                    }
                    break;
                }
#else
                if (app.dev_console_open) break;
#endif
                if (ev.key.repeat) break;
                const SDL_Scancode sc = ev.key.scancode;
                const bool alt_down = (ev.key.mod & SDL_KMOD_ALT) != 0;
                const auto cur_beat = app.session.snapshot().beat;

                if (sc == SDL_SCANCODE_F11 || (alt_down && sc == SDL_SCANCODE_RETURN)) {
                    toggle_fullscreen(app);
                } else if (sc == SDL_SCANCODE_F9) {
#if !defined(__EMSCRIPTEN__)
                    // Quiet developer 9:16 portrait safe-frame toggle on Desktop (Web handles F9 in window keydown)
                    app.portrait_preview = !app.portrait_preview;
#endif
                } else if (sc == SDL_SCANCODE_ESCAPE) {
                    if (app.web_modal_esc_debounce > 0.0f) {
                        // Modal was just closed via Web window keydown Escape; ignore duplicate SDL Escape event!
                    } else if (is_modal_or_pause_beat(cur_beat)) {
                        app.frame_input.pause_pressed = true;
                    } else if (app.pointer_locked && (cur_beat == gp::GameBeat::Aiming || cur_beat == gp::GameBeat::FinalDrop)) {
                        set_pointer_lock(app, false);
                        app.frame_input.pointer_lock_lost = true;
                    } else {
                        set_pointer_lock(app, false);
                        app.frame_input.pause_pressed = true;
                    }
                } else if (sc == SDL_SCANCODE_SPACE) {
                    if (!is_modal_or_pause_beat(cur_beat) ||
                        cur_beat == gp::GameBeat::ExhibitionSummary ||
                        cur_beat == gp::GameBeat::CringeEnding ||
                        cur_beat == gp::GameBeat::WeddingEnding ||
                        cur_beat == gp::GameBeat::PausedPointerLost) {
                        app.frame_input.pulse_pressed = true;
                    }
#if !defined(__EMSCRIPTEN__)
                } else if (cur_beat == gp::GameBeat::PianoRhythm &&
                           (sc == SDL_SCANCODE_D || sc == SDL_SCANCODE_F ||
                            sc == SDL_SCANCODE_J || sc == SDL_SCANCODE_K)) {
                    if (sc == SDL_SCANCODE_D) app.frame_input.piano_lane_pressed[0] = true;
                    else if (sc == SDL_SCANCODE_F) app.frame_input.piano_lane_pressed[1] = true;
                    else if (sc == SDL_SCANCODE_J) app.frame_input.piano_lane_pressed[2] = true;
                    else if (sc == SDL_SCANCODE_K) app.frame_input.piano_lane_pressed[3] = true;
#endif
                } else if (sc == SDL_SCANCODE_E) {
                    if (cur_beat != gp::GameBeat::Aiming) {
                        app.frame_input.interact_pressed = true;
                    }
                } else if (sc == SDL_SCANCODE_F) {
                    if (cur_beat == gp::GameBeat::Lobby) {
                        app.frame_input.vehicle_toggle_pressed = true;
                    }
                } else if (sc == SDL_SCANCODE_R) {
                    if (cur_beat == gp::GameBeat::Lobby && app.session.snapshot().in_vehicle) {
                        app.frame_input.vehicle_reset_pressed = true;
                    } else if (cur_beat == gp::GameBeat::Lobby || cur_beat == gp::GameBeat::Approach) {
                        app.frame_input.rush_pressed = true;
                    }
                } else if (sc == SDL_SCANCODE_M) {
                    if (cur_beat == gp::GameBeat::Lobby || cur_beat == gp::GameBeat::MirrorSettings) {
                        app.session.toggle_mirror_settings();
                        if (is_modal_or_pause_beat(app.session.snapshot().beat)) set_pointer_lock(app, false);
                    }
                } else if (sc == SDL_SCANCODE_B) {
                    if (cur_beat == gp::GameBeat::Lobby || cur_beat == gp::GameBeat::HygieneBoard) {
                        app.session.toggle_hygiene_board();
                        if (is_modal_or_pause_beat(app.session.snapshot().beat)) set_pointer_lock(app, false);
                    }
                } else if (sc == SDL_SCANCODE_V) {
                    if (cur_beat == gp::GameBeat::Lobby || cur_beat == gp::GameBeat::VendingMachine) {
                        app.session.toggle_vending_machine();
                        if (is_modal_or_pause_beat(app.session.snapshot().beat)) set_pointer_lock(app, false);
                    }
                } else if (sc == SDL_SCANCODE_G) {
                    if (cur_beat == gp::GameBeat::Lobby) {
                        app.session.interact_tissue_dispenser();
                    }
                } else if (sc == SDL_SCANCODE_T) {
                    if (cur_beat == gp::GameBeat::Lobby || cur_beat == gp::GameBeat::HygieneBoard) {
                        const auto dt = gp::app::current_local_date();
                        app.session.start_daily_toilet(dt.year, dt.month, dt.day);
                    }
                } else if (sc == SDL_SCANCODE_C) {
                    if (app.session.has_exhibition_card()) {
                        if (gp::app::export_exhibition_card_png(
                                app.session.exhibition_card(),
                                app.session.snapshot().seed,
                                app.session.snapshot().round_index)) {
                            gp::app::copy_share_link_clipboard(app.session.share_query());
                            app.desktop_ui.push_toast(std::string(app.loc.get("hud.card_saved")));
                        }
                    }
                } else if (sc == SDL_SCANCODE_K) {
                    const uint8_t next = (static_cast<uint8_t>(app.equipped_skin) + 1u) %
                                         static_cast<uint8_t>(gp::StreamSkin::Count);
                    app.equipped_skin = static_cast<gp::StreamSkin>(next);
                    app.session.save_data_mut().settings.equipped_skin_id = gp::stream_skin_id(app.equipped_skin);
                    gp::app::save_progress_platform(app.session.save_data());
                } else if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_5) {
                    const std::size_t idx = static_cast<std::size_t>(sc - SDL_SCANCODE_1);
                    if (cur_beat == gp::GameBeat::VendingMachine) {
                        if (idx < app.session.config().drinks.size()) {
                            app.session.select_drink(app.session.config().drinks[idx].id);
                            gp::app::save_progress_platform(app.session.save_data());
                        }
                    } else if (cur_beat == gp::GameBeat::Lobby && idx < app.session.current_round().urinal_count) {
                        app.frame_input.clicked_urinal_index = static_cast<int8_t>(idx);
                    }
                }
                break;
            }

            case SDL_EVENT_MOUSE_MOTION: {
                const auto cur_beat = app.session.snapshot().beat;
                const bool is_touch_synth =
                    (ev.motion.which == SDL_TOUCH_MOUSEID) || (app.recent_touch_suppress_mouse_sec > 0.0f);
                if (!is_modal_or_pause_beat(cur_beat) && is_touch_synth) {
                    break;
                }
                int win_w = 1, win_h = 1, pix_w = 1, pix_h = 1;
                SDL_GetWindowSize(app.window, &win_w, &win_h);
                SDL_GetWindowSizeInPixels(app.window, &pix_w, &pix_h);
                const float sx = static_cast<float>(pix_w) / static_cast<float>(win_w > 0 ? win_w : 1);
                const float sy = static_cast<float>(pix_h) / static_cast<float>(win_h > 0 ? win_h : 1);
                app.ui_ptr.mouse_x = ev.motion.x * sx;
                app.ui_ptr.mouse_y = ev.motion.y * sy;

                const bool rel_locked = is_pointer_locked_authoritative(app);
                const bool lmb_held = (ev.motion.state & SDL_BUTTON_LMASK) != 0;
                app.pointer_locked = rel_locked;
                if (cur_beat == gp::GameBeat::Lobby && !rel_locked) {
                    app.lobby_tap_filter.on_mouse_move(ev.motion.x, ev.motion.y, ev.motion.xrel, ev.motion.yrel);
                }
                float fdx = 0.0f, fdy = 0.0f;
                if (!app.dev_console_open && !is_modal_or_pause_beat(cur_beat) &&
                    app.mouse_filter.filter_motion(ev.motion.xrel, ev.motion.yrel, rel_locked, lmb_held, fdx, fdy)) {
                    app.frame_input.look_delta_x += fdx;
                    app.frame_input.look_delta_y -= fdy;
                    app.frame_input.aim_delta_yaw += fdx * sens;
                    app.frame_input.aim_delta_pitch -= fdy * sens;
                    if (cur_beat == gp::GameBeat::Lobby) {
                        app.station_return_timer = 0.0f;
                    }
                }
                break;
            }

            case SDL_EVENT_MOUSE_WHEEL:
                app.throttle_val = gp::clamp_val(app.throttle_val + ev.wheel.y * 0.06f, 0.55f, 1.25f);
                app.frame_input.pressure_throttle = app.throttle_val;
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                app.audio.resume_from_user_gesture();
                const auto cur_beat = app.session.snapshot().beat;
                const bool is_touch_synth =
                    (ev.button.which == SDL_TOUCH_MOUSEID) || (app.recent_touch_suppress_mouse_sec > 0.0f);
                if (!is_modal_or_pause_beat(cur_beat) && is_touch_synth) {
                    break;
                }
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    app.ui_ptr.mouse_down = true;
                    app.ui_ptr.mouse_clicked = true;

                    if (app.dev_console_open || is_modal_or_pause_beat(cur_beat)) {
                        // Click handled by DesktopUiOverlay interactive panels!
                    } else if (cur_beat == gp::GameBeat::Aiming && !is_pointer_locked_authoritative(app)) {
                        app.mouse_filter.on_mouse_button_down(true);
                        set_pointer_lock(app, true);
                    } else if (cur_beat == gp::GameBeat::Lobby) {
                        const auto& sn = app.session.snapshot();
                        const bool has_target = (sn.hovered_target != gp::LobbyTarget::None ||
                                                 sn.held_tissue != gp::HeldTissueState::None);
                        const bool rel_locked = is_pointer_locked_authoritative(app);
                        if (app.lobby_tap_filter.on_mouse_down(
                                ev.button.x, ev.button.y, rel_locked, has_target, is_touch_synth)) {
                            app.frame_input.primary_click_pressed = true;
                        }
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    app.frame_input.secondary_pressed = true;
                }
                break;
            }

            case SDL_EVENT_MOUSE_BUTTON_UP: {
                const auto cur_beat = app.session.snapshot().beat;
                const bool is_touch_synth =
                    (ev.button.which == SDL_TOUCH_MOUSEID) || (app.recent_touch_suppress_mouse_sec > 0.0f);
                if (!is_modal_or_pause_beat(cur_beat) && is_touch_synth) {
                    break;
                }
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    app.ui_ptr.mouse_down = false;
                    app.mouse_filter.on_mouse_button_up();
                    if (!app.dev_console_open && cur_beat == gp::GameBeat::Lobby) {
                        const auto& sn = app.session.snapshot();
                        const bool has_target = (sn.hovered_target != gp::LobbyTarget::None ||
                                                 sn.held_tissue != gp::HeldTissueState::None);
                        const auto outcome = app.lobby_tap_filter.on_mouse_up(
                            ev.button.x, ev.button.y, has_target, app.touch_mode, is_touch_synth);
                        if (outcome.fire_interact) {
                            app.frame_input.primary_click_pressed = true;
                        } else if (outcome.request_pointer_lock && !is_pointer_locked_authoritative(app)) {
                            app.mouse_filter.trigger_warmup(true);
                            set_pointer_lock(app, true);
                        }
                    }
                }
                break;
            }

            case SDL_EVENT_FINGER_DOWN: {
                app.touch_mode = true;
                app.recent_touch_suppress_mouse_sec = 0.65f;
                app.audio.resume_from_user_gesture();
                int win_w = 1, win_h = 1;
                if (app.window) SDL_GetWindowSize(app.window, &win_w, &win_h);
                const float fx_px = ev.tfinger.x * static_cast<float>(win_w > 0 ? win_w : 1);
                const float fy_px = ev.tfinger.y * static_cast<float>(win_h > 0 ? win_h : 1);
                for (auto& f : app.fingers) {
                    if (!f.active) {
                        f.id = ev.tfinger.fingerID;
                        f.x = ev.tfinger.x;
                        f.y = ev.tfinger.y;
                        f.active = true;
                        break;
                    }
                }
                const auto tb = app.session.snapshot().beat;
                if (tb == gp::GameBeat::Lobby) {
                    // NEVER interact on finger-down; record start coords and disambiguate tap vs drag on finger-up!
                    const auto& sn = app.session.snapshot();
                    const bool has_target = (sn.hovered_target != gp::LobbyTarget::None ||
                                             sn.held_tissue != gp::HeldTissueState::None);
                    app.lobby_tap_filter.on_finger_down(
                        static_cast<int64_t>(ev.tfinger.fingerID), fx_px, fy_px, has_target);
                } else if (ev.tfinger.y < 0.42f &&
                    (tb == gp::GameBeat::Aiming || tb == gp::GameBeat::FinalDrop ||
                     tb == gp::GameBeat::ExitFaucet || tb == gp::GameBeat::ExitStealthWash ||
                     tb == gp::GameBeat::ExitDoor)) {
                    app.frame_input.pulse_pressed = true;
                }
                break;
            }

            case SDL_EVENT_FINGER_MOTION: {
                app.touch_mode = true;
                app.recent_touch_suppress_mouse_sec = 0.65f;
                int win_w = 1, win_h = 1;
                if (app.window) SDL_GetWindowSize(app.window, &win_w, &win_h);
                const float fw = static_cast<float>(win_w > 0 ? win_w : 1);
                const float fh = static_cast<float>(win_h > 0 ? win_h : 1);
                int active_idx = -1;
                for (int i = 0; i < 4; ++i) {
                    if (app.fingers[i].active && app.fingers[i].id == ev.tfinger.fingerID) {
                        active_idx = i;
                        app.fingers[i].x = ev.tfinger.x;
                        app.fingers[i].y = ev.tfinger.y;
                        break;
                    }
                }
                const auto tb = app.session.snapshot().beat;
                if (tb == gp::GameBeat::Lobby) {
                    app.lobby_tap_filter.on_finger_move(
                        static_cast<int64_t>(ev.tfinger.fingerID),
                        ev.tfinger.x * fw, ev.tfinger.y * fh,
                        ev.tfinger.dx * fw, ev.tfinger.dy * fh);
                }
                if (!is_modal_or_pause_beat(tb) &&
                    std::fabs(ev.tfinger.dx) < 0.35f && std::fabs(ev.tfinger.dy) < 0.35f) {
                    if (tb == gp::GameBeat::Aiming && ev.tfinger.x > 0.84f) {
                        app.throttle_val = gp::clamp_val(1.25f - ev.tfinger.y * 0.70f, 0.55f, 1.25f);
                        app.frame_input.pressure_throttle = app.throttle_val;
                    } else if (active_idx == 1 && tb == gp::GameBeat::Aiming) {
                        app.frame_input.split_steer_axis += ev.tfinger.dx * 24.0f;
                    } else {
                        app.frame_input.look_delta_x += ev.tfinger.dx * 360.0f;
                        app.frame_input.look_delta_y -= ev.tfinger.dy * 320.0f;
                        app.frame_input.aim_delta_yaw += ev.tfinger.dx * 1.65f;
                        app.frame_input.aim_delta_pitch -= ev.tfinger.dy * 1.45f;
                        if (tb == gp::GameBeat::Lobby) app.station_return_timer = 0.0f;
                    }
                }
                break;
            }

            case SDL_EVENT_FINGER_UP: {
                app.recent_touch_suppress_mouse_sec = 0.65f;
                app.audio.resume_from_user_gesture();
                int win_w = 1, win_h = 1;
                if (app.window) SDL_GetWindowSize(app.window, &win_w, &win_h);
                const float fx_px = ev.tfinger.x * static_cast<float>(win_w > 0 ? win_w : 1);
                const float fy_px = ev.tfinger.y * static_cast<float>(win_h > 0 ? win_h : 1);
                const auto tb = app.session.snapshot().beat;
                if (tb == gp::GameBeat::Lobby) {
                    const auto& sn = app.session.snapshot();
                    const bool has_target = (sn.hovered_target != gp::LobbyTarget::None ||
                                             sn.held_tissue != gp::HeldTissueState::None);
                    if (app.lobby_tap_filter.on_finger_up(
                            static_cast<int64_t>(ev.tfinger.fingerID), fx_px, fy_px, has_target)) {
                        app.frame_input.primary_click_pressed = true;
                    }
                }
                for (auto& f : app.fingers) {
                    if (f.active && f.id == ev.tfinger.fingerID) f.active = false;
                }
                break;
            }

            case SDL_EVENT_GAMEPAD_ADDED:
                if (!app.gamepad) {
                    app.gamepad = SDL_OpenGamepad(ev.gdevice.which);
                    app.touch_mode = false;
                }
                break;

            case SDL_EVENT_GAMEPAD_REMOVED:
                if (app.gamepad && SDL_GetGamepadID(app.gamepad) == ev.gdevice.which) {
                    SDL_CloseGamepad(app.gamepad);
                    app.gamepad = nullptr;
                }
                break;

            default:
                break;
        }
    }

    // Continuous keyboard & mouse hold polling (suppressed while in menus)
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const auto cur_beat = app.session.snapshot().beat;
    if (keys && !app.dev_console_open && !is_modal_or_pause_beat(cur_beat)) {
        if (keys[SDL_SCANCODE_W]) {
            app.frame_input.move_forward += 1.0f;
            app.frame_input.stance_lean_axis -= 1.0f;
        }
        if (keys[SDL_SCANCODE_S]) {
            app.frame_input.move_forward -= 1.0f;
            app.frame_input.stance_lean_axis += 1.0f;
        }
        if (keys[SDL_SCANCODE_A]) {
            app.frame_input.move_strafe -= 1.0f;
            app.frame_input.slip_counter_axis -= 1.0f;
        }
        if (keys[SDL_SCANCODE_D]) {
            app.frame_input.move_strafe += 1.0f;
            app.frame_input.slip_counter_axis += 1.0f;
        }
        if (keys[SDL_SCANCODE_Q]) app.frame_input.split_steer_axis -= 1.0f;
        if (keys[SDL_SCANCODE_E] && cur_beat == gp::GameBeat::Aiming) {
            app.frame_input.split_steer_axis += 1.0f;
        }
        if (cur_beat == gp::GameBeat::Lobby &&
            (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT])) {
            app.frame_input.crouch_held = true;
        }
        if (keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT]) {
            set_pointer_lock(app, false);
        }
    }

    // Merge virtual mobile touch controls (joystick locomotion, right-side look, crouch toggle, interact)
    if (cur_beat != gp::GameBeat::Lobby) {
        app.touch_crouch_toggled = false;
        app.touch_move_strafe = 0.0f;
        app.touch_move_forward = 0.0f;
    }
    if (!is_modal_or_pause_beat(cur_beat)) {
        if (cur_beat == gp::GameBeat::Lobby) {
            app.frame_input.move_strafe = gp::clamp_val(app.frame_input.move_strafe + app.touch_move_strafe, -1.0f, 1.0f);
            app.frame_input.move_forward = gp::clamp_val(app.frame_input.move_forward + app.touch_move_forward, -1.0f, 1.0f);
            if (app.touch_crouch_toggled) {
                app.frame_input.crouch_held = true;
            }
        }
        if (std::fabs(app.touch_look_dx) > 1e-4f || std::fabs(app.touch_look_dy) > 1e-4f) {
            app.frame_input.look_delta_x += app.touch_look_dx;
            app.frame_input.look_delta_y += app.touch_look_dy;
            app.frame_input.aim_delta_yaw += app.touch_look_dx * 0.0045f;
            app.frame_input.aim_delta_pitch += app.touch_look_dy * 0.0040f;
            if (cur_beat == gp::GameBeat::Lobby) app.station_return_timer = 0.0f;
        }
        if (app.touch_interact_queued) {
            const auto& sn_t = app.session.snapshot();
            if (cur_beat == gp::GameBeat::Lobby &&
                (sn_t.auntie_reply_active || sn_t.bunny_girl_reply_active || sn_t.school_npc_reply_active || sn_t.coser_reply_active)) {
                app.frame_input.pulse_pressed = true;
            } else if (cur_beat == gp::GameBeat::Lobby && sn_t.hovered_target == gp::LobbyTarget::PianoKey) {
                app.frame_input.primary_click_pressed = true;
            } else {
                app.frame_input.interact_pressed = true;
            }
        }
    }
    app.touch_look_dx = 0.0f;
    app.touch_look_dy = 0.0f;
    app.touch_interact_queued = false;

    float mx = 0.0f, my = 0.0f;
    const SDL_MouseButtonFlags mb = SDL_GetMouseState(&mx, &my);
    if ((mb & SDL_BUTTON_RMASK) && cur_beat == gp::GameBeat::Aiming) {
        app.frame_input.hold_breath = true;
    }

    if (app.gamepad && !is_modal_or_pause_beat(cur_beat)) {
        auto axis = [&](SDL_GamepadAxis ax) -> float {
            const float v = static_cast<float>(SDL_GetGamepadAxis(app.gamepad, ax)) / 32767.0f;
            return std::fabs(v) > 0.14f ? v : 0.0f;
        };
        const float lx = axis(SDL_GAMEPAD_AXIS_LEFTX);
        const float ly = axis(SDL_GAMEPAD_AXIS_LEFTY);
        const float rx = axis(SDL_GAMEPAD_AXIS_RIGHTX);
        const float ry = axis(SDL_GAMEPAD_AXIS_RIGHTY);
        const float rt = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        const float lt = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);

        app.frame_input.move_strafe += lx;
        app.frame_input.slip_counter_axis += lx;
        app.frame_input.move_forward -= ly;
        app.frame_input.stance_lean_axis += ly;
        app.frame_input.aim_delta_yaw += rx * 0.024f;
        app.frame_input.aim_delta_pitch -= ry * 0.020f;
        if (rt > 0.05f) app.frame_input.pressure_throttle = 0.65f + rt * 0.60f;
        if (lt > 0.35f) app.frame_input.hold_breath = true;
        if (SDL_GetGamepadButton(app.gamepad, SDL_GAMEPAD_BUTTON_SOUTH)) app.frame_input.pulse_pressed = true;
    }
}

#if !defined(__EMSCRIPTEN__)
void process_desktop_ui_actions(AppState& app, const gp::app::DesktopUiActions& act) {
    if (act.resume_clicked) {
        app.session.resume_from_pause();
        if (app.session.snapshot().beat == gp::GameBeat::Aiming) set_pointer_lock(app, true);
    }
    if (act.restart_round_clicked) {
        app.particles.reset();
        app.cam_initialized = false;
        set_pointer_lock(app, false);
        app.session.restart_round();
        apply_active_theme(app);
    }
    if (act.open_mirror_clicked) app.session.toggle_mirror_settings();
    if (act.toggle_fullscreen_clicked) toggle_fullscreen(app);
    if (act.quit_clicked) app.running = false;
    if (act.close_modal_clicked) app.session.close_active_modal();
    if (act.daily_toilet_clicked) {
        const auto dt = gp::app::current_local_date();
        app.session.start_daily_toilet(dt.year, dt.month, dt.day);
    }
    if (act.save_card_clicked && app.session.has_exhibition_card()) {
        if (gp::app::export_exhibition_card_png(
                app.session.exhibition_card(),
                app.session.snapshot().seed,
                app.session.snapshot().round_index)) {
            gp::app::copy_share_link_clipboard(app.session.share_query());
            app.desktop_ui.push_toast(std::string(app.loc.get("hud.card_saved")));
        }
    }
    if (act.next_round_clicked) {
        app.particles.reset();
        app.session.advance_to_next_round();
    }
    if (act.rescue_clicked) app.session.request_emergency_cleaner_rescue();
    if (!act.select_drink_id.empty()) {
        app.session.select_drink(act.select_drink_id);
        gp::app::save_progress_platform(app.session.save_data());
    }
    if (!act.select_locale_id.empty()) {
        switch_locale(app, act.select_locale_id);
    }
    if (!act.select_skin_id.empty()) {
        app.equipped_skin = skin_from_id(act.select_skin_id);
        app.session.save_data_mut().settings.equipped_skin_id = act.select_skin_id;
        gp::app::save_progress_platform(app.session.save_data());
    }
    if (!act.select_theme_id.empty()) {
        app.session.select_theme(act.select_theme_id);
        apply_active_theme(app);
        gp::app::save_progress_platform(app.session.save_data());
    }
    if (act.volumes_changed) {
        auto& st = app.session.save_data_mut().settings;
        st.master_volume = act.new_master_vol;
        st.bgm_volume = act.new_bgm_vol;
        st.sfx_volume = act.new_sfx_vol;
        apply_audio_settings(app);
        gp::app::save_progress_platform(app.session.save_data());
    }
    if (act.sensitivity_changed) {
        app.session.save_data_mut().settings.mouse_sensitivity = act.new_sensitivity;
        gp::app::save_progress_platform(app.session.save_data());
    }
    if (act.piano_select_song >= 0) {
        app.session.select_piano_song(static_cast<uint8_t>(act.piano_select_song));
    }
    for (uint8_t l = 0; l < 4u; ++l) {
        if (act.piano_lane_clicked[l]) {
            app.session.trigger_piano_lane(l);
        }
    }
    if (act.dev_console_close_clicked) {
        set_desktop_dev_console_open(app, false);
    }
    if (!act.dev_console_cmd.empty()) {
        run_desktop_dev_command(app, act.dev_console_cmd);
    }
}
#endif

void render_scene(AppState& app, int w, int h, float dt) {
    apply_active_theme(app);
    const auto& sn = app.session.snapshot();
    const auto& rnd = app.session.current_round();
    const auto& theme = app.session.current_theme();

    // Special Scene Branch: Secret Low-Poly Wedding Chapel Ending (Phase 1 of WeddingEnding)!
    if (sn.beat == gp::GameBeat::WeddingEnding && sn.wedding_in_chapel) {
        const float ct = std::fmax(0.0f, sn.wedding_elapsed_sec - 2.8f);
        app.rhi.begin_frame(w, h, {0.96f, 0.91f, 0.80f, 1.0f});

        const gp::Vec3 chap_eye{0.0f, 1.88f, 1.95f - gp::clamp_val(ct * 0.14f, 0.0f, 1.05f)};
        const gp::Vec3 chap_look{0.0f, 1.52f, -4.35f};
        const gp::Vec3 cam_fwd = gp::normalize_safe(chap_look - chap_eye, {0.0f, 0.0f, -1.0f});
        const gp::Vec3 cam_right = gp::normalize_safe(gp::cross(cam_fwd, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        const gp::Vec3 cam_up = gp::normalize_safe(gp::cross(cam_right, cam_fwd), {0.0f, 1.0f, 0.0f});

        const float aspect = static_cast<float>(w) / static_cast<float>(h > 0 ? h : 1);
        const gp::Mat4 proj = gp::Mat4::perspective(60.0f * gp::kDegToRad, aspect, 0.05f, 35.0f);
        const gp::Mat4 view = gp::Mat4::look_at(chap_eye, chap_look, {0.0f, 1.0f, 0.0f});

        gp::rhi::SceneUniforms u{};
        u.view_proj = proj * view;
        u.model = gp::Mat4::identity();
        u.cam_pos = chap_eye;
        u.light_color = {1.0f, 0.96f, 0.86f};
        u.ambient_color = {0.42f, 0.37f, 0.33f};
        u.emergency_green = {1.0f, 0.84f, 0.28f};
        u.light_level = 1.0f;
        u.time_sec = app.time_sec;
        u.glossiness = 0.25f;
        u.highlight_boost = 0.0f;

        app.rhi.draw_scene_mesh(app.mesh_wedding_chapel, u);

        // Happy couple standing hand-in-hand beneath the golden floral wedding arch!
        const float happy_sway = 0.045f * std::sin(app.time_sec * 3.2f);
        u.model = gp::Mat4::translate({0.0f, 0.24f, -4.35f}) * gp::Mat4::rotate_y(happy_sway);
        app.rhi.draw_scene_mesh(app.mesh_wedding_couple, u);

        // Continuously flutter celebratory confetti & rose petals through chapel air!
        app.particle_emit_accum += dt;
        if (app.particle_emit_accum >= 0.055f) {
            app.particle_emit_accum = 0.0f;
            app.particles.emit_wedding_confetti({0.0f, 3.85f, -3.55f});
        }
        app.particles.update_and_build(dt, cam_right, cam_up, cam_fwd);
        if (!app.particles.indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_particles, app.particles.vertices(), app.particles.indices());
            u.model = gp::Mat4::identity();
            app.rhi.draw_particle_mesh(app.mesh_particles, u);
        }

#if !defined(__EMSCRIPTEN__)
        const auto ui_actions = app.desktop_ui.render(
            app.rhi, app.session, app.loc, app.ui_ptr, w, h, app.fullscreen, app.time_sec);
        process_desktop_ui_actions(app, ui_actions);
#endif
        app.rhi.end_frame();
        SDL_GL_SwapWindow(app.window);
        return;
    }

    // Special Scene Branch: Exit 8 Dawn Ascension Finale ("The True Golden Parabola")!
    if (sn.beat == gp::GameBeat::DawnAscension) {
        ensure_succubus_guide_assets(app);
        // Warm golden-rose sunrise coastal sky — zero uncanny distortion, pure luminous serenity!
        app.rhi.begin_frame(w, h, {0.98f, 0.72f, 0.44f, 1.0f});

        const float cp = std::cos(sn.player_pitch);
        const gp::Vec3 dawn_eye{0.0f, 1.62f, -0.45f};
        const gp::Vec3 dawn_fwd{std::sin(sn.player_yaw) * cp, std::sin(sn.player_pitch), -std::cos(sn.player_yaw) * cp};
        const gp::Vec3 dawn_look = dawn_eye + dawn_fwd;
        const gp::Vec3 d_right = gp::normalize_safe(gp::cross(dawn_fwd, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
        const gp::Vec3 d_up    = gp::normalize_safe(gp::cross(d_right, dawn_fwd), {0.0f, 1.0f, 0.0f});

        const float aspect = static_cast<float>(w) / static_cast<float>(h > 0 ? h : 1);
        const gp::Mat4 proj = gp::Mat4::perspective(62.0f * gp::kDegToRad, aspect, 0.05f, 320.0f);
        const gp::Mat4 view = gp::Mat4::look_at(dawn_eye, dawn_look, {0.0f, 1.0f, 0.0f});

        gp::rhi::SceneUniforms u{};
        u.view_proj = proj * view;
        u.model = gp::Mat4::identity();
        u.cam_pos = dawn_eye;
        u.light_dir = gp::normalize_safe({0.12f, 0.36f, -0.92f}, {0.0f, 1.0f, -1.0f});
        u.light_color = {1.00f, 0.90f, 0.70f};
        u.ambient_color = {0.56f, 0.44f, 0.38f};
        u.emergency_green = {1.00f, 0.84f, 0.34f};
        u.light_level = 1.0f;
        u.time_sec = app.time_sec;
        u.glossiness = 0.28f;
        u.highlight_boost = 0.0f;
        u.dawn_mix = 1.0f;

        if (app.mesh_dawn_overpass.valid()) {
            app.rhi.draw_scene_mesh(app.mesh_dawn_overpass, u);
        }

        // Lilith standing peacefully beside the coastal guardrail bidding farewell in the sunrise glow
        if (app.mesh_succubus_guide.valid()) {
            const float gentle_sway = 0.025f * std::sin(app.time_sec * 1.4f);
            u.model = gp::Mat4::translate(sn.succubus_pos) * gp::Mat4::rotate_y(sn.succubus_yaw + gentle_sway);
            u.glossiness = 0.52f;
            app.rhi.draw_bunny_mesh(app.mesh_succubus_guide, app.tex_succubus_face, app.tex_bunny_face_sdf, u, true);
        }

        // Luminous unhurried Golden Parabola arcing majestically over the coastal guardrail into the sunrise sea!
        if (sn.dawn_parabola_active) {
            gp::StreamChain dawn_chain{};
            const float prog = gp::clamp_val(sn.dawn_parabola_progress, 0.05f, 1.0f);
            constexpr uint32_t kN = 48u;
            dawn_chain.active_count = kN;
            for (uint32_t i = 0; i < kN; ++i) {
                const float t = (static_cast<float>(i) / static_cast<float>(kN - 1u)) * prog;
                const float z = -0.70f - t * 14.5f;
                const float y = 1.04f + 2.45f * t - 4.40f * t * t;
                const float x = 0.14f * std::sin(t * 2.4f + app.time_sec * 1.6f);
                dawn_chain.nodes[i].position = {x, y, z};
                dawn_chain.nodes[i].velocity = {0.0f, 2.45f - 8.80f * t, -14.5f};
                dawn_chain.nodes[i].radius = 0.026f + 0.018f * std::sin(t * gp::kPi);
                dawn_chain.nodes[i].active = true;
            }
            const gp::Vec4 gold_tint{1.00f, 0.88f, 0.34f, 0.96f};
            app.ribbon_primary.build(dawn_chain, {1.0f, 1.0f, 1.0f, 1.0f}, app.time_sec, 1.0f);
            app.rhi.update_dynamic_mesh(app.mesh_stream_primary, app.ribbon_primary.vertices(), app.ribbon_primary.indices());
            u.model = gp::Mat4::identity();
            app.rhi.draw_fluid_mesh(app.mesh_stream_primary, u, gold_tint, false, 0.95f);

            app.particle_emit_accum += dt;
            if (app.particle_emit_accum >= 0.05f) {
                app.particle_emit_accum = 0.0f;
                const auto& tip = dawn_chain.nodes[kN - 1u].position;
                app.particles.emit_impact(tip, {0.0f, 1.0f, 0.0f}, gp::HitZone::BonusRing, gold_tint);
            }
        }
        app.particles.update_and_build(dt, d_right, d_up, dawn_fwd);
        if (!app.particles.indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_particles, app.particles.vertices(), app.particles.indices());
            u.model = gp::Mat4::identity();
            app.rhi.draw_particle_mesh(app.mesh_particles, u);
        }

#if !defined(__EMSCRIPTEN__)
        const gp::app::DesktopDevConsoleView dc_view{app.dev_console_open, app.dev_console_input, app.dev_console_log};
        const auto ui_actions = app.desktop_ui.render(
            app.rhi, app.session, app.loc, app.ui_ptr, w, h, app.fullscreen, app.time_sec, &dc_view);
        process_desktop_ui_actions(app, ui_actions);
#endif
        app.rhi.end_frame();
        SDL_GL_SwapWindow(app.window);
        return;
    }

    const auto& fp = rnd.floor_plan;
    gp::Vec4 bg_col = sn.sound_light_dark
        ? gp::Vec4{0.03f, 0.05f, 0.04f, 1.0f}
        : gp::Vec4{theme.bg_clear_rgb, 1.0f};
    if (rnd.exterior_venue.kind == gp::ExteriorVenueKind::UrbanCircuit && !sn.sound_light_dark) {
        const float an_t = gp::clamp_val(
            gp::clamp_val((sn.anomaly_level - 0.25f) / 0.75f, 0.0f, 1.0f) * 0.30f + sn.npr_2d_mix * 0.70f,
            0.0f, 1.0f);
        bg_col = {
            gp::lerp_f(0.52f, 0.12f, an_t),
            gp::lerp_f(0.72f, 0.14f, an_t),
            gp::lerp_f(0.92f, 0.28f, an_t),
            1.0f
        };
    }
    // Conditional Offscreen FBO Post-Pass: ZERO cost when live npr_2d_mix < 0.02 or in Dawn Ascension!
    const bool use_post_fbo = (sn.npr_2d_mix >= 0.02f && sn.dawn_mix < 0.05f);
    if (use_post_fbo) {
        (void)app.rhi.begin_scene_post_target(w, h, bg_col);
    } else {
        app.rhi.begin_frame(w, h, bg_col);
    }

    // Compute target First-Person Camera + Smooth Diegetic Station Easing + FOV Kick + Trembling Shiver + Final Drop Jolt
    const bool trembling_shiver =
        (sn.hold_it_stage == gp::HoldItStage::Trembling) &&
        (sn.beat == gp::GameBeat::Lobby || sn.beat == gp::GameBeat::Approach);
    const float shiv_x = trembling_shiver ? (0.0085f * std::sin(app.time_sec * 46.0f)) : 0.0f;
    const float shiv_y = trembling_shiver ? (0.0065f * std::cos(app.time_sec * 53.0f)) : 0.0f;
    const float shake_x = sn.screen_shake * 0.025f * std::sin(app.time_sec * 52.0f) + shiv_x;
    const float shake_y = sn.screen_shake * 0.025f * std::cos(app.time_sec * 47.0f) + shiv_y;
    gp::Vec3 target_eye = sn.player_pos + gp::Vec3{shake_x, shake_y, 0.0f};
    gp::Vec3 target_look{};
    float target_fov = 66.0f;

    if (sn.beat == gp::GameBeat::VendingMachine) {
        target_eye  = fp.vending_pose.to_world({0.0f, 1.38f, 1.95f});
        target_look = fp.vending_pose.to_world({0.0f, 1.24f, 0.35f});
        target_fov = 58.0f;
    } else if (sn.beat == gp::GameBeat::MirrorSettings) {
        target_eye  = fp.sink_pose.to_world({0.0f, 1.58f, 1.65f});
        target_look = fp.sink_pose.to_world({0.0f, 1.56f, 0.06f});
        target_fov = 58.0f;
    } else if (sn.beat == gp::GameBeat::HygieneBoard) {
        target_eye  = fp.board_pose.to_world({0.0f, 1.56f, 1.50f});
        target_look = fp.board_pose.to_world({0.0f, 1.56f, 0.05f});
        target_fov = 56.0f;
    } else if (sn.beat == gp::GameBeat::PianoRhythm) {
        // Seated concert-pianist view looking down across the full 88-key animated keybed!
        const auto& pl = rnd.piano;
        target_eye  = pl.pose.to_world({0.0f, 1.44f, -0.88f});
        target_look = pl.pose.to_world({0.0f, pl.keybed_center.y + 0.14f, 0.18f});
        target_fov = 62.0f;
    } else if (sn.beat == gp::GameBeat::Aiming || sn.beat == gp::GameBeat::FinalDrop) {
        const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
        const float jolt_y = (sn.beat == gp::GameBeat::FinalDrop) ? (-0.022f * sn.final_drop_jolt) : 0.0f;
        const float jolt_pitch = (sn.beat == gp::GameBeat::FinalDrop) ? (-0.075f * sn.final_drop_jolt) : 0.0f;
        target_eye = upose.to_world({sn.lateral_slip_x, 1.60f + jolt_y, 0.34f + sn.stance_z_offset}) +
                     gp::Vec3{shake_x, shake_y, 0.0f};
        const float cam_yaw = sn.aim_yaw * 0.28f;
        const float cam_pitch = -0.74f + sn.aim_pitch * 0.22f + jolt_pitch;
        const gp::Vec3 look_local{
            std::sin(cam_yaw) * std::cos(cam_pitch), std::sin(cam_pitch), -std::cos(cam_yaw) * std::cos(cam_pitch)
        };
        target_look = target_eye + upose.dir_to_world(look_local);
        target_fov = sn.bullet_time_active ? 57.5f : 66.0f;
    } else if (sn.beat == gp::GameBeat::ExitFaucet || sn.beat == gp::GameBeat::ExitStealthWash) {
        target_eye  = fp.sink_pose.to_world({0.0f, 1.46f, 1.14f});
        target_look = fp.sink_pose.to_world({0.0f, 0.99f, 0.35f});
        target_fov = 62.0f;
    } else if (sn.beat == gp::GameBeat::ExitDoor) {
        target_eye  = fp.door_pose.to_world({0.0f, 1.55f, -1.45f});
        target_look = fp.door_pose.to_world({0.0f, 1.46f, -0.05f});
        target_fov = 64.0f;
    } else if (sn.beat == gp::GameBeat::WeddingEnding) {
        // Phase 0: Camera watches the couple calmly holding hands walking out the restroom door!
        target_eye  = fp.door_pose.to_world({0.0f, 1.68f, -3.15f});
        target_look = fp.door_pose.to_world({0.0f, 1.18f,  0.00f});
        target_fov = 64.0f;
    } else if (sn.beat == gp::GameBeat::Lobby && sn.in_vehicle && sn.car_present) {
        // Crisp 3rd-Person Spring Chase Camera trailing behind the sleek Anime Sports Coupe!
        const gp::Vec3 cfwd{std::sin(sn.car_world_yaw), 0.0f, std::cos(sn.car_world_yaw)};
        const float spd_t = gp::clamp_val(std::fabs(sn.car_speed) / 27.5f, 0.0f, 1.0f);
        target_eye = sn.car_world_pos - cfwd * (5.6f + spd_t * 1.1f) +
                     gp::Vec3{shake_x * 1.8f, 2.35f + shake_y * 1.5f, 0.0f};
        target_look = sn.car_world_pos + cfwd * 4.2f + gp::Vec3{0.0f, 0.95f, 0.0f};
        target_fov = 66.0f + spd_t * 12.5f;
    } else {
        const float cp = std::cos(sn.player_pitch);
        target_look = target_eye + gp::Vec3{
            std::sin(sn.player_yaw) * cp, std::sin(sn.player_pitch), -std::cos(sn.player_yaw) * cp
        };
        if (sn.beat == gp::GameBeat::Approach && sn.approach_rushing) {
            target_fov = 73.5f; // Crisp FOV kick during Rush sprint!
        }
    }

    if (app.station_return_timer > 0.0f) {
        app.station_return_timer = std::fmax(0.0f, app.station_return_timer - dt);
    }
    const bool direct_cam =
        (sn.beat == gp::GameBeat::Aiming || sn.beat == gp::GameBeat::FinalDrop ||
         (sn.beat == gp::GameBeat::Lobby && !sn.in_vehicle && app.station_return_timer <= 0.0f));
    if (!app.cam_initialized || direct_cam) {
        // Zero-lag 1:1 direct camera orientation during Aiming, FinalDrop, and free-look Lobby roaming;
        // preserve smooth FOV transitions (Bullet Time / Rush) and station-only easing!
        app.cam_eye_smooth = target_eye;
        app.cam_target_smooth = target_look;
        if (!app.cam_initialized) {
            app.fov_deg_smooth = target_fov;
            app.cam_initialized = true;
        } else {
            const float ease_fov = 1.0f - std::exp(-dt * 10.0f);
            app.fov_deg_smooth = gp::lerp_f(app.fov_deg_smooth, target_fov, ease_fov);
        }
    } else {
        const float ease_speed = (sn.beat == gp::GameBeat::Lobby) ? 14.0f : 9.0f;
        const float ease_pos = 1.0f - std::exp(-dt * ease_speed);
        const float ease_fov = 1.0f - std::exp(-dt * 10.0f);
        app.cam_eye_smooth = gp::lerp_v3(app.cam_eye_smooth, target_eye, ease_pos);
        app.cam_target_smooth = gp::lerp_v3(app.cam_target_smooth, target_look, ease_pos);
        app.fov_deg_smooth = gp::lerp_f(app.fov_deg_smooth, target_fov, ease_fov);
    }

    const gp::Vec3 cam_fwd = gp::normalize_safe(app.cam_target_smooth - app.cam_eye_smooth, {0.0f, 0.0f, -1.0f});
    const gp::Vec3 cam_right = gp::normalize_safe(gp::cross(cam_fwd, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    const gp::Vec3 cam_up = gp::normalize_safe(gp::cross(cam_right, cam_fwd), {0.0f, 1.0f, 0.0f});

    const float aspect = static_cast<float>(w) / static_cast<float>(h > 0 ? h : 1);
    const gp::Mat4 proj = gp::Mat4::perspective(app.fov_deg_smooth * gp::kDegToRad, aspect, 0.08f, 620.0f);
    const gp::Mat4 view = gp::Mat4::look_at(app.cam_eye_smooth, app.cam_target_smooth, {0.0f, 1.0f, 0.0f});

    gp::rhi::SceneUniforms u{};
    u.view_proj = proj * view;
    u.model = gp::Mat4::identity();
    u.cam_pos = app.cam_eye_smooth;
    u.light_color = theme.fluorescent_light_rgb;
    u.ambient_color = theme.ambient_rgb;
    u.emergency_green = theme.exit_emergency_rgb;
    u.light_level = sn.light_level;
    u.time_sec = app.time_sec;
    u.anomaly_level = sn.anomaly_level;
    u.npr_2d_mix = sn.npr_2d_mix;
    u.anomaly_zone_prox = sn.anomaly_zone_prox;
    u.dawn_mix = sn.dawn_mix;
    u.cam_fwd = cam_fwd;
    const bool wet_floor = gp::has_anomaly(sn.active_anomalies, gp::AnomalyBit::WetFreshTiles) || sn.auntie_active;
    u.glossiness = wet_floor ? 0.92f : 0.22f;
    u.highlight_boost = 0.0f;

    // 1. Institutional Restroom Architecture + Explorable Exterior Venue + Interactive Hinged Exit Door!
    app.rhi.draw_scene_mesh(app.mesh_room, u);
    const float pulse_hl = 0.72f + 0.28f * std::sin(app.time_sec * 6.0f);

    // 1x. Transform-Anchored Explorable Exterior Venue (mounted strictly in fp.door_pose local frame!)
    {
        const gp::Vec3 saved_amb = u.ambient_color;
        const gp::Vec3 saved_lcol = u.light_color;
        const gp::Vec3 saved_ldir = u.light_dir;
        const float saved_lvl = u.light_level;
        const auto& ev = rnd.exterior_venue;
        if (ev.kind == gp::ExteriorVenueKind::Nightclub) {
            // Vivid neon ambiance + 45-deg front-side key light in door_pose frame so Genshin-style
            // 2D SDF face shadow & warm 2-tone cel ramp read cleanly across all 9 restroom topologies!
            u.light_dir = fp.door_pose.dir_to_world(gp::normalize_safe({-0.52f, 0.68f, -0.52f}, {0.0f, 1.0f, 0.0f}));
            u.ambient_color = {0.42f, 0.34f, 0.56f};
            u.light_color = {0.86f, 0.88f, 1.00f};
            u.light_level = 1.0f;
            u.glossiness = 0.42f;
        } else if (ev.kind == gp::ExteriorVenueKind::School90s) {
            if (ev.school_mood == gp::SchoolTimeMood::RainyRecess) {
                u.light_dir = gp::normalize_safe({0.25f, 0.90f, 0.35f}, {0.0f, 1.0f, 0.0f});
                u.ambient_color = {0.36f, 0.42f, 0.48f};
                u.light_color = {0.78f, 0.86f, 0.96f};
                u.glossiness = 0.34f;
            } else if (ev.school_mood == gp::SchoolTimeMood::EveningDusk) {
                u.light_dir = gp::normalize_safe({0.42f, 0.78f, -0.46f}, {0.0f, 1.0f, 0.0f});
                u.ambient_color = {0.42f, 0.34f, 0.38f};
                u.light_color = {1.00f, 0.84f, 0.62f};
                u.glossiness = 0.22f;
            } else {
                // Golden Sunlit Afternoon
                u.light_dir = gp::normalize_safe({0.54f, 0.76f, -0.36f}, {0.0f, 1.0f, 0.0f});
                u.ambient_color = {0.48f, 0.44f, 0.36f};
                u.light_color = {1.00f, 0.95f, 0.80f};
                u.glossiness = 0.18f;
            }
            u.light_level = 1.0f;
        } else if (ev.kind == gp::ExteriorVenueKind::ComicCon) {
            // Bright skylight convention center lighting + crisp 45-deg front-side key for NPR Cosers!
            u.light_dir = fp.door_pose.dir_to_world(gp::normalize_safe({-0.44f, 0.78f, -0.44f}, {0.0f, 1.0f, 0.0f}));
            u.ambient_color = {0.48f, 0.50f, 0.56f};
            u.light_color = {0.98f, 0.99f, 1.00f};
            u.light_level = 1.0f;
            u.glossiness = 0.28f;
        } else if (ev.kind == gp::ExteriorVenueKind::UrbanCircuit) {
            // NTE-inspired crisp late-afternoon modern city daylight -> cool eerie cyan-violet dusk during 2D slips!
            const float an_t = gp::clamp_val(
                gp::clamp_val((sn.anomaly_level - 0.25f) / 0.75f, 0.0f, 1.0f) * 0.30f + sn.npr_2d_mix * 0.70f,
                0.0f, 1.0f);
            app.mega_sky_color = {
                gp::lerp_f(0.52f, 0.14f, an_t),
                gp::lerp_f(0.72f, 0.18f, an_t),
                gp::lerp_f(0.92f, 0.36f, an_t)
            };
            app.mega_skyline_night_mix = gp::lerp_f(0.28f, 0.84f, an_t);
            u.light_dir = fp.door_pose.dir_to_world(gp::normalize_safe({0.42f, 0.76f, -0.48f}, {0.0f, 1.0f, 0.0f}));
            u.ambient_color = {
                gp::lerp_f(0.44f, 0.26f, an_t),
                gp::lerp_f(0.48f, 0.30f, an_t),
                gp::lerp_f(0.56f, 0.52f, an_t)
            };
            u.light_color = {
                gp::lerp_f(0.98f, 0.78f, an_t),
                gp::lerp_f(0.96f, 0.84f, an_t),
                gp::lerp_f(0.92f, 1.00f, an_t)
            };
            u.light_level = 1.0f;
            u.glossiness = 0.26f;
        } else {
            if (ev.is_mega_edition() && ev.mega_accent_palette == 0u) {
                // Twilight Blue-Hour Skyscraper Mood
                u.light_dir = fp.door_pose.dir_to_world(gp::normalize_safe({0.35f, 0.82f, -0.45f}, {0.0f, 1.0f, 0.0f}));
                u.ambient_color = {0.36f, 0.42f, 0.54f};
                u.light_color = {0.88f, 0.94f, 1.00f};
            } else if (ev.is_mega_edition() && ev.mega_accent_palette == 1u) {
                // Golden Sunset Skyscraper Mood
                u.light_dir = fp.door_pose.dir_to_world(gp::normalize_safe({0.55f, 0.65f, -0.52f}, {0.0f, 1.0f, 0.0f}));
                u.ambient_color = {0.46f, 0.40f, 0.38f};
                u.light_color = {1.00f, 0.88f, 0.72f};
            } else {
                u.ambient_color = {0.40f, 0.43f, 0.44f};
                u.light_color = {0.96f, 0.99f, 1.00f};
            }
            u.light_level = 1.0f;
            u.glossiness = 0.24f;
        }
        const gp::Mat4 door_frame_mat = fp.door_pose.to_mat4();
        u.model = door_frame_mat;
        u.highlight_boost = 0.0f;
        if (ev.is_mega_edition()) {
            ensure_mega_venue_assets(app, ev);
            const auto frustum = gp::app::mega_venues::Frustum6::extract(u.view_proj);
            // 1. Opaque per-zone chunks with 6-plane AABB frustum culling
            for (std::size_t ci = 0; ci < app.mega_chunk_count; ++ci) {
                if (app.mega_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::OpaqueScene) continue;
                if (!app.mesh_mega_chunks[ci].valid()) continue;
                const auto wb = app.mega_chunk_aabbs[ci].transformed(fp.door_pose);
                if (!frustum.intersects_aabb(wb, 2.0f)) continue;
                u.glossiness = app.mega_chunk_gloss[ci];
                app.rhi.draw_scene_mesh(app.mesh_mega_chunks[ci], u);
            }
            // 2. Zero-Poly Interior Mapping Panoramic Skyscraper Skyline Pass!
            for (std::size_t ci = 0; ci < app.mega_chunk_count; ++ci) {
                if (app.mega_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::InteriorMappingSkyline) continue;
                if (!app.mesh_mega_chunks[ci].valid() || !app.tex_interior_map_atlas.valid()) continue;
                app.rhi.draw_interior_mapping_mesh(
                    app.mesh_mega_chunks[ci], app.tex_interior_map_atlas, u,
                    app.mega_sky_color, app.mega_skyline_night_mix);
            }
            // 3. Textured 3D Signage Pass
            for (std::size_t ci = 0; ci < app.mega_chunk_count; ++ci) {
                if (app.mega_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::TexturedSignage) continue;
                if (!app.mesh_mega_chunks[ci].valid() || !app.tex_mega_signage_atlas.valid()) continue;
                const auto wb = app.mega_chunk_aabbs[ci].transformed(fp.door_pose);
                if (!frustum.intersects_aabb(wb, 2.0f)) continue;
                u.glossiness = 0.16f;
                app.rhi.draw_textured_3d_mesh(app.mesh_mega_chunks[ci], app.tex_mega_signage_atlas, u);
            }
        } else if (ev.kind == gp::ExteriorVenueKind::ComicCon) {
            ensure_comic_con_assets(app);
            const auto frustum = gp::app::comic_con::Frustum6::extract(u.view_proj);
            // 1. Opaque per-zone chunks (0..5) with O(1) 6-plane AABB frustum culling!
            for (std::size_t ci = 0; ci < static_cast<std::size_t>(gp::app::comic_con::ChunkId::TranslucentAccents); ++ci) {
                if (!app.mesh_comic_con_chunks[ci].valid()) continue;
                const auto world_box = app.comic_con_chunk_aabbs[ci].transformed(fp.door_pose);
                if (!frustum.intersects_aabb(world_box, 1.5f)) continue;
                u.glossiness = app.comic_con_chunk_gloss[ci];
                app.rhi.draw_scene_mesh(app.mesh_comic_con_chunks[ci], u);
            }
            // 2. Textured 3D Signage & Giant Stage LED Screen (Chunk 7)
            constexpr std::size_t kSignIdx = static_cast<std::size_t>(gp::app::comic_con::ChunkId::SignagePanels);
            if (app.mesh_comic_con_chunks[kSignIdx].valid() && app.tex_comic_con_atlas.valid()) {
                const auto sign_box = app.comic_con_chunk_aabbs[kSignIdx].transformed(fp.door_pose);
                if (frustum.intersects_aabb(sign_box, 1.5f)) {
                    u.glossiness = 0.16f;
                    app.rhi.draw_textured_3d_mesh(app.mesh_comic_con_chunks[kSignIdx], app.tex_comic_con_atlas, u);
                }
            }
            // 3. Data-Driven Comic-Con CoserSlots (zero-coupling CharacterRegistry rendering + frustum culling!)
            const auto all_specs = gp::app::CharacterRegistry::all();
            for (uint8_t si = 0; si < sn.coser_count && si < ev.coser_slot_count; ++si) {
                const auto& cs = ev.coser_slots[si];
                const auto* spec = gp::app::CharacterRegistry::find(cs.character_id);
                if (!spec) continue;
                const std::size_t ridx = static_cast<std::size_t>(spec - all_specs.data());
                if (ridx >= app.mesh_registry_chars.size() || !app.mesh_registry_chars[ridx].valid()) continue;
                const gp::Vec3 cp = sn.coser_pos[si];
                gp::app::comic_con::Aabb3 cbox{{cp.x - 0.65f, cp.y, cp.z - 0.65f},
                                               {cp.x + 0.65f, cp.y + 2.15f, cp.z + 0.65f}};
                if (!frustum.intersects_aabb(cbox, 0.5f)) continue;

                const bool chov = (sn.beat == gp::GameBeat::Lobby &&
                                   sn.hovered_target == gp::LobbyTarget::ComicConCoser &&
                                   sn.hovered_coser_slot == static_cast<int8_t>(si));
                const float sway = sn.coser_talking[si]
                    ? 0.0f
                    : (0.030f * std::sin(app.time_sec * 1.9f + static_cast<float>(si) * 1.3f));
                const float bob = (spec->render_path == gp::app::CharacterRenderPath::StylizedAnimeNPR)
                    ? 0.0f
                    : (0.008f * std::sin(app.time_sec * 3.2f + static_cast<float>(si)));
                u.model = gp::Mat4::translate({cp.x, cp.y + bob, cp.z}) * gp::Mat4::rotate_y(sn.coser_yaw[si] + sway);
                u.highlight_boost = chov ? (pulse_hl * 0.65f) : 0.0f;
                if (spec->render_path == gp::app::CharacterRenderPath::StylizedAnimeNPR) {
                    u.glossiness = 0.52f;
                    u.spine_sway_x = spec->default_geom.body.spine_sway_x;
                    u.spine_sway_z = spec->default_geom.body.spine_sway_z;
                    u.char_shader = spec->default_shader;
                    gp::rhi::TextureHandle ftex = app.tex_bunny_face;
                    if (spec->face_variant >= 5u && static_cast<std::size_t>(spec->face_variant - 5u) < app.tex_sin_ghost_faces.size() &&
                        app.tex_sin_ghost_faces[static_cast<std::size_t>(spec->face_variant - 5u)].valid()) {
                        ftex = app.tex_sin_ghost_faces[static_cast<std::size_t>(spec->face_variant - 5u)];
                    } else if (spec->face_variant == 4u && app.tex_shiden_face.valid()) ftex = app.tex_shiden_face;
                    else if (spec->face_variant == 3u && app.tex_succubus_face.valid()) ftex = app.tex_succubus_face;
                    else if (spec->face_variant == 1u && app.tex_studio_alt_face.valid()) ftex = app.tex_studio_alt_face;
                    else if (spec->face_variant == 2u && app.tex_studio_face2.valid()) ftex = app.tex_studio_face2;
                    app.rhi.draw_bunny_mesh(app.mesh_registry_chars[ridx], ftex, app.tex_bunny_face_sdf, u, true);
                } else {
                    u.glossiness = 0.28f;
                    app.rhi.draw_scene_mesh(app.mesh_registry_chars[ridx], u);
                }
            }
            u.spine_sway_x = 1.0f;
            u.spine_sway_z = 1.0f;
            u.char_shader = gp::rhi::CharacterShaderParams{};
            u.model = door_frame_mat;
            u.highlight_boost = 0.0f;
        } else if (ev.kind == gp::ExteriorVenueKind::UrbanCircuit) {
            ensure_urban_circuit_assets(app, ev, rnd.seed);
            const auto frustum = gp::app::mega_venues::Frustum6::extract(u.view_proj);
            // 1. Opaque roads, street props & 7 Seven Deadly Sins clue vignettes
            for (std::size_t ci = 0; ci < app.urban_chunk_count; ++ci) {
                if (app.urban_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::OpaqueScene) continue;
                if (!app.mesh_urban_chunks[ci].valid()) continue;
                const auto wb = app.urban_chunk_aabbs[ci].transformed(fp.door_pose);
                if (!frustum.intersects_aabb(wb, 3.0f)) continue;
                u.glossiness = app.urban_chunk_gloss[ci];
                app.rhi.draw_scene_mesh(app.mesh_urban_chunks[ci], u);
            }
            // 2. Interior Mapping Skyscraper Skyline (4 inner blocks + 16 outer towers!)
            for (std::size_t ci = 0; ci < app.urban_chunk_count; ++ci) {
                if (app.urban_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::InteriorMappingSkyline) continue;
                if (!app.mesh_urban_chunks[ci].valid() || !app.tex_interior_map_atlas.valid()) continue;
                app.rhi.draw_interior_mapping_mesh(
                    app.mesh_urban_chunks[ci], app.tex_interior_map_atlas, u,
                    app.mega_sky_color, app.mega_skyline_night_mix);
            }
            // 3. Textured Urban Neon Storefront & Highway Signage (supports Phase 4 micro-flicker!)
            for (std::size_t ci = 0; ci < app.urban_chunk_count; ++ci) {
                if (app.urban_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::TexturedSignage) continue;
                if (!app.mesh_urban_chunks[ci].valid() || !app.tex_urban_signage_atlas.valid()) continue;
                u.glossiness = 0.12f;
                app.rhi.draw_textured_3d_mesh(app.mesh_urban_chunks[ci], app.tex_urban_signage_atlas, u);
            }
            // 4. Drivable Sleek Anime Sports Coupe (chassis w/ spring roll & pitch + 4 steering/spinning 5-spoke wheels!)
            if (sn.car_present && app.mesh_car_chassis.valid()) {
                const bool chov = (!sn.in_vehicle && sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::RaceCar);
                const gp::Mat4 car_base = gp::Mat4::translate(sn.car_world_pos) * gp::Mat4::rotate_y(sn.car_world_yaw);
                const gp::Mat4 body_m = car_base * gp::Mat4::rotate_x(sn.car_body_pitch) * gp::Mat4::rotate_z(sn.car_body_roll);
                u.model = body_m;
                u.glossiness = 0.86f;
                u.highlight_boost = chov ? (pulse_hl * 0.55f) : 0.0f;
                app.rhi.draw_scene_mesh(app.mesh_car_chassis, u);
                u.highlight_boost = sn.car_headlights ? 0.95f : 0.0f;
                app.rhi.draw_scene_mesh(app.mesh_car_headlights, u);
                u.highlight_boost = sn.car_braking ? 1.45f : 0.35f;
                app.rhi.draw_scene_mesh(app.mesh_car_brakelights, u);
                u.highlight_boost = 0.0f;
                u.glossiness = 0.45f;
                // 4 animated wheels (front wheels turn with steer_angle; all 4 spin with wheel_spin!)
                struct WOff { float x, z; bool front; };
                const WOff woffs[4] = {
                    {-0.90f,  1.34f, true}, { 0.90f,  1.34f, true},
                    {-0.90f, -1.32f, false},{ 0.90f, -1.32f, false}
                };
                for (const auto& wo : woffs) {
                    const float sy_w = wo.front ? sn.car_steer_angle : 0.0f;
                    u.model = car_base * gp::Mat4::translate({wo.x, 0.34f, wo.z}) *
                              gp::Mat4::rotate_y(sy_w) * gp::Mat4::rotate_x(sn.car_wheel_spin);
                    app.rhi.draw_scene_mesh(app.mesh_car_wheel, u);
                }
                // Tire drift smoke particles when handbrake powersliding!
                if (sn.car_drift_emit_seq != app.last_drift_emit_seq) {
                    app.last_drift_emit_seq = sn.car_drift_emit_seq;
                    const gp::Vec3 cfwd{std::sin(sn.car_world_yaw), 0.0f, std::cos(sn.car_world_yaw)};
                    const gp::Vec3 crgt{-std::cos(sn.car_world_yaw), 0.0f, std::sin(sn.car_world_yaw)};
                    const gp::Vec4 smoke_c{0.88f, 0.90f, 0.95f, 0.78f};
                    app.particles.emit_impact(sn.car_world_pos - cfwd * 1.45f - crgt * 0.85f + gp::Vec3{0.0f, 0.14f, 0.0f},
                                              {0.0f, 1.0f, 0.0f}, gp::HitZone::SilentSide, smoke_c);
                    app.particles.emit_impact(sn.car_world_pos - cfwd * 1.45f + crgt * 0.85f + gp::Vec3{0.0f, 0.14f, 0.0f},
                                              {0.0f, 1.0f, 0.0f}, gp::HitZone::SilentSide, smoke_c);
                }
            }
            // 5. Progressive & Probabilistic Seven Deadly Sins Ghost Girls Manifestation!
            for (std::size_t gi = 0; gi < gp::kUrbanClueCount; ++gi) {
                if (!sn.sin_ghost_present[gi] || !app.mesh_sin_ghosts[gi].valid()) continue;
                const gp::Vec3 gp_pos = sn.sin_ghost_pos[gi];
                const gp::app::mega_venues::Aabb3 gbox{
                    {gp_pos.x - 0.85f, gp_pos.y - 0.10f, gp_pos.z - 0.85f},
                    {gp_pos.x + 0.85f, gp_pos.y + 2.35f, gp_pos.z + 0.85f}};
                if (!frustum.intersects_aabb(gbox, 0.8f)) continue;
                const bool is_lust = (gi == static_cast<std::size_t>(gp::UrbanSinKind::Lust));
                const bool shov = (is_lust && sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::SuccubusGuide);
                const float sway = (is_lust && sn.succubus_talking)
                    ? 0.0f
                    : (0.025f * std::sin(app.time_sec * 1.7f + static_cast<float>(gi) * 1.1f));
                const bool hovering_sin = (gi == static_cast<std::size_t>(gp::UrbanSinKind::Lust) ||
                                           gi == static_cast<std::size_t>(gp::UrbanSinKind::Pride) ||
                                           gi == static_cast<std::size_t>(gp::UrbanSinKind::Sloth));
                const float bob = hovering_sin ? (0.014f * std::sin(app.time_sec * 2.1f + static_cast<float>(gi))) : 0.0f;
                u.model = gp::Mat4::translate({gp_pos.x, gp_pos.y + bob, gp_pos.z}) *
                          gp::Mat4::rotate_y(sn.sin_ghost_yaw[gi] + sway);
                u.glossiness = 0.56f;
                u.spine_sway_x = 0.0f;
                u.spine_sway_z = 0.0f;
                const gp::app::CharacterSpec* sin_spec = is_lust
                    ? gp::app::CharacterRegistry::find("succubus_anomaly")
                    : (gi < gp::urban_layout::kSinHauntSpots.size()
                        ? gp::app::CharacterRegistry::find(gp::urban_layout::kSinHauntSpots[gi].character_id)
                        : nullptr);
                u.char_shader = sin_spec ? sin_spec->default_shader : gp::rhi::CharacterShaderParams{};
                u.highlight_boost = shov ? (pulse_hl * 0.55f) : 0.0f;
                const gp::rhi::TextureHandle ftex = is_lust
                    ? app.tex_succubus_face
                    : (app.tex_sin_ghost_faces[gi].valid() ? app.tex_sin_ghost_faces[gi] : app.tex_succubus_face);
                app.rhi.draw_bunny_mesh(app.mesh_sin_ghosts[gi], ftex, app.tex_bunny_face_sdf, u, true);
                u.highlight_boost = 0.0f;
            }
            u.spine_sway_x = 1.0f;
            u.spine_sway_z = 1.0f;
            u.char_shader = gp::rhi::CharacterShaderParams{};
            u.model = door_frame_mat;
        } else {
            app.rhi.draw_scene_mesh(app.mesh_exterior_venue, u);
        }

        // 90s School Procedural Textured Chalkboard/Plaques/Motto/Bulletin/Clock + Rotating Ceiling Fans + Interactive NPCs!
        if (ev.kind == gp::ExteriorVenueKind::School90s) {
            if (!ev.is_mega_edition() && app.mesh_school_panels.valid() && app.tex_school_atlas.valid()) {
                u.model = door_frame_mat;
                u.highlight_boost = 0.0f;
                app.rhi.draw_textured_3d_mesh(app.mesh_school_panels, app.tex_school_atlas, u);
            }
            // 90s School 7 Hinged Openable Interactive Hallway Lockers + Interior 3D Comedy Props!
            for (uint8_t li = 0; li < gp::ExteriorVenueSpec::kSchoolLockerCount; ++li) {
                const bool is_open = sn.school_locker_open[li];
                const float target_la = is_open ? -1.66f : 0.0f;
                app.school_locker_angle_smooth[li] = gp::lerp_f(
                    app.school_locker_angle_smooth[li], target_la, gp::clamp_val(dt * 11.0f, 0.0f, 1.0f));
                const float jam_w = (sn.school_locker_jam_idx == static_cast<int8_t>(li) && sn.school_locker_jam_wiggle > 0.01f)
                    ? (0.07f * std::sin(app.time_sec * 52.0f) * sn.school_locker_jam_wiggle) : 0.0f;
                const bool lhov = (sn.beat == gp::GameBeat::Lobby &&
                                   sn.hovered_target == gp::LobbyTarget::SchoolLocker &&
                                   sn.hovered_school_locker == static_cast<int8_t>(li));
                const gp::Vec3 hpos = gp::ExteriorVenueSpec::school_locker_hinge_local(li);
                u.glossiness = 0.36f;
                u.highlight_boost = lhov ? (pulse_hl * 0.78f) : 0.0f;
                u.model = door_frame_mat * gp::Mat4::translate(hpos) *
                          gp::Mat4::rotate_y(app.school_locker_angle_smooth[li] + jam_w);
                app.rhi.draw_scene_mesh((li % 2u == 0u) ? app.mesh_school_locker_door_a : app.mesh_school_locker_door_b, u);

                // Draw interior 3D prop inside recessed cabinet (keep funny props visible; hide claimed useful pickups!)
                const auto content = static_cast<gp::SchoolLockerContent>(sn.school_locker_content[li]);
                const bool is_useful = (content == gp::SchoolLockerContent::SpareTissue ||
                                        content == gp::SchoolLockerContent::HoldItItem);
                const bool show_prop = (content != gp::SchoolLockerContent::Empty &&
                                        content != gp::SchoolLockerContent::Jammed) &&
                                       (!is_useful || !sn.school_locker_looted[li]);
                const std::size_t pidx = static_cast<std::size_t>(content);
                if (show_prop && pidx < app.mesh_school_locker_props.size() && app.mesh_school_locker_props[pidx].valid()) {
                    const float lx = gp::ExteriorVenueSpec::school_locker_center_x(li);
                    u.glossiness = 0.28f;
                    u.highlight_boost = (lhov && is_open) ? 0.35f : 0.0f;
                    u.model = door_frame_mat * gp::Mat4::translate({lx, 0.0f, 0.30f});
                    app.rhi.draw_scene_mesh(app.mesh_school_locker_props[pidx], u);
                }
            }
            u.highlight_boost = 0.0f;

            // 2 Slowly Rotating Retro Classroom Ceiling Fans (Classic School Classroom)
            if (!ev.is_mega_edition() && app.mesh_school_fan.valid()) {
                u.glossiness = 0.30f;
                const gp::Vec3 fan_pos[2] = {{-3.15f, 3.0f, 4.65f}, {-1.25f, 3.0f, 6.05f}};
                for (int fi = 0; fi < 2; ++fi) {
                    const float spin = app.time_sec * (2.6f + 0.3f * static_cast<float>(fi));
                    u.model = door_frame_mat * gp::Mat4::translate(fan_pos[fi]) * gp::Mat4::rotate_y(spin);
                    app.rhi.draw_scene_mesh(app.mesh_school_fan, u);
                }
            }
            // Tuck Shop Keeper (50% Warm Auntie vs 50% Grumpy Uncle) behind counter!
            if (sn.school_keeper_present) {
                const bool hov = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::SchoolNpc && sn.hovered_school_npc == 0);
                const float bob = 0.008f * std::sin(app.time_sec * 3.0f);
                u.glossiness = 0.20f;
                u.highlight_boost = hov ? (pulse_hl * 0.70f) : 0.0f;
                u.model = gp::Mat4::translate({sn.school_keeper_pos.x, sn.school_keeper_pos.y + bob, sn.school_keeper_pos.z}) *
                          gp::Mat4::rotate_y(sn.school_keeper_yaw);
                const auto km = (sn.school_keeper_variant == gp::SchoolKeeperVariant::GrumpyUncle)
                    ? app.mesh_school_keeper_uncle : app.mesh_school_keeper_auntie;
                app.rhi.draw_scene_mesh(km, u);
            }
            // Peeking Homeroom Teacher / Dean (peering through open interior window OR patrolling hallway!)
            if (sn.school_dean_present) {
                const bool hov = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::SchoolNpc && sn.hovered_school_npc == 1);
                const float peer = sn.school_dean_at_window ? (0.045f * std::sin(app.time_sec * 1.6f)) : (0.08f * std::sin(app.time_sec * 1.8f));
                u.glossiness = 0.24f;
                u.highlight_boost = hov ? (pulse_hl * 0.75f) : 0.0f;
                u.model = gp::Mat4::translate(sn.school_dean_pos) * gp::Mat4::rotate_y(sn.school_dean_yaw + peer);
                app.rhi.draw_scene_mesh(app.mesh_school_dean, u);
            }
            // Napping / Tissue-Borrowing Classmate seated at randomized classroom desk!
            if (sn.school_classmate_present) {
                const bool hov = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::SchoolNpc && sn.hovered_school_npc == 2);
                const float nod = 0.008f * std::sin(app.time_sec * 2.2f);
                u.glossiness = 0.18f;
                u.highlight_boost = hov ? (pulse_hl * 0.75f) : 0.0f;
                u.model = gp::Mat4::translate({sn.school_classmate_pos.x, sn.school_classmate_pos.y + nod, sn.school_classmate_pos.z}) *
                          gp::Mat4::rotate_y(sn.school_classmate_yaw);
                app.rhi.draw_scene_mesh(app.mesh_school_classmate, u);
            }
            u.highlight_boost = 0.0f;
        }

        // Render uncollected Wild Drinks & Hold-It Extension Pickups with crisp hover highlight!
        for (uint8_t pi = 0; pi < ev.pickup_count && pi < gp::ExteriorVenueSpec::kMaxPickups; ++pi) {
            const auto& pk = ev.pickups[pi];
            if (pk.collected || !app.mesh_ext_pickups[pi].valid()) continue;
            const bool hov = (sn.beat == gp::GameBeat::Lobby &&
                              sn.hovered_target == gp::LobbyTarget::ExteriorPickup &&
                              sn.hovered_pickup_index == static_cast<int8_t>(pi));
            const bool is_wall_poster = (pk.mesh_kind == gp::ExteriorPickupMeshKind::WallPoster);
            const float hover_bob = hov
                ? (is_wall_poster ? (0.006f * std::sin(app.time_sec * 8.0f)) : (0.025f + 0.012f * std::sin(app.time_sec * 8.0f)))
                : 0.0f;
            const float spin = is_wall_poster ? 0.0f : (hov ? (app.time_sec * 1.4f) : (static_cast<float>(pi) * 0.55f));
            u.glossiness = (pk.category == gp::ExteriorPickupCategory::WildDrink) ? 0.72f : 0.36f;
            u.highlight_boost = hov ? (pulse_hl * 1.15f) : (is_wall_poster ? 0.08f : 0.18f);
            u.model = door_frame_mat *
                      gp::Mat4::translate({pk.local_pos.x, pk.local_pos.y + hover_bob, pk.local_pos.z}) *
                      gp::Mat4::rotate_y(spin);
            app.rhi.draw_scene_mesh(app.mesh_ext_pickups[pi], u);
        }
        u.highlight_boost = 0.0f;

        // Translucent Mega Curtain-Wall Glass / Laser Cones / Classic School Glass / Comic-Con Spotlights!
        if (ev.is_mega_edition()) {
            u.model = door_frame_mat;
            u.glossiness = 0.78f;
            u.highlight_boost = 0.0f;
            for (std::size_t ci = 0; ci < app.mega_chunk_count; ++ci) {
                if (app.mega_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::TranslucentScene) continue;
                if (!app.mesh_mega_chunks[ci].valid()) continue;
                app.rhi.draw_scene_mesh(app.mesh_mega_chunks[ci], u, true);
            }
        } else if (ev.kind == gp::ExteriorVenueKind::School90s && app.mesh_school_glass.valid()) {
            u.model = door_frame_mat;
            u.glossiness = 0.88f;
            u.highlight_boost = 0.0f;
            app.rhi.draw_scene_mesh(app.mesh_school_glass, u, true);
        } else if (ev.kind == gp::ExteriorVenueKind::ComicCon) {
            constexpr std::size_t kTransIdx = static_cast<std::size_t>(gp::app::comic_con::ChunkId::TranslucentAccents);
            if (app.mesh_comic_con_chunks[kTransIdx].valid()) {
                u.model = door_frame_mat;
                u.glossiness = 0.88f;
                u.highlight_boost = 0.0f;
                app.rhi.draw_scene_mesh(app.mesh_comic_con_chunks[kTransIdx], u, true);
            }
        } else if (ev.kind == gp::ExteriorVenueKind::UrbanCircuit) {
            u.model = door_frame_mat;
            u.glossiness = 0.72f;
            u.highlight_boost = 0.0f;
            for (std::size_t ci = 0; ci < app.urban_chunk_count; ++ci) {
                if (app.urban_chunk_pass[ci] != gp::app::mega_venues::MegaChunkPass::TranslucentScene) continue;
                if (!app.mesh_urban_chunks[ci].valid()) continue;
                app.rhi.draw_scene_mesh(app.mesh_urban_chunks[ci], u, true);
            }
        }

        // Render Interactive Nightclub Bunny Server NPC (15% ClassicDeadpan / 15% GreasyUncle /
        // 34% AnimeStraightDrop / 34% AnimeHighScoop / 2% RetroV0110 + 90/10 Face + 50/50 Ear Pose!)
        if (sn.bunny_girl_present && sn.beat != gp::GameBeat::WeddingEnding) {
            const bool bhov = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::BunnyGirlNpc);
            const bool is_sculpted = gp::is_sculpted_anime_bunny(sn.bunny_server_variant);
            const bool is_uncle = (sn.bunny_server_variant == gp::BunnyServerVariant::GreasyUncle);
            const bool is_retro = (sn.bunny_server_variant == gp::BunnyServerVariant::RetroV0110);
            const bool hold_drink = !sn.bunny_girl_drink_claimed;
            const float idle_sway = sn.bunny_girl_talking ? 0.0f : ((is_sculpted || is_uncle ? 0.025f : 0.06f) * std::sin(app.time_sec * 2.0f));
            // Keep bunny-shader heels firmly planted (breathing runs in prog_bunny_ VS!)
            const float idle_bob  = (is_sculpted || is_uncle) ? 0.0f : (0.010f * std::sin(app.time_sec * 3.8f));
            u.glossiness = (is_sculpted || is_uncle || is_retro) ? 0.56f : 0.38f;
            u.highlight_boost = bhov ? (pulse_hl * 0.55f) : ((is_sculpted || is_uncle) ? 0.0f : 0.10f);
            u.model = gp::Mat4::translate({sn.bunny_girl_pos.x, sn.bunny_girl_pos.y + idle_bob, sn.bunny_girl_pos.z}) *
                      gp::Mat4::rotate_y(sn.bunny_girl_yaw + idle_sway);

            if (is_sculpted) {
                if (!app.cached_anime_built ||
                    app.cached_anime_variant != sn.bunny_server_variant ||
                    app.cached_anime_face != sn.bunny_face_style ||
                    app.cached_anime_ear != sn.bunny_ear_pose ||
                    app.cached_anime_drink != hold_drink) {
                    const auto md = gp::app::build_anime_bunny_girl_npc_mesh(
                        hold_drink, sn.bunny_ear_pose, sn.bunny_server_variant, sn.bunny_face_style);
                    if (app.mesh_bunny_anime.valid()) {
                        app.rhi.replace_static_mesh(app.mesh_bunny_anime, md.vertices, md.indices);
                    } else {
                        app.mesh_bunny_anime = app.rhi.create_static_mesh(md.vertices, md.indices);
                    }
                    app.cached_anime_variant = sn.bunny_server_variant;
                    app.cached_anime_face = sn.bunny_face_style;
                    app.cached_anime_ear = sn.bunny_ear_pose;
                    app.cached_anime_drink = hold_drink;
                    app.cached_anime_built = true;
                }
                app.rhi.draw_bunny_mesh(app.mesh_bunny_anime, app.tex_bunny_face, app.tex_bunny_face_sdf, u, true);
            } else if (is_uncle) {
                const gp::rhi::MeshHandle umesh = hold_drink ? app.mesh_bunny_uncle_tray : app.mesh_bunny_uncle_empty;
                app.rhi.draw_bunny_mesh(umesh, app.tex_uncle_face, app.tex_bunny_face_sdf, u, false);
            } else if (is_retro) {
                if (!app.cached_retro_built ||
                    app.cached_retro_ear != sn.bunny_ear_pose ||
                    app.cached_retro_drink != hold_drink) {
                    const auto md = gp::app::build_retro_v0110_bunny_girl_npc_mesh(hold_drink, sn.bunny_ear_pose);
                    if (app.mesh_bunny_retro.valid()) {
                        app.rhi.replace_static_mesh(app.mesh_bunny_retro, md.vertices, md.indices);
                    } else {
                        app.mesh_bunny_retro = app.rhi.create_static_mesh(md.vertices, md.indices);
                    }
                    app.cached_retro_ear = sn.bunny_ear_pose;
                    app.cached_retro_drink = hold_drink;
                    app.cached_retro_built = true;
                }
                app.rhi.draw_scene_mesh(app.mesh_bunny_retro, u);
            } else {
                const gp::rhi::MeshHandle bmesh = hold_drink ? app.mesh_bunny_girl_tray : app.mesh_bunny_girl_empty;
                app.rhi.draw_scene_mesh(bmesh, u);
            }
        }

        u.ambient_color = saved_amb;
        u.light_color = saved_lcol;
        u.light_dir = saved_ldir;
        u.light_level = saved_lvl;
        u.highlight_boost = 0.0f;
        u.model = gp::Mat4::identity();
    }
    const bool door_target_open = sn.lobby_door_open || sn.beat == gp::GameBeat::WeddingEnding;
    const float door_target_ang = door_target_open ? 1.68f : 0.0f;
    app.lobby_door_angle_smooth = gp::lerp_f(app.lobby_door_angle_smooth, door_target_ang, gp::clamp_val(dt * 9.0f, 0.0f, 1.0f));
    const float jam_rattle = sn.lobby_door_jam_wiggle > 0.01f
        ? (0.10f * std::sin(app.time_sec * 48.0f) * sn.lobby_door_jam_wiggle) : 0.0f;
    const gp::Pose2D door_leaf_pose{
        fp.door_pose.to_world({-0.55f, 0.0f, -0.04f}),
        fp.door_pose.yaw + app.lobby_door_angle_smooth + jam_rattle
    };
    const gp::Mat4 door_mat = door_leaf_pose.to_mat4();
    u.glossiness = 0.18f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::ExitDoor) ? pulse_hl : 0.0f;
    u.model = door_mat;
    app.rhi.draw_scene_mesh(app.mesh_exit_door, u);
    // 3D PUSH / PULL sign mounted directly on the interior face of the door leaf (rotates cleanly WITH door!)
    u.highlight_boost = 0.0f;
    app.rhi.draw_scene_mesh(sn.door_is_push ? app.mesh_door_sign_push : app.mesh_door_sign_pull, u);
    u.model = gp::Mat4::identity();

    // 1a. Enclosed Restroom Toilet Stalls (0..3 stalls transformed cleanly by fp.stall_bank_pose!)
    if (fp.stall_count > 0u) {
        u.glossiness = 0.26f;
        u.model = fp.stall_bank_pose.to_mat4();
        app.rhi.draw_scene_mesh(app.mesh_stall_enclosure, u);
        for (uint8_t s = 0; s < fp.stall_count && s < gp::FloorPlanSpec::kMaxStalls; ++s) {
            const float target_sa = sn.stall_door_open[s] ? -1.48f : 0.0f;
            app.stall_door_angle_smooth[s] = gp::lerp_f(
                app.stall_door_angle_smooth[s], target_sa, gp::clamp_val(dt * 10.0f, 0.0f, 1.0f));
            const gp::Pose2D hinge = fp.stall_door_hinge_pose(s);
            u.glossiness = 0.28f;
            u.highlight_boost = (sn.beat == gp::GameBeat::Lobby &&
                                 sn.hovered_target == gp::LobbyTarget::StallDoor &&
                                 sn.hovered_stall_index == static_cast<int8_t>(s)) ? pulse_hl : 0.0f;
            u.model = gp::Mat4::translate(hinge.pos) * gp::Mat4::rotate_y(hinge.yaw + app.stall_door_angle_smooth[s]);
            app.rhi.draw_scene_mesh(app.mesh_stall_door, u);

            u.glossiness = 0.65f;
            u.highlight_boost = (sn.beat == gp::GameBeat::Lobby &&
                                 sn.hovered_target == gp::LobbyTarget::Toilet &&
                                 sn.hovered_stall_index == static_cast<int8_t>(s)) ? pulse_hl : 0.0f;
            u.model = fp.stall_toilet_pose(s).to_mat4();
            app.rhi.draw_scene_mesh(app.mesh_toilet, u);
        }
        u.highlight_boost = 0.0f;
        u.model = gp::Mat4::identity();
    }

    // 1b. OpenDoorPassersby Hallway Woman Silhouette walking past ANY rotated open doorway!
    if (sn.open_door_active && std::fabs(sn.passerby_x) < 3.15f) {
        const float bob = std::fabs(std::sin(app.time_sec * 8.2f)) * 0.035f;
        const float face_yaw = (sn.passerby_x >= 0.0f) ? 0.25f : -0.25f;
        u.glossiness = 0.22f;
        u.model = fp.door_pose.to_mat4() *
                  gp::Mat4::translate({sn.passerby_x, bob, 0.72f}) *
                  gp::Mat4::rotate_y(gp::kPi + face_yaw);
        app.rhi.draw_scene_mesh(app.mesh_passerby_woman, u);
        u.model = gp::Mat4::identity();
    }

    // 1c. Talkable Unfazed Mopping Cleaning Auntie patrolling FloorPlanSpec segment (pauses & faces player when talking!)
    if (sn.auntie_active && sn.beat != gp::GameBeat::WeddingEnding) {
        const float mop_swish = sn.auntie_talking ? 0.0f : (0.26f * std::sin(sn.auntie_mop_phase));
        const bool auntie_hov = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::CleaningAuntie);
        u.glossiness = 0.24f;
        u.highlight_boost = auntie_hov ? (pulse_hl * 0.65f) : 0.0f;
        u.model = gp::Mat4::translate(sn.auntie_pos) * gp::Mat4::rotate_y(sn.auntie_yaw + mop_swish);
        app.rhi.draw_scene_mesh(app.mesh_mopping_auntie, u);
        u.highlight_boost = 0.0f;
        const gp::Vec3 seg_dir = gp::normalize_safe(fp.auntie_patrol_b - fp.auntie_patrol_a, {1.0f, 0.0f, 0.0f});
        const gp::Vec3 bucket_pos = sn.auntie_pos - seg_dir * (sn.auntie_dir * 0.58f);
        u.model = gp::Mat4::translate({bucket_pos.x, 0.0f, bucket_pos.z});
        app.rhi.draw_scene_mesh(app.mesh_mop_bucket, u);
        u.model = gp::Mat4::identity();
    }

    // 1d. WeddingEnding Phase 0: Hand-holding couple walking calmly out the open restroom door!
    if (sn.beat == gp::GameBeat::WeddingEnding && !sn.wedding_in_chapel) {
        const float walk_t = gp::clamp_val(sn.wedding_elapsed_sec / 2.8f, 0.0f, 1.0f);
        const float walk_z = gp::lerp_f(-2.45f, 0.65f, walk_t);
        const float walk_bob = std::fabs(std::sin(app.time_sec * 7.5f)) * 0.038f;
        u.glossiness = 0.20f;
        u.model = fp.door_pose.to_mat4() * gp::Mat4::translate({0.0f, walk_bob, walk_z});
        app.rhi.draw_scene_mesh(app.mesh_wedding_couple, u);
        u.model = gp::Mat4::identity();
    }

    // 2. Highlightable Diegetic Lobby Fixtures (100% transform-driven via FloorPlanSpec Pose2D!)
    u.model = fp.sink_pose.to_mat4();
    u.glossiness = 0.55f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::Mirror) ? pulse_hl : 0.0f;
    app.rhi.draw_scene_mesh(app.mesh_mirror, u);

    u.glossiness = 0.20f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::TissueDispenser) ? pulse_hl : 0.0f;
    app.rhi.draw_scene_mesh(app.mesh_tissue_dispenser, u);

    u.model = fp.board_pose.to_mat4();
    u.glossiness = 0.18f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::HygieneBoard) ? pulse_hl : 0.0f;
    app.rhi.draw_scene_mesh(app.mesh_board, u);

    u.model = fp.dryer_pose.to_mat4();
    u.glossiness = 0.62f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::HandDryer)
        ? pulse_hl : (sn.hand_dryer_blast_timer > 0.0f ? 0.35f : 0.0f);
    app.rhi.draw_scene_mesh(app.mesh_hand_dryer, u);

    u.model = fp.vending_pose.to_mat4();
    u.glossiness = 0.42f;
    u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::VendingMachine) ? pulse_hl : 0.0f;
    app.rhi.draw_scene_mesh(app.mesh_vending, u);
    u.highlight_boost = 0.0f;
    u.model = gp::Mat4::identity();

    // 2b. Full 88-Key Restroom Upright / Concert Grand Piano + Live Animated White & Black Keys (at rnd.piano.pose!)
    if (rnd.piano_style != gp::PianoStyle::None) {
        u.model = rnd.piano.pose.to_mat4();
        u.glossiness = (rnd.piano_style == gp::PianoStyle::Grand) ? 0.88f : 0.65f;
        u.highlight_boost = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::PianoBody)
            ? (pulse_hl * 0.55f) : 0.0f;
        app.rhi.draw_scene_mesh(
            (rnd.piano_style == gp::PianoStyle::Grand) ? app.mesh_piano_grand : app.mesh_piano_upright, u);
        u.highlight_boost = 0.0f;

        const int8_t hov_k = (sn.beat == gp::GameBeat::Lobby && sn.hovered_target == gp::LobbyTarget::PianoKey)
            ? sn.hovered_piano_key : -1;
        app.piano_keys_builder.build(rnd.piano, app.session.piano_key_press(), hov_k);
        if (!app.piano_keys_builder.indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_piano_keys,
                                        app.piano_keys_builder.vertices(),
                                        app.piano_keys_builder.indices());
            const gp::Vec3 saved_amb = u.ambient_color;
            u.ambient_color = {0.58f, 0.60f, 0.58f};
            u.glossiness = 0.72f;
            app.rhi.draw_scene_mesh(app.mesh_piano_keys, u);
            u.ambient_color = saved_amb;
        }
        u.model = gp::Mat4::identity();
    }

    // 3. Modular Urinals (All 9 Topologies, Back-to-Back Island, Ultra-Dense Rows, Patchwork, Malfunctions & Props!)
    gp::Vec3 drawn_neighbor_pos[6]{};
    int drawn_neighbor_count = 0;
    const gp::Vec3 active_aim_stand = fp.urinal_stand_pos(sn.selected_urinal, 0.12f, 0.0f);

    for (uint8_t i = 0; i < rnd.urinal_count; ++i) {
        const gp::Pose2D upose = app.session.urinal_pose(i);
        const gp::Mat4 ubase = upose.to_mat4();
        const auto& slot = rnd.urinals[i];
        const gp::AnomalyMask combined = rnd.global_anomalies | slot.local_anomalies;
        const bool is_active_aim = (i == sn.selected_urinal &&
                                    (sn.beat == gp::GameBeat::Aiming || sn.beat == gp::GameBeat::FinalDrop));
        const float clogged_lvl = (slot.condition == gp::UrinalCondition::CloggedOverflow)
            ? (is_active_aim ? sn.clogged_water_level : gp::clamp_val(slot.clogged_init_level, 0.40f, 0.78f))
            : 0.0f;
        const gp::UrinalSdfParams slot_sdf = gp::make_styled_urinal_sdf(
            app.session.config().urinal_sdf,
            static_cast<uint8_t>(slot.style),
            slot.mount_y_offset,
            clogged_lvl,
            static_cast<uint8_t>(slot.porcelain_size));

        const float hover_hl = (sn.beat == gp::GameBeat::Lobby &&
                                sn.hovered_target == gp::LobbyTarget::Urinal &&
                                sn.hovered_urinal_index == static_cast<int8_t>(i))
            ? pulse_hl : 0.0f;

        // 3a. Select Urinal Body Mesh matching Style & Porcelain Size Sub-Variant (in urinal-local Pose2D!)
        u.model = ubase * gp::Mat4::translate({0.0f, slot.mount_y_offset, 0.0f});
        u.highlight_boost = hover_hl;
        if (slot.style == gp::UrinalStyle::VintageTrough) {
            u.glossiness = 0.56f;
            app.rhi.draw_scene_mesh(app.mesh_urinal_trough, u);
            const uint8_t bank = fp.urinal_bank_id[i];
            const bool prev_trough = (i > 0u && fp.urinal_bank_id[i - 1u] == bank &&
                                      rnd.urinals[i - 1u].style == gp::UrinalStyle::VintageTrough);
            const bool next_trough = (i + 1u < rnd.urinal_count && fp.urinal_bank_id[i + 1u] == bank &&
                                      rnd.urinals[i + 1u].style == gp::UrinalStyle::VintageTrough);
            if (!prev_trough) {
                u.model = ubase * gp::Mat4::translate({-0.37f, 0.0f, 0.0f});
                app.rhi.draw_scene_mesh(app.mesh_trough_endcap, u);
            }
            if (!next_trough) {
                u.model = ubase * gp::Mat4::translate({ 0.37f, 0.0f, 0.0f});
                app.rhi.draw_scene_mesh(app.mesh_trough_endcap, u);
            }
            if (next_trough) {
                const gp::Vec3 mid_p = (upose.pos + app.session.urinal_pose(static_cast<uint8_t>(i + 1u)).pos) * 0.5f;
                u.model = gp::Mat4::translate(mid_p) * gp::Mat4::rotate_y(upose.yaw);
                u.highlight_boost = 0.0f;
                app.rhi.draw_scene_mesh(app.mesh_trough_bridge, u);
            }
        } else if (slot.style == gp::UrinalStyle::StainlessSteel) {
            u.glossiness = 0.94f;
            app.rhi.draw_scene_mesh(app.mesh_urinal_steel, u);
        } else if (slot.style == gp::UrinalStyle::StandardPorcelain &&
                   slot.porcelain_size == gp::PorcelainSizeVariant::Compact) {
            u.glossiness = 0.66f;
            app.rhi.draw_scene_mesh(app.mesh_urinal_compact, u);
        } else if (slot.style == gp::UrinalStyle::StandardPorcelain &&
                   slot.porcelain_size == gp::PorcelainSizeVariant::Oversized) {
            u.glossiness = 0.66f;
            app.rhi.draw_scene_mesh(app.mesh_urinal_oversized, u);
        } else {
            u.glossiness = 0.65f;
            app.rhi.draw_scene_mesh(app.mesh_urinal, u);
        }
        u.highlight_boost = 0.0f;

        // Extend chrome water riser cleanly from flushometer to bank header height (respects OpenScenic lower sill!)
        if (slot.style != gp::UrinalStyle::VintageTrough) {
            const uint8_t bank = fp.urinal_bank_id[i];
            const float header_y = (bank < fp.header_pipe_count) ? fp.header_pipes[bank].height_y : 1.85f;
            const float valve_top_y = 1.48f + slot.mount_y_offset;
            if (valve_top_y < header_y - 0.01f) {
                u.glossiness = 0.85f;
                u.model = ubase * gp::Mat4::translate({0.0f, valve_top_y, -0.50f}) *
                          gp::Mat4::scale({1.0f, header_y - valve_top_y, 1.0f});
                app.rhi.draw_scene_mesh(app.mesh_pipe_riser, u);
            }
        }

        // 3b. Malfunction Visuals (OutOfOrder plastic shroud + caution tape X, OR CloggedOverflow rising murky pool)
        if (slot.condition == gp::UrinalCondition::OutOfOrder) {
            float sx = 1.0f;
            if (slot.style == gp::UrinalStyle::VintageTrough) sx = 1.48f;
            else if (slot.style == gp::UrinalStyle::StandardPorcelain && slot.porcelain_size == gp::PorcelainSizeVariant::Compact) sx = 0.78f;
            else if (slot.style == gp::UrinalStyle::StandardPorcelain && slot.porcelain_size == gp::PorcelainSizeVariant::Oversized) sx = 1.24f;
            u.glossiness = 0.22f;
            u.highlight_boost = hover_hl;
            u.model = ubase * gp::Mat4::translate({0.0f, slot.mount_y_offset, 0.0f}) * gp::Mat4::scale({sx, 1.0f, 1.0f});
            app.rhi.draw_scene_mesh(app.mesh_out_of_order, u);
            u.highlight_boost = 0.0f;
        } else if (slot.condition == gp::UrinalCondition::CloggedOverflow) {
            u.glossiness = 0.88f;
            if (slot.style == gp::UrinalStyle::VintageTrough) {
                u.model = ubase * gp::Mat4::translate({0.0f, slot_sdf.water_pit_y + 0.004f, slot_sdf.water_pit_center.z});
                app.rhi.draw_scene_mesh(app.mesh_clogged_trough_water, u);
                const uint8_t bank = fp.urinal_bank_id[i];
                if (i + 1u < rnd.urinal_count && fp.urinal_bank_id[i + 1u] == bank &&
                    rnd.urinals[i + 1u].style == gp::UrinalStyle::VintageTrough &&
                    rnd.urinals[i + 1u].condition == gp::UrinalCondition::CloggedOverflow) {
                    const gp::Vec3 mid_p = (upose.pos + app.session.urinal_pose(static_cast<uint8_t>(i + 1u)).pos) * 0.5f;
                    u.model = gp::Mat4::translate(mid_p) * gp::Mat4::rotate_y(upose.yaw) *
                              gp::Mat4::translate({0.0f, slot_sdf.water_pit_y + 0.003f, slot_sdf.water_pit_center.z}) *
                              gp::Mat4::scale({0.56f, 1.0f, 1.0f});
                    app.rhi.draw_scene_mesh(app.mesh_clogged_trough_water, u);
                }
            } else {
                float bx = 0.166f, bz = 0.155f, cz = -0.352f;
                if (slot.style == gp::UrinalStyle::StandardPorcelain && slot.porcelain_size == gp::PorcelainSizeVariant::Compact) {
                    bx = 0.114f; bz = 0.124f; cz = -0.382f;
                } else if (slot.style == gp::UrinalStyle::StandardPorcelain && slot.porcelain_size == gp::PorcelainSizeVariant::Oversized) {
                    bx = 0.220f; bz = 0.175f; cz = -0.326f;
                }
                u.model = ubase * gp::Mat4::translate({0.0f, slot_sdf.water_pit_y + 0.004f, cz}) *
                          gp::Mat4::scale({bx, 1.0f, bz});
                app.rhi.draw_scene_mesh(app.mesh_clogged_water, u);
            }
        }

        // 3c. Interactive Basin Props (transformed into urinal-local Pose2D!)
        if (slot.condition != gp::UrinalCondition::OutOfOrder) {
            if (gp::has_basin_prop(slot.basin_props, gp::BasinPropBit::UrinalCake)) {
                const float cake_x = (slot.pen_init_x >= 0.0f ? -0.055f : 0.055f);
                u.glossiness = 0.35f;
                u.model = ubase * gp::Mat4::translate({cake_x, slot_sdf.water_pit_y + 0.003f, slot_sdf.water_pit_center.z - 0.02f});
                app.rhi.draw_scene_mesh(app.mesh_prop_cake, u);
            }
            if (gp::has_basin_prop(slot.basin_props, gp::BasinPropBit::IceCubes)) {
                const float ice_rem = is_active_aim ? sn.ice_remaining : 1.0f;
                if (ice_rem > 0.02f) {
                    const float sc = 0.24f + 0.76f * ice_rem;
                    u.glossiness = 0.92f;
                    u.model = ubase * gp::Mat4::translate({0.0f, slot_sdf.water_pit_y + 0.003f, slot_sdf.water_pit_center.z}) *
                              gp::Mat4::scale({sc, sc, sc});
                    app.rhi.draw_scene_mesh(app.mesh_prop_ice, u);
                }
            }
            if (gp::has_basin_prop(slot.basin_props, gp::BasinPropBit::BallpointPen)) {
                const float px = is_active_aim ? sn.pen_x : slot.pen_init_x;
                const float pz = is_active_aim ? sn.pen_z : slot_sdf.water_pit_center.z;
                const float pyaw = is_active_aim ? sn.pen_yaw : slot.pen_init_yaw;
                const float wobble = is_active_aim
                    ? (std::sin(app.time_sec * 24.0f) * gp::clamp_val(std::fabs(sn.pen_spin_vel) * 0.022f, 0.0f, 0.16f))
                    : 0.0f;
                u.glossiness = 0.70f;
                u.model = ubase * gp::Mat4::translate({px, slot_sdf.water_pit_y + 0.014f, pz}) *
                          gp::Mat4::rotate_y(pyaw) * gp::Mat4::rotate_z(wobble);
                app.rhi.draw_scene_mesh(app.mesh_prop_pen, u);
            }
            if (gp::has_basin_prop(slot.basin_props, gp::BasinPropBit::UrinalSticker)) {
                const float sx_off = (slot.style == gp::UrinalStyle::StandardPorcelain &&
                                      slot.porcelain_size == gp::PorcelainSizeVariant::Compact)
                    ? 0.058f : 0.088f;
                u.glossiness = 0.40f;
                u.highlight_boost = is_active_aim ? sn.sticker_flash : 0.0f;
                u.model = ubase * gp::Mat4::translate({slot.sticker_side_sign * sx_off,
                                                       slot_sdf.fly_center.y + 0.11f,
                                                       slot_sdf.back_wall_z + 0.044f});
                app.rhi.draw_scene_mesh(app.mesh_prop_sticker, u);
                u.highlight_boost = 0.0f;
            }
        }

        // 3d. Fly Sticker Target, Bonus Ring, Exhaust Fan & Neighbors (all in urinal-local Pose2D!)
        if (slot.condition != gp::UrinalCondition::OutOfOrder) {
            gp::Vec3 fly_p = (i == sn.selected_urinal && sn.beat == gp::GameBeat::Aiming)
                ? app.session.fluid().fly_position()
                : slot_sdf.fly_center;
            u.glossiness = 0.35f;
            u.model = ubase * gp::Mat4::translate(fly_p);
            app.rhi.draw_scene_mesh(app.mesh_fly, u);
        }

        if (i == sn.selected_urinal &&
            (sn.acoustics.masking_phase == gp::MaskingPhase::Active ||
             sn.acoustics.masking_phase == gp::MaskingPhase::Fading)) {
            const float sc = (1.0f + 0.14f * std::sin(app.time_sec * 14.0f)) *
                             (slot_sdf.bonus_ring_radius / 0.085f);
            u.model = ubase * gp::Mat4::translate({0.0f, slot_sdf.bonus_ring_center.y + 0.008f, slot_sdf.bonus_ring_center.z}) *
                      gp::Mat4::scale({sc, 1.0f, sc});
            app.rhi.draw_scene_mesh(app.mesh_bonus_ring, u, true);
        }

        if (gp::has_anomaly(combined, gp::AnomalyBit::ReversedExhaustFan)) {
            u.model = ubase * gp::Mat4::translate({0.0f, 2.75f, -0.25f}) * gp::Mat4::rotate_y(-app.time_sec * 6.5f);
            app.rhi.draw_scene_mesh(app.mesh_fan, u);
        }

        if (slot.has_neighbor_left || slot.has_neighbor_right) {
            const float lat = (slot.has_neighbor_left ? -1.0f : 1.0f) *
                              (fp.ultra_dense_urinals ? fp.urinal_spacing : 0.96f);
            const gp::Vec3 npos = upose.to_world({lat, 0.0f, 0.12f});
            const float min_player_d = fp.ultra_dense_urinals ? 0.36f : 0.65f;
            const bool overlaps_player =
                (sn.beat == gp::GameBeat::Aiming || sn.beat == gp::GameBeat::FinalDrop) &&
                gp::distance({npos.x, 0.0f, npos.z}, {active_aim_stand.x, 0.0f, active_aim_stand.z}) < min_player_d;
            bool overlaps_other_neighbor = false;
            for (int k = 0; k < drawn_neighbor_count; ++k) {
                if (gp::distance(npos, drawn_neighbor_pos[k]) < 0.38f) {
                    overlaps_other_neighbor = true;
                    break;
                }
            }
            if (!overlaps_player && !overlaps_other_neighbor) {
                if (drawn_neighbor_count < 6) drawn_neighbor_pos[drawn_neighbor_count++] = npos;
                float head_turn = 0.0f;
                if (gp::has_anomaly(slot.local_anomalies, gp::AnomalyBit::SideEyePeeker) && sn.side_eye_active) {
                    head_turn = slot.has_neighbor_left ? -0.75f : 0.75f;
                }
                u.model = gp::Mat4::translate(npos) * gp::Mat4::rotate_y(upose.yaw + head_turn);
                if (gp::has_anomaly(slot.local_anomalies, gp::AnomalyBit::ChattyBossNeighbor)) {
                    app.rhi.draw_scene_mesh(app.mesh_neighbor_boss, u);
                } else if (gp::has_anomaly(slot.local_anomalies, gp::AnomalyBit::FirehoseNeighbor)) {
                    app.rhi.draw_scene_mesh(app.mesh_neighbor_fire, u);
                } else {
                    app.rhi.draw_scene_mesh(app.mesh_neighbor_peek, u);
                }
            }
        }
    }

    // 3e. Privacy Dividers (Normal straight panels, Broken crooked/tilted panels, or None at all!)
    u.glossiness = 0.25f;
    u.highlight_boost = 0.0f;
    for (uint8_t di = 0; di < fp.divider_count; ++di) {
        const auto& div = fp.dividers[di];
        if (div.broken) {
            // Pivot broken tilt cleanly around lower wall bracket (y = 0.68 m) matching compute_divider_world_aabb() 1:1!
            u.model = div.pose.to_mat4() *
                      gp::Mat4::translate({0.0f, 0.68f + div.drop_y, 0.0f}) *
                      gp::Mat4::rotate_z(div.tilt_z) *
                      gp::Mat4::translate({0.0f, -0.68f, 0.0f});
            app.rhi.draw_scene_mesh(app.mesh_broken_divider, u);
        } else {
            u.model = div.pose.to_mat4();
            app.rhi.draw_scene_mesh(app.mesh_privacy_divider, u);
        }
    }

    // 4. Global Exit-8 & Hardware Anomalies (100% anchored to FloorPlanSpec!)
    if (gp::has_anomaly(rnd.global_anomalies, gp::AnomalyBit::WetFreshTiles)) {
        u.model = gp::Mat4::translate(fp.wet_sign_pos) * gp::Mat4::rotate_y(0.4f);
        app.rhi.draw_scene_mesh(app.mesh_wet_sign, u);
    }
    if (gp::has_anomaly(rnd.global_anomalies, gp::AnomalyBit::WatermelonWasher)) {
        u.model = fp.sink_pose.to_mat4() * gp::Mat4::translate({0.0f, 0.0f, 0.85f});
        app.rhi.draw_scene_mesh(app.mesh_watermelon_guy, u);
    }
    if (gp::has_anomaly(rnd.global_anomalies, gp::AnomalyBit::InvertedCeilingUrinal)) {
        const float sway = sn.ceiling_urinal_spotted
            ? (0.055f * std::sin(app.time_sec * 3.8f) +
               sn.ceiling_urinal_flash * 0.15f * std::sin(app.time_sec * 18.0f))
            : 0.0f;
        const gp::Vec3 cu_pos = rnd.ceiling_urinal_pos;
        u.glossiness = 0.68f;
        u.highlight_boost = sn.ceiling_urinal_flash * 1.6f;
        // Mount flush against y=3.0m ceiling (mesh_urinal spans local y=0.45..1.50 -> hangs cleanly at y=1.97..3.02m)
        u.model = gp::Mat4::translate({cu_pos.x, cu_pos.y + 0.42f, cu_pos.z}) * gp::Mat4::rotate_z(gp::kPi + sway);
        app.rhi.draw_scene_mesh(app.mesh_urinal, u);
        u.highlight_boost = 0.0f;
        u.model = gp::Mat4::translate({cu_pos.x, 0.0f, cu_pos.z});
        app.rhi.draw_scene_mesh(app.mesh_wet_sign, u);
    }
    if (!rnd.floor_tissues.empty()) {
        u.glossiness = 0.08f;
        for (const auto& ts : rnd.floor_tissues) {
            u.model = gp::Mat4::translate({ts.x, 0.0f, ts.z}) *
                      gp::Mat4::rotate_y(ts.yaw) *
                      gp::Mat4::scale({ts.scale, ts.scale, ts.scale});
            app.rhi.draw_scene_mesh(app.mesh_floor_tissue, u);
        }
    }
    if (gp::has_anomaly(rnd.global_anomalies, gp::AnomalyBit::LaggingMirrorSelf)) {
        const float lag_bob = 0.03f * std::sin((app.time_sec - 0.6f) * 3.0f);
        u.model = fp.sink_pose.to_mat4() *
                  gp::Mat4::translate({0.0f, 1.05f + lag_bob, 0.06f}) *
                  gp::Mat4::scale({0.72f, 0.58f, 0.06f});
        app.rhi.draw_scene_mesh(app.mesh_neighbor_boss, u);
    }
    if (app.session.save_data().last_wipeout_ghost.valid) {
        const auto& g = app.session.save_data().last_wipeout_ghost;
        if (fp.is_point_walkable(g.x, g.z, 0.10f, 0.0f)) {
            u.model = gp::Mat4::translate({g.x, 0.02f, g.z}) * gp::Mat4::scale({1.6f, 0.2f, 1.6f});
            app.rhi.draw_scene_mesh(app.mesh_bonus_ring, u, true);
        }
    }

    // 5. Glossy Cartoon Wet Splats (transformed by selected urinal Pose2D!)
    const gp::DrinkDef eff_d = app.session.effective_drink();
    const gp::Vec4 drink_col = eff_d.stream_color_rgba;
    const gp::Vec4 skin_col = gp::stream_skin_color(app.equipped_skin, app.time_sec);
    const gp::Vec4 tint = (app.session.current_drink().id == "tap_water" && !sn.ext_has_tint_override) ? skin_col : drink_col;
    float style_glow = 0.0f;
    if (sn.style_rank == gp::StyleRank::SSS) style_glow = 0.85f;
    else if (sn.style_rank == gp::StyleRank::S) style_glow = 0.35f;

    const bool show_splats =
        sn.beat == gp::GameBeat::Aiming || sn.beat == gp::GameBeat::FinalDrop ||
        sn.beat == gp::GameBeat::ExitFaucet || sn.beat == gp::GameBeat::ExitStealthWash ||
        sn.beat == gp::GameBeat::ExitDoor || sn.beat == gp::GameBeat::CringeEnding ||
        sn.beat == gp::GameBeat::ExhibitionSummary || sn.post_aim_phase;
    if (sn.wet_pants && (sn.beat == gp::GameBeat::Lobby || sn.beat == gp::GameBeat::CringeEnding)) {
        app.splat_builder.build_lobby_puddle(sn.wet_pants_puddle_pos, sn.player_pos, tint);
        if (!app.splat_builder.indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_splats, app.splat_builder.vertices(), app.splat_builder.indices());
            u.model = gp::Mat4::identity();
            app.rhi.draw_splat_mesh(app.mesh_splats, u);
        }
    } else if (show_splats) {
        app.splat_builder.build(app.session.fluid().splats(), tint);
        if (!app.splat_builder.indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_splats, app.splat_builder.vertices(), app.splat_builder.indices());
            u.model = app.session.urinal_pose(sn.selected_urinal).to_mat4();
            app.rhi.draw_splat_mesh(app.mesh_splats, u);
        }
    }

    // 5a. Placed Dry & Wet Tissues stuck onto restroom surfaces (swing WITH any rotated hinged door!)
    if (sn.placed_tissue_count > 0u) {
        app.placed_tissue_builder.build(
            app.session.placed_tissues(),
            fp,
            app.lobby_door_angle_smooth + jam_rattle,
            app.stall_door_angle_smooth);
        u.model = gp::Mat4::identity();
        if (!app.placed_tissue_builder.dry_indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_placed_tissues_dry,
                                        app.placed_tissue_builder.dry_vertices(),
                                        app.placed_tissue_builder.dry_indices());
            const gp::Vec3 saved_amb = u.ambient_color;
            const gp::Vec3 saved_lcol = u.light_color;
            u.ambient_color = {0.78f, 0.80f, 0.78f};
            u.light_color = {0.96f, 0.97f, 0.95f};
            u.glossiness = 0.03f;
            u.highlight_boost = 0.0f;
            app.rhi.draw_scene_mesh(app.mesh_placed_tissues_dry, u);
            u.ambient_color = saved_amb;
            u.light_color = saved_lcol;
        }
        if (!app.placed_tissue_builder.wet_indices().empty()) {
            app.rhi.update_dynamic_mesh(app.mesh_placed_tissues_wet,
                                        app.placed_tissue_builder.wet_vertices(),
                                        app.placed_tissue_builder.wet_indices());
            app.rhi.draw_wet_tissue_mesh(app.mesh_placed_tissues_wet, u);
        }
    }

    // 5b. Golden Parabola Fluid Ribbons (Aiming, transformed by selected urinal Pose2D!) OR Animated Sink Faucet Stream
    if (sn.beat == gp::GameBeat::Aiming) {
        const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
        u.model = upose.to_mat4();

        app.ribbon_primary.build(
            app.session.fluid().primary_chain(), {1.0f, 1.0f, 1.0f, 1.0f}, app.time_sec, sn.tau_remaining);
        app.rhi.update_dynamic_mesh(app.mesh_stream_primary, app.ribbon_primary.vertices(), app.ribbon_primary.indices());
        app.rhi.draw_fluid_mesh(app.mesh_stream_primary, u, tint, sn.bullet_time_active, style_glow);

        if (app.session.fluid().secondary_chain().active_count >= 2u) {
            app.ribbon_secondary.build(
                app.session.fluid().secondary_chain(), {1.0f, 1.0f, 1.0f, 1.0f}, app.time_sec, sn.tau_remaining);
            app.rhi.update_dynamic_mesh(app.mesh_stream_secondary, app.ribbon_secondary.vertices(), app.ribbon_secondary.indices());
            app.rhi.draw_fluid_mesh(app.mesh_stream_secondary, u, tint, sn.bullet_time_active, style_glow);
        }

        // Emit fluid impact particles in world space via upose!
        app.particle_emit_accum += dt;
        if (app.particle_emit_accum >= 0.022f) {
            app.particle_emit_accum = 0.0f;
            const bool brimmed_clog = (sn.active_urinal_condition == gp::UrinalCondition::CloggedOverflow &&
                                       sn.clogged_water_level >= 0.40f);
            const auto& p_imp = app.session.fluid().primary_chain().impact;
            if (p_imp.hit) {
                const gp::Vec3 wpos = upose.to_world(p_imp.point);
                const gp::Vec3 wnorm = upose.dir_to_world(p_imp.normal);
                if (brimmed_clog && (p_imp.zone == gp::HitZone::WaterPit || p_imp.zone == gp::HitZone::BonusRing)) {
                    app.particles.emit_clogged_splash(wpos, wnorm, sn.clogged_water_level, tint);
                } else {
                    app.particles.emit_impact(wpos, wnorm, p_imp.zone, tint);
                }
            }
            const auto& s_imp = app.session.fluid().secondary_chain().impact;
            if (s_imp.hit) {
                const gp::Vec3 wpos = upose.to_world(s_imp.point);
                const gp::Vec3 wnorm = upose.dir_to_world(s_imp.normal);
                if (brimmed_clog && (s_imp.zone == gp::HitZone::WaterPit || s_imp.zone == gp::HitZone::BonusRing)) {
                    app.particles.emit_clogged_splash(wpos, wnorm, sn.clogged_water_level, tint);
                } else {
                    app.particles.emit_impact(wpos, wnorm, s_imp.zone, tint);
                }
            }
        }
    } else if (sn.beat == gp::GameBeat::ExitFaucet || sn.beat == gp::GameBeat::ExitStealthWash ||
               (sn.beat == gp::GameBeat::Lobby && sn.sink_wetting_flash > 0.02f)) {
        const float surge = gp::clamp_val(
            std::fmax(app.faucet_flow_timer / 0.28f, sn.sink_wetting_flash / 0.35f), 0.0f, 1.0f);
        const float sensor_trickle = (sn.beat == gp::GameBeat::ExitFaucet)
            ? (0.48f + 0.25f * std::sin(app.time_sec * 5.2f))
            : ((sn.beat == gp::GameBeat::ExitStealthWash && !sn.stealth_passerby_looking) ? 0.35f : 0.0f);
        const float flow_strength = std::fmax(surge, sensor_trickle);
        if (flow_strength > 0.05f) {
            const gp::StreamChain faucet_chain = gp::app::build_faucet_stream_chain(app.time_sec, flow_strength, fp.sink_pose);
            const gp::Vec4 tap_tint{0.70f, 0.92f, 1.0f, 0.90f};
            app.ribbon_primary.build(faucet_chain, {1.0f, 1.0f, 1.0f, 1.0f}, app.time_sec, 1.0f);
            app.rhi.update_dynamic_mesh(app.mesh_stream_primary, app.ribbon_primary.vertices(), app.ribbon_primary.indices());
            u.model = gp::Mat4::identity();
            app.rhi.draw_fluid_mesh(app.mesh_stream_primary, u, tap_tint, false, 0.0f);

            app.particle_emit_accum += dt;
            if (app.particle_emit_accum >= 0.032f) {
                app.particle_emit_accum = 0.0f;
                const gp::Vec3 splash_pos = fp.sink_pose.to_world({0.0f, 0.910f, 0.335f});
                app.particles.emit_impact(splash_pos, {0.0f, 1.0f, 0.0f}, gp::HitZone::WaterPit, tap_tint);
                app.particles.emit_impact(splash_pos, {0.0f, 1.0f, 0.0f}, gp::HitZone::SilentSide, tap_tint);
            }
        }
    }

    // 5c. First-Person 3D Held Dry/Wet Tissue in Lower-Right View Space!
    if (sn.beat == gp::GameBeat::Lobby && sn.held_tissue != gp::HeldTissueState::None) {
        const float bob = std::sin(app.time_sec * 3.8f) * 0.007f;
        const gp::Vec3 hand_pos = app.cam_eye_smooth +
                                  cam_fwd * 0.42f +
                                  cam_right * 0.21f -
                                  cam_up * (0.16f + bob);
        // Orient held tissue directly facing the player camera using orthonormal basis
        gp::Mat4 hand_m = gp::Mat4::identity();
        hand_m.m[0] = cam_right.x; hand_m.m[1] = cam_right.y; hand_m.m[2] = cam_right.z;
        hand_m.m[4] = cam_up.x;    hand_m.m[5] = cam_up.y;    hand_m.m[6] = cam_up.z;
        hand_m.m[8] = -cam_fwd.x;  hand_m.m[9] = -cam_fwd.y;  hand_m.m[10] = -cam_fwd.z;
        hand_m.m[12] = hand_pos.x; hand_m.m[13] = hand_pos.y; hand_m.m[14] = hand_pos.z;
        u.model = hand_m;
        u.glossiness = (sn.held_tissue == gp::HeldTissueState::Wet) ? 0.85f : 0.05f;
        u.highlight_boost = 0.0f;
        app.rhi.draw_scene_mesh(
            (sn.held_tissue == gp::HeldTissueState::Wet) ? app.mesh_held_tissue_wet : app.mesh_held_tissue_dry, u);
        u.model = gp::Mat4::identity();
    }

    app.particles.update_and_build(dt, cam_right, cam_up, cam_fwd);
    if (!app.particles.indices().empty()) {
        app.rhi.update_dynamic_mesh(app.mesh_particles, app.particles.vertices(), app.particles.indices());
        u.model = gp::Mat4::identity();
        app.rhi.draw_particle_mesh(app.mesh_particles, u);
    }

    // Resolve probabilistic conditional FBO post-processing pass strictly BEFORE 2D HUD & UI typography!
    if (use_post_fbo) {
        app.rhi.present_scene_post_pass(w, h, sn.npr_2d_mix, sn.anomaly_zone_prox, app.time_sec, sn.dawn_mix);
    }

    // 6. Minimalist 2D Geometric HUD (DPI-scaled Reticle, dB Arc, Gauges, Golden Flash, 9:16 Safe-Frame)
    app.hud.build_and_draw(
        app.rhi, sn, w, h, app.portrait_preview, app.time_sec, app.perfect_flash,
        app.last_dpi_scale, app.hud_top_inset_css);

    // 7. Flagship Desktop In-Viewport Typography, Menus, Exhibition Card, Cringe & Dev Console UI
#if !defined(__EMSCRIPTEN__)
    const gp::app::DesktopDevConsoleView dc_view{app.dev_console_open, app.dev_console_input, app.dev_console_log};
    const auto ui_actions = app.desktop_ui.render(
        app.rhi, app.session, app.loc, app.ui_ptr, w, h, app.fullscreen, app.time_sec, &dc_view);
    process_desktop_ui_actions(app, ui_actions);
#endif

#if GP_HAS_IMGUI
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (ImGui::Begin("GP-Engine Dev Physics Tuner")) {
        auto& ft = app.session.fluid_mut().tuning();
        ImGui::SliderFloat("P_max (m/s)", &ft.p_max, 2.0f, 6.0f);
        ImGui::SliderFloat("k1_ramp", &ft.k1_ramp, 8.0f, 80.0f);
        ImGui::SliderFloat("Gravity", &ft.gravity, 5.0f, 15.0f);
        ImGui::SliderFloat("Fan Wind Amp", &ft.fan_wind_amp, 0.0f, 6.0f);
        ImGui::SliderFloat("Split Angle", &ft.split_base_angle, 0.04f, 0.30f);
        ImGui::Checkbox("Portrait 9:16 Safe Frame (F9)", &app.portrait_preview);
        ImGui::Separator();
        ImGui::Text("Beat: %d | tau: %.3f | dB raw/pen: %.1f / %.1f",
                    static_cast<int>(sn.beat), sn.tau_remaining, sn.acoustics.raw_db, sn.acoustics.penalized_db);
        ImGui::Text("Score: %lld | Style: %s (%.1f)",
                    static_cast<long long>(sn.score), gp::style_rank_label(sn.style_rank), sn.style_gauge);
    }
    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#endif

    app.rhi.end_frame();
    SDL_GL_SwapWindow(app.window);
}

void tick_one_frame(void* arg) {
    auto& app = *static_cast<AppState*>(arg);
    const uint64_t now = SDL_GetTicksNS();
    const float raw_dt = (app.last_ticks_ns == 0u)
        ? (1.0f / 60.0f)
        : gp::clamp_val(static_cast<float>(now - app.last_ticks_ns) * 1e-9f, 0.0001f, 0.1f);
    app.last_ticks_ns = now;
    app.time_sec += raw_dt;

    if (app.studio_mode) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                app.running = false;
            }
#if !defined(__EMSCRIPTEN__)
            else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                if ((ev.motion.state & SDL_BUTTON_LMASK) != 0) {
                    const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
                    if (shift) app.studio.camera().pan(ev.motion.xrel, ev.motion.yrel);
                    else       app.studio.camera().orbit(ev.motion.xrel, ev.motion.yrel);
                } else if ((ev.motion.state & (SDL_BUTTON_RMASK | SDL_BUTTON_MMASK)) != 0) {
                    app.studio.camera().pan(ev.motion.xrel, ev.motion.yrel);
                }
            } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                app.studio.camera().zoom(-ev.wheel.y);
            }
#endif
        }
        int w = app.studio_vp_w;
        int h = app.studio_vp_h;
        if (w <= 0 || h <= 0) {
            SDL_GetWindowSizeInPixels(app.window, &w, &h);
        }
        app.studio.render(
            app.rhi, app.tex_bunny_face, app.tex_bunny_face_sdf, app.tex_uncle_face,
            w, h, app.time_sec, app.tex_studio_alt_face, app.tex_studio_face2,
            app.tex_succubus_face, app.tex_nextgen_face, app.tex_nextgen_alt_face,
            app.tex_succubus_classic_face, app.tex_shiden_face, app.tex_shiden_classic_face,
            app.tex_sin_ghost_faces, app.tex_sin_ghost_classic_faces);
        SDL_GL_SwapWindow(app.window);
#if defined(__EMSCRIPTEN__)
        if (!app.running) emscripten_cancel_main_loop();
#endif
        return;
    }

    if (app.perfect_flash > 0.0f) {
        app.perfect_flash = std::fmax(0.0f, app.perfect_flash - raw_dt * 2.6f);
    }
    if (app.faucet_flow_timer > 0.0f) {
        app.faucet_flow_timer = std::fmax(0.0f, app.faucet_flow_timer - raw_dt);
    }
    if (app.web_modal_esc_debounce > 0.0f) {
        app.web_modal_esc_debounce = std::fmax(0.0f, app.web_modal_esc_debounce - raw_dt);
    }
    if (app.recent_touch_suppress_mouse_sec > 0.0f) {
        app.recent_touch_suppress_mouse_sec = std::fmax(0.0f, app.recent_touch_suppress_mouse_sec - raw_dt);
    }

    poll_events(app);

    // 50ms crisp hitstop freeze on Perfect Final Drop!
    float sim_dt = raw_dt;
    if (app.hitstop_timer > 0.0f) {
        app.hitstop_timer = std::fmax(0.0f, app.hitstop_timer - raw_dt);
        sim_dt = 0.0f;
    }

    if (app.door_opened) {
        const auto cues = app.session.update(sim_dt, app.frame_input);
        const auto& sn = app.session.snapshot();
        app.audio.sync_from_session(sn, cues);
        trigger_gamepad_haptics(app, sn, cues, raw_dt);

        if (cues.faucet_burst) {
            app.faucet_flow_timer = 0.78f;
        }
        if (cues.ceiling_anomaly_discovered) {
            app.desktop_ui.trigger_rank_bounce();
            const gp::Vec3 cp = app.session.current_round().ceiling_urinal_pos;
            app.particles.emit_impact({cp.x, cp.y - 0.53f, cp.z}, {0.0f, -1.0f, 0.0f},
                                      gp::HitZone::WaterPit, {0.72f, 0.92f, 1.0f, 0.90f});
        }
        if (cues.prop_pen_clack && sn.beat == gp::GameBeat::Aiming) {
            const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
            const float wy = app.session.fluid().urinal_sdf().water_pit_y;
            app.particles.emit_impact(upose.to_world({sn.pen_x, wy + 0.02f, sn.pen_z}),
                                      {0.0f, 1.0f, 0.0f}, gp::HitZone::BonusRing, {0.42f, 0.72f, 1.0f, 0.92f});
        }
        if (cues.ice_hiss && sn.beat == gp::GameBeat::Aiming) {
            const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
            const auto& sdf = app.session.fluid().urinal_sdf();
            app.particles.emit_impact(upose.to_world({0.0f, sdf.water_pit_y + 0.02f, sdf.water_pit_center.z}),
                                      {0.0f, 1.0f, 0.0f}, gp::HitZone::SilentSide, {0.82f, 0.96f, 1.0f, 0.85f});
        }
        if (cues.final_drop_shake) {
            const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
            const gp::Vec4 dcol = app.session.current_drink().stream_color_rgba;
            const gp::Vec4 scol = gp::stream_skin_color(app.equipped_skin, app.time_sec);
            const gp::Vec4 tt = (app.session.current_drink().id == "tap_water") ? scol : dcol;
            app.particles.emit_final_drop_burst(
                upose.to_world({sn.lateral_slip_x, 0.96f, 0.08f + sn.stance_z_offset}), tt);
        }
        if (cues.gesture_hit_perfect || cues.gesture_hit_great) {
            const gp::Pose2D upose = app.session.urinal_pose(sn.selected_urinal);
            const auto& p_imp = app.session.fluid().primary_chain().impact;
            const gp::Vec3 sp = p_imp.hit ? upose.to_world(p_imp.point) : upose.to_world({0.0f, 0.78f, -0.35f});
            app.particles.emit_gesture_sparks(sp, cues.gesture_hit_perfect);
            if (cues.gesture_hit_perfect) app.desktop_ui.trigger_rank_bounce();
        }
        if (cues.final_drop_perfect_ding) {
            app.hitstop_timer = 0.050f;
            app.perfect_flash = 1.0f;
            app.desktop_ui.push_combo_popup(std::string(app.loc.get("style.perfect_drop")), {1.0f, 0.90f, 0.30f, 1.0f});
            app.desktop_ui.trigger_rank_bounce();
        }
        app.desktop_ui.tick_animations(raw_dt, app.session, app.loc);

        // Authoritative Pointer Lock lifecycle across beats (unconditional release on ANY modal/summary/cringe/pause!)
        if (is_modal_or_pause_beat(sn.beat)) {
            if (app.prev_beat != sn.beat || is_pointer_locked_authoritative(app) ||
                app.pointer_locked || !SDL_CursorVisible()) {
                set_pointer_lock(app, false);
            }
        } else if (sn.beat == gp::GameBeat::Aiming && app.prev_beat != gp::GameBeat::Aiming && !app.touch_mode) {
            set_pointer_lock(app, true);
        }

        if ((sn.beat == gp::GameBeat::ExhibitionSummary || sn.beat == gp::GameBeat::CringeEnding ||
             sn.beat == gp::GameBeat::WeddingEnding) &&
            app.prev_beat != sn.beat) {
            gp::app::save_progress_platform(app.session.save_data());
        }
        if (sn.beat == gp::GameBeat::Lobby && is_station_camera_beat(app.prev_beat)) {
            app.station_return_timer = 0.28f;
        }
        app.prev_beat = sn.beat;
    }

    int win_w = 1280, win_h = 720, w = 1280, h = 720;
    SDL_GetWindowSize(app.window, &win_w, &win_h);
    SDL_GetWindowSizeInPixels(app.window, &w, &h);
    float dpi_scale = (win_w > 0) ? (static_cast<float>(w) / static_cast<float>(win_w)) : 1.0f;
#if defined(__EMSCRIPTEN__)
    const float css_w = static_cast<float>(EM_ASM_DOUBLE({
        var c = document.getElementById('canvas');
        return (c && c.clientWidth > 0) ? c.clientWidth : (window.innerWidth || 1280);
    }));
    if (css_w > 1.0f) {
        dpi_scale = static_cast<float>(w) / css_w;
    }
#endif
    app.last_dpi_scale = gp::clamp_val(dpi_scale, 0.75f, 4.0f);
    render_scene(app, w, h, raw_dt);
    app.mouse_filter.end_frame();

#if defined(__EMSCRIPTEN__)
    if (!app.running) emscripten_cancel_main_loop();
#endif
}

} // namespace

// =============================================================================
// Emscripten C ABI Bridge for web/index.html (Full Desktop Feature Parity!)
// =============================================================================
#if defined(__EMSCRIPTEN__)
extern "C" {

EMSCRIPTEN_KEEPALIVE int gp_web_is_ready() {
    return (g_app && g_app->ready) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_trigger_door_open() {
    if (!g_app) return;
    g_app->door_opened = true;
    g_app->audio.resume_from_user_gesture();
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_url_params(const char* query) {
    if (!g_app || !query) return;
    const auto params = gp::parse_share_query(query);
    if (params.has_seed || params.is_daily) {
        g_app->session.apply_share_link(params);
    }
}

EMSCRIPTEN_KEEPALIVE void gp_web_on_pointer_lock_changed(int locked) {
    if (!g_app) return;
    const bool is_locked = (locked != 0);
    const auto cur_beat = g_app->session.snapshot().beat;
    if (is_locked) {
        if (is_modal_or_pause_beat(cur_beat) || g_app->touch_mode) {
            set_pointer_lock(*g_app, false);
        } else {
            g_app->web_pointer_locked = true;
            if (g_app->window && !SDL_GetWindowRelativeMouseMode(g_app->window)) {
                SDL_SetWindowRelativeMouseMode(g_app->window, true);
            }
            g_app->pointer_locked = true;
            g_app->mouse_filter.on_lock_transition(true, false);
        }
        return;
    }

    g_app->web_pointer_locked = false;
    g_app->pointer_locked = false;
    g_app->mouse_filter.on_lock_transition(false, false);
    if (g_app->window && SDL_GetWindowRelativeMouseMode(g_app->window)) {
        SDL_SetWindowRelativeMouseMode(g_app->window, false);
    }
    SDL_ShowCursor();
    if (cur_beat == gp::GameBeat::Aiming || cur_beat == gp::GameBeat::FinalDrop) {
        gp::SemanticInputFrame f{};
        f.pointer_lock_lost = true;
        (void)g_app->session.update(0.0f, f);
    }
}

EMSCRIPTEN_KEEPALIVE void gp_web_on_pointer_lock_lost() {
    gp_web_on_pointer_lock_changed(0);
}

EMSCRIPTEN_KEEPALIVE void gp_web_resume_from_pause() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.resume_from_pause();
}

EMSCRIPTEN_KEEPALIVE void gp_web_open_pause() {
    if (!g_app) return;
    g_app->session.open_pause_menu();
    if (is_modal_or_pause_beat(g_app->session.snapshot().beat)) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_close_modal() {
    if (!g_app) return;
    g_app->session.close_active_modal();
    g_app->web_modal_esc_debounce = 0.25f;
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_touch_mode(int enabled) {
    if (!g_app) return;
    g_app->touch_mode = (enabled != 0);
    if (g_app->touch_mode) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_touch_move(float strafe, float forward) {
    if (!g_app) return;
    g_app->touch_mode = true;
    g_app->touch_move_strafe = std::isfinite(strafe) ? gp::clamp_val(strafe, -1.0f, 1.0f) : 0.0f;
    g_app->touch_move_forward = std::isfinite(forward) ? gp::clamp_val(forward, -1.0f, 1.0f) : 0.0f;
}

EMSCRIPTEN_KEEPALIVE void gp_web_add_touch_look(float dx, float dy) {
    if (!g_app) return;
    g_app->touch_mode = true;
    if (std::isfinite(dx) && std::fabs(dx) < 300.0f) g_app->touch_look_dx += dx;
    if (std::isfinite(dy) && std::fabs(dy) < 300.0f) g_app->touch_look_dy += dy;
}

EMSCRIPTEN_KEEPALIVE void gp_web_trigger_interact() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    g_app->touch_interact_queued = true;
}

EMSCRIPTEN_KEEPALIVE void gp_web_toggle_crouch() {
    if (!g_app) return;
    if (g_app->session.snapshot().beat != gp::GameBeat::Lobby) {
        g_app->touch_crouch_toggled = false;
        return;
    }
    g_app->touch_crouch_toggled = !g_app->touch_crouch_toggled;
}

EMSCRIPTEN_KEEPALIVE void gp_web_toggle_portrait() {
    if (!g_app) return;
    g_app->portrait_preview = !g_app->portrait_preview;
}

EMSCRIPTEN_KEEPALIVE void gp_web_request_rush() {
    if (!g_app) return;
    if (g_app->session.snapshot().beat != gp::GameBeat::Lobby &&
        g_app->session.snapshot().beat != gp::GameBeat::Approach) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.trigger_approach_urinal(g_app->session.current_round().safe_urinal_index, true);
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_vending() {
    if (!g_app) return;
    g_app->session.toggle_vending_machine();
    if (is_modal_or_pause_beat(g_app->session.snapshot().beat)) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_mirror() {
    if (!g_app) return;
    g_app->session.toggle_mirror_settings();
    if (is_modal_or_pause_beat(g_app->session.snapshot().beat)) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_board() {
    if (!g_app) return;
    g_app->session.toggle_hygiene_board();
    if (is_modal_or_pause_beat(g_app->session.snapshot().beat)) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_door() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.interact_lobby_door();
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_sink() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.interact_sink();
    if (is_modal_or_pause_beat(g_app->session.snapshot().beat)) set_pointer_lock(*g_app, false);
}

EMSCRIPTEN_KEEPALIVE void gp_web_grab_tissue() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.interact_tissue_dispenser();
}

EMSCRIPTEN_KEEPALIVE void gp_web_stick_tissue() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.try_stick_held_tissue_along_view();
}

EMSCRIPTEN_KEEPALIVE void gp_web_interact_stall(int idx) {
    if (!g_app || idx < 0) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.interact_stall_door(static_cast<uint8_t>(idx));
}

EMSCRIPTEN_KEEPALIVE void gp_web_click_piano_key(int key_idx) {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.strike_piano_key(key_idx);
}

EMSCRIPTEN_KEEPALIVE void gp_web_open_piano_rhythm() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    if (g_app->session.open_piano_rhythm()) {
        set_pointer_lock(*g_app, false);
    }
}

EMSCRIPTEN_KEEPALIVE void gp_web_piano_lane_hit(int lane) {
    if (!g_app || lane < 0 || lane >= 4) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.trigger_piano_lane(static_cast<uint8_t>(lane));
}

EMSCRIPTEN_KEEPALIVE void gp_web_piano_select_song(int song_idx) {
    if (!g_app || song_idx < 0 || song_idx >= 3) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.select_piano_song(static_cast<uint8_t>(song_idx));
}

EMSCRIPTEN_KEEPALIVE void gp_web_force_floor_plan(int plan_kind, int seed) {
    if (!g_app) return;
    const uint64_t s = (seed > 0) ? static_cast<uint64_t>(seed) : g_app->session.snapshot().seed;
    g_app->particles.reset();
    g_app->cam_initialized = false;
    g_app->session.start_new_run(s, 1u, false, gp::kCurrentRuleVersion, plan_kind);
    apply_active_theme(*g_app);
}

EMSCRIPTEN_KEEPALIVE void gp_web_debug_enable_auntie() {
    if (!g_app) return;
    g_app->session.debug_enable_auntie();
}

EMSCRIPTEN_KEEPALIVE void gp_web_talk_auntie() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.interact_cleaning_auntie();
}

EMSCRIPTEN_KEEPALIVE void gp_web_reply_auntie() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    (void)g_app->session.reply_to_cleaning_auntie();
}

EMSCRIPTEN_KEEPALIVE void gp_web_debug_move_door_frame(float lx, float lz, float yaw_off, float pitch) {
    if (!g_app) return;
    g_app->cam_initialized = false;
    g_app->lobby_door_angle_smooth = 1.68f;
    g_app->session.debug_move_in_door_frame(lx, lz, yaw_off, pitch, true);
}

EMSCRIPTEN_KEEPALIVE int gp_web_collect_exterior_pickup(int idx) {
    if (!g_app || idx < 0) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.collect_exterior_pickup(static_cast<uint8_t>(idx)) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_talk_bunny_girl() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_bunny_girl() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_reply_bunny_girl() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.reply_to_bunny_girl() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_hud_top_inset(float css_bottom_px) {
    if (!g_app) return;
    if (std::isfinite(css_bottom_px)) {
        g_app->hud_top_inset_css = gp::clamp_val(css_bottom_px, 24.0f, 220.0f);
    }
}

EMSCRIPTEN_KEEPALIVE void gp_web_force_venue_edition(int ed) {
    if (!g_app) return;
    g_app->session.set_forced_venue_edition(ed);
    g_app->session.select_theme(g_app->session.theme_preference());
    apply_active_theme(*g_app);
}

EMSCRIPTEN_KEEPALIVE void gp_web_debug_move_door_frame_3d(float lx, float ly, float lz, float yaw_from_door_outward, float pitch) {
    if (!g_app) return;
    g_app->session.debug_move_in_door_frame(lx, lz, yaw_from_door_outward, pitch, true, ly);
    g_app->cam_initialized = false;
}

EMSCRIPTEN_KEEPALIVE void gp_web_force_bunny_config(int variant, int ear_pose, int face_style) {
    if (!g_app) return;
    gp::BunnyServerVariant v = gp::BunnyServerVariant::ClassicDeadpan;
    if (variant == 1)      v = gp::BunnyServerVariant::AnimeStraightDrop;
    else if (variant == 2) v = gp::BunnyServerVariant::AnimeHighScoop;
    else if (variant == 3) v = gp::BunnyServerVariant::RetroV0110;
    else if (variant == 4) v = gp::BunnyServerVariant::GreasyUncle;
    const auto p = (ear_pose == 1) ? gp::BunnyEarPose::Drooped : gp::BunnyEarPose::Upright;
    const auto f = (face_style == 1) ? gp::BunnyFaceStyle::LegacyClassic : gp::BunnyFaceStyle::ProceduralAnime;
    g_app->session.debug_set_bunny_variant(v, p, f);
}

EMSCRIPTEN_KEEPALIVE void gp_web_force_school_config(int mood, int chalkboard, int motto, int keeper, int has_dean, int dean_at_window, int has_classmate) {
    if (!g_app) return;
    const auto m = (mood == 1) ? gp::SchoolTimeMood::RainyRecess
                 : ((mood == 2) ? gp::SchoolTimeMood::EveningDusk : gp::SchoolTimeMood::SunlitAfternoon);
    const auto cb = static_cast<gp::SchoolChalkboardKind>(gp::clamp_val(chalkboard, 0, 3));
    const auto kp = (keeper == 1) ? gp::SchoolKeeperVariant::GrumpyUncle : gp::SchoolKeeperVariant::WarmAuntie;
    g_app->session.debug_set_school_config(m, cb, static_cast<uint8_t>(motto % 3), kp,
                                           has_dean != 0, dean_at_window != 0, has_classmate != 0);
    apply_active_theme(*g_app);
}

EMSCRIPTEN_KEEPALIVE int gp_web_talk_school_npc(int role) {
    if (!g_app || role < 0 || role > 2) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_school_npc(static_cast<gp::SchoolNpcRole>(role)) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_reply_school_npc() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.reply_to_school_npc() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_interact_school_locker(int idx) {
    if (!g_app || idx < 0 || idx >= static_cast<int>(gp::ExteriorVenueSpec::kSchoolLockerCount)) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_school_locker(static_cast<uint8_t>(idx)) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_interact_hand_dryer() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_hand_dryer() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_talk_coser(int slot_idx) {
    if (!g_app || slot_idx < 0 || slot_idx >= static_cast<int>(gp::ExteriorVenueSpec::kMaxCoserSlots)) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_comic_con_coser(static_cast<uint8_t>(slot_idx)) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_reply_coser() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.reply_to_comic_con_coser() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_toggle_vehicle() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.toggle_vehicle() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int gp_web_reset_vehicle() {
    if (!g_app) return 0;
    return g_app->session.reset_vehicle_upright() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_anomaly_level(float lvl) {
    if (!g_app) return;
    g_app->session.set_debug_anomaly_level(lvl);
}

EMSCRIPTEN_KEEPALIVE int gp_web_discover_urban_clue(int idx) {
    if (!g_app || idx < 0 || idx >= static_cast<int>(gp::kUrbanClueCount)) return 0;
    g_app->audio.resume_from_user_gesture();
    const bool ok = g_app->session.discover_urban_clue_by_index(static_cast<uint8_t>(idx));
    gp::app::save_progress_platform(g_app->session.save_data());
    return ok ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_trigger_dawn_ascension() {
    if (!g_app) return;
    g_app->audio.resume_from_user_gesture();
    g_app->session.trigger_dawn_ascension();
}

EMSCRIPTEN_KEEPALIVE int gp_web_talk_succubus() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.interact_succubus_guide() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_console_open(int open) {
    if (!g_app) return;
    g_app->dev_console_open = (open != 0);
    if (g_app->dev_console_open) {
        set_pointer_lock(*g_app, false);
    }
}

EMSCRIPTEN_KEEPALIVE const char* gp_web_exec_dev_command(const char* cmd) {
    if (!g_app || !cmd) return "{\"ok\":false,\"output\":\"Engine not ready\"}";
    g_app->audio.resume_from_user_gesture();
    const auto res = gp::execute_dev_command(g_app->session, cmd);
    if (res.theme_changed) {
        g_app->particles.reset();
        g_app->cam_initialized = false;
        apply_active_theme(*g_app);
    }
    gp::app::save_progress_platform(g_app->session.save_data());
    nlohmann::json j = {
        {"ok", res.ok},
        {"output", res.output},
        {"clear_log", res.clear_log},
        {"open_character_studio", res.open_character_studio},
        {"theme_changed", res.theme_changed},
        {"anomaly_level", g_app->session.snapshot().anomaly_level},
        {"npr_2d_mix", g_app->session.snapshot().npr_2d_mix},
        {"npr_2d_override", static_cast<int>(g_app->session.snapshot().npr_2d_override)},
        {"anomaly_stage", g_app->session.snapshot().anomaly_stage},
        {"anomaly_override", g_app->session.is_debug_anomaly_overridden()},
        {"urban_clues_found", g_app->session.snapshot().urban_clues_found_count},
        {"theme_id", g_app->session.current_theme().id}
    };
    g_app->cached_dev_cmd_json = j.dump();
    return g_app->cached_dev_cmd_json.c_str();
}

EMSCRIPTEN_KEEPALIVE int gp_web_reply_succubus() {
    if (!g_app) return 0;
    g_app->audio.resume_from_user_gesture();
    return g_app->session.reply_to_succubus_guide() ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void gp_web_force_bunny_variant(int variant, int ear_pose) {
    gp_web_force_bunny_config(variant, ear_pose, 0);
}

EMSCRIPTEN_KEEPALIVE void gp_web_restart_round() {
    if (!g_app) return;
    g_app->particles.reset();
    g_app->cam_initialized = false;
    g_app->touch_crouch_toggled = false;
    g_app->touch_move_strafe = 0.0f;
    g_app->touch_move_forward = 0.0f;
    set_pointer_lock(*g_app, false);
    g_app->session.restart_round();
    apply_active_theme(*g_app);
}

EMSCRIPTEN_KEEPALIVE void gp_web_select_drink(const char* drink_id) {
    if (!g_app || !drink_id) return;
    g_app->session.select_drink(drink_id);
    gp::app::save_progress_platform(g_app->session.save_data());
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_audio_volumes(float master, float bgm, float sfx) {
    if (!g_app) return;
    auto& st = g_app->session.save_data_mut().settings;
    st.master_volume = gp::clamp_val(master, 0.0f, 1.0f);
    st.bgm_volume = gp::clamp_val(bgm, 0.0f, 1.0f);
    st.sfx_volume = gp::clamp_val(sfx, 0.0f, 1.0f);
    apply_audio_settings(*g_app);
    gp::app::save_progress_platform(g_app->session.save_data());
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_mouse_sensitivity(float sens) {
    if (!g_app) return;
    g_app->session.save_data_mut().settings.mouse_sensitivity = gp::clamp_val(sens, 0.25f, 2.50f);
    gp::app::save_progress_platform(g_app->session.save_data());
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_stream_skin(const char* skin_id) {
    if (!g_app || !skin_id) return;
    g_app->equipped_skin = skin_from_id(skin_id);
    g_app->session.save_data_mut().settings.equipped_skin_id = skin_id;
    gp::app::save_progress_platform(g_app->session.save_data());
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_theme(const char* theme_id) {
    if (!g_app || !theme_id) return;
    g_app->session.select_theme(theme_id);
    apply_active_theme(*g_app);
    gp::app::save_progress_platform(g_app->session.save_data());
}

EMSCRIPTEN_KEEPALIVE void gp_web_start_daily_toilet() {
    if (!g_app) return;
    const auto dt = gp::app::current_local_date();
    g_app->session.start_daily_toilet(dt.year, dt.month, dt.day);
}

EMSCRIPTEN_KEEPALIVE void gp_web_request_rescue() {
    if (g_app) g_app->session.request_emergency_cleaner_rescue();
}

EMSCRIPTEN_KEEPALIVE void gp_web_restart_next_round() {
    if (!g_app) return;
    g_app->particles.reset();
    g_app->session.advance_to_next_round();
}

EMSCRIPTEN_KEEPALIVE void gp_web_set_locale(const char* locale_id) {
    if (!g_app || !locale_id) return;
    switch_locale(*g_app, locale_id);
}

EMSCRIPTEN_KEEPALIVE void gp_web_trigger_ad_result(int rewarded) {
    (void)rewarded;
    if (g_app) g_app->audio.set_muted(false);
}

EMSCRIPTEN_KEEPALIVE const uint8_t* gp_web_get_card_rgba() {
    if (!g_app || !g_app->session.has_exhibition_card()) return nullptr;
    return g_app->session.exhibition_card().pixels.data();
}

EMSCRIPTEN_KEEPALIVE int gp_web_get_card_width() {
    if (!g_app || !g_app->session.has_exhibition_card()) return 0;
    return static_cast<int>(g_app->session.exhibition_card().width);
}

EMSCRIPTEN_KEEPALIVE int gp_web_get_card_height() {
    if (!g_app || !g_app->session.has_exhibition_card()) return 0;
    return static_cast<int>(g_app->session.exhibition_card().height);
}

EMSCRIPTEN_KEEPALIVE const char* gp_web_get_share_query() {
    if (!g_app) return "";
    g_app->cached_share_query = g_app->session.share_query();
    return g_app->cached_share_query.c_str();
}

EMSCRIPTEN_KEEPALIVE const char* gp_web_get_hud_json() {
    if (!g_app) return "{}";
    const auto& sn = g_app->session.snapshot();
    const auto& sv = g_app->session.save_data();
    const auto& loc = g_app->loc;
    const auto& cur_d = g_app->session.current_drink();

    nlohmann::json drinks_arr = nlohmann::json::array();
    for (const auto& d : g_app->session.config().drinks) {
        drinks_arr.push_back({
            {"id", d.id},
            {"name", std::string(loc.get(d.name_key))},
            {"desc", std::string(loc.get(d.desc_key))},
            {"free", d.free_forever},
            {"owned", d.free_forever || sv.has_drink(d.id)},
            {"equipped", d.id == cur_d.id},
            {"cost", d.cost_dignity},
            {"mult", d.score_multiplier}
        });
    }

    nlohmann::json anom_arr = nlohmann::json::array();
    for (const auto& a : g_app->session.config().anomalies) {
        bool found = false;
        for (const auto& fid : sv.discovered_anomaly_ids) {
            if (fid == a.id) { found = true; break; }
        }
        anom_arr.push_back({
            {"id", a.id},
            {"discovered", found},
            {"name", found ? std::string(loc.get(a.name_key)) : std::string(loc.get("board.locked_name"))},
            {"desc", found ? std::string(loc.get(a.desc_key)) : std::string(loc.get("board.locked_desc"))},
            {"mult", a.score_multiplier}
        });
    }

    const auto& cur_th = g_app->session.current_theme();
    const std::string_view theme_pref = g_app->session.theme_preference();
    nlohmann::json themes_arr = nlohmann::json::array();
    themes_arr.push_back({
        {"id", gp::kRandomThemeId},
        {"name", std::string(loc.get("theme.random.name"))},
        {"active", theme_pref == gp::kRandomThemeId}
    });
    for (const auto& th : g_app->session.config().themes) {
        themes_arr.push_back({
            {"id", th.id},
            {"name", std::string(loc.get(th.name_key))},
            {"active", theme_pref == th.id}
        });
    }

    nlohmann::json urinals_arr = nlohmann::json::array();
    for (const auto& sl : g_app->session.current_round().urinals) {
        urinals_arr.push_back({
            {"index", sl.slot_index},
            {"safe", sl.is_safe_urinal},
            {"style", gp::urinal_style_id(sl.style)},
            {"porcelain_size", gp::porcelain_size_id(sl.porcelain_size)},
            {"mount_y_offset", sl.mount_y_offset},
            {"condition", gp::urinal_condition_id(sl.condition)},
            {"clogged_init_level", sl.clogged_init_level},
            {"exposed_to_open_door", sl.exposed_to_open_door},
            {"has_neighbor", sl.has_neighbor_left || sl.has_neighbor_right},
            {"has_pen", gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::BallpointPen)},
            {"has_sticker", gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::UrinalSticker)},
            {"has_ice", gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::IceCubes)},
            {"has_cake", gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::UrinalCake)}
        });
    }

    int active_splats = 0;
    for (const auto& sp : g_app->session.fluid().splats()) {
        if (sp.active) ++active_splats;
    }

    const auto& meta = g_app->session.exhibition_art_meta();
    const std::string art_title = std::string(loc.get(meta.title_loc_key)) + " No." + std::to_string(meta.catalog_number);
    const std::string combo_label = (sn.latest_combo_key && sn.latest_combo_key[0] != '\0')
        ? std::string(loc.get(sn.latest_combo_key)) : "";
    const std::string banter_text = (sn.banter_loc_key && sn.banter_loc_key[0] != '\0')
        ? std::string(loc.get(sn.banter_loc_key)) : "";

    nlohmann::json gesture_arr = nlohmann::json::array();
    for (uint8_t gi = 0; gi < sn.gesture_prompt_count && gi < gp::AimGestureTrack::kMaxVisible; ++gi) {
        const auto& gp_n = sn.gesture_prompts[gi];
        gesture_arr.push_back({
            {"gesture", gp::stream_gesture_id(gp_n.gesture)},
            {"symbol", gp::stream_gesture_symbol(gp_n.gesture)},
            {"lane_pos", gp_n.lane_pos},
            {"state", gp_n.state}
        });
    }

    nlohmann::json piano_notes_arr = nlohmann::json::array();
    for (uint8_t pi = 0; pi < sn.piano_visible_note_count && pi < gp::PianoRhythmGame::kMaxVisible; ++pi) {
        const auto& pn = sn.piano_visible_notes[pi];
        piano_notes_arr.push_back({
            {"lane", pn.lane},
            {"y", pn.norm_y},
            {"state", pn.state}
        });
    }

    nlohmann::json piano_songs_arr = nlohmann::json::array();
    for (uint8_t si = 0; si < 3u; ++si) {
        piano_songs_arr.push_back({
            {"index", si},
            {"id", gp::kPianoSongs[si].id},
            {"name", std::string(loc.get(gp::kPianoSongs[si].name_loc_key))}
        });
    }

    nlohmann::json pickups_arr = nlohmann::json::array();
    const auto& ev_j = g_app->session.current_round().exterior_venue;
    for (uint8_t pi = 0; pi < ev_j.pickup_count; ++pi) {
        const auto& pk = ev_j.pickups[pi];
        pickups_arr.push_back({
            {"index", pi},
            {"id", pk.id},
            {"name", std::string(loc.get(pk.name_key))},
            {"category", static_cast<int>(pk.category)},
            {"collected", pk.collected}
        });
    }

    nlohmann::json lockers_arr = nlohmann::json::array();
    for (std::size_t li = 0; li < gp::ExteriorVenueSpec::kSchoolLockerCount; ++li) {
        const auto& lk = ev_j.school_lockers[li];
        lockers_arr.push_back({
            {"index", li},
            {"open", lk.is_open},
            {"jammed", lk.jammed},
            {"looted", lk.looted},
            {"content", gp::school_locker_content_id(lk.content)}
        });
    }

    nlohmann::json urban_clues_arr = nlohmann::json::array();
    const int64_t envy_target = std::max(sv.best_score_desktop, sv.best_score_touch) + 1;
    for (std::size_t ci = 0; ci < gp::kUrbanClueCount; ++ci) {
        const auto& c = gp::kUrbanClues[ci];
        const bool found = sv.has_urban_clue(c.id);
        std::string cdesc = found ? std::string(loc.get(c.desc_key)) : std::string(loc.get("board.urban_locked_desc"));
        if (found && c.sin == gp::UrbanSinKind::Envy) {
            cdesc += " (#1: " + std::to_string(envy_target) + ")";
        }
        urban_clues_arr.push_back({
            {"index", ci},
            {"id", c.id},
            {"discovered", found},
            {"title", found ? std::string(loc.get(c.title_key)) : std::string(loc.get("board.urban_locked_name"))},
            {"desc", cdesc}
        });
    }
    const std::string car_radio_text = (sn.car_radio_key && sn.car_radio_key[0] != '\0')
        ? std::string(loc.get(sn.car_radio_key)) : "";

    const auto& p_imp = g_app->session.fluid().primary_chain().impact;
    const int hit_zone_i = p_imp.hit ? static_cast<int>(p_imp.zone) : 0;
    const bool auth_locked = is_pointer_locked_authoritative(*g_app);

    nlohmann::json j = {
        {"beat", static_cast<int>(sn.beat)},
        {"round", sn.round_index},
        {"seed", sn.seed},
        {"score", sn.score},
        {"hold_it", sn.hold_it_tension},
        {"emb", sn.embarrassment},
        {"tau", sn.tau_remaining},
        {"aim_yaw", sn.aim_yaw},
        {"aim_pitch", sn.aim_pitch},
        {"hit_zone", hit_zone_i},
        {"splat_count", active_splats},
        {"pointer_locked", auth_locked},
        {"raw_db", sn.acoustics.raw_db},
        {"pen_db", sn.acoustics.penalized_db},
        {"mask_phase", static_cast<int>(sn.acoustics.masking_phase)},
        {"style_rank", gp::style_rank_label(sn.style_rank)},
        {"style_gauge", sn.style_gauge},
        {"combo_seq", sn.combo_event_seq},
        {"combo_label", combo_label},
        {"banter_seq", sn.banter_event_seq},
        {"banter_text", banter_text},
        {"drink", cur_d.id},
        {"drink_name", std::string(loc.get(cur_d.name_key))},
        {"dignity_coins", sv.dignity_coins},
        {"codex_count", sv.discovered_anomaly_ids.size()},
        {"best_desktop", sv.best_score_desktop},
        {"best_touch", sv.best_score_touch},
        {"rounds_done", sv.total_rounds_completed},
        {"best_streak", sv.best_streak},
        {"locale", sv.settings.locale},
        {"master_vol", sv.settings.master_volume},
        {"bgm_vol", sv.settings.bgm_volume},
        {"sfx_vol", sv.settings.sfx_volume},
        {"mouse_sens", sv.settings.mouse_sensitivity},
        {"skin_id", sv.settings.equipped_skin_id},
        {"theme_id", cur_th.id},
        {"theme_pref", std::string(theme_pref)},
        {"themes", themes_arr},
        {"hold_it_stage", static_cast<int>(sn.hold_it_stage)},
        {"hold_it_stage_id", gp::hold_it_stage_id(sn.hold_it_stage)},
        {"tremble_sec", sn.tremble_remaining_sec},
        {"wet_pants", sn.wet_pants},
        {"layout", gp::restroom_layout_id(sn.layout)},
        {"floor_plan", gp::floor_plan_id(sn.floor_plan_kind)},
        {"floor_plan_name", std::string(loc.get(gp::floor_plan_loc_key(sn.floor_plan_kind)))},
        {"divider_state", gp::divider_state_id(sn.divider_state)},
        {"ultra_dense", sn.ultra_dense_urinals},
        {"reverb_scale", sn.room_reverb_scale},
        {"stall_count", sn.stall_count},
        {"has_window", sn.has_window},
        {"ceiling_pos", {sn.ceiling_urinal_pos.x, sn.ceiling_urinal_pos.y, sn.ceiling_urinal_pos.z}},
        {"lobby_door_open", sn.lobby_door_open},
        {"stall_door_open", {sn.stall_door_open[0], sn.stall_door_open[1], sn.stall_door_open[2]}},
        {"held_tissue", gp::held_tissue_id(sn.held_tissue)},
        {"placed_tissues", sn.placed_tissue_count},
        {"placed_dry_tissues", sn.placed_dry_tissue_count},
        {"placed_wet_tissues", sn.placed_wet_tissue_count},
        {"cringe_type", static_cast<int>(sn.cringe_type)},
        {"urinals", urinals_arr},
        {"floor_tissue_count", g_app->session.current_round().floor_tissues.size()},
        {"ceiling_spotted", sn.ceiling_urinal_spotted},
        {"ceiling_flash", sn.ceiling_urinal_flash},
        {"urinal_style", gp::urinal_style_id(sn.active_urinal_style)},
        {"porcelain_size", gp::porcelain_size_id(sn.active_porcelain_size)},
        {"urinal_condition", gp::urinal_condition_id(sn.active_urinal_condition)},
        {"clogged_level", sn.clogged_water_level},
        {"has_pen", gp::has_basin_prop(sn.active_basin_props, gp::BasinPropBit::BallpointPen)},
        {"pen_interacted", sn.pen_interacted},
        {"pen_x", sn.pen_x},
        {"pen_yaw", sn.pen_yaw},
        {"ice_remaining", sn.ice_remaining},
        {"open_door", sn.open_door_active},
        {"passerby_x", sn.passerby_x},
        {"passerby_in_doorway", sn.passerby_in_doorway},
        {"open_door_exposed", sn.open_door_exposed_now},
        {"auntie_active", sn.auntie_active},
        {"auntie_x", sn.auntie_x},
        {"auntie_talking", sn.auntie_talking},
        {"auntie_reply", sn.auntie_reply_active},
        {"hovered_target", static_cast<int>(sn.hovered_target)},
        {"gay_prompt", sn.gay_prompt_active},
        {"wedding_in_chapel", sn.wedding_in_chapel},
        {"wedding_funeral_gag", sn.wedding_funeral_gag},
        {"wedding_music", static_cast<int>(sn.wedding_music)},
        {"wedding_oops", sn.wedding_oops_caption},
        {"wedding_elapsed", sn.wedding_elapsed_sec},
        {"portrait", g_app->portrait_preview},
        {"daily", sn.daily_challenge},
        {"hover_prompt", g_app->desktop_ui.build_hover_prompt(g_app->session, loc)},
        {"sneeze", sn.sneeze_telegraphing},
        {"boss_qte", sn.boss_qte_active},
        {"side_eye", sn.side_eye_active},
        {"dark", sn.sound_light_dark},
        {"door_push", sn.door_is_push},
        {"rescue_ready", sn.rescue_button_ready},
        {"card_ready", g_app->session.has_exhibition_card()},
        {"cringe_key", gp::cringe_ending_loc_key(sn.cringe_type)},
        {"cringe_text", std::string(loc.get(gp::cringe_ending_loc_key(sn.cringe_type)))},
        {"art_title", art_title},
        {"art_crit", std::string(loc.get(meta.critique_loc_key))},
        {"final_drop_ring_phase", sn.final_drop_ring_phase},
        {"final_drop_verdict", static_cast<int>(sn.final_drop_verdict)},
        {"final_drop_target_sec", sn.final_drop_target_sec},
        {"post_aim_phase", sn.post_aim_phase},
        {"hands_washed", sn.hands_washed},
        {"unwashed_escape", sn.unwashed_escape},
        {"clean_wash_exit", sn.clean_wash_exit},
        {"speaker_active", sn.speaker_music_active},
        {"speaker_track", sn.speaker_track_id},
        {"gesture_combo", sn.gesture_combo},
        {"gesture_verdict", static_cast<int>(sn.gesture_verdict)},
        {"gesture_verdict_timer", sn.gesture_verdict_timer},
        {"gesture_notes", gesture_arr},
        {"piano_style", gp::piano_style_id(sn.piano_style)},
        {"hovered_piano_key", sn.hovered_piano_key},
        {"last_piano_midi", sn.last_piano_midi},
        {"last_piano_freq", sn.last_piano_freq},
        {"piano_song_index", sn.piano_song_index},
        {"piano_songs", piano_songs_arr},
        {"piano_rhythm_combo", sn.piano_rhythm_combo},
        {"piano_rhythm_max_combo", sn.piano_rhythm_max_combo},
        {"piano_rhythm_score", sn.piano_rhythm_score},
        {"piano_coins_round", sn.piano_coins_earned_round},
        {"piano_rhythm_finished", sn.piano_rhythm_finished},
        {"piano_rhythm_verdict", static_cast<int>(sn.piano_rhythm_verdict)},
        {"piano_rhythm_verdict_timer", sn.piano_rhythm_verdict_timer},
        {"piano_lane_flash", {sn.piano_lane_flash[0], sn.piano_lane_flash[1], sn.piano_lane_flash[2], sn.piano_lane_flash[3]}},
        {"piano_notes", piano_notes_arr},
        {"exterior_venue", gp::exterior_venue_id(sn.exterior_venue_kind)},
        {"exterior_edition", gp::exterior_edition_id(sn.exterior_edition)},
        {"exterior_edition_name", std::string(loc.get(gp::exterior_edition_loc_key(sn.exterior_venue_kind, sn.exterior_edition)))},
        {"floor_level", sn.player_floor_level},
        {"floor_count", sn.exterior_floor_count},
        {"rooms_per_wing", sn.exterior_rooms_per_wing},
        {"room_count", ev_j.room_count},
        {"player_outside", sn.player_outside_restroom},
        {"hovered_pickup", sn.hovered_pickup_index},
        {"ext_duration_bonus", sn.ext_duration_bonus},
        {"ext_score_mult_bonus", sn.ext_score_mult_bonus},
        {"ext_wild_drinks", sn.ext_wild_drinks_count},
        {"ext_hold_items", sn.ext_hold_items_count},
        {"hold_it_pause", sn.hold_it_pause_remaining},
        {"hold_it_rate_scale", sn.hold_it_rate_scale},
        {"bunny_present", sn.bunny_girl_present},
        {"bunny_variant", gp::bunny_server_variant_id(sn.bunny_server_variant)},
        {"bunny_face_style", gp::bunny_face_style_id(sn.bunny_face_style)},
        {"bunny_ear_pose", gp::bunny_ear_pose_id(sn.bunny_ear_pose)},
        {"bunny_talking", sn.bunny_girl_talking},
        {"bunny_reply", sn.bunny_girl_reply_active},
        {"bunny_drink_claimed", sn.bunny_girl_drink_claimed},
        {"crouching", sn.player_crouching},
        {"eye_height", sn.player_eye_height},
        {"touch_mode", g_app->touch_mode},
        {"player_pos", {sn.player_pos.x, sn.player_pos.y, sn.player_pos.z}},
        {"player_yaw", sn.player_yaw},
        {"player_pitch", sn.player_pitch},
        {"school_mood", gp::school_time_mood_id(sn.school_mood)},
        {"school_chalkboard", gp::school_chalkboard_id(sn.school_chalkboard)},
        {"school_motto", sn.school_motto_variant},
        {"school_keeper", gp::school_keeper_id(sn.school_keeper_variant)},
        {"school_has_dean", sn.school_dean_present},
        {"school_dean_at_window", sn.school_dean_at_window},
        {"school_has_classmate", sn.school_classmate_present},
        {"school_npc_reply", sn.school_npc_reply_active},
        {"school_npc_reply_role", static_cast<int>(sn.school_npc_reply_role)},
        {"coser_count", sn.coser_count},
        {"hovered_coser_slot", sn.hovered_coser_slot},
        {"coser_reply", sn.coser_reply_active},
        {"coser_reply_prompt", (sn.coser_reply_active && sn.coser_reply_slot >= 0 &&
            sn.coser_reply_slot < static_cast<int8_t>(ev_j.coser_slot_count))
            ? std::string(loc.get(ev_j.coser_slots[static_cast<std::size_t>(sn.coser_reply_slot)].reply_prompt_key))
            : std::string{}},
        {"hovered_school_locker", sn.hovered_school_locker},
        {"school_lockers", lockers_arr},
        {"hand_dryer_blast", sn.hand_dryer_blast_timer > 0.0f},
        {"dpi_scale", g_app->last_dpi_scale},
        {"hud_top_inset_css", g_app->hud_top_inset_css},
        {"hud_bar_top_css", gp::app::HudRenderer::compute_web_bar_top_css(g_app->hud_top_inset_css)},
        {"pickups", pickups_arr},
        {"drinks", drinks_arr},
        {"anomalies", anom_arr},
        {"in_vehicle", sn.in_vehicle},
        {"car_present", sn.car_present},
        {"car_speed_kmh", static_cast<int>(std::round(std::fabs(sn.car_speed) * 3.6f))},
        {"car_drift", sn.car_drift_intensity},
        {"car_radio_static", sn.car_radio_static},
        {"car_radio_text", car_radio_text},
        {"anomaly_level", sn.anomaly_level},
        {"npr_2d_mix", sn.npr_2d_mix},
        {"npr_2d_round_active", sn.npr_2d_round_active},
        {"npr_2d_slip_active", sn.npr_2d_slip_active},
        {"npr_2d_override", static_cast<int>(sn.npr_2d_override)},
        {"anomaly_stage", sn.anomaly_stage},
        {"anomaly_override", g_app->session.is_debug_anomaly_overridden()},
        {"urban_clues_found", sn.urban_clues_found_count},
        {"exit8_unlocked", sn.exit8_unlocked},
        {"succubus_present", sn.succubus_present},
        {"succubus_reply", sn.succubus_reply_active},
        {"dawn_mix", sn.dawn_mix},
        {"dawn_parabola_active", sn.dawn_parabola_active},
        {"dawn_parabola_progress", sn.dawn_parabola_progress},
        {"dawn_epilogue_ready", sn.dawn_epilogue_ready},
        {"dawn_farewell_line", sn.dawn_farewell_line},
        {"urban_clues", urban_clues_arr}
    };
    g_app->cached_hud_json = j.dump();
    return g_app->cached_hud_json.c_str();
}

// =============================================================================
// Interactive Character Studio C ABI Bridge (v0.1.14.3 — /dev/character/)
// =============================================================================
EMSCRIPTEN_KEEPALIVE void gp_studio_select_character(const char* id) {
    if (!g_app || !id) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.select_character(id, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_character_options(int ear_pose, int face_style, int holding_drink) {
    if (!g_app) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.set_character_options(ear_pose, face_style, holding_drink, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_face_variant(int variant_override) {
    if (!g_app) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.set_face_variant(variant_override, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_geom_params(const char* json_str) {
    if (!g_app || !json_str) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.set_geom_params_json(json_str, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_custom_params(const char* json_str) {
    if (!g_app || !json_str) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.set_custom_params_json(json_str, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_reset_custom_params() {
    if (!g_app) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.reset_custom_params(&g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_compression_params(const char* json_str) {
    if (!g_app || !json_str) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.set_compression_params_json(json_str, &g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_reset_compression() {
    if (!g_app) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.reset_compression(&g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_pose_params(const char* json_str) {
    if (!g_app || !json_str) return;
    g_app->studio.set_pose_params_json(json_str, &g_app->rhi);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_apply_pose_preset(int preset_id) {
    if (!g_app) return;
    g_app->studio.apply_pose_preset(preset_id, &g_app->rhi);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_reset_pose() {
    if (!g_app) return;
    g_app->studio.reset_pose(&g_app->rhi);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_shader_params(const char* json_str) {
    if (!g_app || !json_str) return;
    g_app->studio.set_shader_params_json(json_str);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_camera_preset(int preset_id) {
    if (!g_app) return;
    g_app->studio.set_camera_preset(preset_id);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_orbit(float dx, float dy) {
    if (!g_app) return;
    g_app->studio.camera().orbit(dx, dy);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_pan(float dx, float dy) {
    if (!g_app) return;
    g_app->studio.camera().pan(dx, dy);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_zoom(float delta) {
    if (!g_app) return;
    g_app->studio.camera().zoom(delta);
}

EMSCRIPTEN_KEEPALIVE void gp_studio_set_viewport(int pixel_w, int pixel_h) {
    if (!g_app) return;
    if (pixel_w > 0 && pixel_h > 0) {
        g_app->studio_vp_w = pixel_w;
        g_app->studio_vp_h = pixel_h;
    }
}

EMSCRIPTEN_KEEPALIVE void gp_studio_reset_defaults() {
    if (!g_app) return;
    const uint64_t t0 = SDL_GetTicksNS();
    g_app->studio.reset_defaults(&g_app->rhi);
    const double ms = static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6;
    g_app->studio.set_rebuild_ms(ms);
}

EMSCRIPTEN_KEEPALIVE const char* gp_studio_list_characters_json() {
    if (!g_app) return "[]";
    return g_app->studio.roster_json().c_str();
}

EMSCRIPTEN_KEEPALIVE const char* gp_studio_get_roster_json() {
    return gp_studio_list_characters_json();
}

EMSCRIPTEN_KEEPALIVE const char* gp_studio_get_stats_json() {
    if (!g_app) return "{}";
    return g_app->studio.stats_json().c_str();
}

} // extern "C"
#endif

int main(int argc, char* argv[]) {
    g_app_owner = std::make_unique<AppState>();
    AppState& app = *g_app_owner;
    g_app = &app;

    gp::ShareLinkParams cli_share{};
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--portrait") == 0) {
            app.portrait_preview = true;
        } else if (std::strcmp(argv[i], "--character-studio") == 0) {
            app.studio_mode = true;
        } else if (std::strncmp(argv[i], "--query=", 8) == 0) {
            cli_share = gp::parse_share_query(argv[i] + 8);
        }
    }

#if defined(__EMSCRIPTEN__)
    app.door_opened = false;
    app.studio_mode = (EM_ASM_INT({
        return (window.GP_CHARACTER_STUDIO === true ||
                (typeof location !== 'undefined' &&
                 (location.pathname.indexOf('/character') !== -1 ||
                  location.search.indexOf('studio=1') !== -1))) ? 1 : 0;
    }) != 0);
    if (app.studio_mode) {
        // Keep browser keyboard input (number boxes, JSON import, Ctrl+C) free from SDL capture!
        SDL_SetHint("SDL_EMSCRIPTEN_KEYBOARD_ELEMENT", "#canvas");
    }
#endif

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "[GoldenParabola] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(__APPLE__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    const int init_w = app.portrait_preview ? 540 : 1280;
    const int init_h = app.portrait_preview ? 960 : 720;
    app.window = SDL_CreateWindow(
        "Golden Parabola — 黄金抛物线",
        init_w, init_h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!app.window) {
        std::fprintf(stderr, "[GoldenParabola] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    app.gl_ctx = SDL_GL_CreateContext(app.window);
    if (!app.gl_ctx) {
        std::fprintf(stderr, "[GoldenParabola] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(app.window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(app.window, app.gl_ctx);
    SDL_GL_SetSwapInterval(1);

    if (auto r = app.rhi.init(); !r) {
        std::fprintf(stderr, "[GoldenParabola] RHI init failed: %s\n", r.error().c_str());
        SDL_GL_DestroyContext(app.gl_ctx);
        SDL_DestroyWindow(app.window);
        SDL_Quit();
        return 1;
    }

    // Fast-path Dedicated Character Studio Mode (100% shared Wasm/RHI/SDF/shaders, zero restroom overhead!)
    if (app.studio_mode) {
        const auto face_img = gp::app::bunny_head::generate_anime_face_texture();
        app.tex_bunny_face = app.rhi.create_texture_rgba8(
            face_img.width, face_img.height, face_img.pixels.data(), true);
        const auto face_sdf_img = gp::app::bunny_head::generate_anime_face_sdf_shadow_map();
        app.tex_bunny_face_sdf = app.rhi.create_texture_rgba8(
            face_sdf_img.width, face_sdf_img.height, face_sdf_img.pixels.data(), true);
        const auto uncle_img = gp::app::bunny_head::generate_greasy_uncle_face_texture();
        app.tex_uncle_face = app.rhi.create_texture_rgba8(
            uncle_img.width, uncle_img.height, uncle_img.pixels.data(), true);
        {
            // Alternate warm-amber face texture for CharacterSpec.face_variant == 1 entries
            const auto alt_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::linglong::face_recipe());
            app.tex_studio_alt_face = app.rhi.create_texture_rgba8(
                alt_img.width, alt_img.height, alt_img.pixels.data(), true);
        }
        {
            // Own warm-brown face texture for CharacterSpec.face_variant == 2 entries
            const auto f2_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::suyue::face_recipe());
            app.tex_studio_face2 = app.rhi.create_texture_rgba8(
                f2_img.width, f2_img.height, f2_img.pixels.data(), true);
        }
        {
            // Next-Gen crimson-gold face texture for Lilith (`succubus_anomaly`, face_variant == 3)
            const auto sf_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::succubus::face_recipe());
            app.tex_succubus_face = app.rhi.create_texture_rgba8(
                sf_img.width, sf_img.height, sf_img.pixels.data(), true);
            const auto sf_cl_img = gp::app::bunny_head::generate_anime_face_texture(
                gp::app::succubus::face_recipe(gp::app::bunny_head::AnimeFaceVariant::ClassicAnime));
            app.tex_succubus_classic_face = app.rhi.create_texture_rgba8(
                sf_cl_img.width, sf_cl_img.height, sf_cl_img.pixels.data(), true);
            // Next-Gen violet-magenta + beauty-mark face texture for Shiden Empress (`shiden_empress`, face_variant == 4)
            const auto sh_img = gp::app::bunny_head::generate_anime_face_texture(gp::app::shiden_empress::face_recipe());
            app.tex_shiden_face = app.rhi.create_texture_rgba8(
                sh_img.width, sh_img.height, sh_img.pixels.data(), true);
            const auto sh_cl_img = gp::app::bunny_head::generate_anime_face_texture(
                gp::app::shiden_empress::face_recipe(gp::app::bunny_head::AnimeFaceVariant::ClassicAnime));
            app.tex_shiden_classic_face = app.rhi.create_texture_rgba8(
                sh_cl_img.width, sh_cl_img.height, sh_cl_img.pixels.data(), true);
            // Next-Gen & Classic A/B face textures for all 6 new Seven Deadly Sins Ghost Girls (face_variant 5..10)!
            for (std::size_t gi = 0; gi < 6u; ++gi) {
                const auto ng_img = gp::app::bunny_head::generate_anime_face_texture(
                    gp::app::sin_ghost_face_recipe(gi, gp::app::bunny_head::AnimeFaceVariant::NextGenAnime));
                app.tex_sin_ghost_faces[gi] = app.rhi.create_texture_rgba8(
                    ng_img.width, ng_img.height, ng_img.pixels.data(), true);
                const auto cl_img = gp::app::bunny_head::generate_anime_face_texture(
                    gp::app::sin_ghost_face_recipe(gi, gp::app::bunny_head::AnimeFaceVariant::ClassicAnime));
                app.tex_sin_ghost_classic_faces[gi] = app.rhi.create_texture_rgba8(
                    cl_img.width, cl_img.height, cl_img.pixels.data(), true);
            }
            // Next-Gen A/B face textures for porcelain-blue & warm-amber characters!
            gp::app::bunny_head::BunnyHeadRecipe ng_blue{};
            ng_blue.face_variant = gp::app::bunny_head::AnimeFaceVariant::NextGenAnime;
            const auto ngb_img = gp::app::bunny_head::generate_anime_face_texture(ng_blue);
            app.tex_nextgen_face = app.rhi.create_texture_rgba8(
                ngb_img.width, ngb_img.height, ngb_img.pixels.data(), true);
            auto ng_alt = gp::app::linglong::face_recipe();
            ng_alt.face_variant = gp::app::bunny_head::AnimeFaceVariant::NextGenAnime;
            const auto nga_img = gp::app::bunny_head::generate_anime_face_texture(ng_alt);
            app.tex_nextgen_alt_face = app.rhi.create_texture_rgba8(
                nga_img.width, nga_img.height, nga_img.pixels.data(), true);
        }

        const uint64_t t0 = SDL_GetTicksNS();
        app.studio.init(app.rhi);
        app.studio.set_rebuild_ms(static_cast<double>(SDL_GetTicksNS() - t0) * 1e-6);
        app.ready = true;
#if defined(__EMSCRIPTEN__)
        EM_ASM({
            if (typeof window.__gpOnEngineReady === 'function') {
                window.__gpOnEngineReady();
            }
        });
        emscripten_set_main_loop_arg(&tick_one_frame, &app, 0, false);
        return 0;
#else
        while (app.running) {
            tick_one_frame(&app);
        }
        app.ready = false;
        app.rhi.shutdown();
        SDL_GL_DestroyContext(app.gl_ctx);
        SDL_DestroyWindow(app.window);
        SDL_Quit();
        g_app = nullptr;
        g_app_owner.reset();
        return 0;
#endif
    }

#if GP_HAS_IMGUI
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForOpenGL(app.window, app.gl_ctx);
    ImGui_ImplOpenGL3_Init("#version 330 core");
#endif

    // Load data-driven configs + localization + versioned save + wired SIL OFL subset font
    app.assets_dir = resolve_assets_dir();
    gp::GameConfig cfg = gp::load_game_config_from_dir(app.assets_dir).value_or(gp::make_default_config());
    gp::SaveData save = gp::app::load_progress_platform();
    app.portrait_preview = app.portrait_preview || save.settings.portrait_preview;
    app.equipped_skin = skin_from_id(save.settings.equipped_skin_id);
    if (auto lr = gp::load_localization(app.assets_dir, save.settings.locale)) {
        app.loc = std::move(lr.value());
    } else if (auto fallback = gp::load_localization(app.assets_dir, "zh-CN")) {
        app.loc = std::move(fallback.value());
    }

    app.session.init(std::move(cfg), std::move(save));
    apply_audio_settings(app);
    if (cli_share.has_seed || cli_share.is_daily) {
        app.session.apply_share_link(cli_share);
    }

#if !defined(__EMSCRIPTEN__)
    app.desktop_ui.init(app.rhi, app.assets_dir + "/fonts/gp_ui_subset.ttf");
#endif

    // Build modular procedural low-poly restroom meshes + 3D PUSH/PULL signage + dynamic ribbons/particles/splats/tissues
    const auto& theme = app.session.current_theme();
    const auto& init_rnd = app.session.current_round();
    const auto& init_fp = init_rnd.floor_plan;
    app.active_theme_id = theme.id;
    app.active_has_window = init_fp.has_window;
    app.active_stall_count = init_fp.stall_count;
    app.active_floor_plan = init_fp.kind;
    app.active_room_seed = init_rnd.seed;
    app.active_room_round = init_rnd.round_index;
    app.lobby_door_angle_smooth = init_rnd.open_door_event ? 1.68f : 0.0f;
    auto upload = [&](const gp::app::MeshData& md) {
        return app.rhi.create_static_mesh(md.vertices, md.indices);
    };
    app.mesh_room = upload(gp::app::build_floor_plan_room_mesh(theme, init_fp));
    app.mesh_exterior_venue = upload(gp::app::build_exterior_venue_mesh(init_rnd.exterior_venue));
    app.mesh_bunny_girl_tray = upload(gp::app::build_bunny_girl_npc_mesh(true));
    app.mesh_bunny_girl_empty = upload(gp::app::build_bunny_girl_npc_mesh(false));
    app.mesh_bunny_uncle_tray = upload(gp::app::build_greasy_uncle_bunny_mesh(true));
    app.mesh_bunny_uncle_empty = upload(gp::app::build_greasy_uncle_bunny_mesh(false));
    app.mesh_school_panels = upload(gp::app::school_gfx::build_school_graphics_panels_mesh());
    app.mesh_school_glass = upload(gp::app::build_school_glass_mesh(init_rnd.exterior_venue.school_mood));
    app.mesh_school_fan = upload(gp::app::build_school_ceiling_fan_mesh());
    app.mesh_school_locker_door_a = upload(gp::app::build_school_locker_door_mesh(false));
    app.mesh_school_locker_door_b = upload(gp::app::build_school_locker_door_mesh(true));
    for (std::size_t ci = 0; ci < app.mesh_school_locker_props.size(); ++ci) {
        const auto pm = gp::app::build_school_locker_prop_mesh(static_cast<gp::SchoolLockerContent>(ci));
        if (!pm.indices.empty()) {
            app.mesh_school_locker_props[ci] = upload(pm);
        }
    }
    app.mesh_school_keeper_auntie = upload(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::TuckShopKeeper, gp::SchoolKeeperVariant::WarmAuntie));
    app.mesh_school_keeper_uncle = upload(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::TuckShopKeeper, gp::SchoolKeeperVariant::GrumpyUncle));
    app.mesh_school_dean = upload(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::PeekingDean, gp::SchoolKeeperVariant::WarmAuntie));
    app.mesh_school_classmate = upload(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::NappingClassmate, gp::SchoolKeeperVariant::WarmAuntie));
    {
        // Generate procedural 512x512 RGBA figurine anime face, 128x128 2D SDF face shadow map & 256x256 Uncle face once!
        const auto face_img = gp::app::bunny_head::generate_anime_face_texture();
        app.tex_bunny_face = app.rhi.create_texture_rgba8(
            face_img.width, face_img.height, face_img.pixels.data(), true);
        const auto face_sdf_img = gp::app::bunny_head::generate_anime_face_sdf_shadow_map();
        app.tex_bunny_face_sdf = app.rhi.create_texture_rgba8(
            face_sdf_img.width, face_sdf_img.height, face_sdf_img.pixels.data(), true);
        const auto uncle_img = gp::app::bunny_head::generate_greasy_uncle_face_texture();
        app.tex_uncle_face = app.rhi.create_texture_rgba8(
            uncle_img.width, uncle_img.height, uncle_img.pixels.data(), true);
        // Generate initial 512x512 procedural 90s School signage/chalkboard atlas!
        const auto sch_atlas = gp::app::school_gfx::generate_school_atlas(
            init_rnd.exterior_venue.school_mood,
            init_rnd.exterior_venue.school_chalkboard,
            init_rnd.exterior_venue.school_motto_variant,
            app.assets_dir + "/fonts/gp_ui_subset.ttf");
        app.tex_school_atlas = app.rhi.create_texture_rgba8(
            sch_atlas.width, sch_atlas.height, sch_atlas.pixels.data(), true);
        app.cached_school_mood = init_rnd.exterior_venue.school_mood;
        app.cached_school_chalk = init_rnd.exterior_venue.school_chalkboard;
        app.cached_school_motto = init_rnd.exterior_venue.school_motto_variant;
        app.cached_school_flavor = init_rnd.exterior_venue.school_hallway_flavor;
        app.cached_school_prop_seed = init_rnd.exterior_venue.school_prop_seed;
        app.cached_school_built = (init_rnd.exterior_venue.kind == gp::ExteriorVenueKind::School90s);
        // Bake fine SDF torso + smooth limbs ONCE at startup and upload default sculpted variant!
        const auto anime_md = gp::app::build_anime_bunny_girl_npc_mesh(
            true, gp::BunnyEarPose::Upright, gp::BunnyServerVariant::AnimeStraightDrop,
            gp::BunnyFaceStyle::ProceduralAnime);
        app.mesh_bunny_anime = upload(anime_md);
        app.cached_anime_variant = gp::BunnyServerVariant::AnimeStraightDrop;
        app.cached_anime_face = gp::BunnyFaceStyle::ProceduralAnime;
        app.cached_anime_ear = gp::BunnyEarPose::Upright;
        app.cached_anime_drink = true;
        app.cached_anime_built = true;
    }
    if (init_rnd.exterior_venue.kind == gp::ExteriorVenueKind::ComicCon) {
        ensure_comic_con_assets(app);
    } else if (init_rnd.exterior_venue.is_mega_edition()) {
        ensure_mega_venue_assets(app, init_rnd.exterior_venue);
    }
    for (uint8_t pi = 0; pi < gp::ExteriorVenueSpec::kMaxPickups; ++pi) {
        if (pi < init_rnd.exterior_venue.pickup_count) {
            const auto& pk = init_rnd.exterior_venue.pickups[pi];
            app.mesh_ext_pickups[pi] = upload(gp::app::build_exterior_pickup_mesh(pk.mesh_kind, pk.primary_color, pk.accent_color));
        } else {
            app.mesh_ext_pickups[pi] = upload(gp::app::build_exterior_pickup_mesh(
                gp::ExteriorPickupMeshKind::SodaCan, {0.8f, 0.8f, 0.8f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}));
        }
    }
    app.mesh_stall_enclosure = upload(gp::app::build_stall_enclosure_mesh(theme, init_fp.stall_count > 0u ? init_fp.stall_count : 1u));
    app.mesh_stall_door = upload(gp::app::build_stall_door_mesh(theme));
    app.mesh_toilet = upload(gp::app::build_toilet_mesh(theme));
    app.mesh_tissue_dispenser = upload(gp::app::build_tissue_dispenser_mesh(theme));
    app.mesh_held_tissue_dry = upload(gp::app::build_held_tissue_mesh(false));
    app.mesh_held_tissue_wet = upload(gp::app::build_held_tissue_mesh(true));
    app.mesh_piano_upright = upload(gp::app::build_piano_upright_mesh(gp::make_piano_placement_at(gp::PianoStyle::Upright, {})));
    app.mesh_piano_grand = upload(gp::app::build_piano_grand_mesh(gp::make_piano_placement_at(gp::PianoStyle::Grand, {})));
    app.mesh_piano_keys = app.rhi.create_dynamic_mesh(
        gp::app::PianoKeyboardBuilder::kMaxVertices, gp::app::PianoKeyboardBuilder::kMaxIndices);
    app.mesh_mirror = upload(gp::app::build_mirror_fixture_mesh(theme));
    app.mesh_board = upload(gp::app::build_hygiene_board_mesh());
    app.mesh_hand_dryer = upload(gp::app::build_hand_dryer_mesh(theme));
    app.mesh_vending = upload(gp::app::build_vending_machine_mesh());
    app.mesh_exit_door = upload(gp::app::build_exit_door_mesh(theme));
    app.mesh_door_sign_push = upload(gp::app::build_door_sign_mesh(true));
    app.mesh_door_sign_pull = upload(gp::app::build_door_sign_mesh(false));
    app.mesh_urinal = upload(gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Classic));
    app.mesh_urinal_compact = upload(gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Compact));
    app.mesh_urinal_oversized = upload(gp::app::build_urinal_mesh(theme, gp::PorcelainSizeVariant::Oversized));
    app.mesh_urinal_trough = upload(gp::app::build_urinal_trough_mesh(theme));
    app.mesh_trough_bridge = upload(gp::app::build_trough_bridge_mesh(theme));
    app.mesh_trough_endcap = upload(gp::app::build_trough_endcap_mesh(theme));
    app.mesh_urinal_steel = upload(gp::app::build_urinal_steel_mesh(theme));
    app.mesh_privacy_divider = upload(gp::app::build_privacy_divider_mesh(theme));
    app.mesh_broken_divider = upload(gp::app::build_broken_divider_mesh(theme));
    app.mesh_pipe_riser = upload(gp::app::build_pipe_riser_mesh(theme));
    app.mesh_out_of_order = upload(gp::app::build_out_of_order_mesh(theme));
    app.mesh_clogged_water = upload(gp::app::build_clogged_water_mesh());
    app.mesh_clogged_trough_water = upload(gp::app::build_clogged_trough_water_mesh());
    app.mesh_prop_pen = upload(gp::app::build_ballpoint_pen_mesh());
    app.mesh_prop_sticker = upload(gp::app::build_urinal_sticker_mesh());
    app.mesh_prop_ice = upload(gp::app::build_ice_cubes_mesh());
    app.mesh_prop_cake = upload(gp::app::build_urinal_cake_mesh());
    app.mesh_floor_tissue = upload(gp::app::build_floor_tissue_mesh());
    app.mesh_passerby_woman = upload(gp::app::build_passerby_woman_mesh());
    app.mesh_mopping_auntie = upload(gp::app::build_mopping_auntie_mesh());
    app.mesh_mop_bucket = upload(gp::app::build_mop_bucket_mesh());
    app.mesh_wedding_couple = upload(gp::app::build_wedding_couple_mesh());
    app.mesh_wedding_chapel = upload(gp::app::build_wedding_chapel_mesh());
    app.mesh_wet_sign = upload(gp::app::build_wet_floor_sign_mesh(theme));
    app.mesh_neighbor_boss = upload(gp::app::build_neighbor_mesh({0.26f, 0.30f, 0.38f, 1.0f}));
    app.mesh_neighbor_fire = upload(gp::app::build_neighbor_mesh({0.68f, 0.24f, 0.20f, 1.0f}));
    app.mesh_neighbor_peek = upload(gp::app::build_neighbor_mesh({0.36f, 0.44f, 0.32f, 1.0f}));
    app.mesh_watermelon_guy = upload(gp::app::build_watermelon_guy_mesh());
    app.mesh_fan = upload(gp::app::build_fan_blade_mesh());
    app.mesh_fly = upload(gp::app::build_fly_mesh());
    app.mesh_bonus_ring = upload(gp::app::build_bonus_ring_mesh());
    app.mesh_stream_primary = app.rhi.create_dynamic_mesh(
        gp::app::FluidRibbonBuilder::kMaxVertices, gp::app::FluidRibbonBuilder::kMaxIndices);
    app.mesh_stream_secondary = app.rhi.create_dynamic_mesh(
        gp::app::FluidRibbonBuilder::kMaxVertices, gp::app::FluidRibbonBuilder::kMaxIndices);
    app.mesh_particles = app.rhi.create_dynamic_mesh(
        gp::app::FluidParticleSystem::kMaxVertices, gp::app::FluidParticleSystem::kMaxIndices);
    app.mesh_splats = app.rhi.create_dynamic_mesh(
        gp::app::WetSplatBuilder::kMaxVertices, gp::app::WetSplatBuilder::kMaxIndices);
    app.mesh_placed_tissues_dry = app.rhi.create_dynamic_mesh(
        gp::app::PlacedTissueBuilder::kMaxDryVertices, gp::app::PlacedTissueBuilder::kMaxDryIndices);
    app.mesh_placed_tissues_wet = app.rhi.create_dynamic_mesh(
        gp::app::PlacedTissueBuilder::kMaxWetVertices, gp::app::PlacedTissueBuilder::kMaxWetIndices);

#if !defined(__EMSCRIPTEN__)
    (void)app.audio.init();
#endif
    app.ready = true;

#if defined(__EMSCRIPTEN__)
    EM_ASM({
        if (typeof window.__gpOnEngineReady === 'function') {
            window.__gpOnEngineReady();
        }
    });
    emscripten_set_main_loop_arg(&tick_one_frame, &app, 0, false);
    return 0;
#else
    while (app.running) {
        tick_one_frame(&app);
    }
#endif

    app.ready = false;
    gp::app::save_progress_platform(app.session.save_data());
    app.audio.shutdown();
#if GP_HAS_IMGUI
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
#endif
    app.rhi.shutdown();
    if (app.gamepad) SDL_CloseGamepad(app.gamepad);
    SDL_GL_DestroyContext(app.gl_ctx);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
    g_app = nullptr;
    g_app_owner.reset();
    return 0;
}
