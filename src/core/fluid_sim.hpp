#pragma once
// =============================================================================
// src/core/fluid_sim.hpp — Fixed 1/120s Zero-Alloc Dual-Stream Fluid Physics
// =============================================================================
// 1. State Invariants:
//    - Fixed physics step dt = 1.0f / 120.0f.
//    - Remaining volume fraction tau in [0.0, 1.0]; smooth tail decay window
//      S_tail(tau) tapers cleanly across tau in [0.03, 0.12], handing off to
//      Final Drop Metaphysics once tau < 0.03.
//    - Primary & secondary chains each hold exactly kMaxNodes = 72 pre-allocated
//      nodes. When Morning Split Stream is active, both chains share the SAME
//      volume pool (exact total volume conservation: primary_share + secondary_share == 1.0).
//    - Base flow pressure P(tau) is strictly non-negative (>= 0.0f).
// 2. Ownership & Boundaries:
//    - Owned by GameSession; reads UrinalSdfParams, DrinkDef, FeelProfile, and
//      AnomalyMask. Zero rendering, SDL, or audio library dependencies.
// 3. Concurrency & Performance Contract:
//    - ZERO heap allocations inside step() or trace_stream(). All nodes, stain
//      marks, and trajectory traces live in fixed-capacity std::array buffers.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER call push_back/new/malloc inside step().
//    - Do NOT apply variable frame delta directly to ballistic integration;
//      always accumulate and step in fixed 1/120s ticks.
// =============================================================================

#include "acoustics.hpp"
#include "compat.hpp"
#include "data_models.hpp"
#include "math.hpp"
#include "prng.hpp"
#include "urinal_sdf.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

struct StreamNode {
    Vec3 position{};
    Vec3 velocity{};
    float radius{0.008f};
    bool active{false};
};

struct StreamChain {
    static constexpr std::size_t kMaxNodes = 72;
    std::array<StreamNode, kMaxNodes> nodes{};
    std::size_t active_count{0};
    SdfHitResult impact{};
    float flow_rate{0.0f};
};

struct SplatMark {
    Vec3 position{};
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float radius{0.03f};
    float alpha{0.75f};
    bool active{false};
};

struct FluidTuning {
    float p_max{3.85f};             // Base muzzle speed (m/s)
    float k1_ramp{48.0f};           // Snappy startup ramp-up slope (~0.35s to full arc)
    float epsilon_ramp{0.025f};
    float gravity{9.81f};
    float air_drag{0.24f};
    float tail_low{0.03f};          // Handoff to Final Drop Metaphysics
    float tail_high{0.12f};         // Begin smooth taper S_tail(tau)
    float base_duration_sec{22.0f}; // Nominal total main-stream duration
    float fan_wind_amp{3.20f};      // Reversed exhaust fan lateral sinusoidal accel (m/s^2)
    float fan_wind_freq{1.45f};     // rad/s
    float split_base_angle{0.12f};  // Default half-separation rad for Morning Split Stream
};

struct FluidStepInput {
    float aim_yaw{0.0f};            // Primary aim yaw (rad, 0 = straight -Z)
    float aim_pitch{-0.22f};        // Primary aim pitch (rad)
    float split_yaw_offset{0.0f};   // Secondary stream independent yaw adjust (Q/E or 2nd finger)
    float split_spread_delta{0.0f}; // Spread tweak
    float pressure_mod{1.0f};       // User throttle [0.55, 1.25]
    float stance_z_offset{0.0f};    // Desktop W/S lean forward (-0.12m) or sniper back (+0.28m)
    float lateral_x_offset{0.0f};   // Wet-tile body slip X position
    float sneeze_pitch_kick{0.0f};  // Instantaneous sneeze pitch surge (rad)
    bool holding_breath{false};
    bool firing{true};
    bool force_split_stream{false}; // Temporary wild-drink gamble split-stream quirk
};

struct FluidStepOutput {
    float pressure{0.0f};
    float tau_remaining{1.0f};
    bool entered_final_drop{false};
    AcousticSample primary_acoustics{};
    AcousticSample secondary_acoustics{};
    AcousticSample combined_acoustics{};
    Vec3 fly_position{};
};

class FluidSimulator {
public:
    static constexpr float kFixedDt = 1.0f / 120.0f;
    static constexpr std::size_t kMaxSplats = 128;

