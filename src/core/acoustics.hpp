#pragma once
// =============================================================================
// src/core/acoustics.hpp — Procedural SPL Physics & Acoustic Masking Windows
// =============================================================================
// 1. State Invariants:
//    - Raw SPL L_raw is clamped to [28.0, 88.0] dB.
//    - Penalized SPL L_penalized is clamped to [28.0, L_raw] and drops cleanly
//      toward 28.0 dB when masking strength M(t) approaches 1.0.
//    - Every masking event provides a 0.6s telegraph lead-in and a 0.5s fade-out
//      warning before noise drops.
// 2. Ownership & Boundaries:
//    - Headless acoustic solver and scheduler; produces scalar parameters
//      consumed by scoring AND by miniaudio DSP (zero audio backend dependency).
// 3. Concurrency & Performance Contract:
//    - Fixed-size array of up to 8 masking windows per run; zero heap
//      allocation during simulation updates.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT hardcode random masking triggers with rand(); always schedule via
//      Pcg32 at run start or deterministic anomaly timers.
//    - Do NOT couple acoustic scoring directly to audio callback threads.
// =============================================================================

#include "compat.hpp"
#include "prng.hpp"
#include "urinal_sdf.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

enum class MaskingSource : uint8_t {
    None = 0,
    HandDryer,
    AdjacentFlush,
    JanitorCart,
    StreetDrill,
    SquareDanceDryer,
    RunawaySensor,
    FirehoseNeighbor,
    SpeakerMusic
};

enum class MaskingPhase : uint8_t {
    Inactive = 0,
    Telegraph, // 0.6s audio-visual lead-in
    Active,    // Full masking — penalty zeroed, blast the gold ring!
    Fading     // Last 0.5s warning — snap back to silent wall!
};

struct MaskingWindow {
    float start_sec{0.0f};
    float duration_sec{3.0f};
    float strength{1.0f};
    MaskingSource source{MaskingSource::HandDryer};
};

struct AcousticSample {
    float raw_db{28.0f};
    float penalized_db{28.0f};
    float masking_strength{0.0f}; // M(t) in [0, 1]
    MaskingPhase masking_phase{MaskingPhase::Inactive};
    MaskingSource active_source{MaskingSource::None};
    float hiss_gain{0.0f};        // High-frequency wall grazing synthesis gain
    float splash_gain{0.0f};      // Low-frequency pit bubble synthesis gain
    float reverb_send{0.35f};     // Tiled room reverb level
};

struct AcousticParams {
    float alpha{145.0f};
    float gamma{2.25f};
    float delta_l_mask{48.0f}; // Max dB masked during M(t) = 1.0
    float k_mat_silent_side{0.42f};
    float k_mat_water_pit{4.80f};
    float k_mat_bonus_ring{5.20f};
    float k_mat_target_fly{0.70f};
    float k_mat_rim_lip{2.30f};
    float k_mat_floor_out{3.10f};
};

[[nodiscard]] constexpr float material_acoustic_factor(const AcousticParams& ap, HitZone z) noexcept {
    switch (z) {
        case HitZone::SilentSide: return ap.k_mat_silent_side;
        case HitZone::WaterPit:   return ap.k_mat_water_pit;
        case HitZone::BonusRing:  return ap.k_mat_bonus_ring;
        case HitZone::TargetFly:  return ap.k_mat_target_fly;
        case HitZone::RimLip:     return ap.k_mat_rim_lip;
        case HitZone::FloorOut:   return ap.k_mat_floor_out;
        case HitZone::None:
        default:                  return 0.0f;
    }
}

class AcousticMaskingScheduler {
public:
    static constexpr std::size_t kMaxWindows = 8;
    static constexpr float kTelegraphLeadSec = 0.6f;
    static constexpr float kFadeWarningSec = 0.5f;

    void schedule_for_run(Pcg32& rng, float estimated_duration_sec,
                          bool has_square_dance, bool has_runaway_sensor, bool has_firehose) noexcept {
        count_ = 0;
        const float safe_dur = clamp_val(estimated_duration_sec, 12.0f, 45.0f);
        // Base 2..3 environmental masking windows evenly spaced with jitter
        const std::size_t base_count = rng.next_bool(0.55f) ? 3U : 2U;
        static constexpr MaskingSource kBaseSources[4] = {
            MaskingSource::HandDryer,
            MaskingSource::AdjacentFlush,
            MaskingSource::JanitorCart,
            MaskingSource::StreetDrill
        };

        const float usable_start = 3.2f;
        const float usable_end = safe_dur - 3.6f;
        const float stride = (usable_end - usable_start) / static_cast<float>(base_count);

        for (std::size_t i = 0; i < base_count && count_ < kMaxWindows; ++i) {
            const float slot_begin = usable_start + static_cast<float>(i) * stride;
            MaskingWindow w{};
            w.start_sec = slot_begin + rng.next_range_f(0.15f, std::fmax(0.25f, stride * 0.35f));
            w.duration_sec = rng.next_range_f(2.5f, 3.5f);
            w.strength = 1.0f;
            w.source = kBaseSources[rng.next_bounded(4U)];
            windows_[count_++] = w;
        }

        // Extra rhythmic or chaotic windows granted by specific anomalies
        if (has_square_dance && count_ < kMaxWindows) {
            windows_[count_++] = MaskingWindow{4.8f, 3.2f, 0.95f, MaskingSource::SquareDanceDryer};
        }
        if (has_runaway_sensor && count_ < kMaxWindows) {
            windows_[count_++] = MaskingWindow{9.5f, 2.6f, 0.90f, MaskingSource::RunawaySensor};
        }
        if (has_firehose && count_ < kMaxWindows) {
            windows_[count_++] = MaskingWindow{14.2f, 3.0f, 0.92f, MaskingSource::FirehoseNeighbor};
        }
    }

