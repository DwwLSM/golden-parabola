// =============================================================================
// tests/test_gameplay.cpp — Headless Physics, Fluid, State-Machine & 9-Topology
//   Walkability Invariants (Pure core/* headers only — zero app/mesh includes!)
// =============================================================================
#define DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
#include <doctest.h>

#include "core/acoustics.hpp"
#include "core/exterior_venue.hpp"
#include "core/floor_plan.hpp"
#include "core/fluid_sim.hpp"
#include "core/game_session.hpp"
#include "core/prng.hpp"
#include "core/run_generator.hpp"
#include "core/urinal_sdf.hpp"

#include <cmath>
#include <cstddef>
#include <string>

TEST_CASE("Gameplay: Urinal SDF anti-tunneling & hit zone classification") {
    const gp::UrinalSdfParams u{};

    // High-speed segment (15 m/s * 1/120s step) aimed straight at porcelain back wall
    const auto hit_back = gp::sdf::intersect_segment(
        u, {0.0f, 0.78f, -0.35f}, {0.0f, 0.78f, -0.65f},
        {0.0f, 0.0f, -1.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_back.hit);
    CHECK(hit_back.point.z >= u.back_wall_z - 0.06f);
    CHECK(hit_back.zone == gp::HitZone::SilentSide);

    // Water pit direct vertical hit (with and without active acoustic masking bonus ring)
    const gp::Vec3 wp0{0.0f, 0.60f, -0.37f};
    const gp::Vec3 wp1{0.0f, 0.42f, -0.37f};
    const auto hit_pit = gp::sdf::intersect_segment(u, wp0, wp1, {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_pit.hit);
    CHECK(hit_pit.zone == gp::HitZone::WaterPit);

    const auto hit_bonus = gp::sdf::intersect_segment(u, wp0, wp1, {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, true);
    REQUIRE(hit_bonus.hit);
    CHECK(hit_bonus.zone == gp::HitZone::BonusRing);

    // Floor spill outside urinal
    const auto hit_floor = gp::sdf::intersect_segment(
        u, {0.45f, 0.10f, 0.10f}, {0.45f, -0.05f, 0.10f},
        {0.0f, -1.0f, 0.0f}, u.fly_center, u.fly_radius, false);
    REQUIRE(hit_floor.hit);
    CHECK(hit_floor.zone == gp::HitZone::FloorOut);
}

TEST_CASE("Gameplay: Fluid conservation, pressure non-negativity & acoustics masking") {
    const gp::GameConfig cfg = gp::make_default_config();
    const auto& water = *cfg.find_drink("tap_water");

    // 1. Smooth tail S_tail & non-negative pressure even during HiccupPulsingStream
    gp::FluidSimulator sim;
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel,
              static_cast<uint32_t>(gp::AnomalyBit::HiccupPulsingStream), 0.25f, 1234ULL);
    CHECK(sim.compute_smooth_tail(0.029f) == doctest::Approx(0.0f));
    CHECK(sim.compute_smooth_tail(0.075f) > 0.4f);
    CHECK(sim.compute_smooth_tail(0.075f) < 0.6f);
    CHECK(sim.compute_smooth_tail(0.13f) == doctest::Approx(1.0f));

    std::size_t neg_pressure = 0u;
    for (int i = 0; i <= 500; ++i) {
        const float tau = 1.0f - static_cast<float>(i) / 500.0f;
        const float t = static_cast<float>(i) * 0.05f;
        if (sim.compute_pressure(tau, t, 1.0f) < 0.0f) ++neg_pressure;
    }
    CHECK(neg_pressure == 0u);

    // 2. MorningSplitStream exact total volume conservation
    sim.reset(cfg.urinal_sdf, water, cfg.desktop_feel,
              static_cast<uint32_t>(gp::AnomalyBit::MorningSplitStream), 0.0f, 999ULL);
    gp::AcousticParams ap{};
    gp::AcousticMaskingScheduler::MaskingQuery no_mask{};
    gp::FluidStepInput in{};
    in.aim_pitch = -0.18f;
    in.split_yaw_offset = 0.12f;
    for (int i = 0; i < 240; ++i) (void)sim.step(in, ap, no_mask);

    CHECK(sim.primary_chain().active_count > 5u);
    CHECK(sim.secondary_chain().active_count > 5u);
    CHECK(sim.primary_volume_emitted() + sim.secondary_volume_emitted() ==
          doctest::Approx(sim.total_volume_emitted()).epsilon(1e-5));
    CHECK(sim.secondary_volume_emitted() > 0.0f);

    // 3. ReversedExhaustFan lateral deflection vs still air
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
    CHECK(std::fabs(sim_wind.primary_chain().impact.point.x - sim_calm.primary_chain().impact.point.x) > 0.015f);

    // 4. Acoustics: grazing SilentSide vs WaterPit vs Active Masking
    const auto quiet = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.22f, gp::HitZone::SilentSide, no_mask, false);
    const auto loud  = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.96f, gp::HitZone::WaterPit, no_mask, false);
    gp::AcousticMaskingScheduler::MaskingQuery full_mask{1.0f, gp::MaskingPhase::Active, gp::MaskingSource::HandDryer};
    const auto masked = gp::compute_acoustics(ap, 3.0f, 3.6f, 0.96f, gp::HitZone::BonusRing, full_mask, false);

    CHECK(loud.raw_db - quiet.raw_db >= 14.0f);
    CHECK(masked.raw_db >= 65.0f);
    CHECK(masked.penalized_db <= 40.0f);
    CHECK(masked.raw_db - masked.penalized_db >= 35.0f);
}