    void reset(
        const UrinalSdfParams& sdf_params,
        const DrinkDef& drink,
        const FeelProfile& feel,
        AnomalyMask anomalies,
        float hold_it_tension,
        uint64_t sim_seed) noexcept
    {
        sdf_ = sdf_params;
        drink_ = drink;
        feel_ = feel;
        anomalies_ = anomalies;
        hold_it_tension_ = clamp_val(hold_it_tension, 0.0f, 1.0f);
        rng_.reseed(sim_seed, 0xF101D51BULL);

        tau_ = 1.0f;
        elapsed_sec_ = 0.0f;
        total_volume_emitted_ = 0.0f;
        primary_volume_emitted_ = 0.0f;
        secondary_volume_emitted_ = 0.0f;
        splat_cursor_ = 0;
        splat_cooldown_ticks_ = 0;
        for (auto& s : splats_) s.active = false;
        primary_.active_count = 0;
        secondary_.active_count = 0;
        primary_.impact = {};
        secondary_.impact = {};
        fly_pos_ = sdf_.fly_center;
    }

    // Smooth tail window S_tail(tau) on [0.03, 0.12]
    [[nodiscard]] float compute_smooth_tail(float tau) const noexcept {
        if (tau <= tuning_.tail_low) return 0.0f;
        if (tau >= tuning_.tail_high) return 1.0f;
        return smoothstep_f(tuning_.tail_low, tuning_.tail_high, tau);
    }

    // Exact pressure formula from PROPOSAL Section 6:
    // P(tau) = max(0, P_max * (1 - exp(-k1*(1-tau+eps))) * (0.05 + 0.95*tau^decay) * S_tail(tau) + eta_hiccup + eta_drink)
    [[nodiscard]] float compute_pressure(float tau, float t_sec, float user_mod) const noexcept {
        const float s_tail = compute_smooth_tail(tau);
        if (s_tail <= 0.0f) return 0.0f;

        float p_max = tuning_.p_max * drink_.pressure_scale;
        // Overpressured Hold anomaly: +40% muzzle velocity
        if (has_anomaly(anomalies_, AnomalyBit::OverpressuredHold)) {
            p_max *= 1.40f;
        }
        // Hold-It Tension burst in the opening 2.5 seconds
        const float opening_burst = 1.0f + hold_it_tension_ * 0.32f * std::exp(-t_sec * 1.15f);
        p_max *= opening_burst * clamp_val(user_mod, 0.50f, 1.30f);

        const float ramp = 1.0f - std::exp(-tuning_.k1_ramp * (1.0f - tau + tuning_.epsilon_ramp));
        const float decay = 0.05f + 0.95f * std::pow(clamp_val(tau, 0.0f, 1.0f), drink_.decay_exponent);

        // Hiccup pulsing stream anomaly: sharp dip every ~2.5s then rebound
        float eta_hiccup = 0.0f;
        if (has_anomaly(anomalies_, AnomalyBit::HiccupPulsingStream)) {
            const float cycle = std::fmod(t_sec, 2.5f);
            if (cycle > 1.85f && cycle < 2.25f) {
                const float phase = (cycle - 1.85f) / 0.40f;
                eta_hiccup = -0.62f * p_max * std::sin(phase * kPi);
            } else if (cycle >= 2.25f) {
                const float phase = (cycle - 2.25f) / 0.25f;
                eta_hiccup = 0.24f * p_max * std::sin(phase * kPi);
            }
        }

        // Drink oscillation (Iced Americano jitter / Soda fizz)
        const float eta_drink =
            p_max * drink_.oscillation_amp * std::sin(t_sec * drink_.oscillation_freq * kTwoPi);

        const float raw_p = p_max * ramp * decay * s_tail + eta_hiccup + eta_drink;
        return std::fmax(0.0f, raw_p);
    }

    [[nodiscard]] Vec3 compute_wind_accel(float t_sec) const noexcept {
        Vec3 wind{0.0f, 0.0f, 0.0f};
        if (has_anomaly(anomalies_, AnomalyBit::ReversedExhaustFan)) {
            // Sinusoidal S-curve crosswind
            wind.x += tuning_.fan_wind_amp * std::sin(t_sec * tuning_.fan_wind_freq);
            wind.z += 0.35f * tuning_.fan_wind_amp * std::cos(t_sec * tuning_.fan_wind_freq * 0.7f);
        }
        return wind;
    }

    [[nodiscard]] Vec3 compute_fly_position(float t_sec) const noexcept {
        Vec3 pos = sdf_.fly_center;
        if (has_anomaly(anomalies_, AnomalyBit::AwakenedFlySticker)) {
            // Lissajous figure-8 trajectory on the curved porcelain back wall
            const float w = 1.65f;
            pos.x += 0.105f * std::sin(w * t_sec);
            pos.y += 0.075f * std::sin(2.0f * w * t_sec);
        }
        return pos;
    }

