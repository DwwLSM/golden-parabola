#pragma once
// =============================================================================
// src/core/style_meter.hpp — Deadpan Style Meter (D -> SSS) & Art Critic Engine
// =============================================================================
// 1. State Invariants:
//    - Style gauge stays strictly in [0.0, 100.0] and maps monotonically to
//      ranks D < C < B < A < S < SSS.
//    - Signature combos (`tangent_poem`, `thunder_rain`, `dual_concerto`,
//      `blind_violin`, `negative_space`) track real gameplay durations/events.
//    - Pretentious exhibition titles & art critiques are 100% deterministic
//      from `(seed, rank, dominant_combo)`.
// 2. Ownership & Boundaries:
//    - Owned by GameSession; zero UI/render dependencies.
// 3. Concurrency & Performance Contract:
//    - update() runs at 120Hz with zero heap allocations; generate_art_label()
//      runs once at end-of-round.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT award SSS randomly or ignore floor-splatter penalties.
// =============================================================================

#include "compat.hpp"
#include "prng.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace gp {

enum class StyleRank : uint8_t {
    D = 0,
    C,
    B,
    A,
    S,
    SSS
};

[[nodiscard]] constexpr const char* style_rank_label(StyleRank r) noexcept {
    switch (r) {
        case StyleRank::D:   return "D";
        case StyleRank::C:   return "C";
        case StyleRank::B:   return "B";
        case StyleRank::A:   return "A";
        case StyleRank::S:   return "S";
        case StyleRank::SSS: return "SSS";
        default:             return "D";
    }
}

enum class StyleComboBit : uint32_t {
    None          = 0,
    TangentPoem   = 1u << 0, // <18deg side wall grazing for >= 3.0s
    ThunderRain   = 1u << 1, // Blasting BonusRing during Acoustic Masking
    DualConcerto  = 1u << 2, // Morning Split Stream both chains clean/on-target
    BlindViolin   = 1u << 3, // Faulty Sound Light dark blind-fire silent wall
    NegativeSpace = 1u << 4  // Zero floor splash + perfect Final Drop
};

struct ExhibitionArtMeta {
    std::string title_ascii; // Used on CPU bitmap card (always crisp)
    std::string title_zh;    // Shown in UTF-8 UI / web overlay
    std::string critique_ascii;
    std::string critique_zh;
    std::string title_loc_key{"art.title.0"};
    std::string critique_loc_key{"art.crit.0"};
    uint32_t catalog_number{1};
};

class StyleMeter {
public:
    void reset() noexcept {
        gauge_ = 18.0f;
        tangent_streak_sec_ = 0.0f;
        blind_silent_sec_ = 0.0f;
        dual_clean_sec_ = 0.0f;
        thunder_hits_ = 0;
        floor_splats_ = 0;
        combos_earned_ = 0;
        latest_combo_key_ = "";
        latest_combo_timer_ = 0.0f;
    }

