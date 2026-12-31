#pragma once
// =============================================================================
// src/core/dev_console.hpp — Headless In-Game Dev Console Command Parser &
//   Executor (Pure C++23, -fno-exceptions, Zero SDL/GL Dependencies)
// =============================================================================
// Commands:
//   help                       — List all commands
//   anomaly <0..1|auto>        — Set live anomaly_level override or restore Auto
//   venue <id>                 — Switch venue/theme (office|school|nightclub|comic_con|urban|random)
//   clues <all|reset|next|add 0..6> — Manage the 7 Seven Deadly Sins urban clues
//   dawn                       — Launch Exit 8 Dawn Ascension finale
//   car                        — Toggle drivable sports coupe inside Urban Circuit
//   character                  — Open Character Studio shortcut
//   status                     — Print live venue, anomaly_level, clues & vehicle status
//   clear                      — Clear console log
// =============================================================================

#include "core/game_session.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace gp {

struct DevConsoleResult {
    bool ok{true};
    bool clear_log{false};
    bool open_character_studio{false};
    bool theme_changed{false};
    std::string output;
};

namespace detail {

[[nodiscard]] inline std::string to_lower_ascii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

[[nodiscard]] inline std::vector<std::string> split_ws(std::string_view sv) {
    std::vector<std::string> toks;
    std::size_t i = 0;
    while (i < sv.size()) {
        while (i < sv.size() && std::isspace(static_cast<unsigned char>(sv[i]))) ++i;
        if (i >= sv.size()) break;
        const std::size_t start = i;
        while (i < sv.size() && !std::isspace(static_cast<unsigned char>(sv[i]))) ++i;
        toks.emplace_back(sv.substr(start, i - start));
    }
    return toks;
}

[[nodiscard]] inline bool parse_strict_float(const std::string& s, float& out) noexcept {
    if (s.empty()) return false;
    char* end = nullptr;
    const float v = std::strtof(s.c_str(), &end);
    if (!end || *end != '\0' || !std::isfinite(v)) return false;
    out = v;
    return true;
}

[[nodiscard]] inline bool parse_strict_int(const std::string& s, int& out) noexcept {
    if (s.empty()) return false;
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    if (!end || *end != '\0' || v < -100000L || v > 100000L) return false;
    out = static_cast<int>(v);
    return true;
}

[[nodiscard]] inline std::string_view resolve_venue_alias(std::string_view raw) noexcept {
    if (raw == "office" || raw == "institutional_office_v1") return "institutional_office_v1";
    if (raw == "school" || raw == "school90s" || raw == "90s" || raw == "retro_school_90s_v1") return "retro_school_90s_v1";
    if (raw == "nightclub" || raw == "club" || raw == "cyber_nightclub_v1") return "cyber_nightclub_v1";
    if (raw == "comic_con" || raw == "comiccon" || raw == "expo" || raw == "comic_con_v1") return "comic_con_v1";
    if (raw == "urban" || raw == "city" || raw == "circuit" || raw == "urban_circuit" || raw == "urban_circuit_v1") return "urban_circuit_v1";
    if (raw == "random" || raw == "auto") return kRandomThemeId;
    return {};
}

} // namespace detail

