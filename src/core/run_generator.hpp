#pragma once
// =============================================================================
// src/core/run_generator.hpp — Bit-Exact Round, Anomaly & Daily Seed Generator
// =============================================================================
// 1. State Invariants:
//    - Given identical (rule_version, seed, round_index, config), generated
//      urinal count (3..5), per-slot anomalies, safe urinal index, and global
//      anomalies are 100% bit-exact across Windows, Linux, macOS, and Wasm.
//    - Budget formula strictly obeys B(k) = min(10, 2 + floor(1.4 * (k - 1))).
//    - No generated anomaly set ever violates `conflicts_with`.
//    - Every generated restroom guarantees at least ONE low-risk safe urinal.
// 2. Ownership & Boundaries:
//    - Stateless generator functions reading GameConfig and mutating only a
//      local Pcg32. Zero UI/platform dependencies.
// 3. Concurrency & Performance Contract:
//    - Runs once per round transition (cold path); fully re-entrant & thread-safe.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::uniform_int_distribution, std::shuffle, or std::hash
//      (all are implementation-defined across standard libraries).
//    - NEVER encode unstable array indices into `?v=1&seed=` share links.
// =============================================================================

#include "compat.hpp"
#include "data_models.hpp"
#include "prng.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gp {

inline constexpr uint32_t kCurrentRuleVersion = 1;

struct ShareLinkParams {
    uint32_t rule_version{kCurrentRuleVersion};
    uint64_t seed{0};
    std::string drink_id{"tap_water"};
    bool has_seed{false};
    bool is_daily{false};
};

struct UrinalSlotSpec {
    uint8_t slot_index{0};
    bool is_safe_urinal{false};
    bool has_neighbor_left{false};
    bool has_neighbor_right{false};
    AnomalyMask local_anomalies{0};
    float combined_multiplier{1.0f};
    std::vector<std::string> local_anomaly_ids;
};

struct GeneratedRound {
    uint32_t rule_version{kCurrentRuleVersion};
    uint64_t seed{0};
    uint32_t round_index{1};
    int32_t budget{2};
    uint8_t urinal_count{3};
    uint8_t safe_urinal_index{0};
    AnomalyMask global_anomalies{0};
    std::vector<std::string> global_anomaly_ids;
    std::vector<UrinalSlotSpec> urinals;
    bool door_is_push{true};
    bool daily_challenge{false};
};

[[nodiscard]] constexpr int32_t compute_round_budget(uint32_t round_index) noexcept {
    const uint32_t k = round_index < 1u ? 1u : round_index;
    // B(k) = min(10, 2 + floor(1.4 * (k - 1))) using exact integer math: (14 * (k - 1)) / 10
    const int32_t raw = 2 + static_cast<int32_t>((14u * (k - 1u)) / 10u);
    return raw > 10 ? 10 : raw;
}

// Bit-exact Daily Toilet seed from YYYY-MM-DD (zero server required)
[[nodiscard]] constexpr uint64_t compute_daily_seed(int32_t year, int32_t month, int32_t day) noexcept {
    const uint64_t date_key =
        static_cast<uint64_t>(year) * 10000ULL +
        static_cast<uint64_t>(month) * 100ULL +
        static_cast<uint64_t>(day);
    return splitmix64(date_key ^ 0x601D349A8AB01A01ULL);
}

// Parse query string such as "?v=1&seed=88421&drink=sparkling_soda"
[[nodiscard]] inline ShareLinkParams parse_share_query(std::string_view query) {
    ShareLinkParams out{};
    if (!query.empty() && query.front() == '?') {
        query.remove_prefix(1);
    }
    while (!query.empty()) {
        const std::size_t amp = query.find('&');
        const std::string_view pair = (amp == std::string_view::npos) ? query : query.substr(0, amp);
        if (amp == std::string_view::npos) {
            query = {};
        } else {
            query.remove_prefix(amp + 1);
        }
        const std::size_t eq = pair.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view k = pair.substr(0, eq);
        const std::string_view v = pair.substr(eq + 1);

        auto parse_u64 = [](std::string_view s, uint64_t& dst) -> bool {
            if (s.empty()) return false;
            uint64_t acc = 0;
            for (char c : s) {
                if (c < '0' || c > '9') return false;
                acc = acc * 10ULL + static_cast<uint64_t>(c - '0');
            }
            dst = acc;
            return true;
        };

        if (k == "v") {
            uint64_t ver = 1;
            if (parse_u64(v, ver) && ver >= 1 && ver <= 999) {
                out.rule_version = static_cast<uint32_t>(ver);
            }
        } else if (k == "seed") {
            uint64_t sd = 0;
            if (parse_u64(v, sd)) {
                out.seed = sd;
                out.has_seed = true;
            }
        } else if (k == "drink" && !v.empty()) {
            out.drink_id = std::string(v);
        } else if (k == "daily" && (v == "1" || v == "true")) {
            out.is_daily = true;
        }
    }
    return out;
}

[[nodiscard]] inline std::string format_share_query(uint32_t rule_version, uint64_t seed, std::string_view drink_id) {
    std::string q = "?v=" + std::to_string(rule_version) + "&seed=" + std::to_string(seed);
    if (!drink_id.empty()) {
        q += "&drink=" + std::string(drink_id);
    }
    return q;
}

