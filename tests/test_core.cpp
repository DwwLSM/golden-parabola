// =============================================================================
// tests/test_core.cpp — Core Determinism, Config/i18n, Save Compat & Dev Console
//   (Pure headless core headers only — zero app/mesh/venue includes!)
// =============================================================================
#define DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS
#include <doctest.h>

#include "core/ad_service.hpp"
#include "core/config_loader.hpp"
#include "core/dev_console.hpp"
#include "core/game_session.hpp"
#include "core/prng.hpp"
#include "core/save_system.hpp"

#include <cstddef>
#include <string>

#ifndef GP_ASSETS_DIR
#define GP_ASSETS_DIR "assets"
#endif

TEST_CASE("Core: PRNG bit-exact determinism & Daily Seed stability") {
    gp::Pcg32 a(88421ULL, 1ULL);
    gp::Pcg32 b(88421ULL, 1ULL);
    std::size_t mismatches = 0u;
    for (int i = 0; i < 1000; ++i) {
        if (a.next_u32() != b.next_u32()) ++mismatches;
    }
    CHECK(mismatches == 0u);

    gp::Pcg32 c(42ULL, 7ULL);
    int buckets[5]{};
    std::size_t out_of_range = 0u;
    for (int i = 0; i < 5000; ++i) {
        const uint32_t v = c.next_bounded(5u);
        if (v >= 5u) ++out_of_range;
        else buckets[v]++;
    }
    CHECK(out_of_range == 0u);
    std::size_t bad_buckets = 0u;
    for (int cnt : buckets) {
        if (cnt <= 800 || cnt >= 1200) ++bad_buckets;
    }
    CHECK(bad_buckets == 0u);

    const uint64_t d1 = gp::compute_daily_seed(2026, 12, 22);
    const uint64_t d2 = gp::compute_daily_seed(2026, 12, 22);
    const uint64_t d3 = gp::compute_daily_seed(2026, 12, 23);
    CHECK(d1 == d2);
    CHECK(d1 != d3);
}

TEST_CASE("Core: Data-driven JSON_NOEXCEPTION config & i18n loading") {
    auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const auto& cfg = cfg_res.value();

    CHECK(cfg.drinks.size() == 5u);
    CHECK(cfg.anomalies.size() == 15u);
    CHECK(cfg.desktop_feel.fair_tag == "[Desktop]");
    CHECK(cfg.touch_feel.fair_tag == "[Touch]");
    CHECK(cfg.touch_feel.silent_incidence_max_deg > cfg.desktop_feel.silent_incidence_max_deg);

    // Every anomaly maps to a unique valid AnomalyBit
    gp::AnomalyMask all_bits = 0u;
    std::size_t dup_or_none = 0u;
    for (const auto& a : cfg.anomalies) {
        if (a.bit == gp::AnomalyBit::None || (all_bits & static_cast<uint32_t>(a.bit)) != 0u) {
            ++dup_or_none;
        }
        all_bits |= static_cast<uint32_t>(a.bit);
    }
    CHECK(dup_or_none == 0u);
    CHECK(all_bits == ((1u << 15u) - 1u));

    // All 3 locales load cleanly
    for (const char* loc : {"zh-CN", "zh-TW", "en-US"}) {
        auto loc_res = gp::load_localization(GP_ASSETS_DIR, loc);
        REQUIRE(loc_res.has_value());
        CHECK(loc_res.value().size() >= 40u);
    }

    // Malformed save JSON returns clean error without throwing
    CHECK(!gp::deserialize_save_json("{ broken json !!!").has_value());
}

TEST_CASE("Core: Save migration v0->v1 & backward-compatible JSON round-trip") {
    const std::string legacy_v0 =
        R"({"save_version":0,"coins":120,"high_score":9800,"settings":{"portrait_preview":true}})";
    auto migrated = gp::deserialize_save_json(legacy_v0);
    REQUIRE(migrated.has_value());
    CHECK(migrated.value().save_version == gp::kCurrentSaveVersion);
    CHECK(migrated.value().dignity_coins == 120);
    CHECK(migrated.value().best_score_desktop == 9800);
    CHECK(migrated.value().has_drink("tap_water"));
    CHECK(migrated.value().settings.portrait_preview);

    migrated.value().discover_anomaly("morning_split_stream");
    const std::string dumped = gp::serialize_save_json(migrated.value());
    auto reloaded = gp::deserialize_save_json(dumped);
    REQUIRE(reloaded.has_value());
    REQUIRE(reloaded.value().discovered_anomaly_ids.size() == 1u);
    CHECK(reloaded.value().discovered_anomaly_ids[0] == "morning_split_stream");
    CHECK(reloaded.value().settings.portrait_preview);
}

