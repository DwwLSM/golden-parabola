#pragma once
// =============================================================================
// src/core/save_system.hpp — Versioned Save Data & Migration Pipeline
// =============================================================================
// 1. State Invariants:
//    - Every serialized save blob carries `save_version` (current = 1).
//    - All unlocked drinks, skins, discovered anomalies (Codex), and
//      achievements are stored strictly as stable English semantic IDs.
//    - Deserialization NEVER throws (`JSON_NOEXCEPTION`) and cleanly migrates
//      older save versions forward without data loss.
// 2. Ownership & Boundaries:
//    - Pure data model + JSON serializer/deserializer; platform_bridge handles
//      filesystem I/O (Desktop JSON) or browser `localStorage` (Web).
// 3. Concurrency & Performance Contract:
//    - Invoked only at startup, settings change, or end-of-round (cold path).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER store array indices or localized display text in save files.
//    - NEVER fail startup on a corrupted save; return a clear error so caller
//      can back up & initialize a clean v1 save.
// =============================================================================

#ifndef JSON_NOEXCEPTION
#define JSON_NOEXCEPTION 1
#endif

#include "compat.hpp"
#include "data_models.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp {

inline constexpr uint32_t kCurrentSaveVersion = 1;

struct SaveSettings {
    std::string locale{"zh-CN"};
    float master_volume{0.85f};
    float bgm_volume{0.65f};
    float sfx_volume{0.90f};
    float mouse_sensitivity{1.0f};
    bool gyro_anti_slip{false};
    bool portrait_preview{false};
    std::string equipped_skin_id{"skin_amber_gold"};
    std::string equipped_theme_id{kRandomThemeId};
};

struct GhostMark {
    bool valid{false};
    float x{0.0f};
    float z{0.25f};
    uint32_t round_index{1};
};

struct SaveData {
    uint32_t save_version{kCurrentSaveVersion};
    int32_t dignity_coins{50};
    int64_t best_score_desktop{0};
    int64_t best_score_touch{0};
    uint32_t total_rounds_completed{0};
    uint32_t best_streak{0};
    std::vector<std::string> unlocked_drink_ids{"tap_water"};
    std::vector<std::string> unlocked_skin_ids{"skin_amber_gold", "skin_clear_water"};
    std::vector<std::string> discovered_anomaly_ids;
    std::vector<std::string> unlocked_achievement_ids;
    std::vector<std::string> discovered_urban_clue_ids;
    uint32_t urban_sin_actions{0};
    bool dawn_ascension_completed{false};
    SaveSettings settings{};
    GhostMark last_wipeout_ghost{};

    bool add_unique(std::vector<std::string>& list, std::string_view id) {
        if (id.empty()) return false;
        if (std::find(list.begin(), list.end(), id) != list.end()) return false;
        list.emplace_back(id);
        return true;
    }

    bool unlock_drink(std::string_view id) { return add_unique(unlocked_drink_ids, id); }
    bool discover_anomaly(std::string_view id) { return add_unique(discovered_anomaly_ids, id); }
    bool unlock_achievement(std::string_view id) { return add_unique(unlocked_achievement_ids, id); }
    bool discover_urban_clue(std::string_view id) { return add_unique(discovered_urban_clue_ids, id); }

    [[nodiscard]] bool has_urban_clue(std::string_view id) const noexcept {
        return std::find(discovered_urban_clue_ids.begin(), discovered_urban_clue_ids.end(), id) != discovered_urban_clue_ids.end();
    }

    [[nodiscard]] bool has_drink(std::string_view id) const noexcept {
        return std::find(unlocked_drink_ids.begin(), unlocked_drink_ids.end(), id) != unlocked_drink_ids.end();
    }
};

[[nodiscard]] inline std::string serialize_save_json(const SaveData& s) {
    nlohmann::json j = nlohmann::json::object();
    j["save_version"] = kCurrentSaveVersion;
    j["dignity_coins"] = s.dignity_coins;
    j["best_score_desktop"] = s.best_score_desktop;
    j["best_score_touch"] = s.best_score_touch;
    j["total_rounds_completed"] = s.total_rounds_completed;
    j["best_streak"] = s.best_streak;
    j["unlocked_drink_ids"] = s.unlocked_drink_ids;
    j["unlocked_skin_ids"] = s.unlocked_skin_ids;
    j["discovered_anomaly_ids"] = s.discovered_anomaly_ids;
    j["unlocked_achievement_ids"] = s.unlocked_achievement_ids;
    j["discovered_urban_clue_ids"] = s.discovered_urban_clue_ids;
    j["urban_sin_actions"] = s.urban_sin_actions;
    j["dawn_ascension_completed"] = s.dawn_ascension_completed;

    j["settings"] = {
        {"locale", s.settings.locale},
        {"master_volume", s.settings.master_volume},
        {"bgm_volume", s.settings.bgm_volume},
        {"sfx_volume", s.settings.sfx_volume},
        {"mouse_sensitivity", s.settings.mouse_sensitivity},
        {"gyro_anti_slip", s.settings.gyro_anti_slip},
        {"portrait_preview", s.settings.portrait_preview},
        {"equipped_skin_id", s.settings.equipped_skin_id},
        {"equipped_theme_id", s.settings.equipped_theme_id}
    };

    j["last_wipeout_ghost"] = {
        {"valid", s.last_wipeout_ghost.valid},
        {"x", s.last_wipeout_ghost.x},
        {"z", s.last_wipeout_ghost.z},
        {"round_index", s.last_wipeout_ghost.round_index}
    };
    return j.dump(2);
}

