#pragma once
// =============================================================================
// src/app/particle_system.hpp — Soft Droplet, Porcelain-Mist & Spark Pool
// =============================================================================
// 1. State Invariants:
//    - Fixed capacity `kMaxParticles = 192`; strictly zero heap allocation on
//      every emit/update/build tick.
//    - Encodes analytic shader mode in `Vertex3D::normal.x` (0 = porcelain mist,
//      1 = glossy velocity-elongated water droplet, 2 = celebratory reward spark)
//      and maps quad UVs cleanly over [0,1]^2 for zero-texture soft alpha masking.
//    - Zone-specific visual hierarchy:
//      * SilentSide: low-opacity porcelain-hugging mist/sheen dissipating along
//        the wall (never upward-floating grey squares).
//      * WaterPit / RimLip / FloorOut: crisp gravity-driven fine droplet arcs
//        softly tinted by the active stream color.
//      * BonusRing / TargetFly: distinct golden / chartreuse starburst sparks.
// 2. Ownership & Boundaries:
//    - Owned on the heap inside AppState; renders via a single dynamic
//      rhi::MeshHandle through `rhi::IRenderBackend::draw_particle_mesh()`.
// 3. Concurrency & Performance Contract:
//    - Main render thread only; flat O(kMaxParticles) loop (< 0.03 ms/frame).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::vector::push_back or heap allocation per particle.
//    - NEVER render particles through the untextured hard-edge scene shader.
// =============================================================================

#include "core/math.hpp"
#include "core/prng.hpp"
#include "core/urinal_sdf.hpp"
#include "rhi/rhi.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace gp::app {

enum class ParticleKind : uint8_t {
    PorcelainMist = 0, // Mode 0: ultra-soft wall-hugging sheen/mist
    LiquidDroplet = 1, // Mode 1: glossy velocity-elongated teardrop
    RewardSpark   = 2  // Mode 2: crisp golden / chartreuse starburst spark
};

class FluidParticleSystem {
public:
    static constexpr std::size_t kMaxParticles = 192;
    static constexpr std::size_t kMaxVertices = kMaxParticles * 4u;
    static constexpr std::size_t kMaxIndices = kMaxParticles * 6u;

    void reset() noexcept {
        for (auto& p : pool_) p.life = 0.0f;
        cursor_ = 0;
        vertex_count_ = 0;
        index_count_ = 0;
    }