    struct MaskingQuery {
        float strength{0.0f};
        MaskingPhase phase{MaskingPhase::Inactive};
        MaskingSource source{MaskingSource::None};
    };

    [[nodiscard]] MaskingQuery evaluate(float elapsed_sec) const noexcept {
        MaskingQuery best{};
        for (std::size_t i = 0; i < count_; ++i) {
            const auto& w = windows_[i];
            const float t_rel = elapsed_sec - w.start_sec;
            if (t_rel >= -kTelegraphLeadSec && t_rel < 0.0f) {
                if (best.phase == MaskingPhase::Inactive) {
                    best.phase = MaskingPhase::Telegraph;
                    best.source = w.source;
                    best.strength = smoothstep_f(-kTelegraphLeadSec, 0.0f, t_rel) * 0.20f;
                }
            } else if (t_rel >= 0.0f && t_rel <= w.duration_sec) {
                const float rem = w.duration_sec - t_rel;
                float s = w.strength;
                MaskingPhase p = MaskingPhase::Active;
                if (rem <= kFadeWarningSec) {
                    p = MaskingPhase::Fading;
                    s = w.strength * (0.45f + 0.55f * (rem / kFadeWarningSec));
                }
                if (s >= best.strength) {
                    best.strength = s;
                    best.phase = p;
                    best.source = w.source;
                }
            }
        }
        return best;
    }

    [[nodiscard]] std::size_t window_count() const noexcept { return count_; }
    [[nodiscard]] const MaskingWindow& window(std::size_t i) const noexcept { return windows_[i]; }

private:
    std::array<MaskingWindow, kMaxWindows> windows_{};
    std::size_t count_{0};
};

[[nodiscard]] inline AcousticSample compute_acoustics(
    const AcousticParams& ap,
    float pressure_p,
    float impact_speed,
    float incidence_cos,
    HitZone zone,
    const AcousticMaskingScheduler::MaskingQuery& mq,
    bool overpressured_splash_double) noexcept
{
    AcousticSample out{};
    out.masking_strength = clamp_val(mq.strength, 0.0f, 1.0f);
    out.masking_phase = mq.phase;
    out.active_source = mq.source;

    if (zone == HitZone::None || pressure_p <= 1e-4f) {
        out.raw_db = 28.0f;
        out.penalized_db = 28.0f;
        return out;
    }

    float k_mat = material_acoustic_factor(ap, zone);
    if (overpressured_splash_double && (zone == HitZone::WaterPit || zone == HitZone::BonusRing)) {
        k_mat *= 2.0f;
    }

    const float c = clamp_val(incidence_cos, 0.0f, 1.0f);
    const float energy = ap.alpha * k_mat * pressure_p * (impact_speed * impact_speed) * std::pow(c, ap.gamma);
    out.raw_db = clamp_val(28.0f + 10.0f * std::log10(1.0f + std::fmax(0.0f, energy)), 28.0f, 88.0f);

    // During active masking window (M >= 0.85), penalized acoustic exposure drops to silent baseline
    const float effective_mask = (mq.phase == MaskingPhase::Active) ? 1.0f : out.masking_strength;
    out.penalized_db = std::fmax(28.0f, out.raw_db - effective_mask * ap.delta_l_mask);

    // Synthesis bus feeds
    const float norm_intensity = clamp_val((out.raw_db - 28.0f) / 60.0f, 0.0f, 1.0f);
    if (zone == HitZone::WaterPit || zone == HitZone::BonusRing) {
        out.splash_gain = norm_intensity;
        out.hiss_gain = norm_intensity * 0.25f;
    } else {
        out.hiss_gain = clamp_val(0.15f + norm_intensity * 0.75f, 0.0f, 1.0f);
        out.splash_gain = (zone == HitZone::RimLip || zone == HitZone::FloorOut) ? norm_intensity * 0.55f : 0.05f;
    }
    return out;
}

} // namespace gp