TEST_CASE("Gameplay: Compact state-machine loop crash-safety & round-generator invariants") {
    const gp::GameConfig cfg = gp::make_default_config();

    // 1. Round generator determinism, budget cap, conflict exclusion & safe urinal guarantee
    CHECK(gp::compute_round_budget(1) == 2);
    CHECK(gp::compute_round_budget(7) == 10);
    CHECK(gp::compute_round_budget(50) == 10);

    const auto r1 = gp::generate_round(cfg, 88421ULL, 5u, false, 1u);
    const auto r2 = gp::generate_round(cfg, 88421ULL, 5u, false, 1u);
    CHECK(r1.urinal_count == r2.urinal_count);
    CHECK(r1.safe_urinal_index == r2.safe_urinal_index);
    CHECK(r1.global_anomalies == r2.global_anomalies);

    std::size_t gen_violations = 0u;
    for (uint32_t k = 1; k <= 40; ++k) {
        const auto rnd = gp::generate_round(cfg, 1000ULL + k * 37ULL, (k % 12u) + 1u);
        if (rnd.urinal_count < 2u || rnd.urinal_count > 6u || rnd.safe_urinal_index >= rnd.urinal_count) {
            ++gen_violations;
            continue;
        }
        int safe_count = 0;
        for (const auto& u : rnd.urinals) {
            if (u.is_safe_urinal) {
                ++safe_count;
                if (u.local_anomalies != 0u) ++gen_violations;
            }
            const gp::AnomalyMask comb = rnd.global_anomalies | u.local_anomalies;
            if (gp::has_anomaly(comb, gp::AnomalyBit::OverpressuredHold) &&
                gp::has_anomaly(comb, gp::AnomalyBit::HiccupPulsingStream)) ++gen_violations;
            if (gp::has_anomaly(comb, gp::AnomalyBit::ChattyBossNeighbor) &&
                gp::has_anomaly(comb, gp::AnomalyBit::SideEyePeeker)) ++gen_violations;
        }
        if (safe_count < 1) ++gen_violations;
    }
    CHECK(gen_violations == 0u);

    // Share query round-trip
    const std::string q = gp::format_share_query(1u, 88421ULL, "sparkling_soda");
    const auto parsed = gp::parse_share_query(q);
    CHECK(parsed.rule_version == 1u);
    CHECK(parsed.has_seed);
    CHECK(parsed.seed == 88421ULL);
    CHECK(parsed.drink_id == "sparkling_soda");

    // 2. Compact 4-round state-machine stress loop (Desktop + Touch + PointerLock pause/resume)
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{});

    uint32_t ended_rounds = 0u;
    uint32_t completed_exhibitions = 0u;
    bool tested_pointer_pause = false;

    for (uint32_t r = 0; r < 4u; ++r) {
        const gp::InputMode mode = (r % 2u == 0u) ? gp::InputMode::Desktop : gp::InputMode::Touch;
        uint8_t target_slot = sess.current_round().safe_urinal_index;
        if (r % 3u == 1u) {
            const uint8_t cand = static_cast<uint8_t>((target_slot + 1u) % sess.current_round().urinal_count);
            if (sess.current_round().urinals[cand].condition != gp::UrinalCondition::OutOfOrder) {
                target_slot = cand;
            }
        }

        gp::SemanticInputFrame click_in{};
        click_in.mode = mode;
        click_in.clicked_urinal_index = static_cast<int8_t>(target_slot);
        click_in.rush_pressed = true;
        (void)sess.update(1.0f / 60.0f, click_in);

        for (int tick = 0; tick < 3600; ++tick) {
            gp::SemanticInputFrame f{};
            f.mode = mode;
            const auto& sn = sess.snapshot();

            if (sn.beat == gp::GameBeat::Aiming) {
                if (!tested_pointer_pause) {
                    gp::SemanticInputFrame lost{};
                    lost.pointer_lock_lost = true;
                    (void)sess.update(1.0f / 60.0f, lost);
                    CHECK(sess.snapshot().beat == gp::GameBeat::PausedPointerLost);
                    sess.resume_from_pause();
                    CHECK(sess.snapshot().beat == gp::GameBeat::Aiming);
                    tested_pointer_pause = true;
                }
                const bool masking_on = (sn.acoustics.masking_phase == gp::MaskingPhase::Active);
                const bool split_on = gp::has_anomaly(sn.active_anomalies, gp::AnomalyBit::MorningSplitStream);
                const float desired_yaw = masking_on ? 0.0f : (split_on ? 0.0f : 0.23f);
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
                if ((r % 2u == 0u) && !sn.hands_washed) sess.interact_sink();
                else (void)sess.interact_lobby_door();
            } else if (sn.beat == gp::GameBeat::ExitFaucet) {
                f.pulse_pressed = (tick % 10 == 0);
            } else if (sn.beat == gp::GameBeat::ExitStealthWash) {
                if (!sn.stealth_passerby_looking) f.pulse_pressed = (tick % 8 == 0);
            } else if (sn.beat == gp::GameBeat::ExitDoor) {
                if (sn.door_is_push) f.pulse_pressed = true;
                else f.secondary_pressed = true;
            } else if (sn.beat == gp::GameBeat::ExhibitionSummary) {
                ++completed_exhibitions;
                ++ended_rounds;
                break;
            } else if (sn.beat == gp::GameBeat::CringeEnding || sn.beat == gp::GameBeat::WeddingEnding) {
                ++ended_rounds;
                break;
            }

            (void)sess.update(1.0f / 60.0f, f);
        }

        sess.advance_to_next_round();
    }

    CHECK(tested_pointer_pause);
    CHECK(ended_rounds == 4u);
    CHECK(completed_exhibitions >= 3u);
}

