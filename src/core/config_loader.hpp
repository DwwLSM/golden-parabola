#pragma once
// =============================================================================
// src/core/config_loader.hpp — JSON_NOEXCEPTION Data-Driven Loader & Validator
// =============================================================================
// 1. State Invariants:
//    - Every JSON file must declare `schema_version >= 1`.
//    - Parsing NEVER throws C++ exceptions (`JSON_NOEXCEPTION` + `accept/parse`
//      with `allow_exceptions = false`).
//    - Missing or malformed files produce human-readable diagnostic messages
//      and can fall back deterministically to canonical built-in defaults.
// 2. Ownership & Boundaries:
//    - Cold-path startup/reload utility; returns value-owned GameConfig and
//      LocalizationCatalog. No SDL/GL dependencies.
// 3. Concurrency & Performance Contract:
//    - Runs only during initialization or dev hot-reload; never called on the
//      120Hz physics or 60Hz render hot paths.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT use throwing `json::parse()` or `.at()` without `contains()`.
//    - Do NOT silently swallow schema mismatches; report clear field names.
// =============================================================================

#ifndef JSON_NOEXCEPTION
#define JSON_NOEXCEPTION 1
#endif

#include "compat.hpp"
#include "data_models.hpp"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <string>
#include <string_view>

namespace gp {

namespace detail {

[[nodiscard]] inline Result<std::string> read_text_file(const std::string& path) {
    std::FILE* fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        return Result<std::string>::err("Cannot open config file: " + path);
    }
    std::fseek(fp, 0, SEEK_END);
    const long sz = std::ftell(fp);
    std::fseek(fp, 0, SEEK_SET);
    if (sz < 0) {
        std::fclose(fp);
        return Result<std::string>::err("Failed to determine file size: " + path);
    }
    std::string content(static_cast<std::size_t>(sz), '\0');
    if (sz > 0) {
        const std::size_t read_n = std::fread(content.data(), 1, content.size(), fp);
        content.resize(read_n);
    }
    std::fclose(fp);
    return Result<std::string>::ok(std::move(content));
}

[[nodiscard]] inline Result<nlohmann::json> parse_json_safe(std::string_view text, std::string_view label) {
    auto j = nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return Result<nlohmann::json>::err("Invalid JSON object in " + std::string(label));
    }
    if (!j.contains("schema_version") || !j["schema_version"].is_number_unsigned()) {
        return Result<nlohmann::json>::err("Missing unsigned integer `schema_version` in " + std::string(label));
    }
    const uint32_t ver = j["schema_version"].get<uint32_t>();
    if (ver == 0u) {
        return Result<nlohmann::json>::err("Invalid schema_version=0 in " + std::string(label));
    }
    return Result<nlohmann::json>::ok(std::move(j));
}

inline Vec3 read_vec3(const nlohmann::json& j, const char* key, Vec3 def) {
    if (!j.contains(key) || !j[key].is_array() || j[key].size() < 3) return def;
    return {j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>()};
}

inline Vec4 read_vec4(const nlohmann::json& j, const char* key, Vec4 def) {
    if (!j.contains(key) || !j[key].is_array() || j[key].size() < 4) return def;
    return {j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>(), j[key][3].get<float>()};
}

template <typename T>
inline T read_or(const nlohmann::json& j, const char* key, T def) {
    if (!j.contains(key)) return def;
    const auto& v = j[key];
    if constexpr (std::is_same_v<T, bool>) {
        return v.is_boolean() ? v.get<bool>() : def;
    } else if constexpr (std::is_integral_v<T>) {
        return v.is_number_integer() ? v.get<T>() : def;
    } else if constexpr (std::is_floating_point_v<T>) {
        return v.is_number() ? v.get<T>() : def;
    } else if constexpr (std::is_same_v<T, std::string>) {
        return v.is_string() ? v.get<std::string>() : def;
    }
    return def;
}

} // namespace detail