    FluidStepOutput step(
        const FluidStepInput& in,
        const AcousticParams& acoustic_params,
        const AcousticMaskingScheduler::MaskingQuery& masking) noexcept
    {
        FluidStepOutput out{};
        elapsed_sec_ += kFixedDt;
        fly_pos_ = compute_fly_position(elapsed_sec_);
        out.fly_position = fly_pos_;

        if (!in.firing || tau_ <= tuning_.tail_low) {
            primary_.active_count = 0;
            secondary_.active_count = 0;
            primary_.impact = {};
            secondary_.impact = {};
            out.tau_remaining = tau_;
            out.entered_final_drop = (tau_ <= tuning_.tail_low);
            return out;
        }

        const float pressure = compute_pressure(tau_, elapsed_sec_, in.pressure_mod);
        out.pressure = pressure;

        // Volume consumption proportional to normalized flow (total duration scaled by drink)
        const float duration_sec = tuning_.base_duration_sec * drink_.duration_scale;
        const float d_tau = (kFixedDt / std::fmax(5.0f, duration_sec)) *
                            clamp_val(0.35f + 0.65f * (pressure / std::fmax(0.5f, tuning_.p_max)), 0.15f, 1.85f);
        const float actual_d_tau = std::fmin(tau_, d_tau);
        tau_ = std::fmax(0.0f, tau_ - actual_d_tau);
        total_volume_emitted_ += actual_d_tau;

        const bool split_active = has_anomaly(anomalies_, AnomalyBit::MorningSplitStream) || in.force_split_stream;
        // Volume conservation across split streams: 55% primary + 45% secondary == 100%
        const float primary_share = split_active ? 0.55f : 1.0f;
        const float secondary_share = split_active ? 0.45f : 0.0f;
        primary_volume_emitted_ += actual_d_tau * primary_share;
        secondary_volume_emitted_ += actual_d_tau * secondary_share;

        // Emitter origin in urinal local space (standing directly over the front basin lip; W/S steps back for Sniper Mode)
        const float nozzle_z = -0.12f + clamp_val(in.stance_z_offset, -0.06f, 0.32f);
        const Vec3 origin{clamp_val(in.lateral_x_offset, -0.35f, 0.35f), 0.90f, nozzle_z};

        // Tremor & scatter (dampened while holding breath)
        const float breath_scale = in.holding_breath ? feel_.breath_steadiness_scale : 1.0f;
        float tremor = 0.008f + hold_it_tension_ * 0.022f * std::exp(-elapsed_sec_ * 0.9f);
        if (has_anomaly(anomalies_, AnomalyBit::OverpressuredHold)) tremor += 0.020f;
        if (has_anomaly(anomalies_, AnomalyBit::LaggingMirrorSelf)) tremor += 0.010f;
        tremor += drink_.recoil_scatter;
        tremor *= breath_scale;

        const float jitter_yaw = tremor * std::sin(elapsed_sec_ * 17.3f + 0.5f);
        const float jitter_pitch = tremor * std::cos(elapsed_sec_ * 13.7f);

        const float base_yaw = in.aim_yaw + jitter_yaw;
        const float base_pitch = in.aim_pitch + jitter_pitch + in.sneeze_pitch_kick;

        const Vec3 wind = compute_wind_accel(elapsed_sec_);
        const float eff_fly_r = sdf_.fly_radius * feel_.fly_radius_scale;
        const bool bonus_ring_on = (masking.phase == MaskingPhase::Active || masking.phase == MaskingPhase::Fading);

        if (!split_active) {
            trace_chain(primary_, origin, base_yaw, base_pitch, pressure, 1.0f, wind, eff_fly_r, bonus_ring_on);
            secondary_.active_count = 0;
            secondary_.impact = {};
        } else {
            const float half_sep = clamp_val(tuning_.split_base_angle + in.split_spread_delta, 0.05f, 0.36f);
            // Conservation: velocity slightly modulated by share sqrt while radius scales by sqrt(share)
            trace_chain(primary_, origin, base_yaw - half_sep, base_pitch,
                        pressure * 0.96f, primary_share, wind, eff_fly_r, bonus_ring_on);
            trace_chain(secondary_, origin, base_yaw + half_sep + in.split_yaw_offset,
                        base_pitch + 0.03f, pressure * 0.92f, secondary_share, wind, eff_fly_r, bonus_ring_on);
        }

        // Compute acoustics for primary & secondary streams
        const bool over_double = has_anomaly(anomalies_, AnomalyBit::OverpressuredHold);
        const float p_speed = primary_.active_count > 0 ? length(primary_.nodes[primary_.active_count - 1].velocity) : 0.0f;
        out.primary_acoustics = compute_acoustics(
            acoustic_params, pressure * primary_share, p_speed,
            primary_.impact.incidence_cos, primary_.impact.zone, masking, over_double);

        if (split_active && secondary_.active_count > 0) {
            const float s_speed = length(secondary_.nodes[secondary_.active_count - 1].velocity);
            out.secondary_acoustics = compute_acoustics(
                acoustic_params, pressure * secondary_share, s_speed,
                secondary_.impact.incidence_cos, secondary_.impact.zone, masking, over_double);

            // Energetic decibel sum: 10 * log10(10^(L1/10) + 10^(L2/10))
            auto combine_db = [](float a, float b) noexcept -> float {
                const float pa = std::pow(10.0f, a * 0.1f);
                const float pb = std::pow(10.0f, b * 0.1f);
                return clamp_val(10.0f * std::log10(pa + pb), 28.0f, 88.0f);
            };
            out.combined_acoustics = out.primary_acoustics;
            out.combined_acoustics.raw_db = combine_db(out.primary_acoustics.raw_db, out.secondary_acoustics.raw_db);
            const float eff_mask = (masking.phase == MaskingPhase::Active) ? 1.0f : masking.strength;
            out.combined_acoustics.penalized_db =
                std::fmax(28.0f, out.combined_acoustics.raw_db - eff_mask * acoustic_params.delta_l_mask);
            out.combined_acoustics.hiss_gain =
                clamp_val(out.primary_acoustics.hiss_gain + out.secondary_acoustics.hiss_gain * 0.65f, 0.0f, 1.0f);
            out.combined_acoustics.splash_gain =
                clamp_val(out.primary_acoustics.splash_gain + out.secondary_acoustics.splash_gain * 0.65f, 0.0f, 1.0f);
        } else {
            out.combined_acoustics = out.primary_acoustics;
        }

        // Record cartoon floor/rim water splat marks without heap allocation
        record_splat_if_needed(primary_.impact);
        if (split_active) record_splat_if_needed(secondary_.impact);

        out.tau_remaining = tau_;
        out.entered_final_drop = (tau_ <= tuning_.tail_low);
        return out;
    }