TEST_CASE("Core: Dev Console command parser & safety bounds") {
    const auto cfg_res = gp::load_game_config_from_dir(GP_ASSETS_DIR);
    REQUIRE(cfg_res.has_value());
    const gp::GameConfig& cfg = cfg_res.value();

    gp::PortalStubAdService ads(cfg.ads, false);
    gp::GameSession sess;
    sess.init(cfg, gp::SaveData{}, &ads);

    const auto r_help = gp::execute_dev_command(sess, "help");
    CHECK(r_help.ok);
    CHECK(r_help.output.find("anomaly") != std::string::npos);
    CHECK(!gp::execute_dev_command(sess, "   ").ok);

    // Anomaly override, upper clamp, malformed arg rejection & auto reset
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.0f));
    CHECK(sess.snapshot().npr_2d_mix == doctest::Approx(0.0f));

    CHECK(gp::execute_dev_command(sess, "anomaly 0.70").ok);
    CHECK(sess.is_debug_anomaly_overridden());
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.70f));

    CHECK(gp::execute_dev_command(sess, "npr2d force_2d").ok);
    CHECK(sess.snapshot().npr_2d_mix == doctest::Approx(1.0f));
    CHECK(gp::execute_dev_command(sess, "npr2d force_3d").ok);
    CHECK(sess.snapshot().npr_2d_mix == doctest::Approx(0.0f));
    CHECK(!gp::execute_dev_command(sess, "npr2d invalid_mode").ok);
    CHECK(gp::execute_dev_command(sess, "npr2d auto").ok);

    CHECK(gp::execute_dev_command(sess, "anomaly 2.5").ok);
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(1.0f));
    CHECK(!gp::execute_dev_command(sess, "anomaly notanumber").ok);

    CHECK(gp::execute_dev_command(sess, "anomaly auto").ok);
    CHECK(!sess.is_debug_anomaly_overridden());
    CHECK(sess.snapshot().anomaly_level == doctest::Approx(0.0f));
    CHECK(sess.snapshot().npr_2d_mix == doctest::Approx(0.0f));

    // Venue switching, invalid venue rejection & vehicle toggle
    CHECK(gp::execute_dev_command(sess, "venue urban").ok);
    CHECK(sess.snapshot().exterior_venue_kind == gp::ExteriorVenueKind::UrbanCircuit);
    CHECK(!gp::execute_dev_command(sess, "venue mars_base").ok);

    CHECK(gp::execute_dev_command(sess, "car").ok);
    CHECK(sess.snapshot().in_vehicle);
    CHECK(gp::execute_dev_command(sess, "car").ok);
    CHECK(!sess.snapshot().in_vehicle);

    // Clues safety bounds & reset
    CHECK(gp::execute_dev_command(sess, "clues next").ok);
    CHECK(sess.snapshot().urban_clues_found_count == 1u);
    CHECK(gp::execute_dev_command(sess, "clues add 3").ok);
    CHECK(sess.snapshot().urban_clues_found_count == 2u);
    CHECK(!gp::execute_dev_command(sess, "clues add 99").ok);
    CHECK(gp::execute_dev_command(sess, "clues all").ok);
    CHECK(sess.snapshot().urban_clues_found_count == 7u);
    CHECK(sess.snapshot().exit8_unlocked);
    CHECK(gp::execute_dev_command(sess, "clues reset").ok);
    CHECK(sess.snapshot().urban_clues_found_count == 0u);
    CHECK(!sess.snapshot().exit8_unlocked);

    // Studio shortcut, clear, dawn & unknown command
    const auto r_char = gp::execute_dev_command(sess, "character");
    CHECK(r_char.ok);
    CHECK(r_char.open_character_studio);
    const auto r_clr = gp::execute_dev_command(sess, "clear");
    CHECK(r_clr.ok);
    CHECK(r_clr.clear_log);
    CHECK(gp::execute_dev_command(sess, "dawn").ok);
    CHECK(sess.snapshot().beat == gp::GameBeat::DawnAscension);
    CHECK(!gp::execute_dev_command(sess, "sudo_make_sandwich").ok);
}