    void emit_impact(Vec3 world_pos, Vec3 normal, HitZone zone, Vec4 stream_tint) noexcept {
        if (zone == HitZone::None) return;

        const Vec3 n = normalize_safe(normal, {0.0f, 1.0f, 0.0f});
        const Vec3 ref = (std::fabs(n.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 t1 = normalize_safe(cross(n, ref), {1.0f, 0.0f, 0.0f});
        const Vec3 t2 = cross(n, t1);

        auto spawn_one = [&](ParticleKind kind, Vec3 dir, float spd, float sz, float life_s, float grav, Vec4 col, float offset_n) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            pt.pos = world_pos + n * offset_n;
            pt.vel = dir * spd;
            pt.color = col;
            pt.size = sz * rng_.next_range_f(0.78f, 1.28f);
            pt.max_life = life_s * rng_.next_range_f(0.80f, 1.22f);
            pt.life = pt.max_life;
            pt.grav_scale = grav;
            pt.kind = kind;
        };

        switch (zone) {
            case HitZone::SilentSide: {
                // Subtle, low-opacity porcelain-hugging mist/sheen skimming downward along the curved wall
                const Vec4 mist_col{
                    lerp_f(0.95f, stream_tint.x, 0.22f),
                    lerp_f(0.97f, stream_tint.y, 0.22f),
                    lerp_f(0.98f, stream_tint.z, 0.22f),
                    0.26f
                };
                for (int i = 0; i < 2; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    // Tangential wall-hugging drift with slight downward flow bias (never floating up!)
                    const Vec3 tangent = t1 * std::cos(ang) + t2 * std::sin(ang);
                    const Vec3 dir = normalize_safe(tangent * 0.85f + n * 0.14f + Vec3{0.0f, -0.35f, 0.0f}, tangent);
                    spawn_one(ParticleKind::PorcelainMist, dir,
                              rng_.next_range_f(0.10f, 0.28f), 0.020f, 0.22f, 0.22f, mist_col, 0.004f);
                }
                break;
            }

            case HitZone::WaterPit: {
                // Crisp gravity-driven fine water droplet arcs softly tinted by active stream color
                const Vec4 drop_col{
                    lerp_f(stream_tint.x, 0.68f, 0.30f),
                    lerp_f(stream_tint.y, 0.86f, 0.30f),
                    lerp_f(stream_tint.z, 0.95f, 0.30f),
                    0.88f
                };
                for (int i = 0; i < 4; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    const float spread = rng_.next_range_f(0.30f, 0.85f);
                    const Vec3 dir = normalize_safe(n * 1.15f + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
                    spawn_one(ParticleKind::LiquidDroplet, dir,
                              rng_.next_range_f(0.58f, 1.42f), 0.013f, 0.36f, 1.05f, drop_col, 0.009f);
                }
                break;
            }

            case HitZone::RimLip:
            case HitZone::FloorOut: {
                // Lively fine splatter droplet arcs clearly tinted by active stream color
                const Vec4 splat_col{
                    lerp_f(stream_tint.x, 0.96f, 0.18f),
                    lerp_f(stream_tint.y, 0.96f, 0.18f),
                    lerp_f(stream_tint.z, 0.94f, 0.18f),
                    0.86f
                };
                for (int i = 0; i < 5; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    const float spread = rng_.next_range_f(0.35f, 0.95f);
                    const Vec3 dir = normalize_safe(n + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
                    spawn_one(ParticleKind::LiquidDroplet, dir,
                              rng_.next_range_f(0.72f, 1.72f), 0.0115f, 0.38f, 1.15f, splat_col, 0.008f);
                }
                break;
            }

            case HitZone::BonusRing: {
                // Celebratory golden sparks + subtle splash droplets so reward pops against water spray
                const Vec4 gold_spark{1.0f, 0.86f, 0.20f, 0.98f};
                for (int i = 0; i < 5; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    const float spread = rng_.next_range_f(0.28f, 0.92f);
                    const Vec3 dir = normalize_safe(n * 1.25f + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
                    spawn_one(ParticleKind::RewardSpark, dir,
                              rng_.next_range_f(0.85f, 2.05f), 0.018f, 0.42f, 0.72f, gold_spark, 0.010f);
                }
                const Vec4 spray_col{
                    lerp_f(stream_tint.x, 0.98f, 0.35f),
                    lerp_f(stream_tint.y, 0.94f, 0.35f),
                    lerp_f(stream_tint.z, 0.80f, 0.35f),
                    0.74f
                };
                for (int i = 0; i < 2; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    const Vec3 dir = normalize_safe(n + (t1 * std::cos(ang) + t2 * std::sin(ang)) * 0.70f, n);
                    spawn_one(ParticleKind::LiquidDroplet, dir,
                              rng_.next_range_f(0.55f, 1.20f), 0.010f, 0.32f, 1.05f, spray_col, 0.007f);
                }
                break;
            }

            case HitZone::TargetFly: {
                // Electric chartreuse reward bursts
                const Vec4 fly_spark{0.68f, 1.0f, 0.24f, 0.98f};
                for (int i = 0; i < 4; ++i) {
                    const float ang = rng_.next_range_f(0.0f, kTwoPi);
                    const float spread = rng_.next_range_f(0.32f, 0.90f);
                    const Vec3 dir = normalize_safe(n + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
                    spawn_one(ParticleKind::RewardSpark, dir,
                              rng_.next_range_f(0.68f, 1.68f), 0.0165f, 0.38f, 0.50f, fly_spark, 0.008f);
                }
                break;
            }

            default:
                break;
        }
    }

    // Exaggerated brimming-pool splash burst for high CloggedOverflow amber-yellow water!
    void emit_clogged_splash(Vec3 world_pos, Vec3 normal, float clogged_level, Vec4 stream_tint) noexcept {
        const Vec3 n = normalize_safe(normal, {0.0f, 1.0f, 0.0f});
        const Vec3 ref = (std::fabs(n.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 t1 = normalize_safe(cross(n, ref), {1.0f, 0.0f, 0.0f});
        const Vec3 t2 = cross(n, t1);
        const float intensity = 0.75f + clamp_val(clogged_level, 0.0f, 1.0f) * 0.85f;

        const Vec4 amber_drop{
            lerp_f(0.95f, stream_tint.x, 0.35f),
            lerp_f(0.76f, stream_tint.y, 0.35f),
            lerp_f(0.16f, stream_tint.z, 0.35f),
            0.94f
        };
        const int drop_count = (clogged_level >= 0.72f) ? 10 : 7;
        for (int i = 0; i < drop_count; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            const float ang = rng_.next_range_f(0.0f, kTwoPi);
            const float spread = rng_.next_range_f(0.28f, 0.96f);
            const Vec3 dir = normalize_safe(n * 1.25f + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
            pt.pos = world_pos + n * 0.012f;
            pt.vel = dir * rng_.next_range_f(0.95f, 2.35f) * intensity;
            pt.color = amber_drop;
            pt.size = rng_.next_range_f(0.015f, 0.023f);
            pt.max_life = rng_.next_range_f(0.36f, 0.56f);
            pt.life = pt.max_life;
            pt.grav_scale = 1.05f;
            pt.kind = ParticleKind::LiquidDroplet;
        }
        // Pale frothy foam splashes bursting outward along surface
        const Vec4 foam_col{0.99f, 0.96f, 0.78f, 0.62f};
        for (int i = 0; i < 4; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            const float ang = rng_.next_range_f(0.0f, kTwoPi);
            const Vec3 dir = normalize_safe(n * 0.65f + (t1 * std::cos(ang) + t2 * std::sin(ang)) * 0.95f, n);
            pt.pos = world_pos + n * 0.010f;
            pt.vel = dir * rng_.next_range_f(0.45f, 1.15f);
            pt.color = foam_col;
            pt.size = rng_.next_range_f(0.022f, 0.034f);
            pt.max_life = rng_.next_range_f(0.28f, 0.42f);
            pt.life = pt.max_life;
            pt.grav_scale = 0.45f;
            pt.kind = ParticleKind::PorcelainMist;
        }
    }

    // Tactile Final Drop Shake burst: crisp falling droplets from the nozzle on every Space press!
    void emit_final_drop_burst(Vec3 emitter_world_pos, Vec4 stream_tint) noexcept {
        const Vec4 drop_col{
            lerp_f(stream_tint.x, 0.98f, 0.20f),
            lerp_f(stream_tint.y, 0.94f, 0.20f),
            lerp_f(stream_tint.z, 0.72f, 0.20f),
            0.94f
        };
        for (int i = 0; i < 6; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            pt.pos = emitter_world_pos + Vec3{
                rng_.next_range_f(-0.025f, 0.025f),
                rng_.next_range_f(-0.02f, 0.02f),
                rng_.next_range_f(-0.04f, 0.01f)
            };
            pt.vel = {
                rng_.next_range_f(-0.22f, 0.22f),
                rng_.next_range_f(-0.55f, 0.18f),
                rng_.next_range_f(-1.35f, -0.55f)
            };
            pt.color = drop_col;
            pt.size = rng_.next_range_f(0.012f, 0.019f);
            pt.max_life = rng_.next_range_f(0.32f, 0.48f);
            pt.life = pt.max_life;
            pt.grav_scale = 1.15f;
            pt.kind = ParticleKind::LiquidDroplet;
        }
    }

    // Celebratory rhythmic spark shower along the stream when hitting ←↑↓→ V ∧ O on beat!
    void emit_gesture_sparks(Vec3 world_pos, bool perfect) noexcept {
        const Vec4 col_a = perfect ? Vec4{1.0f, 0.90f, 0.22f, 0.98f} : Vec4{0.34f, 0.94f, 1.0f, 0.96f};
        const Vec4 col_b = perfect ? Vec4{1.0f, 0.46f, 0.82f, 0.98f} : Vec4{0.50f, 1.0f, 0.62f, 0.95f};
        const int n = perfect ? 10 : 6;
        for (int i = 0; i < n; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            const float ang = rng_.next_range_f(0.0f, kTwoPi);
            const float elev = rng_.next_range_f(-0.2f, 1.1f);
            const Vec3 dir = normalize_safe({std::cos(ang), elev, std::sin(ang)}, {0.0f, 1.0f, 0.0f});
            pt.pos = world_pos;
            pt.vel = dir * rng_.next_range_f(0.85f, 2.25f);
            pt.color = (i % 2 == 0) ? col_a : col_b;
            pt.size = rng_.next_range_f(0.018f, 0.028f);
            pt.max_life = rng_.next_range_f(0.38f, 0.56f);
            pt.life = pt.max_life;
            pt.grav_scale = 0.45f;
            pt.kind = ParticleKind::RewardSpark;
        }
    }

    // Celebratory slow-fluttering confetti & rose petals for the secret Wedding Chapel ending!
    void emit_wedding_confetti(Vec3 center) noexcept {
        static constexpr Vec4 kPalette[4] = {
            {1.00f, 0.52f, 0.68f, 0.96f}, // Rose pink
            {1.00f, 0.86f, 0.28f, 0.96f}, // Celebration gold
            {0.99f, 0.97f, 0.92f, 0.95f}, // Bridal ivory
            {0.58f, 0.88f, 1.00f, 0.95f}  // Sky blue
        };
        for (int i = 0; i < 3; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;
            pt.pos = {
                center.x + rng_.next_range_f(-2.6f, 2.6f),
                center.y + rng_.next_range_f(0.0f, 1.2f),
                center.z + rng_.next_range_f(-2.2f, 2.2f)
            };
            pt.vel = {
                rng_.next_range_f(-0.35f, 0.35f),
                rng_.next_range_f(-0.55f, -0.18f),
                rng_.next_range_f(-0.25f, 0.25f)
            };
            pt.color = kPalette[rng_.next_bounded(4u)];
            pt.size = rng_.next_range_f(0.034f, 0.056f);
            pt.max_life = rng_.next_range_f(2.2f, 3.6f);
            pt.life = pt.max_life;
            pt.grav_scale = 0.045f;
            pt.kind = ParticleKind::RewardSpark;
        }
    }

    void update_and_build(float dt, Vec3 cam_right, Vec3 cam_up, Vec3 cam_fwd = {0.0f, 0.0f, -1.0f}) noexcept {
        vertex_count_ = 0;
        index_count_ = 0;
        const Vec3 r_vec = normalize_safe(cam_right, {1.0f, 0.0f, 0.0f});
        const Vec3 u_vec = normalize_safe(cam_up, {0.0f, 1.0f, 0.0f});
        const Vec3 f_vec = normalize_safe(cam_fwd, {0.0f, 0.0f, -1.0f});

        for (auto& pt : pool_) {
            if (pt.life <= 0.0f) continue;
            pt.life -= dt;
            if (pt.life <= 0.0f) continue;

            pt.vel.y -= 9.81f * pt.grav_scale * dt;
            if (pt.kind == ParticleKind::PorcelainMist) {
                // Air drag damps mist gently along porcelain surface
                const float damp = std::fmax(0.0f, 1.0f - dt * 4.5f);
                pt.vel *= damp;
            }
            pt.pos += pt.vel * dt;
            if (pt.pos.y < 0.01f) {
                pt.pos.y = 0.01f;
                pt.vel.y *= -0.22f;
                pt.vel.x *= 0.58f;
                pt.vel.z *= 0.58f;
            }

            const float alpha_t = clamp_val(pt.life / std::fmax(0.01f, pt.max_life), 0.0f, 1.0f);
            const float mode_f = static_cast<float>(static_cast<uint8_t>(pt.kind));
            const Vec3 mode_pack{mode_f, 0.0f, 1.0f};

            Vec3 ax_x = r_vec;
            Vec3 ax_y = u_vec;
            float half_w = pt.size;
            float half_h = pt.size;
            float out_alpha = pt.color.w * alpha_t;

            if (pt.kind == ParticleKind::PorcelainMist) {
                // Soft expanding vapor/sheen puff with smooth fade-out
                const float expand = 0.72f + 0.55f * (1.0f - alpha_t);
                half_w = pt.size * expand;
                half_h = pt.size * expand;
                out_alpha = pt.color.w * alpha_t * alpha_t;
            } else {
                // Velocity-aligned elongation in the camera view plane for sleek droplets & sparks
                const float scale_life = 0.50f + 0.50f * alpha_t;
                const Vec3 vel_plane = pt.vel - f_vec * dot(pt.vel, f_vec);
                const float spd_plane = length(vel_plane);
                if (spd_plane > 0.14f) {
                    ax_y = vel_plane * (1.0f / spd_plane);
                    ax_x = normalize_safe(cross(ax_y, f_vec), r_vec);
                    const float max_stretch = (pt.kind == ParticleKind::LiquidDroplet) ? 2.85f : 2.15f;
                    const float stretch = clamp_val(1.0f + spd_plane * 1.15f, 1.0f, max_stretch);
                    const float width_slim = (pt.kind == ParticleKind::LiquidDroplet) ? 0.58f : 0.76f;
                    half_w = pt.size * scale_life * width_slim;
                    half_h = pt.size * scale_life * stretch;
                } else {
                    half_w = pt.size * scale_life;
                    half_h = pt.size * scale_life;
                }
            }

            const Vec4 col{pt.color.x, pt.color.y, pt.color.z, out_alpha};
            const uint32_t base = static_cast<uint32_t>(vertex_count_);
            vertices_[vertex_count_++] = {pt.pos - ax_x * half_w - ax_y * half_h, mode_pack, col, {0.0f, 0.0f}};
            vertices_[vertex_count_++] = {pt.pos + ax_x * half_w - ax_y * half_h, mode_pack, col, {1.0f, 0.0f}};
            vertices_[vertex_count_++] = {pt.pos + ax_x * half_w + ax_y * half_h, mode_pack, col, {1.0f, 1.0f}};
            vertices_[vertex_count_++] = {pt.pos - ax_x * half_w + ax_y * half_h, mode_pack, col, {0.0f, 1.0f}};

            indices_[index_count_++] = base + 0;
            indices_[index_count_++] = base + 1;
            indices_[index_count_++] = base + 2;
            indices_[index_count_++] = base + 0;
            indices_[index_count_++] = base + 2;
            indices_[index_count_++] = base + 3;
        }
    }

    [[nodiscard]] std::span<const rhi::Vertex3D> vertices() const noexcept {
        return {vertices_.data(), vertex_count_};
    }
    [[nodiscard]] std::span<const uint32_t> indices() const noexcept {
        return {indices_.data(), index_count_};
    }

private:
    struct Particle {
        Vec3 pos{};
        Vec3 vel{};
        Vec4 color{1, 1, 1, 1};
        float size{0.012f};
        float life{0.0f};
        float max_life{0.35f};
        float grav_scale{1.0f};
        ParticleKind kind{ParticleKind::LiquidDroplet};
    };

    std::array<Particle, kMaxParticles> pool_{};
    std::array<rhi::Vertex3D, kMaxVertices> vertices_{};
    std::array<uint32_t, kMaxIndices> indices_{};
    std::size_t cursor_{0};
    std::size_t vertex_count_{0};
    std::size_t index_count_{0};
    Pcg32 rng_{0x59A7C1E5ULL, 77ULL};
};

} // namespace gp::app