    void clear_splats() noexcept {
        splat_cursor_ = 0;
        splat_cooldown_ticks_ = 0;
        for (auto& s : splats_) s.active = false;
    }

    void record_external_splat(Vec3 position, Vec3 normal = {0.0f, 1.0f, 0.0f}, float radius = 0.064f, float alpha = 0.86f) noexcept {
        SplatMark& m = splats_[splat_cursor_];
        m.position = position;
        m.normal = normalize_safe(normal, {0.0f, 1.0f, 0.0f});
        m.radius = clamp_val(radius, 0.015f, 0.12f);
        m.alpha = clamp_val(alpha, 0.20f, 0.96f);
        m.active = true;
        splat_cursor_ = (splat_cursor_ + 1u) % kMaxSplats;
    }

    void set_urinal_sdf(const UrinalSdfParams& sdf_params) noexcept {
        sdf_ = sdf_params;
    }

    [[nodiscard]] const UrinalSdfParams& urinal_sdf() const noexcept { return sdf_; }

    [[nodiscard]] const StreamChain& primary_chain() const noexcept { return primary_; }
    [[nodiscard]] const StreamChain& secondary_chain() const noexcept { return secondary_; }
    [[nodiscard]] const std::array<SplatMark, kMaxSplats>& splats() const noexcept { return splats_; }
    [[nodiscard]] float tau_remaining() const noexcept { return tau_; }
    [[nodiscard]] float total_volume_emitted() const noexcept { return total_volume_emitted_; }
    [[nodiscard]] float primary_volume_emitted() const noexcept { return primary_volume_emitted_; }
    [[nodiscard]] float secondary_volume_emitted() const noexcept { return secondary_volume_emitted_; }
    [[nodiscard]] Vec3 fly_position() const noexcept { return fly_pos_; }
    [[nodiscard]] FluidTuning& tuning() noexcept { return tuning_; }
    [[nodiscard]] const FluidTuning& tuning() const noexcept { return tuning_; }

private:
    void trace_chain(
        StreamChain& chain,
        Vec3 origin,
        float yaw,
        float pitch,
        float speed,
        float volume_share,
        Vec3 wind,
        float eff_fly_radius,
        bool bonus_ring_on) noexcept
    {
        chain.active_count = 0;
        chain.impact = {};
        chain.flow_rate = speed * volume_share;
        if (speed <= 0.05f) return;

        // Forward direction: yaw=0 points along -Z, pitch>0 tilts up
        const float cp = std::cos(pitch);
        Vec3 dir{std::sin(yaw) * cp, std::sin(pitch), -std::cos(yaw) * cp};
        dir = normalize_safe(dir, {0.0f, 0.0f, -1.0f});

        // Subtle touch fly-magnet assist (strictly parameterized by feel_profile)
        if (feel_.fly_magnet_strength > 0.0f) {
            const Vec3 to_fly = normalize_safe(fly_pos_ - origin, dir);
            const float align = dot(dir, to_fly);
            if (align > 0.985f) {
                dir = normalize_safe(lerp_v3(dir, to_fly, feel_.fly_magnet_strength), dir);
            }
        }

        Vec3 pos = origin;
        Vec3 vel = dir * speed;
        const float base_r = 0.0095f * std::sqrt(clamp_val(volume_share, 0.15f, 1.0f)) *
                             clamp_val(speed / tuning_.p_max, 0.45f, 1.25f);

        // Sub-step time along parabolic arc so 72 nodes cover ~0.60 seconds of flight cleanly
        constexpr float kArcDt = 1.0f / 120.0f;

        chain.nodes[0] = StreamNode{pos, vel, base_r, true};
        chain.active_count = 1;

        for (std::size_t i = 1; i < StreamChain::kMaxNodes; ++i) {
            const Vec3 drag = vel * (-tuning_.air_drag);
            const Vec3 accel{wind.x + drag.x, -tuning_.gravity + wind.y + drag.y, wind.z + drag.z};
            const Vec3 next_vel = vel + accel * kArcDt;
            const Vec3 next_pos = pos + (vel + next_vel) * (0.5f * kArcDt);

            const SdfHitResult hit = sdf::intersect_segment(
                sdf_, pos, next_pos, next_vel, fly_pos_, eff_fly_radius, bonus_ring_on);

            if (hit.hit) {
                const float r_taper = base_r * (1.0f - 0.18f * (static_cast<float>(i) / static_cast<float>(StreamChain::kMaxNodes)));
                chain.nodes[i] = StreamNode{hit.point, next_vel, r_taper, true};
                chain.active_count = i + 1;
                chain.impact = hit;
                break;
            }

            const float r_taper = base_r * (1.0f - 0.18f * (static_cast<float>(i) / static_cast<float>(StreamChain::kMaxNodes)));
            chain.nodes[i] = StreamNode{next_pos, next_vel, r_taper, true};
            chain.active_count = i + 1;
            pos = next_pos;
            vel = next_vel;
        }
    }

