#pragma once
// =============================================================================
// src/app/mesh_builder.hpp — Procedural Low-Poly Restroom & PTF Fluid Ribbons
// =============================================================================
// 1. State Invariants:
//    - Builds clean, compliant Toon / Cel-Shaded Low-Poly institutional
//      restroom geometry (zero nudity, zero realistic anatomy or gross textures).
//    - Fluid ribbons extrude an 8-sided cylinder along ParallelTransportFrame
//      into pre-allocated fixed arrays (zero per-frame heap allocation, zero
//      gimbal flip/twisting).
// 2. Ownership & Boundaries:
//    - Generates vertex/index buffers uploaded once into rhi::IRenderBackend.
// 3. Concurrency & Performance Contract:
//    - Static room/prop meshes built once at startup; dynamic fluid ribbon
//      builder runs in < 0.05 ms/frame with zero heap allocations.
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT allocate std::vector inside build_fluid_ribbon() each frame.
//    - Do NOT use look-at Euler frames to extrude fluid streams.
// =============================================================================

#include "core/data_models.hpp"
#include "core/fluid_sim.hpp"
#include "core/math.hpp"
#include "rhi/rhi.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app {

struct MeshData {
    std::vector<rhi::Vertex3D> vertices;
    std::vector<uint32_t> indices;

    void clear() {
        vertices.clear();
        indices.clear();
    }

    void add_quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec4 col, float uv_scale = 0.0f) {
        const Vec3 n = normalize_safe(cross(b - a, c - a), {0.0f, 1.0f, 0.0f});
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        const float uw = uv_scale > 0.0f ? length(b - a) * uv_scale : 0.0f;
        const float vh = uv_scale > 0.0f ? length(d - a) * uv_scale : 0.0f;
        vertices.push_back({a, n, col, {0.0f, 0.0f}});
        vertices.push_back({b, n, col, {uw, 0.0f}});
        vertices.push_back({c, n, col, {uw, vh}});
        vertices.push_back({d, n, col, {0.0f, vh}});
        indices.push_back(base + 0); indices.push_back(base + 1); indices.push_back(base + 2);
        indices.push_back(base + 0); indices.push_back(base + 2); indices.push_back(base + 3);
    }

    void add_box(Vec3 center, Vec3 half_ext, Vec4 col, float uv_scale = 0.0f) {
        const float x0 = center.x - half_ext.x, x1 = center.x + half_ext.x;
        const float y0 = center.y - half_ext.y, y1 = center.y + half_ext.y;
        const float z0 = center.z - half_ext.z, z1 = center.z + half_ext.z;
        // Front (+Z), Back (-Z), Right (+X), Left (-X), Top (+Y), Bottom (-Y)
        add_quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, col, uv_scale);
        add_quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, col, uv_scale);
        add_quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, col, uv_scale);
        add_quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, col, uv_scale);
        add_quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, col, uv_scale);
        add_quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, col, uv_scale);
    }

    void add_cylinder_y(Vec3 base_center, float r_bottom, float r_top, float height, int segs, Vec4 col) {
        const uint32_t start = static_cast<uint32_t>(vertices.size());
        for (int i = 0; i <= segs; ++i) {
            const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
            const float ca = std::cos(a), sa = std::sin(a);
            const Vec3 n{ca, 0.0f, sa};
            vertices.push_back({{base_center.x + ca * r_bottom, base_center.y, base_center.z + sa * r_bottom}, n, col, {}});
            vertices.push_back({{base_center.x + ca * r_top, base_center.y + height, base_center.z + sa * r_top}, n, col, {}});
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t b = start + static_cast<uint32_t>(i * 2);
            indices.push_back(b + 0); indices.push_back(b + 2); indices.push_back(b + 3);
            indices.push_back(b + 0); indices.push_back(b + 3); indices.push_back(b + 1);
        }
    }
};