    void tick(
        float dt,
        bool grazing_silent,
        bool hitting_bonus_ring_in_mask,
        bool dual_both_clean,
        bool lights_out_blind_silent,
        bool hitting_fly,
        bool floor_splat,
        bool fizz_chain) noexcept
    {
        if (latest_combo_timer_ > 0.0f) {
            latest_combo_timer_ = std::fmax(0.0f, latest_combo_timer_ - dt);
        }

        // Gentle baseline decay so player stays engaged
        gauge_ = std::fmax(0.0f, gauge_ - dt * 1.15f);

        if (grazing_silent) {
            gauge_ += dt * 5.8f;
            tangent_streak_sec_ += dt;
            if (tangent_streak_sec_ >= 3.0f && (combos_earned_ & static_cast<uint32_t>(StyleComboBit::TangentPoem)) == 0u) {
                award_combo(StyleComboBit::TangentPoem, "style.tangent_poem", 14.0f);
            }
        } else {
            tangent_streak_sec_ = 0.0f;
        }

        if (hitting_bonus_ring_in_mask) {
            gauge_ += dt * (fizz_chain ? 15.5f : 11.5f);
            ++thunder_hits_;
            if (thunder_hits_ >= 45 && (combos_earned_ & static_cast<uint32_t>(StyleComboBit::ThunderRain)) == 0u) {
                award_combo(StyleComboBit::ThunderRain, "style.thunder_rain", 16.0f);
            }
        }

        if (dual_both_clean) {
            gauge_ += dt * 8.5f;
            dual_clean_sec_ += dt;
            if (dual_clean_sec_ >= 2.0f && (combos_earned_ & static_cast<uint32_t>(StyleComboBit::DualConcerto)) == 0u) {
                award_combo(StyleComboBit::DualConcerto, "style.dual_concerto", 18.0f);
            }
        }

        if (lights_out_blind_silent) {
            gauge_ += dt * 9.0f;
            blind_silent_sec_ += dt;
            if (blind_silent_sec_ >= 2.2f && (combos_earned_ & static_cast<uint32_t>(StyleComboBit::BlindViolin)) == 0u) {
                award_combo(StyleComboBit::BlindViolin, "style.blind_violin", 18.0f);
            }
        }

        if (hitting_fly) {
            gauge_ += dt * 10.0f;
            if (fly_popup_cooldown_ <= 0.0f) {
                latest_combo_key_ = "style.fly_hit";
                latest_combo_timer_ = 1.4f;
                ++combo_event_seq_;
                fly_popup_cooldown_ = 2.0f;
            }
        }
        if (fly_popup_cooldown_ > 0.0f) {
            fly_popup_cooldown_ = std::fmax(0.0f, fly_popup_cooldown_ - dt);
        }
        if (fizz_chain && fizz_popup_cooldown_ <= 0.0f) {
            latest_combo_key_ = "style.fizz_chain";
            latest_combo_timer_ = 1.4f;
            ++combo_event_seq_;
            fizz_popup_cooldown_ = 2.4f;
        }
        if (fizz_popup_cooldown_ > 0.0f) {
            fizz_popup_cooldown_ = std::fmax(0.0f, fizz_popup_cooldown_ - dt);
        }

        if (floor_splat) {
            ++floor_splats_;
            gauge_ -= dt * 16.0f;
        }

        gauge_ = clamp_val(gauge_, 0.0f, 100.0f);
    }

    void on_final_drop(bool perfect) noexcept {
        if (perfect) {
            gauge_ = clamp_val(gauge_ + 12.0f, 0.0f, 100.0f);
            if (floor_splats_ == 0u) {
                award_combo(StyleComboBit::NegativeSpace, "style.negative_space", 15.0f);
            }
        } else {
            gauge_ = clamp_val(gauge_ - 6.0f, 0.0f, 100.0f);
        }
    }

    void on_exit_bonus(float delta) noexcept {
        gauge_ = clamp_val(gauge_ + delta, 0.0f, 100.0f);
    }

    void on_prop_bonus(float delta_gauge, const char* combo_loc_key) noexcept {
        gauge_ = clamp_val(gauge_ + delta_gauge, 0.0f, 100.0f);
        if (combo_loc_key && combo_loc_key[0] != '\0') {
            latest_combo_key_ = combo_loc_key;
            latest_combo_timer_ = 1.6f;
            ++combo_event_seq_;
        }
    }

    [[nodiscard]] StyleRank rank() const noexcept {
        if (gauge_ >= 90.0f) return StyleRank::SSS;
        if (gauge_ >= 76.0f) return StyleRank::S;
        if (gauge_ >= 60.0f) return StyleRank::A;
        if (gauge_ >= 44.0f) return StyleRank::B;
        if (gauge_ >= 26.0f) return StyleRank::C;
        return StyleRank::D;
    }

    [[nodiscard]] float rank_multiplier() const noexcept {
        switch (rank()) {
            case StyleRank::SSS: return 2.00f;
            case StyleRank::S:   return 1.65f;
            case StyleRank::A:   return 1.35f;
            case StyleRank::B:   return 1.15f;
            case StyleRank::C:   return 1.00f;
            case StyleRank::D:
            default:             return 0.85f;
        }
    }