// Canonical built-in defaults matching assets/data/*.json verbatim (safety net + zero-IO unit tests)
[[nodiscard]] inline GameConfig make_default_config() {
    GameConfig cfg{};
    cfg.schema_version = 1;
    cfg.urinal_sdf = UrinalSdfParams{};

    cfg.drinks = {
        {"tap_water", "drink.tap_water.name", "drink.tap_water.desc", true, 0,
         1.0f, 1.0f, 0.75f, 0.015f, 1.8f, 0.0f, 2.5f, 1.0f, 0.0f, 0.0f, {0.96f, 0.85f, 0.28f, 0.92f}},
        {"iced_americano", "drink.iced_americano.name", "drink.iced_americano.desc", false, 40,
         1.28f, 1.32f, 0.82f, 0.12f, 5.4f, 0.012f, -1.0f, 1.35f, 0.0f, 0.0f, {0.85f, 0.56f, 0.14f, 0.94f}},
        {"sparkling_soda", "drink.sparkling_soda.name", "drink.sparkling_soda.desc", false, 30,
         1.08f, 1.05f, 0.72f, 0.04f, 7.5f, 0.025f, 0.0f, 1.25f, 1.60f, 0.0f, {0.98f, 0.94f, 0.58f, 0.90f}},
        {"strong_tea", "drink.strong_tea.name", "drink.strong_tea.desc", false, 35,
         0.95f, 1.18f, 0.48f, 0.01f, 1.2f, 0.0f, 1.5f, 1.20f, 0.0f, 0.0f, {0.90f, 0.64f, 0.18f, 0.95f}},
        {"energy_drink", "drink.energy_drink.name", "drink.energy_drink.desc", false, 50,
         1.15f, 1.10f, 0.70f, 0.035f, 4.2f, 0.008f, 0.5f, 1.30f, 0.0f, 0.40f, {0.78f, 0.98f, 0.22f, 0.96f}}
    };

    cfg.anomalies = {
        {"faulty_sound_light", "anomaly.faulty_sound_light.name", "anomaly.faulty_sound_light.desc",
         "hardware", "global_lighting", 3, 1.50f, AnomalyBit::FaultySoundLight, {}},
        {"wet_fresh_tiles", "anomaly.wet_fresh_tiles.name", "anomaly.wet_fresh_tiles.desc",
         "hardware", "floor", 2, 1.25f, AnomalyBit::WetFreshTiles, {}},
        {"reversed_exhaust_fan", "anomaly.reversed_exhaust_fan.name", "anomaly.reversed_exhaust_fan.desc",
         "hardware", "above_urinal", 2, 1.35f, AnomalyBit::ReversedExhaustFan, {}},
        {"runaway_flush_sensor", "anomaly.runaway_flush_sensor.name", "anomaly.runaway_flush_sensor.desc",
         "hardware", "urinal_slot", 1, 1.20f, AnomalyBit::RunawayFlushSensor, {}},
        {"morning_split_stream", "anomaly.morning_split_stream.name", "anomaly.morning_split_stream.desc",
         "fluid_mutation", "emitter", 3, 1.65f, AnomalyBit::MorningSplitStream, {}},
        {"overpressured_hold", "anomaly.overpressured_hold.name", "anomaly.overpressured_hold.desc",
         "fluid_mutation", "emitter", 2, 1.40f, AnomalyBit::OverpressuredHold, {"hiccup_pulsing_stream"}},
        {"hiccup_pulsing_stream", "anomaly.hiccup_pulsing_stream.name", "anomaly.hiccup_pulsing_stream.desc",
         "fluid_mutation", "emitter", 2, 1.30f, AnomalyBit::HiccupPulsingStream, {"overpressured_hold"}},
        {"awakened_fly_sticker", "anomaly.awakened_fly_sticker.name", "anomaly.awakened_fly_sticker.desc",
         "anomaly", "porcelain_target", 2, 1.30f, AnomalyBit::AwakenedFlySticker, {}},
        {"chatty_boss_neighbor", "anomaly.chatty_boss_neighbor.name", "anomaly.chatty_boss_neighbor.desc",
         "social", "adjacent_urinal", 3, 1.45f, AnomalyBit::ChattyBossNeighbor, {"side_eye_peeker"}},
        {"firehose_neighbor", "anomaly.firehose_neighbor.name", "anomaly.firehose_neighbor.desc",
         "social", "adjacent_urinal", 2, 1.25f, AnomalyBit::FirehoseNeighbor, {}},
        {"side_eye_peeker", "anomaly.side_eye_peeker.name", "anomaly.side_eye_peeker.desc",
         "social_anomaly", "adjacent_urinal", 2, 1.40f, AnomalyBit::SideEyePeeker, {"chatty_boss_neighbor"}},
        {"lagging_mirror_self", "anomaly.lagging_mirror_self.name", "anomaly.lagging_mirror_self.desc",
         "exit8_anomaly", "lobby_mirror", 1, 1.15f, AnomalyBit::LaggingMirrorSelf, {}},
        {"watermelon_washer", "anomaly.watermelon_washer.name", "anomaly.watermelon_washer.desc",
         "exit8_anomaly", "sink", 1, 1.20f, AnomalyBit::WatermelonWasher, {}},
        {"inverted_ceiling_urinal", "anomaly.inverted_ceiling_urinal.name", "anomaly.inverted_ceiling_urinal.desc",
         "exit8_anomaly", "ceiling", 1, 1.25f, AnomalyBit::InvertedCeilingUrinal, {}},
        {"square_dance_dryer", "anomaly.square_dance_dryer.name", "anomaly.square_dance_dryer.desc",
         "exit8_anomaly", "hand_dryer", 1, 1.20f, AnomalyBit::SquareDanceDryer, {}}
    };

    cfg.desktop_feel = FeelProfile{
        "[Desktop]", 0.0022f, 18.0f, 1.0f, 0.0f, 0.0f, true, false, 3.5f, 0.25f
    };
    cfg.touch_feel = FeelProfile{
        "[Touch]", 0.0032f, 22.0f, 1.28f, 0.16f, 0.45f, false, true, 4.2f, 0.22f
    };

    cfg.themes = {
        RestroomTheme{
            "institutional_office_v1", "theme.institutional_office_v1.name", 0.50f,
            {0.76f, 0.84f, 0.78f}, {0.68f, 0.77f, 0.71f}, {0.58f, 0.62f, 0.60f},
            {0.95f, 0.96f, 0.97f}, {0.78f, 0.82f, 0.86f}, {0.93f, 0.97f, 1.0f},
            {0.26f, 0.30f, 0.28f}, {0.14f, 0.18f, 0.16f}, {0.12f, 0.92f, 0.36f}, {0.98f, 0.82f, 0.12f},
            ThemeEnvironmentWeights{0.62f, 0.06f, 0.14f, 0.18f, 0.72f, 0.14f, 0.14f, 0.06f, 0.16f, 0.06f, 0.10f, 0.14f, 0.15f, 0.16f, 0.48f, 0.16f}
        },
        RestroomTheme{
            "retro_school_90s_v1", "theme.retro_school_90s_v1.name", 0.32f,
            {0.91f, 0.84f, 0.64f}, {0.64f, 0.77f, 0.66f}, {0.66f, 0.58f, 0.48f},
            {0.96f, 0.94f, 0.88f}, {0.74f, 0.72f, 0.66f}, {1.0f, 0.92f, 0.74f},
            {0.34f, 0.28f, 0.21f}, {0.19f, 0.15f, 0.11f}, {0.18f, 0.88f, 0.34f}, {0.98f, 0.76f, 0.10f},
            ThemeEnvironmentWeights{0.36f, 0.38f, 0.18f, 0.08f, 0.70f, 0.16f, 0.14f, 0.09f, 0.24f, 0.10f, 0.14f, 0.58f, 0.56f, 0.06f, 0.22f, 0.78f}
        },
        RestroomTheme{
            "cyber_nightclub_v1", "theme.cyber_nightclub_v1.name", 0.15f,
            {0.24f, 0.27f, 0.44f}, {0.18f, 0.36f, 0.46f}, {0.15f, 0.17f, 0.26f},
            {0.86f, 0.92f, 0.99f}, {0.64f, 0.78f, 0.94f}, {0.64f, 0.90f, 1.0f},
            {0.28f, 0.15f, 0.38f}, {0.06f, 0.05f, 0.11f}, {0.98f, 0.22f, 0.72f}, {1.0f, 0.86f, 0.18f},
            ThemeEnvironmentWeights{0.40f, 0.05f, 0.15f, 0.40f, 0.74f, 0.13f, 0.13f, 0.06f, 0.18f, 0.08f, 0.08f, 0.10f, 0.24f, 0.56f, 0.42f, 0.26f}
        },
        RestroomTheme{
            "urban_circuit_v1", "theme.urban_circuit_v1.name", 0.22f,
            {0.78f, 0.82f, 0.86f}, {0.62f, 0.72f, 0.80f}, {0.42f, 0.45f, 0.49f},
            {0.95f, 0.96f, 0.98f}, {0.72f, 0.78f, 0.86f}, {0.96f, 0.94f, 0.98f},
            {0.26f, 0.28f, 0.34f}, {0.14f, 0.17f, 0.24f}, {0.14f, 0.94f, 0.58f}, {1.0f, 0.80f, 0.16f},
            ThemeEnvironmentWeights{0.50f, 0.08f, 0.16f, 0.26f, 0.72f, 0.14f, 0.14f, 0.06f, 0.16f, 0.10f, 0.08f, 0.18f, 0.32f, 0.28f, 0.42f, 0.28f}
        }
    };
    cfg.props = {
        PropDef{"ballpoint_pen", "prop.ballpoint_pen.name", "basin", 150, 8.0f, true},
        PropDef{"urinal_sticker", "prop.urinal_sticker.name", "back_wall", 120, 6.0f, true},
        PropDef{"ice_cubes", "prop.ice_cubes.name", "basin", 180, 9.0f, true},
        PropDef{"urinal_cake", "prop.urinal_cake.name", "basin", 60, 3.0f, true},
        PropDef{"floor_tissues", "prop.floor_tissues.name", "floor", 0, 0.0f, false}
    };
    cfg.ads.placements = {
        {"vending_machine_drink", "unlock_drink_for_run", false, true, true},
        {"cleaner_emergency_rescue", "rescue_from_cringe", false, true, true},
        {"exhibition_double_dignity", "double_dignity_coins", false, true, true}
    };
    return cfg;
}