// Static Institutional Restroom Architecture (warm-green vintage square tiles, stainless pipes, exit sign, sink, vending, mirror, hygiene board)
[[nodiscard]] inline MeshData build_restroom_room_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 wall_a{th.tile_primary_rgb, 1.0f};
    const Vec4 wall_b{th.tile_secondary_rgb, 1.0f};
    const Vec4 floor_c{th.floor_tile_rgb, 1.0f};
    const Vec4 ceil_c{0.86f, 0.89f, 0.87f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 light_c{th.fluorescent_light_rgb, 1.0f};
    const Vec4 exit_g{th.exit_emergency_rgb, 1.0f};

    // Room bounds: X in [-3.4, 3.4], Y in [0, 3.0], Z in [-0.62, 3.6]
    // Floor
    m.add_quad({-3.4f, 0.0f, 3.6f}, {3.4f, 0.0f, 3.6f}, {3.4f, 0.0f, -0.62f}, {-3.4f, 0.0f, -0.62f}, floor_c, 2.2f);
    // Ceiling
    m.add_quad({-3.4f, 3.0f, -0.62f}, {3.4f, 3.0f, -0.62f}, {3.4f, 3.0f, 3.6f}, {-3.4f, 3.0f, 3.6f}, ceil_c, 0.6f);
    // Back urinal wall (-Z)
    m.add_quad({-3.4f, 0.0f, -0.60f}, {3.4f, 0.0f, -0.60f}, {3.4f, 3.0f, -0.60f}, {-3.4f, 3.0f, -0.60f}, wall_a, 2.8f);
    // Entrance/Exit wall (+Z)
    m.add_quad({3.4f, 0.0f, 3.6f}, {-3.4f, 0.0f, 3.6f}, {-3.4f, 3.0f, 3.6f}, {3.4f, 3.0f, 3.6f}, wall_b, 2.8f);
    // Left wall (-X): Mirror + Sink + Hygiene Board
    m.add_quad({-3.4f, 0.0f, 3.6f}, {-3.4f, 0.0f, -0.62f}, {-3.4f, 3.0f, -0.62f}, {-3.4f, 3.0f, 3.6f}, wall_b, 2.8f);
    // Right wall (+X): Vending Machine + Hand Dryer + Stall Partitions
    m.add_quad({3.4f, 0.0f, -0.62f}, {3.4f, 0.0f, 3.6f}, {3.4f, 3.0f, 3.6f}, {3.4f, 3.0f, -0.62f}, wall_a, 2.8f);

    // Ceiling fluorescent light bars
    m.add_box({0.0f, 2.94f, 0.6f}, {1.6f, 0.04f, 0.14f}, light_c);
    m.add_box({0.0f, 2.94f, 2.2f}, {1.6f, 0.04f, 0.14f}, light_c);

    // Overhead stainless water supply header pipe
    m.add_box({0.0f, 1.85f, -0.55f}, {3.1f, 0.03f, 0.03f}, chrome);

    // Exit door + Glowing Green EXIT sign (+Z wall)
    m.add_box({0.0f, 1.10f, 3.55f}, {0.55f, 1.10f, 0.05f}, {0.32f, 0.42f, 0.38f, 1.0f});
    m.add_box({0.36f, 1.05f, 3.48f}, {0.03f, 0.14f, 0.04f}, chrome); // Door handle
    m.add_box({0.0f, 2.42f, 3.52f}, {0.36f, 0.12f, 0.05f}, exit_g);  // Emergency EXIT lamp

    // Sink Counter, Recessed Ceramic Basin & Curved Sensor Faucet (Left wall, X = -3.10)
    const Vec4 counter_c{th.porcelain_rgb.x * 0.90f, th.porcelain_rgb.y * 0.92f, th.porcelain_rgb.z * 0.93f, 1.0f};
    const Vec4 basin_c{th.porcelain_rgb.x * 0.72f, th.porcelain_rgb.y * 0.80f, th.porcelain_rgb.z * 0.84f, 1.0f};
    m.add_box({-3.10f, 0.82f, 1.35f}, {0.28f, 0.08f, 0.95f}, counter_c);
    // Recessed oval/rect sink basin inlay + chrome drain ring
    m.add_box({-3.07f, 0.902f, 1.35f}, {0.16f, 0.008f, 0.28f}, basin_c);
    m.add_cylinder_y({-3.08f, 0.908f, 1.35f}, 0.032f, 0.032f, 0.005f, 12, chrome);
    // Curved chrome sensor faucet riser + spout reaching out over basin to (-2.98, 1.055, 1.35)
    m.add_box({-3.22f, 0.99f, 1.35f}, {0.025f, 0.10f, 0.025f}, chrome);
    m.add_box({-3.10f, 1.075f, 1.35f}, {0.13f, 0.020f, 0.022f}, chrome);
    m.add_box({-2.985f, 1.055f, 1.35f}, {0.018f, 0.024f, 0.020f}, chrome);
    // Red/green IR sensor eye on faucet base
    m.add_box({-3.192f, 0.955f, 1.35f}, {0.008f, 0.012f, 0.016f}, {0.92f, 0.16f, 0.18f, 1.0f});

    // Hand Dryer (Right wall, X = +3.24, Z = 0.95)
    m.add_box({3.24f, 1.28f, 0.95f}, {0.14f, 0.22f, 0.18f}, {0.92f, 0.94f, 0.95f, 1.0f});

    return m;
}

