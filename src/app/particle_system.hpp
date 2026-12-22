#pragma once
// =============================================================================
// src/app/particle_system.hpp — Fixed-Pool Zero-Alloc Fluid Impact Particles
// =============================================================================
// 1. State Invariants:
//    - Fixed capacity `kMaxParticles = 192`; strictly zero heap allocation on
//      every update/emit/render tick.
//    - Distinct visual particle profiles per HitZone: fine porcelain mist on
//      SilentSide, celebratory golden sparks on BonusRing, chartreuse bursts
//      on TargetFly, and chaotic splatters on RimLip / FloorOut.
// 2. Ownership & Boundaries:
//    - Owned on the heap inside AppState; renders via a single dynamic
//      rhi::MeshHandle using the toon scene shader with alpha blending.
// 3. Concurrency & Performance Contract:
//    - Main render thread only; O(kMaxParticles) flat array loop (< 0.03 ms).
// 4. Anti-Patterns / Do-Not List:
//    - NEVER use std::vector::push_back or dynamic allocation per particle.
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

        int spawn_n = 2;
        float speed_min = 0.35f, speed_max = 0.90f;
        float size = 0.012f;
        float life_s = 0.35f;
        float grav_scale = 0.8f;
        Vec4 col = stream_tint;

        switch (zone) {
            case HitZone::SilentSide:
                // Fine gentle mist along curved porcelain wall
                spawn_n = 2;
                speed_min = 0.16f; speed_max = 0.45f;
                size = 0.014f;
                life_s = 0.32f;
                grav_scale = -0.08f; // Slight upward vapor drift
                col = {0.92f, 0.96f, 0.98f, 0.48f};
                break;
            case HitZone::BonusRing:
                // Celebratory golden sparks during Acoustic Masking!
                spawn_n = 5;
                speed_min = 0.85f; speed_max = 2.15f;
                size = 0.018f;
                life_s = 0.48f;
                grav_scale = 0.95f;
                col = {1.0f, 0.86f, 0.22f, 0.96f};
                break;
            case HitZone::TargetFly:
                // Electric chartreuse bursts
                spawn_n = 4;
                speed_min = 0.65f; speed_max = 1.65f;
                size = 0.016f;
                life_s = 0.42f;
                grav_scale = 0.55f;
                col = {0.62f, 1.0f, 0.28f, 0.95f};
                break;
            case HitZone::WaterPit:
                spawn_n = 3;
                speed_min = 0.45f; speed_max = 1.25f;
                size = 0.014f;
                life_s = 0.38f;
                grav_scale = 1.0f;
                col = {0.78f, 0.92f, 0.98f, 0.72f};
                break;
            case HitZone::RimLip:
            case HitZone::FloorOut:
                // Chaotic rim/floor splatter droplets
                spawn_n = 5;
                speed_min = 0.70f; speed_max = 1.85f;
                size = 0.015f;
                life_s = 0.45f;
                grav_scale = 1.15f;
                col = {stream_tint.x, stream_tint.y, stream_tint.z, 0.88f};
                break;
            default:
                break;
        }

        const Vec3 n = normalize_safe(normal, {0.0f, 1.0f, 0.0f});
        const Vec3 ref = (std::fabs(n.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 t1 = normalize_safe(cross(n, ref), {1.0f, 0.0f, 0.0f});
        const Vec3 t2 = cross(n, t1);

        for (int i = 0; i < spawn_n; ++i) {
            Particle& pt = pool_[cursor_];
            cursor_ = (cursor_ + 1u) % kMaxParticles;

            const float ang = rng_.next_range_f(0.0f, kTwoPi);
            const float spread = rng_.next_range_f(0.25f, 0.85f);
            const Vec3 dir = normalize_safe(
                n + (t1 * std::cos(ang) + t2 * std::sin(ang)) * spread, n);
            const float spd = rng_.next_range_f(speed_min, speed_max);

            pt.pos = world_pos + n * 0.008f;
            pt.vel = dir * spd;
            pt.color = col;
            pt.size = size * rng_.next_range_f(0.75f, 1.35f);
            pt.max_life = life_s * rng_.next_range_f(0.75f, 1.25f);
            pt.life = pt.max_life;
            pt.grav_scale = grav_scale;
        }
    }

    void update_and_build(float dt, Vec3 cam_right, Vec3 cam_up) noexcept {
        vertex_count_ = 0;
        index_count_ = 0;
        const Vec3 r_vec = normalize_safe(cam_right, {1.0f, 0.0f, 0.0f});
        const Vec3 u_vec = normalize_safe(cam_up, {0.0f, 1.0f, 0.0f});
        const Vec3 n_face = normalize_safe(cross(r_vec, u_vec), {0.0f, 0.0f, 1.0f});

        for (auto& pt : pool_) {
            if (pt.life <= 0.0f) continue;
            pt.life -= dt;
            if (pt.life <= 0.0f) continue;

            pt.vel.y -= 9.81f * pt.grav_scale * dt;
            pt.pos += pt.vel * dt;
            if (pt.pos.y < 0.01f) {
                pt.pos.y = 0.01f;
                pt.vel.y *= -0.25f;
                pt.vel.x *= 0.6f;
                pt.vel.z *= 0.6f;
            }

            const float alpha_t = clamp_val(pt.life / std::fmax(0.01f, pt.max_life), 0.0f, 1.0f);
            const float hs = pt.size * (0.45f + 0.55f * alpha_t);
            const Vec4 col{pt.color.x, pt.color.y, pt.color.z, pt.color.w * alpha_t};

            const uint32_t base = static_cast<uint32_t>(vertex_count_);
            vertices_[vertex_count_++] = {pt.pos - r_vec * hs - u_vec * hs, n_face, col, {}};
            vertices_[vertex_count_++] = {pt.pos + r_vec * hs - u_vec * hs, n_face, col, {}};
            vertices_[vertex_count_++] = {pt.pos + r_vec * hs + u_vec * hs, n_face, col, {}};
            vertices_[vertex_count_++] = {pt.pos - r_vec * hs + u_vec * hs, n_face, col, {}};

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
        float size{0.015f};
        float life{0.0f};
        float max_life{0.35f};
        float grav_scale{1.0f};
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