    void record_splat_if_needed(const SdfHitResult& hit) noexcept {
        if (splat_cooldown_ticks_ > 0u) --splat_cooldown_ticks_;
        if (!hit.hit) return;
        if (hit.zone != HitZone::FloorOut && hit.zone != HitZone::RimLip) return;
        if (splat_cooldown_ticks_ > 0u) return;
        // Immediate first splat, then ~12 Hz throttle so misses leave crisp organic puddle trails
        splat_cooldown_ticks_ = 10u;
        SplatMark& m = splats_[splat_cursor_];
        m.position = hit.point + hit.normal * 0.004f;
        m.normal = hit.normal;
        m.radius = (hit.zone == HitZone::FloorOut) ? 0.056f : 0.026f;
        m.alpha = (hit.zone == HitZone::FloorOut) ? 0.82f : 0.74f;
        m.active = true;
        splat_cursor_ = (splat_cursor_ + 1u) % kMaxSplats;
    }

    UrinalSdfParams sdf_{};
    DrinkDef drink_{};
    FeelProfile feel_{};
    FluidTuning tuning_{};
    AnomalyMask anomalies_{0};
    float hold_it_tension_{0.0f};
    float tau_{1.0f};
    float elapsed_sec_{0.0f};
    float total_volume_emitted_{0.0f};
    float primary_volume_emitted_{0.0f};
    float secondary_volume_emitted_{0.0f};
    Pcg32 rng_{};
    Vec3 fly_pos_{};

    StreamChain primary_{};
    StreamChain secondary_{};
    std::array<SplatMark, kMaxSplats> splats_{};
    std::size_t splat_cursor_{0};
    uint32_t splat_cooldown_ticks_{0};
};

} // namespace gp