// Separate highlightable diegetic fixtures (Mirror, Hygiene Board, Vending Machine)
[[nodiscard]] inline MeshData build_mirror_fixture_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    m.add_box({-3.34f, 1.62f, 1.35f}, {0.03f, 0.56f, 0.88f}, {0.66f, 0.80f, 0.86f, 1.0f});
    m.add_box({-3.36f, 1.62f, 1.35f}, {0.02f, 0.60f, 0.92f}, chrome);
    return m;
}

[[nodiscard]] inline MeshData build_hygiene_board_mesh() {
    MeshData m;
    m.add_box({-3.35f, 1.56f, 2.75f}, {0.03f, 0.45f, 0.42f}, {0.95f, 0.93f, 0.84f, 1.0f});
    m.add_box({-3.36f, 1.92f, 2.75f}, {0.04f, 0.08f, 0.42f}, {0.16f, 0.46f, 0.32f, 1.0f});
    // Miniature chart bars on the board for visual storytelling
    m.add_box({-3.31f, 1.62f, 2.75f}, {0.01f, 0.04f, 0.30f}, {0.26f, 0.52f, 0.40f, 1.0f});
    m.add_box({-3.31f, 1.46f, 2.75f}, {0.01f, 0.04f, 0.24f}, {0.88f, 0.68f, 0.18f, 1.0f});
    m.add_box({-3.31f, 1.30f, 2.75f}, {0.01f, 0.04f, 0.32f}, {0.72f, 0.28f, 0.24f, 1.0f});
    return m;
}

[[nodiscard]] inline MeshData build_vending_machine_mesh() {
    MeshData m;
    m.add_box({3.02f, 1.05f, 2.45f}, {0.35f, 1.05f, 0.52f}, {0.20f, 0.34f, 0.46f, 1.0f});
    m.add_box({2.66f, 1.25f, 2.45f}, {0.02f, 0.56f, 0.38f}, {0.72f, 0.88f, 0.96f, 1.0f});
    const Vec4 cans[5] = {
        {0.82f, 0.92f, 0.98f, 1.0f}, {0.36f, 0.22f, 0.12f, 1.0f},
        {0.96f, 0.92f, 0.42f, 1.0f}, {0.72f, 0.46f, 0.14f, 1.0f},
        {0.68f, 0.98f, 0.20f, 1.0f}
    };
    for (int i = 0; i < 5; ++i) {
        m.add_box({2.64f, 1.52f - i * 0.16f, 2.45f}, {0.03f, 0.05f, 0.26f}, cans[i]);
    }
    return m;
}