namespace detail {

[[nodiscard]] inline bool conflicts_with_any(
    const AnomalyDef& candidate,
    const std::vector<std::string>& picked_ids,
    const GameConfig& cfg) noexcept
{
    for (const auto& pid : picked_ids) {
        if (pid == candidate.id) return true;
        for (const auto& c : candidate.conflicts_with) {
            if (c == pid) return true;
        }
        if (const auto* existing = cfg.find_anomaly(pid)) {
            for (const auto& c : existing->conflicts_with) {
                if (c == candidate.id) return true;
            }
        }
    }
    return false;
}

[[nodiscard]] inline bool is_global_mount(std::string_view mount) noexcept {
    return mount == "global_lighting" || mount == "floor" || mount == "lobby_mirror" ||
           mount == "sink" || mount == "ceiling" || mount == "hand_dryer" || mount == "emitter";
}

} // namespace detail

[[nodiscard]] inline GeneratedRound generate_round(
    const GameConfig& cfg,
    uint64_t base_seed,
    uint32_t round_index,
    bool daily_challenge = false,
    uint32_t rule_version = kCurrentRuleVersion)
{
    GeneratedRound round{};
    round.rule_version = rule_version;
    round.seed = base_seed;
    round.round_index = round_index < 1u ? 1u : round_index;
    round.budget = compute_round_budget(round.round_index);
    round.daily_challenge = daily_challenge;

    const uint64_t round_seed = splitmix64(base_seed ^ (static_cast<uint64_t>(round.round_index) * 0x9E3779B97F4A7C15ULL) ^
                                           (static_cast<uint64_t>(rule_version) << 48U));
    Pcg32 rng(round_seed, 0xD00D1E55ULL);

    // 3..5 urinals per restroom
    round.urinal_count = static_cast<uint8_t>(3u + rng.next_bounded(3u));
    round.safe_urinal_index = static_cast<uint8_t>(rng.next_bounded(round.urinal_count));
    round.door_is_push = rng.next_bool(0.55f);

    // Build deterministic candidate index list and shuffle via PCG32
    std::vector<std::size_t> global_pool;
    std::vector<std::size_t> local_pool;
    for (std::size_t i = 0; i < cfg.anomalies.size(); ++i) {
        if (detail::is_global_mount(cfg.anomalies[i].mount_point)) {
            global_pool.push_back(i);
        } else {
            local_pool.push_back(i);
        }
    }
    rng.shuffle(std::span<std::size_t>(global_pool));
    rng.shuffle(std::span<std::size_t>(local_pool));

    // Spend ~60% of budget on global restroom / emitter anomalies
    int32_t global_budget = std::max<int32_t>(1, (round.budget * 6) / 10);
    int32_t spent_global = 0;
    for (std::size_t idx : global_pool) {
        const auto& a = cfg.anomalies[idx];
        if (spent_global + a.budget_cost > global_budget) continue;
        if (detail::conflicts_with_any(a, round.global_anomaly_ids, cfg)) continue;
        round.global_anomaly_ids.push_back(a.id);
        round.global_anomalies = set_anomaly(round.global_anomalies, a.bit);
        spent_global += a.budget_cost;
        if (spent_global >= global_budget) break;
    }

    // Populate each urinal slot; guarantee safe_urinal_index stays low-risk (no local hazards)
    round.urinals.resize(round.urinal_count);
    for (uint8_t s = 0; s < round.urinal_count; ++s) {
        auto& slot = round.urinals[s];
        slot.slot_index = s;
        slot.is_safe_urinal = (s == round.safe_urinal_index);
        slot.combined_multiplier = 1.0f;

        for (const auto& gid : round.global_anomaly_ids) {
            if (const auto* ga = cfg.find_anomaly(gid)) {
                slot.combined_multiplier *= ga->score_multiplier;
            }
        }

        if (slot.is_safe_urinal) {
            // Guaranteed safe urinal: no local hardware/social anomalies
            continue;
        }

        // Assign 1..2 local anomalies within remaining budget
        int32_t local_budget = std::max<int32_t>(2, round.budget - spent_global + 2);
        int32_t spent_local = 0;
        std::vector<std::string> combined_ids = round.global_anomaly_ids;

        std::vector<std::size_t> slot_pool = local_pool;
        rng.shuffle(std::span<std::size_t>(slot_pool));

        for (std::size_t idx : slot_pool) {
            const auto& a = cfg.anomalies[idx];
            if (spent_local + a.budget_cost > local_budget) continue;
            if (detail::conflicts_with_any(a, combined_ids, cfg)) continue;
            slot.local_anomaly_ids.push_back(a.id);
            combined_ids.push_back(a.id);
            slot.local_anomalies = set_anomaly(slot.local_anomalies, a.bit);
            slot.combined_multiplier *= a.score_multiplier;
            spent_local += a.budget_cost;
            if (slot.local_anomaly_ids.size() >= 2u) break;
        }

        // Social neighbor presence (Buffer Urinal Rule comedy)
        if (has_anomaly(slot.local_anomalies, AnomalyBit::ChattyBossNeighbor) ||
            has_anomaly(slot.local_anomalies, AnomalyBit::FirehoseNeighbor) ||
            has_anomaly(slot.local_anomalies, AnomalyBit::SideEyePeeker)) {
            if (s > 0) slot.has_neighbor_left = true;
            else slot.has_neighbor_right = true;
        }
    }

    return round;
}

} // namespace gp