// Forward-migration hook from legacy save_version=0 (prototype/early saves) to v1
inline void migrate_save_json(nlohmann::json& j) {
    uint32_t ver = 0;
    if (j.contains("save_version") && j["save_version"].is_number_unsigned()) {
        ver = j["save_version"].get<uint32_t>();
    }
    if (ver == 0u) {
        // v0 -> v1: normalize legacy field names if present
        if (j.contains("coins") && !j.contains("dignity_coins")) {
            j["dignity_coins"] = j["coins"];
        }
        if (j.contains("high_score") && !j.contains("best_score_desktop")) {
            j["best_score_desktop"] = j["high_score"];
        }
        j["save_version"] = 1u;
    }
}

[[nodiscard]] inline Result<SaveData> deserialize_save_json(std::string_view text) {
    auto j = nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return Result<SaveData>::err("Save JSON is malformed or not an object");
    }

    migrate_save_json(j);

    SaveData out{};
    out.save_version = kCurrentSaveVersion;

    auto read_str_vec = [&](const char* key, std::vector<std::string>& dst) {
        if (!j.contains(key) || !j[key].is_array()) return;
        dst.clear();
        for (const auto& item : j[key]) {
            if (item.is_string()) dst.push_back(item.get<std::string>());
        }
    };

    if (j.contains("dignity_coins") && j["dignity_coins"].is_number_integer())
        out.dignity_coins = j["dignity_coins"].get<int32_t>();
    if (j.contains("best_score_desktop") && j["best_score_desktop"].is_number_integer())
        out.best_score_desktop = j["best_score_desktop"].get<int64_t>();
    if (j.contains("best_score_touch") && j["best_score_touch"].is_number_integer())
        out.best_score_touch = j["best_score_touch"].get<int64_t>();
    if (j.contains("total_rounds_completed") && j["total_rounds_completed"].is_number_unsigned())
        out.total_rounds_completed = j["total_rounds_completed"].get<uint32_t>();
    if (j.contains("best_streak") && j["best_streak"].is_number_unsigned())
        out.best_streak = j["best_streak"].get<uint32_t>();

    read_str_vec("unlocked_drink_ids", out.unlocked_drink_ids);
    if (!out.has_drink("tap_water")) out.unlock_drink("tap_water");
    read_str_vec("unlocked_skin_ids", out.unlocked_skin_ids);
    read_str_vec("discovered_anomaly_ids", out.discovered_anomaly_ids);
    read_str_vec("unlocked_achievement_ids", out.unlocked_achievement_ids);
    read_str_vec("discovered_urban_clue_ids", out.discovered_urban_clue_ids);
    if (j.contains("urban_sin_actions") && j["urban_sin_actions"].is_number_unsigned())
        out.urban_sin_actions = j["urban_sin_actions"].get<uint32_t>();
    if (j.contains("dawn_ascension_completed") && j["dawn_ascension_completed"].is_boolean())
        out.dawn_ascension_completed = j["dawn_ascension_completed"].get<bool>();

    if (j.contains("settings") && j["settings"].is_object()) {
        const auto& st = j["settings"];
        if (st.contains("locale") && st["locale"].is_string()) out.settings.locale = st["locale"].get<std::string>();
        if (st.contains("master_volume") && st["master_volume"].is_number()) out.settings.master_volume = st["master_volume"].get<float>();
        if (st.contains("bgm_volume") && st["bgm_volume"].is_number()) out.settings.bgm_volume = st["bgm_volume"].get<float>();
        if (st.contains("sfx_volume") && st["sfx_volume"].is_number()) out.settings.sfx_volume = st["sfx_volume"].get<float>();
        if (st.contains("mouse_sensitivity") && st["mouse_sensitivity"].is_number()) out.settings.mouse_sensitivity = st["mouse_sensitivity"].get<float>();
        if (st.contains("gyro_anti_slip") && st["gyro_anti_slip"].is_boolean()) out.settings.gyro_anti_slip = st["gyro_anti_slip"].get<bool>();
        if (st.contains("portrait_preview") && st["portrait_preview"].is_boolean()) out.settings.portrait_preview = st["portrait_preview"].get<bool>();
        if (st.contains("equipped_skin_id") && st["equipped_skin_id"].is_string()) out.settings.equipped_skin_id = st["equipped_skin_id"].get<std::string>();
        if (st.contains("equipped_theme_id") && st["equipped_theme_id"].is_string()) out.settings.equipped_theme_id = st["equipped_theme_id"].get<std::string>();
    }

    if (j.contains("last_wipeout_ghost") && j["last_wipeout_ghost"].is_object()) {
        const auto& g = j["last_wipeout_ghost"];
        if (g.contains("valid") && g["valid"].is_boolean()) out.last_wipeout_ghost.valid = g["valid"].get<bool>();
        if (g.contains("x") && g["x"].is_number()) out.last_wipeout_ghost.x = g["x"].get<float>();
        if (g.contains("z") && g["z"].is_number()) out.last_wipeout_ghost.z = g["z"].get<float>();
        if (g.contains("round_index") && g["round_index"].is_number_unsigned()) out.last_wipeout_ghost.round_index = g["round_index"].get<uint32_t>();
    }

    return Result<SaveData>::ok(std::move(out));
}

} // namespace gp