[[nodiscard]] inline DevConsoleResult execute_dev_command(GameSession& session, std::string_view raw_cmd) {
    DevConsoleResult res{};
    const auto toks = detail::split_ws(raw_cmd);
    if (toks.empty()) {
        res.ok = false;
        res.output = "Empty command. Type 'help' for available commands.";
        return res;
    }

    const std::string cmd = detail::to_lower_ascii(toks[0]);

    if (cmd == "help" || cmd == "?") {
        res.ok = true;
        res.output =
            "Commands:\n"
            "  anomaly <0..1|auto>         Set live anomaly_level or restore Auto\n"
            "  npr2d <auto|force_2d|force_3d> Override probabilistic 2D render mode\n"
            "  haunt <all|none|auto>       Override 7 Seven Deadly Sins ghost haunts\n"
            "  venue <office|school|nightclub|comic_con|urban|random>\n"
            "  clues <all|reset|next|add 0..6>  Manage 7 Seven Deadly Sins clues\n"
            "  dawn                        Launch Exit 8 Dawn Ascension finale\n"
            "  car                         Toggle drivable race car (Urban Circuit)\n"
            "  character                   Open local Character Studio\n"
            "  status                      Show live session & anomaly state\n"
            "  clear                       Clear console output log";
        return res;
    }

    if (cmd == "clear" || cmd == "cls") {
        res.ok = true;
        res.clear_log = true;
        res.output = "Console cleared.";
        return res;
    }

    if (cmd == "character" || cmd == "studio") {
        res.ok = true;
        res.open_character_studio = true;
        res.output = "Opening Character Studio (/character/ via tools/serve_local.py)...";
        return res;
    }

    if (cmd == "status") {
        const auto& sn = session.snapshot();
        char buf[320];
        std::snprintf(buf, sizeof(buf),
                      "venue=%s | beat=%d | anomaly=%.2f (stage %d, %s) | npr2d=%.2f (%s, round=%s, slip=%s) | ghosts=%u/7 (%s) | clues=%u/7 | exit8=%s | car=%s",
                      session.current_theme().id.c_str(),
                      static_cast<int>(sn.beat),
                      sn.anomaly_level,
                      sn.anomaly_stage,
                      session.is_debug_anomaly_overridden() ? "manual" : "auto",
                      sn.npr_2d_mix,
                      npr2d_override_id(sn.npr_2d_override),
                      sn.npr_2d_round_active ? "2d" : "3d",
                      sn.npr_2d_slip_active ? "on" : "off",
                      static_cast<unsigned>(sn.active_sin_ghost_count),
                      haunt_override_id(sn.haunt_override),
                      static_cast<unsigned>(sn.urban_clues_found_count),
                      sn.exit8_unlocked ? "OPEN" : "sealed",
                      sn.in_vehicle ? "driving" : (sn.car_present ? "parked" : "none"));
        res.ok = true;
        res.output = buf;
        return res;
    }

    if (cmd == "haunt" || cmd == "ghosts") {
        if (toks.size() < 2u) {
            res.ok = false;
            res.output = "Usage: haunt <all|none|auto>";
            return res;
        }
        const std::string arg = detail::to_lower_ascii(toks[1]);
        HauntOverrideMode mode = HauntOverrideMode::Auto;
        if (arg == "all" || arg == "on" || arg == "7") {
            mode = HauntOverrideMode::ForceAll;
        } else if (arg == "none" || arg == "off" || arg == "0") {
            mode = HauntOverrideMode::ForceNone;
        } else if (arg == "auto" || arg == "reset") {
            mode = HauntOverrideMode::Auto;
        } else {
            res.ok = false;
            res.output = "Invalid haunt mode '" + toks[1] + "'. Expected: all, none, or auto.";
            return res;
        }
        session.set_debug_haunt_override(mode);
        char buf[128];
        std::snprintf(buf, sizeof(buf), "haunt override = %s (active ghosts=%u/7).",
                      haunt_override_id(mode),
                      static_cast<unsigned>(session.snapshot().active_sin_ghost_count));
        res.ok = true;
        res.output = buf;
        return res;
    }

    if (cmd == "npr2d" || cmd == "2d") {
        if (toks.size() < 2u) {
            res.ok = false;
            res.output = "Usage: npr2d <auto|force_2d|force_3d>";
            return res;
        }
        const std::string arg = detail::to_lower_ascii(toks[1]);
        Npr2dOverrideMode mode = Npr2dOverrideMode::Auto;
        if (arg == "auto" || arg == "prob") {
            mode = Npr2dOverrideMode::Auto;
        } else if (arg == "force_2d" || arg == "2d" || arg == "on") {
            mode = Npr2dOverrideMode::Force2D;
        } else if (arg == "force_3d" || arg == "3d" || arg == "off") {
            mode = Npr2dOverrideMode::Force3D;
        } else {
            res.ok = false;
            res.output = "Invalid npr2d mode '" + toks[1] + "'. Expected: auto, force_2d, or force_3d.";
            return res;
        }
        session.set_debug_npr_2d_override(mode);
        char buf[128];
        std::snprintf(buf, sizeof(buf), "npr2d override = %s (live npr_2d_mix=%.2f).",
                      npr2d_override_id(mode), session.snapshot().npr_2d_mix);
        res.ok = true;
        res.output = buf;
        return res;
    }

    if (cmd == "anomaly") {
        if (toks.size() < 2u) {
            res.ok = false;
            res.output = "Usage: anomaly <0.0..1.0 | auto>";
            return res;
        }
        const std::string arg = detail::to_lower_ascii(toks[1]);
        if (arg == "auto" || arg == "reset") {
            session.set_debug_anomaly_level(-1.0f);
            char buf[96];
            std::snprintf(buf, sizeof(buf), "anomaly_level reset to Auto (%.2f, stage %d).",
                          session.snapshot().anomaly_level, session.snapshot().anomaly_stage);
            res.ok = true;
            res.output = buf;
            return res;
        }
        float val = 0.0f;
        if (!detail::parse_strict_float(arg, val)) {
            res.ok = false;
            res.output = "Invalid anomaly value '" + toks[1] + "'. Expected 0.0..1.0 or 'auto'.";
            return res;
        }
        const float clamped = clamp_val(val, 0.0f, 1.0f);
        session.set_debug_anomaly_level(clamped);
        char buf[112];
        std::snprintf(buf, sizeof(buf), "anomaly_level = %.2f (stage %d)%s.",
                      session.snapshot().anomaly_level,
                      session.snapshot().anomaly_stage,
                      (std::fabs(val - clamped) > 1e-5f) ? " [clamped]" : "");
        res.ok = true;
        res.output = buf;
        return res;
    }

    if (cmd == "venue" || cmd == "theme") {
        if (toks.size() < 2u) {
            res.ok = false;
            res.output = "Usage: venue <office|school|nightclub|comic_con|urban|random>";
            return res;
        }
        const std::string arg = detail::to_lower_ascii(toks[1]);
        const std::string_view resolved = detail::resolve_venue_alias(arg);
        if (resolved.empty()) {
            res.ok = false;
            res.output = "Unknown venue '" + toks[1] + "'. Valid: office, school, nightclub, comic_con, urban, random.";
            return res;
        }
        // If currently in DawnAscension or non-lobby beat, reset cleanly into Lobby so the venue switch is immediate!
        const auto prev_beat = session.snapshot().beat;
        session.select_theme(resolved);
        if (prev_beat != GameBeat::Lobby) {
            session.start_new_run(session.snapshot().seed, session.snapshot().round_index, false, kCurrentRuleVersion);
        }
        res.ok = true;
        res.theme_changed = true;
        res.output = "Switched venue -> " + session.current_theme().id;
        return res;
    }

    if (cmd == "clues" || cmd == "clue") {
        if (toks.size() < 2u) {
            res.ok = false;
            res.output = "Usage: clues <all|reset|next|add 0..6>";
            return res;
        }
        const std::string sub = detail::to_lower_ascii(toks[1]);
        if (sub == "all") {
            const int added = session.unlock_all_urban_clues();
            char buf[120];
            std::snprintf(buf, sizeof(buf), "Unlocked all 7/7 Urban Anomalies clues (+%d new). Exit 8 OPEN!", added);
            res.ok = true;
            res.output = buf;
            return res;
        }
        if (sub == "reset" || sub == "clear") {
            session.reset_urban_clues();
            res.ok = true;
            res.output = "Reset Urban Anomalies clues to 0/7.";
            return res;
        }
        if (sub == "next") {
            const int idx = session.discover_next_urban_clue();
            if (idx < 0) {
                res.ok = true;
                res.output = "All 7/7 Urban Anomalies clues are already discovered!";
            } else {
                char buf[128];
                std::snprintf(buf, sizeof(buf), "Discovered clue #%d (%s). Total: %u/7.",
                              idx, kUrbanClues[static_cast<std::size_t>(idx)].id,
                              static_cast<unsigned>(session.snapshot().urban_clues_found_count));
                res.ok = true;
                res.output = buf;
            }
            return res;
        }
        if (sub == "add") {
            if (toks.size() < 3u) {
                res.ok = false;
                res.output = "Usage: clues add <0..6>";
                return res;
            }
            int idx = -1;
            if (!detail::parse_strict_int(toks[2], idx) || idx < 0 || idx >= static_cast<int>(kUrbanClueCount)) {
                res.ok = false;
                res.output = "Invalid clue index '" + toks[2] + "'. Must be integer 0..6.";
                return res;
            }
            const bool is_new = session.discover_urban_clue_by_index(static_cast<uint8_t>(idx));
            char buf[128];
            std::snprintf(buf, sizeof(buf), "Clue #%d (%s) %s. Total: %u/7.",
                          idx, kUrbanClues[static_cast<std::size_t>(idx)].id,
                          is_new ? "discovered" : "already found",
                          static_cast<unsigned>(session.snapshot().urban_clues_found_count));
            res.ok = true;
            res.output = buf;
            return res;
        }
        res.ok = false;
        res.output = "Unknown clues subcommand '" + toks[1] + "'. Expected: all, reset, next, or add <0..6>.";
        return res;
    }

    if (cmd == "dawn" || cmd == "exit8") {
        session.trigger_dawn_ascension();
        res.ok = true;
        res.output = "Launched Exit 8 Dawn Ascension finale!";
        return res;
    }

    if (cmd == "car" || cmd == "drive") {
        if (session.snapshot().exterior_venue_kind != ExteriorVenueKind::UrbanCircuit) {
            res.ok = false;
            res.output = "Car is only available in Urban Circuit. Run 'venue urban' first.";
            return res;
        }
        const bool ok = session.force_toggle_vehicle();
        res.ok = ok;
        res.output = ok
            ? (session.snapshot().in_vehicle ? "Entered Urban Circuit sports coupe." : "Exited sports coupe.")
            : "Cannot toggle vehicle in current game state.";
        return res;
    }

    res.ok = false;
    res.output = "Unknown command '" + toks[0] + "'. Type 'help' for available commands.";
    return res;
}

} // namespace gp