TEST_CASE("Gameplay: 9-topology floor plan & doorway exterior walkability bounds") {
    const char* themes[3] = {
        "institutional_office_v1",
        "retro_school_90s_v1",
        "cyber_nightclub_v1"
    };

    std::size_t topo_violations = 0u;
    std::size_t doorway_violations = 0u;

    for (int k = 0; k < static_cast<int>(gp::FloorPlanKind::Count); ++k) {
        gp::Pcg32 rng(123456ULL + static_cast<uint64_t>(k) * 7919ULL, 0xA1B2C3D4ULL);
        const gp::FloorPlanSpec fp = gp::build_floor_plan_spec(static_cast<gp::FloorPlanKind>(k), rng, 4u);

        const gp::Vec3 look_fwd{std::sin(fp.spawn_yaw), 0.0f, -std::cos(fp.spawn_yaw)};
        const gp::Vec3 ahead = fp.spawn_pos + look_fwd * 0.75f;
        if (!fp.is_point_walkable(fp.spawn_pos.x, fp.spawn_pos.z)) ++topo_violations;
        if (!fp.is_point_walkable(ahead.x, ahead.z, 0.25f, 0.10f)) ++topo_violations;
        if (fp.urinal_count < 2u || fp.ceiling_spot_count < 3u) ++topo_violations;
        for (uint8_t ui = 0; ui < fp.urinal_count; ++ui) {
            const gp::Vec3 st = fp.urinal_stand_pos(ui, 0.34f, 1.60f);
            if (!fp.is_point_walkable(st.x, st.z, 0.28f, 0.14f)) ++topo_violations;
        }
        for (uint8_t ci = 0; ci < fp.ceiling_spot_count; ++ci) {
            if (!fp.is_under_valid_ceiling(fp.ceiling_spots[ci].x, fp.ceiling_spots[ci].z)) ++topo_violations;
        }

        // Verify open/closed doorway crossing across all 3 exterior venues
        const gp::Vec3 inside_pt  = fp.door_pose.to_world({0.0f, 1.62f, -0.45f});
        const gp::Vec3 thresh_pt  = fp.door_pose.to_world({0.0f, 1.62f,  0.15f});
        const gp::Vec3 outside_pt = fp.door_pose.to_world({0.0f, 1.62f,  1.25f});
        for (const char* th_id : themes) {
            const gp::ExteriorVenueSpec ev = gp::build_exterior_venue_spec(th_id);
            if (!ev.is_world_walkable(fp, true, inside_pt.x, inside_pt.z) ||
                !ev.is_world_walkable(fp, true, thresh_pt.x, thresh_pt.z) ||
                !ev.is_world_walkable(fp, true, outside_pt.x, outside_pt.z)) {
                ++doorway_violations;
            }
            const gp::Vec3 blocked = ev.resolve_combined_walk(fp, false, inside_pt, thresh_pt);
            const gp::Vec3 crossed = ev.resolve_combined_walk(fp, true,  inside_pt, thresh_pt);
            const gp::Vec3 returned = ev.resolve_combined_walk(fp, true, thresh_pt, inside_pt);
            if (fp.door_pose.to_local(blocked).z > 0.02f ||
                fp.door_pose.to_local(crossed).z <= 0.02f ||
                fp.door_pose.to_local(returned).z >= 0.0f) {
                ++doorway_violations;
            }
        }
    }
    CHECK(topo_violations == 0u);
    CHECK(doorway_violations == 0u);

    // L-Shaped blind corner cutout strictly non-walkable; CenterIsland solid core blocked with 360-deg loop
    {
        gp::Pcg32 rng(777ULL, 999ULL);
        const gp::FloorPlanSpec lfp = gp::build_floor_plan_spec(gp::FloorPlanKind::LShaped, rng, 4u);
        CHECK(lfp.zone_count == 2u);
        CHECK(!lfp.is_point_walkable(1.60f, 4.20f));
        CHECK(!lfp.is_under_valid_ceiling(1.60f, 4.20f));

        gp::Pcg32 rng2(888ULL, 111ULL);
        const gp::FloorPlanSpec cifp = gp::build_floor_plan_spec(gp::FloorPlanKind::CenterIsland, rng2, 5u);
        CHECK(cifp.has_center_island);
        CHECK(!cifp.is_point_walkable(0.0f, 0.0f));
        CHECK(cifp.is_point_walkable(-2.75f, 0.0f));
        CHECK(cifp.is_point_walkable( 2.75f, 0.0f));
    }
}

