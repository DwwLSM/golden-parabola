#define DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
#include <doctest.h>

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
#include "app/school_graphics.hpp"
#include "app/skin_compression.hpp"
#include "app/urban_circuit/urban_circuit_builder.hpp"
#include "core/acoustics.hpp"
#include "core/ad_service.hpp"
#include "core/config_loader.hpp"
#include "core/dev_console.hpp"
#include "core/exhibition_card.hpp"
#include "core/fluid_sim.hpp"
#include "core/game_session.hpp"
#include "core/prng.hpp"
#include "core/run_generator.hpp"
#include "core/save_system.hpp"
#include "core/style_meter.hpp"
#include "core/urinal_sdf.hpp"
#include "rhi/shaders.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <set>
#include <string>

#ifndef GP_ASSETS_DIR
#define GP_ASSETS_DIR "assets"
#endif

TEST_CASE("PRNG bit-exact determinism & Daily Seed stability") {
    gp::Pcg32 a(88421ULL, 1ULL);
    gp::Pcg32 b(88421ULL, 1ULL);
    for (int i = 0; i < 1000; ++i) {
        CHECK(a.next_u32() == b.next_u32());
    }
    // Check bounded integer mapping never exceeds bound and covers range
    gp::Pcg32 c(42ULL, 7ULL);
    int buckets[5]{};
    for (int i = 0; i < 5000; ++i) {
        const uint32_t v = c.next_bounded(5u);
        REQUIRE(v < 5u);
        buckets[v]++;
    }
    for (int b_cnt : buckets) {
        CHECK(b_cnt > 800);
        CHECK(b_cnt < 1200);
    }

    const uint64_t d1 = gp::compute_daily_seed(2026, 12, 22);
    const uint64_t d2 = gp::compute_daily_seed(2026, 12, 22);
    const uint64_t d3 = gp::compute_daily_seed(2026, 12, 23);
    CHECK(d1 == d2);
    CHECK(d1 != d3);
}

TEST_CASE("Data-driven JSON_NOEXCEPTION config & i18n loading") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();

    CHECK(cfg.drinks.size() == 5u);
    CHECK(cfg.anomalies.size() == 15u);
    CHECK(cfg.desktop_feel.fair_tag == "[Desktop]");
    CHECK(cfg.touch_feel.fair_tag == "[Touch]");
    CHECK(cfg.touch_feel.silent_incidence_max_deg > cfg.desktop_feel.silent_incidence_max_deg);

    // Every single anomaly must map to a valid unique AnomalyBit
    gp::AnomalyMask all_bits = 0;
    for (const auto& a : cfg.anomalies) {
        CHECK(a.bit != gp::AnomalyBit::None);
        CHECK((all_bits & static_cast<uint32_t>(a.bit)) == 0u);
        all_bits |= static_cast<uint32_t>(a.bit);
    }
    CHECK(all_bits == ((1u << 15u) - 1u));

    // All 3 locales load cleanly
    for (const char* loc : {"zh-CN", "zh-TW", "en-US"}) {
        auto loc_res = gp::load_localization(GP_ASSETS_DIR, loc);
        REQUIRE(loc_res.has_value());
        CHECK(loc_res.value().size() >= 40u);
    }

    // Malformed save JSON returns clean error without throwing
    auto bad = gp::deserialize_save_json("{ broken json !!!");
    CHECK(!bad.has_value());
}

TEST_CASE("Round generator budget B(k), conflicts_with, safe urinal & share query") {
    CHECK(gp::compute_round_budget(1) == 2);
    CHECK(gp::compute_round_budget(2) == 3);
    CHECK(gp::compute_round_budget(3) == 4);
    CHECK(gp::compute_round_budget(4) == 6);
    CHECK(gp::compute_round_budget(5) == 7);
    CHECK(gp::compute_round_budget(6) == 9);
    CHECK(gp::compute_round_budget(7) == 10);
    CHECK(gp::compute_round_budget(50) == 10);

    const gp::GameConfig cfg = gp::make_default_config();

    // Bit-exact reproducibility across identical seed & round
    const auto r1 = gp::generate_round(cfg, 88421ULL, 5u, false, 1u);
    const auto r2 = gp::generate_round(cfg, 88421ULL, 5u, false, 1u);
    CHECK(r1.urinal_count == r2.urinal_count);
    CHECK(r1.safe_urinal_index == r2.safe_urinal_index);
    CHECK(r1.global_anomalies == r2.global_anomalies);
    REQUIRE(r1.urinals.size() == r2.urinals.size());
    for (std::size_t i = 0; i < r1.urinals.size(); ++i) {
        CHECK(r1.urinals[i].local_anomalies == r2.urinals[i].local_anomalies);
    }

    // 200 generated rounds: verify conflicts_with & guaranteed safe urinal across all 9 floor plans & ultra-dense rows
    for (uint32_t k = 1; k <= 200; ++k) {
        const auto rnd = gp::generate_round(cfg, 1000ULL + k * 37ULL, (k % 12u) + 1u);
        REQUIRE(rnd.urinal_count >= 2u);
        REQUIRE(rnd.urinal_count <= 6u);
        if (rnd.floor_plan.ultra_dense_urinals) {
            CHECK(rnd.urinal_count >= 5u);
        } else if (rnd.floor_plan.kind != gp::FloorPlanKind::CompactMixed) {
            CHECK(rnd.urinal_count >= 3u);
            CHECK(rnd.urinal_count <= 5u);
        }
        REQUIRE(rnd.safe_urinal_index < rnd.urinal_count);

        int safe_count = 0;
        for (const auto& u : rnd.urinals) {
            if (u.is_safe_urinal) {
                ++safe_count;
                CHECK(u.local_anomalies == 0u);
            }
            const gp::AnomalyMask combined = rnd.global_anomalies | u.local_anomalies;
            // Mutually exclusive pairs must NEVER co-occur
            CHECK(!(gp::has_anomaly(combined, gp::AnomalyBit::OverpressuredHold) &&
                    gp::has_anomaly(combined, gp::AnomalyBit::HiccupPulsingStream)));
            CHECK(!(gp::has_anomaly(combined, gp::AnomalyBit::ChattyBossNeighbor) &&
                    gp::has_anomaly(combined, gp::AnomalyBit::SideEyePeeker)));
        }
        CHECK(safe_count >= 1);
    }

    // Share link round-trip
    const std::string q = gp::format_share_query(1u, 88421ULL, "sparkling_soda");
    CHECK(q == "?v=1&seed=88421&drink=sparkling_soda");
    const auto parsed = gp::parse_share_query(q);
    CHECK(parsed.rule_version == 1u);
    CHECK(parsed.has_seed);
    CHECK(parsed.seed == 88421ULL);
    CHECK(parsed.drink_id == "sparkling_soda");
}

TEST_CASE("Urinal SDF anti-tunneling & grazing vs pit zone classification") {
    const gp::UrinalSdfParams u{};

    // High-speed segment (15 m/s * 1/120s = 0.125m step) aimed straight at porcelain back wall
    const gp::Vec3 p0{0.0f, 0.78f, -0.35f};
    const gp::Vec3 p1{0.0f, 0.78f, -0.65f};
    const auto hit_back = gp::sdf::intersect_segment(u, p0, p1, {0.0f, 0.0f, -1.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_back.hit);
    CHECK(hit_back.point.z >= u.back_wall_z - 0.06f);
    CHECK(hit_back.zone == gp::HitZone::SilentSide);

    // Water pit direct vertical hit (with and without masking bonus ring)
    const gp::Vec3 wp0{0.0f, 0.60f, -0.37f};
    const gp::Vec3 wp1{0.0f, 0.42f, -0.37f};
    const auto hit_pit = gp::sdf::intersect_segment(u, wp0, wp1, {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_pit.hit);
    CHECK(hit_pit.zone == gp::HitZone::WaterPit);

    const auto hit_bonus = gp::sdf::intersect_segment(u, wp0, wp1, {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, true);
    REQUIRE(hit_bonus.hit);
    CHECK(hit_bonus.zone == gp::HitZone::BonusRing);

    // Floor spill outside urinal
    const auto hit_floor = gp::sdf::intersect_segment(u, {0.45f, 0.10f, 0.10f}, {0.45f, -0.05f, 0.10f}, {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_floor.hit);
    CHECK(hit_floor.zone == gp::HitZone::FloorOut);
}

TEST_CASE("Fluid smooth tail S_tail, pressure non-negativity, dual-stream conservation & acoustics masking") {
    const gp::GameConfig cfg = gp::make_default_config();
    const auto& water = *cfg.find_drink("tap_water");

    // 1. Pressure non-negativity even during Hiccup Pulsing Stream + smooth tail S_tail on [0.03, 0.12]
    gp::FluidSimulator sim;
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel,
              static_cast<uint32_t>(gp::AnomalyBit::HiccupPulsingStream), 0.25f, 1234ULL);
    CHECK(sim.compute_smooth_tail(0.029f) == doctest::Approx(0.0f));
    CHECK(sim.compute_smooth_tail(0.075f) > 0.4f);
    CHECK(sim.compute_smooth_tail(0.075f) < 0.6f);
    CHECK(sim.compute_smooth_tail(0.13f) == doctest::Approx(1.0f));

    for (int i = 0; i <= 500; ++i) {
        const float tau = 1.0f - static_cast<float>(i) / 500.0f;
        const float t = static_cast<float>(i) * 0.05f;
        CHECK(sim.compute_pressure(tau, t, 1.0f) >= 0.0f);
    }

    // 2. Morning Split Stream exact total volume conservation + independent Q/E steering
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel,
              static_cast<uint32_t>(gp::AnomalyBit::MorningSplitStream), 0.0f, 999ULL);
    gp::AcousticParams ap{};
    gp::AcousticMaskingScheduler::MaskingQuery no_mask{};
    gp::FluidStepInput in{};
    in.aim_yaw = 0.0f;
    in.aim_pitch = -0.18f;
    in.split_yaw_offset = 0.12f;
    for (int i = 0; i < 240; ++i) {
        (void)sim.step(in, ap, no_mask);
    }
    CHECK(sim.primary_chain().active_count > 5u);
    CHECK(sim.secondary_chain().active_count > 5u);
    CHECK(sim.primary_volume_emitted() + sim.secondary_volume_emitted() ==
          doctest::Approx(sim.total_volume_emitted()).epsilon(1e-5));
    CHECK(sim.secondary_volume_emitted() > 0.0f);

    // 3. Reversed Exhaust Fan bends arc laterally vs still air
    gp::FluidSimulator sim_calm, sim_wind;
    sim_calm.reset(cfg.urinal_sdf, water, cfg.desktop_feel, 0u, 0.0f, 77ULL);
    sim_wind.reset(cfg.urinal_sdf, water, cfg.desktop_feel,
                   static_cast<uint32_t>(gp::AnomalyBit::ReversedExhaustFan), 0.0f, 77ULL);
    gp::FluidStepInput flat_in{};
    flat_in.aim_pitch = -0.15f;
    for (int i = 0; i < 60; ++i) {
        (void)sim_calm.step(flat_in, ap, no_mask);
        (void)sim_wind.step(flat_in, ap, no_mask);
    }
    const float x_calm = sim_calm.primary_chain().impact.point.x;
    const float x_wind = sim_wind.primary_chain().impact.point.x;
    CHECK(std::fabs(x_wind - x_calm) > 0.015f);

    // 4. Acoustics: Grazing SilentSide vs Direct WaterPit vs Active Acoustic Masking
    const auto quiet = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.22f, gp::HitZone::SilentSide, no_mask, false);
    const auto loud  = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.96f, gp::HitZone::WaterPit, no_mask, false);
    gp::AcousticMaskingScheduler::MaskingQuery full_mask{1.0f, gp::MaskingPhase::Active, gp::MaskingSource::HandDryer};
    const auto masked = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.96f, gp::HitZone::BonusRing, full_mask, false);

    CHECK(loud.raw_db - quiet.raw_db >= 14.0f);
    CHECK(masked.raw_db >= 65.0f);
    CHECK(masked.penalized_db <= 40.0f);
    CHECK(masked.raw_db - masked.penalized_db >= 35.0f);
}

TEST_CASE("Lobby Mirror observe vs settings pause, Pointer Lock auto-pause & Ad anti-misclick") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::PortalStubAdService online_ads(cfg.ads, true);
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{}, &online_ads);

    // 1. Looking around in Lobby (passing mirror) MUST increase Hold-It Tension
    gp::SemanticInputFrame look_in{};
    look_in.look_delta_x = 12.0f;
    const float t0 = sess.snapshot().hold_it_tension;
    for (int i = 0; i < 60; ++i) (void)sess.update(1.0f / 60.0f, look_in);
    const float t1 = sess.snapshot().hold_it_tension;
    CHECK(t1 > t0 + 0.02f);

    // 2. Entering explicit MirrorSettings MUST pause Hold-It Tension
    sess.toggle_mirror_settings();
    REQUIRE(sess.snapshot().beat == gp::GameBeat::MirrorSettings);
    for (int i = 0; i < 60; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(sess.snapshot().hold_it_tension == doctest::Approx(t1));
    sess.toggle_mirror_settings();

    // 3. HygieneBoard MUST also pause Hold-It Tension
    sess.toggle_hygiene_board();
    REQUIRE(sess.snapshot().beat == gp::GameBeat::HygieneBoard);
    for (int i = 0; i < 60; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(sess.snapshot().hold_it_tension == doctest::Approx(t1));
    sess.toggle_hygiene_board();

    // 4. Pointer Lock loss during Aiming auto-pauses cleanly
    sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, true);
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);

    gp::SemanticInputFrame lost{};
    lost.pointer_lock_lost = true;
    (void)sess.update(1.0f / 60.0f, lost);
    CHECK(sess.snapshot().beat == gp::GameBeat::PausedPointerLost);
    sess.resume_from_pause();
    CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);

    // 5. Force Cringe Ending by stepping back and aiming wildly sideways onto the floor
    gp::SemanticInputFrame floor_aim{};
    floor_aim.aim_delta_yaw = 0.78f;
    floor_aim.aim_delta_pitch = -0.78f;
    floor_aim.stance_lean_axis = 1.0f;
    for (int i = 0; i < 600 && sess.snapshot().beat != gp::GameBeat::CringeEnding; ++i) {
        (void)sess.update(1.0f / 60.0f, floor_aim);
        floor_aim.aim_delta_yaw = 0.0f;
        floor_aim.aim_delta_pitch = 0.0f;
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::CringeEnding);
    CHECK(!sess.snapshot().rescue_button_ready);

    // Advance 0.5s -> still locked!
    for (int i = 0; i < 30; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(!sess.snapshot().rescue_button_ready);

    // Advance another 0.3s (total 0.8s > 0.7s) -> unlocked!
    for (int i = 0; i < 20; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(sess.snapshot().rescue_button_ready);

    // Test offline graceful fallback first
    online_ads.set_online(false);
    sess.request_emergency_cleaner_rescue();
    CHECK(sess.snapshot().beat == gp::GameBeat::CringeEnding);
    CHECK(sess.snapshot().ad_status_loc_key == "hud.ad_offline_fallback");

    // Now go online and rescue!
    online_ads.set_online(true);
    sess.request_emergency_cleaner_rescue();
    CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);
    CHECK(sess.snapshot().rescue_used_this_run);
}

TEST_CASE("Save migration v0->v1 and CPU Exhibition Card 480x640 RGBA rendering") {
    const std::string legacy_v0 = R"({"save_version":0,"coins":120,"high_score":9800})";
    auto migrated = gp::deserialize_save_json(legacy_v0);
    REQUIRE(migrated.has_value());
    CHECK(migrated.value().save_version == gp::kCurrentSaveVersion);
    CHECK(migrated.value().dignity_coins == 120);
    CHECK(migrated.value().best_score_desktop == 9800);
    CHECK(migrated.value().has_drink("tap_water"));

    // Round-trip save JSON
    migrated.value().discover_anomaly("morning_split_stream");
    const std::string dumped = gp::serialize_save_json(migrated.value());
    auto reloaded = gp::deserialize_save_json(dumped);
    REQUIRE(reloaded.has_value());
    CHECK(reloaded.value().discovered_anomaly_ids.size() == 1u);
    CHECK(reloaded.value().discovered_anomaly_ids[0] == "morning_split_stream");

    // CPU Exhibition Card rendering (clean vs property-sponsored stamp)
    gp::ExhibitionCardInput cin{};
    cin.seed = 88421ULL;
    cin.round_index = 3;
    cin.score = 12450;
    cin.rank = gp::StyleRank::S;
    cin.fair_tag = "[Desktop]";
    cin.drink_id = "strong_tea";
    cin.art_meta.title_ascii = "SILENCE OF TILE NO. 2 NO.42";
    cin.art_meta.critique_ascii = "SUBLIME ACOUSTIC RESTRAINT.";
    for (int i = 0; i < 60; ++i) {
        cin.dots.push_back({0.25f + 0.5f * (static_cast<float>(i) / 60.0f), 0.35f + 0.2f * std::sin(i * 0.2f), gp::HitZone::SilentSide, i > 30 && i < 45});
        cin.db_wave.push_back({42.0f + (i > 30 && i < 45 ? 36.0f : 4.0f), 40.0f, i > 30 && i < 45});
    }

    cin.sponsored_stamp = false;
    const auto card_clean = gp::render_exhibition_card_cpu(cin);
    CHECK(card_clean.width == 480u);
    CHECK(card_clean.height == 640u);
    CHECK(card_clean.pixels.size() == 480u * 640u * 4u);

    cin.sponsored_stamp = true;
    const auto card_stamped = gp::render_exhibition_card_cpu(cin);
    CHECK(card_clean.pixels != card_stamped.pixels);
}

TEST_CASE("50-Round Automated Full State-Machine Stress Loop (Desktop + Touch + All 15 Anomalies)") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    std::set<std::string> seen_anomalies;
    uint32_t completed_exhibitions = 0;
    uint32_t cringe_endings = 0;
    uint32_t wedding_endings = 0;

    for (uint32_t r = 0; r < 50u; ++r) {
        const gp::InputMode mode = (r % 2u == 0u) ? gp::InputMode::Desktop : gp::InputMode::Touch;

        // Pick a working urinal (cycle safe and risky urinals so all 15 anomalies fire across 50 rounds)
        uint8_t target_slot = static_cast<uint8_t>(r % sess.current_round().urinal_count);
        if (sess.current_round().urinals[target_slot].condition == gp::UrinalCondition::OutOfOrder) {
            for (uint8_t k = 1u; k < sess.current_round().urinal_count; ++k) {
                const uint8_t cand = static_cast<uint8_t>((target_slot + k) % sess.current_round().urinal_count);
                if (sess.current_round().urinals[cand].condition != gp::UrinalCondition::OutOfOrder) {
                    target_slot = cand;
                    break;
                }
            }
        }
        for (const auto& id : sess.current_round().global_anomaly_ids) seen_anomalies.insert(id);
        for (const auto& id : sess.current_round().urinals[target_slot].local_anomaly_ids) seen_anomalies.insert(id);

        // Look up briefly in lobby to spot any inverted ceiling urinal
        gp::SemanticInputFrame look_up{};
        look_up.mode = mode;
        look_up.look_delta_y = 400.0f;
        (void)sess.update(1.0f / 60.0f, look_up);

        // Click target urinal & rush approach
        gp::SemanticInputFrame click_in{};
        click_in.mode = mode;
        click_in.clicked_urinal_index = static_cast<int8_t>(target_slot);
        click_in.rush_pressed = true;
        (void)sess.update(1.0f / 60.0f, click_in);

        // Simulate full round at 60 FPS until ExhibitionSummary or CringeEnding
        bool reached_end = false;
        for (int tick = 0; tick < 3600; ++tick) {
            gp::SemanticInputFrame f{};
            f.mode = mode;
            const auto& sn = sess.snapshot();

            if (sn.beat == gp::GameBeat::Aiming) {
                // Realistic human aim controller: graze curved right porcelain cheek, center on MorningSplitStream,
                // avoid firehose neighbor side, lift pitch gently as tau decays, and blast BonusRing during Masking!
                const bool masking_on = (sn.acoustics.masking_phase == gp::MaskingPhase::Active);
                const bool split_on = gp::has_anomaly(sn.active_anomalies, gp::AnomalyBit::MorningSplitStream);
                float safe_flank_yaw = sn.side_eye_active ? 0.20f : 0.25f;
                if (split_on) safe_flank_yaw = 0.0f;
                const float desired_yaw = masking_on ? 0.0f : safe_flank_yaw;
                const float tau_lift = (1.0f - sn.tau_remaining) * 0.26f;
                const float desired_pitch = masking_on ? (-0.34f + tau_lift * 0.5f) : (-0.02f + tau_lift);
                f.aim_delta_yaw = (desired_yaw - sn.aim_yaw) * 0.40f;
                f.aim_delta_pitch = (desired_pitch - sn.aim_pitch) * 0.40f;
                f.slip_counter_axis = -sn.lateral_slip_x * 4.5f;
                f.split_steer_axis = -sn.split_yaw_offset * 2.5f;
                if (sn.open_door_exposed_now || sn.clogged_water_level > 0.76f) {
                    f.pressure_throttle = 0.65f;
                    f.hold_breath = true;
                }
                if ((sn.boss_qte_active || sn.sound_light_dark) && !sn.gay_prompt_active) {
                    f.pulse_pressed = (tick % 12 == 0);
                }
            } else if (sn.beat == gp::GameBeat::FinalDrop) {
                if (sn.final_drop_verdict == gp::FinalDropVerdict::Pending && sn.final_drop_ring_phase >= 0.96f) {
                    f.pulse_pressed = true;
                }
            } else if (sn.beat == gp::GameBeat::Lobby && sn.post_aim_phase) {
                // Free-walk post-aiming branch: alternate voluntary Sink Wash vs Unwashed Escape!
                if ((r % 2u == 0u) && !sn.hands_washed) {
                    sess.interact_sink();
                } else {
                    (void)sess.interact_lobby_door();
                }
            } else if (sn.beat == gp::GameBeat::ExitFaucet) {
                f.pulse_pressed = (tick % 10 == 0);
            } else if (sn.beat == gp::GameBeat::ExitStealthWash) {
                if (!sn.stealth_passerby_looking) f.pulse_pressed = (tick % 8 == 0);
            } else if (sn.beat == gp::GameBeat::ExitDoor) {
                if (sn.door_is_push) f.pulse_pressed = true;
                else f.secondary_pressed = true;
            } else if (sn.beat == gp::GameBeat::ExhibitionSummary) {
                CHECK(sess.has_exhibition_card());
                CHECK(sess.exhibition_card().pixels.size() == 480u * 640u * 4u);
                ++completed_exhibitions;
                reached_end = true;
                break;
            } else if (sn.beat == gp::GameBeat::CringeEnding) {
                ++cringe_endings;
                reached_end = true;
                break;
            } else if (sn.beat == gp::GameBeat::WeddingEnding) {
                ++wedding_endings;
                reached_end = true;
                break;
            }

            (void)sess.update(1.0f / 60.0f, f);
        }

        REQUIRE(reached_end);
        sess.advance_to_next_round();
    }

    CHECK(completed_exhibitions + cringe_endings + wedding_endings == 50u);
    CHECK(completed_exhibitions >= 35u);
    CHECK(seen_anomalies.size() == 15u);
}

TEST_CASE("Diegetic Lobby raycast hover, contextual interact, Esc pause & localized art keys") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    // 1. Look straight toward Vending Machine on right wall (+X, z=2.45): yaw = +pi/2
    {
        gp::SemanticInputFrame look{};
        look.look_delta_x = (gp::kPi * 0.5f) / 0.0025f;
        (void)sess.update(1.0f / 60.0f, look);
        CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::VendingMachine);

        gp::SemanticInputFrame inter{};
        inter.interact_pressed = true;
        (void)sess.update(1.0f / 60.0f, inter);
        CHECK(sess.snapshot().beat == gp::GameBeat::VendingMachine);

        // Esc closes Vending modal cleanly back to Lobby
        gp::SemanticInputFrame esc{};
        esc.pause_pressed = true;
        (void)sess.update(1.0f / 60.0f, esc);
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    }

    // 2. Look toward Hygiene Board on left wall (-X, z=2.75): rotate from +pi/2 to -pi/2 (-pi delta)
    {
        gp::SemanticInputFrame look{};
        look.look_delta_x = (-gp::kPi) / 0.0025f;
        look.move_forward = 0.0f;
        (void)sess.update(1.0f / 60.0f, look);
        // Step slightly toward z=2.75 (player starts at z=2.35; facing -X so strafe left = +Z)
        for (int i = 0; i < 12; ++i) {
            gp::SemanticInputFrame step{};
            step.move_strafe = -1.0f;
            (void)sess.update(1.0f / 60.0f, step);
        }
        CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::HygieneBoard);

        gp::SemanticInputFrame inter{};
        inter.interact_pressed = true;
        (void)sess.update(1.0f / 60.0f, inter);
        CHECK(sess.snapshot().beat == gp::GameBeat::HygieneBoard);

        sess.close_active_modal();
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    }

    // 3. Move along left wall to z~1.35 to hover Mirror, open MirrorSettings, and test Esc Pause Menu
    {
        for (int i = 0; i < 36; ++i) {
            gp::SemanticInputFrame step{};
            step.move_strafe = 1.0f; // facing -X -> strafe right = -Z toward z=1.35
            (void)sess.update(1.0f / 60.0f, step);
        }
        CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::Mirror);

        gp::SemanticInputFrame inter{};
        inter.interact_pressed = true;
        (void)sess.update(1.0f / 60.0f, inter);
        CHECK(sess.snapshot().beat == gp::GameBeat::MirrorSettings);
        sess.close_active_modal();
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);

        // Esc in Lobby opens cohesive PausedMenu and Esc again resumes
        gp::SemanticInputFrame esc{};
        esc.pause_pressed = true;
        (void)sess.update(1.0f / 60.0f, esc);
        CHECK(sess.snapshot().beat == gp::GameBeat::PausedMenu);
        (void)sess.update(1.0f / 60.0f, esc);
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    }

    // 4. Verify ExhibitionArtMeta loc keys resolve in all 3 locales
    gp::StyleMeter sm;
    const auto meta = sm.generate_art_meta(88421ULL, 1u);
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        CHECK(lr.value().get(meta.title_loc_key) != meta.title_loc_key);
        CHECK(lr.value().get(meta.critique_loc_key) != meta.critique_loc_key);
    }
}

TEST_CASE("Stylized FluidRibbonBuilder UV seams, outward CCW winding, taper & Soft Particle invariants") {
    // 1. Build a real gravity-accelerated stream chain
    const gp::GameConfig cfg = gp::make_default_config();
    const auto& water = *cfg.find_drink("tap_water");
    gp::FluidSimulator sim;
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel, 0u, 0.0f, 88421ULL);
    gp::AcousticParams ap{};
    gp::AcousticMaskingScheduler::MaskingQuery no_mask{};
    gp::FluidStepInput in{};
    in.aim_yaw = 0.24f;
    in.aim_pitch = 0.02f;
    for (int i = 0; i < 40; ++i) (void)sim.step(in, ap, no_mask);

    const auto& chain = sim.primary_chain();
    REQUIRE(chain.active_count >= 12u);

    gp::app::FluidRibbonBuilder ribbon_hi, ribbon_lo;
    ribbon_hi.build(chain, {1, 1, 1, 1}, 1.35f, 0.90f);
    ribbon_lo.build(chain, {1, 1, 1, 1}, 1.35f, 0.05f);

    const auto verts = ribbon_hi.vertices();
    const auto inds = ribbon_hi.indices();
    constexpr std::size_t kRV = gp::app::FluidRibbonBuilder::kRingVerts;
    constexpr std::size_t kRS = gp::app::FluidRibbonBuilder::kRingSides;
    REQUIRE(verts.size() == chain.active_count * kRV);
    REQUIRE(inds.size() == (chain.active_count - 1u) * kRS * 6u);

    // 1a. Clean UV seam wrapping: s=0 (u=0.0) and s=kRingSides (u=1.0) share exact position/normal,
    //     and every quad steps strictly forward in u (+1/kRingSides) with zero backward UV wrap!
    for (std::size_t r = 0; r < chain.active_count; ++r) {
        const auto& v_first = verts[r * kRV + 0u];
        const auto& v_seam = verts[r * kRV + kRS];
        CHECK(v_first.uv.x == doctest::Approx(0.0f));
        CHECK(v_seam.uv.x == doctest::Approx(1.0f));
        CHECK(gp::distance(v_first.pos, v_seam.pos) < 1e-5f);
        CHECK(gp::distance(v_first.normal, v_seam.normal) < 1e-5f);
    }

    // 1b. Strictly outward CCW triangle winding (for clean backface-culled single-layer translucency)
    for (std::size_t t = 0; t < inds.size(); t += 3u) {
        const auto& a = verts[inds[t + 0u]];
        const auto& b = verts[inds[t + 1u]];
        const auto& c = verts[inds[t + 2u]];
        const gp::Vec3 face_n = gp::cross(b.pos - a.pos, c.pos - a.pos);
        const gp::Vec3 avg_n = a.normal + b.normal + c.normal;
        CHECK(gp::dot(face_n, avg_n) > 0.0f);
        // Zero backward UV seam interpolation on any triangle
        CHECK(b.uv.x >= a.uv.x - 1e-5f);
        CHECK(c.uv.x >= a.uv.x - 1e-5f);
    }

    // 1c. Continuity-inspired taper (nozzle fuller than gravity-accelerated mid-arc) & tail thinning (tau)
    auto ring_avg_radius = [&](std::span<const gp::rhi::Vertex3D> vs, std::size_t ring_idx) -> float {
        float sum = 0.0f;
        for (std::size_t s = 0; s < kRS; ++s) {
            sum += gp::distance(vs[ring_idx * kRV + s].pos, chain.nodes[ring_idx].position);
        }
        return sum / static_cast<float>(kRS);
    };
    const float r_nozzle = ring_avg_radius(verts, 0u);
    const float r_mid = ring_avg_radius(verts, chain.active_count / 2u);
    const float r_mid_tail = ring_avg_radius(ribbon_lo.vertices(), chain.active_count / 2u);
    CHECK(r_nozzle > r_mid);
    CHECK(r_mid_tail < r_mid * 0.72f);

    // 2. Shader invariants: true view-space Fresnel, seamless longitudinal noise, zero periodic spiral sin(vUv.y * 28)
    const std::string fluid_fs(gp::rhi::shaders::kFluidFragBody);
    CHECK(fluid_fs.find("uCamPos") != std::string::npos);
    CHECK(fluid_fs.find("periodicNoiseX") != std::string::npos);
    CHECK(fluid_fs.find("vUv.y * 28.0") == std::string::npos);
    const std::string part_fs(gp::rhi::shaders::kParticleFragBody);
    CHECK(part_fs.find("smoothstep") != std::string::npos);
    CHECK(part_fs.find("discard") != std::string::npos);

    // 3. Soft Droplet & Porcelain-Mist Particle System invariants
    gp::app::FluidParticleSystem ps;
    const gp::Vec4 gold{0.96f, 0.85f, 0.28f, 0.92f};

    // 3a. SilentSide emits mode 0 (PorcelainMist), low opacity, wall-hugging downward drift (never floating grey squares)
    ps.reset();
    ps.emit_impact({0.18f, 0.76f, -0.42f}, {-1.0f, 0.0f, 0.2f}, gp::HitZone::SilentSide, gold);
    ps.update_and_build(1.0f / 60.0f, {1, 0, 0}, {0, 1, 0}, {0, 0, -1});
    REQUIRE(ps.vertices().size() == 8u); // 2 mist puffs * 4 verts
    for (const auto& v : ps.vertices()) {
        CHECK(v.normal.x == doctest::Approx(0.0f)); // Mode 0 = PorcelainMist
        CHECK(v.color.w <= 0.30f);
        CHECK(v.uv.x >= 0.0f); CHECK(v.uv.x <= 1.0f);
        CHECK(v.uv.y >= 0.0f); CHECK(v.uv.y <= 1.0f);
    }

    // 3b. WaterPit emits mode 1 (LiquidDroplet) with velocity-aligned elongation (height > width)
    ps.reset();
    ps.emit_impact({0.0f, 0.49f, -0.35f}, {0.0f, 1.0f, 0.0f}, gp::HitZone::WaterPit, gold);
    ps.update_and_build(1.0f / 60.0f, {1, 0, 0}, {0, 1, 0}, {0, 0, -1});
    REQUIRE(ps.vertices().size() == 16u); // 4 droplets * 4 verts
    int elongated_count = 0;
    for (std::size_t q = 0; q < ps.vertices().size(); q += 4u) {
        const auto& v0 = ps.vertices()[q + 0u];
        const auto& v1 = ps.vertices()[q + 1u];
        const auto& v3 = ps.vertices()[q + 3u];
        CHECK(v0.normal.x == doctest::Approx(1.0f)); // Mode 1 = LiquidDroplet
        const float quad_w = gp::distance(v1.pos, v0.pos);
        const float quad_h = gp::distance(v3.pos, v0.pos);
        if (quad_h > quad_w * 1.3f) ++elongated_count;
    }
    CHECK(elongated_count >= 3);

    // 3c. BonusRing emits celebratory RewardSpark (mode 2) + fine splash droplets
    ps.reset();
    ps.emit_impact({0.0f, 0.50f, -0.35f}, {0.0f, 1.0f, 0.0f}, gp::HitZone::BonusRing, gold);
    ps.update_and_build(1.0f / 60.0f, {1, 0, 0}, {0, 1, 0}, {0, 0, -1});
    int spark_verts = 0;
    for (const auto& v : ps.vertices()) {
        if (v.normal.x > 1.5f) ++spark_verts;
    }
    CHECK(spark_verts == 20); // 5 golden sparks * 4 verts

    // 4. Full-pressure default-stance downward pitch cleanly reaches WaterPit & BonusRing
    gp::FluidSimulator sim_pit;
    sim_pit.reset(cfg.urinal_sdf, water, cfg.desktop_feel, 0u, 0.0f, 88421ULL);
    gp::FluidStepInput pit_in{};
    pit_in.aim_yaw = 0.0f;
    pit_in.aim_pitch = -1.04f;
    for (int i = 0; i < 40; ++i) (void)sim_pit.step(pit_in, ap, no_mask);
    CHECK(sim_pit.primary_chain().impact.hit);
    CHECK(sim_pit.primary_chain().impact.zone == gp::HitZone::WaterPit);

    gp::AcousticMaskingScheduler::MaskingQuery active_mask{1.0f, gp::MaskingPhase::Active, gp::MaskingSource::HandDryer};
    (void)sim_pit.step(pit_in, ap, active_mask);
    CHECK(sim_pit.primary_chain().impact.hit);
    CHECK(sim_pit.primary_chain().impact.zone == gp::HitZone::BonusRing);
}

TEST_CASE("v0.1.3 Themes persistence/fallback, portrait_preview save compat, WetSplatBuilder, faucet stream & banter") {
    // 1. Load 3 distinct data-driven themes from assets/data/themes.json
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();
    REQUIRE(cfg.themes.size() >= 3u);
    CHECK(cfg.find_theme("institutional_office_v1") != nullptr);
    CHECK(cfg.find_theme("retro_school_90s_v1") != nullptr);
    CHECK(cfg.find_theme("cyber_nightclub_v1") != nullptr);
    // Distinct palettes across themes
    const auto* t_off = cfg.find_theme("institutional_office_v1");
    const auto* t_ret = cfg.find_theme("retro_school_90s_v1");
    const auto* t_cyb = cfg.find_theme("cyber_nightclub_v1");
    CHECK(gp::distance(t_off->tile_primary_rgb, t_ret->tile_primary_rgb) > 0.10f);
    CHECK(gp::distance(t_off->tile_primary_rgb, t_cyb->tile_primary_rgb) > 0.45f);
    // Unknown theme ID safely falls back to themes.front()
    const auto* t_fallback = cfg.find_theme("nonexistent_space_station_v9");
    REQUIRE(t_fallback != nullptr);
    CHECK(t_fallback->id == cfg.themes.front().id);

    // 2. Backward-compatible save loading (existing portrait_preview + theme persistence + unknown theme fallback)
    const std::string legacy_with_portrait =
        R"({"save_version":1,"dignity_coins":88,"settings":{"locale":"en-US","portrait_preview":true,"equipped_theme_id":"cyber_nightclub_v1"}})";
    auto loaded = gp::deserialize_save_json(legacy_with_portrait);
    REQUIRE(loaded.has_value());
    CHECK(loaded.value().settings.portrait_preview == true);
    CHECK(loaded.value().settings.equipped_theme_id == "cyber_nightclub_v1");

    gp::GameSession sess;
    sess.init(cfg, loaded.value());
    CHECK(sess.current_theme().id == "cyber_nightclub_v1");
    sess.select_theme("retro_school_90s_v1");
    CHECK(sess.current_theme().id == "retro_school_90s_v1");
    CHECK(sess.save_data().settings.equipped_theme_id == "retro_school_90s_v1");
    sess.select_theme("unknown_theme_id");
    CHECK(sess.current_theme().id == "institutional_office_v1");
    CHECK(sess.save_data().settings.equipped_theme_id == "institutional_office_v1");

    // 3. WetSplatBuilder & FluidSimulator::splats() zero-Z-fighting offset + round reset clearing
    gp::FluidSimulator sim;
    const auto& water = *cfg.find_drink("tap_water");
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel, 0u, 0.0f, 88421ULL);
    gp::AcousticParams ap{};
    gp::AcousticMaskingScheduler::MaskingQuery no_mask{};
    gp::FluidStepInput miss_in{};
    miss_in.aim_yaw = 0.72f;
    miss_in.aim_pitch = -0.82f;
    miss_in.stance_z_offset = 0.22f;
    for (int i = 0; i < 45; ++i) (void)sim.step(miss_in, ap, no_mask);

    gp::app::WetSplatBuilder sb;
    sb.build(sim.splats(), {0.96f, 0.85f, 0.28f, 0.92f});
    REQUIRE(sb.vertices().size() >= 12u); // At least 3 floor splat quads
    REQUIRE(sb.indices().size() == (sb.vertices().size() / 4u) * 6u);
    for (const auto& v : sb.vertices()) {
        // Every floor splat vertex must sit strictly above floor y=0 to avoid Z-fighting
        CHECK(v.pos.y > 0.005f);
        CHECK(v.uv.x >= 0.0f); CHECK(v.uv.x <= 1.0f);
        CHECK(v.uv.y >= 0.0f); CHECK(v.uv.y <= 1.0f);
    }
    sim.clear_splats();
    sb.build(sim.splats(), {0.96f, 0.85f, 0.28f, 0.92f});
    CHECK(sb.indices().empty());

    // 4. Animated Faucet Stream chain + shader sanity
    const gp::StreamChain faucet = gp::app::build_faucet_stream_chain(
        1.25f, 0.85f, gp::Pose2D{{-3.40f, 0.0f, 1.35f}, gp::kPi * 0.5f});
    CHECK(faucet.active_count >= 10u);
    CHECK(faucet.impact.hit);
    const std::string splat_fs(gp::rhi::shaders::kSplatFragBody);
    CHECK(splat_fs.find("smoothstep") != std::string::npos);
    CHECK(splat_fs.find("uCamPos") != std::string::npos);

    // 5. All neighbor/anomaly banter keys & all 3 theme names resolve cleanly across all 3 locales
    //    AND hud.lobby_controls no longer advertises the removed F9 safe-frame button!
    static constexpr const char* kKeys[] = {
        "theme.institutional_office_v1.name", "theme.retro_school_90s_v1.name", "theme.cyber_nightclub_v1.name",
        "settings.theme",
        "banter.boss.0", "banter.boss.1", "banter.boss.2",
        "banter.peeker.0", "banter.peeker.1",
        "banter.firehose.0", "banter.firehose.1",
        "banter.fly.0", "banter.fly.1"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kKeys) {
            CHECK(lr.value().get(k) != k);
        }
        const std::string_view lobby_hint = lr.value().get("hud.lobby_controls");
        CHECK(lobby_hint.find("F9") == std::string_view::npos);
    }

    // 6. Verify neighbor banter fires during aiming when a social anomaly is active
    gp::GameSession banter_sess;
    banter_sess.init(cfg, gp::SaveData{});
    bool saw_banter = false;
    for (uint32_t r = 1; r <= 12 && !saw_banter; ++r) {
        banter_sess.start_new_run(88421ULL + r * 17ULL, 5u, false, 1u);
        // Pick a non-safe urinal likely holding Boss / Peeker / Firehose / AwakenedFly
        uint8_t risky = 0;
        for (uint8_t i = 0; i < banter_sess.current_round().urinal_count; ++i) {
            const auto m = banter_sess.current_round().global_anomalies | banter_sess.current_round().urinals[i].local_anomalies;
            if (gp::has_anomaly(m, gp::AnomalyBit::ChattyBossNeighbor) ||
                gp::has_anomaly(m, gp::AnomalyBit::SideEyePeeker) ||
                gp::has_anomaly(m, gp::AnomalyBit::FirehoseNeighbor) ||
                gp::has_anomaly(m, gp::AnomalyBit::AwakenedFlySticker)) {
                risky = i;
                break;
            }
        }
        banter_sess.trigger_approach_urinal(risky, true);
        for (int t = 0; t < 500; ++t) {
            gp::SemanticInputFrame f{};
            (void)banter_sess.update(1.0f / 60.0f, f);
            if (banter_sess.snapshot().banter_event_seq > 0u) {
                CHECK(banter_sess.snapshot().banter_loc_key[0] != '\0');
                saw_banter = true;
                break;
            }
        }
    }
    CHECK(saw_banter);
}

TEST_CASE("v0.1.4 P0 InvertedCeilingUrinal immediate score sync, chime, flash & banter") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    // Find a deterministic seed/round that rolls InvertedCeilingUrinal within upward look pitch from spawn
    bool found_seed = false;
    for (uint64_t s = 100ULL; s < 500ULL; ++s) {
        sess.start_new_run(s, 3u, false, 1u);
        if (gp::has_anomaly(sess.current_round().global_anomalies, gp::AnomalyBit::InvertedCeilingUrinal)) {
            const gp::Vec3 d = sess.current_round().ceiling_urinal_pos - sess.snapshot().player_pos;
            const float h = std::sqrt(d.x * d.x + d.z * d.z);
            if (std::atan2(d.y, std::fmax(0.05f, h)) > 0.45f) {
                found_seed = true;
                break;
            }
        }
    }
    REQUIRE(found_seed);
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Lobby);
    REQUIRE(!sess.snapshot().ceiling_urinal_spotted);
    const int64_t score_before = sess.snapshot().score;

    // Aim camera directly toward the actual rolled ceiling urinal position (accounting for spawn_yaw & wrap!)
    const gp::Vec3 delta = sess.current_round().ceiling_urinal_pos - sess.snapshot().player_pos;
    const float target_yaw = std::atan2(delta.x, -delta.z);
    const float horiz = std::sqrt(delta.x * delta.x + delta.z * delta.z);
    const float target_pitch = std::atan2(delta.y, std::fmax(0.05f, horiz));
    float dyaw = target_yaw - sess.snapshot().player_yaw;
    while (dyaw > gp::kPi) dyaw -= 2.0f * gp::kPi;
    while (dyaw < -gp::kPi) dyaw += 2.0f * gp::kPi;
    gp::SemanticInputFrame look_up{};
    look_up.look_delta_x = dyaw / 0.0025f;
    look_up.look_delta_y = (target_pitch - sess.snapshot().player_pitch) / 0.0025f;
    const gp::AudioCueEvents cues = sess.update(1.0f / 60.0f, look_up);

    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().ceiling_urinal_spotted);
    CHECK(sess.snapshot().score == score_before + 250);
    CHECK(sess.snapshot().ceiling_urinal_flash > 0.85f);
    CHECK(cues.ceiling_anomaly_discovered);
    CHECK(sess.snapshot().banter_event_seq > 0u);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.ceiling_urinal.0");

    bool in_codex = false;
    for (const auto& id : sess.save_data().discovered_anomaly_ids) {
        if (id == "inverted_ceiling_urinal") in_codex = true;
    }
    CHECK(in_codex);
}

TEST_CASE("v0.1.4 Deterministic styles, patchwork rows, PorcelainSize distribution & 500-round theme weights") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();
    CHECK(cfg.props.size() == 5u);

    // 1. Bit-exact determinism across repeated calls for identical seed/round/theme
    const auto a = gp::generate_round(cfg, 88421ULL, 3u, false, 1u, "retro_school_90s_v1");
    const auto b = gp::generate_round(cfg, 88421ULL, 3u, false, 1u, "retro_school_90s_v1");
    REQUIRE(a.urinals.size() == b.urinals.size());
    for (std::size_t i = 0; i < a.urinals.size(); ++i) {
        CHECK(a.urinals[i].style == b.urinals[i].style);
        CHECK(a.urinals[i].porcelain_size == b.urinals[i].porcelain_size);
        CHECK(a.urinals[i].mount_y_offset == doctest::Approx(b.urinals[i].mount_y_offset));
        CHECK(a.urinals[i].condition == b.urinals[i].condition);
        CHECK(a.urinals[i].basin_props == b.urinals[i].basin_props);
        CHECK(a.urinals[i].pen_init_x == doctest::Approx(b.urinals[i].pen_init_x));
        CHECK(a.urinals[i].pen_init_yaw == doctest::Approx(b.urinals[i].pen_init_yaw));
    }
    REQUIRE(a.floor_tissues.size() == b.floor_tissues.size());
    for (std::size_t i = 0; i < a.floor_tissues.size(); ++i) {
        CHECK(a.floor_tissues[i].x == doctest::Approx(b.floor_tissues[i].x));
        CHECK(a.floor_tissues[i].z == doctest::Approx(b.floor_tissues[i].z));
    }

    // 2. 500-round statistical comparison across Institutional Office vs 90s School vs Cyber Nightclub
    struct ThemeStats {
        int total_slots{0};
        int working_slots{0};
        int trough_slots{0};
        int steel_slots{0};
        int tall_low_slots{0};
        int std_porcelain_slots{0};
        int porc_classic{0};
        int porc_compact{0};
        int porc_oversized{0};
        int out_of_order_slots{0};
        int clogged_slots{0};
        int pen_slots{0};
        int sticker_slots{0};
        int ice_slots{0};
        int cake_slots{0};
        int tissue_rounds{0};
        int patchwork_mixed_rows{0};
    };

    auto measure_theme = [&](std::string_view theme_id) -> ThemeStats {
        ThemeStats st{};
        for (uint32_t i = 0; i < 500u; ++i) {
            const auto rnd = gp::generate_round(cfg, 50000ULL + i * 7919ULL, (i % 6u) + 1u, false, 1u, theme_id);
            if (!rnd.floor_tissues.empty()) ++st.tissue_rounds;

            int ooo_in_round = 0;
            bool saw_non_trough = false;
            int trough_in_round = 0;
            bool has_std_wall = false;
            bool has_alt_wall = false;

            for (const auto& sl : rnd.urinals) {
                ++st.total_slots;
                if (sl.is_safe_urinal) {
                    CHECK(sl.condition == gp::UrinalCondition::Working);
                }
                if (sl.condition == gp::UrinalCondition::OutOfOrder) {
                    ++ooo_in_round;
                    ++st.out_of_order_slots;
                } else {
                    ++st.working_slots;
                    if (sl.condition == gp::UrinalCondition::CloggedOverflow) ++st.clogged_slots;
                    if (gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::BallpointPen)) ++st.pen_slots;
                    if (gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::UrinalSticker)) ++st.sticker_slots;
                    if (gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::IceCubes)) ++st.ice_slots;
                    if (gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::UrinalCake)) ++st.cake_slots;
                }

                if (sl.style == gp::UrinalStyle::VintageTrough) {
                    // Trough slots MUST be contiguous from the left (never scattered after a wall unit!)
                    CHECK(!saw_non_trough);
                    ++trough_in_round;
                    ++st.trough_slots;
                } else {
                    saw_non_trough = true;
                    if (sl.style == gp::UrinalStyle::StandardPorcelain) {
                        has_std_wall = true;
                        if (!rnd.floor_plan.ultra_dense_urinals) {
                            ++st.std_porcelain_slots;
                            if (sl.porcelain_size == gp::PorcelainSizeVariant::Classic) ++st.porc_classic;
                            else if (sl.porcelain_size == gp::PorcelainSizeVariant::Compact) ++st.porc_compact;
                            else ++st.porc_oversized;
                        }
                    } else if (sl.style == gp::UrinalStyle::StainlessSteel) {
                        ++st.steel_slots;
                        has_alt_wall = true;
                    } else if (sl.style == gp::UrinalStyle::TallOrLowMount) {
                        ++st.tall_low_slots;
                        has_alt_wall = true;
                    }
                }
            }
            CHECK(ooo_in_round <= 1);
            // Coherent communal trough: either 0 or >= 2 contiguous bays
            CHECK((trough_in_round == 0 || trough_in_round >= 2));
            if (has_std_wall && has_alt_wall) ++st.patchwork_mixed_rows;
        }
        return st;
    };

    const ThemeStats office = measure_theme("institutional_office_v1");
    const ThemeStats school = measure_theme("retro_school_90s_v1");
    const ThemeStats cyber  = measure_theme("cyber_nightclub_v1");

    // 90s School heavily favors ballpoint_pen, urinal_sticker, floor_tissues & VintageTrough vs Office
    const double school_pen_rate = static_cast<double>(school.pen_slots) / school.working_slots;
    const double office_pen_rate = static_cast<double>(office.pen_slots) / office.working_slots;
    CHECK(school_pen_rate > office_pen_rate * 2.5);

    const double school_sticker_rate = static_cast<double>(school.sticker_slots) / school.working_slots;
    const double office_sticker_rate = static_cast<double>(office.sticker_slots) / office.working_slots;
    CHECK(school_sticker_rate > office_sticker_rate * 2.5);

    CHECK(school.tissue_rounds > office.tissue_rounds * 3);

    const double school_trough_rate = static_cast<double>(school.trough_slots) / school.total_slots;
    const double office_trough_rate = static_cast<double>(office.trough_slots) / office.total_slots;
    CHECK(school_trough_rate > office_trough_rate * 3.0);

    // Cyber Nightclub favors ice_cubes & StainlessSteel vs 90s School
    const double cyber_ice_rate = static_cast<double>(cyber.ice_slots) / cyber.working_slots;
    const double school_ice_rate = static_cast<double>(school.ice_slots) / school.working_slots;
    CHECK(cyber_ice_rate > school_ice_rate * 4.0);
    CHECK(cyber.steel_slots > school.steel_slots * 2);

    // Patchwork replacement rows (StandardPorcelain mixed with StainlessSteel / TallOrLowMount) happen naturally
    CHECK(office.patchwork_mixed_rows > 150);

    // StandardPorcelain size sub-variant distribution: mostly Classic (~72%), rare Compact (~14%), rare Oversized (~14%)
    REQUIRE(office.std_porcelain_slots > 500);
    const double classic_pct = static_cast<double>(office.porc_classic) / office.std_porcelain_slots;
    const double compact_pct = static_cast<double>(office.porc_compact) / office.std_porcelain_slots;
    const double oversized_pct = static_cast<double>(office.porc_oversized) / office.std_porcelain_slots;
    CHECK(classic_pct > 0.62);
    CHECK(classic_pct < 0.82);
    CHECK(compact_pct > 0.07);
    CHECK(compact_pct < 0.22);
    CHECK(oversized_pct > 0.07);
    CHECK(oversized_pct < 0.22);
}

TEST_CASE("v0.1.4 SDF size/style sync, OutOfOrder rejection, Clogged water rise & BallpointPen/Ice interaction") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. Synchronized SDF dimensions for Compact vs Classic vs Oversized StandardPorcelain
    const auto sdf_classic = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 0u, 0.0f, 0.0f, 0u);
    const auto sdf_compact = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 0u, 0.0f, 0.0f, 1u);
    const auto sdf_over    = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 0u, 0.0f, 0.0f, 2u);
    const auto sdf_trough  = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 1u, 0.0f, 0.0f, 0u);
    const auto sdf_high    = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 2u, 0.15f, 0.0f, 0u);

    CHECK(sdf_compact.bowl_half_extents.x < sdf_classic.bowl_half_extents.x - 0.05f);
    CHECK(sdf_over.bowl_half_extents.x > sdf_classic.bowl_half_extents.x + 0.05f);
    CHECK(sdf_trough.water_pit_radius > sdf_classic.water_pit_radius + 0.06f);
    CHECK(sdf_high.water_pit_y == doctest::Approx(sdf_classic.water_pit_y + 0.15f));

    // A lateral hit at x=0.195m hits SilentSide on Classic/Oversized, but misses (FloorOut) on Compact!
    const auto h_compact = gp::sdf::intersect_segment(
        sdf_compact, {0.195f, 0.78f, -0.30f}, {0.195f, 0.78f, -0.60f}, {0, 0, -1}, sdf_compact.fly_center, sdf_compact.fly_radius, false);
    const auto h_classic = gp::sdf::intersect_segment(
        sdf_classic, {0.195f, 0.78f, -0.30f}, {0.195f, 0.78f, -0.60f}, {0, 0, -1}, sdf_classic.fly_center, sdf_classic.fly_radius, false);
    CHECK(h_compact.hit);
    CHECK(h_compact.zone == gp::HitZone::FloorOut);
    CHECK(h_classic.hit);
    CHECK(h_classic.zone == gp::HitZone::SilentSide);

    // A wide hit at x=0.255m misses Classic, but still lands cleanly on SilentSide in Oversized!
    const auto h_classic_wide = gp::sdf::intersect_segment(
        sdf_classic, {0.255f, 0.78f, -0.30f}, {0.255f, 0.78f, -0.60f}, {0, 0, -1}, sdf_classic.fly_center, sdf_classic.fly_radius, false);
    const auto h_over_wide = gp::sdf::intersect_segment(
        sdf_over, {0.255f, 0.78f, -0.30f}, {0.255f, 0.78f, -0.60f}, {0, 0, -1}, sdf_over.fly_center, sdf_over.fly_radius, false);
    CHECK(h_classic_wide.zone == gp::HitZone::FloorOut);
    CHECK(h_over_wide.zone == gp::HitZone::SilentSide);

    // 2. OutOfOrder comedic rejection in Lobby
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("retro_school_90s_v1");
    int ooo_slot = -1;
    for (uint64_t s = 1ULL; s < 300ULL && ooo_slot < 0; ++s) {
        sess.start_new_run(s, 2u, false, 1u);
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::OutOfOrder) {
                ooo_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(ooo_slot >= 0);
    const float tension0 = sess.snapshot().hold_it_tension;
    gp::SemanticInputFrame click_ooo{};
    click_ooo.clicked_urinal_index = static_cast<int8_t>(ooo_slot);
    const auto ooo_cues = sess.update(1.0f / 60.0f, click_ooo);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().hold_it_tension > tension0 + 0.04f);
    CHECK(ooo_cues.out_of_order_buzz);
    CHECK(sess.snapshot().banter_event_seq > 0u);

    // 3. CloggedOverflow rising water level & dynamic SDF water plane rise
    int clogged_slot = -1;
    for (uint64_t s = 1ULL; s < 300ULL && clogged_slot < 0; ++s) {
        sess.start_new_run(s, 2u, false, 1u);
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::CloggedOverflow) {
                clogged_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(clogged_slot >= 0);
    REQUIRE(sess.trigger_approach_urinal(static_cast<uint8_t>(clogged_slot), true));
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);
    const float water0 = sess.snapshot().clogged_water_level;
    const float sdf_y0 = sess.fluid().urinal_sdf().water_pit_y;
    for (int i = 0; i < 180; ++i) {
        gp::SemanticInputFrame aim{};
        aim.pressure_throttle = 1.20f;
        (void)sess.update(1.0f / 60.0f, aim);
    }
    CHECK(sess.snapshot().clogged_water_level > water0 + 0.08f);
    CHECK(sess.fluid().urinal_sdf().water_pit_y > sdf_y0 + 0.01f);

    // 4. BallpointPen stream-hit spin/slide interaction
    int pen_slot = -1;
    for (uint64_t s = 1ULL; s < 300ULL && pen_slot < 0; ++s) {
        sess.start_new_run(s, 1u, false, 1u);
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::Working &&
                gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::BallpointPen)) {
                pen_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(pen_slot >= 0);
    REQUIRE(sess.trigger_approach_urinal(static_cast<uint8_t>(pen_slot), true));
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);
    const float yaw0 = sess.snapshot().pen_yaw;
    bool got_pen_clack = false;
    // Aim straight down into the basin near the pen
    for (int i = 0; i < 120; ++i) {
        gp::SemanticInputFrame aim{};
        const float target_yaw = std::atan2(sess.snapshot().pen_x, 0.25f) * 0.85f;
        aim.aim_delta_yaw = (target_yaw - sess.snapshot().aim_yaw) * 0.45f;
        aim.aim_delta_pitch = (-1.02f - sess.snapshot().aim_pitch) * 0.45f;
        const auto c = sess.update(1.0f / 60.0f, aim);
        if (c.prop_pen_clack) got_pen_clack = true;
    }
    CHECK(sess.snapshot().pen_interacted);
    CHECK(got_pen_clack);
    CHECK(std::fabs(sess.snapshot().pen_yaw - yaw0) > 0.15f);

    // 5. Melting IceCubes interaction in Cyber Nightclub
    sess.select_theme("cyber_nightclub_v1");
    int ice_slot = -1;
    for (uint64_t s = 1ULL; s < 300ULL && ice_slot < 0; ++s) {
        sess.start_new_run(s, 1u, false, 1u);
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::Working &&
                gp::has_basin_prop(sl.basin_props, gp::BasinPropBit::IceCubes)) {
                ice_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(ice_slot >= 0);
    REQUIRE(sess.trigger_approach_urinal(static_cast<uint8_t>(ice_slot), true));
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);
    CHECK(sess.snapshot().ice_remaining == doctest::Approx(1.0f));
    bool got_ice_hiss = false;
    for (int i = 0; i < 120; ++i) {
        gp::SemanticInputFrame aim{};
        aim.aim_delta_yaw = (0.0f - sess.snapshot().aim_yaw) * 0.45f;
        aim.aim_delta_pitch = (-1.04f - sess.snapshot().aim_pitch) * 0.45f;
        const auto c = sess.update(1.0f / 60.0f, aim);
        if (c.ice_hiss) got_ice_hiss = true;
    }
    CHECK(sess.snapshot().ice_remaining < 0.70f);
    CHECK(got_ice_hiss);

    // 6. All new procedural meshes produce non-empty valid geometry & all v0.1.4 i18n keys resolve in all 3 locales
    const auto& th = cfg.themes.front();
    CHECK(!gp::app::build_urinal_mesh(th, gp::PorcelainSizeVariant::Compact).indices.empty());
    CHECK(!gp::app::build_urinal_mesh(th, gp::PorcelainSizeVariant::Oversized).indices.empty());
    CHECK(!gp::app::build_urinal_trough_mesh(th).indices.empty());
    CHECK(!gp::app::build_trough_bridge_mesh(th).indices.empty());
    CHECK(!gp::app::build_trough_endcap_mesh(th).indices.empty());
    CHECK(!gp::app::build_urinal_steel_mesh(th).indices.empty());
    CHECK(!gp::app::build_privacy_divider_mesh(th).indices.empty());
    CHECK(!gp::app::build_out_of_order_mesh(th).indices.empty());
    CHECK(!gp::app::build_clogged_water_mesh().indices.empty());
    CHECK(!gp::app::build_clogged_trough_water_mesh().indices.empty());
    CHECK(!gp::app::build_ballpoint_pen_mesh().indices.empty());
    CHECK(!gp::app::build_urinal_sticker_mesh().indices.empty());
    CHECK(!gp::app::build_ice_cubes_mesh().indices.empty());
    CHECK(!gp::app::build_urinal_cake_mesh().indices.empty());
    CHECK(!gp::app::build_floor_tissue_mesh().indices.empty());

    static constexpr const char* kV014Keys[] = {
        "banter.ceiling_urinal.0", "banter.out_of_order.0", "banter.out_of_order.1",
        "banter.clogged.0", "banter.clogged.1", "banter.pen.0", "banter.pen.1",
        "banter.sticker.0", "banter.sticker.1", "banter.ice.0", "banter.ice.1", "banter.cake.0",
        "hover.urinal_out_of_order",
        "urinal.style.standard_porcelain", "urinal.style.porcelain_compact", "urinal.style.porcelain_oversized",
        "urinal.style.vintage_trough", "urinal.style.high_mount", "urinal.style.low_mount", "urinal.style.stainless_steel",
        "urinal.condition.out_of_order", "urinal.condition.clogged",
        "style.pen_spin", "style.ice_melt", "style.sticker_hit", "style.ceiling_spotted",
        "hud.clogged_warning"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV014Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.5 Reduced OutOfOrder rate, randomized brimming clogged pool & spillover splats") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();

    // 1. Verify reduced out_of_order_prob & randomized clogged_init_level in [0.40, 0.78] across 500 rounds
    int office_ooo = 0, office_nonsafe = 0;
    int school_ooo = 0, school_nonsafe = 0;
    int open_door_rounds = 0, auntie_rounds = 0;
    float min_clog = 1.0f, max_clog = 0.0f;
    int clog_count = 0;

    for (uint32_t i = 0; i < 500u; ++i) {
        const auto ro = gp::generate_round(cfg, 70000ULL + i * 3571ULL, 2u, false, 1u, "institutional_office_v1");
        if (ro.open_door_event) ++open_door_rounds;
        if (ro.mopping_auntie_event) ++auntie_rounds;
        for (const auto& sl : ro.urinals) {
            if (!sl.is_safe_urinal) {
                ++office_nonsafe;
                if (sl.condition == gp::UrinalCondition::OutOfOrder) ++office_ooo;
            }
            if (sl.condition == gp::UrinalCondition::CloggedOverflow) {
                CHECK(sl.clogged_init_level >= 0.40f);
                CHECK(sl.clogged_init_level <= 0.78f);
                min_clog = std::fmin(min_clog, sl.clogged_init_level);
                max_clog = std::fmax(max_clog, sl.clogged_init_level);
                ++clog_count;
            }
        }
        const auto rs = gp::generate_round(cfg, 70000ULL + i * 3571ULL, 2u, false, 1u, "retro_school_90s_v1");
        for (const auto& sl : rs.urinals) {
            if (!sl.is_safe_urinal) {
                ++school_nonsafe;
                if (sl.condition == gp::UrinalCondition::OutOfOrder) ++school_ooo;
            }
        }
    }

    // Halved OutOfOrder rate stays genuinely occasional (< 11% Office, < 14% School)
    const double office_ooo_rate = static_cast<double>(office_ooo) / office_nonsafe;
    const double school_ooo_rate = static_cast<double>(school_ooo) / school_nonsafe;
    CHECK(office_ooo_rate > 0.02);
    CHECK(office_ooo_rate < 0.11);
    CHECK(school_ooo_rate > 0.03);
    CHECK(school_ooo_rate < 0.14);

    // Randomized clogged initial fill genuinely spans from ~40% mid-full up to ~78% brimming
    REQUIRE(clog_count > 100);
    CHECK(min_clog < 0.44f);
    CHECK(max_clog > 0.74f);

    // Both low-probability dynamic events appear occasionally (v0.1.6 lowered Office open_door_prob to 0.06)
    CHECK(open_door_rounds >= 12);
    CHECK(open_door_rounds <= 60);
    CHECK(auntie_rounds >= 20);
    CHECK(auntie_rounds <= 110);

    // 2. High-fill clogged urinal crests >= 0.90 and spills automatic wet floor splats
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    int high_clog_slot = -1;
    for (uint64_t s = 1ULL; s < 500ULL && high_clog_slot < 0; ++s) {
        sess.start_new_run(s, 2u, false, 1u);
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::CloggedOverflow && sl.clogged_init_level >= 0.72f &&
                !sl.exposed_to_open_door && !sl.has_neighbor_left && !sl.has_neighbor_right) {
                high_clog_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(high_clog_slot >= 0);
    REQUIRE(sess.trigger_approach_urinal(static_cast<uint8_t>(high_clog_slot), true));
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);
    CHECK(sess.snapshot().clogged_water_level >= 0.72f);

    // Stream straight into basin at full throttle until water crests >= 0.90 and spills onto floor!
    for (int i = 0; i < 500 && sess.snapshot().beat == gp::GameBeat::Aiming; ++i) {
        gp::SemanticInputFrame f{};
        f.pressure_throttle = 1.25f;
        f.aim_delta_pitch = (-0.95f - sess.snapshot().aim_pitch) * 0.4f;
        (void)sess.update(1.0f / 60.0f, f);
    }
    CHECK(sess.snapshot().clogged_water_level >= 0.90f);
    int active_splats = 0;
    for (const auto& sp : sess.fluid().splats()) {
        if (sp.active) ++active_splats;
    }
    CHECK(active_splats >= 1);
}

TEST_CASE("v0.1.5 OpenDoorPassersby exposure/stealth & MoppingAuntie double-splash mechanics") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. OpenDoorPassersby: exposed urinal suffers embarrassment spike during passerby unless throttled/breath-held
    gp::GameSession sess_exp, sess_shield;
    sess_exp.init(cfg, gp::SaveData{});
    sess_shield.init(cfg, gp::SaveData{});

    uint64_t door_seed = 0;
    int exp_slot = -1;
    for (uint64_t s = 1ULL; s < 500ULL && exp_slot < 0; ++s) {
        sess_exp.start_new_run(s, 1u, false, 1u);
        if (!sess_exp.current_round().open_door_event) continue;
        for (const auto& sl : sess_exp.current_round().urinals) {
            if (sl.exposed_to_open_door && sl.condition == gp::UrinalCondition::Working) {
                door_seed = s;
                exp_slot = sl.slot_index;
                break;
            }
        }
    }
    REQUIRE(exp_slot >= 0);

    sess_exp.start_new_run(door_seed, 1u, false, 1u);
    sess_shield.start_new_run(door_seed, 1u, false, 1u);
    REQUIRE(sess_exp.trigger_approach_urinal(static_cast<uint8_t>(exp_slot), true));
    REQUIRE(sess_shield.trigger_approach_urinal(static_cast<uint8_t>(exp_slot), true));
    for (int i = 0; i < 180; ++i) {
        if (sess_exp.snapshot().beat != gp::GameBeat::Aiming) (void)sess_exp.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        if (sess_shield.snapshot().beat != gp::GameBeat::Aiming) (void)sess_shield.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess_exp.snapshot().beat == gp::GameBeat::Aiming);
    REQUIRE(sess_shield.snapshot().beat == gp::GameBeat::Aiming);

    bool saw_passerby_exposure = false;
    bool saw_hallway_cue = false;
    for (int i = 0; i < 480 && sess_exp.snapshot().beat == gp::GameBeat::Aiming; ++i) {
        gp::SemanticInputFrame f_exp{};
        f_exp.aim_delta_yaw = (0.24f - sess_exp.snapshot().aim_yaw) * 0.4f;
        f_exp.aim_delta_pitch = (0.04f - sess_exp.snapshot().aim_pitch) * 0.4f;
        f_exp.pressure_throttle = 1.0f;
        const auto c = sess_exp.update(1.0f / 60.0f, f_exp);
        if (c.hallway_passerby) saw_hallway_cue = true;
        if (sess_exp.snapshot().open_door_exposed_now) saw_passerby_exposure = true;

        gp::SemanticInputFrame f_sh = f_exp;
        f_sh.aim_delta_yaw = (0.24f - sess_shield.snapshot().aim_yaw) * 0.4f;
        f_sh.aim_delta_pitch = (0.04f - sess_shield.snapshot().aim_pitch) * 0.4f;
        f_sh.pressure_throttle = 0.65f; // Throttled down shields player during doorway pass!
        (void)sess_shield.update(1.0f / 60.0f, f_sh);
    }
    CHECK(saw_passerby_exposure);
    CHECK(saw_hallway_cue);
    CHECK(sess_exp.snapshot().embarrassment > sess_shield.snapshot().embarrassment + 10.0f);

    // 2. MoppingAuntie: patrols across floor and inflicts doubled floor-splash penalty + banter
    gp::GameSession sess_auntie;
    sess_auntie.init(cfg, gp::SaveData{});
    bool found_auntie = false;
    for (uint64_t s = 1ULL; s < 500ULL; ++s) {
        sess_auntie.start_new_run(s, 1u, false, 1u);
        if (sess_auntie.current_round().mopping_auntie_event &&
            sess_auntie.current_round().speaker_music_mode == gp::SpeakerMusicMode::None) {
            found_auntie = true;
            break;
        }
    }
    REQUIRE(found_auntie);
    const float ax0 = sess_auntie.snapshot().auntie_x;
    for (int i = 0; i < 60; ++i) (void)sess_auntie.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(std::fabs(sess_auntie.snapshot().auntie_x - ax0) > 0.30f);

    // Enter safe urinal and intentionally miss onto the floor -> double splash embarrassment triggers rapid escalation!
    REQUIRE(sess_auntie.trigger_approach_urinal(sess_auntie.current_round().safe_urinal_index, true));
    for (int i = 0; i < 180 && sess_auntie.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess_auntie.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess_auntie.snapshot().beat == gp::GameBeat::Aiming);
    for (int i = 0; i < 75 && sess_auntie.snapshot().beat == gp::GameBeat::Aiming; ++i) {
        gp::SemanticInputFrame miss{};
        miss.aim_delta_yaw = (0.76f - sess_auntie.snapshot().aim_yaw) * 0.5f;
        miss.aim_delta_pitch = (-0.92f - sess_auntie.snapshot().aim_pitch) * 0.5f;
        miss.stance_lean_axis = 1.0f;
        (void)sess_auntie.update(1.0f / 60.0f, miss);
    }
    // ~1 second of floor splash with MoppingAuntie (>= ~48/s) drives embarrassment sharply higher than base 24/s!
    CHECK(sess_auntie.snapshot().embarrassment > 35.0f);
}

TEST_CASE("v0.1.5 Crowded-stall 'Are you Gay?' prompt, WeddingEnding & 50/50 Funeral-to-Wedding March gag") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    bool saw_direct_wedding = false;
    bool saw_funeral_gag = false;
    bool saw_shrug_continue = false;
    bool saw_ignore_no_penalty = false;

    for (uint64_t s = 1ULL; s < 400ULL && !(saw_direct_wedding && saw_funeral_gag && saw_shrug_continue && saw_ignore_no_penalty); ++s) {
        sess.start_new_run(s, 3u, false, 1u);
        int crowded_slot = -1;
        for (const auto& sl : sess.current_round().urinals) {
            if (sl.condition == gp::UrinalCondition::Working && (sl.has_neighbor_left || sl.has_neighbor_right)) {
                crowded_slot = sl.slot_index;
                break;
            }
        }
        if (crowded_slot < 0) continue;

        REQUIRE(sess.trigger_approach_urinal(static_cast<uint8_t>(crowded_slot), true));
        for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
            (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        if (sess.snapshot().beat != gp::GameBeat::Aiming) continue;

        // Wait up to 4.8s for "Are you Gay?" prompt to trigger
        bool prompted = false;
        for (int i = 0; i < 300 && sess.snapshot().beat == gp::GameBeat::Aiming; ++i) {
            gp::SemanticInputFrame aim{};
            aim.aim_delta_yaw = (0.24f - sess.snapshot().aim_yaw) * 0.4f;
            aim.aim_delta_pitch = (0.04f - sess.snapshot().aim_pitch) * 0.4f;
            (void)sess.update(1.0f / 60.0f, aim);
            if (sess.snapshot().gay_prompt_active) {
                prompted = true;
                break;
            }
        }
        if (!prompted) continue;

        if (!saw_ignore_no_penalty) {
            // Test ignoring the prompt -> expires peacefully with zero penalty!
            for (int i = 0; i < 340 && sess.snapshot().gay_prompt_active; ++i) {
                (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
            }
            CHECK(!sess.snapshot().gay_prompt_active);
            CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);
            saw_ignore_no_penalty = true;
            continue;
        }

        // Press [Space] Yes!
        gp::SemanticInputFrame yes_in{};
        yes_in.pulse_pressed = true;
        (void)sess.update(1.0f / 60.0f, yes_in);

        if (sess.snapshot().beat == gp::GameBeat::Aiming) {
            CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.gay_shrug.0");
            saw_shrug_continue = true;
        } else if (sess.snapshot().beat == gp::GameBeat::WeddingEnding) {
            // Check achievement unlocked
            bool has_ach = false;
            for (const auto& a : sess.save_data().unlocked_achievement_ids) {
                if (a == "secret_wedding_restroom_romance") has_ach = true;
            }
            CHECK(has_ach);
            CHECK(!sess.snapshot().wedding_in_chapel);

            // Advance 3.0s -> enters Wedding Chapel!
            for (int i = 0; i < 180; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
            CHECK(sess.snapshot().wedding_in_chapel);

            if (!sess.snapshot().wedding_funeral_gag) {
                CHECK(sess.snapshot().wedding_music == gp::WeddingMusicState::WeddingMarch);
                CHECK(!sess.snapshot().wedding_oops_caption);
                saw_direct_wedding = true;
            } else {
                // First starts solemnly with Chopin Funeral March!
                CHECK(sess.snapshot().wedding_music == gp::WeddingMusicState::FuneralMarch);
                bool got_oops_cue = false;
                bool saw_oops_pause = false;
                // Advance another 4.0s -> abruptly halts with OopsPause + caption, then transitions to WeddingMarch!
                for (int i = 0; i < 240; ++i) {
                    const auto wc = sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
                    if (wc.wedding_organ_oops) got_oops_cue = true;
                    if (sess.snapshot().wedding_music == gp::WeddingMusicState::OopsPause) saw_oops_pause = true;
                }
                CHECK(got_oops_cue);
                CHECK(saw_oops_pause);
                CHECK(sess.snapshot().wedding_oops_caption);
                CHECK(sess.snapshot().wedding_music == gp::WeddingMusicState::WeddingMarch);
                saw_funeral_gag = true;
            }
        }
    }

    CHECK(saw_ignore_no_penalty);
    CHECK(saw_shrug_continue);
    CHECK(saw_direct_wedding);
    CHECK(saw_funeral_gag);

    // Verify all v0.1.5 meshes, particle emitters & trilingual i18n keys
    const auto& th = cfg.themes.front();
    CHECK(!gp::app::build_exit_door_mesh(th).indices.empty());
    CHECK(!gp::app::build_passerby_woman_mesh().indices.empty());
    CHECK(!gp::app::build_mopping_auntie_mesh().indices.empty());
    CHECK(!gp::app::build_mop_bucket_mesh().indices.empty());
    CHECK(!gp::app::build_wedding_couple_mesh().indices.empty());
    CHECK(!gp::app::build_wedding_chapel_mesh().indices.empty());

    gp::app::FluidParticleSystem ps;
    ps.emit_clogged_splash({0.0f, 0.55f, -0.35f}, {0.0f, 1.0f, 0.0f}, 0.85f, {0.96f, 0.78f, 0.16f, 0.94f});
    ps.update_and_build(1.0f / 60.0f, {1, 0, 0}, {0, 1, 0}, {0, 0, -1});
    CHECK(ps.vertices().size() >= 44u); // 10 droplets + 4 foam puffs = 56 verts!

    ps.reset();
    ps.emit_wedding_confetti({0.0f, 3.8f, -3.5f});
    ps.update_and_build(1.0f / 60.0f, {1, 0, 0}, {0, 1, 0}, {0, 0, -1});
    CHECK(ps.vertices().size() == 12u);

    static constexpr const char* kV015Keys[] = {
        "hud.open_door_exposed", "hud.gay_prompt", "hover.urinal_exposed_door",
        "banter.open_door.0", "banter.open_door.1",
        "banter.auntie.0", "banter.auntie.1", "banter.auntie.2",
        "banter.gay_shrug.0", "banter.clogged_overflow.0",
        "wedding.badge", "wedding.exit_caption", "wedding.chapel_caption",
        "wedding.funeral_caption", "wedding.oops_caption", "wedding.next_round"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV015Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.6 P0 3-Stage Hold-It Arc (27.8s Climb -> 10s Trembling -> Wet Pants -> Sink Cover-Up)") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Lobby);
    REQUIRE(sess.snapshot().hold_it_stage == gp::HoldItStage::Climbing);

    // 1. Advance 27.0s -> still Climbing (< 1.0), NOT CringeEnding!
    for (int i = 0; i < 27 * 60; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().hold_it_stage == gp::HoldItStage::Climbing);
    CHECK(sess.snapshot().hold_it_tension > 0.94f);

    // 2. Advance 1.2s more (~28.2s total) -> crosses 1.0 and enters Stage 2: Trembling (NOT CringeEnding!)
    bool got_tremble_cue = false;
    for (int i = 0; i < 72; ++i) {
        const auto c = sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        if (c.tremble_started) got_tremble_cue = true;
    }
    CHECK(got_tremble_cue);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().hold_it_stage == gp::HoldItStage::Trembling);
    CHECK(sess.snapshot().tremble_remaining_sec > 8.5f);
    CHECK(sess.snapshot().tremble_remaining_sec <= 10.0f);

    // 2b. Verify reaching a working urinal DURING Trembling still launches normal Aiming with full 1.0 tension!
    {
        gp::GameSession sess_save = sess;
        REQUIRE(sess_save.trigger_approach_urinal(sess_save.current_round().safe_urinal_index, true));
        for (int i = 0; i < 180 && sess_save.snapshot().beat != gp::GameBeat::Aiming; ++i) {
            (void)sess_save.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        CHECK(sess_save.snapshot().beat == gp::GameBeat::Aiming);
        CHECK(sess_save.snapshot().hold_it_tension == doctest::Approx(1.0f));
    }

    // 3. Let remaining 10s trembling expire in Lobby -> Stage 3: WetPants while STILL free to roam Lobby!
    bool got_wet_splash = false;
    for (int i = 0; i < 10 * 60 + 20; ++i) {
        const auto c = sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        if (c.wet_pants_splash) got_wet_splash = true;
    }
    CHECK(got_wet_splash);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().hold_it_stage == gp::HoldItStage::WetPants);
    CHECK(sess.snapshot().wet_pants);

    // Player remains freely walkable in Lobby!
    const float z0 = sess.snapshot().player_pos.z;
    for (int i = 0; i < 15; ++i) {
        gp::SemanticInputFrame walk{};
        walk.move_forward = 1.0f;
        (void)sess.update(1.0f / 60.0f, walk);
    }
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().player_pos.z < z0 - 0.30f);

    // Urinals can no longer be used (bladder is already empty!)
    CHECK(!sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, false));
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.wet_pants_urinal.0");

    // 4. Interact with Sink during WetPants -> cleanly concludes round with SinkCoverUp ending!
    gp::AudioCueEvents cover_cues{};
    sess.interact_sink(&cover_cues);
    CHECK(cover_cues.faucet_burst);
    CHECK(cover_cues.cringe_triggered);
    CHECK(sess.snapshot().beat == gp::GameBeat::CringeEnding);
    CHECK(sess.snapshot().cringe_type == gp::CringeEndingType::SinkCoverUp);
    CHECK(!sess.snapshot().rescue_button_ready);
}

TEST_CASE("v0.1.6 Weighted Random Theme Default, Layouts & Randomized Ceiling Urinal Distributions") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();

    // Default SaveData uses "random" theme preference
    gp::SaveData def_save{};
    CHECK(def_save.settings.equipped_theme_id == gp::kRandomThemeId);

    gp::GameSession sess;
    sess.init(cfg, def_save);
    CHECK(sess.theme_preference() == gp::kRandomThemeId);

    int office_c = 0, school_c = 0, comic_c = 0, cyber_c = 0, urban_c = 0;
    int lay_classic = 0, lay_stalls = 0, lay_window = 0, lay_both = 0, lay_grand = 0;
    int ceil_spots[5]{};

    for (uint32_t i = 0; i < 500u; ++i) {
        const auto rnd = gp::generate_round(cfg, 90000ULL + i * 2657ULL, (i % 5u) + 1u, false, 1u, gp::kRandomThemeId);
        if (rnd.theme_id == "institutional_office_v1") ++office_c;
        else if (rnd.theme_id == "retro_school_90s_v1") ++school_c;
        else if (rnd.theme_id == "comic_con_v1") ++comic_c;
        else if (rnd.theme_id == "cyber_nightclub_v1") ++cyber_c;
        else if (rnd.theme_id == "urban_circuit_v1") ++urban_c;

        switch (rnd.layout) {
            case gp::RestroomLayout::Classic:          ++lay_classic; break;
            case gp::RestroomLayout::StallsOnly:       ++lay_stalls;  CHECK(rnd.stall_count >= 1u); CHECK(!rnd.has_window); break;
            case gp::RestroomLayout::ScenicWindowOnly: ++lay_window;  CHECK(rnd.stall_count == 0u); CHECK(rnd.has_window); break;
            case gp::RestroomLayout::StallsAndWindow:  ++lay_both;    CHECK(rnd.stall_count >= 1u); CHECK(rnd.has_window); break;
            case gp::RestroomLayout::GrandHall:        ++lay_grand;   CHECK(rnd.piano_style == gp::PianoStyle::Grand); CHECK(!rnd.has_window); break;
            case gp::RestroomLayout::GrandHallWindow:  ++lay_grand;   CHECK(rnd.piano_style == gp::PianoStyle::Grand); CHECK(rnd.has_window); break;
        }
        REQUIRE(rnd.ceiling_urinal_spot_index < 5u);
        ++ceil_spots[rnd.ceiling_urinal_spot_index];
    }

    // Weighted random theme across 5 venues: Office (26%) > Urban Circuit (22%) > 90s School (20%) > Comic-Con (17%) > Nightclub (15%)
    CHECK(office_c > school_c);
    CHECK(school_c > cyber_c);
    CHECK(office_c >= 105);
    CHECK(urban_c >= 80);
    CHECK(comic_c >= 65);
    CHECK(cyber_c >= 50);

    // All composable modifiers (plain, stalls, windows, both, grand salon) spawn cleanly across 500 seeds
    CHECK(lay_classic >= 55);
    CHECK(lay_stalls >= 40);
    CHECK(lay_window >= 40);
    CHECK(lay_both >= 20);
    CHECK(lay_grand >= 22);

    // Default center ceiling position (spot 0) holds highest probability (~55%), while all 4 alternate spots spawn
    CHECK(ceil_spots[0] >= 225);
    for (int s = 1; s < 5; ++s) {
        CHECK(ceil_spots[0] > ceil_spots[s] * 2);
        CHECK(ceil_spots[s] >= 25);
    }

    // Off-center ceiling urinal spotting requires view-ray alignment toward actual rolled position!
    bool verified_offcenter = false;
    for (uint64_t s = 1ULL; s < 500ULL; ++s) {
        sess.start_new_run(s, 3u, false, 1u);
        if (gp::has_anomaly(sess.current_round().global_anomalies, gp::AnomalyBit::InvertedCeilingUrinal) &&
            sess.current_round().ceiling_urinal_spot_index == 4u) { // Near Doorway (0, 3.05, 2.65)
            // Looking forward (-Z) up at pitch 0.75 should NOT spot a ceiling urinal behind us at z=2.65!
            gp::SemanticInputFrame wrong_dir{};
            wrong_dir.look_delta_y = 0.75f / 0.0025f;
            (void)sess.update(1.0f / 60.0f, wrong_dir);
            CHECK(!sess.snapshot().ceiling_urinal_spotted);

            // Turning toward the doorway (+Z, yaw=pi) and looking up DOES spot it and awards +250!
            const gp::Vec3 d = sess.current_round().ceiling_urinal_pos - sess.snapshot().player_pos;
            const float tyaw = std::atan2(d.x, -d.z);
            const float tpitch = std::atan2(d.y, std::fmax(0.05f, std::sqrt(d.x * d.x + d.z * d.z)));
            gp::SemanticInputFrame right_dir{};
            right_dir.look_delta_x = (tyaw - sess.snapshot().player_yaw) / 0.0025f;
            right_dir.look_delta_y = (tpitch - sess.snapshot().player_pitch) / 0.0025f;
            (void)sess.update(1.0f / 60.0f, right_dir);
            CHECK(sess.snapshot().ceiling_urinal_spotted);
            CHECK(sess.snapshot().score == 250);
            verified_offcenter = true;
            break;
        }
    }
    CHECK(verified_offcenter);
}

TEST_CASE("v0.1.6 Interactive Doors (Normal vs Jammed), Toilet Stalls & Dry/Wet Tissue Decorating Sandbox") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    // 1. Normal round door toggles open <-> closed cleanly
    bool tested_normal_door = false;
    bool tested_jammed_door = false;
    bool tested_stall_toilet = false;

    for (uint64_t s = 1ULL; s < 500ULL && !(tested_normal_door && tested_jammed_door && tested_stall_toilet); ++s) {
        sess.start_new_run(s, 1u, false, 1u);
        if (!tested_normal_door && !sess.current_round().open_door_event) {
            CHECK(!sess.snapshot().lobby_door_open);
            gp::AudioCueEvents c1{};
            CHECK(sess.interact_lobby_door(&c1));
            CHECK(sess.snapshot().lobby_door_open);
            CHECK(c1.door_clean_open);
            gp::AudioCueEvents c2{};
            CHECK(sess.interact_lobby_door(&c2));
            CHECK(!sess.snapshot().lobby_door_open);
            CHECK(c2.door_clean_open);
            tested_normal_door = true;
        }
        if (!tested_jammed_door && sess.current_round().open_door_event) {
            CHECK(sess.snapshot().lobby_door_open);
            gp::AudioCueEvents cj{};
            CHECK(!sess.interact_lobby_door(&cj));
            CHECK(sess.snapshot().lobby_door_open); // Stays wedged open!
            CHECK(sess.snapshot().lobby_door_jam_wiggle > 0.9f);
            CHECK(cj.door_jammed);
            CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.door_jammed.0");
            tested_jammed_door = true;
        }
        if (!tested_stall_toilet && sess.current_round().stall_count >= 1u) {
            CHECK(!sess.snapshot().stall_door_open[0]);
            gp::AudioCueEvents cs{};
            CHECK(sess.interact_stall_door(0u, &cs));
            CHECK(sess.snapshot().stall_door_open[0]);
            CHECK(cs.door_clean_open);
            CHECK(sess.interact_stall_door(0u, &cs));
            CHECK(!sess.snapshot().stall_door_open[0]);
            tested_stall_toilet = true;
        }
    }
    CHECK(tested_normal_door);
    CHECK(tested_jammed_door);
    CHECK(tested_stall_toilet);

    // 2. Dry Tissue Pickup -> Direct Dry Stick -> Pickup -> Wet at Sink -> Wet Stick -> Fixed 64 Pool Wrap & Next-Round Clear!
    sess.start_new_run(88421ULL, 1u, false, 1u);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::None);
    CHECK(sess.snapshot().placed_tissue_count == 0u);

    gp::AudioCueEvents tc{};
    sess.interact_tissue_dispenser(&tc);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::Dry);
    CHECK(tc.tissue_grab);

    // Stick Dry tissue straight onto back wall (-Z)
    gp::AudioCueEvents sd{};
    CHECK(sess.try_stick_held_tissue_along_view(&sd));
    CHECK(sd.tissue_stick_dry);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::None);
    CHECK(sess.snapshot().placed_dry_tissue_count == 1u);
    CHECK(sess.snapshot().placed_wet_tissue_count == 0u);

    // Grab another Dry tissue -> wet it at Sink -> stick Wet tissue!
    sess.interact_tissue_dispenser(&tc);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::Dry);
    gp::AudioCueEvents wt{};
    sess.interact_sink(&wt);
    CHECK(wt.faucet_burst);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::Wet);
    CHECK(sess.snapshot().sink_wetting_flash > 0.5f);

    gp::AudioCueEvents sw{};
    CHECK(sess.try_stick_held_tissue_along_view(&sw));
    CHECK(sw.tissue_stick_wet);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::None);
    CHECK(sess.snapshot().placed_wet_tissue_count == 1u);
    CHECK(sess.snapshot().placed_tissue_count == 2u);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.tissue_stick_wet.0");

    // Verify PlacedTissueBuilder emits distinct dry & wet geometry with zero allocations
    gp::app::PlacedTissueBuilder tb;
    tb.build(sess.placed_tissues(), sess.floor_plan());
    CHECK(tb.dry_indices().size() == 9u);
    CHECK(tb.wet_indices().size() == 6u);

    // Stick a wet tissue onto the closed Exit Door (+Z, yaw=pi) and confirm it attaches to door 0 & swings with it!
    gp::SemanticInputFrame turn_door{};
    turn_door.look_delta_x = gp::kPi / 0.0025f;
    (void)sess.update(1.0f / 60.0f, turn_door);
    sess.interact_tissue_dispenser();
    sess.interact_sink();
    CHECK(sess.try_stick_held_tissue_along_view());
    bool found_door_attached = false;
    for (const auto& pt : sess.placed_tissues()) {
        if (pt.active && pt.attached_door == 0) {
            found_door_attached = true;
            break;
        }
    }
    CHECK(found_door_attached);
    gp::app::PlacedTissueBuilder tb_closed, tb_open;
    tb_closed.build(sess.placed_tissues(), sess.floor_plan(), 0.0f);
    tb_open.build(sess.placed_tissues(), sess.floor_plan(), 1.68f);
    REQUIRE(tb_closed.wet_vertices().size() == tb_open.wet_vertices().size());
    CHECK(gp::distance(tb_closed.wet_vertices().back().pos, tb_open.wet_vertices().back().pos) > 0.35f);

    // Fill past 64-slot ring buffer capacity (70 tissues) -> strictly capped at 64, zero crash/alloc
    for (int i = 0; i < 70; ++i) {
        sess.interact_tissue_dispenser();
        if (i % 2 == 0) sess.interact_sink();
        CHECK(sess.try_stick_held_tissue_along_view());
    }
    CHECK(sess.snapshot().placed_tissue_count == gp::GameSession::kMaxPlacedTissues);

    // Advancing to next round clears placed tissues cleanly
    sess.advance_to_next_round();
    CHECK(sess.snapshot().placed_tissue_count == 0u);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::None);

    // 3. Verify all new v0.1.6 procedural meshes (3 theme scenic windows, stalls, toilets, tissue box, held tissues) & shader + i18n!
    for (const auto& th : cfg.themes) {
        gp::Pcg32 prng(1234ULL, 5678ULL);
        const auto fp_scenic = gp::build_floor_plan_spec(gp::FloorPlanKind::OpenScenic, prng, 4u);
        CHECK(!gp::app::build_floor_plan_room_mesh(th, fp_scenic).indices.empty());
        CHECK(!gp::app::build_stall_enclosure_mesh(th, 2u).indices.empty());
        CHECK(!gp::app::build_stall_door_mesh(th).indices.empty());
        CHECK(!gp::app::build_toilet_mesh(th).indices.empty());
        CHECK(!gp::app::build_tissue_dispenser_mesh(th).indices.empty());
    }
    CHECK(!gp::app::build_held_tissue_mesh(false).indices.empty());
    CHECK(!gp::app::build_held_tissue_mesh(true).indices.empty());
    const std::string wt_fs(gp::rhi::shaders::kWetTissueFragBody);
    CHECK(wt_fs.find("damp_halo") != std::string::npos);

    static constexpr const char* kV016Keys[] = {
        "theme.random.name", "cringe.sink_cover_up", "hud.sink_cover_up_heading",
        "hud.trembling_short", "hud.wet_pants_short", "hud.trembling_banner", "hud.wet_pants_banner",
        "hud.holding_dry_tissue", "hud.holding_wet_tissue",
        "hover.sink_cover_up", "hover.sink_wet_tissue", "hover.sink_rinse",
        "hover.tissue_grab", "hover.tissue_drop", "hover.tissue_stick_dry", "hover.tissue_stick_wet",
        "hover.door_open", "hover.door_close", "hover.door_jammed",
        "hover.stall_open", "hover.stall_close", "hover.toilet",
        "banter.tremble.0", "banter.tremble.1", "banter.wet_pants.0", "banter.wet_pants_urinal.0",
        "banter.door_jammed.0", "banter.toilet_quip.0", "banter.toilet_quip.1",
        "banter.tissue_grab.0", "banter.tissue_wet.0", "banter.tissue_stick_wet.0"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV016Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.7 P0/P1 1:1 Synced Final Drop verdict hold & Free-Walk Sink Wash vs Unwashed Escape") {
    const gp::GameConfig cfg = gp::make_default_config();

    auto run_to_final_drop = [&](gp::GameSession& s, uint64_t seed) {
        s.init(cfg, gp::SaveData{});
        s.start_new_run(seed, 1u, false, 1u);
        REQUIRE(s.trigger_approach_urinal(s.current_round().safe_urinal_index, true));
        for (int i = 0; i < 3600 && s.snapshot().beat != gp::GameBeat::FinalDrop; ++i) {
            gp::SemanticInputFrame f{};
            if (s.snapshot().beat == gp::GameBeat::Aiming) {
                const float tau_lift = (1.0f - s.snapshot().tau_remaining) * 0.25f;
                f.aim_delta_yaw = (0.25f - s.snapshot().aim_yaw) * 0.45f;
                f.aim_delta_pitch = (-0.02f + tau_lift - s.snapshot().aim_pitch) * 0.45f;
                f.pressure_throttle = 1.25f;
                if (s.snapshot().sound_light_dark) f.pulse_pressed = (i % 15 == 0);
            }
            (void)s.update(1.0f / 60.0f, f);
        }
        REQUIRE(s.snapshot().beat == gp::GameBeat::FinalDrop);
    };

    // 1. Verify ring hits 1.00 precisely at final_drop_target_sec, awards +450 Perfect, holds ~0.52s,
    //    and returns FREE-WALK control right in front of the urinal (NO auto-teleport to sink!)
    gp::GameSession sess_washed;
    run_to_final_drop(sess_washed, 88421ULL);
    const float target_sec = sess_washed.snapshot().final_drop_target_sec;
    CHECK(target_sec >= 0.45f);
    CHECK(target_sec <= 1.25f);

    float elapsed = 0.0f;
    while (elapsed + 1.0f / 120.0f < target_sec) {
        (void)sess_washed.update(1.0f / 120.0f, gp::SemanticInputFrame{});
        elapsed += 1.0f / 120.0f;
    }
    // Exactly at target_sec, ring phase is 1.00!
    CHECK(sess_washed.snapshot().final_drop_ring_phase == doctest::Approx(1.0f).epsilon(0.03));

    const int64_t score_pre_fd = sess_washed.snapshot().score;
    gp::SemanticInputFrame shake_in{};
    shake_in.pulse_pressed = true;
    const auto fd_cues = sess_washed.update(1.0f / 60.0f, shake_in);
    CHECK(fd_cues.final_drop_shake);
    CHECK(fd_cues.final_drop_perfect_ding);
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::FinalDrop); // Holds ~0.52s verdict banner!
    CHECK(sess_washed.snapshot().final_drop_verdict == gp::FinalDropVerdict::Perfect);
    CHECK(sess_washed.snapshot().score == score_pre_fd + 450);

    // Still holding at 0.30s, then transitions cleanly to free-walk Lobby right in front of the urinal by 0.60s!
    for (int i = 0; i < 18; ++i) (void)sess_washed.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::FinalDrop);
    for (int i = 0; i < 24; ++i) (void)sess_washed.update(1.0f / 60.0f, gp::SemanticInputFrame{});

    CHECK(sess_washed.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess_washed.snapshot().post_aim_phase);
    CHECK(!sess_washed.snapshot().hands_washed);
    const float expected_ux = sess_washed.urinal_world_x(sess_washed.snapshot().selected_urinal);
    CHECK(sess_washed.snapshot().player_pos.x == doctest::Approx(expected_ux).epsilon(0.05));
    CHECK(sess_washed.snapshot().player_pos.z < 1.0f);

    // Voluntary Sink Wash -> ExitFaucet -> Hygiene Bonus -> back to free-walk Lobby -> Exit Door -> Clean Exit!
    sess_washed.interact_sink();
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::ExitFaucet);
    const int64_t score_pre_wash = sess_washed.snapshot().score;
    for (int i = 0; i < 40 && sess_washed.snapshot().beat == gp::GameBeat::ExitFaucet; ++i) {
        gp::SemanticInputFrame w{};
        w.pulse_pressed = (i % 10 == 0);
        (void)sess_washed.update(1.0f / 60.0f, w);
    }
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess_washed.snapshot().post_aim_phase);
    CHECK(sess_washed.snapshot().hands_washed);
    CHECK(sess_washed.snapshot().score == score_pre_wash + 250);

    CHECK(sess_washed.interact_lobby_door());
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::ExitDoor);
    gp::SemanticInputFrame door_in{};
    if (sess_washed.snapshot().door_is_push) door_in.pulse_pressed = true;
    else door_in.secondary_pressed = true;
    (void)sess_washed.update(1.0f / 60.0f, door_in);
    CHECK(sess_washed.snapshot().beat == gp::GameBeat::ExhibitionSummary);
    CHECK(sess_washed.snapshot().clean_wash_exit);
    CHECK(!sess_washed.snapshot().unwashed_escape);
    const auto washed_pixels = sess_washed.exhibition_card().pixels;

    // 2. Too-Early Final Drop -> SHOE SLAP! (-80) + Unwashed Escape directly out Exit Door!
    gp::GameSession sess_unwashed;
    run_to_final_drop(sess_unwashed, 88421ULL);
    const int64_t pre_slap_score = sess_unwashed.snapshot().score;
    // Immediately press Space way too early (at 0.05s << target_sec)!
    for (int i = 0; i < 3; ++i) (void)sess_unwashed.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    const auto slap_cues = sess_unwashed.update(1.0f / 60.0f, shake_in);
    CHECK(slap_cues.final_drop_shake);
    CHECK(slap_cues.final_drop_shoe_slap);
    CHECK(sess_unwashed.snapshot().final_drop_verdict == gp::FinalDropVerdict::ShoeSlap);
    CHECK(sess_unwashed.snapshot().score == std::max<int64_t>(0, pre_slap_score - 80));

    // Wait out 0.52s verdict hold -> free-walk Lobby -> sneak straight out Exit Door WITHOUT washing!
    for (int i = 0; i < 40; ++i) (void)sess_unwashed.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    REQUIRE(sess_unwashed.snapshot().beat == gp::GameBeat::Lobby);
    REQUIRE(sess_unwashed.snapshot().post_aim_phase);
    CHECK(!sess_unwashed.snapshot().hands_washed);

    CHECK(sess_unwashed.interact_lobby_door());
    REQUIRE(sess_unwashed.snapshot().beat == gp::GameBeat::ExitDoor);
    (void)sess_unwashed.update(1.0f / 60.0f, door_in);
    CHECK(sess_unwashed.snapshot().beat == gp::GameBeat::ExhibitionSummary);
    CHECK(sess_unwashed.snapshot().unwashed_escape);
    CHECK(!sess_unwashed.snapshot().clean_wash_exit);
    CHECK(std::string(sess_unwashed.snapshot().banter_loc_key) == "banter.unwashed_escape.0");
    // Unwashed Escape card must visibly differ from Clean Wash Certified card (stamped red badge!)
    CHECK(sess_unwashed.exhibition_card().pixels != washed_pixels);
}

TEST_CASE("v0.1.7 P1/P2 Deterministic Stream-Gesture Recognizer (← ↑ ↓ → V ∧ O) & Speaker Rhythm Track") {
    gp::StreamGestureRecognizer rec;
    constexpr float dt = 1.0f / 120.0f;

    // 1. Idle jitter produces strictly ZERO false positives
    rec.reset();
    for (int i = 0; i < 72; ++i) {
        rec.push_sample(dt, 0.002f * std::sin(i * 0.7f), 0.002f * std::cos(i * 1.1f));
    }
    CHECK(rec.classify() == gp::StreamGesture::None);

    // 2. Cardinal flicks: Left, Right, Up, Down
    auto feed_line = [&](float tx, float ty, int steps) {
        rec.reset();
        for (int i = 0; i < steps; ++i) rec.push_sample(dt, tx / static_cast<float>(steps), ty / static_cast<float>(steps));
    };
    feed_line(-0.18f, 0.01f, 18); CHECK(rec.classify() == gp::StreamGesture::Left);
    feed_line( 0.18f, -0.01f, 18); CHECK(rec.classify() == gp::StreamGesture::Right);
    feed_line( 0.01f,  0.17f, 18); CHECK(rec.classify() == gp::StreamGesture::Up);
    feed_line(-0.01f, -0.17f, 18); CHECK(rec.classify() == gp::StreamGesture::Down);

    // 3. 'V' gesture (down-then-up dip with horizontal progression)
    rec.reset();
    for (int i = 0; i < 16; ++i) rec.push_sample(dt, 0.008f, -0.011f);
    for (int i = 0; i < 16; ++i) rec.push_sample(dt, 0.008f,  0.011f);
    CHECK(rec.classify() == gp::StreamGesture::Vee);
    CHECK(rec.matches_target(gp::StreamGesture::Vee));

    // 4. '∧' gesture (up-then-down arch with horizontal progression)
    rec.reset();
    for (int i = 0; i < 16; ++i) rec.push_sample(dt, 0.008f,  0.011f);
    for (int i = 0; i < 16; ++i) rec.push_sample(dt, 0.008f, -0.011f);
    CHECK(rec.classify() == gp::StreamGesture::Caret);
    CHECK(rec.matches_target(gp::StreamGesture::Caret));

    // 5. 'O' gesture (full circular swirl — BOTH counter-clockwise AND clockwise!)
    for (float dir_sign : {1.0f, -1.0f}) {
        rec.reset();
        float prev_x = 0.12f, prev_y = 0.0f;
        for (int i = 1; i <= 48; ++i) {
            const float ang = dir_sign * (static_cast<float>(i) / 48.0f) * gp::kTwoPi * 0.92f;
            const float nx = 0.12f * std::cos(ang);
            const float ny = 0.12f * std::sin(ang);
            rec.push_sample(dt, nx - prev_x, ny - prev_y);
            prev_x = nx; prev_y = ny;
        }
        CHECK(rec.classify() == gp::StreamGesture::Circle);
        CHECK(rec.matches_target(gp::StreamGesture::Circle));
    }

    // 6. Verify AimGestureTrack activates in Aiming, grants acoustic masking, and scores on-beat gesture hits!
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.debug_force_speaker_music(0u);
    REQUIRE(sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, true));
    for (int i = 0; i < 180 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Aiming);
    CHECK(sess.snapshot().speaker_music_active);
    // Advance 1.0s -> speaker music provides full acoustic masking AND visible gesture prompts appear!
    for (int i = 0; i < 60; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    CHECK(sess.snapshot().acoustics.masking_phase == gp::MaskingPhase::Active);
    CHECK(sess.snapshot().acoustics.active_source == gp::MaskingSource::SpeakerMusic);
    CHECK(sess.snapshot().gesture_prompt_count >= 1u);
}

TEST_CASE("v0.1.7 P2 Full 88-Key Piano Frequencies, Black-Key Priority, Dual Interaction, Layouts & 4-Lane Mini-Game") {
    // 1. Exact 88-key count (52 white + 36 black) & strictly ascending equal-temperament frequencies!
    int white_cnt = 0, black_cnt = 0;
    float prev_freq = 0.0f;
    for (int k = 0; k < gp::kPianoKeyCount; ++k) {
        const int midi = gp::kPianoMidiMin + k;
        const float f = gp::piano_midi_to_freq(midi);
        CHECK(f > prev_freq);
        prev_freq = f;
        if (gp::piano_key_is_black(k)) ++black_cnt;
        else ++white_cnt;
    }
    CHECK(white_cnt == 52);
    CHECK(black_cnt == 36);
    CHECK(gp::piano_midi_to_freq(21) == doctest::Approx(27.5f).epsilon(0.01));
    CHECK(gp::piano_midi_to_freq(69) == doctest::Approx(440.0f).epsilon(0.01));
    CHECK(gp::piano_midi_to_freq(108) == doctest::Approx(4186.01f).epsilon(0.05));

    // 2. Black-key raycast priority wins over underlying white keys (36/36) & all 52 white keys hit cleanly!
    for (gp::PianoStyle st : {gp::PianoStyle::Upright, gp::PianoStyle::Grand}) {
        const float fz = (st == gp::PianoStyle::Grand) ? 4.40f : 3.60f;
        const gp::PianoPlacement pl = gp::make_piano_placement(st, fz);

        for (int k = 0; k < gp::kPianoKeyCount; ++k) {
            const gp::PianoKeyBounds kb = gp::compute_piano_key_bounds(pl, k);
            const gp::Vec3 target_local = kb.is_black
                ? gp::Vec3{0.5f * (kb.bmin.x + kb.bmax.x), kb.bmax.y, 0.5f * (kb.bmin.z + kb.bmax.z)}
                : gp::Vec3{0.5f * (kb.bmin.x + kb.bmax.x), kb.bmax.y, kb.bmin.z + 0.025f};
            const gp::Vec3 target_pt = pl.pose.to_world(target_local);
            const gp::Vec3 ray_o = pl.pose.to_world({target_local.x, target_local.y + 0.55f, target_local.z - 0.15f});
            const gp::Vec3 ray_d = gp::normalize_safe(target_pt - ray_o);
            const auto hit = gp::raycast_piano(pl, ray_o, ray_d);
            REQUIRE(hit.kind == gp::PianoHitKind::Key);
            CHECK(hit.key_idx == k);
        }

        // Non-key body raycast hits PianoHitKind::Body
        const gp::Vec3 body_pt = pl.pose.to_world({pl.keybed_center.x, pl.body_max.y - 0.15f, pl.body_max.z - 0.10f});
        const gp::Vec3 body_o = pl.pose.to_world({pl.keybed_center.x, pl.body_max.y - 0.05f, pl.keybed_center.z - 0.90f});
        const auto bhit = gp::raycast_piano(pl, body_o, gp::normalize_safe(body_pt - body_o));
        CHECK(bhit.kind == gp::PianoHitKind::Body);

        // Verify valid walkable clearance & zero overlap with urinals (Z <= -0.15), door (X in [-0.57, 0.57]), or left counter!
        const gp::RoomDims rd = gp::room_dims_for_layout(
            st == gp::PianoStyle::Grand ? gp::RestroomLayout::GrandHall : gp::RestroomLayout::Classic);
        const gp::Vec3 wmin = pl.pose.to_world(pl.body_min);
        const gp::Vec3 wmax = pl.pose.to_world(pl.body_max);
        CHECK(wmin.z > 0.50f);              // Clear of urinals
        CHECK(wmax.x < -0.60f);             // Clear of exit doorway
        CHECK(wmin.x > rd.min_x + 0.65f);   // Clear of left wall sink/board counter!
        CHECK(wmax.z <= rd.max_z + 0.01f);  // Strictly inside room walls!
    }

    // 3. Dual Interaction Rule inside GameSession (Click key = free-play in Lobby; Click body OR Press E = PianoRhythm!)
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    bool found_upright = false, found_grand = false;
    uint64_t grand_seed = 0;
    for (uint64_t s = 1ULL; s < 500ULL && !(found_upright && found_grand); ++s) {
        sess.start_new_run(s, 1u, false, 1u);
        if (sess.current_round().piano_style == gp::PianoStyle::Upright) found_upright = true;
        if (sess.current_round().piano_style == gp::PianoStyle::Grand) {
            found_grand = true;
            grand_seed = s;
        }
    }
    CHECK(found_upright);
    CHECK(found_grand);

    sess.start_new_run(grand_seed, 1u, false, 1u);
    REQUIRE(sess.snapshot().piano_style == gp::PianoStyle::Grand);
    const auto& pl = sess.current_round().piano;

    // Walk right in front of middle C (MIDI 60 -> key_idx = 39) and aim straight at key 39!
    const gp::PianoKeyBounds c4 = gp::compute_piano_key_bounds(pl, 39);
    const gp::Vec3 c4_local{0.5f * (c4.bmin.x + c4.bmax.x), c4.bmax.y, c4.bmin.z + 0.025f};
    const gp::Vec3 c4_pt = pl.pose.to_world(c4_local);
    const gp::Vec3 stand_pt = pl.pose.to_world({c4_local.x, 1.62f, pl.keybed_center.z - 0.65f});
    for (int step_i = 0; step_i < 240; ++step_i) {
        if (std::fabs(sess.snapshot().player_pos.x - stand_pt.x) <= 0.08f &&
            std::fabs(sess.snapshot().player_pos.z - stand_pt.z) <= 0.08f) break;
        gp::SemanticInputFrame mv{};
        const float dx = stand_pt.x - sess.snapshot().player_pos.x;
        const float dz = stand_pt.z - sess.snapshot().player_pos.z;
        mv.move_strafe = gp::clamp_val(dx * 3.0f, -1.0f, 1.0f);
        mv.move_forward = gp::clamp_val(-dz * 3.0f, -1.0f, 1.0f);
        (void)sess.update(1.0f / 60.0f, mv);
    }
    const gp::Vec3 look_d = c4_pt - sess.snapshot().player_pos;
    const float tyaw = std::atan2(look_d.x, -look_d.z);
    const float tpitch = std::atan2(look_d.y, std::fmax(0.05f, std::sqrt(look_d.x * look_d.x + look_d.z * look_d.z)));
    gp::SemanticInputFrame aim_key{};
    aim_key.look_delta_x = (tyaw - sess.snapshot().player_yaw) / 0.0025f;
    aim_key.look_delta_y = (tpitch - sess.snapshot().player_pitch) / 0.0025f;
    (void)sess.update(1.0f / 60.0f, aim_key);
    REQUIRE(sess.snapshot().hovered_target == gp::LobbyTarget::PianoKey);
    REQUIRE(sess.snapshot().hovered_piano_key == 39);

    // Direct Left-Click on key 39 -> plays MIDI 60 (~261.63 Hz) AND stays in Lobby (NOT PianoRhythm!)
    gp::SemanticInputFrame click_key{};
    click_key.primary_click_pressed = true;
    const auto key_cues = sess.update(1.0f / 60.0f, click_key);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(key_cues.piano_note_midi == 60u);
    CHECK(sess.snapshot().last_piano_midi == 60u);
    CHECK(sess.snapshot().last_piano_freq == doctest::Approx(261.626f).epsilon(0.05));

    // Pressing E while aiming at the piano key -> enters 4-Lane PianoRhythm Mini-Game!
    gp::SemanticInputFrame press_e{};
    press_e.interact_pressed = true;
    (void)sess.update(1.0f / 60.0f, press_e);
    CHECK(sess.snapshot().beat == gp::GameBeat::PianoRhythm);

    // Hit first several notes on time across PianoRhythm and verify MIDI notes & Dignity Coin cap!
    int hits_scored = 0;
    for (int t = 0; t < 800; ++t) {
        gp::SemanticInputFrame pf{};
        // Trigger any lane whose note is right on the hit line (norm_y ~ 1.0)
        for (uint8_t ni = 0; ni < sess.snapshot().piano_visible_note_count; ++ni) {
            const auto& vn = sess.snapshot().piano_visible_notes[ni];
            if (vn.state == 0u && vn.norm_y >= 0.96f && vn.norm_y <= 1.04f) {
                pf.piano_lane_pressed[vn.lane] = true;
            }
        }
        const auto pc = sess.update(1.0f / 60.0f, pf);
        if (pc.piano_note_midi >= 21u) ++hits_scored;
        if (sess.snapshot().piano_rhythm_finished) break;
    }
    CHECK(hits_scored >= 20);
    CHECK(sess.snapshot().piano_rhythm_max_combo >= 20);
    CHECK(sess.snapshot().piano_coins_earned_round == gp::kPianoMaxCoinsPerRound);

    // Esc exits PianoRhythm cleanly back to Lobby
    gp::SemanticInputFrame esc{};
    esc.pause_pressed = true;
    (void)sess.update(1.0f / 60.0f, esc);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);

    // 4. Verify Upright & Grand Piano procedural meshes, PianoKeyboardBuilder (88 keys), particles & trilingual i18n!
    const auto pl_up = gp::make_piano_placement(gp::PianoStyle::Upright, 3.60f);
    const auto pl_gr = gp::make_piano_placement(gp::PianoStyle::Grand, 4.40f);
    CHECK(!gp::app::build_piano_upright_mesh(pl_up).indices.empty());
    CHECK(!gp::app::build_piano_grand_mesh(pl_gr).indices.empty());
    gp::app::PianoKeyboardBuilder pkb;
    std::array<float, gp::kPianoKeyCount> kp{};
    kp[39] = 1.0f;
    pkb.build(pl_gr, kp, 40);
    CHECK(pkb.vertices().size() == static_cast<std::size_t>(gp::kPianoKeyCount) * 24u);
    CHECK(pkb.indices().size() == static_cast<std::size_t>(gp::kPianoKeyCount) * 36u);

    static constexpr const char* kV017Keys[] = {
        "hud.final_drop_perfect", "hud.final_drop_shoe_slap",
        "hud.post_aim_washed", "hud.post_aim_unwashed",
        "hud.post_aim_banner_washed", "hud.post_aim_banner_unwashed",
        "hud.gesture_track_title", "rhythm.perfect", "rhythm.great", "rhythm.miss",
        "style.gesture_perfect", "style.gesture_great",
        "exhibition.unwashed_badge", "exhibition.washed_badge",
        "hover.sink_wash_bonus", "hover.door_exit_washed", "hover.door_exit_unwashed",
        "hover.piano_key", "hover.piano_upright_body", "hover.piano_grand_body",
        "piano.title_upright", "piano.title_grand",
        "piano.song.fur_elise", "piano.song.twinkle_star", "piano.song.wedding_funeral",
        "piano.song_complete", "piano.replay",
        "banter.post_aim_freewalk.0", "banter.post_aim_urinal.0",
        "banter.washed_hands.0", "banter.unwashed_escape.0", "banter.speaker_sudden.0",
        "banter.piano_freeplay.0", "banter.piano_applause.0", "banter.piano_applause.1", "banter.piano_applause.2"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV017Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.8 P0/P1 All 9 World Floor Plans: Walkability, L-Shape Cutout, Center Island Loop, Spawn & Ceiling") {
    const gp::GameConfig cfg = gp::make_default_config();
    const gp::RestroomTheme& th = cfg.themes.front();

    for (int k = 0; k < static_cast<int>(gp::FloorPlanKind::Count); ++k) {
        const auto kind = static_cast<gp::FloorPlanKind>(k);
        gp::Pcg32 rng(123456ULL + static_cast<uint64_t>(k) * 7919ULL, 0xA1B2C3D4ULL);
        const gp::FloorPlanSpec fp = gp::build_floor_plan_spec(kind, rng, 4u);

        // 1. Spawn point strictly walkable AND looking INTO the room (0.75m ahead along spawn_yaw is walkable!)
        CHECK(fp.is_point_walkable(fp.spawn_pos.x, fp.spawn_pos.z));
        const gp::Vec3 look_fwd{std::sin(fp.spawn_yaw), 0.0f, -std::cos(fp.spawn_yaw)};
        const gp::Vec3 ahead = fp.spawn_pos + look_fwd * 0.75f;
        CHECK(fp.is_point_walkable(ahead.x, ahead.z, 0.25f, 0.10f));

        // 2. All urinal standing spots sit cleanly inside walkable room space without overlapping solid obstacles
        REQUIRE(fp.urinal_count >= 2u);
        for (uint8_t ui = 0; ui < fp.urinal_count; ++ui) {
            const gp::Vec3 st = fp.urinal_stand_pos(ui, 0.34f, 1.60f);
            CHECK(fp.is_point_walkable(st.x, st.z, 0.28f, 0.14f));
        }

        // 3. Every InvertedCeilingUrinal candidate spot sits strictly beneath a valid ceiling surface!
        REQUIRE(fp.ceiling_spot_count >= 3u);
        for (uint8_t ci = 0; ci < fp.ceiling_spot_count; ++ci) {
            CHECK(fp.is_under_valid_ceiling(fp.ceiling_spots[ci].x, fp.ceiling_spots[ci].z));
        }

        // 4. Cleaning Auntie patrol endpoints sit strictly inside walkable space
        CHECK(fp.is_point_walkable(fp.auntie_patrol_a.x, fp.auntie_patrol_a.z, 0.30f, 0.15f));
        CHECK(fp.is_point_walkable(fp.auntie_patrol_b.x, fp.auntie_patrol_b.z, 0.30f, 0.15f));

        // 5. Procedural 3D architecture mesh builds cleanly for every topology
        const auto room_mesh = gp::app::build_floor_plan_room_mesh(th, fp);
        CHECK(room_mesh.vertices.size() >= 60u);
        CHECK(room_mesh.indices.size() >= 90u);
    }

    // Verify L-Shaped blind cutout corner is strictly non-walkable while walking around the bend succeeds!
    {
        gp::Pcg32 rng(777ULL, 999ULL);
        const gp::FloorPlanSpec lfp = gp::build_floor_plan_spec(gp::FloorPlanKind::LShaped, rng, 4u);
        CHECK(lfp.zone_count == 2u);
        CHECK(!lfp.is_point_walkable(1.60f, 4.20f)); // Exterior blind cutout void!
        CHECK(!lfp.is_point_walkable(0.95f, 3.10f)); // Exterior blind cutout void!
        CHECK(!lfp.is_under_valid_ceiling(1.60f, 4.20f));

        // Smooth walking path from Wing B entrance (-1.4, 5.0) -> L-bend (-1.4, 1.2) -> Wing A right (1.6, 1.2)
        gp::Vec3 p = lfp.spawn_pos;
        const gp::Vec3 waypoints[3] = {{-1.40f, 1.62f, 2.40f}, {-1.40f, 1.62f, 1.15f}, {1.60f, 1.62f, 1.15f}};
        for (const auto& wp : waypoints) {
            for (int step = 0; step < 60; ++step) {
                const gp::Vec3 d = wp - p;
                if (gp::length(d) < 0.05f) break;
                p = lfp.resolve_walk_position(p, p + gp::normalize_safe(d) * 0.08f);
            }
            CHECK(gp::distance(p, wp) < 0.12f);
        }
        // Attempting to walk directly into the blind corner (1.5, 4.0) from Wing A is blocked by the inner wall!
        gp::Vec3 blocked = p;
        for (int step = 0; step < 60; ++step) {
            blocked = lfp.resolve_walk_position(blocked, blocked + gp::Vec3{0.0f, 0.0f, 0.08f});
        }
        CHECK(blocked.z <= 2.15f);
    }

    // Verify CenterIsland blocks walking through the middle core while supporting a full 360-deg loop!
    {
        gp::Pcg32 rng(888ULL, 111ULL);
        const gp::FloorPlanSpec cifp = gp::build_floor_plan_spec(gp::FloorPlanKind::CenterIsland, rng, 5u);
        CHECK(cifp.has_center_island);
        CHECK(!cifp.is_point_walkable(0.0f, 0.0f)); // Solid plumbing island core!
        // 4 cardinal loop points around the island are all walkable!
        CHECK(cifp.is_point_walkable(-2.75f,  0.00f));
        CHECK(cifp.is_point_walkable( 0.00f, -1.45f));
        CHECK(cifp.is_point_walkable( 2.75f,  0.00f));
        CHECK(cifp.is_point_walkable( 0.00f,  1.85f));
        // Back-to-back urinals sit on two distinct banks (front yaw=0, rear yaw=pi)
        CHECK(cifp.urinal_bank_id[0] == 0u);
        CHECK(cifp.urinal_bank_id[cifp.urinal_count - 1u] == 1u);
    }
}

TEST_CASE("v0.1.8 P1 500-Seed Floor-Plan Distribution (Classic Highest), Divider States & Ultra-Dense Micro-Urinals") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();

    int plan_counts[static_cast<int>(gp::FloorPlanKind::Count)]{};
    int div_normal = 0, div_broken = 0, div_none = 0;
    int ultra_dense_rounds = 0;
    bool checked_broken_tilt = false;
    bool checked_dense_sdf = false;

    for (uint32_t i = 0; i < 500u; ++i) {
        const auto rnd = gp::generate_round(cfg, 42000ULL + i * 3571ULL, (i % 6u) + 1u, false, 1u, gp::kRandomThemeId);
        const auto& fp = rnd.floor_plan;
        ++plan_counts[static_cast<int>(fp.kind)];

        // Every ceiling urinal spot is strictly valid
        CHECK(fp.is_under_valid_ceiling(rnd.ceiling_urinal_pos.x, rnd.ceiling_urinal_pos.z));

        if (fp.divider_state == gp::DividerState::Normal) ++div_normal;
        else if (fp.divider_state == gp::DividerState::Broken) {
            ++div_broken;
            for (uint8_t d = 0; d < fp.divider_count; ++d) {
                if (fp.dividers[d].broken && std::fabs(fp.dividers[d].tilt_z) >= 0.08f && std::fabs(fp.dividers[d].tilt_z) <= 0.22f) {
                    checked_broken_tilt = true;
                }
            }
        } else {
            ++div_none;
            CHECK(fp.divider_count == 0u);
        }

        if (fp.ultra_dense_urinals) {
            ++ultra_dense_rounds;
            CHECK(rnd.urinal_count >= 5u);
            CHECK(rnd.urinal_count <= 6u);
            CHECK(fp.urinal_spacing == doctest::Approx(0.46f));
            CHECK(fp.divider_count == 0u);
            for (const auto& sl : rnd.urinals) {
                CHECK(sl.style == gp::UrinalStyle::StandardPorcelain);
                CHECK(sl.porcelain_size == gp::PorcelainSizeVariant::Compact);
            }
            if (!checked_dense_sdf) {
                const auto sdf = gp::make_styled_urinal_sdf(cfg.urinal_sdf, 0u, 0.0f, 0.0f, 1u);
                CHECK(sdf.bowl_half_extents.x <= 0.16f);
                CHECK(sdf.bowl_half_extents.x * 2.0f < fp.urinal_spacing); // Adjacent bowls never interpenetrate!
                checked_dense_sdf = true;
            }
        }
    }

    // Classic holds the highest single probability (~32%), and EVERY single one of the 9 floor plans spawns cleanly!
    const int classic_n = plan_counts[static_cast<int>(gp::FloorPlanKind::Classic)];
    CHECK(classic_n >= 120);
    for (int k = 1; k < static_cast<int>(gp::FloorPlanKind::Count); ++k) {
        CHECK(classic_n > plan_counts[k] * 2);
        CHECK(plan_counts[k] >= 15);
    }

    // Divider states (Normal > Broken & None) + ultra-dense micro-urinal rows all spawn cleanly
    CHECK(div_normal > div_broken * 2);
    CHECK(div_broken >= 30);
    CHECK(div_none >= 40);
    CHECK(checked_broken_tilt);
    CHECK(ultra_dense_rounds >= 30);
    CHECK(checked_dense_sdf);
    CHECK(!gp::app::build_broken_divider_mesh(cfg.themes.front()).indices.empty());
}

TEST_CASE("v0.1.8 P2 Talkable Cleaning Auntie: Raycast, Patrol Pause, Context-Aware Dialogue, [Space] Reply & i18n") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    // 1. Default polite small talk + raycast hover + patrol pause + [Space] reply!
    sess.start_new_run(88421ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
    sess.debug_enable_auntie();
    REQUIRE(sess.snapshot().auntie_active);

    // Aim directly at Auntie from Lobby spawn and verify raycast hits LobbyTarget::CleaningAuntie!
    const gp::Vec3 auntie_torso{sess.snapshot().auntie_pos.x, 1.05f, sess.snapshot().auntie_pos.z};
    const gp::Vec3 to_a = auntie_torso - sess.snapshot().player_pos;
    const float tyaw = std::atan2(to_a.x, -to_a.z);
    const float tpitch = std::atan2(to_a.y, std::fmax(0.05f, std::sqrt(to_a.x * to_a.x + to_a.z * to_a.z)));
    gp::SemanticInputFrame aim{};
    aim.look_delta_x = (tyaw - sess.snapshot().player_yaw) / 0.0025f;
    aim.look_delta_y = (tpitch - sess.snapshot().player_pitch) / 0.0025f;
    (void)sess.update(1.0f / 60.0f, aim);
    CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::CleaningAuntie);

    // Press E to talk -> pauses Auntie's stride, activates reply prompt, emits context-aware line!
    gp::SemanticInputFrame talk{};
    talk.interact_pressed = true;
    (void)sess.update(1.0f / 60.0f, talk);
    CHECK(sess.snapshot().auntie_talking);
    CHECK(sess.snapshot().auntie_reply_active);
    CHECK(std::string(sess.snapshot().banter_loc_key).find("banter.auntie_talk.") == 0u);
    const gp::Vec3 pos_at_talk = sess.snapshot().auntie_pos;

    // Advance 1.0s: Auntie remains paused in place while talking!
    for (int i = 0; i < 60; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    CHECK(gp::distance(sess.snapshot().auntie_pos, pos_at_talk) < 0.001f);

    // Press Space to reply ("Sorry, Auntie!") -> stays in Lobby (does NOT Rush!), awards +10 Dignity Coins once!
    const int32_t coins_before = sess.save_data().dignity_coins;
    gp::SemanticInputFrame reply{};
    reply.pulse_pressed = true;
    const auto rep_cues = sess.update(1.0f / 60.0f, reply);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(!sess.snapshot().auntie_reply_active);
    CHECK(rep_cues.qte_success);
    CHECK(sess.save_data().dignity_coins == coins_before + 10);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.auntie_reply.0");

    // Second talk + reply in same round gives 0 extra coins (anti-farming cap!)
    (void)sess.interact_cleaning_auntie();
    (void)sess.reply_to_cleaning_auntie();
    CHECK(sess.save_data().dignity_coins == coins_before + 10);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.auntie_reply.1");

    // 2. Context-aware dialogue reacts to Grand Piano!
    sess.start_new_run(19ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::GrandHall));
    sess.debug_enable_auntie();
    CHECK(sess.interact_cleaning_auntie());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.auntie_talk.grand_piano");

    // 3. Context-aware dialogue reacts to Wet Tissues stuck on restroom walls!
    sess.interact_tissue_dispenser();
    sess.interact_sink();
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::Wet);
    CHECK(sess.try_stick_held_tissue_along_view());
    CHECK(sess.interact_cleaning_auntie());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.auntie_talk.wet_tissue");

    // 4. Context-aware dialogue reacts to Wet Pants!
    for (int i = 0; i < 2400 && sess.snapshot().hold_it_stage != gp::HoldItStage::WetPants; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().wet_pants);
    CHECK(sess.interact_cleaning_auntie());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.auntie_talk.wet_pants");

    // 5. All new v0.1.8 localization keys present across zh-CN, zh-TW, and en-US!
    static constexpr const char* kV018Keys[] = {
        "floor_plan.classic", "floor_plan.side_door_right_urinals", "floor_plan.mirrored_classic",
        "floor_plan.l_shaped", "floor_plan.narrow_corridor", "floor_plan.center_island",
        "floor_plan.compact_mixed", "floor_plan.grand_hall", "floor_plan.open_scenic",
        "hover.auntie_chat", "hud.auntie_reply_prompt",
        "banter.ultra_dense.0", "banter.no_dividers.0", "banter.broken_dividers.0",
        "banter.auntie_talk.wet_pants", "banter.auntie_talk.wet_tissue",
        "banter.auntie_talk.splashed", "banter.auntie_talk.grand_piano",
        "banter.auntie_talk.ceiling_urinal", "banter.auntie_talk.no_dividers",
        "banter.auntie_talk.polite.0", "banter.auntie_talk.polite.1",
        "banter.auntie_reply.0", "banter.auntie_reply.1"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV018Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.9 P0 Doorway Crossing, Topology-Agnostic Exterior Walkability (All 9 Plans x 3 Themes) & School Classroom Bounds") {
    const gp::GameConfig cfg = gp::make_default_config();
    const char* themes[3] = {
        "institutional_office_v1",
        "retro_school_90s_v1",
        "cyber_nightclub_v1"
    };

    for (const char* th_id : themes) {
        const gp::ExteriorVenueSpec ev = gp::build_exterior_venue_spec(th_id);
        CHECK(ev.zone_count >= 1u);
        CHECK(ev.pickup_count >= 6u);
        CHECK(!gp::app::build_exterior_venue_mesh(ev).indices.empty());

        for (int pk = 0; pk < static_cast<int>(gp::FloorPlanKind::Count); ++pk) {
            gp::Pcg32 rng(9001ULL + static_cast<uint64_t>(pk) * 131ULL, 0x1901ULL);
            const gp::FloorPlanSpec fp = gp::build_floor_plan_spec(static_cast<gp::FloorPlanKind>(pk), rng, 4u);

            // 1. Doorway arrival right outside door (0, 1.0) is ALWAYS walkable when door is open!
            const gp::Vec3 inside_pt  = fp.door_pose.to_world({0.0f, 1.62f, -0.45f});
            const gp::Vec3 thresh_pt  = fp.door_pose.to_world({0.0f, 1.62f,  0.15f});
            const gp::Vec3 outside_pt = fp.door_pose.to_world({0.0f, 1.62f,  1.25f});
            CHECK(ev.is_world_walkable(fp, true, inside_pt.x, inside_pt.z));
            CHECK(ev.is_world_walkable(fp, true, thresh_pt.x, thresh_pt.z));
            CHECK(ev.is_world_walkable(fp, true, outside_pt.x, outside_pt.z));

            // 2. Closed door strictly blocks crossing from inside -> outside!
            const gp::Vec3 blocked = ev.resolve_combined_walk(fp, false, inside_pt, thresh_pt);
            CHECK(fp.door_pose.to_local(blocked).z <= 0.02f);

            // 3. Open door allows smooth crossing from inside -> outside -> back inside!
            const gp::Vec3 crossed = ev.resolve_combined_walk(fp, true, inside_pt, thresh_pt);
            CHECK(fp.door_pose.to_local(crossed).z > 0.02f);
            const gp::Vec3 returned = ev.resolve_combined_walk(fp, true, thresh_pt, inside_pt);
            CHECK(fp.door_pose.to_local(returned).z < 0.0f);
        }
    }

    // 4. 90s School Classroom entry/exit bounds & non-penetrating desk/wall/counter collisions!
    const gp::ExteriorVenueSpec school = gp::build_exterior_venue_spec("retro_school_90s_v1");
    CHECK(school.kind == gp::ExteriorVenueKind::School90s);
    CHECK(school.zone_count == 3u); // Hallway + Classroom + Balcony/Stairwell
    CHECK(school.is_local_walkable(-2.75f, 2.80f));  // Classroom open doorway portal
    CHECK(school.is_local_walkable(-2.75f, 3.45f));  // Inside Classroom front aisle
    CHECK(school.is_local_walkable(-3.80f, 5.10f));  // Between Podium and Student Desks
    CHECK(school.is_local_walkable( 7.20f, 2.35f));  // Balcony Overlook
    // Solid obstacles & outer walls strictly block penetration!
    CHECK(!school.is_local_walkable(-2.75f, 4.18f)); // Inside Student Desk 0A
    CHECK(!school.is_local_walkable(-4.80f, 5.20f)); // Inside Teacher's Podium
    CHECK(!school.is_local_walkable( 3.00f, 0.45f)); // Inside Tuck Shop counter
    CHECK(!school.is_local_walkable( 8.50f, 0.80f)); // Inside Stairwell down-shaft guardrail
    CHECK(!school.is_local_walkable(-1.00f, 2.80f)); // Solid classroom partition wall away from doorway
    CHECK(!school.is_local_walkable(-2.75f, 8.20f)); // Beyond Classroom outer window wall!
    CHECK(!school.is_local_walkable( 3.00f, 3.60f)); // Beyond Hallway outer window wall!

    // 5. Verify rushing back from School Classroom on rotated SideDoorRightUrinals cleanly reaches Aiming!
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("retro_school_90s_v1");
    sess.start_new_run(42ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals));
    sess.debug_move_in_door_frame(-2.75f, 5.10f, 0.0f, 0.0f, true);
    CHECK(sess.snapshot().player_outside_restroom);
    CHECK(sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, true));
    for (int i = 0; i < 420 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);
    CHECK(!sess.snapshot().player_outside_restroom);

    // 6. Verify all 10 pickup mesh kinds & both Bunny Girl meshes build non-empty geometry!
    for (int mk = 0; mk <= static_cast<int>(gp::ExteriorPickupMeshKind::BeltRoll); ++mk) {
        const auto md = gp::app::build_exterior_pickup_mesh(
            static_cast<gp::ExteriorPickupMeshKind>(mk), {0.9f, 0.7f, 0.2f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
        CHECK(!md.indices.empty());
    }
    CHECK(!gp::app::build_bunny_girl_npc_mesh(true).indices.empty());
    CHECK(!gp::app::build_bunny_girl_npc_mesh(false).indices.empty());
}

TEST_CASE("v0.1.9 P1 Hold-It Extension Pickups (Relief, Pause, Slowdown) & Exterior Wet-Pants Comedy") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("retro_school_90s_v1");
    sess.start_new_run(77ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));

    // Find School pickup indices by ID
    auto find_pk = [&](std::string_view id) -> uint8_t {
        const auto& ev = sess.current_round().exterior_venue;
        for (uint8_t i = 0; i < ev.pickup_count; ++i) {
            if (id == ev.pickups[i].id) return i;
        }
        return 255u;
    };
    const uint8_t idx_ice    = find_pk("ext_ice_pack");
    const uint8_t idx_comic  = find_pk("ext_comic_book");
    const uint8_t idx_poster = find_pk("ext_breath_poster");
    REQUIRE(idx_ice < 10u);
    REQUIRE(idx_comic < 10u);
    REQUIRE(idx_poster < 10u);

    // 1. Climb Hold-It for 12s (baseline 0.036/s -> ~0.432)
    for (int i = 0; i < 720; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    const float t_before_ice = sess.snapshot().hold_it_tension;
    CHECK(t_before_ice > 0.38f);

    // 2. Instant Relief (Cold Ice Pack): immediately drops Hold-It tension by ~0.26!
    gp::AudioCueEvents cues{};
    CHECK(sess.collect_exterior_pickup(idx_ice, &cues));
    CHECK(cues.pickup_extension);
    CHECK(sess.snapshot().hold_it_tension < t_before_ice - 0.22f);
    CHECK(!sess.collect_exterior_pickup(idx_ice)); // Cannot double-collect!

    // 3. Mental Distraction (Desk Comic Book): pauses Hold-It climb completely for 6.5s!
    const float t_before_pause = sess.snapshot().hold_it_tension;
    CHECK(sess.collect_exterior_pickup(idx_comic));
    CHECK(sess.snapshot().hold_it_pause_remaining >= 6.4f);
    for (int i = 0; i < 180; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{}); // 3.0s elapsed
    CHECK(std::fabs(sess.snapshot().hold_it_tension - t_before_pause) < 0.001f);
    CHECK(sess.snapshot().hold_it_pause_remaining > 3.0f);

    // Let pause expire, then grab Deep-Breath Poster -> slows climb rate to 0.70x!
    for (int i = 0; i < 240; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{}); // 4.0s -> pause done
    CHECK(sess.snapshot().hold_it_pause_remaining <= 0.01f);
    CHECK(sess.collect_exterior_pickup(idx_poster));
    CHECK(sess.snapshot().hold_it_rate_scale == doctest::Approx(0.70f).epsilon(0.01f));
    const float t_slow_start = sess.snapshot().hold_it_tension;
    for (int i = 0; i < 300; ++i) (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{}); // 5.0s elapsed
    const float slow_gain = sess.snapshot().hold_it_tension - t_slow_start;
    CHECK(slow_gain == doctest::Approx(5.0f * 0.036f * 0.70f).epsilon(0.015f));

    // 4. Exterior Wet-Pants Comedy: stepping outside & expiring Stage 2 triggers school-specific banter
    //    + embarrassment bump (< 95, never soft-locks), and player can still return to Sink Cover-Up!
    sess.debug_move_in_door_frame(0.0f, 1.50f, 0.0f, 0.0f, true);
    CHECK(sess.snapshot().player_outside_restroom);
    for (int i = 0; i < 3600 && sess.snapshot().hold_it_stage != gp::HoldItStage::WetPants; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().hold_it_stage == gp::HoldItStage::WetPants);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.wet_pants_school");
    CHECK(sess.snapshot().embarrassment >= 20.0f);
    CHECK(sess.snapshot().embarrassment < 95.0f);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby); // Still free to walk back to sink!
    sess.interact_sink();
    CHECK(sess.snapshot().beat == gp::GameBeat::CringeEnding);
    CHECK(sess.snapshot().cringe_type == gp::CringeEndingType::SinkCoverUp);
}

TEST_CASE("v0.1.9 P1 Wild Drinks: Measurable tau Playtime Extension, Score Multiplier, Hold-It Bump, Caps & Round Reset") {
    const gp::GameConfig cfg = gp::make_default_config();

    // Helper: run Aiming for 10.0s on identical seed & return tau_remaining
    auto run_aim_10s = [&](bool drink_beer_and_cocktail) -> std::pair<float, float> {
        gp::GameSession s;
        s.init(cfg, gp::SaveData{});
        s.select_theme("cyber_nightclub_v1");
        s.start_new_run(303ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
        if (drink_beer_and_cocktail) {
            const float h0 = s.snapshot().hold_it_tension;
            // Pickup 0 = club_craft_beer (+0.50 duration, +0.20x score, +0.18 hold_it_bump)
            // Pickup 1 = club_neon_cocktail (+0.24 duration, +0.34x score, 1.35x rhythm, +0.12 hold_it_bump)
            REQUIRE(s.collect_exterior_pickup(0u));
            CHECK(s.snapshot().hold_it_tension >= h0 + 0.17f);
            REQUIRE(s.collect_exterior_pickup(1u));
            CHECK(s.snapshot().ext_duration_bonus == doctest::Approx(0.74f).epsilon(0.01f));
            CHECK(s.snapshot().ext_score_mult_bonus == doctest::Approx(0.54f).epsilon(0.01f));
            CHECK(s.effective_drink().duration_scale > 1.70f);
            CHECK(s.effective_drink().score_multiplier > 1.50f);
        }
        const float eff_dur = s.effective_drink().duration_scale;
        REQUIRE(s.trigger_approach_urinal(s.current_round().safe_urinal_index, true));
        for (int i = 0; i < 240 && s.snapshot().beat != gp::GameBeat::Aiming; ++i) {
            (void)s.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        REQUIRE(s.snapshot().beat == gp::GameBeat::Aiming);
        for (int i = 0; i < 600; ++i) {
            (void)s.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        return {s.snapshot().tau_remaining, eff_dur};
    };

    const auto [tau_base, dur_base] = run_aim_10s(false);
    const auto [tau_buff, dur_buff] = run_aim_10s(true);
    CHECK(dur_buff > dur_base + 0.65f);
    // With +74% duration extension, significantly MORE bladder volume (tau) remains after 10s of firing!
    CHECK(tau_buff > tau_base + 0.14f);

    // Bounded stacking & clean reset on advance_to_next_round()
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("retro_school_90s_v1");
    sess.start_new_run(404ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
    for (uint8_t i = 0; i < 4u; ++i) (void)sess.collect_exterior_pickup(i);
    CHECK(sess.snapshot().ext_duration_bonus <= 1.201f);
    CHECK(sess.effective_drink().duration_scale <= 2.501f);
    CHECK(sess.effective_drink().score_multiplier <= 3.001f);
    sess.advance_to_next_round();
    CHECK(sess.snapshot().ext_duration_bonus == doctest::Approx(0.0f));
    CHECK(sess.snapshot().ext_score_mult_bonus == doctest::Approx(0.0f));
    CHECK(sess.snapshot().ext_wild_drinks_count == 0u);
    CHECK(sess.snapshot().hold_it_pause_remaining == doctest::Approx(0.0f));
    CHECK(sess.snapshot().hold_it_rate_scale == doctest::Approx(1.0f));
}

TEST_CASE("v0.1.9 P0/P2 Nightclub Bunny Girl Server NPC: Raycast, Tray Drink (Once/Round), Stage-2/3 Dialogue, [Space] Reply & i18n") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("cyber_nightclub_v1");
    sess.start_new_run(505ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals));

    REQUIRE(sess.snapshot().bunny_girl_present);
    REQUIRE(!sess.snapshot().bunny_girl_drink_claimed);

    // 1. Walk outside on rotated SideDoorRightUrinals and aim right at the Bunny Girl NPC!
    sess.debug_move_in_door_frame(1.10f, 2.20f, 0.0f, -0.10f, true);
    CHECK(sess.snapshot().player_outside_restroom);
    CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::BunnyGirlNpc);

    // 2. First interaction via E: claims complimentary House Special once/round, boosts duration+score, opens [Space] reply!
    gp::SemanticInputFrame talk{};
    talk.interact_pressed = true;
    const auto c1 = sess.update(1.0f / 60.0f, talk);
    CHECK(c1.bunny_girl_chime);
    CHECK(sess.snapshot().bunny_girl_talking);
    CHECK(sess.snapshot().bunny_girl_drink_claimed);
    CHECK(sess.snapshot().bunny_girl_reply_active);
    CHECK(sess.snapshot().ext_duration_bonus >= 0.40f);
    CHECK(sess.snapshot().ext_score_mult_bonus >= 0.35f);
    const std::string expected_gift_key =
        (sess.snapshot().bunny_server_variant == gp::BunnyServerVariant::ClassicDeadpan)
            ? "banter.bunny_classic.drink_gift"
            : "banter.bunny.drink_gift";
    CHECK(std::string(sess.snapshot().banter_loc_key) == expected_gift_key);

    // 3. Pressing Space triggers quick-reply (stays cleanly in Lobby, NEVER triggers Rush!, awards +10 Coins once!)
    const int32_t coins0 = sess.save_data().dignity_coins;
    gp::SemanticInputFrame rep{};
    rep.pulse_pressed = true;
    const auto c2 = sess.update(1.0f / 60.0f, rep);
    CHECK(c2.bunny_girl_chime);
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(!sess.snapshot().bunny_girl_reply_active);
    CHECK(sess.save_data().dignity_coins == coins0 + 10);
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny.reply.0");

    // Second talk does NOT grant a second tray drink!
    const float dur_after_first = sess.snapshot().ext_duration_bonus;
    CHECK(sess.interact_bunny_girl());
    CHECK(sess.snapshot().ext_duration_bonus == doctest::Approx(dur_after_first));
    CHECK(sess.reply_to_bunny_girl());
    CHECK(sess.save_data().dignity_coins == coins0 + 10);

    // 4. Dedicated Stage-2 (Trembling) and Stage-3 (Wet Pants) reactive lines!
    for (int i = 0; i < 2000 && sess.snapshot().hold_it_stage != gp::HoldItStage::Trembling; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().hold_it_stage == gp::HoldItStage::Trembling);
    CHECK(sess.interact_bunny_girl());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny.trembling");

    for (int i = 0; i < 720 && sess.snapshot().hold_it_stage != gp::HoldItStage::WetPants; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    REQUIRE(sess.snapshot().hold_it_stage == gp::HoldItStage::WetPants);
    CHECK(sess.interact_bunny_girl());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny.wet_pants");

    // 5. All new v0.1.9 localization keys present across zh-CN, zh-TW, and en-US!
    static constexpr const char* kV019Keys[] = {
        "hud.hold_paused_short", "hud.buff_dur", "hud.buff_pause", "hud.buff_slow",
        "hud.bunny_reply_prompt", "hover.pickup_drink", "hover.pickup_extension",
        "hover.bunny_drink", "hover.bunny_chat",
        "pickup.school_orange_soda.name", "pickup.school_plum_juice.name",
        "pickup.school_milk_tea.name", "pickup.school_mystery_thermos.name",
        "pickup.club_craft_beer.name", "pickup.club_neon_cocktail.name",
        "pickup.club_booth_energy.name", "pickup.club_bunny_special.name",
        "pickup.office_iced_americano.name", "pickup.office_instant_coffee.name",
        "pickup.office_sparkling_can.name", "pickup.office_boss_thermos.name",
        "pickup.ext_ice_pack.name", "pickup.ext_wet_towel.name", "pickup.ext_mint_tin.name",
        "pickup.ext_comic_book.name", "pickup.ext_math_quiz.name", "pickup.ext_club_flyer.name",
        "pickup.ext_tight_belt.name", "pickup.ext_breath_poster.name",
        "banter.bunny.drink_gift", "banter.bunny.trembling", "banter.bunny.wet_pants",
        "banter.bunny.wet_tissue", "banter.bunny.chat.0", "banter.bunny.reply.0",
        "banter.wet_pants_school", "banter.wet_pants_nightclub", "banter.wet_pants_office"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV019Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.10 P0 Bounce-Free MouseLookFilter (2-Frame Warmup, Spike Rejection, Drag Handoff) & Lobby Sensitivity") {
    // 1. Pointer Lock transition 2-frame warmup (async acquire & release)
    gp::MouseLookFilter f{};
    float ox = 0.0f, oy = 0.0f;
    f.on_lock_transition(true, false); // Async lock acquired between frames
    // Frame 1: discarded during warmup
    f.begin_frame(true);
    CHECK(!f.filter_motion(24.0f, -12.0f, true, false, ox, oy));
    f.end_frame();
    // Frame 2: discarded during warmup
    f.begin_frame(true);
    CHECK(!f.filter_motion(-18.0f, 9.0f, true, false, ox, oy));
    f.end_frame();
    // Frame 3: accepted cleanly!
    f.begin_frame(true);
    CHECK(f.filter_motion(32.0f, -14.0f, true, false, ox, oy));
    CHECK(ox == doctest::Approx(32.0f));
    CHECK(oy == doctest::Approx(-14.0f));
    // Unphysical spike (> 160 px) rejected, while fast intentional flick (120 px) accepted!
    CHECK(!f.filter_motion(240.0f, 5.0f, true, false, ox, oy));
    CHECK(!f.filter_motion(10.0f, -195.0f, true, false, ox, oy));
    CHECK(!f.filter_motion(std::numeric_limits<float>::quiet_NaN(), 0.0f, true, false, ox, oy));
    CHECK(f.filter_motion(120.0f, -95.0f, true, false, ox, oy));
    CHECK(ox == doctest::Approx(120.0f));
    CHECK(oy == doctest::Approx(-95.0f));
    f.end_frame();

    // Pointer Lock release also triggers 2-frame warmup!
    f.on_lock_transition(false, false);
    for (int i = 0; i < 2; ++i) {
        f.begin_frame(false);
        CHECK(!f.filter_motion(14.0f, 8.0f, false, true, ox, oy));
        f.end_frame();
    }
    f.begin_frame(false);
    CHECK(f.filter_motion(14.0f, 8.0f, false, true, ox, oy));
    f.end_frame();

    // 2. Clean LMB-to-lock handoff suppresses unlocked drag deltas until button up
    f.reset(false);
    f.begin_frame(false);
    f.on_mouse_button_down(true); // Requesting async pointer lock
    CHECK(!f.filter_motion(12.0f, 4.0f, false, true, ox, oy));
    f.end_frame();
    // Still holding LMB before async lock arrives -> still suppressed (zero drag-jump!)
    for (int i = 0; i < 3; ++i) {
        f.begin_frame(false);
        CHECK(!f.filter_motion(12.0f, 4.0f, false, true, ox, oy));
        f.end_frame();
    }
    f.on_mouse_button_up();
    f.begin_frame(false);
    CHECK(f.filter_motion(12.0f, 4.0f, false, true, ox, oy));
    f.end_frame();

    // 3. Lobby free-look strictly applies saved mouse_sensitivity consistently with Aiming!
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession s_low, s_high;
    gp::SaveData sv_low{}, sv_high{};
    sv_low.settings.mouse_sensitivity = 0.50f;
    sv_high.settings.mouse_sensitivity = 2.00f;
    s_low.init(cfg, sv_low);
    s_high.init(cfg, sv_high);
    const float yaw0_l = s_low.snapshot().player_yaw;
    const float yaw0_h = s_high.snapshot().player_yaw;
    gp::SemanticInputFrame look{};
    look.mode = gp::InputMode::Desktop;
    look.look_delta_x = 40.0f;
    (void)s_low.update(1.0f / 60.0f, look);
    (void)s_high.update(1.0f / 60.0f, look);
    const float dy_low = s_low.snapshot().player_yaw - yaw0_l;
    const float dy_high = s_high.snapshot().player_yaw - yaw0_h;
    CHECK(dy_low == doctest::Approx(40.0f * 0.0025f * 0.50f).epsilon(0.001f));
    CHECK(dy_high == doctest::Approx(40.0f * 0.0025f * 2.00f).epsilon(0.001f));
    CHECK(dy_high / dy_low == doctest::Approx(4.0f).epsilon(0.01f));
}

TEST_CASE("v0.1.10 P0 Automatic Walk-Out Round Exit (Washed & Unwashed, Rotated Topology, Pre-Aiming Intact)") {
    const gp::GameConfig cfg = gp::make_default_config();

    auto run_to_post_aim = [&](gp::GameSession& sess, int plan_kind, uint64_t seed) {
        sess.init(cfg, gp::SaveData{});
        sess.select_theme("retro_school_90s_v1");
        sess.start_new_run(seed, 1u, false, 1u, plan_kind);
        // Open entrance door BEFORE urinating!
        if (!sess.snapshot().lobby_door_open) {
            CHECK(sess.interact_lobby_door());
        }
        REQUIRE(sess.snapshot().lobby_door_open);

        // Pre-aiming walk-out across open doorway MUST enter exterior venue freely without triggering ExitDoor!
        sess.debug_move_in_door_frame(0.0f, -0.35f, 0.0f, 0.0f, true);
        for (int i = 0; i < 60; ++i) {
            gp::SemanticInputFrame walk{};
            walk.move_forward = 1.0f;
            (void)sess.update(1.0f / 60.0f, walk);
        }
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
        CHECK(sess.snapshot().player_outside_restroom);
        CHECK(sess.floor_plan().door_pose.to_local(sess.snapshot().player_pos).z > 0.80f);

        // Rush back in and finish Aiming + FinalDrop into post_aim_phase!
        REQUIRE(sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, true));
        for (int i = 0; i < 3600 && !sess.snapshot().post_aim_phase; ++i) {
            gp::SemanticInputFrame f{};
            if (sess.snapshot().beat == gp::GameBeat::Aiming) {
                f.aim_delta_yaw = (0.24f - sess.snapshot().aim_yaw) * 0.4f;
                f.aim_delta_pitch = (0.04f - sess.snapshot().aim_pitch) * 0.4f;
                f.pressure_throttle = 1.25f;
                if (sess.snapshot().boss_qte_active || sess.snapshot().sound_light_dark) f.pulse_pressed = true;
            } else if (sess.snapshot().beat == gp::GameBeat::FinalDrop &&
                       sess.snapshot().final_drop_verdict == gp::FinalDropVerdict::Pending &&
                       sess.snapshot().final_drop_ring_phase >= 0.94f) {
                f.pulse_pressed = true;
            }
            (void)sess.update(1.0f / 60.0f, f);
        }
        REQUIRE(sess.snapshot().beat == gp::GameBeat::Lobby);
        REQUIRE(sess.snapshot().post_aim_phase);
        REQUIRE(sess.snapshot().lobby_door_open);
    };

    // 1. Unwashed walk-out across open door on 90-degree rotated SideDoorRightUrinals -> ExitDoor -> ExhibitionSummary!
    {
        gp::GameSession sess;
        run_to_post_aim(sess, static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals), 101ULL);
        sess.debug_move_in_door_frame(0.0f, -0.35f, 0.0f, 0.0f, true);
        for (int i = 0; i < 60 && sess.snapshot().beat == gp::GameBeat::Lobby; ++i) {
            gp::SemanticInputFrame walk{};
            walk.move_forward = 1.0f;
            (void)sess.update(1.0f / 60.0f, walk);
        }
        REQUIRE(sess.snapshot().beat == gp::GameBeat::ExitDoor);
        gp::SemanticInputFrame door_ok{};
        if (sess.snapshot().door_is_push) door_ok.pulse_pressed = true;
        else door_ok.secondary_pressed = true;
        (void)sess.update(1.0f / 60.0f, door_ok);
        CHECK(sess.snapshot().beat == gp::GameBeat::ExhibitionSummary);
        CHECK(sess.snapshot().unwashed_escape);
        CHECK(!sess.snapshot().clean_wash_exit);
    }

    // 2. Washed walk-out across open door on rotated SideDoorRightUrinals -> ExitDoor -> ExhibitionSummary!
    {
        gp::GameSession sess;
        run_to_post_aim(sess, static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals), 101ULL);
        sess.interact_sink();
        REQUIRE(sess.snapshot().beat == gp::GameBeat::ExitFaucet);
        for (int i = 0; i < 200 && sess.snapshot().beat != gp::GameBeat::Lobby; ++i) {
            gp::SemanticInputFrame wave{};
            wave.pulse_pressed = (i % 12 == 0);
            (void)sess.update(1.0f / 60.0f, wave);
        }
        REQUIRE(sess.snapshot().beat == gp::GameBeat::Lobby);
        REQUIRE(sess.snapshot().hands_washed);

        sess.debug_move_in_door_frame(0.0f, -0.35f, 0.0f, 0.0f, true);
        for (int i = 0; i < 60 && sess.snapshot().beat == gp::GameBeat::Lobby; ++i) {
            gp::SemanticInputFrame walk{};
            walk.move_forward = 1.0f;
            (void)sess.update(1.0f / 60.0f, walk);
        }
        REQUIRE(sess.snapshot().beat == gp::GameBeat::ExitDoor);
        gp::SemanticInputFrame door_ok{};
        if (sess.snapshot().door_is_push) door_ok.pulse_pressed = true;
        else door_ok.secondary_pressed = true;
        (void)sess.update(1.0f / 60.0f, door_ok);
        CHECK(sess.snapshot().beat == gp::GameBeat::ExhibitionSummary);
        CHECK(sess.snapshot().clean_wash_exit);
        CHECK(!sess.snapshot().unwashed_escape);
    }
}

TEST_CASE("v0.1.10/v0.1.13 Nightclub Bunny Server 5-Way Split (15/15/34/34/2), GreasyUncle, 9:1 Face, 50/50 Ear & HiDPI Inset") {
    const gp::GameConfig cfg = gp::make_default_config();

    int classic_cnt = 0, uncle_cnt = 0, straight_cnt = 0, scoop_cnt = 0, retro_cnt = 0;
    int face_new_cnt = 0, face_legacy_cnt = 0;
    int upright_cnt = 0, drooped_cnt = 0;
    for (uint32_t i = 0; i < 1000u; ++i) {
        const auto r = gp::generate_round(cfg, 90000ULL + i * 2657ULL, 1u, false, 1u, "cyber_nightclub_v1");
        REQUIRE(r.exterior_venue.has_bunny_girl);
        switch (r.exterior_venue.bunny_variant) {
            case gp::BunnyServerVariant::ClassicDeadpan:    ++classic_cnt; break;
            case gp::BunnyServerVariant::GreasyUncle:       ++uncle_cnt; break;
            case gp::BunnyServerVariant::AnimeStraightDrop: ++straight_cnt; break;
            case gp::BunnyServerVariant::AnimeHighScoop:    ++scoop_cnt; break;
            case gp::BunnyServerVariant::RetroV0110:        ++retro_cnt; break;
        }
        if (r.exterior_venue.bunny_face_style == gp::BunnyFaceStyle::ProceduralAnime) ++face_new_cnt;
        else ++face_legacy_cnt;
        if (r.exterior_venue.bunny_ear_pose == gp::BunnyEarPose::Drooped) ++drooped_cnt;
        else ++upright_cnt;
    }
    // Statistical 15% / 15% / 34% / 34% / 2% 5-way distribution across 1000 Nightclub seeds
    CHECK(classic_cnt >= 110);
    CHECK(classic_cnt <= 195);
    CHECK(uncle_cnt >= 110);
    CHECK(uncle_cnt <= 195);
    CHECK(straight_cnt >= 290);
    CHECK(straight_cnt <= 390);
    CHECK(scoop_cnt >= 290);
    CHECK(scoop_cnt <= 390);
    CHECK(retro_cnt >= 8);
    CHECK(retro_cnt <= 38);
    // Statistical 90% / 10% face style split
    CHECK(face_new_cnt >= 860);
    CHECK(face_legacy_cnt >= 70);
    CHECK(face_legacy_cnt <= 140);
    // Statistical 50% / 50% ear pose split
    CHECK(upright_cnt >= 440);
    CHECK(drooped_cnt >= 440);

    // Bit-exact deterministic repeatability for identical seed
    const auto r_a = gp::generate_round(cfg, 424242ULL, 1u, false, 1u, "cyber_nightclub_v1");
    const auto r_b = gp::generate_round(cfg, 424242ULL, 1u, false, 1u, "cyber_nightclub_v1");
    CHECK(r_a.exterior_venue.bunny_variant == r_b.exterior_venue.bunny_variant);
    CHECK(r_a.exterior_venue.bunny_face_style == r_b.exterior_venue.bunny_face_style);
    CHECK(r_a.exterior_venue.bunny_ear_pose == r_b.exterior_venue.bunny_ear_pose);

    // Verify all 5 Nightclub Bunny Server variants build cleanly (including GreasyUncle!)
    const auto m_classic = gp::app::build_bunny_girl_npc_mesh(true);
    const auto m_uncle_t = gp::app::build_greasy_uncle_bunny_mesh(true);
    const auto m_uncle_e = gp::app::build_greasy_uncle_bunny_mesh(false);
    const auto m_str_up  = gp::app::build_anime_bunny_girl_npc_mesh(true, gp::BunnyEarPose::Upright, gp::BunnyServerVariant::AnimeStraightDrop, gp::BunnyFaceStyle::ProceduralAnime);
    const auto m_str_emp = gp::app::build_anime_bunny_girl_npc_mesh(false, gp::BunnyEarPose::Upright, gp::BunnyServerVariant::AnimeStraightDrop, gp::BunnyFaceStyle::ProceduralAnime);
    const auto m_scp_dr  = gp::app::build_anime_bunny_girl_npc_mesh(true, gp::BunnyEarPose::Drooped, gp::BunnyServerVariant::AnimeHighScoop, gp::BunnyFaceStyle::LegacyClassic);
    const auto m_retro   = gp::app::build_retro_v0110_bunny_girl_npc_mesh(true, gp::BunnyEarPose::Drooped);
    CHECK(m_classic.indices.size() > 300u);
    CHECK(m_uncle_t.indices.size() > 4000u);
    CHECK(m_uncle_t.indices.size() > m_uncle_e.indices.size());
    CHECK(m_str_up.indices.size() > 15000u);
    CHECK(m_str_up.indices.size() > m_str_emp.indices.size());
    CHECK(m_scp_dr.indices.size() > 15000u);
    CHECK(m_retro.indices.size() > 5000u);

    // Verify GreasyUncle face texture (256x256) contains warm tanned skin + dark mustache & beard stubble
    const auto uface = gp::app::bunny_head::generate_greasy_uncle_face_texture();
    CHECK(uface.width == 256u);
    CHECK(uface.height == 256u);
    REQUIRE(uface.pixels.size() == 256u * 256u * 4u);
    int dark_stache_px = 0;
    for (std::size_t i = 0; i < uface.pixels.size(); i += 4u) {
        if (uface.pixels[i] < 45u && uface.pixels[i + 1u] < 45u && uface.pixels[i + 2u] < 45u) ++dark_stache_px;
    }
    CHECK(dark_stache_px > 400);

    // ClassicDeadpan & GreasyUncle variants emit distinct localized hospitality banter & drink gifts
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.select_theme("cyber_nightclub_v1");
    sess.debug_set_bunny_variant(gp::BunnyServerVariant::ClassicDeadpan, gp::BunnyEarPose::Upright);
    CHECK(sess.interact_bunny_girl());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny_classic.drink_gift");

    sess.start_new_run(424242ULL, 1u, false, 1u);
    sess.select_theme("cyber_nightclub_v1");
    sess.debug_set_bunny_variant(gp::BunnyServerVariant::GreasyUncle, gp::BunnyEarPose::Upright);
    CHECK(std::string(gp::bunny_server_variant_id(sess.snapshot().bunny_server_variant)) == "greasy_uncle");
    CHECK(sess.interact_bunny_girl());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny_uncle.drink_gift");
    CHECK(sess.snapshot().bunny_girl_drink_claimed);
    CHECK(sess.reply_to_bunny_girl());
    CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.bunny_uncle.reply.0");

    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        CHECK(lr.value().get("banter.bunny_classic.drink_gift") != "banter.bunny_classic.drink_gift");
        CHECK(lr.value().get("banter.bunny_classic.chat.0") != "banter.bunny_classic.chat.0");
        CHECK(lr.value().get("banter.bunny_uncle.drink_gift") != "banter.bunny_uncle.drink_gift");
        CHECK(lr.value().get("banter.bunny_uncle.chat.0") != "banter.bunny_uncle.chat.0");
        CHECK(lr.value().get("hover.bunny_uncle_drink") != "hover.bunny_uncle_drink");
        CHECK(lr.value().get("pause.restart") != "pause.restart");
    }

    // Verify HiDPI Web bar top-inset helper always stays strictly below wrapped #hud-top
    CHECK(gp::app::HudRenderer::compute_web_bar_top_css(48.0f) >= 64.0f);
    CHECK(gp::app::HudRenderer::compute_web_bar_top_css(86.0f) == doctest::Approx(96.0f));
}

TEST_CASE("v0.1.12 P0 Hybrid Fine SDF Torso, Smooth Parametric Limbs, Physical Bodysuit Shell & Straight-Drop Cut") {
    // 1. Deterministic hybrid base body bake & budget verification
    gp::app::bunny_sdf::BakeStats stats_a{};
    gp::app::bunny_sdf::BakeStats stats_b{};
    const auto body_a = gp::app::bunny_sdf::bake_body_surface_nets(&stats_a);
    const auto body_b = gp::app::bunny_sdf::bake_body_surface_nets(&stats_b);

    REQUIRE(stats_a.vertex_count > 4500u);
    REQUIRE(stats_a.triangle_count >= 12000u);
    REQUIRE(stats_a.triangle_count <= 48000u);
    CHECK(stats_a.vertex_count == stats_b.vertex_count);
    CHECK(stats_a.triangle_count == stats_b.triangle_count);
    REQUIRE(body_a.vertices.size() == body_b.vertices.size());
    REQUIRE(body_a.indices.size() == body_b.indices.size());
    // Tight torso bounding box already trims leg/arm air volume; coarse-block skipping trims remaining corners
    CHECK(stats_a.total_blocks > 300u);
    CHECK(stats_a.skipped_blocks > 50u);

    // 2. Validate finite positions, unit normals, UV body channel & index safety
    const uint32_t vcount = static_cast<uint32_t>(body_a.vertices.size());
    for (const auto& v : body_a.vertices) {
        CHECK(std::isfinite(v.pos.x));
        CHECK(std::isfinite(v.pos.y));
        CHECK(std::isfinite(v.pos.z));
        CHECK(std::isfinite(v.normal.x));
        CHECK(std::isfinite(v.normal.y));
        CHECK(std::isfinite(v.normal.z));
        CHECK(gp::length(v.normal) == doctest::Approx(1.0f).epsilon(0.03f));
        CHECK(v.uv.x == doctest::Approx(1.0f));
        CHECK(v.uv.y >= 0.0f);
        CHECK(v.uv.y <= 1.0f);
    }
    for (uint32_t idx : body_a.indices) {
        CHECK(idx < vcount);
    }
    CHECK((body_a.indices.size() % 3u) == 0u);

    // 3. Anatomical invariants (seamless deltoids, separated cleavage, plush glutes, smooth upper chest)
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({-0.080f, 1.345f, -0.006f}) < 0.0f);
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({ 0.082f, 1.345f, -0.006f}) < 0.0f);
    const float bx = gp::app::bunny_sdf::spine_x(1.20f);
    const float bz = gp::app::bunny_sdf::spine_z(1.20f);
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({bx + 0.071f, 1.190f, bz + 0.145f}) < 0.0f); // Full teardrop bust
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({bx + 0.071f, 1.040f, bz + 0.115f}) > 0.0f); // Cinched waist
    // Hard-min bust separation: central cleavage valley sits deeper than the twin bust peaks!
    const float d_cleavage = gp::app::bunny_sdf::evaluate_body_sdf({bx, 1.192f, bz + 0.132f});
    const float d_bust_pk  = gp::app::bunny_sdf::evaluate_body_sdf({bx + 0.071f, 1.192f, bz + 0.132f});
    CHECK(d_cleavage > d_bust_pk + 0.025f);

    const float hx = gp::app::bunny_sdf::spine_x(0.85f);
    const float hz = gp::app::bunny_sdf::spine_z(0.85f);
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({hx - 0.072f, 0.852f, hz - 0.125f}) < 0.0f);
    CHECK(gp::app::bunny_sdf::evaluate_body_sdf({hx - 0.072f, 1.035f, hz - 0.115f}) > 0.0f);

    // 4. StraightDrop neckline is strictly monotonic decreasing from peak (u = 0.16) to center back (u = 1.00) -> ZERO upward hook!
    const float y_peak_str = gp::app::bunny_sdf::eval_bodysuit_y_top(0.148f * gp::kPi, gp::app::bunny_sdf::BunnyOutfitCut::StraightDrop);
    const float y_peak_hi  = gp::app::bunny_sdf::eval_bodysuit_y_top(0.148f * gp::kPi, gp::app::bunny_sdf::BunnyOutfitCut::HighScoop);
    CHECK(y_peak_str < y_peak_hi - 0.018f);
    CHECK(y_peak_str >= 1.245f);
    CHECK(y_peak_str <= 1.265f);
    float prev_y = y_peak_str;
    for (int i = 16; i <= 100; ++i) {
        const float u = static_cast<float>(i) / 100.0f;
        const float yi = gp::app::bunny_sdf::eval_bodysuit_y_top(u * gp::kPi, gp::app::bunny_sdf::BunnyOutfitCut::StraightDrop);
        CHECK(yi <= prev_y + 0.0005f);
        prev_y = yi;
    }
    CHECK(prev_y == doctest::Approx(0.942f).epsilon(0.01f));

    // 5. Figurine-Grade Procedural 512x512 RGBA8 Anime Face Texture validation
    const auto face = gp::app::bunny_head::generate_anime_face_texture();
    CHECK(face.width == 512u);
    CHECK(face.height == 512u);
    REQUIRE(face.pixels.size() == 512u * 512u * 4u);
    // Verify border pixel is warm skin & iris center contains vivid blue-violet chroma (B > R)
    CHECK(face.pixels[0] > 235u);
    CHECK(face.pixels[3] == 255u);
    int blue_iris_px = 0, dark_lash_px = 0;
    for (std::size_t i = 0; i < face.pixels.size(); i += 4u) {
        const uint8_t r = face.pixels[i + 0u];
        const uint8_t g = face.pixels[i + 1u];
        const uint8_t b = face.pixels[i + 2u];
        if (b > r + 40 && b > 120) ++blue_iris_px;
        if (r < 45 && g < 45 && b < 60) ++dark_lash_px;
    }
    CHECK(blue_iris_px > 2000);
    CHECK(dark_lash_px > 800);

    // 6. Full assembled character contains ALL 5 UV material channels (face, shell, hair, body, accessories)!
    const auto full_new = gp::app::build_anime_bunny_girl_npc_mesh(
        true, gp::BunnyEarPose::Drooped, gp::BunnyServerVariant::AnimeStraightDrop, gp::BunnyFaceStyle::ProceduralAnime);
    uint32_t c_face = 0u, c_shell = 0u, c_hair = 0u, c_body = 0u, c_acc = 0u;
    for (const auto& v : full_new.vertices) {
        CHECK(std::isfinite(v.pos.x));
        CHECK(std::isfinite(v.pos.y));
        CHECK(std::isfinite(v.pos.z));
        if (v.uv.x < -0.5f)      ++c_face;
        else if (v.uv.x > 2.5f)  ++c_shell;
        else if (v.uv.x > 1.5f)  ++c_hair;
        else if (v.uv.x > 0.5f)  ++c_body;
        else                     ++c_acc;
    }
    CHECK(c_face > 500u);
    CHECK(c_shell > 1000u);
    CHECK(c_hair > 1000u);
    CHECK(c_body == stats_a.vertex_count);
    CHECK(c_acc > 1500u);
}

TEST_CASE("v0.1.12 P1 Hold-Shift Crouch & Pause Menu Restart Round") {
    const gp::GameConfig cfg = gp::make_default_config();
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    REQUIRE(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().player_eye_height == doctest::Approx(1.62f));
    CHECK(!sess.snapshot().player_crouching);

    // 1. Holding Shift (crouch_held) in Lobby smoothly lowers eye height to ~1.00 m and slows walk speed!
    const float z_stand0 = sess.snapshot().player_pos.z;
    for (int i = 0; i < 45; ++i) {
        gp::SemanticInputFrame f{};
        f.crouch_held = true;
        (void)sess.update(1.0f / 60.0f, f);
    }
    CHECK(sess.snapshot().player_crouching);
    CHECK(sess.snapshot().player_eye_height < 1.05f);
    CHECK(sess.snapshot().player_eye_height >= 0.99f);
    CHECK(sess.snapshot().player_pos.y == doctest::Approx(sess.snapshot().player_eye_height));

    // Walk forward while crouched vs standing (crouch speed should be noticeably slower!)
    for (int i = 0; i < 20; ++i) {
        gp::SemanticInputFrame f{};
        f.crouch_held = true;
        f.move_forward = 1.0f;
        (void)sess.update(1.0f / 60.0f, f);
    }
    const float crouch_dist = std::fabs(sess.snapshot().player_pos.z - z_stand0);
    CHECK(crouch_dist > 0.25f);
    CHECK(crouch_dist < 0.72f);

    // Releasing Shift smoothly returns to standing 1.62 m
    for (int i = 0; i < 55; ++i) {
        gp::SemanticInputFrame f{};
        f.crouch_held = false;
        (void)sess.update(1.0f / 60.0f, f);
    }
    CHECK(!sess.snapshot().player_crouching);
    CHECK(sess.snapshot().player_eye_height == doctest::Approx(1.62f).epsilon(0.02f));

    // 2. Dirty mid-round / wet-pants / tissue state -> Esc Pause -> restart_round() cleanly resets to fresh Lobby!
    sess.interact_tissue_dispenser();
    CHECK(sess.try_stick_held_tissue_along_view());
    CHECK(sess.snapshot().placed_tissue_count == 1u);
    for (int i = 0; i < 40 * 60; ++i) {
        (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
    }
    CHECK(sess.snapshot().wet_pants);
    const uint32_t old_round = sess.snapshot().round_index;

    sess.open_pause_menu();
    CHECK(sess.snapshot().beat == gp::GameBeat::PausedMenu);

    sess.restart_round();
    CHECK(sess.snapshot().beat == gp::GameBeat::Lobby);
    CHECK(sess.snapshot().round_index == old_round + 1u);
    CHECK(sess.snapshot().hold_it_tension == doctest::Approx(0.0f));
    CHECK(sess.snapshot().hold_it_stage == gp::HoldItStage::Climbing);
    CHECK(!sess.snapshot().wet_pants);
    CHECK(sess.snapshot().placed_tissue_count == 0u);
    CHECK(sess.snapshot().ext_wild_drinks_count == 0u);
    CHECK(sess.snapshot().score == 0);
    CHECK(sess.snapshot().player_eye_height == doctest::Approx(1.62f));
}

TEST_CASE("v0.1.13 P0/P1 Mobile Touch Parity & 90s School Randomized Moods, Procedural Atlas & Interactive NPCs") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. Mobile Touch Mode Parity: movement, crouch toggle, interact & pause mutate Lobby identically to Desktop!
    {
        gp::GameSession desk, touch;
        desk.init(cfg, gp::SaveData{});
        touch.init(cfg, gp::SaveData{});
        desk.start_new_run(777ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
        touch.start_new_run(777ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));

        for (int i = 0; i < 30; ++i) {
            gp::SemanticInputFrame fd{};
            fd.mode = gp::InputMode::Desktop;
            fd.move_forward = 0.85f;
            fd.move_strafe = -0.35f;
            fd.crouch_held = true;
            (void)desk.update(1.0f / 60.0f, fd);

            gp::SemanticInputFrame ft = fd;
            ft.mode = gp::InputMode::Touch;
            (void)touch.update(1.0f / 60.0f, ft);
        }
        CHECK(touch.snapshot().player_pos.x == doctest::Approx(desk.snapshot().player_pos.x).epsilon(1e-4f));
        CHECK(touch.snapshot().player_pos.z == doctest::Approx(desk.snapshot().player_pos.z).epsilon(1e-4f));
        CHECK(touch.snapshot().player_eye_height == doctest::Approx(desk.snapshot().player_eye_height).epsilon(1e-4f));
        CHECK(touch.snapshot().player_crouching);

        gp::SemanticInputFrame tp{};
        tp.mode = gp::InputMode::Touch;
        tp.pause_pressed = true;
        (void)touch.update(1.0f / 60.0f, tp);
        CHECK(touch.snapshot().beat == gp::GameBeat::PausedMenu);
        touch.restart_round();
        CHECK(touch.snapshot().beat == gp::GameBeat::Lobby);
        CHECK(!touch.snapshot().player_crouching);
    }

    // 2. 90s School Deterministic Per-Round Randomness (50/25/25 Mood, 4 Chalkboards, 50/50 Keeper, 1-2 Encounters!)
    int mood_sun = 0, mood_rain = 0, mood_dusk = 0;
    int cb_cnt[4]{};
    int kp_auntie = 0, kp_uncle = 0;
    int dean_cnt = 0, dean_win_cnt = 0, mate_cnt = 0;
    for (uint32_t i = 0; i < 400u; ++i) {
        const auto r = gp::generate_round(cfg, 50000ULL + i * 1997ULL, 1u, false, 1u, "retro_school_90s_v1");
        const auto& ev = r.exterior_venue;
        REQUIRE(ev.kind == gp::ExteriorVenueKind::School90s);
        if (ev.school_mood == gp::SchoolTimeMood::SunlitAfternoon) ++mood_sun;
        else if (ev.school_mood == gp::SchoolTimeMood::RainyRecess) ++mood_rain;
        else ++mood_dusk;
        ++cb_cnt[static_cast<int>(ev.school_chalkboard) & 3];
        CHECK(ev.school_has_keeper);
        if (ev.school_keeper_variant == gp::SchoolKeeperVariant::WarmAuntie) ++kp_auntie;
        else ++kp_uncle;
        CHECK((ev.school_has_dean || ev.school_has_classmate)); // Always >= 1 campus encounter!
        if (ev.school_has_dean) {
            ++dean_cnt;
            if (ev.school_dean_at_window) ++dean_win_cnt;
        }
        if (ev.school_has_classmate) ++mate_cnt;
    }
    CHECK(mood_sun >= 165);
    CHECK(mood_rain >= 65);
    CHECK(mood_dusk >= 65);
    for (int k = 0; k < 4; ++k) CHECK(cb_cnt[k] >= 65);
    CHECK(kp_auntie >= 160);
    CHECK(kp_uncle >= 160);
    CHECK(dean_cnt >= 240);
    CHECK(dean_win_cnt >= 120);
    CHECK(mate_cnt >= 240);

    // 3. Open Interior Classroom Window Raycast Sightline -> Peeking Dean + School NPC Interactions!
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});
    sess.start_new_run(88421ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
    sess.select_theme("retro_school_90s_v1");
    sess.debug_set_school_config(gp::SchoolTimeMood::SunlitAfternoon, gp::SchoolChalkboardKind::ParabolaMath,
                                 0u, gp::SchoolKeeperVariant::WarmAuntie, true, true, true);
    // Stand in the hallway looking straight through the newly OPEN interior window at Peeking Dean (-0.60, 1.55, 3.18)!
    sess.debug_move_in_door_frame(-0.60f, 1.85f, 0.0f, -0.04f, true);
    CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::SchoolNpc);
    CHECK(sess.snapshot().hovered_school_npc == 1); // Raycast passes cleanly through open window to hit Dean!

    CHECK(sess.interact_school_npc(gp::SchoolNpcRole::TuckShopKeeper));
    CHECK(sess.snapshot().school_keeper_gift_claimed);
    CHECK(sess.snapshot().ext_score_mult_bonus > 0.10f);
    CHECK(sess.interact_school_npc(gp::SchoolNpcRole::NappingClassmate));
    CHECK(sess.snapshot().school_classmate_helped);
    CHECK(sess.snapshot().held_tissue == gp::HeldTissueState::Dry);
    CHECK(sess.snapshot().hold_it_pause_remaining >= 3.9f);
    CHECK(sess.reply_to_school_npc());

    // 4. Procedural 512x512 Retro School Atlas & Overhauled School Meshes Validation (Zero NaN/OOB!)
    const std::string font_p = std::string(GP_ASSETS_DIR) + "/fonts/gp_ui_subset.ttf";
    for (int m = 0; m < 3; ++m) {
        const auto atlas = gp::app::school_gfx::generate_school_atlas(
            static_cast<gp::SchoolTimeMood>(m),
            static_cast<gp::SchoolChalkboardKind>(m),
            static_cast<uint8_t>(m),
            font_p);
        CHECK(atlas.width == 512u);
        CHECK(atlas.height == 512u);
        REQUIRE(atlas.pixels.size() == 512u * 512u * 4u);
        // Verify chalkboard green & crimson motto pixels exist cleanly
        int green_board = 0, red_banner = 0;
        for (std::size_t i = 0; i < atlas.pixels.size(); i += 4u) {
            const uint8_t r = atlas.pixels[i], g = atlas.pixels[i + 1u], b = atlas.pixels[i + 2u];
            if (g > r + 25 && g > b + 10 && g < 110) ++green_board;
            if (r > 150 && g < 60 && b < 60) ++red_banner;
        }
        CHECK(green_board > 20000);
        CHECK(red_banner > 4000);
    }

    const auto panels = gp::app::school_gfx::build_school_graphics_panels_mesh();
    CHECK(panels.indices.size() == 7u * 6u); // 7 textured retro panels!
    CHECK(gp::app::build_school_ceiling_fan_mesh().indices.size() > 60u);
    CHECK(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::TuckShopKeeper, gp::SchoolKeeperVariant::WarmAuntie).indices.size() > 150u);
    CHECK(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::TuckShopKeeper, gp::SchoolKeeperVariant::GrumpyUncle).indices.size() > 150u);
    CHECK(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::PeekingDean, gp::SchoolKeeperVariant::WarmAuntie).indices.size() > 150u);
    CHECK(gp::app::build_school_npc_mesh(gp::SchoolNpcRole::NappingClassmate, gp::SchoolKeeperVariant::WarmAuntie).indices.size() > 150u);

    // 5. All new v0.1.13 90s School & GreasyUncle localization keys resolve cleanly in zh-CN, zh-TW, en-US
    static constexpr const char* kV0113Keys[] = {
        "hover.bunny_uncle_drink", "hover.bunny_uncle_chat",
        "banter.bunny_uncle.drink_gift", "banter.bunny_uncle.chat.0", "banter.bunny_uncle.reply.0",
        "hover.school_keeper_auntie", "hover.school_keeper_uncle", "hover.school_dean", "hover.school_classmate",
        "hud.school_reply_keeper", "hud.school_reply_dean", "hud.school_reply_classmate",
        "banter.school_keeper_auntie.gift", "banter.school_keeper_uncle.gift",
        "banter.school_dean.window", "banter.school_classmate.tissue_gift",
        "banter.school_pa.0", "banter.school_pa.1", "banter.school_pa.2"
    };
    for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
        auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
        REQUIRE(lr.has_value());
        for (const char* k : kV0113Keys) {
            CHECK(lr.value().get(k) != k);
        }
    }
}

TEST_CASE("v0.1.14 P0/P1 Touch Look-vs-Interact Filter, Non-Blowout Skin, Separated Bust Cleavage & 90s School Balcony/Vista") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. P0 Touch & Unlocked-Pointer Look-vs-Interact Disambiguation (LobbyPointerTapFilter + GameSession!)
    {
        gp::LobbyPointerTapFilter tap;
        gp::MouseLookFilter look;

        // (a) Unlocked-pointer mouse drag >= 8.5 px while staring at a target -> rotates yaw, ZERO interact!
        CHECK(!tap.on_mouse_down(400.0f, 300.0f, false, true, false)); // NEVER interact on unlocked down!
        float fdx = 0.0f, fdy = 0.0f;
        for (int i = 1; i <= 5; ++i) {
            tap.on_mouse_move(400.0f + i * 12.0f, 300.0f + i * 2.0f, 12.0f, 2.0f);
            CHECK(look.filter_motion(12.0f, 2.0f, false, true, fdx, fdy));
            CHECK(fdx == doctest::Approx(12.0f));
        }
        const auto drag_rel = tap.on_mouse_up(460.0f, 310.0f, true, false, false);
        CHECK(!drag_rel.fire_interact);
        CHECK(!drag_rel.request_pointer_lock);

        // (b) Short stationary click (< 8.5 px) on unlocked DESKTOP mouse while hovering a target
        //     ALWAYS locks the pointer first and NEVER fires immediate interaction!
        CHECK(!tap.on_mouse_down(400.0f, 300.0f, false, true, false));
        tap.on_mouse_move(402.0f, 301.5f, 2.0f, 1.5f);
        const auto desk_tap_rel = tap.on_mouse_up(403.0f, 302.0f, true, false, false);
        CHECK(!desk_tap_rel.fire_interact);
        CHECK(desk_tap_rel.request_pointer_lock);

        // (b2) In touch_mode, a short stationary tap triggers interact cleanly on up!
        CHECK(!tap.on_mouse_down(400.0f, 300.0f, false, true, false));
        tap.on_mouse_move(402.0f, 301.5f, 2.0f, 1.5f);
        const auto touch_tap_rel = tap.on_mouse_up(403.0f, 302.0f, true, true, false);
        CHECK(touch_tap_rel.fire_interact);
        CHECK(!touch_tap_rel.request_pointer_lock);

        // (c) Short click on empty space on desktop unlocked mouse requests pointer lock (not on touch!)
        CHECK(!tap.on_mouse_down(500.0f, 320.0f, false, false, false));
        const auto empty_desk = tap.on_mouse_up(501.0f, 320.0f, false, false, false);
        CHECK(!empty_desk.fire_interact);
        CHECK(empty_desk.request_pointer_lock);
        CHECK(!tap.on_mouse_down(500.0f, 320.0f, false, false, false));
        const auto empty_touch = tap.on_mouse_up(501.0f, 320.0f, false, true, false);
        CHECK(!empty_touch.fire_interact);
        CHECK(!empty_touch.request_pointer_lock);

        // (d) Touch-synthesized mouse events (SDL_TOUCH_MOUSEID = 0xFFFFFFFFu) NEVER hijack Lobby!
        CHECK(gp::LobbyPointerTapFilter::is_touch_synthesized_mouse(0xFFFFFFFFu));
        CHECK(!gp::LobbyPointerTapFilter::is_touch_synthesized_mouse(1u));
        CHECK(!tap.on_mouse_down(400.0f, 300.0f, false, true, true));
        const auto synth_up = tap.on_mouse_up(400.0f, 300.0f, true, true, true);
        CHECK(!synth_up.fire_interact);
        CHECK(!synth_up.request_pointer_lock);

        // (e) Locked-pointer desktop click fires interact immediately on down!
        CHECK(tap.on_mouse_down(640.0f, 360.0f, true, true, false));

        // (f) Touch finger drag >= 8.5 px while staring directly at urinal in GameSession rotates yaw & stays in Lobby!
        gp::GameSession sess;
        sess.init(cfg, gp::SaveData{});
        sess.start_new_run(88421ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
        // Aim squarely at safe urinal (so hovered_target == Urinal)
        const gp::Vec3 u_pos = sess.urinal_pose(sess.current_round().safe_urinal_index).pos;
        const gp::Vec3 to_u{u_pos.x - sess.snapshot().player_pos.x, 0.95f - sess.snapshot().player_pos.y,
                            u_pos.z - 0.30f - sess.snapshot().player_pos.z};
        const float tyaw = std::atan2(to_u.x, -to_u.z);
        const float tpitch = std::atan2(to_u.y, std::fmax(0.05f, std::sqrt(to_u.x * to_u.x + to_u.z * to_u.z)));
        gp::SemanticInputFrame aim{};
        aim.look_delta_x = (tyaw - sess.snapshot().player_yaw) / 0.0025f;
        aim.look_delta_y = (tpitch - sess.snapshot().player_pitch) / 0.0025f;
        (void)sess.update(1.0f / 60.0f, aim);
        REQUIRE(sess.snapshot().hovered_target == gp::LobbyTarget::Urinal);

        const float yaw0 = sess.snapshot().player_yaw;
        tap.on_finger_down(7, 240.0f, 400.0f, true);
        for (int s = 1; s <= 4; ++s) {
            tap.on_finger_move(7, 240.0f + s * 18.0f, 400.0f, 18.0f, 0.0f);
            gp::SemanticInputFrame drag_f{};
            drag_f.mode = gp::InputMode::Touch;
            drag_f.look_delta_x = 18.0f;
            (void)sess.update(1.0f / 60.0f, drag_f);
        }
        const bool fire_on_drag_up = tap.on_finger_up(7, 312.0f, 400.0f, sess.snapshot().hovered_target != gp::LobbyTarget::None);
        CHECK(!fire_on_drag_up);
        CHECK(sess.snapshot().beat == gp::GameBeat::Lobby); // Did NOT accidentally enter Approach/Aiming!
        CHECK(std::fabs(sess.snapshot().player_yaw - yaw0) > 0.12f);

        // Short touch tap (< 8.5 px) while hovering target returns true!
        tap.on_finger_down(8, 200.0f, 380.0f, true);
        tap.on_finger_move(8, 203.0f, 382.0f, 3.0f, 2.0f);
        CHECK(tap.on_finger_up(8, 203.0f, 382.0f, true));
    }

    // 2. P0 Luminous Porcelain Skin Shader Invariant (restored v0.1.13 brightness + single-stage highlight shoulder!)
    {
        const std::string bfs(gp::rhi::shaders::kBunnyFragBody);
        CHECK(bfs.find("uAmbientColor * 0.74") != std::string::npos);
        CHECK(bfs.find("uAmbientColor * 0.78") != std::string::npos);
        CHECK(bfs.find("skin_over") != std::string::npos);
        CHECK(bfs.find("cleavage_ao") != std::string::npos);
        CHECK(bfs.find("uAmbientColor * 0.54") == std::string::npos);
        CHECK(bfs.find("vec3(1.12)") == std::string::npos);
    }

    // 3. P0 Natural Close-Together Bust Proportions + Crisp Contact Cleavage (Both StraightDrop & HighScoop!)
    {
        for (gp::BunnyServerVariant var : {gp::BunnyServerVariant::AnimeStraightDrop, gp::BunnyServerVariant::AnimeHighScoop}) {
            const auto mesh = gp::app::build_anime_bunny_girl_npc_mesh(
                true, gp::BunnyEarPose::Drooped, var, gp::BunnyFaceStyle::ProceduralAnime);
            REQUIRE(mesh.vertices.size() > 8000u);
            REQUIRE(mesh.indices.size() > 24000u);

            float max_z_left_skin = -1.0f, max_z_right_skin = -1.0f, max_z_center_skin = -1.0f;
            float max_z_left_shell = -1.0f, max_z_right_shell = -1.0f, max_z_center_shell = -1.0f;

            for (const auto& v : mesh.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
                CHECK(std::isfinite(v.normal.x));
                CHECK(std::isfinite(v.normal.y));
                CHECK(std::isfinite(v.normal.z));

                if (v.pos.y >= 1.165f && v.pos.y <= 1.215f && v.pos.z > 0.03f) {
                    const float lx = v.pos.x - gp::app::bunny_sdf::spine_x(v.pos.y);
                    const bool is_skin = (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.uv.y < 0.25f);
                    const bool is_shell = (v.uv.x > 2.5f);
                    if (is_skin) {
                        if (lx >= -0.095f && lx <= -0.050f) max_z_left_skin = std::fmax(max_z_left_skin, v.pos.z);
                        if (lx >=  0.050f && lx <=  0.095f) max_z_right_skin = std::fmax(max_z_right_skin, v.pos.z);
                        if (std::fabs(lx) <= 0.012f)        max_z_center_skin = std::fmax(max_z_center_skin, v.pos.z);
                    } else if (is_shell) {
                        if (lx >= -0.095f && lx <= -0.050f) max_z_left_shell = std::fmax(max_z_left_shell, v.pos.z);
                        if (lx >=  0.050f && lx <=  0.095f) max_z_right_shell = std::fmax(max_z_right_shell, v.pos.z);
                        if (std::fabs(lx) <= 0.014f)        max_z_center_shell = std::fmax(max_z_center_shell, v.pos.z);
                    }
                }
            }
            for (const uint32_t idx : mesh.indices) {
                CHECK(idx < mesh.vertices.size());
            }

            // Close-together lush bust: lobes project warmly (> 0.160m), meet naturally at center (NO wide flat gap!),
            // AND still form a crisp central contact cleavage crease recessed >= 1.4 cm from bust apexes!
            CHECK(max_z_left_skin > 0.160f);
            CHECK(max_z_right_skin > 0.160f);
            CHECK(max_z_center_skin > 0.105f);
            CHECK((std::fmin(max_z_left_skin, max_z_right_skin) - max_z_center_skin) >= 0.014f);

            // Physical +3.4 mm bodysuit shell hugs the close-together bust & central V cleanly!
            CHECK(max_z_left_shell > 0.162f);
            CHECK(max_z_right_shell > 0.162f);
            if (max_z_center_shell > 0.0f) {
                CHECK((std::fmin(max_z_left_shell, max_z_right_shell) - max_z_center_shell) >= 0.012f);
            }
        }
    }

    // 4. P1 90s School Finished Balcony Corner, Wall-Mounted Poster, Translucent Window Glass & 2nd-Floor Vista
    {
        auto ev = gp::build_exterior_venue_spec("retro_school_90s_v1");
        REQUIRE(ev.kind == gp::ExteriorVenueKind::School90s);

        // Balcony corner wall_box exists cleanly without blocking hallway -> balcony walking aisle!
        bool has_corner_wall = false;
        for (uint8_t i = 0; i < ev.wall_box_count; ++i) {
            const auto& wb = ev.wall_boxes[i];
            if (wb.bmin.x <= 6.58f && wb.bmax.x >= 6.62f && wb.bmin.z <= 2.82f && wb.bmax.z >= 3.36f) {
                has_corner_wall = true;
            }
        }
        CHECK(has_corner_wall);
        CHECK(ev.is_local_walkable(6.60f, 1.50f)); // Hallway -> Balcony aisle remains completely open!
        CHECK(ev.is_local_walkable(7.35f, 2.55f)); // Standing on Balcony Overlook works cleanly!

        // Deep-Breathing Poster is mounted vertically as WallPoster on the finished balcony corner return wall!
        bool found_poster = false;
        for (uint8_t pi = 0; pi < ev.pickup_count; ++pi) {
            const auto& pk = ev.pickups[pi];
            if (std::string(pk.id) == "ext_breath_poster") {
                found_poster = true;
                CHECK(pk.mesh_kind == gp::ExteriorPickupMeshKind::WallPoster);
                CHECK(pk.local_pos.x == doctest::Approx(6.695f).epsilon(0.03f));
                CHECK(pk.local_pos.y >= 1.30f);
                const auto pm = gp::app::build_exterior_pickup_mesh(pk.mesh_kind, pk.primary_color, pk.accent_color);
                CHECK(pm.indices.size() >= 60u);
            }
        }
        CHECK(found_poster);

        // Verify balcony player raycast targets the wall-mounted Deep Breathing Poster cleanly!
        gp::GameSession sess;
        sess.init(cfg, gp::SaveData{});
        sess.start_new_run(88421ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
        sess.select_theme("retro_school_90s_v1");
        // Stand at (7.45, 1.62, 2.55) looking left-forward toward wall poster at (6.695, 1.56, 3.08)
        // dx = -0.755, dz = +0.53 -> local yaw = atan2(-dx, dz) = atan2(+0.755, 0.53) = +0.959 rad
        sess.debug_move_in_door_frame(7.45f, 2.55f, 0.96f, -0.06f, true);
        CHECK(sess.snapshot().hovered_target == gp::LobbyTarget::ExteriorPickup);
        CHECK(sess.snapshot().hovered_pickup_index >= 0);

        // Verify all 3 School moods produce valid 2nd-floor depth vista (y <= -3.35, z >= 25.0) & translucent glass!
        for (int mi = 0; mi < 3; ++mi) {
            ev.school_mood = static_cast<gp::SchoolTimeMood>(mi);
            const auto vm = gp::app::build_exterior_venue_mesh(ev);
            REQUIRE(!vm.vertices.empty());
            REQUIRE(!vm.indices.empty());
            float min_y = 10.0f, max_z = -10.0f;
            for (const auto& v : vm.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
                min_y = std::fmin(min_y, v.pos.y);
                max_z = std::fmax(max_z, v.pos.z);
            }
            for (const uint32_t idx : vm.indices) CHECK(idx < vm.vertices.size());
            CHECK(min_y <= -3.35f); // Genuine 2nd-floor elevation drop!
            CHECK(max_z >= 25.0f);  // Expansive schoolyard courtyard depth!

            const auto gm = gp::app::build_school_glass_mesh(ev.school_mood);
            REQUIRE(gm.indices.size() >= 30u);
            for (const auto& v : gm.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(v.color.w > 0.05f);
                CHECK(v.color.w < 0.45f);
            }
            for (const uint32_t idx : gm.indices) CHECK(idx < gm.vertices.size());
        }
    }
}

TEST_CASE("v0.1.14.1 P0/P1 Unlocked-Mouse Pointer Lock, Figurine Face Proportions, Zero Divider Clipping, Flush Dryer & 7 Openable School Lockers") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. P0 True Figurine Anime Face Proportions (mid-face eyes v~0.475, wider spacing ec_x~0.180, mouth at v~0.220)
    {
        const auto face = gp::app::bunny_head::generate_anime_face_texture();
        REQUIRE(face.width == 512u);
        REQUIRE(face.height == 512u);

        auto px_rgb = [&](uint32_t x, uint32_t y) -> std::array<uint8_t, 3> {
            const std::size_t idx = (static_cast<std::size_t>(y) * 512u + static_cast<std::size_t>(x)) * 4u;
            return {face.pixels[idx], face.pixels[idx + 1u], face.pixels[idx + 2u]};
        };

        // Measure iris pixel vertical centroid (v in [0,1]) and horizontal offset from center (|u - 0.5|)
        double iris_v_sum = 0.0, iris_ax_sum = 0.0;
        int iris_cnt = 0;
        // Measure rosy lip pixel vertical centroid near centerline (|u - 0.5| < 0.08, v in [0.12, 0.34])
        double lip_v_sum = 0.0;
        int lip_cnt = 0;
        for (uint32_t y = 0; y < 512u; ++y) {
            const float v = (static_cast<float>(y) + 0.5f) / 512.0f;
            for (uint32_t x = 0; x < 512u; ++x) {
                const float u = (static_cast<float>(x) + 0.5f) / 512.0f;
                const auto c = px_rgb(x, y);
                if (c[2] > c[0] + 40 && c[2] > 120) {
                    iris_v_sum += v;
                    iris_ax_sum += std::fabs(u - 0.5f);
                    ++iris_cnt;
                }
                if (std::fabs(u - 0.5f) < 0.07f && v > 0.12f && v < 0.34f &&
                    c[0] > 150 && c[1] < 130 && c[2] < 140) {
                    lip_v_sum += v;
                    ++lip_cnt;
                }
            }
        }
        REQUIRE(iris_cnt > 1500);
        REQUIRE(lip_cnt > 40);
        const double iris_v = iris_v_sum / static_cast<double>(iris_cnt);
        const double iris_ax = iris_ax_sum / static_cast<double>(iris_cnt);
        const double lip_v = lip_v_sum / static_cast<double>(lip_cnt);

        CHECK(iris_v >= 0.455);
        CHECK(iris_v <= 0.505); // Centered right at mid-face!
        CHECK(iris_ax >= 0.165); // Wider ~1 eye-width spacing (NOT cramped at 0.148)!
        CHECK(lip_v >= 0.195);
        CHECK(lip_v <= 0.250);  // Cleanly midway between nose & chin (eliminating giant empty chin)!
    }

    // 2. P1 Wall Hygiene Scoreboard Z-Fighting Prevention & Detailed Flush Hand Dryer (ZERO 2 cm floating wall gap!)
    {
        const auto board = gp::app::build_hygiene_board_mesh();
        REQUIRE(board.indices.size() > 36u);
        float min_z = 10.0f, max_z = -10.0f;
        for (const auto& v : board.vertices) {
            min_z = std::fmin(min_z, v.pos.z);
            max_z = std::fmax(max_z, v.pos.z);
        }
        CHECK(min_z >= 0.015f); // Backing frame strictly proud of wall z = 0 (+1.6 cm)!
        CHECK(max_z <= 0.090f);

        const auto& th = cfg.themes.front();
        const auto dryer = gp::app::build_hand_dryer_mesh(th);
        REQUIRE(dryer.indices.size() > 150u); // Detailed housing + vent + chrome lip + badge + IR LED!
        float d_min_z = 10.0f, d_max_z = -10.0f;
        for (const auto& v : dryer.vertices) {
            d_min_z = std::fmin(d_min_z, v.pos.z);
            d_max_z = std::fmax(d_max_z, v.pos.z);
        }
        CHECK(d_min_z == doctest::Approx(0.0f).epsilon(0.002f)); // Flush against wall (ZERO floating gap)!
        CHECK(d_max_z >= 0.175f);

        gp::GameSession sess;
        sess.init(cfg, gp::SaveData{});
        gp::AudioCueEvents cues{};
        CHECK(sess.interact_hand_dryer(&cues));
        CHECK(cues.hand_dryer_blast);
        CHECK(sess.snapshot().hand_dryer_blast_timer > 0.5f);
        CHECK(std::string(sess.snapshot().banter_loc_key) == "banter.hand_dryer.blast");
    }

    // 3. P1 ZERO Broken-Divider Clipping Across ALL 9 FloorPlanKind Topologies (180 rounds stress check!)
    {
        int broken_checked = 0;
        for (int fk = 0; fk < 9; ++fk) {
            const auto kind = static_cast<gp::FloorPlanKind>(fk);
            int non_dense_tested = 0;
            for (uint64_t s = 1; s <= 40 && non_dense_tested < 20; ++s) {
                gp::Pcg32 rng(0xD171DE00ULL + static_cast<uint64_t>(fk) * 1000ULL + s, 0xCAFEBABEULL);
                gp::FloorPlanSpec fp = gp::build_floor_plan_spec(kind, rng, 4u);
                if (fp.ultra_dense_urinals) {
                    CHECK(fp.divider_state == gp::DividerState::None);
                    continue;
                }
                ++non_dense_tested;
                fp.divider_state = gp::DividerState::Broken;
                // Stress-test with mixed Oversized / Classic / VintageTrough / StainlessSteel urinals!
                gp::UrinalStyle styles[gp::FloorPlanSpec::kMaxUrinals]{};
                gp::PorcelainSizeVariant sizes[gp::FloorPlanSpec::kMaxUrinals]{};
                for (uint8_t i = 0; i < fp.urinal_count; ++i) {
                    styles[i] = (i == 0 && (s % 4 == 0)) ? gp::UrinalStyle::VintageTrough : gp::UrinalStyle::StandardPorcelain;
                    sizes[i] = ((i + s) % 3 == 0) ? gp::PorcelainSizeVariant::Oversized : gp::PorcelainSizeVariant::Classic;
                }
                gp::populate_floor_plan_dividers(fp, styles, fp.urinal_count, rng, sizes);
                for (uint8_t di = 0; di < fp.divider_count; ++di) {
                    const auto& div = fp.dividers[di];
                    if (div.broken) ++broken_checked;
                    CHECK(gp::divider_clears_room(fp, div, styles, sizes, fp.urinal_count));
                }
            }
            CHECK(non_dense_tested == 20);
        }
        CHECK(broken_checked >= 180);
    }

    // 4. P1 90s School 7 Openable Interactive Hallway Lockers (hinge toggle, deterministic contents, pickups & banter!)
    {
        gp::GameSession sess_a, sess_b;
        sess_a.init(cfg, gp::SaveData{});
        sess_b.init(cfg, gp::SaveData{});
        sess_a.select_theme("retro_school_90s_v1");
        sess_b.select_theme("retro_school_90s_v1");
        sess_a.start_new_run(909090ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));
        sess_b.start_new_run(909090ULL, 1u, false, 1u, static_cast<int>(gp::FloorPlanKind::Classic));

        // Deterministic locker contents across runs with the same seed!
        for (std::size_t li = 0; li < gp::ExteriorVenueSpec::kSchoolLockerCount; ++li) {
            CHECK(sess_a.snapshot().school_locker_content[li] == sess_b.snapshot().school_locker_content[li]);
            CHECK(sess_a.snapshot().school_locker_jammed[li] == sess_b.snapshot().school_locker_jammed[li]);
            CHECK(!sess_a.snapshot().school_locker_open[li]);
        }

        // Advance Hold-It tension slightly so HoldItItem relief drop is clearly measurable!
        for (int i = 0; i < 60 * 10; ++i) {
            (void)sess_a.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        const float tension_before = sess_a.snapshot().hold_it_tension;
        REQUIRE(tension_before > 0.25f);

        int opened_count = 0;
        int jammed_count = 0;
        bool saw_exam = false, saw_manga = false, saw_shoe = false, saw_hold_item = false;
        for (uint8_t li = 0; li < gp::ExteriorVenueSpec::kSchoolLockerCount; ++li) {
            const auto content = static_cast<gp::SchoolLockerContent>(sess_a.snapshot().school_locker_content[li]);
            gp::AudioCueEvents cues{};
            const bool ok = sess_a.interact_school_locker(li, &cues);
            if (content == gp::SchoolLockerContent::Jammed) {
                CHECK(!ok);
                CHECK(!sess_a.snapshot().school_locker_open[li]);
                CHECK(cues.door_jammed);
                CHECK(std::string(sess_a.snapshot().banter_loc_key) == "banter.school_locker.jammed");
                ++jammed_count;
            } else {
                CHECK(ok);
                CHECK(sess_a.snapshot().school_locker_open[li]);
                CHECK(cues.locker_creak);
                ++opened_count;
                if (content == gp::SchoolLockerContent::ZeroPointExam)    saw_exam = true;
                if (content == gp::SchoolLockerContent::ConfiscatedManga) saw_manga = true;
                if (content == gp::SchoolLockerContent::SmellyGymShoe)    saw_shoe = true;
                if (content == gp::SchoolLockerContent::HoldItItem)       saw_hold_item = true;

                // Clicking open locker again cleanly closes it!
                CHECK(sess_a.interact_school_locker(li, &cues));
                CHECK(!sess_a.snapshot().school_locker_open[li]);
            }
        }
        CHECK(jammed_count == 1);
        CHECK(opened_count == 6);
        CHECK(saw_exam);
        CHECK(saw_manga);
        CHECK(saw_shoe);
        CHECK(saw_hold_item);
        CHECK(sess_a.snapshot().hold_it_tension < tension_before - 0.15f);
        CHECK(sess_a.snapshot().score >= 260); // 80 (exam) + 80 (manga) + 100 (shoe)

        // Verify all locker doors & interior props build valid non-empty 3D geometry
        CHECK(gp::app::build_school_locker_door_mesh(false).indices.size() >= 60u);
        CHECK(gp::app::build_school_locker_door_mesh(true).indices.size() >= 60u);
        for (auto ct : {gp::SchoolLockerContent::SpareTissue, gp::SchoolLockerContent::HoldItItem,
                        gp::SchoolLockerContent::ZeroPointExam, gp::SchoolLockerContent::ConfiscatedManga,
                        gp::SchoolLockerContent::SmellyGymShoe}) {
            const auto pm = gp::app::build_school_locker_prop_mesh(ct);
            CHECK(pm.indices.size() >= 36u);
        }

        // Verify raycast targets Locker #1 cleanly when standing in front of hallway lockers!
        sess_a.debug_move_in_door_frame(-4.80f, 1.45f, gp::kPi, -0.05f, true);
        CHECK(sess_a.snapshot().hovered_target == gp::LobbyTarget::SchoolLocker);
        CHECK(sess_a.snapshot().hovered_school_locker == 0);

        // Verify all new v0.1.14.1 localization keys exist in zh-CN, zh-TW, en-US
        static constexpr const char* kV01141Keys[] = {
            "hover.hand_dryer", "hover.school_locker_open", "hover.school_locker_close",
            "banter.hand_dryer.blast", "banter.hand_dryer.washed", "banter.hand_dryer.wet_pants",
            "banter.school_locker.jammed", "banter.school_locker.empty", "banter.school_locker.already_empty",
            "banter.school_locker.tissue", "banter.school_locker.hold_item",
            "banter.school_locker.exam", "banter.school_locker.manga", "banter.school_locker.shoe"
        };
        for (const char* loc_id : {"zh-CN", "zh-TW", "en-US"}) {
            auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
            REQUIRE(lr.has_value());
            for (const char* k : kV01141Keys) {
                CHECK(lr.value().get(k) != k);
            }
        }
    }
}

TEST_CASE("v0.1.14.2 P0 NPR 128x128 SDF Face Shadow Map, Flattened Anime Profile, Watertight Local Chest Subdivision & Outward CCW Winding") {
    // 1. Procedural 128x128 2D SDF Face Shadow Map (zero NaN/OOB, valid [0,255] range, clean left-to-right progression)
    {
        const auto sdf_img = gp::app::bunny_head::generate_anime_face_sdf_shadow_map();
        REQUIRE(sdf_img.width == 128u);
        REQUIRE(sdf_img.height == 128u);
        REQUIRE(sdf_img.pixels.size() == 128u * 128u * 4u);

        uint8_t min_v = 255u, max_v = 0u;
        double left_sum = 0.0, right_sum = 0.0;
        int left_cnt = 0, right_cnt = 0;
        for (uint32_t y = 0; y < 128u; ++y) {
            for (uint32_t x = 0; x < 128u; ++x) {
                const std::size_t idx = (static_cast<std::size_t>(y) * 128u + static_cast<std::size_t>(x)) * 4u;
                const uint8_t r = sdf_img.pixels[idx + 0u];
                const uint8_t g = sdf_img.pixels[idx + 1u];
                const uint8_t b = sdf_img.pixels[idx + 2u];
                const uint8_t a = sdf_img.pixels[idx + 3u];
                CHECK(r == g);
                CHECK(r == b);
                CHECK(a == 255u);
                min_v = std::min(min_v, r);
                max_v = std::max(max_v, r);
                if (x < 16u) { left_sum += r; ++left_cnt; }
                if (x >= 112u) { right_sum += r; ++right_cnt; }
            }
        }
        CHECK(min_v >= 5u);
        CHECK(max_v <= 250u);
        CHECK((right_sum / right_cnt) - (left_sum / left_cnt) >= 150.0);

        // Verify eye bridge (v ~ 0.50) holds a higher lit threshold than lower cheek/nose cusp at mid-face u ~ 0.46
        const uint32_t cx = 59u; // u ~ 0.465
        const uint8_t eye_val  = sdf_img.pixels[(64u * 128u + cx) * 4u]; // v ~ 0.50
        const uint8_t nose_val = sdf_img.pixels[(49u * 128u + cx) * 4u]; // v ~ 0.382
        CHECK(eye_val > nose_val + 15u);
    }

    // 2. Watertight Local 1-to-4 Chest/Cleavage Subdivision + Newton SDF Re-Projection (ZERO cracks/T-junctions!)
    {
        gp::app::bunny_sdf::BakeStats stats{};
        const auto body = gp::app::bunny_sdf::bake_body_surface_nets(&stats);
        REQUIRE(stats.torso_vertex_count > 0u);
        REQUIRE(stats.torso_triangle_count > 0u);
        CHECK(stats.chest_subdiv_verts >= 800u);
        // Bounded vertex/startup budget (faster 11.5 mm base torso + strictly local chest refinement!)
        CHECK(stats.torso_vertex_count <= 22000u);

        // Every vertex position & normal must be finite and unit-length
        for (const auto& v : body.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            CHECK(std::isfinite(v.normal.x));
            CHECK(std::isfinite(v.normal.y));
            CHECK(std::isfinite(v.normal.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.98f);
            CHECK(nl <= 1.02f);
        }

        // Strict manifold edge check over the entire subdivided torso mesh (indices[0 .. torso_triangle_count * 3]):
        // Every undirected edge touching y in [1.02, 1.40] MUST have EXACTLY 2 incident triangles (0 open edges / T-junctions!)
        std::unordered_map<uint64_t, uint32_t> edge_counts;
        edge_counts.reserve(stats.torso_triangle_count * 2u);
        auto add_edge = [&](uint32_t u, uint32_t v) {
            const uint32_t lo = (u < v) ? u : v;
            const uint32_t hi = (u < v) ? v : u;
            const uint64_t key = (static_cast<uint64_t>(lo) << 32) | static_cast<uint64_t>(hi);
            ++edge_counts[key];
        };

        double cleavage_edge_sum = 0.0;
        int cleavage_edge_cnt = 0;
        const std::size_t torso_ic = static_cast<std::size_t>(stats.torso_triangle_count) * 3u;
        REQUIRE(torso_ic <= body.indices.size());
        for (std::size_t k = 0; k + 2u < torso_ic; k += 3u) {
            const uint32_t i0 = body.indices[k + 0u];
            const uint32_t i1 = body.indices[k + 1u];
            const uint32_t i2 = body.indices[k + 2u];
            REQUIRE(i0 < stats.torso_vertex_count);
            REQUIRE(i1 < stats.torso_vertex_count);
            REQUIRE(i2 < stats.torso_vertex_count);
            add_edge(i0, i1);
            add_edge(i1, i2);
            add_edge(i2, i0);

            const gp::Vec3 cent = (body.vertices[i0].pos + body.vertices[i1].pos + body.vertices[i2].pos) * (1.0f / 3.0f);
            const float lx = std::fabs(cent.x - gp::app::bunny_sdf::spine_x(cent.y));
            const float lz = cent.z - gp::app::bunny_sdf::spine_z(cent.y);
            if (cent.y >= 1.14f && cent.y <= 1.26f && lx < 0.045f && lz > 0.055f) {
                cleavage_edge_sum += gp::length(body.vertices[i0].pos - body.vertices[i1].pos);
                cleavage_edge_sum += gp::length(body.vertices[i1].pos - body.vertices[i2].pos);
                cleavage_edge_sum += gp::length(body.vertices[i2].pos - body.vertices[i0].pos);
                cleavage_edge_cnt += 3;
            }
        }

        uint32_t open_chest_edges = 0u;
        uint32_t non_manifold_chest_edges = 0u;
        for (const auto& [key, cnt] : edge_counts) {
            const uint32_t u = static_cast<uint32_t>(key >> 32);
            const uint32_t v = static_cast<uint32_t>(key & 0xFFFFFFFFu);
            const float ym = 0.5f * (body.vertices[u].pos.y + body.vertices[v].pos.y);
            if (ym >= 1.02f && ym <= 1.40f) {
                if (cnt == 1u) ++open_chest_edges;
                else if (cnt != 2u) ++non_manifold_chest_edges;
            }
        }
        CHECK(open_chest_edges == 0u);
        CHECK(non_manifold_chest_edges == 0u);
        REQUIRE(cleavage_edge_cnt >= 60);
        // 2 rounds of 1-to-4 subdivision cut 11.5 mm edges well below 5.0 mm right inside the cleavage crease!
        CHECK((cleavage_edge_sum / static_cast<double>(cleavage_edge_cnt)) <= 0.0052);
    }

    // 3. Flattened Anime Facial Plane, Defined Side-Profile Silhouette & 100% Outward CCW Winding
    {
        gp::app::bunny_head::BunnyCharacterRecipe recipe{};
        recipe.body.cut = gp::app::bunny_sdf::BunnyOutfitCut::StraightDrop;
        recipe.head.face_style = gp::BunnyFaceStyle::ProceduralAnime;
        recipe.head.ear_pose = gp::BunnyEarPose::Drooped;
        const auto ch = gp::app::bunny_head::assemble_stylized_bunny_character(recipe);
        REQUIRE(!ch.vertices.empty());
        REQUIRE(!ch.indices.empty());

        // Inspect centerline facial profile vertices (CHANNEL A: uv.x < -0.5, |u - 0.5| < 0.04)
        float nose_z = -10.0f;
        float philtrum_z = 10.0f;
        float lip_z = -10.0f;
        for (const auto& v : ch.vertices) {
            if (v.uv.x >= -0.5f) continue;
            const float fu = -(v.uv.x + 1.0f);
            const float fv = v.uv.y;
            if (std::fabs(fu - 0.50f) < 0.04f) {
                if (fv >= 0.34f && fv <= 0.39f) nose_z = std::fmax(nose_z, v.pos.z);
                if (fv >= 0.27f && fv <= 0.32f) philtrum_z = std::fmin(philtrum_z, v.pos.z);
                if (fv >= 0.20f && fv <= 0.24f) lip_z = std::fmax(lip_z, v.pos.z);
            }
        }
        CHECK(nose_z > -1.0f);
        CHECK(philtrum_z < 1.0f);
        CHECK(lip_z > -1.0f);
        CHECK((nose_z - philtrum_z) >= 0.009f); // Crisp small anime nose tip proud of recessed philtrum!
        CHECK(lip_z > philtrum_z);              // Subtle lip ridge below recessed philtrum!

        // Verify 100% outward CCW triangle winding (guarantees clean GL_FRONT-culled Inverted-Hull outline!)
        uint32_t flipped_tris = 0u;
        for (std::size_t k = 0; k + 2u < ch.indices.size(); k += 3u) {
            const auto& v0 = ch.vertices[ch.indices[k + 0u]];
            const auto& v1 = ch.vertices[ch.indices[k + 1u]];
            const auto& v2 = ch.vertices[ch.indices[k + 2u]];
            const gp::Vec3 fn = gp::cross(v1.pos - v0.pos, v2.pos - v0.pos);
            if (gp::length_sq(fn) < 1e-12f) continue;
            const gp::Vec3 avg_n = v0.normal + v1.normal + v2.normal;
            if (gp::dot(fn, avg_n) < -1e-7f) ++flipped_tris;
        }
        CHECK(flipped_tris == 0u);
    }
}

TEST_CASE("v0.1.14.4 Tuned Character Baseline, PCHIP Torso Spline, Smooth Cleavage U-Groove & Studio API") {
    using namespace gp::app;

    // 1. Exact v0.1.14.4 tuned defaults on CharacterGeomParams & CharacterShaderParams
    const bunny_sdf::CharacterGeomParams dg{};
    CHECK(dg.top_anchor_x == doctest::Approx(0.052f));
    CHECK(dg.top_anchor_y == doctest::Approx(1.312f));
    CHECK(dg.top_anchor_z_off == doctest::Approx(0.026f));
    CHECK(dg.r_top == doctest::Approx(0.032f));
    CHECK(dg.low_full_x == doctest::Approx(0.069f));
    CHECK(dg.low_full_y == doctest::Approx(1.196f));
    CHECK(dg.low_full_z_off == doctest::Approx(0.094f));
    CHECK(dg.r_bot == doctest::Approx(0.071f));
    CHECK(dg.lobe_x == doctest::Approx(0.069f));
    CHECK(dg.lobe_y == doctest::Approx(1.188f));
    CHECK(dg.lobe_z_off == doctest::Approx(0.094f));
    CHECK(dg.lobe_rx == doctest::Approx(0.083f));
    CHECK(dg.lobe_ry == doctest::Approx(0.077f));
    CHECK(dg.lobe_rz == doctest::Approx(0.096f));
    CHECK(dg.lobe_rot_x == doctest::Approx(0.16f));
    CHECK(dg.lobe_rot_y == doctest::Approx(0.14f));
    CHECK(dg.slope_lobe_smin == doctest::Approx(0.020f));
    CHECK(dg.cleavage_u_smin == doctest::Approx(0.0050f));
    CHECK(dg.k_bust_center == doctest::Approx(0.0020f));
    CHECK(dg.k_bust_lower == doctest::Approx(0.024f));
    CHECK(dg.k_bust_upper == doctest::Approx(0.040f));
    CHECK(dg.center_att_inner == doctest::Approx(0.004f));
    CHECK(dg.center_att_outer == doctest::Approx(0.016f));
    CHECK(dg.upper_env_y0 == doctest::Approx(1.235f));
    CHECK(dg.upper_env_y1 == doctest::Approx(1.340f));
    CHECK(dg.gate_center_att_by_y);
    CHECK(dg.subdiv_r1_ymax == doctest::Approx(1.390f));
    CHECK(dg.subdiv_r2_ymax == doctest::Approx(1.310f));
    CHECK(dg.normal_smooth_passes == 3);
    CHECK(dg.normal_smooth_weight == doctest::Approx(0.65f));
    CHECK(dg.normal_smooth_center_excl_x0 == doctest::Approx(0.015f));
    CHECK(dg.normal_smooth_center_excl_x1 == doctest::Approx(0.026f));
    CHECK(dg.normal_smooth_include_upper_center);

    const gp::rhi::CharacterShaderParams ds{};
    CHECK(ds.skin_cel_lo == doctest::Approx(0.38f));
    CHECK(ds.skin_cel_hi == doctest::Approx(0.56f));
    CHECK(ds.skin_cel_dark == doctest::Approx(0.76f));
    CHECK(ds.cleavage_y_lo0 == doctest::Approx(1.120f));
    CHECK(ds.cleavage_y_lo1 == doctest::Approx(1.155f));
    CHECK(ds.cleavage_y_hi0 == doctest::Approx(1.258f));
    CHECK(ds.cleavage_y_hi1 == doctest::Approx(1.298f));
    CHECK(ds.cleavage_x_inner == doctest::Approx(0.0030f));
    CHECK(ds.cleavage_x_outer == doctest::Approx(0.015f));
    CHECK(ds.cleavage_ao_strength == doctest::Approx(0.42f));
    CHECK(ds.upper_chest_normal_blend == doctest::Approx(0.32f));
    CHECK(ds.outline_width_mm == doctest::Approx(1.6f));
    CHECK(ds.outline_mask_front_chest);

    // 1b. PCHIP Monotone Cubic Hermite Spline in eval_profile():
    //     Eliminates zero-slope 360-deg horizontal terraces at monotonic torso knots with ZERO overshoot!
    {
        static constexpr int kN = 10;
        static constexpr float kY[kN] = {
            0.735f, 0.805f, 0.870f, 0.945f, 1.035f, 1.130f, 1.225f, 1.310f, 1.362f, 1.448f
        };
        static constexpr float kRx[kN] = {
            0.072f, 0.132f, 0.156f, 0.120f, 0.088f, 0.104f, 0.118f, 0.124f, 0.054f, 0.036f
        };
        static constexpr float kRzFront[kN] = {
            0.062f, 0.082f, 0.088f, 0.072f, 0.062f, 0.071f, 0.068f, 0.058f, 0.045f, 0.037f
        };
        const float eps = 1e-4f;
        // Exact interpolation at every knot
        for (int i = 0; i < kN; ++i) {
            CHECK(bunny_sdf::eval_profile(kY[i], kY, kRx, kN) == doctest::Approx(kRx[i]).epsilon(1e-5f));
            CHECK(bunny_sdf::eval_profile(kY[i], kY, kRzFront, kN) == doctest::Approx(kRzFront[i]).epsilon(1e-5f));
        }
        // Monotonic interior knots MUST have continuous, strictly NON-ZERO dr/dy (ZERO flat terrace!)
        for (int idx : {1, 3, 5, 6, 8}) {
            const float yk = kY[idx];
            const float d_left  = (bunny_sdf::eval_profile(yk, kY, kRx, kN) - bunny_sdf::eval_profile(yk - eps, kY, kRx, kN)) / eps;
            const float d_right = (bunny_sdf::eval_profile(yk + eps, kY, kRx, kN) - bunny_sdf::eval_profile(yk, kY, kRx, kN)) / eps;
            CHECK(std::fabs(d_left - d_right) < 0.03f);  // C1 continuous!
            CHECK(std::fabs(d_left) > 0.08f);            // Strictly non-zero slope (no terrace)!
            CHECK(d_left * d_right > 0.0f);
        }
        // Upper-chest monotonic front depth knots (1.225, 1.310, 1.362) must descend smoothly with ZERO terraces
        for (int idx : {6, 7, 8}) {
            const float yk = kY[idx];
            const float d_left  = (bunny_sdf::eval_profile(yk, kY, kRzFront, kN) - bunny_sdf::eval_profile(yk - eps, kY, kRzFront, kN)) / eps;
            const float d_right = (bunny_sdf::eval_profile(yk + eps, kY, kRzFront, kN) - bunny_sdf::eval_profile(yk, kY, kRzFront, kN)) / eps;
            CHECK(d_left < -0.02f);
            CHECK(d_right < -0.02f);
            CHECK(std::fabs(d_left - d_right) < 0.02f);
        }
        // Zero overshoot inside every interval (strictly bounded by adjacent knot values!)
        for (int i = 0; i < kN - 1; ++i) {
            const float lo_x = std::fmin(kRx[i], kRx[i + 1]) - 1e-5f;
            const float hi_x = std::fmax(kRx[i], kRx[i + 1]) + 1e-5f;
            for (int s = 1; s < 10; ++s) {
                const float ys = gp::lerp_f(kY[i], kY[i + 1], static_cast<float>(s) / 10.0f);
                const float vx = bunny_sdf::eval_profile(ys, kY, kRx, kN);
                CHECK(vx >= lo_x);
                CHECK(vx <= hi_x);
            }
        }
    }

    // 1c. Smooth Cleavage U-Groove (`cleavage_u_smin = 0.0050f`):
    //     Normals across x = spine_x(1.20) +- 1.2 mm must rotate smoothly (ZERO 180-deg flip!)
    {
        const float cx = bunny_sdf::spine_x(1.20f);
        const float cz = bunny_sdf::spine_z(1.20f);
        // Find exact z where sd_teardrop_bust(cx, 1.19, z) == 0
        float z_lo = cz + 0.04f, z_hi = cz + 0.22f;
        for (int it = 0; it < 20; ++it) {
            const float zm = 0.5f * (z_lo + z_hi);
            if (bunny_sdf::sd_teardrop_bust({cx, 1.19f, zm}, dg) <= 0.0f) z_lo = zm;
            else z_hi = zm;
        }
        const float z_surf = 0.5f * (z_lo + z_hi);
        auto bust_grad = [&](gp::Vec3 p, const bunny_sdf::CharacterGeomParams& prm) noexcept -> gp::Vec3 {
            static constexpr float e = 0.0005f;
            const float gx = bunny_sdf::sd_teardrop_bust({p.x + e, p.y, p.z}, prm) - bunny_sdf::sd_teardrop_bust({p.x - e, p.y, p.z}, prm);
            const float gy = bunny_sdf::sd_teardrop_bust({p.x, p.y + e, p.z}, prm) - bunny_sdf::sd_teardrop_bust({p.x, p.y - e, p.z}, prm);
            const float gz = bunny_sdf::sd_teardrop_bust({p.x, p.y, p.z + e}, prm) - bunny_sdf::sd_teardrop_bust({p.x, p.y, p.z - e}, prm);
            return gp::normalize_safe({gx, gy, gz}, {0.0f, 0.0f, 1.0f});
        };
        const gp::Vec3 nl_smooth = bust_grad({cx - 0.0012f, 1.19f, z_surf}, dg);
        const gp::Vec3 nr_smooth = bust_grad({cx + 0.0012f, 1.19f, z_surf}, dg);
        CHECK(gp::dot(nl_smooth, nr_smooth) > 0.25f); // Smooth forward U-groove transition (ZERO obtuse flip!)

        // Compare against legacy hard-min (cleavage_u_smin = 0.0f) which snaps normals past 90 deg across x=0
        bunny_sdf::CharacterGeomParams hard_gp = dg;
        hard_gp.cleavage_u_smin = 0.0f;
        const gp::Vec3 nl_hard = bust_grad({cx - 0.0012f, 1.19f, z_surf}, hard_gp);
        const gp::Vec3 nr_hard = bust_grad({cx + 0.0012f, 1.19f, z_surf}, hard_gp);
        CHECK(gp::dot(nl_hard, nr_hard) < 0.0f);
        CHECK(gp::dot(nl_smooth, nr_smooth) > gp::dot(nl_hard, nr_hard) + 0.35f);
    }

    // 2. Roster & Controller Headless Verification (all 16 variants + camera preservation + wireframe edges)
    REQUIRE(kStudioCharacterRoster.size() == 16u);
    CharacterStudioController ctrl;
    ctrl.rebuild_headless(true);
    const uint32_t v0 = ctrl.vertex_count();
    const uint32_t t0 = ctrl.triangle_count();
    const uint32_t e0 = ctrl.edge_count();
    CHECK(v0 > 10000u);
    CHECK(t0 > 20000u);
    CHECK(e0 > 30000u);

    // Switching characters preserves current camera angle & builds valid meshes + wireframe edge lists
    ctrl.set_camera_preset(1);
    ctrl.camera().orbit(40.0f, -15.0f);
    const float saved_yaw = ctrl.camera().yaw;
    const float saved_dist = ctrl.camera().distance;
    for (const auto& entry : kStudioCharacterRoster) {
        ctrl.select_character(entry.id, nullptr);
        CHECK(std::string(ctrl.active_entry().id) == entry.id);
        CHECK(ctrl.vertex_count() > 200u);
        CHECK(ctrl.triangle_count() > 200u);
        CHECK(ctrl.edge_count() > 300u);
        CHECK(ctrl.camera().yaw == doctest::Approx(saved_yaw));
        CHECK(ctrl.camera().distance == doctest::Approx(saved_dist));
    }

    // 3. Live Geometry Param JSON Rebuild & Watertightness + Safe Invalid-JSON Handling
    ctrl.select_character("anime_straight_drop", nullptr);
    const uint32_t rc_before = ctrl.rebuild_count();
    ctrl.set_geom_params_json("{not valid json!!", nullptr);
    CHECK(ctrl.rebuild_count() == rc_before); // Malformed JSON safely ignored (no exceptions!)

    ctrl.set_geom_params_json(
        R"({"lobe_rx": 0.092, "top_anchor_y": 1.328, "cleavage_u_smin": 0.0080, "gate_center_att_by_y": false, "subdiv_r1_ymax": 1.34, "normal_smooth_include_upper_center": false})",
        nullptr);
    CHECK(ctrl.rebuild_count() == rc_before + 1u);
    CHECK(ctrl.geom_params().lobe_rx == doctest::Approx(0.092f));
    CHECK(ctrl.geom_params().top_anchor_y == doctest::Approx(1.328f));
    CHECK(ctrl.geom_params().cleavage_u_smin == doctest::Approx(0.0080f));
    CHECK(!ctrl.geom_params().gate_center_att_by_y);
    CHECK(ctrl.geom_params().subdiv_r1_ymax == doctest::Approx(1.34f));
    CHECK(!ctrl.geom_params().normal_smooth_include_upper_center);
    CHECK(ctrl.vertex_count() != v0);

    // 4. Shader Params JSON Update & Reset Defaults
    ctrl.set_shader_params_json(
        R"({"cleavage_ao_strength": 0.88, "upper_chest_normal_blend": 0.45, "outline_width_mm": 2.4, "outline_mask_front_chest": false, "debug_view": 1})");
    CHECK(ctrl.shader_ctrl().shader.cleavage_ao_strength == doctest::Approx(0.88f));
    CHECK(ctrl.shader_ctrl().shader.upper_chest_normal_blend == doctest::Approx(0.45f));
    CHECK(ctrl.shader_ctrl().shader.outline_width_mm == doctest::Approx(2.4f));
    CHECK(!ctrl.shader_ctrl().shader.outline_mask_front_chest);
    CHECK(ctrl.shader_ctrl().debug_view == 1);

    // Roster & stats JSON serialize cleanly and parse back (including cleavage_u_smin)
    const auto rj = nlohmann::json::parse(ctrl.roster_json(), nullptr, false);
    REQUIRE(!rj.is_discarded());
    CHECK(rj.size() == 16u);
    const auto sj = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
    REQUIRE(!sj.is_discarded());
    CHECK(sj["geom"]["lobe_rx"].get<float>() == doctest::Approx(0.092f));
    CHECK(sj["geom"]["cleavage_u_smin"].get<float>() == doctest::Approx(0.0080f));
    CHECK(sj["shader"]["cleavage_ao_strength"].get<float>() == doctest::Approx(0.88f));

    ctrl.reset_defaults(nullptr);
    CHECK(ctrl.geom_params() == dg);
    CHECK(ctrl.shader_ctrl().shader.cleavage_ao_strength == doctest::Approx(0.42f));
    CHECK(ctrl.shader_ctrl().shader.outline_mask_front_chest);
    CHECK(ctrl.shader_ctrl().debug_view == 0);
    CHECK(ctrl.vertex_count() == v0);
    CHECK(ctrl.triangle_count() == t0);
    CHECK(ctrl.edge_count() == e0);

    // 5. Studio stage mesh valid & finite
    const auto stage = build_studio_stage_mesh();
    CHECK(stage.vertices.size() > 60u);
    CHECK(stage.indices.size() > 120u);
}

TEST_CASE("v0.1.14.5 sd_round_cone C0/C1 Smoothness (r1 > r2 & r1 < r2), Front-Chest Vertical Normal Continuity & CharacterRegistry") {
    using namespace gp::app;

    // 1. Exact sd_round_cone continuity & C1 smoothness for r1 > r2, r1 < r2 (bust slope & trapezius),
    //    and degenerate enclosed sphere (a2 <= 0)
    {
        struct ConeCase {
            gp::Vec3 a;
            gp::Vec3 b;
            float r1;
            float r2;
            gp::Vec3 radial_dir;
        };
        const ConeCase cases[] = {
            // Bust upper slope (r1 < r2: r_top = 0.032 < r_bot = 0.071)
            {{0.052f, 1.312f, 0.026f}, {0.069f, 1.196f, 0.094f}, 0.032f, 0.071f, {0.0f, 0.0f, 1.0f}},
            // Reversed orientation (r1 > r2)
            {{0.069f, 1.196f, 0.094f}, {0.052f, 1.312f, 0.026f}, 0.071f, 0.032f, {0.0f, 0.0f, 1.0f}},
            // Shoulders/trapezius (r1 < r2: 0.030 < 0.035)
            {{-0.028f, 1.372f, -0.004f}, {-0.148f, 1.314f, -0.008f}, 0.030f, 0.035f, {0.0f, 1.0f, 0.0f}},
            // Equal radii (cylinder + sphere caps)
            {{0.0f, 1.0f, 0.0f}, {0.0f, 1.2f, 0.0f}, 0.050f, 0.050f, {0.0f, 0.0f, 1.0f}},
        };

        auto cone_grad = [](gp::Vec3 p, gp::Vec3 a, gp::Vec3 b, float r1, float r2) noexcept -> gp::Vec3 {
            static constexpr float e = 2e-4f;
            const float gx = bunny_sdf::sd_round_cone({p.x + e, p.y, p.z}, a, b, r1, r2)
                           - bunny_sdf::sd_round_cone({p.x - e, p.y, p.z}, a, b, r1, r2);
            const float gy = bunny_sdf::sd_round_cone({p.x, p.y + e, p.z}, a, b, r1, r2)
                           - bunny_sdf::sd_round_cone({p.x, p.y - e, p.z}, a, b, r1, r2);
            const float gz = bunny_sdf::sd_round_cone({p.x, p.y, p.z + e}, a, b, r1, r2)
                           - bunny_sdf::sd_round_cone({p.x, p.y, p.z - e}, a, b, r1, r2);
            return gp::normalize_safe({gx, gy, gz}, {0.0f, 0.0f, 1.0f});
        };

        for (const auto& tc : cases) {
            const gp::Vec3 axis = tc.b - tc.a;
            const float axis_len = gp::length(axis);
            const gp::Vec3 axis_dir = axis * (1.0f / axis_len);
            // Construct an orthonormal radial direction perpendicular to the cone axis
            gp::Vec3 rad = tc.radial_dir - axis_dir * gp::dot(tc.radial_dir, axis_dir);
            rad = gp::normalize_safe(rad, {1.0f, 0.0f, 0.0f});

            // Sweep closely along the outer lateral surface across BOTH end-cap planes (t in [-0.35, 1.35])
            constexpr int kSteps = 220;
            gp::Vec3 prev_p{};
            float prev_d = 0.0f;
            gp::Vec3 prev_n{};
            for (int i = 0; i <= kSteps; ++i) {
                const float t = -0.35f + 1.70f * (static_cast<float>(i) / static_cast<float>(kSteps));
                const float r_off = std::fmax(tc.r1, tc.r2) + 0.015f;
                const gp::Vec3 p = tc.a + axis * t + rad * r_off;
                const float d = bunny_sdf::sd_round_cone(p, tc.a, tc.b, tc.r1, tc.r2);
                const gp::Vec3 n = cone_grad(p, tc.a, tc.b, tc.r1, tc.r2);
                CHECK(std::isfinite(d));
                CHECK(std::isfinite(n.x));
                CHECK(std::isfinite(n.y));
                CHECK(std::isfinite(n.z));
                if (i > 0) {
                    const float step_len = gp::length(p - prev_p);
                    // True SDF must be 1-Lipschitz (ZERO discontinuous cliffs!)
                    CHECK(std::fabs(d - prev_d) <= step_len * 1.05f + 1e-4f);
                    // Smooth C1 normal evolution across cone-to-cap transition
                    CHECK(gp::dot(prev_n, n) > 0.995f);
                }
                prev_p = p;
                prev_d = d;
                prev_n = n;
            }
        }

        // Degenerate enclosed sphere guard (a2 <= 0): smaller sphere completely inside larger sphere
        const float d_enc = bunny_sdf::sd_round_cone({0.0f, 0.0f, 0.20f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.02f, 0.0f}, 0.02f, 0.10f);
        CHECK(std::isfinite(d_enc));
        CHECK(d_enc == doctest::Approx(gp::length(gp::Vec3{0.0f, -0.02f, 0.20f}) - 0.10f).epsilon(1e-4f));
    }

    // 2. Front-Chest Vertical Surface Normal Continuity on full torso+bust SDF across y in [1.18, 1.35]
    //    (Zero horizontal dashed normal cliff across both breasts at y ~ 1.237 m or upper chest y ~ 1.333 m!)
    {
        const bunny_sdf::CharacterGeomParams dg{};
        CHECK(dg.lobe_rx == doctest::Approx(0.083f));

        auto torso_grad = [&](gp::Vec3 p) noexcept -> gp::Vec3 {
            static constexpr float e = 4e-4f;
            const float gx = bunny_sdf::evaluate_torso_shell_sdf({p.x + e, p.y, p.z}, dg)
                           - bunny_sdf::evaluate_torso_shell_sdf({p.x - e, p.y, p.z}, dg);
            const float gy = bunny_sdf::evaluate_torso_shell_sdf({p.x, p.y + e, p.z}, dg)
                           - bunny_sdf::evaluate_torso_shell_sdf({p.x, p.y - e, p.z}, dg);
            const float gz = bunny_sdf::evaluate_torso_shell_sdf({p.x, p.y, p.z + e}, dg)
                           - bunny_sdf::evaluate_torso_shell_sdf({p.x, p.y, p.z - e}, dg);
            return gp::normalize_safe({gx, gy, gz}, {0.0f, 0.0f, 1.0f});
        };

        for (float side : {-1.0f, 1.0f}) {
            const float x_probe = bunny_sdf::spine_x(1.24f) + side * 0.068f;
            gp::Vec3 prev_n{};
            float min_dot = 1.0f;
            constexpr int kYSteps = 170; // 1.0 mm vertical steps over [1.18, 1.35]
            for (int i = 0; i <= kYSteps; ++i) {
                const float y = 1.18f + 0.17f * (static_cast<float>(i) / static_cast<float>(kYSteps));
                const float cz = bunny_sdf::spine_z(y);
                float z_lo = cz + 0.02f;
                float z_hi = cz + 0.25f;
                for (int it = 0; it < 22; ++it) {
                    const float zm = 0.5f * (z_lo + z_hi);
                    if (bunny_sdf::evaluate_torso_shell_sdf({x_probe, y, zm}, dg) <= 0.0f) z_lo = zm;
                    else z_hi = zm;
                }
                const float z_surf = 0.5f * (z_lo + z_hi);
                const gp::Vec3 n = torso_grad({x_probe, y, z_surf});
                if (i > 0) {
                    const float d_n = gp::dot(prev_n, n);
                    min_dot = std::fmin(min_dot, d_n);
                    CHECK(d_n > 0.99f);
                }
                prev_n = n;
            }
            CHECK(min_dot > 0.99f);
        }
    }

    // 3. Central Zero-Cost CharacterRegistry Verification
    {
        const auto specs = CharacterRegistry::all();
        REQUIRE(specs.size() >= 5u);
        CHECK(CharacterRegistry::count() == specs.size());
        CHECK(CharacterRegistry::find("nonexistent_character_xyz") == nullptr);

        const auto roster_json = CharacterRegistry::to_roster_json();
        const auto parsed = nlohmann::json::parse(roster_json, nullptr, false);
        REQUIRE(!parsed.is_discarded());
        REQUIRE(parsed.is_array());
        REQUIRE(parsed.size() == specs.size());

        for (std::size_t idx = 0; idx < specs.size(); ++idx) {
            const auto& spec = specs[idx];
            CHECK(!spec.id.empty());
            CHECK(!spec.display_name.empty());
            CHECK(!spec.category.empty());
            CHECK(!spec.theme_tag.empty());
            CHECK(spec.build_mesh != nullptr);
            CHECK(spec.default_geom.lobe_rx == doctest::Approx(0.083f));
            CHECK(CharacterRegistry::find(spec.id) == &spec);

            // JSON metadata matches C++ spec 1:1
            CHECK(parsed[idx]["id"].get<std::string>() == std::string(spec.id));
            CHECK(parsed[idx]["category"].get<std::string>() == std::string(spec.category));
            CHECK(parsed[idx]["theme_tag"].get<std::string>() == std::string(spec.theme_tag));
            CHECK(parsed[idx]["source_kind"].get<std::string>() == std::string(character_mesh_source_name(spec.source_kind)));
            CHECK(parsed[idx]["supports_geom_sliders"].get<bool>() == spec.supports_geom_sliders);

            // Standalone build_mesh produces valid non-empty flat POD MeshData with ZERO NaN vertices/normals
            const MeshData md = CharacterRegistry::build_mesh(spec);
            REQUIRE(!md.vertices.empty());
            REQUIRE(!md.indices.empty());
            CHECK((md.indices.size() % 3u) == 0u);
            for (const auto& v : md.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
                CHECK(std::isfinite(v.normal.x));
                CHECK(std::isfinite(v.normal.y));
                CHECK(std::isfinite(v.normal.z));
                const float nl = gp::length(v.normal);
                CHECK(nl >= 0.95f);
                CHECK(nl <= 1.05f);
            }
            for (uint32_t vi : md.indices) {
                CHECK(vi < md.vertices.size());
            }
        }
    }
}

TEST_CASE("v0.1.14.5 New Showcase Character: Linglong Azure Tassel (character_registry.hpp extension)") {
    using namespace gp::app;

    // 1. Registered by id/alias and enumerated in the dynamic roster JSON
    const CharacterSpec* spec = CharacterRegistry::find("linglong_azure");
    REQUIRE(spec != nullptr);
    CHECK(CharacterRegistry::find("Linglong") == spec);
    CHECK(CharacterRegistry::find("5") == spec);
    CHECK(std::string(spec->category) == "Showcase");
    CHECK(spec->source_kind == CharacterMeshSource::Procedural);
    CHECK(spec->render_path == CharacterRenderPath::StylizedAnimeNPR);
    CHECK(spec->supports_npr_shader);
    CHECK(!spec->supports_geom_sliders);

    const auto parsed = nlohmann::json::parse(CharacterRegistry::to_roster_json(), nullptr, false);
    REQUIRE(!parsed.is_discarded());
    bool found_in_json = false;
    for (const auto& entry : parsed) {
        if (entry.value("id", std::string{}) == "linglong_azure") {
            found_in_json = true;
            CHECK(entry.value("category", std::string{}) == "Showcase");
            CHECK(entry.value("theme_tag", std::string{}) == "showcase");
            CHECK(entry.value("source_kind", std::string{}) == "procedural");
        }
    }
    CHECK(found_in_json);

    // 2. Builder emits a non-empty, finite, unit-normal flat POD MeshData grounded at y ~ 0
    const MeshData md = CharacterRegistry::build_mesh(*spec);
    REQUIRE(md.vertices.size() > 20000u);
    REQUIRE(md.indices.size() > 60000u);
    CHECK((md.indices.size() % 3u) == 0u);

    float y_min = 1e9f, y_max = -1e9f, z_min = 1e9f, z_max = -1e9f;
    uint32_t face_v = 0u, hair_v = 0u, outfit_v = 0u, skin_v = 0u, acc_v = 0u;
    uint32_t satin_v = 0u, tulle_v = 0u, patent_v = 0u;
    for (const auto& v : md.vertices) {
        CHECK(std::isfinite(v.pos.x));
        CHECK(std::isfinite(v.pos.y));
        CHECK(std::isfinite(v.pos.z));
        CHECK(std::isfinite(v.normal.x));
        CHECK(std::isfinite(v.normal.y));
        CHECK(std::isfinite(v.normal.z));
        const float nl = gp::length(v.normal);
        CHECK(nl >= 0.95f);
        CHECK(nl <= 1.05f);
        y_min = std::fmin(y_min, v.pos.y);
        y_max = std::fmax(y_max, v.pos.y);
        z_min = std::fmin(z_min, v.pos.z);
        z_max = std::fmax(z_max, v.pos.z);
        if (v.uv.x < -0.5f) ++face_v;
        else if (v.uv.x > 4.5f) { ++tulle_v; ++outfit_v; }
        else if (v.uv.x > 3.5f) { ++satin_v; ++outfit_v; }
        else if (v.uv.x > 2.5f) { ++patent_v; ++outfit_v; }
        else if (v.uv.x > 1.5f) ++hair_v;
        else if (v.uv.x > 0.5f) ++skin_v;
        else ++acc_v;
    }
    for (uint32_t vi : md.indices) {
        CHECK(vi < md.vertices.size());
    }

    // Grounded cleanly on the studio floor (no invented height band — proportions come from the art reference)
    CHECK(y_min >= -0.01f);
    CHECK(y_min <= 0.02f);
    CHECK(y_max > 1.20f);
    CHECK((y_max - y_min) > 1.20f);
    // Faces +Z (bust / face sit clearly in front of the back)
    CHECK(z_max > 0.15f);
    CHECK(z_min < -0.10f);

    // Every material channel carries real geometry: face texture, skin, hair bob, satin & sheer cloth, accessories
    CHECK(face_v > 500u);
    CHECK(skin_v > 5000u);
    CHECK(hair_v > 2000u);
    CHECK(outfit_v > 20000u);
    CHECK(acc_v > 5000u);
    // Satin/brocade (3.5..4.5] and sheer tulle (>4.5) must carry real geometry; the
    // bunny patent-leather channel (2.5..3.5] must stay untouched by this character.
    CHECK(satin_v > 8000u);
    CHECK(tulle_v > 8000u);
    CHECK(patent_v == 0u);

    // 3. Studio controller can switch to the new entry headlessly without touching defaults
    CharacterStudioController ctrl;
    ctrl.select_character("linglong_azure", nullptr);
    CHECK(std::string(ctrl.active_entry().id) == "linglong_azure");
    CHECK(ctrl.vertex_count() == md.vertices.size());
    CHECK(ctrl.triangle_count() == md.indices.size() / 3u);
    CHECK(ctrl.geom_params() == bunny_sdf::CharacterGeomParams{});
    ctrl.select_character("anime_straight_drop", nullptr);
    CHECK(std::string(ctrl.active_entry().id) == "anime_straight_drop");
}


TEST_CASE("v0.1.14.6 New Showcase Character: Suyue Sapphire Filigree (character_registry.hpp extension)") {
    using namespace gp::app;

    // 1. Registered by id / alias, own face slot, existing entries untouched
    const CharacterSpec* spec = CharacterRegistry::find("suyue_sapphire");
    REQUIRE(spec != nullptr);
    CHECK(CharacterRegistry::find("Suyue") == spec);
    CHECK(CharacterRegistry::find("SapphireFiligree") == spec);
    CHECK(CharacterRegistry::find("6") == spec);
    CHECK(std::string(spec->category) == "Showcase");
    CHECK(std::string(spec->theme_tag) == "showcase");
    CHECK(spec->source_kind == CharacterMeshSource::Procedural);
    CHECK(spec->render_path == CharacterRenderPath::StylizedAnimeNPR);
    CHECK(spec->face_variant == 2u);
    CHECK(spec->supports_npr_shader);
    CHECK(!spec->supports_geom_sliders);
    CHECK(!spec->supports_ear_face);
    CHECK(CharacterRegistry::find("linglong_azure") != nullptr);
    CHECK(CharacterRegistry::find("anime_straight_drop") != nullptr);
    CHECK(CharacterRegistry::find("anime_high_scoop") != nullptr);

    const auto parsed = nlohmann::json::parse(CharacterRegistry::to_roster_json(), nullptr, false);
    REQUIRE(!parsed.is_discarded());
    bool found_in_json = false;
    for (const auto& entry : parsed) {
        if (entry.value("id", std::string{}) == "suyue_sapphire") {
            found_in_json = true;
            CHECK(entry.value("category", std::string{}) == "Showcase");
            CHECK(entry.value("theme_tag", std::string{}) == "showcase");
            CHECK(entry.value("source_kind", std::string{}) == "procedural");
        }
    }
    CHECK(found_in_json);

    // 2. Builder emits a non-empty, finite, unit-normal flat POD MeshData grounded at y ~ 0
    const MeshData md = CharacterRegistry::build_mesh(*spec);
    REQUIRE(md.vertices.size() > 20000u);
    REQUIRE(md.indices.size() > 60000u);
    CHECK((md.indices.size() % 3u) == 0u);

    float y_min = 1e9f, y_max = -1e9f, z_min = 1e9f, z_max = -1e9f;
    uint32_t face_v = 0u, hair_v = 0u, skin_v = 0u, satin_v = 0u, tulle_v = 0u, patent_v = 0u, acc_v = 0u;
    uint32_t tray_region_v = 0u, hanging_arm_v = 0u;
    for (const auto& v : md.vertices) {
        CHECK(std::isfinite(v.pos.x));
        CHECK(std::isfinite(v.pos.y));
        CHECK(std::isfinite(v.pos.z));
        CHECK(std::isfinite(v.normal.x));
        CHECK(std::isfinite(v.normal.y));
        CHECK(std::isfinite(v.normal.z));
        CHECK(std::isfinite(v.uv.x));
        CHECK(std::isfinite(v.uv.y));
        const float nl = gp::length(v.normal);
        CHECK(nl >= 0.95f);
        CHECK(nl <= 1.05f);
        y_min = std::fmin(y_min, v.pos.y);
        y_max = std::fmax(y_max, v.pos.y);
        z_min = std::fmin(z_min, v.pos.z);
        z_max = std::fmax(z_max, v.pos.z);
        if (v.uv.x < -0.5f) ++face_v;
        else if (v.uv.x > 4.5f) ++tulle_v;
        else if (v.uv.x > 3.5f) ++satin_v;
        else if (v.uv.x > 2.5f) ++patent_v;
        else if (v.uv.x > 1.5f) ++hair_v;
        else if (v.uv.x > 0.5f) ++skin_v;
        else ++acc_v;
        // The shared bunny pose (bent tray arm + serving tray at z ~ 0.24) must be fully removed
        if (v.pos.y > 1.255f && v.pos.y < 1.315f && v.pos.z > 0.190f && v.pos.x > 0.050f) ++tray_region_v;
        // Own arms hang at both sides down to the wrists
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 1.00f && v.pos.y > 0.90f &&
            std::fabs(v.pos.x) > 0.17f) ++hanging_arm_v;
    }
    for (uint32_t vi : md.indices) {
        CHECK(vi < md.vertices.size());
    }

    // Grounded cleanly on the studio floor (no invented height band: proportions come from the art reference)
    CHECK(y_min >= -0.01f);
    CHECK(y_min <= 0.02f);
    CHECK(y_max > 1.20f);
    CHECK((y_max - y_min) > 1.20f);
    // Faces +Z
    CHECK(z_max > 0.15f);
    CHECK(z_min < -0.10f);

    // Every material channel carries real geometry
    CHECK(face_v > 500u);
    CHECK(skin_v > 5000u);
    CHECK(hair_v > 1000u);
    CHECK(satin_v > 8000u);
    CHECK(tulle_v > 4000u);
    CHECK(acc_v > 5000u);
    // The bunny patent-leather bodysuit channel stays untouched by this character
    CHECK(patent_v == 0u);
    // Bunny tray arm / tray geometry is gone, own hanging arms are present
    CHECK(tray_region_v == 0u);
    CHECK(hanging_arm_v > 100u);

    // 3. Studio controller switches to the new entry headlessly without touching defaults
    CharacterStudioController ctrl;
    ctrl.select_character("suyue_sapphire", nullptr);
    CHECK(std::string(ctrl.active_entry().id) == "suyue_sapphire");
    CHECK(ctrl.vertex_count() == md.vertices.size());
    CHECK(ctrl.triangle_count() == md.indices.size() / 3u);
    CHECK(ctrl.geom_params() == bunny_sdf::CharacterGeomParams{});
    ctrl.select_character("linglong_azure", nullptr);
    CHECK(std::string(ctrl.active_entry().id) == "linglong_azure");
    ctrl.select_character("anime_straight_drop", nullptr);
    CHECK(std::string(ctrl.active_entry().id) == "anime_straight_drop");
}

TEST_CASE("v0.1.15.0 Mega Comic-Con Exhibition Theme, Spatial Grid, 8 Chunks, Signage Atlas & 5 Original Cosers") {
    using namespace gp::app;

    // 1. Config loads comic_con_v1 cleanly alongside existing 3 themes
    const auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();
    const gp::RestroomTheme* cc_theme = cfg.find_theme("comic_con_v1");
    REQUIRE(cc_theme != nullptr);
    CHECK(gp::exterior_venue_for_theme(cc_theme->id) == gp::ExteriorVenueKind::ComicCon);

    // 2. Mega Comic-Con ExteriorVenueSpec: 84m x 82m hall, spatial grid O(1) parity, 8 CoserSlots, 10 pickups
    const gp::ExteriorVenueSpec ev = gp::build_exterior_venue_spec("comic_con_v1");
    CHECK(ev.kind == gp::ExteriorVenueKind::ComicCon);
    CHECK(ev.ceiling_y >= 12.0f);
    CHECK(ev.obstacle_grid.built);
    CHECK(ev.coser_slot_count == 8u);
    CHECK(ev.pickup_count == 10u);

    // Doorway arrival corridor (|x| <= 1.1, z in [0.45, 2.4]) MUST remain 100% unobstructed
    for (float lx = -1.1f; lx <= 1.1f; lx += 0.55f) {
        for (float lz = 0.45f; lz <= 2.40f; lz += 0.55f) {
            CHECK(ev.is_local_walkable(lx, lz));
        }
    }
    // Verify spatial grid agrees 100% with linear obstacle scan across the entire 84m x 82m hall
    gp::ExteriorVenueSpec ev_nogrid = ev;
    ev_nogrid.obstacle_grid.built = false;
    for (float lx = -41.0f; lx <= 41.0f; lx += 3.5f) {
        for (float lz = 1.0f; lz <= 81.0f; lz += 3.5f) {
            CHECK(ev.is_local_walkable(lx, lz) == ev_nogrid.is_local_walkable(lx, lz));
        }
    }

    // Verify all 9 world restroom topologies connect seamlessly through the open doorway into Comic-Con
    gp::Pcg32 fp_rng(2026u, 15u);
    for (uint8_t fp_i = 0; fp_i < static_cast<uint8_t>(gp::FloorPlanKind::Count); ++fp_i) {
        const gp::FloorPlanSpec fp = gp::build_floor_plan_spec(
            static_cast<gp::FloorPlanKind>(fp_i), fp_rng, 3u);
        const gp::Vec3 w_inside  = fp.door_pose.to_world({0.0f, 1.62f, -0.35f});
        const gp::Vec3 w_outside = fp.door_pose.to_world({0.0f, 1.62f,  1.20f});
        CHECK(ev.is_world_walkable(fp, true, w_outside.x, w_outside.z));
        // Closed door blocks crossing into Comic-Con!
        const gp::Vec3 blocked = ev.resolve_combined_walk(fp, false, w_inside, w_outside);
        CHECK(fp.door_pose.to_local(blocked).z <= 0.05f);
        // Open door allows seamless crossing into Comic-Con!
        const gp::Vec3 crossed = ev.resolve_combined_walk(fp, true, w_inside, w_outside);
        CHECK(fp.door_pose.to_local(crossed).z > 0.50f);
    }

    // 3. Every CoserSlot references a valid CharacterRegistry entry + GameSession interactive chat & [Space] reply
    for (uint8_t ci = 0; ci < ev.coser_slot_count; ++ci) {
        const auto& cs = ev.coser_slots[ci];
        const CharacterSpec* spec = CharacterRegistry::find(cs.character_id);
        REQUIRE(spec != nullptr);
    }
    gp::GameSession sess{};
    gp::SaveData sv{};
    sv.settings.equipped_theme_id = "comic_con_v1";
    sess.init(cfg, sv);
    REQUIRE(sess.snapshot().exterior_venue_kind == gp::ExteriorVenueKind::ComicCon);
    REQUIRE(sess.snapshot().coser_count == 8u);
    const int32_t coins0 = sess.save_data().dignity_coins;
    // Talk to Slot 3 (Big Bro Sakura at Maid-Cafe): claims complimentary Moe Special wild drink & opens reply!
    CHECK(sess.interact_comic_con_coser(3u));
    CHECK(sess.snapshot().coser_reply_active);
    CHECK(sess.snapshot().coser_drink_claimed[3]);
    CHECK(sess.snapshot().ext_wild_drinks_count == 1u);
    CHECK(sess.reply_to_comic_con_coser());
    CHECK(!sess.snapshot().coser_reply_active);
    CHECK(sess.save_data().dignity_coins == coins0 + 10);

    // 4. All 8 modular Comic-Con GPU chunks: finite vertices, unit normals, valid indices, tight AABBs & Frustum6
    const auto chunks = comic_con::build_all_comic_con_meshes();
    std::size_t total_verts = 0u, total_tris = 0u;
    for (std::size_t ci = 0; ci < comic_con::kChunkCount; ++ci) {
        const auto& ch = chunks.chunks[ci];
        REQUIRE(!ch.mesh.vertices.empty());
        REQUIRE(!ch.mesh.indices.empty());
        CHECK((ch.mesh.indices.size() % 3u) == 0u);
        CHECK(ch.local_aabb.valid());
        total_verts += ch.mesh.vertices.size();
        total_tris += ch.mesh.indices.size() / 3u;
        for (const auto& v : ch.mesh.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            CHECK(std::isfinite(v.normal.x));
            CHECK(std::isfinite(v.normal.y));
            CHECK(std::isfinite(v.normal.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.95f);
            CHECK(nl <= 1.05f);
        }
        for (uint32_t vi : ch.mesh.indices) {
            CHECK(vi < ch.mesh.vertices.size());
        }
    }
    CHECK(total_verts > 8000u);
    CHECK(total_tris > 4000u);
    // Frustum6 sanity check: box in front passes, box behind fails
    const gp::Mat4 vp = gp::Mat4::perspective(66.0f * gp::kDegToRad, 16.0f / 9.0f, 0.06f, 185.0f) *
                        gp::Mat4::look_at({0.0f, 1.62f, 10.0f}, {0.0f, 1.62f, 20.0f}, {0.0f, 1.0f, 0.0f});
    const auto frustum = comic_con::Frustum6::extract(vp);
    CHECK(frustum.intersects_aabb({{-5.0f, 0.0f, 20.0f}, {5.0f, 5.0f, 30.0f}}));
    CHECK(!frustum.intersects_aabb({{-5.0f, 0.0f, -30.0f}, {5.0f, 5.0f, -10.0f}}));

    // 5. 1024x1024 Procedural Comic-Con Signage & Stage LED Atlas
    const auto atlas = comic_con::generate_comic_con_atlas(std::string(GP_ASSETS_DIR) + "/fonts/gp_ui_subset.ttf");
    CHECK(atlas.width == 1024u);
    CHECK(atlas.height == 1024u);
    CHECK(atlas.pixels.size() == 1024u * 1024u * 4u);

    // 6. All 5 new original Comic-Con Cosers in CharacterRegistry build valid grounded meshes
    const char* new_cosers[5] = {
        "coser_maid_crossdresser", "coser_magical_uncle", "coser_cyber_swordsman",
        "coser_sailor_bro", "coser_neko_idol"
    };
    const MeshData shared_base = bunny_sdf::bake_body_surface_nets();
    for (const char* cid : new_cosers) {
        const CharacterSpec* spec = CharacterRegistry::find(cid);
        REQUIRE(spec != nullptr);
        CHECK(std::string(spec->category) == "ComicCon");
        CharacterBuildContext ctx{};
        ctx.holding_drink = true;
        ctx.cached_sdf_base = &shared_base;
        const MeshData md = CharacterRegistry::build_mesh(*spec, ctx);
        REQUIRE(!md.vertices.empty());
        REQUIRE(!md.indices.empty());
        float ymin = 1e9f, ymax = -1e9f;
        for (const auto& v : md.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.95f);
            CHECK(nl <= 1.05f);
            ymin = std::fmin(ymin, v.pos.y);
            ymax = std::fmax(ymax, v.pos.y);
        }
        CHECK(ymin >= -0.02f);
        CHECK(ymin <= 0.05f);
        CHECK(ymax >= 1.65f);
    }

    // 7. Mimi ("coser_neko_idol") rebuilt 3D strapless tube-top (1.11/1.15/1.21),
    //    body-fitted elliptical pleated skirt & sculpted 3D waist bow invariants
    {
        const CharacterSpec* mimi_spec = CharacterRegistry::find("coser_neko_idol");
        REQUIRE(mimi_spec != nullptr);
        CharacterBuildContext mctx{};
        mctx.holding_drink = true;
        mctx.cached_sdf_base = &shared_base;
        const MeshData mimi = CharacterRegistry::build_mesh(*mimi_spec, mctx);
        const std::size_t base_vc = shared_base.vertices.size();
        REQUIRE(mimi.vertices.size() > base_vc + 4000u);

        // 7a. Underlying SDF body mesh stays 100% pure porcelain skin (zero vertex-painted cloth!)
        for (std::size_t i = 0; i < base_vc; ++i) {
            CHECK(mimi.vertices[i].uv.x == doctest::Approx(1.0f));
        }

        // 7b. Dedicated 3D strapless tube-top at exact [1.11, 1.15, 1.21] with zero bleed & zero poke-through
        std::size_t tt_white_v = 0u, tt_pink_v = 0u, tt_inner_v = 0u;
        float tt_ymin = 1e9f, tt_ymax = -1e9f;
        float tt_min_sdf_outer = 1e9f;
        for (std::size_t i = base_vc; i < mimi.vertices.size(); ++i) {
            const auto& v = mimi.vertices[i];
            if (v.uv.x > 3.5f && v.uv.x <= 4.5f && v.pos.y >= 1.105f && v.pos.y <= 1.215f) {
                tt_ymin = std::fmin(tt_ymin, v.pos.y);
                tt_ymax = std::fmax(tt_ymax, v.pos.y);
                if (v.uv.y < 0.45f) {
                    ++tt_inner_v;
                } else {
                    if (v.color.y > 0.90f && v.color.z > 0.90f) ++tt_white_v;
                    if (v.color.x > 0.90f && v.color.y < 0.45f && v.color.z > 0.55f) ++tt_pink_v;
                    // Outer wall vertices (away from rolled hem tuck) must stay >= 4.5 mm clear of body SDF
                    if (v.pos.y > 1.114f && v.pos.y < 1.206f) {
                        const float d = bunny_sdf::evaluate_torso_shell_sdf(v.pos);
                        tt_min_sdf_outer = std::fmin(tt_min_sdf_outer, d);
                    }
                }
            }
        }
        CHECK(tt_ymin == doctest::Approx(1.110f).epsilon(0.002));
        CHECK(tt_ymax == doctest::Approx(1.210f).epsilon(0.002));
        CHECK(tt_white_v > 400u);
        CHECK(tt_pink_v > 500u);
        CHECK(tt_inner_v > 800u);
        CHECK(tt_min_sdf_outer >= 0.0045f);

        // Verify zero white-to-pink color bleed across any single tube-top outer triangle
        std::size_t bleed_tris = 0u;
        for (std::size_t k = 0; k + 2u < mimi.indices.size(); k += 3u) {
            const uint32_t i0 = mimi.indices[k], i1 = mimi.indices[k + 1u], i2 = mimi.indices[k + 2u];
            if (i0 < base_vc || i1 < base_vc || i2 < base_vc) continue;
            const auto& a = mimi.vertices[i0];
            const auto& b = mimi.vertices[i1];
            const auto& c = mimi.vertices[i2];
            if (a.uv.x < 3.5f || a.uv.x > 4.5f) continue;
            if (a.pos.y < 1.108f || a.pos.y > 1.212f) continue;
            auto is_w = [](const gp::Vec4& col) { return col.x > 0.90f && col.y > 0.90f && col.z > 0.90f; };
            auto is_p = [](const gp::Vec4& col) { return col.x > 0.90f && col.y < 0.45f && col.z > 0.55f; };
            const bool any_w = is_w(a.color) || is_w(b.color) || is_w(c.color);
            const bool any_p = is_p(a.color) || is_p(b.color) || is_p(c.color);
            if (any_w && any_p) ++bleed_tris;
        }
        CHECK(bleed_tris == 0u);

        // 7c. Fitted elliptical skirt waistband (snug elliptical contour, zero hip/glute clipping)
        float wb_min_x = 1e9f, wb_max_x = -1e9f, wb_min_z = 1e9f, wb_max_z = -1e9f;
        float skirt_min_sdf = 1e9f;
        std::size_t skirt_satin_v = 0u, bow_cyan_v = 0u;
        for (std::size_t i = base_vc; i < mimi.vertices.size(); ++i) {
            const auto& v = mimi.vertices[i];
            if (v.uv.x > 3.5f && v.uv.x <= 4.5f) {
                if (v.pos.y >= 1.015f && v.pos.y <= 1.044f && v.color.x > 0.90f && v.color.y < 0.45f) {
                    wb_min_x = std::fmin(wb_min_x, v.pos.x);
                    wb_max_x = std::fmax(wb_max_x, v.pos.x);
                    wb_min_z = std::fmin(wb_min_z, v.pos.z);
                    wb_max_z = std::fmax(wb_max_z, v.pos.z);
                }
                if (v.pos.y >= 0.710f && v.pos.y <= 1.048f) {
                    ++skirt_satin_v;
                    if (v.uv.y > 0.50f && v.pos.y <= 1.012f) {
                        const float d = bunny_sdf::evaluate_torso_shell_sdf(v.pos);
                        skirt_min_sdf = std::fmin(skirt_min_sdf, d);
                    }
                }
                // Sculpted cyan satin waist bow around front waist (y in [0.985, 1.075], z > 0.065)
                if (v.pos.y >= 0.985f && v.pos.y <= 1.075f && v.pos.z > 0.065f &&
                    v.color.x < 0.35f && v.color.y > 0.70f && v.color.z > 0.85f) {
                    ++bow_cyan_v;
                }
            }
        }
        const float wb_half_x = 0.5f * (wb_max_x - wb_min_x);
        const float wb_half_z = 0.5f * (wb_max_z - wb_min_z);
        CHECK(wb_half_x > wb_half_z + 0.015f); // Truly elliptical (wider in X than Z, NOT a circle!)
        CHECK(wb_half_z < 0.082f);             // Snug to ~6.2 cm waist depth (old rigid circle was 0.135 m!)
        CHECK(skirt_satin_v > 6000u);
        CHECK(skirt_min_sdf >= 0.0020f);       // Zero hip/glute/thigh penetration!
        CHECK(bow_cyan_v > 400u);              // Real sculpted 3D bow loops & knot (not 2 raw boxes!)
    }
}

TEST_CASE("v0.1.15.1 Procedural Mega-Scale Editions: 1:2 Classic-to-Mega Ratio, Determinism, Multi-Floor Stairs & Interior Mapping") {
    const gp::GameConfig cfg = gp::make_default_config();
    const char* themes[3] = {
        "retro_school_90s_v1",
        "cyber_nightclub_v1",
        "institutional_office_v1"
    };

    // 1. Verify exact ~1:2 Classic-to-Mega (1/3 Classic, 1/3 MegaA, 1/3 MegaB) across 300 seeds per theme!
    for (const char* th : themes) {
        int counts[3] = {0, 0, 0};
        for (uint64_t s = 1000ULL; s < 1300ULL; ++s) {
            const auto r = gp::generate_round(cfg, s, 1u, false, gp::kCurrentRuleVersion, th);
            const int ei = static_cast<int>(r.exterior_venue.edition);
            REQUIRE(ei >= 0);
            REQUIRE(ei <= 2);
            counts[ei]++;
        }
        for (int b = 0; b < 3; ++b) {
            CHECK(counts[b] >= 70);
            CHECK(counts[b] <= 130);
        }
        const float mega_to_classic = static_cast<float>(counts[1] + counts[2]) / static_cast<float>(counts[0]);
        CHECK(mega_to_classic >= 1.55f);
        CHECK(mega_to_classic <= 2.55f);
    }

    // 2. Verify bit-exact seed reproducibility & genuine procedural room-count / facility variation across all 6 Mega archetypes!
    for (const char* th : themes) {
        for (int ed_i = 1; ed_i <= 2; ++ed_i) {
            const auto ed = static_cast<gp::ExteriorEdition>(ed_i);
            const auto r1 = gp::generate_round(cfg, 424242ULL, 1u, false, gp::kCurrentRuleVersion, th, -1, ed_i);
            const auto r2 = gp::generate_round(cfg, 424242ULL, 1u, false, gp::kCurrentRuleVersion, th, -1, ed_i);
            CHECK(r1.exterior_venue.edition == ed);
            CHECK(r1.exterior_venue.mega_seed == r2.exterior_venue.mega_seed);
            CHECK(r1.exterior_venue.mega_rooms_per_wing == r2.exterior_venue.mega_rooms_per_wing);
            CHECK(r1.exterior_venue.room_count == r2.exterior_venue.room_count);
            for (uint8_t ri = 0u; ri < r1.exterior_venue.room_count; ++ri) {
                CHECK(r1.exterior_venue.rooms[ri].facility == r2.exterior_venue.rooms[ri].facility);
            }

            std::set<uint8_t> seen_room_counts;
            std::set<uint8_t> seen_palettes;
            std::set<int> seen_facilities;
            for (uint64_t s = 100ULL; s < 140ULL; ++s) {
                const auto rx = gp::generate_round(cfg, s, 1u, false, gp::kCurrentRuleVersion, th, -1, ed_i);
                seen_room_counts.insert(rx.exterior_venue.mega_rooms_per_wing);
                seen_palettes.insert(rx.exterior_venue.mega_accent_palette);
                for (uint8_t ri = 0u; ri < rx.exterior_venue.room_count; ++ri) {
                    seen_facilities.insert(static_cast<int>(rx.exterior_venue.rooms[ri].facility));
                }
            }
            CHECK(seen_room_counts.size() == 3u); // Genuinely varies 3, 4, and 5 rooms per wing!
            CHECK(seen_palettes.size() == 3u);
            CHECK(seen_facilities.size() >= 5u);
        }
    }

    // 3. Verify smooth multi-floor stair climbing, reachability & 3D mesh integrity for ALL 6 Mega archetypes!
    auto check_bundle = [&](const gp::app::mega_venues::MegaVenueBundle& bundle) {
        CHECK(bundle.chunks.size() >= 6u);
        std::size_t total_tris = 0u;
        bool has_skyline = false;
        bool has_signs = false;
        for (const auto& ch : bundle.chunks) {
            CHECK(ch.mesh.indices.size() % 3u == 0u);
            total_tris += ch.mesh.indices.size() / 3u;
            if (ch.pass == gp::app::mega_venues::MegaChunkPass::InteriorMappingSkyline) {
                has_skyline = !ch.mesh.indices.empty();
            }
            if (ch.pass == gp::app::mega_venues::MegaChunkPass::TexturedSignage) {
                has_signs = !ch.mesh.indices.empty();
            }
            if (!ch.mesh.vertices.empty()) {
                CHECK(ch.local_aabb.valid());
            }
            for (const auto& v : ch.mesh.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
                CHECK(std::isfinite(v.normal.x));
                CHECK(std::isfinite(v.normal.y));
                CHECK(std::isfinite(v.normal.z));
                CHECK(std::isfinite(v.uv.x));
                CHECK(std::isfinite(v.uv.y));
            }
        }
        CHECK(total_tris > 1500u);
        CHECK(has_skyline);
        CHECK(has_signs);
    };

    for (const char* th : themes) {
        for (int ed_i = 1; ed_i <= 2; ++ed_i) {
            const auto rnd = gp::generate_round(cfg, 88421ULL + static_cast<uint64_t>(ed_i), 1u, false,
                                                gp::kCurrentRuleVersion, th,
                                                static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals), ed_i);
            const auto& ev = rnd.exterior_venue;
            const auto& fp = rnd.floor_plan;
            CHECK(ev.is_mega_edition());
            CHECK(ev.stair_count >= 1u);
            CHECK(ev.pickup_count >= 8u);

            // Doorway arrival on rotated floor plan
            const gp::Vec3 out_w = fp.door_pose.to_world({0.0f, 1.62f, 1.25f});
            float fy = 0.0f;
            CHECK(ev.is_world_walkable_3d(fp, true, out_w.x, out_w.z, 0.0f, fy));
            CHECK(fy == doctest::Approx(0.0f));

            // Walk continuously up EVERY StairRamp from start to end and confirm smooth elevation gain!
            for (uint8_t si = 0u; si < ev.stair_count; ++si) {
                const auto& st = ev.stairs[si];
                const float xm = 0.5f * (st.min_x + st.max_x);
                const float zm = 0.5f * (st.min_z + st.max_z);
                float cur_y = st.y0;
                for (int step = 0; step <= 20; ++step) {
                    const float t = static_cast<float>(step) / 20.0f;
                    const float lx = st.along_z ? xm : (st.min_x + (st.max_x - st.min_x) * t);
                    const float lz = st.along_z ? (st.min_z + (st.max_z - st.min_z) * t) : zm;
                    float next_y = cur_y;
                    CHECK(ev.query_local_floor_y(lx, lz, cur_y, next_y));
                    cur_y = next_y;
                }
                CHECK(cur_y == doctest::Approx(st.y1).epsilon(0.08f));
            }

            // Theme-specific signature spatial checks!
            if (ev.kind == gp::ExteriorVenueKind::School90s) {
                CHECK(ev.mega_floor_count == 3u);
                float y2 = 3.80f;
                if (ev.edition == gp::ExteriorEdition::MegaB) {
                    CHECK(ev.query_local_floor_y(0.0f, 18.0f, 3.80f, y2)); // Hero 2F Glass Skybridge walkable!
                    CHECK(y2 == doctest::Approx(3.80f));
                }
                check_bundle(gp::app::mega_venues::build_mega_school_meshes(ev));
            } else if (ev.kind == gp::ExteriorVenueKind::Nightclub) {
                CHECK(ev.mega_floor_count == 2u); // Strictly low verticality (1-2 levels)!
                CHECK(ev.has_bunny_girl);
                check_bundle(gp::app::mega_venues::build_mega_nightclub_meshes(ev));
            } else {
                CHECK(ev.mega_floor_count == 4u); // 1F + 2F + 3F + 11.4m Rooftop Deck!
                float y_roof = 11.40f;
                CHECK(ev.query_local_floor_y(12.0f, 32.0f, 11.40f, y_roof));
                CHECK(y_roof == doctest::Approx(11.40f));
                check_bundle(gp::app::mega_venues::build_mega_office_meshes(ev));
            }
        }
    }

    // 4. Verify Rush back to urinal from Mega Office 11.4m Rooftop completes cleanly to Aiming!
    {
        gp::GameSession sess;
        sess.init(cfg, gp::SaveData{});
        sess.set_forced_venue_edition(1); // MegaA
        sess.select_theme("institutional_office_v1");
        sess.start_new_run(99001ULL, 1u, false, gp::kCurrentRuleVersion,
                           static_cast<int>(gp::FloorPlanKind::SideDoorRightUrinals), 1);
        CHECK(sess.snapshot().exterior_edition == gp::ExteriorEdition::MegaA);
        sess.debug_move_in_door_frame(10.0f, 30.0f, 0.0f, 0.0f, true, 11.40f);
        CHECK(sess.snapshot().player_floor_level == 4);
        CHECK(sess.snapshot().player_outside_restroom);
        CHECK(sess.trigger_approach_urinal(sess.current_round().safe_urinal_index, true));
        for (int i = 0; i < 720 && sess.snapshot().beat != gp::GameBeat::Aiming; ++i) {
            (void)sess.update(1.0f / 60.0f, gp::SemanticInputFrame{});
        }
        CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);
        CHECK(sess.snapshot().player_floor_y == doctest::Approx(0.0f));
        CHECK(!sess.snapshot().player_outside_restroom);
    }

    // 5. Verify procedural Interior Mapping 512x512 atlas & all 3 Mega signage 1024x1024 atlases + i18n keys!
    {
        const auto im = gp::app::mega_venues::generate_interior_mapping_atlas();
        CHECK(im.width == 512u);
        CHECK(im.height == 512u);
        CHECK(im.pixels.size() == 512u * 512u * 4u);

        const std::string font_path = std::string(GP_ASSETS_DIR) + "/fonts/gp_ui_subset.ttf";
        for (auto vk : {gp::ExteriorVenueKind::School90s, gp::ExteriorVenueKind::Nightclub, gp::ExteriorVenueKind::Office}) {
            const auto st = gp::app::mega_venues::generate_mega_venue_signage_atlas(vk, 0u, font_path);
            CHECK(st.width == 1024u);
            CHECK(st.height == 1024u);
            CHECK(st.pixels.size() == 1024u * 1024u * 4u);
        }

        for (const char* loc_id : {"en-US", "zh-CN", "zh-TW"}) {
            auto lr = gp::load_localization(GP_ASSETS_DIR, loc_id);
            REQUIRE(lr.has_value());
            for (const char* k : {"venue.school.classic", "venue.school.mega_a", "venue.school.mega_b",
                                  "venue.nightclub.classic", "venue.nightclub.mega_a", "venue.nightclub.mega_b",
                                  "venue.office.classic", "venue.office.mega_a", "venue.office.mega_b"}) {
                CHECK(!lr.value().get(k).empty());
                CHECK(lr.value().get(k) != k);
            }
        }
    }
}

TEST_CASE("Full-Body Proportion Params, Data-Driven Per-Character Custom Params & Kurenai Crimson Kunoichi") {
    using namespace gp::app;

    auto audit_mesh_bounds = [](const MeshData& md, float& y_min, float& y_max, float& x_span, float& z_span) {
        REQUIRE(!md.vertices.empty());
        REQUIRE(!md.indices.empty());
        CHECK((md.indices.size() % 3u) == 0u);
        y_min = 1e9f; y_max = -1e9f;
        float x_min = 1e9f, x_max = -1e9f, z_min = 1e9f, z_max = -1e9f;
        for (const auto& v : md.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            CHECK(std::isfinite(v.normal.x));
            CHECK(std::isfinite(v.normal.y));
            CHECK(std::isfinite(v.normal.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
            y_min = std::fmin(y_min, v.pos.y);
            y_max = std::fmax(y_max, v.pos.y);
            x_min = std::fmin(x_min, v.pos.x);
            x_max = std::fmax(x_max, v.pos.x);
            z_min = std::fmin(z_min, v.pos.z);
            z_max = std::fmax(z_max, v.pos.z);
        }
        for (uint32_t vi : md.indices) {
            CHECK(vi < md.vertices.size());
        }
        x_span = x_max - x_min;
        z_span = z_max - z_min;
    };

    // 1. Default BodyProportionParams reproduces exact baseline grounding & dimensions
    {
        const bunny_sdf::BodyProportionParams bp{};
        CHECK(bp.is_default());
        CHECK(bp.height_scale == doctest::Approx(1.0f));
        CHECK(bp.head_scale == doctest::Approx(1.0f));
        CHECK(bp.neck_length_scale == doctest::Approx(1.0f));
        CHECK(bp.neck_y_offset == doctest::Approx(0.0f));
        CHECK(bp.finger_length_scale == doctest::Approx(1.0f));

        const bunny_sdf::BodyRigFrame rig0 = bunny_sdf::BodyRigFrame::from(bp);
        CHECK(rig0.map_y(0.082f) == doctest::Approx(0.082f));
        CHECK(rig0.map_y(0.835f) == doctest::Approx(0.835f));
        CHECK(rig0.map_y(1.362f) == doctest::Approx(1.362f));
        CHECK(rig0.map_y(1.448f) == doctest::Approx(1.448f));
        CHECK(rig0.y_head_c == doctest::Approx(1.545f));

        // Positive neck_y_offset auto-extends neck top to prevent ANY floating head/neck gap!
        bunny_sdf::BodyProportionParams bp_lift{};
        bp_lift.neck_y_offset = 0.030f;
        const bunny_sdf::BodyRigFrame rig_lift = bunny_sdf::BodyRigFrame::from(bp_lift);
        CHECK(rig_lift.y_neck_top >= rig_lift.y_head_seat - 1e-5f);
        CHECK(rig_lift.y_head_c > rig0.y_head_c + 0.025f);
    }

    // 2. Non-default BodyProportionParams measurably alter height, width, limbs & fingers with ZERO NaNs/gaps
    {
        const CharacterSpec* bunny_spec = CharacterRegistry::find("anime_straight_drop");
        REQUIRE(bunny_spec != nullptr);
        const MeshData def_mesh = CharacterRegistry::build_mesh(*bunny_spec);
        float y0_min = 0.0f, y0_max = 0.0f, x0_span = 0.0f, z0_span = 0.0f;
        audit_mesh_bounds(def_mesh, y0_min, y0_max, x0_span, z0_span);
        CHECK(y0_min >= -0.01f);
        CHECK(y0_min <= 0.02f);

        bunny_sdf::CharacterGeomParams tall_gp{};
        tall_gp.body.height_scale = 1.15f;
        tall_gp.body.head_scale = 1.12f;
        tall_gp.body.neck_length_scale = 1.25f;
        tall_gp.body.neck_y_offset = 0.020f;
        tall_gp.body.shoulder_width_scale = 1.18f;
        tall_gp.body.torso_length_scale = 1.10f;
        tall_gp.body.waist_width_scale = 0.90f;
        tall_gp.body.hip_width_scale = 1.18f;
        tall_gp.body.upper_arm_length_scale = 1.18f;
        tall_gp.body.lower_arm_length_scale = 1.15f;
        tall_gp.body.hand_scale = 1.20f;
        tall_gp.body.finger_length_scale = 1.35f;
        tall_gp.body.thigh_length_scale = 1.15f;
        tall_gp.body.calf_length_scale = 1.12f;

        CharacterBuildContext tctx{};
        tctx.geom = &tall_gp;
        const MeshData tall_mesh = CharacterRegistry::build_mesh(*bunny_spec, tctx);
        float y1_min = 0.0f, y1_max = 0.0f, x1_span = 0.0f, z1_span = 0.0f;
        audit_mesh_bounds(tall_mesh, y1_min, y1_max, x1_span, z1_span);
        CHECK(y1_min >= -0.01f);
        CHECK(y1_min <= 0.02f);
        CHECK(y1_max > y0_max + 0.35f);
        CHECK(x1_span > x0_span + 0.06f);
        CHECK(z1_span > z0_span + 0.03f);
    }

    // 3. New Showcase Coser: Kurenai — Crimson Kunoichi (`kurenai_kunoichi`) 3D Cloth Craft & Custom Params
    {
        const CharacterSpec* kspec = CharacterRegistry::find("kurenai_kunoichi");
        REQUIRE(kspec != nullptr);
        CHECK(CharacterRegistry::find("Kurenai") == kspec);
        CHECK(std::string(kspec->category) == "ComicCon");
        CHECK(kspec->render_path == CharacterRenderPath::StylizedAnimeNPR);
        CHECK(kspec->supports_geom_sliders);
        CHECK(kspec->supports_npr_shader);
        CHECK(kspec->custom_params.size() == 15u);
        CHECK(kspec->default_geom.body.spine_sway_x == doctest::Approx(0.0f));
        CHECK(kspec->default_geom.body.spine_sway_z == doctest::Approx(0.0f));

        const MeshData kdef = CharacterRegistry::build_mesh(*kspec);
        float ymin = 0.0f, ymax = 0.0f, xspan = 0.0f, zspan = 0.0f;
        audit_mesh_bounds(kdef, ymin, ymax, xspan, zspan);
        CHECK(ymin >= -0.01f);
        CHECK(ymin <= 0.02f);
        CHECK(ymax > 1.62f);

        uint32_t face_v = 0u, hair_v = 0u, satin_v = 0u, skin_v = 0u;
        for (const auto& v : kdef.vertices) {
            if (v.uv.x < -0.5f) ++face_v;
            else if (v.uv.x > 3.5f && v.uv.x <= 4.5f) ++satin_v;
            else if (v.uv.x > 1.5f && v.uv.x <= 2.5f) ++hair_v;
            else if (v.uv.x > 0.5f && v.uv.x <= 1.5f) ++skin_v;
        }
        CHECK(face_v > 500u);
        CHECK(hair_v > 1200u);
        CHECK(satin_v > 10000u); // Real 3D double-sided kimono bodice + lapels + obi + panels + back bow!
        CHECK(skin_v > 4000u);

        // Verify 100% outward CCW winding on Kurenai
        uint32_t flipped = 0u;
        for (std::size_t k = 0; k + 2u < kdef.indices.size(); k += 3u) {
            const auto& v0 = kdef.vertices[kdef.indices[k + 0u]];
            const auto& v1 = kdef.vertices[kdef.indices[k + 1u]];
            const auto& v2 = kdef.vertices[kdef.indices[k + 2u]];
            const gp::Vec3 fn = gp::cross(v1.pos - v0.pos, v2.pos - v0.pos);
            if (gp::length_sq(fn) < 1e-12f) continue;
            if (gp::dot(fn, v0.normal + v1.normal + v2.normal) < -1e-7f) ++flipped;
        }
        CHECK(flipped == 0u);

        // Verify fan_scale = 0.0f cleanly hides the folding fan (measurably fewer vertices!)
        const std::array<CharacterCustomParamValue, 3> no_fan_params{{
            {"fan_scale", 0.0f},
            {"kimono_hem_length", 0.390f},
            {"back_bow_scale", 1.50f},
        }};
        CharacterBuildContext nf_ctx{};
        nf_ctx.custom_params = no_fan_params;
        const MeshData k_nofan = CharacterRegistry::build_mesh(*kspec, nf_ctx);
        float y2min = 0.0f, y2max = 0.0f, x2s = 0.0f, z2s = 0.0f;
        audit_mesh_bounds(k_nofan, y2min, y2max, x2s, z2s);
        CHECK(k_nofan.vertices.size() < kdef.vertices.size() - 400u);
    }

    // 4. Data-Driven Custom Parameters + Body Proportions JSON Round-Trip via CharacterStudioController
    {
        CharacterStudioController ctrl;
        ctrl.rebuild_headless(true);

        // Roster JSON exposes data-driven custom_params schemas cleanly
        const auto roster = nlohmann::json::parse(ctrl.roster_json(), nullptr, false);
        REQUIRE(!roster.is_discarded());
        REQUIRE(roster.size() == 16u);
        bool saw_mimi_schema = false, saw_kurenai_schema = false, saw_bunny_schema = false;
        for (const auto& entry : roster) {
            const std::string id = entry.value("id", std::string{});
            if (id == "anime_straight_drop") {
                saw_bunny_schema = entry["custom_params"].is_array() && entry["custom_params"].size() == 4u;
            } else if (id == "coser_neko_idol") {
                saw_mimi_schema = entry["custom_params"].is_array() && entry["custom_params"].size() == 8u;
            } else if (id == "kurenai_kunoichi") {
                saw_kurenai_schema = entry["custom_params"].is_array() && entry["custom_params"].size() == 15u;
            }
        }
        CHECK(saw_bunny_schema);
        CHECK(saw_mimi_schema);
        CHECK(saw_kurenai_schema);

        // Switch to Kurenai, set both body proportions and custom outfit params via JSON, verify round-trip
        ctrl.select_character("kurenai_kunoichi", nullptr);
        const uint32_t kv0 = ctrl.vertex_count();
        ctrl.set_geom_params_json(R"({"height_scale": 1.12, "shoulder_width_scale": 1.14, "finger_length_scale": 1.25})", nullptr);
        ctrl.set_custom_params_json(R"({"front_hem_length": 0.36, "back_hem_length": 0.42, "back_bow_scale": 1.45, "fan_scale": 0.0})", nullptr);

        const auto st_k = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st_k.is_discarded());
        CHECK(st_k["geom"]["height_scale"].get<float>() == doctest::Approx(1.12f));
        CHECK(st_k["geom"]["shoulder_width_scale"].get<float>() == doctest::Approx(1.14f));
        CHECK(st_k["geom"]["finger_length_scale"].get<float>() == doctest::Approx(1.25f));
        CHECK(st_k["custom_schema"].size() == 15u);
        CHECK(st_k["custom"]["front_hem_length"].get<float>() == doctest::Approx(0.36f));
        CHECK(st_k["custom"]["back_hem_length"].get<float>() == doctest::Approx(0.42f));
        CHECK(st_k["custom"]["back_bow_scale"].get<float>() == doctest::Approx(1.45f));
        CHECK(st_k["custom"]["fan_scale"].get<float>() == doctest::Approx(0.0f));
        CHECK(ctrl.vertex_count() < kv0 - 400u); // Fan removed!

        // Switch to Mimi and verify Mimi's own independent custom schema & live rebuild
        ctrl.select_character("coser_neko_idol", nullptr);
        ctrl.set_custom_params_json(R"({"tube_top_y": 1.245, "skirt_length": 0.310, "bow_scale": 1.35})", nullptr);
        const auto st_m = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st_m.is_discarded());
        CHECK(st_m["custom_schema"].size() == 8u);
        CHECK(st_m["custom"]["tube_top_y"].get<float>() == doctest::Approx(1.245f));
        CHECK(st_m["custom"]["skirt_length"].get<float>() == doctest::Approx(0.310f));
        CHECK(st_m["custom"]["bow_scale"].get<float>() == doctest::Approx(1.35f));

        // Reset restores Mimi's custom defaults & universal body proportion defaults cleanly
        ctrl.reset_defaults(nullptr);
        const auto st_m_reset = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st_m_reset.is_discarded());
        CHECK(st_m_reset["geom"]["height_scale"].get<float>() == doctest::Approx(1.0f));
        CHECK(st_m_reset["custom"]["tube_top_y"].get<float>() == doctest::Approx(1.210f));
        CHECK(st_m_reset["custom"]["bow_scale"].get<float>() == doctest::Approx(1.0f));
    }
}

TEST_CASE("Spacebar Rush Removal, Parameterized Spine Sway, Humanoid Pose Rig, Kurenai Extreme Params & Mega Stairwell Fixes") {
    // 1. Spacebar (`pulse_pressed`) must NOT trigger Rush in Lobby or accelerate Approach; `rush_pressed` (R) still works!
    {
        gp::GameConfig cfg = gp::make_default_config();
        gp::PortalStubAdService ads(cfg.ads, false);
        gp::GameSession session;
        session.init(cfg, gp::SaveData{}, &ads);
        REQUIRE(session.snapshot().beat == gp::GameBeat::Lobby);

        gp::SemanticInputFrame in_space{};
        in_space.pulse_pressed = true;
        (void)session.update(1.0f / 60.0f, in_space);
        CHECK(session.snapshot().beat == gp::GameBeat::Lobby);
        CHECK(!session.snapshot().approach_rushing);

        // Starting normal walk approach and pressing Space must NOT set approach_rushing
        session.trigger_approach_urinal(session.current_round().safe_urinal_index, false);
        CHECK(session.snapshot().beat == gp::GameBeat::Approach);
        CHECK(!session.snapshot().approach_rushing);
        (void)session.update(1.0f / 60.0f, in_space);
        CHECK(!session.snapshot().approach_rushing);

        // Explicit rush_pressed (R key) DOES accelerate Approach
        gp::SemanticInputFrame in_rush{};
        in_rush.rush_pressed = true;
        (void)session.update(1.0f / 60.0f, in_rush);
        CHECK(session.snapshot().approach_rushing);
    }

    // 2. Parameterized spine_sway_x / spine_sway_z C++ exactness & Humanoid Pose Rig deformation!
    {
        using namespace gp::app;
        // 0.0 -> perfectly straight centerline; 1.0 -> exact legacy contrapposto curve
        for (float y : {0.85f, 1.04f, 1.24f, 1.44f}) {
            CHECK(bunny_sdf::spine_x(y, 0.0f) == doctest::Approx(0.0f));
            CHECK(bunny_sdf::spine_z(y, 0.0f) == doctest::Approx(0.0f));
            CHECK(bunny_sdf::spine_x(y, 1.0f) == doctest::Approx(bunny_sdf::spine_x(y)));
            CHECK(bunny_sdf::spine_z(y, 1.0f) == doctest::Approx(bunny_sdf::spine_z(y)));
            CHECK(bunny_sdf::spine_x(y, -1.0f) == doctest::Approx(-bunny_sdf::spine_x(y, 1.0f)));
        }

        // Real-time Pose Rig on CharacterStudioController: zero SDF rebake on pose tweaks + finite unit normals!
        CharacterStudioController ctrl;
        ctrl.rebuild_headless(true);
        const uint32_t rc_before = ctrl.rebuild_count();
        const MeshData rest_copy = ctrl.posed_mesh();

        ctrl.apply_pose_preset(static_cast<int>(CharacterPosePreset::Wave), nullptr);
        CHECK(ctrl.rebuild_count() == rc_before); // ZERO SDF rebake!
        const MeshData& wave_mesh = ctrl.posed_mesh();
        REQUIRE(wave_mesh.vertices.size() == rest_copy.vertices.size());

        float max_disp = 0.0f;
        for (std::size_t i = 0; i < wave_mesh.vertices.size(); ++i) {
            const auto& v = wave_mesh.vertices[i];
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            CHECK(std::isfinite(v.normal.x));
            CHECK(std::isfinite(v.normal.y));
            CHECK(std::isfinite(v.normal.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
            max_disp = std::fmax(max_disp, gp::distance(v.pos, rest_copy.vertices[i].pos));
        }
        CHECK(max_disp > 0.15f); // Wave pose genuinely raises the right arm!

        // Idle animation overlay produces smooth finite perturbation
        const CharacterPoseParams anim = evaluate_idle_pose_overlay(ctrl.pose_params(), 0.75f);
        CHECK(!(anim == ctrl.pose_params()));
    }

    // 3. Kurenai extreme parameters (giant ~3m folding fan, independent rectangular skirt & bodice widths!)
    {
        using namespace gp::app;
        const CharacterSpec* kspec = CharacterRegistry::find("kurenai_kunoichi");
        REQUIRE(kspec != nullptr);

        // Extreme giant ~3m fan + wide/narrow asymmetric rectangular skirts + wide/narrow bodice!
        const std::array<CharacterCustomParamValue, 9> extreme_params{{
            {"fan_scale", 14.0f},           // r_outer = 0.215 * 14 = 3.01 m giant comedic fan!
            {"front_skirt_width", 0.080f},
            {"back_skirt_width",  0.340f},
            {"skirt_flare",       0.120f},
            {"front_bodice_width", 1.35f},
            {"back_bodice_width",  0.75f},
            {"kimono_hem_length",  0.78f},
            {"back_bow_scale",     2.60f},
            {"ponytail_length",    2.20f},
        }};
        CharacterBuildContext ctx{};
        ctx.custom_params = extreme_params;
        const MeshData k_ext = CharacterRegistry::build_mesh(*kspec, ctx);
        REQUIRE(!k_ext.vertices.empty());
        float x_min = 1e9f, x_max = -1e9f, y_min = 1e9f, y_max = -1e9f;
        for (const auto& v : k_ext.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
            x_min = std::fmin(x_min, v.pos.x);
            x_max = std::fmax(x_max, v.pos.x);
            y_min = std::fmin(y_min, v.pos.y);
            y_max = std::fmax(y_max, v.pos.y);
        }
        // ~3m giant fan expands total span dramatically (> 2.5m reach)!
        CHECK((x_max - x_min) > 2.5f);
        CHECK((y_max - y_min) > 3.2f);
    }

    // 4. Mega-Venue Stairwell & School 2F Clearance Verification!
    {
        const gp::GameConfig cfg = gp::make_default_config();
        const auto rnd_sb = gp::generate_round(cfg, 5102ULL, 1u, false, gp::kCurrentRuleVersion,
                                               "retro_school_90s_v1", 0, 2);
        const auto& ev = rnd_sb.exterior_venue;
        // Confirm School MegaB 3F landings sit cleanly South of z=32.2 (zero overhang over 2F->3F stair z in [32.2, 39.4])
        for (uint8_t zi = 0u; zi < ev.zone_count; ++zi) {
            const auto& z = ev.zones[zi];
            if (z.floor_y > 7.0f && (z.min_x < -17.8f || z.max_x > 17.8f)) {
                CHECK(z.max_z <= 32.25f);
            }
        }
        // Confirm stair builder produces non-empty finite meshes with zero coplanar riser/tread top faces
        gp::app::MeshData sm{};
        gp::StairRamp sr{-5.8f, -2.4f, 15.4f, 23.0f, 0.0f, 3.8f, true};
        gp::app::mega_venues::add_staircase_mesh(sm, sr, 18,
            {0.84f, 0.86f, 0.85f, 1.0f}, {0.34f, 0.38f, 0.42f, 1.0f},
            {0.36f, 0.42f, 0.48f, 1.0f}, {0.88f, 0.72f, 0.34f, 1.0f});
        CHECK(sm.vertices.size() > 400u);
        // Count upward-facing vertices at exact step top heights: must ONLY have tread_col (never riser_col)!
        int coplanar_riser_tops = 0;
        const float dy = 3.8f / 18.0f;
        for (const auto& v : sm.vertices) {
            if (v.normal.y > 0.9f && v.color.x < 0.50f) { // riser_col has r=0.34
                for (int i = 1; i <= 18; ++i) {
                    if (std::fabs(v.pos.y - dy * static_cast<float>(i)) < 0.008f) {
                        ++coplanar_riser_tops;
                    }
                }
            }
        }
        CHECK(coplanar_riser_tops == 0);
    }
}

TEST_CASE("Phase 1: Kurenai New Defaults (0.73 / 0.300 / 0.090 / 0.100), Monotonic Skirt Mapping & Trim/Hem Controls") {
    using namespace gp::app;
    const CharacterSpec* kspec = CharacterRegistry::find("kurenai_kunoichi");
    REQUIRE(kspec != nullptr);

    // 1. Verify exact updated defaults in CharacterParamDef registry AND KurenaiCustomParams struct
    kurenai::KurenaiCustomParams def_kp{};
    CHECK(def_kp.front_bodice_width == doctest::Approx(0.73f));
    CHECK(def_kp.collar_depth       == doctest::Approx(0.300f));
    CHECK(def_kp.front_skirt_width  == doctest::Approx(0.090f));
    CHECK(def_kp.back_skirt_width   == doctest::Approx(0.100f));
    CHECK(def_kp.lapel_width        == doctest::Approx(1.00f));
    CHECK(def_kp.bodice_trim_width  == doctest::Approx(1.00f));

    auto find_def = [&](std::string_view key) -> const CharacterParamDef* {
        for (const auto& d : kspec->custom_params) {
            if (d.key == key) return &d;
        }
        return nullptr;
    };
    REQUIRE(find_def("front_bodice_width") != nullptr);
    REQUIRE(find_def("collar_depth")       != nullptr);
    REQUIRE(find_def("front_skirt_width")  != nullptr);
    REQUIRE(find_def("back_skirt_width")   != nullptr);
    REQUIRE(find_def("lapel_width")        != nullptr);
    REQUIRE(find_def("bodice_trim_width")  != nullptr);
    REQUIRE(find_def("front_hem_length")   != nullptr);
    REQUIRE(find_def("back_hem_length")    != nullptr);

    CHECK(find_def("front_bodice_width")->default_val == doctest::Approx(0.73f));
    CHECK(find_def("collar_depth")->default_val       == doctest::Approx(0.300f));
    CHECK(find_def("front_skirt_width")->default_val  == doctest::Approx(0.090f));
    CHECK(find_def("back_skirt_width")->default_val   == doctest::Approx(0.100f));
    CHECK(find_def("lapel_width")->max_val            >= 2.50f);
    CHECK(find_def("bodice_trim_width")->max_val      >= 2.50f);

    // 2. Sweep extreme skirt widths [0.04 .. 0.45 m] + collar_depth=0.35 + lapel/trim/hem extremes:
    //    verify zero NaN/Inf, unit normals, and strictly outward-facing back-skirt outer quads (ZERO self-folding!)
    for (float w : {0.040f, 0.100f, 0.220f, 0.340f, 0.450f}) {
        const std::array<CharacterCustomParamValue, 7> params{{
            {"front_skirt_width", w},
            {"back_skirt_width",  w},
            {"front_hem_length",  0.180f},
            {"back_hem_length",   0.520f},
            {"lapel_width",       w > 0.30f ? 2.40f : (w < 0.06f ? 0.0f : 1.0f)},
            {"bodice_trim_width", w > 0.30f ? 2.50f : (w < 0.06f ? 0.0f : 1.0f)},
            {"collar_depth",      w > 0.30f ? 0.350f : 0.300f},
        }};
        CharacterBuildContext ctx{};
        ctx.custom_params = params;
        const MeshData md = CharacterRegistry::build_mesh(*kspec, ctx);
        REQUIRE(!md.vertices.empty());
        REQUIRE(md.indices.size() >= 3u);

        int back_skirt_outer_verts = 0;
        int back_skirt_inverted = 0;
        for (const auto& v : md.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
            // Outer satin skirt vertices below obi (y in [0.55, 0.90], z < -0.05, uv.y in [0.76, 0.80], non-bottom-rim)
            // must face strictly outward radially (ZERO self-folding / ZERO +Z normal fallback!)
            if (v.uv.x > 3.5f && v.uv.x < 4.5f && v.uv.y > 0.76f && v.uv.y < 0.80f &&
                v.pos.y > 0.55f && v.pos.y < 0.90f && v.pos.z < -0.05f && std::fabs(v.normal.y) < 0.70f) {
                ++back_skirt_outer_verts;
                const gp::Vec3 radial = gp::normalize_safe({v.pos.x, 0.0f, v.pos.z}, {0.0f, 0.0f, -1.0f});
                if (gp::dot(v.normal, radial) < 0.05f) {
                    ++back_skirt_inverted;
                }
            }
        }
        CHECK(back_skirt_outer_verts > 100);
        CHECK(back_skirt_inverted == 0);
    }
}

TEST_CASE("Phase 2: Next-Gen Anime Face Variant & Lilith Urban Anomaly Succubus Heroine (Defaults, Extremes & Pose Rig)") {
    using namespace gp::app;

    // 1. Next-Gen 512x512 face texture & head geometry build cleanly with smooth ellipsoid normals
    {
        bunny_head::BunnyHeadRecipe ng_rec = succubus::face_recipe(bunny_head::AnimeFaceVariant::NextGenAnime);
        const auto ng_tex = bunny_head::generate_anime_face_texture(ng_rec);
        CHECK(ng_tex.width == 512u);
        CHECK(ng_tex.height == 512u);
        CHECK(ng_tex.pixels.size() == 512u * 512u * 4u);

        // Verify Classic vs Next-Gen produce genuinely distinct head silhouettes on Bunny Girl A/B!
        const CharacterSpec* bspec = CharacterRegistry::find("anime_straight_drop");
        REQUIRE(bspec != nullptr);
        CharacterBuildContext ctx_c{}; ctx_c.face_variant_override = 0;
        CharacterBuildContext ctx_n{}; ctx_n.face_variant_override = 1;
        const MeshData m_classic = CharacterRegistry::build_mesh(*bspec, ctx_c);
        const MeshData m_nextgen = CharacterRegistry::build_mesh(*bspec, ctx_n);
        CHECK(m_nextgen.vertices.size() > m_classic.vertices.size()); // Higher-resolution NextGen head grid!
    }

    // 2. Lilith (`succubus_anomaly`) registration, default build, CHANNEL F1 + F2 draw order, and extreme params!
    {
        const CharacterSpec* lspec = CharacterRegistry::find("succubus_anomaly");
        REQUIRE(lspec != nullptr);
        CHECK(CharacterRegistry::find("Lilith") == lspec);
        CHECK(lspec->face_variant == 3u);
        CHECK(lspec->default_face_gen == 1u);
        CHECK(lspec->render_path == CharacterRenderPath::StylizedAnimeNPR);
        CHECK(lspec->custom_params.size() == 9u);

        const MeshData ldef = CharacterRegistry::build_mesh(*lspec);
        REQUIRE(ldef.vertices.size() > 8000u);

        uint32_t face_v = 0u, hair_v = 0u, satin_v = 0u, tulle_v = 0u;
        std::size_t first_tulle_idx = ldef.vertices.size();
        std::size_t last_opaque_idx = 0u;
        float y_min = 1e9f, y_max = -1e9f;
        for (std::size_t i = 0; i < ldef.vertices.size(); ++i) {
            const auto& v = ldef.vertices[i];
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
            y_min = std::fmin(y_min, v.pos.y);
            y_max = std::fmax(y_max, v.pos.y);
            if (v.uv.x < -0.5f) ++face_v;
            else if (v.uv.x > 4.5f && v.uv.x <= 5.5f) {
                ++tulle_v;
                if (i < first_tulle_idx) first_tulle_idx = i;
            } else {
                last_opaque_idx = i;
                if (v.uv.x > 3.5f && v.uv.x <= 4.5f) ++satin_v;
                else if (v.uv.x > 1.5f && v.uv.x <= 2.5f) ++hair_v;
            }
        }
        CHECK(y_min >= -0.02f);
        CHECK(y_min <= 0.03f);
        CHECK(y_max > 1.75f); // Includes curved horns!
        CHECK(face_v > 1000u);
        CHECK(hair_v > 1000u);
        CHECK(satin_v > 2000u);
        CHECK(tulle_v > 800u);
        // Sheer CHANNEL F2 pass emitted STRICTLY AFTER all opaque geometry for clean 360-deg rotation!
        CHECK(first_tulle_idx > last_opaque_idx);

        // Extreme custom parameters: giant wings/horns/tail + folded zero-tulle extremes produce zero NaN/Inf!
        const std::array<CharacterCustomParamValue, 9> extreme_hi{{
            {"horn_scale", 3.5f}, {"wing_scale", 3.5f}, {"wing_spread", 2.1f},
            {"tail_length", 3.2f}, {"dress_length", 1.05f}, {"dress_width", 2.2f},
            {"tulle_alpha", 0.95f}, {"hair_length", 2.4f}, {"cloth_thickness", 0.020f}
        }};
        const std::array<CharacterCustomParamValue, 9> extreme_lo{{
            {"horn_scale", 0.0f}, {"wing_scale", 0.0f}, {"wing_spread", 0.0f},
            {"tail_length", 0.0f}, {"dress_length", 0.12f}, {"dress_width", 0.45f},
            {"tulle_alpha", 0.0f}, {"hair_length", 0.35f}, {"cloth_thickness", 0.0012f}
        }};
        for (const auto& arr : {extreme_hi, extreme_lo}) {
            CharacterBuildContext ctx{};
            ctx.custom_params = arr;
            const MeshData me = CharacterRegistry::build_mesh(*lspec, ctx);
            REQUIRE(!me.vertices.empty());
            for (const auto& v : me.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
                const float nl = gp::length(v.normal);
                CHECK(nl >= 0.94f);
                CHECK(nl <= 1.06f);
            }
        }

        // 3. Pose Rig compatibility + Studio A/B face_variant round-trip on Lilith!
        CharacterStudioController ctrl;
        ctrl.select_character("succubus_anomaly", nullptr);
        CHECK(ctrl.effective_face_gen() == 1);
        for (int p = 0; p <= 4; ++p) {
            ctrl.apply_pose_preset(p, nullptr);
            const auto& pm = ctrl.posed_mesh();
            REQUIRE(!pm.vertices.empty());
            for (const auto& v : pm.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
            }
        }
        ctrl.set_face_variant(0, nullptr);
        CHECK(ctrl.effective_face_gen() == 0);
        ctrl.set_face_variant(1, nullptr);
        CHECK(ctrl.effective_face_gen() == 1);
    }
}

TEST_CASE("Phase 3: Urban Circuit 5th Venue, Sports Coupe Physics, 9-Topology Mounting & Procedural Assets") {
    // 1. Config loader parses urban_circuit_v1 cleanly from assets/data/themes.json
    const auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const gp::GameConfig& cfg = cfg_res.value();
    bool saw_urban_theme = false;
    for (const auto& t : cfg.themes) {
        if (t.id == "urban_circuit_v1") saw_urban_theme = true;
    }
    CHECK(saw_urban_theme);

    // 2. Urban Circuit exterior layout mounts cleanly across ALL 9 restroom topologies!
    const gp::ExteriorVenueSpec uev = gp::build_exterior_venue_spec("urban_circuit_v1");
    CHECK(uev.kind == gp::ExteriorVenueKind::UrbanCircuit);
    CHECK(uev.zone_count >= 7u);
    CHECK(uev.stair_count == 3u);
    CHECK(uev.pickup_count == 8u);

    for (uint8_t k = 0; k < static_cast<uint8_t>(gp::FloorPlanKind::Count); ++k) {
        const auto kind = static_cast<gp::FloorPlanKind>(k);
        gp::Pcg32 rng(9001ULL + k);
        const gp::FloorPlanSpec fp = gp::build_floor_plan_spec(kind, rng, 4u);
        const gp::Vec3 arrival = fp.door_pose.to_world({0.0f, 0.0f, 1.80f});
        const gp::Vec3 car_spot = fp.door_pose.to_world(gp::urban_layout::kCarSpawnPos);
        CHECK(uev.is_world_walkable(fp, true, arrival.x, arrival.z));
        CHECK(uev.is_world_walkable(fp, true, car_spot.x, car_spot.z));
    }

    // 3. Urban Circuit procedural 3D bundle, signage atlas, anime coupe & Dawn overpass finite checks!
    {
        const auto atlas = gp::app::urban_circuit::generate_urban_signage_atlas();
        CHECK(atlas.width == 512u);
        CHECK(atlas.height == 512u);
        CHECK(atlas.pixels.size() == 512u * 512u * 4u);

        const auto bundle = gp::app::urban_circuit::build_urban_circuit_bundle(uev, 424242ULL);
        REQUIRE(bundle.chunks.size() == 6u);
        std::size_t total_verts = 0u;
        bool has_im = false, has_signs = false;
        for (const auto& ch : bundle.chunks) {
            total_verts += ch.mesh.vertices.size();
            if (ch.pass == gp::app::mega_venues::MegaChunkPass::InteriorMappingSkyline) has_im = true;
            if (ch.pass == gp::app::mega_venues::MegaChunkPass::TexturedSignage) has_signs = true;
            for (const auto& v : ch.mesh.vertices) {
                CHECK(std::isfinite(v.pos.x));
                CHECK(std::isfinite(v.pos.y));
                CHECK(std::isfinite(v.pos.z));
            }
        }
        CHECK(has_im);
        CHECK(has_signs);
        CHECK(total_verts > 6000u);

        const auto car_m = gp::app::urban_circuit::build_arcade_race_car_meshes();
        CHECK(car_m.chassis_body.vertices.size() > 200u);
        CHECK(car_m.headlights.vertices.size() > 20u);
        CHECK(car_m.brake_lights.vertices.size() > 20u);
        CHECK(car_m.wheel.vertices.size() > 100u);

        const auto dawn_m = gp::app::urban_circuit::build_dawn_overpass_mesh();
        CHECK(dawn_m.vertices.size() > 200u);
    }

    // 4. Arcade Race Car deterministic enter -> drive -> steer -> drift -> speed-bump -> reset -> exit!
    {
        gp::SaveData fresh{};
        gp::PortalStubAdService ads(cfg.ads, false);
        gp::GameSession sess;
        sess.init(cfg, fresh, &ads);
        sess.select_theme("urban_circuit_v1");
        REQUIRE(sess.snapshot().exterior_venue_kind == gp::ExteriorVenueKind::UrbanCircuit);
        REQUIRE(sess.snapshot().car_present);
        CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.0f)); // Guaranteed pure comedy on fresh start!

        // Walk out near car and enter via toggle_vehicle
        sess.debug_move_in_door_frame(gp::urban_layout::kCarSpawnPos.x - 1.5f, gp::urban_layout::kCarSpawnPos.z, 0.0f);
        REQUIRE(sess.toggle_vehicle());
        CHECK(sess.snapshot().in_vehicle);

        // Accelerate & steer right with handbrake drift across South Avenue
        gp::SemanticInputFrame in{};
        in.move_forward = 1.0f;
        in.move_strafe = 0.0f;
        for (int i = 0; i < 90; ++i) {
            (void)sess.update(1.0f / 60.0f, in);
        }
        CHECK(sess.snapshot().car_speed > 10.0f);

        in.move_strafe = 1.0f;
        in.crouch_held = true; // Handbrake drift!
        float max_drift = 0.0f;
        for (int i = 0; i < 45; ++i) {
            (void)sess.update(1.0f / 60.0f, in);
            max_drift = std::fmax(max_drift, sess.snapshot().car_drift_intensity);
        }
        CHECK(max_drift > 0.25f);

        // Unstuck reset (`R`) snaps cleanly to an avenue centerline with zero speed
        CHECK(sess.reset_vehicle_upright());
        CHECK(sess.snapshot().car_speed == doctest::Approx(0.0f));

        // Exit vehicle smoothly back to on-foot exploration
        REQUIRE(sess.toggle_vehicle());
        CHECK(!sess.snapshot().in_vehicle);
    }
}

TEST_CASE("Phase 4: Progressive anomaly_level (0->1), 7 Seven Deadly Sins Clues, Save Persistence & Dawn Exit 8 Ascension") {
    const auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const gp::GameConfig& cfg = cfg_res.value();

    // 1. Fresh save has EXACT anomaly_level == 0.0f (zero uncanny filters on fresh start!)
    gp::SaveData fresh{};
    CHECK(gp::compute_natural_anomaly_level(fresh) == doctest::Approx(0.0f));
    CHECK(gp::anomaly_stage_from_level(0.0f) == 0);

    // 2. Discover all 7 Seven Deadly Sins clues, verify smooth escalation, Succubus cameo & Save JSON round-trip!
    gp::PortalStubAdService ads(cfg.ads, false);
    gp::GameSession sess;
    sess.init(cfg, fresh, &ads);
    sess.select_theme("urban_circuit_v1");
    REQUIRE(sess.snapshot().anomaly_level == doctest::Approx(0.0f));
    REQUIRE(!sess.snapshot().succubus_present);
    REQUIRE(!sess.snapshot().exit8_unlocked);

    float prev_anom = 0.0f;
    for (uint8_t i = 0; i < gp::kUrbanClueCount; ++i) {
        CHECK(sess.discover_urban_clue_by_index(i));
        // Duplicate discovery returns false and does not double-count
        CHECK(!sess.discover_urban_clue_by_index(i));
        const float cur_anom = sess.snapshot().anomaly_level;
        CHECK(cur_anom > prev_anom);
        prev_anom = cur_anom;
        if (i == 3u) {
            // 4 clues (~0.46) crosses Stage 2 -> Lilith Succubus guide spawns!
            CHECK(sess.snapshot().succubus_present);
            CHECK(sess.interact_succubus_guide());
            CHECK(sess.snapshot().succubus_reply_active);
            CHECK(sess.reply_to_succubus_guide());
            CHECK(!sess.snapshot().succubus_reply_active);
        }
    }
    CHECK(sess.snapshot().urban_clues_found_count == 7u);
    CHECK(sess.snapshot().exit8_unlocked);
    CHECK(sess.snapshot().anomaly_stage == 3);

    // SaveData JSON round-trip preserves discovered_urban_clue_ids & dawn_ascension_completed cleanly
    const std::string saved_json = gp::serialize_save_json(sess.save_data());
    const auto reloaded = gp::deserialize_save_json(saved_json);
    REQUIRE(reloaded.has_value());
    CHECK(reloaded.value().discovered_urban_clue_ids.size() == 7u);
    CHECK(reloaded.value().has_urban_clue("sin_gluttony"));
    CHECK(reloaded.value().has_urban_clue("sin_lust"));

    // 3. Exit 8 Dawn Ascension flow -> launch luminous golden parabola -> epilogue & achievement!
    sess.trigger_dawn_ascension();
    REQUIRE(sess.snapshot().beat == gp::GameBeat::DawnAscension);
    CHECK(sess.snapshot().dawn_mix == doctest::Approx(1.0f));
    CHECK(!sess.snapshot().dawn_parabola_active);

    gp::SemanticInputFrame idle{};
    for (int i = 0; i < 40; ++i) (void)sess.update(1.0f / 60.0f, idle);

    gp::SemanticInputFrame launch{};
    launch.pulse_pressed = true;
    (void)sess.update(1.0f / 60.0f, launch);
    CHECK(sess.snapshot().dawn_parabola_active);

    for (int i = 0; i < 320; ++i) (void)sess.update(1.0f / 60.0f, idle);
    CHECK(sess.snapshot().dawn_parabola_progress >= 0.99f);
    CHECK(sess.snapshot().dawn_epilogue_ready);
    CHECK(sess.save_data().dawn_ascension_completed);

    // Debug anomaly override works cleanly and resets when passed -1.0f
    sess.set_debug_anomaly_level(0.72f);
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.72f));
    sess.set_debug_anomaly_level(-1.0f);
    CHECK(sess.snapshot().anomaly_level > 0.75f);
}

TEST_CASE("Phase 1: Selective SkinCompressionPass (Opt-In Bands, Zero Delta When Off, Loose Garments Untouched, Safe Extremes)") {
    using namespace gp::app;

    // 1. Analytic volume-preserving squish profile: inward groove at dy=0, soft outward bulge at shoulder
    {
        float d_center = 0.0f, ao_center = 0.0f;
        float d_bulge = 0.0f, ao_bulge = 0.0f;
        float d_far = 0.0f, ao_far = 0.0f;
        skin_comp::detail::eval_squish_profile(0.0f,   0.015f, 0.025f, 0.004f, 0.42f, 0.36f, d_center, ao_center);
        skin_comp::detail::eval_squish_profile(0.025f, 0.015f, 0.025f, 0.004f, 0.42f, 0.36f, d_bulge,  ao_bulge);
        skin_comp::detail::eval_squish_profile(0.12f,  0.015f, 0.025f, 0.004f, 0.42f, 0.36f, d_far,    ao_far);
        CHECK(d_center == doctest::Approx(-0.004f));
        CHECK(ao_center == doctest::Approx(1.0f));
        CHECK(d_bulge > 0.0004f);
        CHECK(d_bulge <= 0.004f * 0.43f);
        CHECK(std::fabs(d_far) < 1e-6f);
        CHECK(std::fabs(ao_far) < 1e-6f);
    }

    // 2. Lilith (succubus_anomaly): 5 opt-in tight bands ON by default, 0 delta when OFF,
    //    loose tulle veil (uv.x in (4.5, 5.5]) 100% untouched, extreme strengths finite & unit-normal!
    const CharacterSpec* lilith_spec = CharacterRegistry::find("succubus_anomaly");
    REQUIRE(lilith_spec != nullptr);
    REQUIRE(lilith_spec->compression_bands.size() == 5u);

    const bunny_sdf::CharacterGeomParams default_geom{};
    auto make_ctx = [&default_geom](const CharacterSpec& spec, bool enabled, float global_s,
                                    std::span<const skin_comp::CompressionBandOverride> ovs = {}) {
        CharacterBuildContext ctx{};
        ctx.geom = &default_geom;
        ctx.compression.enabled = enabled;
        ctx.compression.global_strength = global_s;
        ctx.compression.overrides = ovs;
        ctx.compression_bands = spec.compression_bands;
        return ctx;
    };

    const auto ctx_off  = make_ctx(*lilith_spec, false, 1.0f);
    const auto ctx_zero = make_ctx(*lilith_spec, true, 0.0f);
    const auto ctx_on   = make_ctx(*lilith_spec, true, 1.0f);
    const auto ctx_hi   = make_ctx(*lilith_spec, true, 2.5f);

    const MeshData m_off  = lilith_spec->build_mesh(ctx_off);
    const MeshData m_zero = lilith_spec->build_mesh(ctx_zero);
    const MeshData m_on   = lilith_spec->build_mesh(ctx_on);
    const MeshData m_hi   = lilith_spec->build_mesh(ctx_hi);

    REQUIRE(m_off.vertices.size() == m_zero.vertices.size());
    REQUIRE(m_off.vertices.size() == m_on.vertices.size());
    REQUIRE(m_off.vertices.size() == m_hi.vertices.size());

    // Disabled vs global_strength==0.0 must be bit-exact 0 vertex delta!
    float max_off_zero_delta = 0.0f;
    for (std::size_t i = 0; i < m_off.vertices.size(); ++i) {
        max_off_zero_delta = std::fmax(max_off_zero_delta, length(m_off.vertices[i].pos - m_zero.vertices[i].pos));
    }
    CHECK(max_off_zero_delta == 0.0f);

    // Enabled (1.0x) genuinely deforms skin around thigh cuff / corset while keeping sheer tulle veil 100% unchanged!
    float max_skin_delta_1x = 0.0f;
    float max_veil_delta_1x = 0.0f;
    float max_skin_delta_hi = 0.0f;
    std::size_t metal_verts = 0u;
    std::size_t stocking_verts = 0u;
    for (std::size_t i = 0; i < m_off.vertices.size(); ++i) {
        const auto& v0 = m_off.vertices[i];
        const auto& v1 = m_on.vertices[i];
        const auto& vh = m_hi.vertices[i];
        const float d1 = length(v1.pos - v0.pos);
        const float dh = length(vh.pos - v0.pos);
        if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f) {
            max_skin_delta_1x = std::fmax(max_skin_delta_1x, d1);
            max_skin_delta_hi = std::fmax(max_skin_delta_hi, dh);
        } else if (v0.uv.x > 4.5f && v0.uv.x <= 5.5f) {
            max_veil_delta_1x = std::fmax(max_veil_delta_1x, d1);
        }
        if (v1.uv.x > 5.5f && v1.uv.x <= 6.5f) ++metal_verts;
        if (v1.uv.x > 6.5f) ++stocking_verts;

        // Every vertex at extreme 2.5x must remain finite with valid unit normal!
        CHECK(std::isfinite(vh.pos.x));
        CHECK(std::isfinite(vh.pos.y));
        CHECK(std::isfinite(vh.pos.z));
        const float nl = length(vh.normal);
        CHECK(std::isfinite(nl));
        CHECK(nl == doctest::Approx(1.0f).epsilon(0.02f));
    }
    CHECK(max_skin_delta_1x > 0.0020f);
    CHECK(max_skin_delta_hi >= max_skin_delta_1x);
    CHECK(max_skin_delta_hi <= 0.0155f); // Strictly bounded by safety clamp!
    CHECK(max_veil_delta_1x == 0.0f);   // Loose tulle veil NEVER compressed!
    CHECK(metal_verts > 120u);          // Dedicated CHANNEL M gold trim present
    CHECK(stocking_verts > 200u);       // Dedicated CHANNEL S sheer thigh-high stockings present

    // 3. Per-band independent toggle test on Kurenai: obi_waist vs armbands, loose skirt untouched!
    const CharacterSpec* kurenai_spec = CharacterRegistry::find("kurenai_kunoichi");
    REQUIRE(kurenai_spec != nullptr);
    REQUIRE(kurenai_spec->compression_bands.size() == 2u);
    const std::array<skin_comp::CompressionBandOverride, 1> disable_armbands = {{
        {"armbands", false, 1.0f},
    }};
    const auto k_off = make_ctx(*kurenai_spec, false, 1.0f);
    const auto k_obi_only = make_ctx(*kurenai_spec, true, 1.0f, disable_armbands);
    const MeshData km_off = kurenai_spec->build_mesh(k_off);
    const MeshData km_obi = kurenai_spec->build_mesh(k_obi_only);
    REQUIRE(km_off.vertices.size() == km_obi.vertices.size());
    float k_waist_delta = 0.0f;
    float k_arm_delta = 0.0f;
    float k_skirt_delta = 0.0f;
    for (std::size_t i = 0; i < km_off.vertices.size(); ++i) {
        const auto& v0 = km_off.vertices[i];
        const auto& v1 = km_obi.vertices[i];
        const float d = length(v1.pos - v0.pos);
        if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f) {
            if (v0.pos.y >= 0.90f && v0.pos.y <= 1.15f && std::fabs(v0.pos.x) < 0.16f) {
                k_waist_delta = std::fmax(k_waist_delta, d);
            }
            if (std::fabs(v0.pos.x) > 0.19f && v0.pos.y > 0.95f) {
                k_arm_delta = std::fmax(k_arm_delta, d);
            }
        } else if (v0.uv.x > 3.5f && v0.uv.x <= 4.5f && v0.pos.y < 0.95f) {
            k_skirt_delta = std::fmax(k_skirt_delta, d);
        }
    }
    CHECK(k_waist_delta > 0.0018f);
    CHECK(k_arm_delta == 0.0f);   // Armbands disabled -> zero arm deformation!
    CHECK(k_skirt_delta == 0.0f); // Loose kunoichi skirt -> zero deformation!

    // 4. AnimeBunnyGirl default compression bands are OFF -> 0 delta vs disabled!
    const CharacterSpec* bunny_spec = CharacterRegistry::find("anime_straight_drop");
    REQUIRE(bunny_spec != nullptr);
    const auto b_def = make_ctx(*bunny_spec, true, 1.0f);
    const auto b_off = make_ctx(*bunny_spec, false, 1.0f);
    const MeshData bm_def = bunny_spec->build_mesh(b_def);
    const MeshData bm_off = bunny_spec->build_mesh(b_off);
    REQUIRE(bm_def.vertices.size() == bm_off.vertices.size());
    float b_delta = 0.0f;
    for (std::size_t i = 0; i < bm_def.vertices.size(); ++i) {
        b_delta = std::fmax(b_delta, length(bm_def.vertices[i].pos - bm_off.vertices[i].pos));
    }
    CHECK(b_delta == 0.0f);
}

TEST_CASE("Phase 3: Genshin-Grade NextGenAnime Recessed Eye Sockets, 3D Lashes & Eyebrow-Translucent Bangs (Classic Preserved)") {
    using namespace gp::app;

    const CharacterSpec* bunny_spec = CharacterRegistry::find("anime_straight_drop");
    REQUIRE(bunny_spec != nullptr);
    const bunny_sdf::CharacterGeomParams default_geom{};

    CharacterBuildContext ctx_classic{};
    ctx_classic.geom = &default_geom;
    ctx_classic.face_variant_override = 0;

    CharacterBuildContext ctx_nextgen{};
    ctx_nextgen.geom = &default_geom;
    ctx_nextgen.face_variant_override = 1;

    const MeshData m_classic = bunny_spec->build_mesh(ctx_classic);
    const MeshData m_nextgen = bunny_spec->build_mesh(ctx_nextgen);

    CHECK(m_classic.vertices.size() > 10000u);
    CHECK(m_nextgen.vertices.size() > m_classic.vertices.size()); // Recessed eye layer + socket rim + 3D lashes + fold

    std::size_t face_verts_ng = 0u;
    std::size_t translucent_bang_verts_ng = 0u;
    std::size_t translucent_bang_verts_cl = 0u;
    for (const auto& v : m_nextgen.vertices) {
        CHECK(std::isfinite(v.pos.x));
        CHECK(std::isfinite(v.pos.y));
        CHECK(std::isfinite(v.pos.z));
        const float nl = length(v.normal);
        CHECK(std::isfinite(nl));
        CHECK(nl == doctest::Approx(1.0f).epsilon(0.02f));
        if (v.uv.x < -0.5f) ++face_verts_ng;
        if (v.uv.x > 2.20f && v.uv.x <= 2.50f) ++translucent_bang_verts_ng;
    }
    for (const auto& v : m_classic.vertices) {
        if (v.uv.x > 2.20f && v.uv.x <= 2.50f) ++translucent_bang_verts_cl;
    }
    CHECK(face_verts_ng > 2400u);
    CHECK(translucent_bang_verts_ng > 200u); // Eyebrow-overlapping front bangs tagged for subtle alpha blend!
    CHECK(translucent_bang_verts_cl == 0u);  // ClassicAnime remains cleanly untouched!
}

TEST_CASE("Phase 4: Headless In-Game Dev Console Command Parser & Safety Bounds") {
    const auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const gp::GameConfig& cfg = cfg_res.value();

    gp::SaveData fresh{};
    gp::PortalStubAdService ads(cfg.ads, false);
    gp::GameSession sess;
    sess.init(cfg, fresh, &ads);

    // 1. Help & status
    const auto r_help = gp::execute_dev_command(sess, "help");
    CHECK(r_help.ok);
    CHECK(r_help.output.find("anomaly") != std::string::npos);

    const auto r_empty = gp::execute_dev_command(sess, "   ");
    CHECK(!r_empty.ok);

    // 2. Anomaly override + clamping + auto reset + malformed error handling
    const auto r_a70 = gp::execute_dev_command(sess, "anomaly 0.70");
    CHECK(r_a70.ok);
    CHECK(sess.is_debug_anomaly_overridden());
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.70f));

    const auto r_ahi = gp::execute_dev_command(sess, "anomaly 2.5");
    CHECK(r_ahi.ok);
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(1.0f));

    const auto r_abad = gp::execute_dev_command(sess, "anomaly notanumber");
    CHECK(!r_abad.ok);

    const auto r_aauto = gp::execute_dev_command(sess, "anomaly auto");
    CHECK(r_aauto.ok);
    CHECK(!sess.is_debug_anomaly_overridden());
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.0f));

    // 3. Venue switching + invalid venue safety
    const auto r_v_urb = gp::execute_dev_command(sess, "venue urban");
    CHECK(r_v_urb.ok);
    CHECK(sess.snapshot().exterior_venue_kind == gp::ExteriorVenueKind::UrbanCircuit);

    const auto r_v_bad = gp::execute_dev_command(sess, "venue mars_base");
    CHECK(!r_v_bad.ok);

    // 4. Car toggle in Urban Circuit
    const auto r_car1 = gp::execute_dev_command(sess, "car");
    CHECK(r_car1.ok);
    CHECK(sess.snapshot().in_vehicle);
    const auto r_car2 = gp::execute_dev_command(sess, "car");
    CHECK(r_car2.ok);
    CHECK(!sess.snapshot().in_vehicle);

    // 5. Clues next / add / out-of-range / all / reset
    const auto r_cn = gp::execute_dev_command(sess, "clues next");
    CHECK(r_cn.ok);
    CHECK(sess.snapshot().urban_clues_found_count == 1u);

    const auto r_c3 = gp::execute_dev_command(sess, "clues add 3");
    CHECK(r_c3.ok);
    CHECK(sess.snapshot().urban_clues_found_count == 2u);

    const auto r_cbad = gp::execute_dev_command(sess, "clues add 99");
    CHECK(!r_cbad.ok);

    const auto r_call = gp::execute_dev_command(sess, "clues all");
    CHECK(r_call.ok);
    CHECK(sess.snapshot().urban_clues_found_count == 7u);
    CHECK(sess.snapshot().exit8_unlocked);

    const auto r_crst = gp::execute_dev_command(sess, "clues reset");
    CHECK(r_crst.ok);
    CHECK(sess.snapshot().urban_clues_found_count == 0u);
    CHECK(!sess.snapshot().exit8_unlocked);

    // 6. Character Studio shortcut, Clear, Dawn Ascension, Unknown command
    const auto r_char = gp::execute_dev_command(sess, "character");
    CHECK(r_char.ok);
    CHECK(r_char.open_character_studio);

    const auto r_clr = gp::execute_dev_command(sess, "clear");
    CHECK(r_clr.ok);
    CHECK(r_clr.clear_log);

    const auto r_dawn = gp::execute_dev_command(sess, "dawn");
    CHECK(r_dawn.ok);
    CHECK(sess.snapshot().beat == gp::GameBeat::DawnAscension);

    const auto r_unk = gp::execute_dev_command(sess, "sudo_make_sandwich");
    CHECK(!r_unk.ok);
}

TEST_CASE("Part 5 Showcase Characters: Vespera (nocturne_cord) & Shiden Empress (shiden_empress)") {
    using namespace gp::app;

    auto validate_mesh_clean = [](const MeshData& md) {
        REQUIRE(md.vertices.size() > 8000u);
        REQUIRE(md.indices.size() >= 3u);
        REQUIRE((md.indices.size() % 3u) == 0u);
        for (const auto& v : md.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(std::isfinite(nl));
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
        }
        std::size_t non_degen = 0u;
        const std::size_t tri_cnt = md.indices.size() / 3u;
        for (std::size_t k = 0; k + 2u < md.indices.size(); k += 3u) {
            const uint32_t i0 = md.indices[k + 0u];
            const uint32_t i1 = md.indices[k + 1u];
            const uint32_t i2 = md.indices[k + 2u];
            CHECK(i0 < md.vertices.size());
            CHECK(i1 < md.vertices.size());
            CHECK(i2 < md.vertices.size());
            CHECK(i0 != i1);
            CHECK(i1 != i2);
            CHECK(i2 != i0);
            const gp::Vec3 e1 = md.vertices[i1].pos - md.vertices[i0].pos;
            const gp::Vec3 e2 = md.vertices[i2].pos - md.vertices[i0].pos;
            if (gp::length_sq(gp::cross(e1, e2)) > 1e-18f) ++non_degen;
        }
        // >= 98.5% triangles strictly non-degenerate area (allows only collapsed UV-sphere pole rings)
        CHECK(static_cast<double>(non_degen) >= static_cast<double>(tri_cnt) * 0.985);
    };

    // --- 1. Vespera — Black-Cord Succubus (`nocturne_cord`) ---
    {
        const CharacterSpec* vspec = CharacterRegistry::find("nocturne_cord");
        REQUIRE(vspec != nullptr);
        CHECK(CharacterRegistry::find("Vespera") == vspec);
        CHECK(vspec->default_face_gen == 1u);
        CHECK(vspec->custom_params.size() == 8u);
        CHECK(vspec->compression_bands.size() == 9u);

        const bunny_sdf::CharacterGeomParams dg{};
        auto make_vctx = [&](bool comp_on, float gstr,
                             std::span<const skin_comp::CompressionBandOverride> ovs = {},
                             std::span<const CharacterCustomParamValue> cvals = {}) {
            CharacterBuildContext ctx{};
            ctx.geom = &dg;
            ctx.compression.enabled = comp_on;
            ctx.compression.global_strength = gstr;
            ctx.compression.overrides = ovs;
            ctx.compression_bands = vspec->compression_bands;
            ctx.custom_params = cvals;
            return ctx;
        };

        const MeshData m_off  = vspec->build_mesh(make_vctx(false, 1.0f));
        const MeshData m_zero = vspec->build_mesh(make_vctx(true,  0.0f));
        const MeshData m_1x   = vspec->build_mesh(make_vctx(true,  1.0f));
        const MeshData m_18x  = vspec->build_mesh(make_vctx(true,  1.8f));
        validate_mesh_clean(m_off);
        validate_mesh_clean(m_1x);
        validate_mesh_clean(m_18x);

        REQUIRE(m_off.vertices.size() == m_zero.vertices.size());
        REQUIRE(m_off.vertices.size() == m_1x.vertices.size());
        REQUIRE(m_off.vertices.size() == m_18x.vertices.size());

        // OFF vs global_strength==0 must be bit-exact 0.0 delta!
        float max_off_zero = 0.0f;
        for (std::size_t i = 0; i < m_off.vertices.size(); ++i) {
            max_off_zero = std::fmax(max_off_zero, gp::length(m_off.vertices[i].pos - m_zero.vertices[i].pos));
        }
        CHECK(max_off_zero == 0.0f);

        // Verify torso/waist, thigh, AND arm compression all deform progressively & stay bounded!
        float torso_d1 = 0.0f, thigh_d1 = 0.0f, arm_d1 = 0.0f, max_d18 = 0.0f;
        std::size_t metal_v = 0u, first_f2 = m_1x.vertices.size(), last_opaque = 0u;
        float y_min = 1e9f;
        for (std::size_t i = 0; i < m_off.vertices.size(); ++i) {
            const auto& v0 = m_off.vertices[i];
            const auto& v1 = m_1x.vertices[i];
            const auto& vh = m_18x.vertices[i];
            y_min = std::fmin(y_min, v1.pos.y);
            const float d1 = gp::length(v1.pos - v0.pos);
            const float dh = gp::length(vh.pos - v0.pos);
            if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f) {
                max_d18 = std::fmax(max_d18, dh);
                if (v0.uv.y >= 0.99f && v0.pos.y > 0.92f && std::fabs(v0.pos.x) > 0.14f) {
                    arm_d1 = std::fmax(arm_d1, d1);
                } else if (v0.pos.y < 0.78f) {
                    thigh_d1 = std::fmax(thigh_d1, d1);
                } else if (v0.pos.y >= 0.84f && v0.pos.y <= 1.42f) {
                    torso_d1 = std::fmax(torso_d1, d1);
                }
            }
            if (v1.uv.x > 5.5f && v1.uv.x <= 6.5f) ++metal_v;
            if (v1.uv.x > 4.5f && v1.uv.x <= 5.5f) {
                if (i < first_f2) first_f2 = i;
            } else {
                last_opaque = i;
            }
        }
        CHECK(y_min >= -0.02f);
        CHECK(y_min <= 0.03f);
        CHECK(torso_d1 > 0.0022f);
        CHECK(thigh_d1 > 0.0025f);
        CHECK(arm_d1   > 0.0015f);
        CHECK(max_d18 >= torso_d1);
        CHECK(max_d18 <= 0.0155f);
        CHECK(metal_v > 600u);       // Gold & silver O-rings + clasps + horn cuffs!
        CHECK(first_f2 > last_opaque); // Wing membranes strictly LAST!

        // Independent band toggle: disabling `arm_cords` alone zeroes arm deformation!
        const std::array<skin_comp::CompressionBandOverride, 1> no_arms = {{{"arm_cords", false, 1.0f}}};
        const MeshData m_no_arms = vspec->build_mesh(make_vctx(true, 1.0f, no_arms));
        float arm_d_disabled = 0.0f;
        for (std::size_t i = 0; i < m_off.vertices.size(); ++i) {
            const auto& v0 = m_off.vertices[i];
            if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f && v0.uv.y >= 0.99f && v0.pos.y > 0.92f && std::fabs(v0.pos.x) > 0.14f) {
                arm_d_disabled = std::fmax(arm_d_disabled, gp::length(m_no_arms.vertices[i].pos - v0.pos));
            }
        }
        CHECK(arm_d_disabled == 0.0f);

        // Extreme custom parameters + all 5 CharacterPosePreset poses!
        const std::array<CharacterCustomParamValue, 6> v_hi = {{
            {"cord_thickness", 2.5f}, {"horn_scale", 3.6f}, {"wing_scale", 3.6f},
            {"wing_spread", 2.1f}, {"tail_length", 3.2f}, {"hair_length", 2.5f}
        }};
        const std::array<CharacterCustomParamValue, 6> v_lo = {{
            {"cord_thickness", 0.45f}, {"horn_scale", 0.0f}, {"wing_scale", 0.0f},
            {"wing_spread", 0.0f}, {"tail_length", 0.0f}, {"hair_length", 0.35f}
        }};
        validate_mesh_clean(vspec->build_mesh(make_vctx(true, 1.0f, {}, v_hi)));
        validate_mesh_clean(vspec->build_mesh(make_vctx(true, 1.0f, {}, v_lo)));

        CharacterStudioController ctrl;
        ctrl.select_character("nocturne_cord", nullptr);
        for (int p = 0; p <= 4; ++p) {
            ctrl.apply_pose_preset(p, nullptr);
            validate_mesh_clean(ctrl.posed_mesh());
        }
    }

    // --- 2. Shiden — Violet Electro Empress (`shiden_empress`) ---
    {
        const CharacterSpec* sspec = CharacterRegistry::find("shiden_empress");
        REQUIRE(sspec != nullptr);
        CHECK(CharacterRegistry::find("Shiden") == sspec);
        CHECK(sspec->face_variant == 4u);
        CHECK(sspec->default_face_gen == 1u);
        CHECK(sspec->custom_params.size() == 7u);
        CHECK(sspec->compression_bands.size() == 3u);

        // Verify signature beauty mark mole exists under her right eye (viewer's left: u ~ 0.286, v ~ 0.380)
        const auto face_with_mole = bunny_head::generate_anime_face_texture(shiden_empress::face_recipe());
        auto rec_no_mole = shiden_empress::face_recipe();
        rec_no_mole.right_eye_mole = false;
        const auto face_no_mole = bunny_head::generate_anime_face_texture(rec_no_mole);
        const uint32_t mx = static_cast<uint32_t>(std::round(0.286f * static_cast<float>(face_with_mole.width)));
        const uint32_t my = static_cast<uint32_t>(std::round(0.380f * static_cast<float>(face_with_mole.height)));
        const std::size_t midx = (static_cast<std::size_t>(my) * face_with_mole.width + mx) * 4u;
        CHECK(face_with_mole.pixels[midx] + 60u < face_no_mole.pixels[midx]); // Distinct dark beauty mark!

        const bunny_sdf::CharacterGeomParams dg{};
        auto make_sctx = [&](bool comp_on, float gstr, std::span<const CharacterCustomParamValue> cvals = {}) {
            CharacterBuildContext ctx{};
            ctx.geom = &dg;
            ctx.compression.enabled = comp_on;
            ctx.compression.global_strength = gstr;
            ctx.compression_bands = sspec->compression_bands;
            ctx.custom_params = cvals;
            return ctx;
        };

        const MeshData m_off = sspec->build_mesh(make_sctx(false, 1.0f));
        const MeshData m_on  = sspec->build_mesh(make_sctx(true,  1.0f));
        validate_mesh_clean(m_off);
        validate_mesh_clean(m_on);
        REQUIRE(m_off.vertices.size() == m_on.vertices.size());

        std::size_t metal_v = 0u, stock_v = 0u, sheer_v = 0u, halo_v = 0u, bang_trans_v = 0u;
        std::size_t first_f2 = m_on.vertices.size(), last_opaque = 0u;
        float waist_d = 0.0f, skirt_d = 0.0f, y_min = 1e9f;
        for (std::size_t i = 0; i < m_on.vertices.size(); ++i) {
            const auto& v0 = m_off.vertices[i];
            const auto& v1 = m_on.vertices[i];
            y_min = std::fmin(y_min, v1.pos.y);
            const float d = gp::length(v1.pos - v0.pos);
            if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f && v0.pos.y >= 0.90f && v0.pos.y <= 1.08f) {
                waist_d = std::fmax(waist_d, d);
            }
            if (v0.uv.x > 3.5f && v0.uv.x <= 4.5f && v0.pos.y < 0.80f && v0.pos.z > -0.05f && std::fabs(v0.pos.x) > 0.08f) {
                skirt_d = std::fmax(skirt_d, d);
            }
            if (v1.uv.x > 5.5f && v1.uv.x <= 6.5f) ++metal_v;
            if (v1.uv.x > 6.5f) ++stock_v;
            if (v1.uv.x > 2.20f && v1.uv.x <= 2.50f) ++bang_trans_v;
            if (v1.uv.x > 4.5f && v1.uv.x <= 5.5f) {
                ++sheer_v;
                if (v1.uv.y > 1.5f) ++halo_v;
                if (i < first_f2) first_f2 = i;
            } else {
                last_opaque = i;
            }
        }
        CHECK(y_min >= -0.02f);
        CHECK(y_min <= 0.03f);
        CHECK(waist_d > 0.0018f);      // Obi waist rim compresses cleanly!
        CHECK(skirt_d == 0.0f);        // Loose kimono skirt stays 100% uncompressed!
        CHECK(metal_v > 600u);         // Gold hairpiece, pauldron rims, piping & medallion!
        CHECK(stock_v > 200u);         // Sheer dark-violet stockings!
        CHECK(sheer_v > 400u);         // Sheer smoky yoke + fitted left sleeve + halo!
        CHECK(halo_v  > 200u);         // Glowing violet lightning halo!
        CHECK(bang_trans_v > 150u);    // Hair-over-eyebrow translucent bangs!
        CHECK(first_f2 > last_opaque); // All CHANNEL F2 transparent layers strictly LAST!

        // Extreme custom parameters + all 5 CharacterPosePreset poses!
        const std::array<CharacterCustomParamValue, 7> s_hi = {{
            {"braid_length", 2.3f}, {"halo_scale", 2.3f}, {"tulle_alpha", 0.95f},
            {"pauldron_scale", 2.1f}, {"skirt_length", 0.80f}, {"skirt_width", 2.1f}, {"tassel_scale", 2.3f}
        }};
        const std::array<CharacterCustomParamValue, 7> s_lo = {{
            {"braid_length", 0.35f}, {"halo_scale", 0.0f}, {"tulle_alpha", 0.0f},
            {"pauldron_scale", 0.0f}, {"skirt_length", 0.16f}, {"skirt_width", 0.55f}, {"tassel_scale", 0.0f}
        }};
        validate_mesh_clean(sspec->build_mesh(make_sctx(true, 1.0f, s_hi)));
        const MeshData m_lo = sspec->build_mesh(make_sctx(true, 1.0f, s_lo));
        validate_mesh_clean(m_lo);
        // halo_scale == 0 & tulle_alpha == 0 cleanly omits all CHANNEL F2 halo/sheer verts!
        std::size_t f2_lo = 0u;
        for (const auto& v : m_lo.vertices) {
            if (v.uv.x > 4.5f && v.uv.x <= 5.5f) ++f2_lo;
        }
        CHECK(f2_lo == 0u);

        CharacterStudioController ctrl;
        ctrl.select_character("shiden_empress", nullptr);
        for (int p = 0; p <= 4; ++p) {
            ctrl.apply_pose_preset(p, nullptr);
            validate_mesh_clean(ctrl.posed_mesh());
        }
    }
}

TEST_CASE("Follow-up Fix: SquishSide One-Sided Compression, Range Overrides, Zero Phantom Leg AO, Vespera Bandeau & Mimi Sync") {
    using namespace gp::app;

    // 1. Analytic `SquishSide::AboveOnly` & `SquishSide::BelowOnly`: strictly zero on covered side!
    {
        for (float s_cov : {-0.0001f, -0.004f, -0.015f, -0.035f, -0.08f}) {
            float d = 1.0f, ao = 1.0f;
            skin_comp::detail::eval_squish_profile(
                s_cov, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, d, ao, skin_comp::SquishSide::AboveOnly);
            CHECK(d == 0.0f);
            CHECK(ao == 0.0f);
        }
        float d_rim = 0.0f, ao_rim = 0.0f, d_bulge = 0.0f, ao_bulge = 0.0f, d_far = 0.0f, ao_far = 0.0f;
        skin_comp::detail::eval_squish_profile(0.005f, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, d_rim,   ao_rim,   skin_comp::SquishSide::AboveOnly);
        skin_comp::detail::eval_squish_profile(0.022f, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, d_bulge, ao_bulge, skin_comp::SquishSide::AboveOnly);
        skin_comp::detail::eval_squish_profile(0.060f, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, d_far,   ao_far,   skin_comp::SquishSide::AboveOnly);
        CHECK(d_rim < -0.0020f);
        CHECK(ao_rim > 0.50f);
        CHECK(d_bulge > 0.0008f);
        CHECK(d_far == 0.0f);
        CHECK(ao_far == 0.0f);

        // Symmetric mirror for `BelowOnly`: strictly zero for all s >= 0!
        for (float s_cov : {0.0f, 0.0001f, 0.005f, 0.020f, 0.050f}) {
            float d = 1.0f, ao = 1.0f;
            skin_comp::detail::eval_squish_profile(
                s_cov, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, d, ao, skin_comp::SquishSide::BelowOnly);
            CHECK(d == 0.0f);
            CHECK(ao == 0.0f);
        }
        float db_rim = 0.0f, aob_rim = 0.0f, db_bulge = 0.0f, aob_bulge = 0.0f;
        skin_comp::detail::eval_squish_profile(-0.005f, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, db_rim,   aob_rim,   skin_comp::SquishSide::BelowOnly);
        skin_comp::detail::eval_squish_profile(-0.022f, 0.012f, 0.026f, 0.0045f, 0.45f, 0.40f, db_bulge, aob_bulge, skin_comp::SquishSide::BelowOnly);
        CHECK(db_rim < -0.0020f);
        CHECK(aob_rim > 0.50f);
        CHECK(db_bulge > 0.0007f);
    }

    const bunny_sdf::CharacterGeomParams dg{};

    // 2. Vespera (`nocturne_cord`): zero phantom bare-leg AO when disabled, exact thigh-cord Y alignment,
    //    and adjustable bandeau_top_y / bandeau_bot_y dynamically moving one-sided compression bands!
    {
        const CharacterSpec* vspec = CharacterRegistry::find("nocturne_cord");
        REQUIRE(vspec != nullptr);
        REQUIRE(vspec->custom_params.size() == 8u);
        REQUIRE(vspec->compression_bands.size() == 9u);

        auto build_v = [&](bool on, float gs,
                           std::span<const skin_comp::CompressionBandOverride> ovs = {},
                           std::span<const CharacterCustomParamValue> cps = {}) {
            CharacterBuildContext ctx{};
            ctx.geom = &dg;
            ctx.compression.enabled = on;
            ctx.compression.global_strength = gs;
            ctx.compression.overrides = ovs;
            ctx.compression_bands = vspec->compression_bands;
            ctx.custom_params = cps;
            return vspec->build_mesh(ctx);
        };

        const MeshData v_off = build_v(false, 1.0f);
        const MeshData v_on  = build_v(true,  1.0f);

        // When compression is OFF, EVERY bare-leg / hip skin vertex (y < 0.88) has exact kMoonSkin color (zero phantom AO at 0.870!)
        for (const auto& v : v_off.vertices) {
            if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.88f) {
                CHECK(v.color.x == doctest::Approx(nocturne_cord::detail::kMoonSkin.x));
                CHECK(v.color.y == doctest::Approx(nocturne_cord::detail::kMoonSkin.y));
                CHECK(v.color.z == doctest::Approx(nocturne_cord::detail::kMoonSkin.z));
            }
        }

        // Verify Vespera's rendered black thigh garter cords exist tightly centered around y = 0.655 and y = 0.585 on BOTH legs!
        std::size_t left_top_c = 0u, left_bot_c = 0u, right_top_c = 0u, right_bot_c = 0u;
        for (const auto& v : v_on.vertices) {
            if (v.uv.x > 3.5f && v.uv.x <= 4.5f && v.pos.y > 0.50f && v.pos.y < 0.72f) {
                const bool is_r = (v.pos.x > 0.0f);
                if (std::fabs(v.pos.y - 0.655f) < 0.008f) { if (is_r) ++right_top_c; else ++left_top_c; }
                if (std::fabs(v.pos.y - 0.585f) < 0.008f) { if (is_r) ++right_bot_c; else ++left_bot_c; }
            }
        }
        CHECK(left_top_c  > 60u);
        CHECK(right_top_c > 60u);
        CHECK(left_bot_c  > 60u);
        CHECK(right_bot_c > 60u);

        // Disabling thigh_garter_cords + hip_cord leaves ALL leg skin vertices (y < 0.80) bit-exact untouched!
        const std::array<skin_comp::CompressionBandOverride, 2> no_legs = {{
            {"thigh_garter_cords", false, 1.0f},
            {"hip_cord", false, 1.0f},
        }};
        const MeshData v_nolegs = build_v(true, 1.0f, no_legs);
        for (std::size_t i = 0; i < v_off.vertices.size(); ++i) {
            const auto& v0 = v_off.vertices[i];
            const auto& v1 = v_nolegs.vertices[i];
            if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f && v0.pos.y < 0.80f) {
                CHECK(gp::length(v1.pos - v0.pos) == 0.0f);
                CHECK(v1.color.x == v0.color.x);
                CHECK(v1.color.y == v0.color.y);
                CHECK(v1.color.z == v0.color.z);
            }
        }

        // Dynamic bandeau_top_y / bandeau_bot_y shift their corresponding AboveOnly / BelowOnly compression zones!
        const std::array<skin_comp::CompressionBandOverride, 9> only_btop = {{
            {"neck_cord", false, 1.0f}, {"upper_chest_cord", false, 1.0f},
            {"bandeau_top", true, 1.4f, skin_comp::SquishSide::AboveOnly, true, 1.0f, 1.0f},
            {"bandeau_bot", false, 1.0f}, {"rib_harness_cord", false, 1.0f},
            {"waist_cord", false, 1.0f}, {"hip_cord", false, 1.0f},
            {"thigh_garter_cords", false, 1.0f}, {"arm_cords", false, 1.0f},
        }};
        const std::array<CharacterCustomParamValue, 2> b_hi = {{
            {"bandeau_top_y", 1.280f}, {"bandeau_bot_y", 1.120f},
        }};
        const MeshData v_bdef_off = build_v(false, 1.0f, only_btop);
        const MeshData v_bdef_on  = build_v(true,  1.0f, only_btop);
        const MeshData v_bhi_off  = build_v(false, 1.0f, only_btop, b_hi);
        const MeshData v_bhi_on   = build_v(true,  1.0f, only_btop, b_hi);

        auto centroid_y_disp = [](const MeshData& a, const MeshData& b, float& out_below_max) {
            double wsum = 0.0, ysum = 0.0;
            out_below_max = 0.0f;
            for (std::size_t i = 0; i < a.vertices.size(); ++i) {
                const auto& v0 = a.vertices[i];
                if (v0.uv.x <= 0.5f || v0.uv.x > 1.5f) continue;
                const float d = gp::length(b.vertices[i].pos - v0.pos);
                if (d > 1e-5f) { wsum += d; ysum += d * v0.pos.y; }
                if (v0.pos.y < 1.215f) out_below_max = std::fmax(out_below_max, d);
            }
            return (wsum > 1e-9) ? static_cast<float>(ysum / wsum) : 0.0f;
        };
        float below_def = 0.0f, below_hi = 0.0f;
        const float cy_def = centroid_y_disp(v_bdef_off, v_bdef_on, below_def);
        const float cy_hi  = centroid_y_disp(v_bhi_off,  v_bhi_on,  below_hi);
        CHECK(below_def == 0.0f);         // AboveOnly leaves covered chest below 1.232 strictly untouched!
        CHECK(below_hi  == 0.0f);         // And strictly untouched below 1.280 too!
        CHECK(cy_hi - cy_def > 0.032f);   // Compression band moved cleanly upward with bandeau_top_y!
        for (const auto& v : v_bhi_on.vertices) {
            CHECK(std::isfinite(v.pos.x));
            CHECK(std::isfinite(v.pos.y));
            CHECK(std::isfinite(v.pos.z));
            const float nl = gp::length(v.normal);
            CHECK(nl >= 0.94f);
            CHECK(nl <= 1.06f);
        }
    }

    // 3. Lilith (`succubus_anomaly`): stocking_cuff AboveOnly, garter_straps default OFF (no phantom bare-thigh indent!),
    //    and half_band_w_scale / bulge_span_scale accurately scale the vertical affected range!
    {
        const CharacterSpec* lspec = CharacterRegistry::find("succubus_anomaly");
        REQUIRE(lspec != nullptr);
        REQUIRE(lspec->compression_bands.size() == 5u);
        CHECK(lspec->compression_bands[0].default_side == skin_comp::SquishSide::AboveOnly); // stocking_cuff
        CHECK(lspec->compression_bands[1].default_enabled == false);                         // garter_straps
        CHECK(lspec->compression_bands[2].default_side == skin_comp::SquishSide::AboveOnly); // corset_top

        auto build_l = [&](bool on, float gs, std::span<const skin_comp::CompressionBandOverride> ovs = {}) {
            CharacterBuildContext ctx{};
            ctx.geom = &dg;
            ctx.compression.enabled = on;
            ctx.compression.global_strength = gs;
            ctx.compression.overrides = ovs;
            ctx.compression_bands = lspec->compression_bands;
            return lspec->build_mesh(ctx);
        };

        const MeshData l_off = build_l(false, 1.0f);
        const MeshData l_def = build_l(true,  1.0f);

        // Bare upper thigh (y in [0.69, 0.78]) has ZERO unexplained indentation by default,
        // AND covered stocking skin below cuff (y < 0.568) has ZERO displacement in AboveOnly mode!
        float bare_upper_thigh_d = 0.0f, covered_below_cuff_d = 0.0f, above_cuff_d = 0.0f;
        for (std::size_t i = 0; i < l_off.vertices.size(); ++i) {
            const auto& v0 = l_off.vertices[i];
            if (v0.uv.x <= 0.5f || v0.uv.x > 1.5f) continue;
            const float d = gp::length(l_def.vertices[i].pos - v0.pos);
            if (v0.pos.y >= 0.69f && v0.pos.y <= 0.78f) bare_upper_thigh_d = std::fmax(bare_upper_thigh_d, d);
            if (v0.pos.y < 0.568f) covered_below_cuff_d = std::fmax(covered_below_cuff_d, d);
            if (v0.pos.y >= 0.575f && v0.pos.y <= 0.640f) above_cuff_d = std::fmax(above_cuff_d, d);
        }
        CHECK(bare_upper_thigh_d == 0.0f);
        CHECK(covered_below_cuff_d == 0.0f);
        CHECK(above_cuff_d > 0.0018f);

        // Disabling stocking_cuff leaves all leg skin (y < 0.80) bit-exact identical in position AND color!
        const std::array<skin_comp::CompressionBandOverride, 1> no_cuff = {{{"stocking_cuff", false, 1.0f}}};
        const MeshData l_nocuff = build_l(true, 1.0f, no_cuff);
        for (std::size_t i = 0; i < l_off.vertices.size(); ++i) {
            const auto& v0 = l_off.vertices[i];
            const auto& v1 = l_nocuff.vertices[i];
            if (v0.uv.x > 0.5f && v0.uv.x <= 1.5f && v0.pos.y < 0.80f) {
                CHECK(gp::length(v1.pos - v0.pos) == 0.0f);
                CHECK(v1.color.x == v0.color.x);
                CHECK(v1.color.y == v0.color.y);
                CHECK(v1.color.z == v0.color.z);
            }
        }

        // Tight (0.35x) vs Wide (2.5x/3.0x) half_band_w_scale & bulge_span_scale accurately scales affected Y span!
        const std::array<skin_comp::CompressionBandOverride, 1> tight_ov = {{
            {"stocking_cuff", true, 1.4f, skin_comp::SquishSide::AboveOnly, true, 0.40f, 0.35f},
        }};
        const std::array<skin_comp::CompressionBandOverride, 1> wide_ov = {{
            {"stocking_cuff", true, 1.4f, skin_comp::SquishSide::AboveOnly, true, 2.20f, 3.00f},
        }};
        const MeshData l_tight = build_l(true, 1.0f, tight_ov);
        const MeshData l_wide  = build_l(true, 1.0f, wide_ov);
        auto leg_disp_span = [&](const MeshData& m_cmp) {
            float ymin = 1e9f, ymax = -1e9f;
            for (std::size_t i = 0; i < l_off.vertices.size(); ++i) {
                const auto& v0 = l_off.vertices[i];
                if (v0.uv.x <= 0.5f || v0.uv.x > 1.5f || v0.pos.y >= 0.80f) continue;
                const auto& v1 = m_cmp.vertices[i];
                CHECK(std::isfinite(v1.pos.x));
                const float nl = gp::length(v1.normal);
                CHECK(nl >= 0.94f);
                CHECK(nl <= 1.06f);
                if (gp::length(v1.pos - v0.pos) > 1e-4f) {
                    ymin = std::fmin(ymin, v0.pos.y);
                    ymax = std::fmax(ymax, v0.pos.y);
                }
            }
            return (ymax > ymin) ? (ymax - ymin) : 0.0f;
        };
        const float sp_tight = leg_disp_span(l_tight);
        const float sp_wide  = leg_disp_span(l_wide);
        CHECK(sp_tight > 0.005f);
        CHECK(sp_wide > sp_tight * 2.2f);
    }

    // 4. Mimi (`coser_neko_idol`) tube-top compression bands & AnimeBunnyGirl default SquishSide modes!
    {
        const CharacterSpec* mspec = CharacterRegistry::find("coser_neko_idol");
        REQUIRE(mspec != nullptr);
        REQUIRE(mspec->compression_bands.size() == 2u);
        CHECK(mspec->compression_bands[0].default_side == skin_comp::SquishSide::AboveOnly);
        CHECK(mspec->compression_bands[1].default_side == skin_comp::SquishSide::BelowOnly);

        const std::array<skin_comp::CompressionBandOverride, 2> only_mtop = {{
            {"tube_top_rim", true, 1.5f, skin_comp::SquishSide::AboveOnly, true, 1.0f, 1.0f},
            {"tube_bot_rim", false, 1.0f},
        }};
        auto build_m = [&](bool on, float top_y) {
            const std::array<CharacterCustomParamValue, 1> cps = {{{"tube_top_y", top_y}}};
            CharacterBuildContext ctx{};
            ctx.geom = &dg;
            ctx.compression.enabled = on;
            ctx.compression.global_strength = 1.0f;
            ctx.compression.overrides = only_mtop;
            ctx.compression_bands = mspec->compression_bands;
            ctx.custom_params = cps;
            return mspec->build_mesh(ctx);
        };
        const MeshData m_def_off = build_m(false, 1.210f);
        const MeshData m_def_on  = build_m(true,  1.210f);
        const MeshData m_hi_off  = build_m(false, 1.265f);
        const MeshData m_hi_on   = build_m(true,  1.265f);
        auto m_cy = [](const MeshData& a, const MeshData& b, float covered_y) {
            double ws = 0.0, ys = 0.0;
            float cov_max = 0.0f;
            for (std::size_t i = 0; i < a.vertices.size(); ++i) {
                const auto& v0 = a.vertices[i];
                if (v0.uv.x <= 0.5f || v0.uv.x > 1.5f) continue;
                const float d = gp::length(b.vertices[i].pos - v0.pos);
                if (d > 1e-5f) { ws += d; ys += d * v0.pos.y; }
                if (v0.pos.y < covered_y) cov_max = std::fmax(cov_max, d);
            }
            CHECK(cov_max == 0.0f);
            return (ws > 1e-9) ? static_cast<float>(ys / ws) : 0.0f;
        };
        const float mcy_def = m_cy(m_def_off, m_def_on, 1.205f);
        const float mcy_hi  = m_cy(m_hi_off,  m_hi_on,  1.260f);
        CHECK(mcy_hi - mcy_def > 0.035f);

        // AnimeBunnyGirl: bodysuit_top = AboveOnly, bodysuit_legs = BelowOnly, default_enabled = false!
        const CharacterSpec* bspec = CharacterRegistry::find("anime_straight_drop");
        REQUIRE(bspec != nullptr);
        REQUIRE(bspec->compression_bands.size() == 2u);
        CHECK(bspec->compression_bands[0].default_side == skin_comp::SquishSide::AboveOnly);
        CHECK(bspec->compression_bands[0].default_enabled == false);
        CHECK(bspec->compression_bands[1].default_side == skin_comp::SquishSide::BelowOnly);
        CHECK(bspec->compression_bands[1].default_enabled == false);

        // CharacterStudioController JSON round-trip for side + half_band_w_scale + bulge_span_scale!
        CharacterStudioController ctrl;
        ctrl.select_character("succubus_anomaly", nullptr);
        ctrl.set_compression_params_json(
            R"({"enabled":true,"global_strength":1.25,"bands":{"stocking_cuff":{"enabled":true,"strength":1.6,"side":"both","half_band_w_scale":1.8,"bulge_span_scale":2.4}}})",
            nullptr);
        const auto st = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        REQUIRE(!st.is_discarded());
        const auto& sc = st["compression"]["bands"]["stocking_cuff"];
        CHECK(sc["side"].get<std::string>() == "both");
        CHECK(sc["half_band_w_scale"].get<float>() == doctest::Approx(1.8f));
        CHECK(sc["bulge_span_scale"].get<float>() == doctest::Approx(2.4f));
        ctrl.reset_compression(nullptr);
        const auto st_rst = nlohmann::json::parse(ctrl.stats_json(), nullptr, false);
        CHECK(st_rst["compression"]["bands"]["stocking_cuff"]["side"].get<std::string>() == "above");
        CHECK(st_rst["compression"]["bands"]["stocking_cuff"]["half_band_w_scale"].get<float>() == doctest::Approx(1.0f));
        CHECK(st_rst["compression"]["bands"]["stocking_cuff"]["bulge_span_scale"].get<float>() == doctest::Approx(1.0f));
    }
}