    [[nodiscard]] float gauge() const noexcept { return gauge_; }
    [[nodiscard]] uint32_t combos_mask() const noexcept { return combos_earned_; }
    [[nodiscard]] uint32_t floor_splat_ticks() const noexcept { return floor_splats_; }
    [[nodiscard]] const char* latest_combo_key() const noexcept { return latest_combo_key_; }
    [[nodiscard]] float latest_combo_timer() const noexcept { return latest_combo_timer_; }
    [[nodiscard]] uint32_t combo_event_seq() const noexcept { return combo_event_seq_; }

    [[nodiscard]] ExhibitionArtMeta generate_art_meta(uint64_t seed, uint32_t round_index) const {
        Pcg32 rng(seed ^ (static_cast<uint64_t>(round_index) << 17U), 0xA87C417CULL);
        ExhibitionArtMeta m{};
        m.catalog_number = 1u + rng.next_bounded(999u);

        static constexpr const char* kTitlesEn[6] = {
            "SILENCE OF TILE NO. 2",
            "BREEZE AT 3PM IN PORCELAIN",
            "TANGENT SONATA IN AMBER",
            "THUNDER MASKING NOCTURNE",
            "HYDRODYNAMIC SOLITUDE",
            "BIFURCATED MORNING STUDY"
        };
        static constexpr const char* kTitlesZh[6] = {
            "《午后三点微风与二号瓷砖的沉默》",
            "《白炽灯下的切线静物诗》",
            "《烘手机轰鸣中的黄金狂想曲》",
            "《男厕隔一格定律变奏》",
            "《瓷釉与流体的克制对话》",
            "《清晨双弦失控研究》"
        };
        static constexpr const char* kCritEn[6] = {
            "A BRAVE REJECTION OF SPLASH.",
            "SUBLIME ACOUSTIC RESTRAINT.",
            "PURE GEOMETRIC DIGNITY.",
            "CHAOTIC YET STRANGELY POETIC.",
            "THE CURATOR WEPT QUIETLY.",
            "BOLD USE OF NEGATIVE SPACE."
        };
        static constexpr const char* kCritZh[6] = {
            "“以近乎冷酷的切线克制，完成了对公厕声学秩序的诗意致敬。”",
            "“在烘手机轰鸣的缝隙中骤然释放张力，堪称当代流体极简主义范本。”",
            "“策展人凝视此作良久，默默将防滑警示牌挪远了三公分。”",
            "“虽有轻微越界溅射，却意外流露出后现代打工人无可奈何的荒诞感。”",
            "“每一道弧线都在向重力妥协，又在最后一滴前顽强守住了体面。”",
            "“极具张力的双轨构图，仿佛两位互不相识的灵魂在同一瓷壁擦肩。”"
        };

        const uint32_t ti = rng.next_bounded(6u);
        const uint32_t ci = rng.next_bounded(6u);
        m.title_ascii = std::string(kTitlesEn[ti]) + " NO." + std::to_string(m.catalog_number);
        m.title_zh = std::string(kTitlesZh[ti]) + " No." + std::to_string(m.catalog_number);
        m.critique_ascii = kCritEn[ci];
        m.critique_zh = kCritZh[ci];
        m.title_loc_key = "art.title." + std::to_string(ti);
        m.critique_loc_key = "art.crit." + std::to_string(ci);
        return m;
    }

private:
    void award_combo(StyleComboBit bit, const char* key, float bonus_gauge) noexcept {
        combos_earned_ |= static_cast<uint32_t>(bit);
        gauge_ = clamp_val(gauge_ + bonus_gauge, 0.0f, 100.0f);
        latest_combo_key_ = key;
        latest_combo_timer_ = 2.4f;
        ++combo_event_seq_;
    }

    float gauge_{18.0f};
    float tangent_streak_sec_{0.0f};
    float blind_silent_sec_{0.0f};
    float dual_clean_sec_{0.0f};
    float fly_popup_cooldown_{0.0f};
    float fizz_popup_cooldown_{0.0f};
    uint32_t thunder_hits_{0};
    uint32_t floor_splats_{0};
    uint32_t combos_earned_{0};
    uint32_t combo_event_seq_{0};
    const char* latest_combo_key_{""};
    float latest_combo_timer_{0.0f};
};

} // namespace gp