TEST_CASE("Gameplay: Probabilistic 2D anomaly (Option A + B) & expanded Urban Circuit shops") {
    // 1. Fresh baseline exact 0.0 & monotonic sub-100% Option A round roll across Monte Carlo sample
    {
        gp::Probabilistic2dController p0{};
        p0.reset_for_round(88421ULL, 1u, 0.0f);
        CHECK(!p0.round_2d_active);
        CHECK(p0.current_mix == doctest::Approx(0.0f));
        for (int i = 0; i < 600; ++i) {
            p0.step(0.1f, 0.0f, 1.0f, 0.0f, gp::Npr2dOverrideMode::Auto);
        }
        CHECK(p0.current_mix == doctest::Approx(0.0f));

        int active_05 = 0;
        int active_10 = 0;
        constexpr int kSamples = 200;
        for (int s = 0; s < kSamples; ++s) {
            gp::Probabilistic2dController c5{}, c10{};
            c5.reset_for_round(10000ULL + static_cast<uint64_t>(s) * 997ULL, static_cast<uint32_t>(s + 1), 0.50f);
            c10.reset_for_round(10000ULL + static_cast<uint64_t>(s) * 997ULL, static_cast<uint32_t>(s + 1), 1.00f);
            if (c5.round_2d_active) ++active_05;
            if (c10.round_2d_active) ++active_10;
        }
        CHECK(active_05 > 35);
        CHECK(active_05 < 110);
        CHECK(active_10 > active_05);
        CHECK(active_10 < kSamples); // Strictly below 100% (max 80% cap leaves normal 3D rounds!)

        // 2. Option B intermittent slip triggers and recovers cleanly back to 3D on a Normal-3D round
        gp::Probabilistic2dController ep{};
        uint64_t normal_seed = 1ULL;
        for (uint64_t s = 1ULL; s < 100ULL; ++s) {
            ep.reset_for_round(s * 7919ULL, 1u, 0.70f);
            if (!ep.round_2d_active) {
                normal_seed = s * 7919ULL;
                break;
            }
        }
        ep.reset_for_round(normal_seed, 1u, 0.70f);
        REQUIRE(!ep.round_2d_active);
        bool saw_2d_slip = false;
        bool recovered_to_3d = false;
        for (int step = 0; step < 1200; ++step) {
            ep.step(0.1f, 0.70f, 0.35f, 0.0f, gp::Npr2dOverrideMode::Auto);
            if (ep.current_mix >= 0.45f) saw_2d_slip = true;
            if (saw_2d_slip && ep.current_mix <= 0.005f) {
                recovered_to_3d = true;
                break;
            }
        }
        CHECK(saw_2d_slip);
        CHECK(recovered_to_3d);

        // Dawn Ascension always clears npr_2d_mix immediately
        ep.step(0.1f, 1.0f, 1.0f, 1.0f, gp::Npr2dOverrideMode::Force2D);
        CHECK(ep.current_mix == doctest::Approx(0.0f));
    }

    // 3. Expanded Urban Circuit bounds, 8 enterable shops, street-to-interior reachability, pickups & clues
    const gp::ExteriorVenueSpec ev = gp::build_exterior_venue_spec("urban_circuit_v1");
    CHECK(ev.kind == gp::ExteriorVenueKind::UrbanCircuit);
    CHECK(ev.pickup_count == 16u);
    CHECK(ev.ceiling_y >= 150.0f);

    // Car spawn & Exit 8 ramp valid; car strictly excluded from all 8 shop interiors!
    gp::ArcadeRaceCar car{};
    car.reset_to_spawn();
    CHECK(car.is_drivable_point(car.local_pos.x, car.local_pos.z));
    CHECK(car.is_drivable_point(0.0f, gp::urban_layout::kExit8TriggerZ));
    CHECK(gp::urban_layout::sample_exit8_ramp_y(0.0f, gp::urban_layout::kExit8RampEnd.z) ==
          doctest::Approx(gp::urban_layout::kExit8RampEnd.y));

    // Verify all 8 enterable shops are cleanly walkable from street through portal into interior
    std::size_t shop_violations = 0u;
    for (const auto& sh : gp::urban_layout::kUrbanShops) {
        if (!ev.is_local_walkable(sh.street_probe.x, sh.street_probe.z)) ++shop_violations;
        if (!ev.is_local_walkable(sh.interior_probe.x, sh.interior_probe.z)) ++shop_violations;
        if (car.is_drivable_point(sh.interior_probe.x, sh.interior_probe.z)) ++shop_violations;
        // Walk linearly in small steps from street_probe to interior_probe via doorway portal (zero collision trap!)
        for (int s = 0; s <= 16; ++s) {
            const float t = static_cast<float>(s) / 16.0f;
            const float wx = gp::lerp_f(sh.street_probe.x, sh.interior_probe.x, t);
            const float wz = gp::lerp_f(sh.street_probe.z, sh.interior_probe.z, t);
            if (!ev.is_local_walkable(wx, wz)) {
                ++shop_violations;
                break;
            }
        }
    }
    CHECK(shop_violations == 0u);

    // Verify every shop pickup lies inside a shop zone AND within <= 2.2m of a walkable interior standing point
    std::size_t pickup_violations = 0u;
    for (uint8_t pi = 0u; pi < ev.pickup_count; ++pi) {
        const auto& pk = ev.pickups[pi];
        bool in_shop = false;
        for (const auto& sh : gp::urban_layout::kUrbanShops) {
            if (pk.local_pos.x >= sh.min_x && pk.local_pos.x <= sh.max_x &&
                pk.local_pos.z >= sh.min_z && pk.local_pos.z <= sh.max_z) {
                in_shop = true;
                break;
            }
        }
        bool reachable = false;
        for (int dx = -4; dx <= 4 && !reachable; ++dx) {
            for (int dz = -4; dz <= 4 && !reachable; ++dz) {
                const float sx = pk.local_pos.x + static_cast<float>(dx) * 0.45f;
                const float sz = pk.local_pos.z + static_cast<float>(dz) * 0.45f;
                const float dist = std::hypot(sx - pk.local_pos.x, sz - pk.local_pos.z);
                if (dist <= 2.2f && ev.is_local_walkable(sx, sz)) {
                    reachable = true;
                }
            }
        }
        if (!in_shop || !reachable) ++pickup_violations;
    }
    CHECK(pickup_violations == 0u);

    // Verify all 7 Urban Clues are finite, inside expanded district bounds & inspectable from walkable floor
    std::size_t clue_violations = 0u;
    for (const auto& cl : gp::kUrbanClues) {
        const gp::Vec3 p = cl.local_pos;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
            ++clue_violations;
            continue;
        }
        if (p.x < gp::urban_layout::kDistrictMinX - 2.0f || p.x > gp::urban_layout::kDistrictMaxX + 2.0f ||
            p.z < gp::urban_layout::kDistrictMinZ || p.z > gp::urban_layout::kDistrictMaxZ) {
            ++clue_violations;
            continue;
        }
        bool nearby_walkable = false;
        const float floor_guess = (p.y > 3.5f) ? 4.80f : 0.0f;
        for (int dx = -4; dx <= 4 && !nearby_walkable; ++dx) {
            for (int dz = -4; dz <= 4 && !nearby_walkable; ++dz) {
                const float sx = p.x + static_cast<float>(dx) * 0.65f;
                const float sz = p.z + static_cast<float>(dz) * 0.65f;
                float out_y = 0.0f;
                if (ev.query_local_floor_y(sx, sz, floor_guess, out_y)) {
                    nearby_walkable = true;
                }
            }
        }
        if (!nearby_walkable) ++clue_violations;
    }
    CHECK(clue_violations == 0u);

    // Verify all 7 Seven Deadly Sins Ghost Girl haunting anchors are finite, inside district bounds,
    // dormant at anomaly_level == 0.0, and manifest cleanly at peak anomaly_level == 0.90 & ForceAll!
    std::size_t haunt_violations = 0u;
    for (const auto& hs : gp::urban_layout::kSinHauntSpots) {
        const gp::Vec3 p = hs.local_pos;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
            ++haunt_violations;
            continue;
        }
        if (p.x < gp::urban_layout::kDistrictMinX - 2.0f || p.x > gp::urban_layout::kDistrictMaxX + 2.0f ||
            p.z < gp::urban_layout::kDistrictMinZ || p.z > gp::urban_layout::kDistrictMaxZ) {
            ++haunt_violations;
        }
    }
    CHECK(haunt_violations == 0u);

    {
        gp::GameSession sess;
        sess.init(gp::make_default_config(), gp::SaveData{});
        sess.select_theme("urban_circuit_v1");
        CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.0f));
        CHECK(sess.snapshot().active_sin_ghost_count == 0u);
        CHECK(!sess.snapshot().succubus_present);

        sess.set_debug_anomaly_level(0.90f);
        CHECK(sess.snapshot().active_sin_ghost_count == 7u);
        CHECK(sess.snapshot().succubus_present);

        sess.set_debug_haunt_override(gp::HauntOverrideMode::ForceNone);
        CHECK(sess.snapshot().active_sin_ghost_count == 0u);
        CHECK(!sess.snapshot().succubus_present);

        sess.set_debug_haunt_override(gp::HauntOverrideMode::ForceAll);
        CHECK(sess.snapshot().active_sin_ghost_count == 7u);
        CHECK(sess.snapshot().succubus_present);
    }
}