[[nodiscard]] inline Result<GameConfig> load_game_config_from_dir(const std::string& assets_dir) {
    GameConfig cfg = make_default_config();
    const std::string data_dir = assets_dir + "/data";

    // 1. urinal_sdf.json
    {
        auto txt = detail::read_text_file(data_dir + "/urinal_sdf.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "urinal_sdf.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        auto& u = cfg.urinal_sdf;
        u.schema_version = j["schema_version"].get<uint32_t>();
        u.bowl_center = detail::read_vec3(j, "bowl_center", u.bowl_center);
        u.bowl_half_extents = detail::read_vec3(j, "bowl_half_extents", u.bowl_half_extents);
        u.inner_cavity_center = detail::read_vec3(j, "inner_cavity_center", u.inner_cavity_center);
        u.inner_cavity_radii = detail::read_vec3(j, "inner_cavity_radii", u.inner_cavity_radii);
        u.back_wall_z = detail::read_or<float>(j, "back_wall_z", u.back_wall_z);
        u.water_pit_y = detail::read_or<float>(j, "water_pit_y", u.water_pit_y);
        u.water_pit_center = detail::read_vec3(j, "water_pit_center", u.water_pit_center);
        u.water_pit_radius = detail::read_or<float>(j, "water_pit_radius", u.water_pit_radius);
        u.rim_y_min = detail::read_or<float>(j, "rim_y_min", u.rim_y_min);
        u.rim_y_max = detail::read_or<float>(j, "rim_y_max", u.rim_y_max);
        u.rim_thickness = detail::read_or<float>(j, "rim_thickness", u.rim_thickness);
        u.fly_center = detail::read_vec3(j, "fly_center", u.fly_center);
        u.fly_radius = detail::read_or<float>(j, "fly_radius", u.fly_radius);
        u.bonus_ring_center = detail::read_vec3(j, "bonus_ring_center", u.bonus_ring_center);
        u.bonus_ring_radius = detail::read_or<float>(j, "bonus_ring_radius", u.bonus_ring_radius);
        u.floor_y = detail::read_or<float>(j, "floor_y", u.floor_y);
    }

    // 2. drinks.json
    {
        auto txt = detail::read_text_file(data_dir + "/drinks.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "drinks.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        if (!j.contains("drinks") || !j["drinks"].is_array() || j["drinks"].empty()) {
            return Result<GameConfig>::err("drinks.json missing non-empty `drinks` array");
        }
        cfg.drinks.clear();
        for (const auto& d : j["drinks"]) {
            DrinkDef def{};
            def.id = detail::read_or<std::string>(d, "id", "");
            if (def.id.empty()) return Result<GameConfig>::err("drinks.json contains drink with empty `id`");
            def.name_key = detail::read_or<std::string>(d, "name_key", def.id);
            def.desc_key = detail::read_or<std::string>(d, "desc_key", "");
            def.free_forever = detail::read_or<bool>(d, "free_forever", false);
            def.cost_dignity = detail::read_or<int32_t>(d, "cost_dignity", 0);
            def.pressure_scale = detail::read_or<float>(d, "pressure_scale", 1.0f);
            def.duration_scale = detail::read_or<float>(d, "duration_scale", 1.0f);
            def.decay_exponent = detail::read_or<float>(d, "decay_exponent", 0.75f);
            def.oscillation_amp = detail::read_or<float>(d, "oscillation_amp", 0.015f);
            def.oscillation_freq = detail::read_or<float>(d, "oscillation_freq", 1.8f);
            def.recoil_scatter = detail::read_or<float>(d, "recoil_scatter", 0.0f);
            def.silent_angle_bonus_deg = detail::read_or<float>(d, "silent_angle_bonus_deg", 0.0f);
            def.score_multiplier = detail::read_or<float>(d, "score_multiplier", 1.0f);
            def.fizz_chain_bonus = detail::read_or<float>(d, "fizz_chain_bonus", 0.0f);
            def.fly_bullet_time_sec = detail::read_or<float>(d, "fly_bullet_time_sec", 0.0f);
            def.stream_color_rgba = detail::read_vec4(d, "stream_color_rgba", def.stream_color_rgba);
            cfg.drinks.push_back(std::move(def));
        }
    }

    // 3. anomalies.json
    {
        auto txt = detail::read_text_file(data_dir + "/anomalies.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "anomalies.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        if (!j.contains("anomalies") || !j["anomalies"].is_array() || j["anomalies"].empty()) {
            return Result<GameConfig>::err("anomalies.json missing non-empty `anomalies` array");
        }
        cfg.anomalies.clear();
        for (const auto& a : j["anomalies"]) {
            AnomalyDef def{};
            def.id = detail::read_or<std::string>(a, "id", "");
            if (def.id.empty()) return Result<GameConfig>::err("anomalies.json contains entry with empty `id`");
            def.name_key = detail::read_or<std::string>(a, "name_key", def.id);
            def.desc_key = detail::read_or<std::string>(a, "desc_key", "");
            def.category = detail::read_or<std::string>(a, "category", "anomaly");
            def.mount_point = detail::read_or<std::string>(a, "mount_point", "global");
            def.budget_cost = detail::read_or<int32_t>(a, "budget_cost", 1);
            def.score_multiplier = detail::read_or<float>(a, "score_multiplier", 1.15f);
            def.bit = anomaly_id_to_bit(def.id);
            if (a.contains("conflicts_with") && a["conflicts_with"].is_array()) {
                for (const auto& c : a["conflicts_with"]) {
                    if (c.is_string()) def.conflicts_with.push_back(c.get<std::string>());
                }
            }
            cfg.anomalies.push_back(std::move(def));
        }
    }

    // 4. feel_profiles.json
    {
        auto txt = detail::read_text_file(data_dir + "/feel_profiles.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "feel_profiles.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        auto load_feel = [](const nlohmann::json& p, FeelProfile& out) {
            out.fair_tag = detail::read_or<std::string>(p, "fair_tag", out.fair_tag);
            out.aim_sensitivity = detail::read_or<float>(p, "aim_sensitivity", out.aim_sensitivity);
            out.silent_incidence_max_deg = detail::read_or<float>(p, "silent_incidence_max_deg", out.silent_incidence_max_deg);
            out.fly_radius_scale = detail::read_or<float>(p, "fly_radius_scale", out.fly_radius_scale);
            out.fly_magnet_strength = detail::read_or<float>(p, "fly_magnet_strength", out.fly_magnet_strength);
            out.slip_auto_damping = detail::read_or<float>(p, "slip_auto_damping", out.slip_auto_damping);
            out.allow_stance_lean = detail::read_or<bool>(p, "allow_stance_lean", out.allow_stance_lean);
            out.split_dual_touch = detail::read_or<bool>(p, "split_dual_touch", out.split_dual_touch);
            out.breath_hold_max_sec = detail::read_or<float>(p, "breath_hold_max_sec", out.breath_hold_max_sec);
            out.breath_steadiness_scale = detail::read_or<float>(p, "breath_steadiness_scale", out.breath_steadiness_scale);
        };
        if (j.contains("profiles") && j["profiles"].is_object()) {
            if (j["profiles"].contains("desktop")) load_feel(j["profiles"]["desktop"], cfg.desktop_feel);
            if (j["profiles"].contains("touch")) load_feel(j["profiles"]["touch"], cfg.touch_feel);
        }
    }

    // 5. themes.json
    {
        auto txt = detail::read_text_file(data_dir + "/themes.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "themes.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        if (j.contains("themes") && j["themes"].is_array() && !j["themes"].empty()) {
            cfg.themes.clear();
            for (const auto& t : j["themes"]) {
                RestroomTheme th{};
                th.id = detail::read_or<std::string>(t, "id", th.id);
                th.name_key = detail::read_or<std::string>(t, "name_key", th.name_key);
                th.random_weight = detail::read_or<float>(t, "random_weight", th.random_weight);
                th.tile_primary_rgb = detail::read_vec3(t, "tile_primary_rgb", th.tile_primary_rgb);
                th.tile_secondary_rgb = detail::read_vec3(t, "tile_secondary_rgb", th.tile_secondary_rgb);
                th.floor_tile_rgb = detail::read_vec3(t, "floor_tile_rgb", th.floor_tile_rgb);
                th.porcelain_rgb = detail::read_vec3(t, "porcelain_rgb", th.porcelain_rgb);
                th.pipe_chrome_rgb = detail::read_vec3(t, "pipe_chrome_rgb", th.pipe_chrome_rgb);
                th.fluorescent_light_rgb = detail::read_vec3(t, "fluorescent_light_rgb", th.fluorescent_light_rgb);
                th.ambient_rgb = detail::read_vec3(t, "ambient_rgb", th.ambient_rgb);
                th.bg_clear_rgb = detail::read_vec3(t, "bg_clear_rgb", th.bg_clear_rgb);
                th.exit_emergency_rgb = detail::read_vec3(t, "exit_emergency_rgb", th.exit_emergency_rgb);
                th.caution_sign_rgb = detail::read_vec3(t, "caution_sign_rgb", th.caution_sign_rgb);
                if (t.contains("urinal_style_weights") && t["urinal_style_weights"].is_object()) {
                    const auto& w = t["urinal_style_weights"];
                    th.env_weights.style_standard_porcelain = detail::read_or<float>(w, "standard_porcelain", th.env_weights.style_standard_porcelain);
                    th.env_weights.style_vintage_trough = detail::read_or<float>(w, "vintage_trough", th.env_weights.style_vintage_trough);
                    th.env_weights.style_tall_or_low_mount = detail::read_or<float>(w, "tall_or_low_mount", th.env_weights.style_tall_or_low_mount);
                    th.env_weights.style_stainless_steel = detail::read_or<float>(w, "stainless_steel", th.env_weights.style_stainless_steel);
                }
                if (t.contains("porcelain_size_weights") && t["porcelain_size_weights"].is_object()) {
                    const auto& sw = t["porcelain_size_weights"];
                    th.env_weights.porcelain_classic_weight = detail::read_or<float>(sw, "classic", th.env_weights.porcelain_classic_weight);
                    th.env_weights.porcelain_compact_weight = detail::read_or<float>(sw, "compact", th.env_weights.porcelain_compact_weight);
                    th.env_weights.porcelain_oversized_weight = detail::read_or<float>(sw, "oversized", th.env_weights.porcelain_oversized_weight);
                }
                if (t.contains("condition_weights") && t["condition_weights"].is_object()) {
                    const auto& cw = t["condition_weights"];
                    th.env_weights.out_of_order_prob = detail::read_or<float>(cw, "out_of_order_prob", th.env_weights.out_of_order_prob);
                    th.env_weights.clogged_prob = detail::read_or<float>(cw, "clogged_prob", th.env_weights.clogged_prob);
                    th.env_weights.open_door_prob = detail::read_or<float>(cw, "open_door_prob", th.env_weights.open_door_prob);
                    th.env_weights.mopping_auntie_prob = detail::read_or<float>(cw, "mopping_auntie_prob", th.env_weights.mopping_auntie_prob);
                }
                if (t.contains("prop_weights") && t["prop_weights"].is_object()) {
                    const auto& pw = t["prop_weights"];
                    th.env_weights.prop_ballpoint_pen = detail::read_or<float>(pw, "ballpoint_pen", th.env_weights.prop_ballpoint_pen);
                    th.env_weights.prop_urinal_sticker = detail::read_or<float>(pw, "urinal_sticker", th.env_weights.prop_urinal_sticker);
                    th.env_weights.prop_ice_cubes = detail::read_or<float>(pw, "ice_cubes", th.env_weights.prop_ice_cubes);
                    th.env_weights.prop_urinal_cake = detail::read_or<float>(pw, "urinal_cake", th.env_weights.prop_urinal_cake);
                    th.env_weights.prop_floor_tissues = detail::read_or<float>(pw, "floor_tissues", th.env_weights.prop_floor_tissues);
                }
                cfg.themes.push_back(std::move(th));
            }
        }
    }

    // 5b. props.json (interactive basin props & floor litter catalog)
    {
        auto txt = detail::read_text_file(data_dir + "/props.json");
        if (txt) {
            auto parsed = detail::parse_json_safe(txt.value(), "props.json");
            if (!parsed) return Result<GameConfig>::err(parsed.error());
            const auto& j = parsed.value();
            if (j.contains("props") && j["props"].is_array() && !j["props"].empty()) {
                cfg.props.clear();
                for (const auto& p : j["props"]) {
                    PropDef pd{};
                    pd.id = detail::read_or<std::string>(p, "id", "");
                    if (pd.id.empty()) return Result<GameConfig>::err("props.json contains prop with empty `id`");
                    pd.name_key = detail::read_or<std::string>(p, "name_key", pd.id);
                    pd.mount_zone = detail::read_or<std::string>(p, "mount_zone", "basin");
                    pd.score_bonus = detail::read_or<int32_t>(p, "score_bonus", 0);
                    pd.style_bonus = detail::read_or<float>(p, "style_bonus", 0.0f);
                    pd.interactive = detail::read_or<bool>(p, "interactive", true);
                    cfg.props.push_back(std::move(pd));
                }
            }
        }
    }

    // 6. ads.json
    {
        auto txt = detail::read_text_file(data_dir + "/ads.json");
        if (!txt) return Result<GameConfig>::err(txt.error());
        auto parsed = detail::parse_json_safe(txt.value(), "ads.json");
        if (!parsed) return Result<GameConfig>::err(parsed.error());
        const auto& j = parsed.value();
        cfg.ads.schema_version = j["schema_version"].get<uint32_t>();
        cfg.ads.anti_misclick_lock_sec = detail::read_or<float>(j, "anti_misclick_lock_sec", 0.70f);
        cfg.ads.max_rescues_per_run = detail::read_or<int32_t>(j, "max_rescues_per_run", 1);
        cfg.ads.interstitial_every_n_rounds = detail::read_or<int32_t>(j, "interstitial_every_n_rounds", 4);
        cfg.ads.allow_in_daily_seed = detail::read_or<bool>(j, "allow_in_daily_seed", false);
        cfg.ads.sponsor_stamp_key = detail::read_or<std::string>(j, "sponsor_stamp_key", "stamp.property_sponsored");
        if (j.contains("placements") && j["placements"].is_array()) {
            cfg.ads.placements.clear();
            for (const auto& p : j["placements"]) {
                AdPlacementDef pd{};
                pd.id = detail::read_or<std::string>(p, "id", "");
                pd.reward_type = detail::read_or<std::string>(p, "reward_type", "");
                pd.enabled_desktop = detail::read_or<bool>(p, "enabled_desktop", false);
                pd.enabled_web_portal = detail::read_or<bool>(p, "enabled_web_portal", true);
                pd.enabled_android = detail::read_or<bool>(p, "enabled_android", true);
                cfg.ads.placements.push_back(std::move(pd));
            }
        }
    }

    return Result<GameConfig>::ok(std::move(cfg));
}

[[nodiscard]] inline Result<LocalizationCatalog> load_localization(
    const std::string& assets_dir, std::string_view locale_id)
{
    const std::string path = assets_dir + "/i18n/" + std::string(locale_id) + ".json";
    auto txt = detail::read_text_file(path);
    if (!txt) return Result<LocalizationCatalog>::err(txt.error());
    auto parsed = detail::parse_json_safe(txt.value(), path);
    if (!parsed) return Result<LocalizationCatalog>::err(parsed.error());
    const auto& j = parsed.value();
    if (!j.contains("strings") || !j["strings"].is_object()) {
        return Result<LocalizationCatalog>::err("Missing `strings` object in " + path);
    }
    std::unordered_map<std::string, std::string> table;
    for (auto it = j["strings"].begin(); it != j["strings"].end(); ++it) {
        if (it.value().is_string()) {
            table.emplace(it.key(), it.value().get<std::string>());
        }
    }
    LocalizationCatalog cat;
    cat.set_locale_table(std::string(locale_id), std::move(table));
    return Result<LocalizationCatalog>::ok(std::move(cat));
}

} // namespace gp