// High-contrast 3D world PUSH / PULL signage mounted directly on the interior Exit Door face
[[nodiscard]] inline MeshData build_door_sign_mesh(bool is_push) {
    MeshData m;
    const Vec4 plate = is_push ? Vec4{0.10f, 0.58f, 0.36f, 1.0f} : Vec4{0.82f, 0.30f, 0.16f, 1.0f};
    const Vec4 border{0.96f, 0.96f, 0.94f, 1.0f};
    const Vec4 letter{1.0f, 0.99f, 0.95f, 1.0f};

    // Placard centered on door at (0, 1.50, 3.495) facing -Z into restroom
    m.add_box({0.0f, 1.50f, 3.498f}, {0.34f, 0.14f, 0.012f}, border);
    m.add_box({0.0f, 1.50f, 3.488f}, {0.32f, 0.12f, 0.010f}, plate);

    // 5x7 voxel-block letter bitmaps (readable from anywhere in the room!)
    auto glyph = [](char c) -> std::array<uint8_t, 7> {
        switch (c) {
            case 'P': return {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
            case 'U': return {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
            case 'S': return {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
            case 'H': return {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
            case 'L': return {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
            default:  return {0,0,0,0,0,0,0};
        }
    };

    const char* word = is_push ? "PUSH" : "PULL";
    const float px = 0.022f;
    // Facing -Z means left-to-right from viewer looking toward +Z goes from +X toward -X!
    const float total_w = 4.0f * 6.0f * px - px;
    const float start_x = total_w * 0.5f;
    const float top_y = 1.50f + 3.5f * px;

    for (int ci = 0; ci < 4; ++ci) {
        const auto rows = glyph(word[ci]);
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if ((rows[static_cast<std::size_t>(r)] & (1u << (4 - c))) != 0u) {
                    const float x = start_x - (static_cast<float>(ci * 6 + c) + 0.5f) * px;
                    const float y = top_y - (static_cast<float>(r) + 0.5f) * px;
                    m.add_box({x, y, 3.474f}, {px * 0.48f, px * 0.48f, 0.008f}, letter);
                }
            }
        }
    }
    return m;
}

// Modular Porcelain Urinal Mesh matching UrinalSdfParams visually
[[nodiscard]] inline MeshData build_urinal_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 porc{th.porcelain_rgb.x * 0.94f, th.porcelain_rgb.y * 0.96f, th.porcelain_rgb.z * 0.97f, 1.0f};
    const Vec4 porc_back{th.porcelain_rgb.x * 0.84f, th.porcelain_rgb.y * 0.89f, th.porcelain_rgb.z * 0.92f, 1.0f};
    const Vec4 porc_inner{th.porcelain_rgb.x * 0.80f, th.porcelain_rgb.y * 0.85f, th.porcelain_rgb.z * 0.89f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.38f, 0.74f, 0.88f, 0.94f};

    // Back porcelain slab (cool ceramic interior tone so translucent golden stream pops cleanly)
    m.add_box({0.0f, 0.82f, -0.55f}, {0.22f, 0.36f, 0.04f}, porc_back);
    // Left & right curved porcelain cheeks (framing the silent side walls)
    m.add_box({-0.20f, 0.77f, -0.36f}, {0.035f, 0.32f, 0.19f}, porc_inner);
    m.add_box({ 0.20f, 0.77f, -0.36f}, {0.035f, 0.32f, 0.19f}, porc_inner);
    // Lower bowl basin (top at y=0.480, strictly below water pit at y=0.482..0.494 and bonus ring at y=0.502!)
    m.add_box({0.0f, 0.42f, -0.36f}, {0.22f, 0.06f, 0.21f}, porc_inner);
    m.add_box({0.0f, 0.495f, -0.17f}, {0.22f, 0.045f, 0.025f}, porc);
    // Top cap & chrome flushometer valve
    m.add_box({0.0f, 1.15f, -0.48f}, {0.22f, 0.04f, 0.10f}, porc);
    m.add_cylinder_y({0.0f, 1.18f, -0.50f}, 0.025f, 0.025f, 0.34f, 8, chrome);
    m.add_box({0.0f, 1.48f, -0.50f}, {0.06f, 0.07f, 0.06f}, chrome);
    // Standing water pit disk (rim wall + filled calm aqua top surface)
    m.add_cylinder_y({0.0f, 0.482f, -0.35f}, 0.115f, 0.115f, 0.012f, 16, water);
    {
        const Vec4 water_top{0.56f, 0.84f, 0.94f, 0.94f};
        const uint32_t center_idx = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({{0.0f, 0.494f, -0.35f}, {0.0f, 1.0f, 0.0f}, water_top, {}});
        constexpr int kWaterSegs = 16;
        for (int i = 0; i <= kWaterSegs; ++i) {
            const float a = (static_cast<float>(i) / static_cast<float>(kWaterSegs)) * kTwoPi;
            m.vertices.push_back({{std::cos(a) * 0.115f, 0.494f, -0.35f + std::sin(a) * 0.115f},
                                  {0.0f, 1.0f, 0.0f}, water_top, {}});
        }
        for (int i = 0; i < kWaterSegs; ++i) {
            m.indices.push_back(center_idx);
            m.indices.push_back(center_idx + static_cast<uint32_t>(i + 1));
            m.indices.push_back(center_idx + static_cast<uint32_t>(i + 2));
        }
    }
    // Privacy divider panel to right side
    m.add_box({0.52f, 1.08f, -0.32f}, {0.025f, 0.58f, 0.28f}, {0.82f, 0.86f, 0.84f, 1.0f});
    return m;
}

// Reusable Prop Meshes (Wet Floor sign, Neighbor Silhouette, Exhaust Fan, Fly, Bonus Ring, Watermelon Guy, Splat)
[[nodiscard]] inline MeshData build_wet_floor_sign_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 yel{th.caution_sign_rgb, 1.0f};
    const Vec4 blk{0.14f, 0.14f, 0.14f, 1.0f};
    m.add_box({0.0f, 0.32f, -0.05f}, {0.16f, 0.32f, 0.02f}, yel);
    m.add_box({0.0f, 0.32f,  0.05f}, {0.16f, 0.32f, 0.02f}, yel);
    m.add_box({0.0f, 0.38f,  0.075f}, {0.08f, 0.08f, 0.008f}, blk);
    return m;
}

[[nodiscard]] inline MeshData build_neighbor_mesh(Vec4 coat_color) {
    MeshData m;
    // Stylized low-poly geometric silhouette (institutional abstract figure)
    m.add_box({0.0f, 0.45f, 0.0f}, {0.14f, 0.45f, 0.10f}, {0.22f, 0.25f, 0.30f, 1.0f}); // Legs
    m.add_box({0.0f, 1.15f, 0.0f}, {0.21f, 0.32f, 0.13f}, coat_color);                  // Torso
    m.add_box({0.0f, 1.62f, 0.0f}, {0.11f, 0.13f, 0.11f}, {0.88f, 0.78f, 0.68f, 1.0f}); // Head
    return m;
}

[[nodiscard]] inline MeshData build_watermelon_guy_mesh() {
    MeshData m = build_neighbor_mesh({0.25f, 0.45f, 0.62f, 1.0f});
    // Giant green striped watermelon held over the sink!
    m.add_cylinder_y({0.0f, 0.92f, -0.28f}, 0.16f, 0.14f, 0.26f, 10, {0.16f, 0.64f, 0.22f, 1.0f});
    // Cartoon soap foam spheres (boxes) on top of the watermelon
    m.add_box({0.06f, 1.18f, -0.28f}, {0.06f, 0.05f, 0.06f}, {0.97f, 0.98f, 1.0f, 0.92f});
    m.add_box({-0.05f, 1.15f, -0.24f}, {0.05f, 0.05f, 0.05f}, {0.97f, 0.98f, 1.0f, 0.92f});
    return m;
}

[[nodiscard]] inline MeshData build_fan_blade_mesh() {
    MeshData m;
    const Vec4 c{0.34f, 0.38f, 0.40f, 1.0f};
    m.add_box({0.0f, 0.0f, 0.0f}, {0.34f, 0.015f, 0.06f}, c);
    m.add_box({0.0f, 0.0f, 0.0f}, {0.06f, 0.015f, 0.34f}, c);
    return m;
}

[[nodiscard]] inline MeshData build_fly_mesh() {
    MeshData m;
    m.add_box({0.0f, 0.0f, 0.0f}, {0.018f, 0.014f, 0.008f}, {0.10f, 0.10f, 0.12f, 1.0f});
    m.add_box({-0.022f, 0.010f, 0.006f}, {0.016f, 0.008f, 0.003f}, {0.88f, 0.95f, 1.0f, 0.85f});
    m.add_box({ 0.022f, 0.010f, 0.006f}, {0.016f, 0.008f, 0.003f}, {0.88f, 0.95f, 1.0f, 0.85f});
    return m;
}

[[nodiscard]] inline MeshData build_bonus_ring_mesh() {
    MeshData m;
    const Vec4 gold{1.0f, 0.82f, 0.16f, 0.92f};
    constexpr int kSegs = 16;
    const float r_in = 0.062f;
    const float r_out = 0.092f;
    for (int i = 0; i < kSegs; ++i) {
        const float a0 = (static_cast<float>(i) / kSegs) * kTwoPi;
        const float a1 = (static_cast<float>(i + 1) / kSegs) * kTwoPi;
        m.add_quad(
            {std::cos(a0) * r_in, 0.0f, std::sin(a0) * r_in},
            {std::cos(a0) * r_out, 0.0f, std::sin(a0) * r_out},
            {std::cos(a1) * r_out, 0.0f, std::sin(a1) * r_out},
            {std::cos(a1) * r_in, 0.0f, std::sin(a1) * r_in},
            gold);
    }
    return m;
}

// Zero-Alloc Pre-Allocated Parallel Transport Fluid Ribbon Builder
// - Continuity-inspired radius taper (r ~ 1/sqrt(v)) + tail thinning with tau
// - Non-periodic dual-frequency organic surface tension undulation (~8-10%)
// - Seamless circumferential UV wrapping (kRingVerts = kRingSides + 1, u in [0,1])
// - Strictly outward CCW winding for clean single-layer backface-culled translucency
class FluidRibbonBuilder {
public:
    static constexpr std::size_t kRingSides = 10;
    static constexpr std::size_t kRingVerts = kRingSides + 1u;
    static constexpr std::size_t kMaxVertices = StreamChain::kMaxNodes * kRingVerts;
    static constexpr std::size_t kMaxIndices = (StreamChain::kMaxNodes - 1u) * kRingSides * 6u;

    void build(const StreamChain& chain, Vec4 color, float time_sec = 0.0f, float tau = 1.0f) noexcept {
        vertex_count_ = 0;
        index_count_ = 0;
        if (chain.active_count < 2u) return;

        ParallelTransportFrame ptf = ParallelTransportFrame::init(
            chain.nodes[1].position - chain.nodes[0].position);

        // Emitter speed baseline for continuity equation taper: A(s) * v(s) = const => r ~ 1/sqrt(v)
        const float v0 = std::fmax(0.45f, length(chain.nodes[0].velocity));
        // Clean filament thinning as remaining volume tau drops through tail window
        const float tail_scale = 0.44f + 0.56f * smoothstep_f(0.03f, 0.18f, clamp_val(tau, 0.0f, 1.0f));

        float arc_dist = 0.0f;
        const float denom = static_cast<float>(chain.active_count - 1u);

        for (std::size_t i = 0; i < chain.active_count; ++i) {
            if (i > 0u) {
                arc_dist += length(chain.nodes[i].position - chain.nodes[i - 1u].position);
                const Vec3 seg = (i + 1u < chain.active_count)
                    ? (chain.nodes[i + 1u].position - chain.nodes[i - 1u].position)
                    : (chain.nodes[i].position - chain.nodes[i - 1u].position);
                ptf.advance(seg);
            }

            const float v_arc = static_cast<float>(i) / denom;
            const float v_cur = std::fmax(0.45f, length(chain.nodes[i].velocity));
            // Slightly fuller/steadier near emitter, tapering smoothly thinner along gravity-accelerated arc
            const float continuity = clamp_val(std::sqrt(v0 / v_cur), 0.70f, 1.10f);
            const float nozzle_fullness = 1.0f + 0.14f * (1.0f - smoothstep_f(0.0f, 0.22f, v_arc));

            // Soft transition approaching impact (or gentle taper if airborne)
            float impact_mod = 1.0f;
            if (v_arc > 0.86f) {
                const float tip_t = smoothstep_f(0.86f, 1.0f, v_arc);
                impact_mod = chain.impact.hit
                    ? lerp_f(1.0f, 0.88f, tip_t)
                    : lerp_f(1.0f, 0.58f, tip_t);
            }

            // Subtle (~8-9%) non-periodic dual-frequency surface tension undulation (zero regular spirals/rings)
            const float calm_gate = smoothstep_f(0.0f, 0.14f, v_arc);
            const float w1 = std::sin(arc_dist * 17.30f - time_sec * 16.50f);
            const float w2 = std::sin(arc_dist * 27.91f - time_sec * 23.17f + 1.37f);
            const float surf_tension = 1.0f + calm_gate * (0.052f * w1 + 0.036f * w2);

            const float base_rad = std::fmax(
                0.0038f,
                chain.nodes[i].radius * 1.65f * continuity * nozzle_fullness * impact_mod * tail_scale * surf_tension);

            // Soft alpha feathering at emitter exit and final contact/tip
            float node_alpha = color.w;
            if (i == 0u) node_alpha *= 0.65f;
            else if (i + 1u == chain.active_count) node_alpha *= (chain.impact.hit ? 0.90f : 0.30f);
            const Vec4 node_col{color.x, color.y, color.z, node_alpha};

            // Emit kRingSides + 1 vertices so u wraps cleanly 0.0 -> 1.0 with zero backward UV seam
            for (std::size_t s = 0; s <= kRingSides; ++s) {
                const bool is_seam = (s == kRingSides);
                const float u_coord = static_cast<float>(s) / static_cast<float>(kRingSides);
                const float angle = is_seam ? 0.0f : (u_coord * kTwoPi);
                const float ca = std::cos(angle);
                const float sa = std::sin(angle);
                // Mild non-spiral cross-sectional ellipticity breathing
                const float oval = 1.0f + calm_gate * 0.035f * std::cos(angle * 2.0f + w1 * 0.6f);
                const Vec3 radial_dir = ptf.normal * ca + ptf.binormal * sa;
                const Vec3 pos = chain.nodes[i].position + radial_dir * (base_rad * oval);
                vertices_[vertex_count_++] = rhi::Vertex3D{
                    pos, radial_dir, node_col, {u_coord, arc_dist}
                };
            }
        }

        // Outward-facing CCW winding: (e_angle x e_tangent) = +radial_normal
        for (std::size_t i = 0; i + 1u < chain.active_count; ++i) {
            const uint32_t r0 = static_cast<uint32_t>(i * kRingVerts);
            const uint32_t r1 = static_cast<uint32_t>((i + 1u) * kRingVerts);
            for (std::size_t s = 0; s < kRingSides; ++s) {
                const uint32_t u0 = static_cast<uint32_t>(s);
                const uint32_t u1 = static_cast<uint32_t>(s + 1u);
                indices_[index_count_++] = r0 + u0;
                indices_[index_count_++] = r0 + u1;
                indices_[index_count_++] = r1 + u1;
                indices_[index_count_++] = r0 + u0;
                indices_[index_count_++] = r1 + u1;
                indices_[index_count_++] = r1 + u0;
            }
        }
    }

    [[nodiscard]] std::span<const rhi::Vertex3D> vertices() const noexcept {
        return {vertices_.data(), vertex_count_};
    }
    [[nodiscard]] std::span<const uint32_t> indices() const noexcept {
        return {indices_.data(), index_count_};
    }

private:
    std::array<rhi::Vertex3D, kMaxVertices> vertices_{};
    std::array<uint32_t, kMaxIndices> indices_{};
    std::size_t vertex_count_{0};
    std::size_t index_count_{0};
};

// Zero-Alloc Glossy Wet Splat Decal Quad Builder (maps FluidSimulator::splats() to GPU VBO/EBO)
class WetSplatBuilder {
public:
    static constexpr std::size_t kMaxSplats = FluidSimulator::kMaxSplats;
    static constexpr std::size_t kMaxVertices = kMaxSplats * 4u;
    static constexpr std::size_t kMaxIndices = kMaxSplats * 6u;

    void build(const std::array<SplatMark, kMaxSplats>& splats, Vec4 stream_tint) noexcept {
        vertex_count_ = 0;
        index_count_ = 0;

        for (std::size_t idx = 0; idx < kMaxSplats; ++idx) {
            const auto& s = splats[idx];
            if (!s.active || s.radius <= 0.001f) continue;

            const Vec3 n = normalize_safe(s.normal, {0.0f, 1.0f, 0.0f});
            const Vec3 ref = (std::fabs(n.y) < 0.9f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
            const Vec3 b1 = normalize_safe(cross(n, ref), {1.0f, 0.0f, 0.0f});
            const Vec3 b2 = cross(n, b1);

            // Deterministic per-slot rotation so overlapping puddles never look identical
            const float rot = static_cast<float>((idx * 73u) % 360u) * kDegToRad;
            const float cr = std::cos(rot);
            const float sr = std::sin(rot);
            const Vec3 t1 = b1 * cr + b2 * sr;
            const Vec3 t2 = b2 * cr - b1 * sr;

            // Micro-lift along normal prevents both floor-vs-splat AND splat-vs-splat Z-fighting
            const float lift = 0.003f + static_cast<float>(idx % 16u) * 0.00035f;
            const Vec3 center = s.position + n * lift;
            const float half_sz = s.radius * 2.15f;
            const Vec4 col{stream_tint.x, stream_tint.y, stream_tint.z, clamp_val(s.alpha, 0.15f, 0.96f)};

            const uint32_t base = static_cast<uint32_t>(vertex_count_);
            vertices_[vertex_count_++] = {center - t1 * half_sz - t2 * half_sz, n, col, {0.0f, 0.0f}};
            vertices_[vertex_count_++] = {center + t1 * half_sz - t2 * half_sz, n, col, {1.0f, 0.0f}};
            vertices_[vertex_count_++] = {center + t1 * half_sz + t2 * half_sz, n, col, {1.0f, 1.0f}};
            vertices_[vertex_count_++] = {center - t1 * half_sz + t2 * half_sz, n, col, {0.0f, 1.0f}};

            indices_[index_count_++] = base + 0u;
            indices_[index_count_++] = base + 1u;
            indices_[index_count_++] = base + 2u;
            indices_[index_count_++] = base + 0u;
            indices_[index_count_++] = base + 2u;
            indices_[index_count_++] = base + 3u;
        }
    }

    [[nodiscard]] std::span<const rhi::Vertex3D> vertices() const noexcept {
        return {vertices_.data(), vertex_count_};
    }
    [[nodiscard]] std::span<const uint32_t> indices() const noexcept {
        return {indices_.data(), index_count_};
    }

private:
    std::array<rhi::Vertex3D, kMaxVertices> vertices_{};
    std::array<uint32_t, kMaxIndices> indices_{};
    std::size_t vertex_count_{0};
    std::size_t index_count_{0};
};

// Zero-Alloc Animated Faucet Water Stream Chain for ExitFaucet & ExitStealthWash beats
[[nodiscard]] inline StreamChain build_faucet_stream_chain(float time_sec, float flow_strength) noexcept {
    StreamChain chain{};
    if (flow_strength <= 0.02f) return chain;

    constexpr std::size_t kSegs = 14u;
    const Vec3 spout{-2.985f, 1.040f, 1.35f};
    const Vec3 basin{-3.065f, 0.905f, 1.35f};
    const float base_r = 0.0065f * (0.55f + 0.55f * clamp_val(flow_strength, 0.0f, 1.0f));

    for (std::size_t i = 0; i < kSegs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSegs - 1u);
        // Gentle forward-downward arc from spout into basin with subtle live flow wobble
        const float wobble_z = 0.0022f * t * std::sin(time_sec * 18.0f - t * 6.5f);
        const Vec3 pos{
            lerp_f(spout.x, basin.x, t * t),
            lerp_f(spout.y, basin.y, t) - 0.012f * t * (1.0f - t),
            spout.z + wobble_z
        };
        const Vec3 vel{-0.35f * t, -1.65f - 1.2f * t, 0.0f};
        chain.nodes[i] = StreamNode{pos, vel, base_r * (1.0f - 0.14f * t), true};
    }
    chain.active_count = kSegs;
    chain.impact.hit = true;
    chain.impact.point = basin;
    chain.impact.normal = {0.0f, 1.0f, 0.0f};
    chain.impact.zone = HitZone::WaterPit;
    chain.flow_rate = flow_strength;
    return chain;
}

} // namespace gp::app
