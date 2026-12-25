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
#include "core/floor_plan.hpp"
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

    void add_cylinder_y(Vec3 base_center, float r_bottom, float r_top, float height, int segs, Vec4 col, bool capped = true) {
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
        if (capped && segs >= 3) {
            // Solid top disk (+Y normal)
            if (r_top > 1e-4f) {
                const uint32_t tc = static_cast<uint32_t>(vertices.size());
                vertices.push_back({{base_center.x, base_center.y + height, base_center.z}, {0.0f, 1.0f, 0.0f}, col, {}});
                for (int i = 0; i <= segs; ++i) {
                    const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                    vertices.push_back({{base_center.x + std::cos(a) * r_top, base_center.y + height, base_center.z + std::sin(a) * r_top}, {0.0f, 1.0f, 0.0f}, col, {}});
                }
                for (int i = 0; i < segs; ++i) {
                    indices.push_back(tc);
                    indices.push_back(tc + 1u + static_cast<uint32_t>(i + 1));
                    indices.push_back(tc + 1u + static_cast<uint32_t>(i));
                }
            }
            // Solid bottom disk (-Y normal)
            if (r_bottom > 1e-4f) {
                const uint32_t bc = static_cast<uint32_t>(vertices.size());
                vertices.push_back({{base_center.x, base_center.y, base_center.z}, {0.0f, -1.0f, 0.0f}, col, {}});
                for (int i = 0; i <= segs; ++i) {
                    const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                    vertices.push_back({{base_center.x + std::cos(a) * r_bottom, base_center.y, base_center.z + std::sin(a) * r_bottom}, {0.0f, -1.0f, 0.0f}, col, {}});
                }
                for (int i = 0; i < segs; ++i) {
                    indices.push_back(bc);
                    indices.push_back(bc + 1u + static_cast<uint32_t>(i));
                    indices.push_back(bc + 1u + static_cast<uint32_t>(i + 1));
                }
            }
        }
    }
    void add_quad_pose(Pose2D pose, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec4 col, float uv_scale = 0.0f) {
        add_quad(pose.to_world(a), pose.to_world(b), pose.to_world(c), pose.to_world(d), col, uv_scale);
    }

    void add_box_pose(Pose2D pose, Vec3 center, Vec3 half_ext, Vec4 col, float uv_scale = 0.0f) {
        const float x0 = center.x - half_ext.x, x1 = center.x + half_ext.x;
        const float y0 = center.y - half_ext.y, y1 = center.y + half_ext.y;
        const float z0 = center.z - half_ext.z, z1 = center.z + half_ext.z;
        add_quad_pose(pose, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, col, uv_scale);
        add_quad_pose(pose, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, col, uv_scale);
        add_quad_pose(pose, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, col, uv_scale);
        add_quad_pose(pose, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, col, uv_scale);
        add_quad_pose(pose, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, col, uv_scale);
        add_quad_pose(pose, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, col, uv_scale);
    }

    void add_cylinder_y_pose(Pose2D pose, Vec3 base_center, float r_bottom, float r_top, float height, int segs, Vec4 col) {
        add_cylinder_y(pose.to_world(base_center), r_bottom, r_top, height, segs, col);
    }

    // Smooth rotated UV ellipsoid with exact analytical outward normals (zero flat boxy slabs!)
    void add_ellipsoid(
        Vec3 center,
        Vec3 radii,
        int stacks,
        int slices,
        Vec4 col,
        float rot_x = 0.0f,
        float rot_y = 0.0f,
        float rot_z = 0.0f)
    {
        if (stacks < 3 || slices < 4) return;
        const float cx = std::cos(rot_x), sx = std::sin(rot_x);
        const float cy = std::cos(rot_y), sy = std::sin(rot_y);
        const float cz = std::cos(rot_z), sz = std::sin(rot_z);
        auto rot = [&](Vec3 v) noexcept -> Vec3 {
            // Rz * Ry * Rx
            const Vec3 v1{v.x, v.y * cx - v.z * sx, v.y * sx + v.z * cx};
            const Vec3 v2{v1.x * cy + v1.z * sy, v1.y, -v1.x * sy + v1.z * cy};
            return {v2.x * cz - v2.y * sz, v2.x * sz + v2.y * cz, v2.z};
        };

        const uint32_t base = static_cast<uint32_t>(vertices.size());
        const float irx = (radii.x > 1e-5f) ? (1.0f / radii.x) : 1.0f;
        const float iry = (radii.y > 1e-5f) ? (1.0f / radii.y) : 1.0f;
        const float irz = (radii.z > 1e-5f) ? (1.0f / radii.z) : 1.0f;

        for (int i = 0; i <= stacks; ++i) {
            const float phi = -0.5f * kPi + kPi * (static_cast<float>(i) / static_cast<float>(stacks));
            const float cp = std::cos(phi);
            const float sp = std::sin(phi);
            for (int j = 0; j <= slices; ++j) {
                const float th = kTwoPi * (static_cast<float>(j) / static_cast<float>(slices));
                const float ct = std::cos(th);
                const float st = std::sin(th);
                const Vec3 unit{cp * ct, sp, cp * st};
                const Vec3 local{unit.x * radii.x, unit.y * radii.y, unit.z * radii.z};
                const Vec3 n_loc = normalize_safe({unit.x * irx, unit.y * iry, unit.z * irz}, {0.0f, 1.0f, 0.0f});
                vertices.push_back({center + rot(local), normalize_safe(rot(n_loc), {0.0f, 1.0f, 0.0f}), col, {}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(slices + 1);
        for (int i = 0; i < stacks; ++i) {
            for (int j = 0; j < slices; ++j) {
                const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
                const uint32_t b = a + stride;
                const uint32_t c = b + 1u;
                const uint32_t d = a + 1u;
                indices.push_back(a); indices.push_back(b); indices.push_back(c);
                indices.push_back(a); indices.push_back(c); indices.push_back(d);
            }
        }
    }

    // Smooth tapered cylinder/limb between any two 3D points with outward CCW winding & optional end caps
    void add_tapered_limb(Vec3 p0, Vec3 p1, float r0, float r1, int segs, Vec4 col, bool capped = true) {
        const Vec3 delta = p1 - p0;
        const float len = length(delta);
        if (len < 1e-5f || segs < 3) return;
        const Vec3 axis = delta * (1.0f / len);
        const Vec3 ref = (std::fabs(axis.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 u = normalize_safe(cross(ref, axis), {1.0f, 0.0f, 0.0f});
        const Vec3 v = normalize_safe(cross(axis, u), {0.0f, 0.0f, 1.0f});
        const float dr = (r0 - r1) / len;

        const uint32_t start = static_cast<uint32_t>(vertices.size());
        for (int i = 0; i <= segs; ++i) {
            const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
            const Vec3 radial = u * std::cos(a) + v * std::sin(a);
            const Vec3 n = normalize_safe(radial + axis * dr, radial);
            vertices.push_back({p0 + radial * r0, n, col, {}});
            vertices.push_back({p1 + radial * r1, n, col, {}});
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t b = start + static_cast<uint32_t>(i * 2);
            indices.push_back(b + 0); indices.push_back(b + 2); indices.push_back(b + 3);
            indices.push_back(b + 0); indices.push_back(b + 3); indices.push_back(b + 1);
        }
        if (capped) {
            if (r1 > 1e-4f) {
                const uint32_t tc = static_cast<uint32_t>(vertices.size());
                vertices.push_back({p1, axis, col, {}});
                for (int i = 0; i <= segs; ++i) {
                    const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                    const Vec3 radial = u * std::cos(a) + v * std::sin(a);
                    vertices.push_back({p1 + radial * r1, axis, col, {}});
                }
                for (int i = 0; i < segs; ++i) {
                    indices.push_back(tc);
                    indices.push_back(tc + 1u + static_cast<uint32_t>(i));
                    indices.push_back(tc + 1u + static_cast<uint32_t>(i + 1));
                }
            }
            if (r0 > 1e-4f) {
                const uint32_t bc = static_cast<uint32_t>(vertices.size());
                const Vec3 neg_ax = axis * -1.0f;
                vertices.push_back({p0, neg_ax, col, {}});
                for (int i = 0; i <= segs; ++i) {
                    const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                    const Vec3 radial = u * std::cos(a) + v * std::sin(a);
                    vertices.push_back({p0 + radial * r0, neg_ax, col, {}});
                }
                for (int i = 0; i < segs; ++i) {
                    indices.push_back(bc);
                    indices.push_back(bc + 1u + static_cast<uint32_t>(i + 1));
                    indices.push_back(bc + 1u + static_cast<uint32_t>(i));
                }
            }
        }
    }

    // Smooth vertical elliptic cross-section loft (ideal for hourglass waist, hips, ribcage & skirt curves!)
    void add_elliptic_frustum(
        Vec3 p0,
        Vec2 r0_xz,
        Vec3 p1,
        Vec2 r1_xz,
        int segs,
        Vec4 col,
        bool cap_bottom = true,
        bool cap_top = true)
    {
        if (segs < 4) return;
        const float dy = p1.y - p0.y;
        const uint32_t start = static_cast<uint32_t>(vertices.size());
        for (int i = 0; i <= segs; ++i) {
            const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
            const float ca = std::cos(a), sa = std::sin(a);
            const Vec3 v0{p0.x + ca * r0_xz.x, p0.y, p0.z + sa * r0_xz.y};
            const Vec3 v1{p1.x + ca * r1_xz.x, p1.y, p1.z + sa * r1_xz.y};
            const float avg_rx = std::fmax(0.01f, 0.5f * (r0_xz.x + r1_xz.x));
            const float avg_rz = std::fmax(0.01f, 0.5f * (r0_xz.y + r1_xz.y));
            const float dr_avg = 0.5f * ((r0_xz.x - r1_xz.x) + (r0_xz.y - r1_xz.y));
            const float slope_y = (std::fabs(dy) > 1e-4f) ? (dr_avg / dy) : 0.0f;
            const Vec3 n = normalize_safe({ca / avg_rx, slope_y * 0.35f, sa / avg_rz}, {ca, 0.0f, sa});
            vertices.push_back({v0, n, col, {}});
            vertices.push_back({v1, n, col, {}});
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t b = start + static_cast<uint32_t>(i * 2);
            indices.push_back(b + 0); indices.push_back(b + 1); indices.push_back(b + 3);
            indices.push_back(b + 0); indices.push_back(b + 3); indices.push_back(b + 2);
        }
        if (cap_top && r1_xz.x > 1e-4f && r1_xz.y > 1e-4f) {
            const uint32_t tc = static_cast<uint32_t>(vertices.size());
            vertices.push_back({p1, {0.0f, 1.0f, 0.0f}, col, {}});
            for (int i = 0; i <= segs; ++i) {
                const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                vertices.push_back({{p1.x + std::cos(a) * r1_xz.x, p1.y, p1.z + std::sin(a) * r1_xz.y}, {0.0f, 1.0f, 0.0f}, col, {}});
            }
            for (int i = 0; i < segs; ++i) {
                indices.push_back(tc);
                indices.push_back(tc + 1u + static_cast<uint32_t>(i + 1));
                indices.push_back(tc + 1u + static_cast<uint32_t>(i));
            }
        }
        if (cap_bottom && r0_xz.x > 1e-4f && r0_xz.y > 1e-4f) {
            const uint32_t bc = static_cast<uint32_t>(vertices.size());
            vertices.push_back({p0, {0.0f, -1.0f, 0.0f}, col, {}});
            for (int i = 0; i <= segs; ++i) {
                const float a = (static_cast<float>(i) / static_cast<float>(segs)) * kTwoPi;
                vertices.push_back({{p0.x + std::cos(a) * r0_xz.x, p0.y, p0.z + std::sin(a) * r0_xz.y}, {0.0f, -1.0f, 0.0f}, col, {}});
            }
            for (int i = 0; i < segs; ++i) {
                indices.push_back(bc);
                indices.push_back(bc + 1u + static_cast<uint32_t>(i));
                indices.push_back(bc + 1u + static_cast<uint32_t>(i + 1));
            }
        }
    }
};

// Transform-Driven Multi-Topology Restroom Architecture Builder (renders ALL 9 FloorPlanSpec topologies!)
// Supports multi-AABB L-shaped floors/ceilings, arbitrary wall orientations, doorway cutouts + lit exterior
// hallways, panoramic theme-matched scenic window dioramas, freestanding CenterIsland plumbing walls,
// overhead supply pipes, sink counter/basin/faucet, and hand dryer — 100% derived from FloorPlanSpec!
[[nodiscard]] inline MeshData build_floor_plan_room_mesh(
    const RestroomTheme& th,
    const FloorPlanSpec& fp)
{
    MeshData m;
    const Vec4 wall_a{th.tile_primary_rgb, 1.0f};
    const Vec4 wall_b{th.tile_secondary_rgb, 1.0f};
    const Vec4 floor_c{th.floor_tile_rgb, 1.0f};
    const Vec4 ceil_c{0.86f, 0.89f, 0.87f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 light_c{th.fluorescent_light_rgb, 1.0f};
    const Vec4 exit_g{th.exit_emergency_rgb, 1.0f};
    const float H = fp.ceiling_y;

    // 1. Floor, Ceiling & Fluorescent Light Bars across all FloorZones (1 or 2 zones for L-shaped rooms!)
    for (uint8_t zi = 0; zi < fp.zone_count; ++zi) {
        const auto& z = fp.zones[zi];
        m.add_quad({z.min_x, 0.0f, z.max_z}, {z.max_x, 0.0f, z.max_z},
                   {z.max_x, 0.0f, z.min_z}, {z.min_x, 0.0f, z.min_z}, floor_c, 2.2f);
        m.add_quad({z.min_x, H, z.min_z}, {z.max_x, H, z.min_z},
                   {z.max_x, H, z.max_z}, {z.min_x, H, z.max_z}, ceil_c, 0.6f);

        // Place clean ceiling light bars scaled to zone geometry
        const float cx = 0.5f * (z.min_x + z.max_x);
        const float cz = 0.5f * (z.min_z + z.max_z);
        const float wx = z.max_x - z.min_x;
        const float wz = z.max_z - z.min_z;
        if (wz >= wx * 1.35f) {
            // Elongated corridor / wing: 2 light bars along Z
            const float lx = std::fmin(0.62f, wx * 0.25f);
            m.add_box({cx, H - 0.06f, cz - wz * 0.24f}, {lx, 0.04f, 0.55f}, light_c);
            m.add_box({cx, H - 0.06f, cz + wz * 0.24f}, {lx, 0.04f, 0.55f}, light_c);
        } else {
            const float lx = std::fmin(1.60f, wx * 0.26f);
            m.add_box({cx, H - 0.06f, cz - wz * 0.22f}, {lx, 0.04f, 0.14f}, light_c);
            m.add_box({cx, H - 0.06f, cz + wz * 0.22f}, {lx, 0.04f, 0.14f}, light_c);
        }
    }
    if (fp.kind == FloorPlanKind::GrandHall) {
        // Warm salon chandelier bar above Concert Grand Piano alcove
        m.add_box({-2.95f, H - 0.06f, 2.85f}, {1.25f, 0.04f, 0.14f}, {1.0f, 0.96f, 0.84f, 1.0f});
    }

    // 2. Oriented Exterior Walls + Doorway Hallways + Theme-Matched Scenic Window Dioramas!
    for (uint8_t wi = 0; wi < fp.wall_count; ++wi) {
        const auto& ws = fp.walls[wi];
        const Vec4 wc = ws.secondary_tile ? wall_b : wall_a;
        const float hl = ws.half_len;

        if (ws.opening == WallOpeningKind::None) {
            m.add_quad_pose(ws.pose, {-hl, 0.0f, 0.0f}, {hl, 0.0f, 0.0f}, {hl, H, 0.0f}, {-hl, H, 0.0f}, wc, 2.8f);
        } else if (ws.opening == WallOpeningKind::Doorway) {
            const float u0 = clamp_val(ws.open_u_center - ws.open_u_half, -hl, hl);
            const float u1 = clamp_val(ws.open_u_center + ws.open_u_half, -hl, hl);
            const float oy1 = ws.open_y1;
            if (u0 > -hl + 0.01f) {
                m.add_quad_pose(ws.pose, {-hl, 0.0f, 0.0f}, {u0, 0.0f, 0.0f}, {u0, H, 0.0f}, {-hl, H, 0.0f}, wc, 2.8f);
            }
            if (u1 < hl - 0.01f) {
                m.add_quad_pose(ws.pose, {u1, 0.0f, 0.0f}, {hl, 0.0f, 0.0f}, {hl, H, 0.0f}, {u1, H, 0.0f}, wc, 2.8f);
            }
            m.add_quad_pose(ws.pose, {u0, oy1, 0.0f}, {u1, oy1, 0.0f}, {u1, H, 0.0f}, {u0, H, 0.0f}, wc, 2.8f);

            // Door frame jambs, lintel & glowing green EXIT sign on interior face (+Z)
            // (Exterior venue architecture mounts seamlessly in door_pose local z >= 0.06 via build_exterior_venue_mesh!)
            const Vec4 frame_c{0.26f, 0.30f, 0.28f, 1.0f};
            m.add_box_pose(ws.pose, {u0 - 0.02f, oy1 * 0.5f, 0.0f}, {0.03f, oy1 * 0.51f, 0.07f}, frame_c);
            m.add_box_pose(ws.pose, {u1 + 0.02f, oy1 * 0.5f, 0.0f}, {0.03f, oy1 * 0.51f, 0.07f}, frame_c);
            m.add_box_pose(ws.pose, {ws.open_u_center, oy1 + 0.02f, 0.0f}, {ws.open_u_half + 0.05f, 0.04f, 0.07f}, frame_c);
            m.add_box_pose(ws.pose, {ws.open_u_center, oy1 + 0.22f, 0.08f}, {0.36f, 0.12f, 0.05f}, exit_g);
        } else if (ws.opening == WallOpeningKind::ScenicWindow) {
            const float uc = ws.open_u_center;
            const float uh = ws.open_u_half;
            const float u0 = clamp_val(uc - uh, -hl, hl);
            const float u1 = clamp_val(uc + uh, -hl, hl);
            const float y0 = ws.open_y0;
            const float y1 = ws.open_y1;
            // 4 tiled panels around the window cutout
            m.add_quad_pose(ws.pose, {-hl, 0.0f, 0.0f}, {hl, 0.0f, 0.0f}, {hl, y0, 0.0f}, {-hl, y0, 0.0f}, wc, 2.8f);
            m.add_quad_pose(ws.pose, {-hl, y1, 0.0f}, {hl, y1, 0.0f}, {hl, H, 0.0f}, {-hl, H, 0.0f}, wc, 2.8f);
            if (u0 > -hl + 0.01f) {
                m.add_quad_pose(ws.pose, {-hl, y0, 0.0f}, {u0, y0, 0.0f}, {u0, y1, 0.0f}, {-hl, y1, 0.0f}, wc, 2.8f);
            }
            if (u1 < hl - 0.01f) {
                m.add_quad_pose(ws.pose, {u1, y0, 0.0f}, {hl, y0, 0.0f}, {hl, y1, 0.0f}, {u1, y1, 0.0f}, wc, 2.8f);
            }

            // Recessed aluminum window frame, sill & vertical mullions
            const Vec4 wframe{0.24f, 0.28f, 0.30f, 1.0f};
            const Vec4 wsill{th.porcelain_rgb.x * 0.90f, th.porcelain_rgb.y * 0.92f, th.porcelain_rgb.z * 0.92f, 1.0f};
            const float ym = 0.5f * (y0 + y1);
            const float yh = 0.5f * (y1 - y0);
            m.add_box_pose(ws.pose, {uc, y0 - 0.01f, -0.02f}, {uh + 0.05f, 0.035f, 0.09f}, wsill);
            m.add_box_pose(ws.pose, {uc, y1 + 0.01f, -0.03f}, {uh + 0.05f, 0.035f, 0.07f}, wframe);
            m.add_box_pose(ws.pose, {u0 - 0.01f, ym, -0.03f}, {0.04f, yh + 0.02f, 0.07f}, wframe);
            m.add_box_pose(ws.pose, {u1 + 0.01f, ym, -0.03f}, {0.04f, yh + 0.02f, 0.07f}, wframe);
            const int mullions = (uh > 2.0f) ? 3 : 2;
            for (int mi = 1; mi <= mullions; ++mi) {
                const float mx = lerp_f(u0, u1, static_cast<float>(mi) / static_cast<float>(mullions + 1));
                m.add_box_pose(ws.pose, {mx, ym, -0.03f}, {0.025f, yh, 0.04f}, wframe);
            }

            // Stylized Theme-Matched 3D Exterior Scenic Diorama centered at window Pose2D!
            const Pose2D dio_pose{ws.pose.to_world({uc, 0.0f, 0.0f}), ws.pose.yaw};
            const bool is_school = (th.id == "retro_school_90s_v1");
            const bool is_cyber  = (th.id == "cyber_nightclub_v1");
            const float dw = std::fmax(4.6f, uh * 2.2f);

            if (is_cyber) {
                const Vec4 sky_lo{0.18f, 0.08f, 0.34f, 1.0f};
                const Vec4 sky_hi{0.07f, 0.06f, 0.20f, 1.0f};
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -4.6f}, {dw, 0.8f, -4.6f}, {dw, 3.0f, -4.6f}, {-dw, 3.0f, -4.6f}, sky_lo);
                m.add_quad_pose(dio_pose, {-dw, 3.0f, -4.6f}, {dw, 3.0f, -4.6f}, {dw, 5.2f, -4.6f}, {-dw, 5.2f, -4.6f}, sky_hi);
                m.add_quad_pose(dio_pose, {-dw, 5.2f, -4.6f}, {dw, 5.2f, -4.6f}, {dw, 5.2f, -0.05f}, {-dw, 5.2f, -0.05f}, sky_hi);
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -0.05f}, {dw, 0.8f, -0.05f}, {dw, 0.8f, -4.6f}, {-dw, 0.8f, -4.6f}, {0.08f, 0.07f, 0.16f, 1.0f});
                m.add_box_pose(dio_pose, {1.25f, 3.10f, -4.25f}, {0.36f, 0.36f, 0.04f}, {1.0f, 0.26f, 0.72f, 1.0f});
                const Vec4 bld{0.10f, 0.12f, 0.24f, 1.0f};
                const Vec4 cyan{0.18f, 0.96f, 1.0f, 1.0f};
                const Vec4 pink{1.0f, 0.24f, 0.74f, 1.0f};
                const float bx[6] = {-2.2f, -1.25f, -0.35f, 0.55f, 1.45f, 2.35f};
                const float bh[6] = {2.1f, 2.6f, 1.9f, 2.5f, 2.0f, 2.4f};
                for (int i = 0; i < 6; ++i) {
                    const float bz = -2.6f - static_cast<float>(i % 2) * 0.85f;
                    m.add_box_pose(dio_pose, {bx[i], 0.8f + bh[i] * 0.5f, bz}, {0.38f, bh[i] * 0.5f, 0.36f}, bld);
                    const Vec4 neon = (i % 2 == 0) ? cyan : pink;
                    m.add_box_pose(dio_pose, {bx[i], 0.8f + bh[i] - 0.14f, bz + 0.37f}, {0.34f, 0.045f, 0.02f}, neon);
                    m.add_box_pose(dio_pose, {bx[i], 0.8f + bh[i] * 0.72f, bz + 0.37f}, {0.28f, 0.035f, 0.02f}, neon);
                    m.add_box_pose(dio_pose, {bx[i], 0.8f + bh[i] * 0.52f, bz + 0.37f}, {0.28f, 0.035f, 0.02f}, (i % 2 == 0) ? pink : cyan);
                }
                for (int r = -6; r <= 6; ++r) {
                    const float rx = static_cast<float>(r) * 0.34f;
                    const float ry = 2.05f + static_cast<float>((r * 3) & 3) * 0.18f;
                    m.add_box_pose(dio_pose, {rx, ry, -0.65f - static_cast<float>(r & 1) * 0.45f}, {0.008f, 0.16f, 0.008f}, {0.42f, 0.92f, 1.0f, 1.0f});
                }
            } else if (is_school) {
                const Vec4 sky{0.48f, 0.78f, 0.98f, 1.0f};
                const Vec4 grass{0.34f, 0.72f, 0.32f, 1.0f};
                const Vec4 brick{0.82f, 0.44f, 0.32f, 1.0f};
                const Vec4 trunk{0.46f, 0.30f, 0.16f, 1.0f};
                const Vec4 leaf_a{0.22f, 0.64f, 0.28f, 1.0f};
                const Vec4 leaf_b{0.34f, 0.76f, 0.36f, 1.0f};
                const Vec4 cloud{0.98f, 0.99f, 1.0f, 1.0f};
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -4.6f}, {dw, 0.8f, -4.6f}, {dw, 5.2f, -4.6f}, {-dw, 5.2f, -4.6f}, sky);
                m.add_quad_pose(dio_pose, {-dw, 5.2f, -4.6f}, {dw, 5.2f, -4.6f}, {dw, 5.2f, -0.05f}, {-dw, 5.2f, -0.05f}, sky);
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -0.05f}, {dw, 0.8f, -0.05f}, {dw, 0.8f, -4.6f}, {-dw, 0.8f, -4.6f}, grass);
                m.add_box_pose(dio_pose, { 1.45f, 3.10f, -4.25f}, {0.32f, 0.32f, 0.04f}, {1.0f, 0.92f, 0.42f, 1.0f});
                m.add_box_pose(dio_pose, {-1.15f, 2.98f, -3.70f}, {0.55f, 0.16f, 0.12f}, cloud);
                m.add_box_pose(dio_pose, {-0.95f, 3.12f, -3.65f}, {0.32f, 0.14f, 0.12f}, cloud);
                m.add_box_pose(dio_pose, { 0.35f, 3.04f, -3.85f}, {0.48f, 0.14f, 0.12f}, cloud);
                m.add_box_pose(dio_pose, {0.0f, 1.75f, -3.95f}, {3.10f, 0.85f, 0.35f}, brick);
                m.add_box_pose(dio_pose, {0.0f, 2.64f, -3.95f}, {3.16f, 0.08f, 0.40f}, {0.86f, 0.84f, 0.78f, 1.0f});
                for (int w = -3; w <= 3; ++w) {
                    m.add_box_pose(dio_pose, {static_cast<float>(w) * 0.74f, 2.10f, -3.58f}, {0.22f, 0.24f, 0.03f}, {0.80f, 0.92f, 0.98f, 1.0f});
                }
                const float tx[4] = {-1.85f, -0.65f, 0.75f, 1.85f};
                for (int i = 0; i < 4; ++i) {
                    const float tz = -1.85f - static_cast<float>(i % 2) * 0.65f;
                    m.add_cylinder_y_pose(dio_pose, {tx[i], 0.8f, tz}, 0.09f, 0.08f, 1.15f, 8, trunk);
                    m.add_box_pose(dio_pose, {tx[i], 2.15f, tz}, {0.44f, 0.36f, 0.38f}, leaf_a);
                    m.add_box_pose(dio_pose, {tx[i] + 0.10f, 2.48f, tz + 0.05f}, {0.30f, 0.26f, 0.28f}, leaf_b);
                }
            } else {
                const Vec4 sky_lo{0.68f, 0.86f, 0.98f, 1.0f};
                const Vec4 sky_hi{0.38f, 0.68f, 0.94f, 1.0f};
                const Vec4 cloud{0.98f, 0.99f, 1.0f, 1.0f};
                const Vec4 tower_a{0.46f, 0.58f, 0.66f, 1.0f};
                const Vec4 tower_b{0.58f, 0.68f, 0.74f, 1.0f};
                const Vec4 win_gl{0.82f, 0.94f, 0.99f, 1.0f};
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -4.6f}, {dw, 0.8f, -4.6f}, {dw, 2.8f, -4.6f}, {-dw, 2.8f, -4.6f}, sky_lo);
                m.add_quad_pose(dio_pose, {-dw, 2.8f, -4.6f}, {dw, 2.8f, -4.6f}, {dw, 5.2f, -4.6f}, {-dw, 5.2f, -4.6f}, sky_hi);
                m.add_quad_pose(dio_pose, {-dw, 5.2f, -4.6f}, {dw, 5.2f, -4.6f}, {dw, 5.2f, -0.05f}, {-dw, 5.2f, -0.05f}, sky_hi);
                m.add_quad_pose(dio_pose, {-dw, 0.8f, -0.05f}, {dw, 0.8f, -0.05f}, {dw, 0.8f, -4.6f}, {-dw, 0.8f, -4.6f}, {0.42f, 0.48f, 0.52f, 1.0f});
                m.add_box_pose(dio_pose, {-1.35f, 2.95f, -3.80f}, {0.62f, 0.16f, 0.14f}, cloud);
                m.add_box_pose(dio_pose, {-1.10f, 3.10f, -3.75f}, {0.36f, 0.15f, 0.14f}, cloud);
                m.add_box_pose(dio_pose, { 0.95f, 3.02f, -3.95f}, {0.58f, 0.15f, 0.14f}, cloud);
                m.add_box_pose(dio_pose, { 1.15f, 3.15f, -3.90f}, {0.34f, 0.13f, 0.14f}, cloud);
                const float sx[5] = {-2.25f, -1.05f, 0.08f, 1.15f, 2.30f};
                const float sh[5] = {1.95f, 2.35f, 1.75f, 2.48f, 2.05f};
                for (int i = 0; i < 5; ++i) {
                    const float sz = -2.75f - static_cast<float>(i % 2) * 0.75f;
                    m.add_box_pose(dio_pose, {sx[i], 0.8f + sh[i] * 0.5f, sz}, {0.42f, sh[i] * 0.5f, 0.36f}, (i % 2 == 0) ? tower_a : tower_b);
                    for (int fl = 0; fl < 4; ++fl) {
                        const float fy = 1.45f + static_cast<float>(fl) * 0.36f;
                        if (fy < 0.8f + sh[i] - 0.12f) {
                            m.add_box_pose(dio_pose, {sx[i], fy, sz + 0.37f}, {0.34f, 0.08f, 0.02f}, win_gl);
                        }
                    }
                }
            }
        }
    }

    // 3. Freestanding Center Island Plumbing Core (for CenterIsland floor plan!)
    if (fp.has_center_island) {
        const auto& ib = fp.island_box;
        const Vec3 ic{0.5f * (ib.min_x + ib.max_x), ib.y_max * 0.5f, 0.5f * (ib.min_z + ib.max_z)};
        const Vec3 ih{0.5f * (ib.max_x - ib.min_x), ib.y_max * 0.5f, 0.5f * (ib.max_z - ib.min_z)};
        m.add_box(ic, ih, wall_a, 2.8f);
        // Clean glossy ceramic top cap & chrome corner guards along the freestanding island!
        m.add_box({ic.x, ib.y_max + 0.025f, ic.z}, {ih.x + 0.025f, 0.025f, ih.z + 0.025f}, {th.porcelain_rgb, 1.0f});
        m.add_box({ib.min_x, ib.y_max * 0.5f, ic.z}, {0.02f, ih.y, ih.z + 0.01f}, chrome);
        m.add_box({ib.max_x, ib.y_max * 0.5f, ic.z}, {0.02f, ih.y, ih.z + 0.01f}, chrome);
    }

    // 4. Overhead Stainless Water Supply Header Pipes (per urinal bank, respecting OpenScenic sill height!)
    for (uint8_t pi = 0; pi < fp.header_pipe_count; ++pi) {
        const auto& hp = fp.header_pipes[pi];
        m.add_box_pose(hp.pose, {0.0f, hp.height_y, 0.0f}, {hp.half_len, 0.03f, 0.03f}, chrome);
    }

    // 5. Sink Counter, Recessed Ceramic Basin & Curved Sensor Faucet (transformed cleanly by fp.sink_pose!)
    const Vec4 counter_c{th.porcelain_rgb.x * 0.90f, th.porcelain_rgb.y * 0.92f, th.porcelain_rgb.z * 0.93f, 1.0f};
    const Vec4 basin_c{th.porcelain_rgb.x * 0.72f, th.porcelain_rgb.y * 0.80f, th.porcelain_rgb.z * 0.84f, 1.0f};
    m.add_box_pose(fp.sink_pose, {0.0f, 0.82f, 0.30f}, {0.95f, 0.08f, 0.28f}, counter_c);
    m.add_box_pose(fp.sink_pose, {0.0f, 0.902f, 0.33f}, {0.28f, 0.008f, 0.16f}, basin_c);
    m.add_cylinder_y_pose(fp.sink_pose, {0.0f, 0.908f, 0.32f}, 0.032f, 0.032f, 0.005f, 12, chrome);
    // Curved chrome sensor faucet riser + spout reaching toward +Z over basin
    m.add_box_pose(fp.sink_pose, {0.0f, 0.99f, 0.18f}, {0.025f, 0.10f, 0.025f}, chrome);
    m.add_box_pose(fp.sink_pose, {0.0f, 1.075f, 0.30f}, {0.022f, 0.020f, 0.13f}, chrome);
    m.add_box_pose(fp.sink_pose, {0.0f, 1.055f, 0.415f}, {0.020f, 0.024f, 0.018f}, chrome);
    m.add_box_pose(fp.sink_pose, {0.0f, 0.955f, 0.208f}, {0.016f, 0.012f, 0.008f}, {0.92f, 0.16f, 0.18f, 1.0f});

    // (6. Flush Detailed Interactive Hand Dryer is rendered separately via build_hand_dryer_mesh at fp.dryer_pose!)

    return m;
}

// Detailed Flush Wall-Mounted Hand Dryer (backplate strictly at z = 0.000 -> ZERO floating gap!)
// Features recessed dark bottom air-vent slot, chrome nozzle lip, metallic faceplate badge & red IR sensor LED!
[[nodiscard]] inline MeshData build_hand_dryer_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 gasket{0.18f, 0.21f, 0.22f, 1.0f};
    const Vec4 body{0.93f, 0.95f, 0.96f, 1.0f};
    const Vec4 bevel{0.84f, 0.87f, 0.89f, 1.0f};
    const Vec4 vent_dark{0.08f, 0.10f, 0.12f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 badge{0.58f, 0.65f, 0.70f, 1.0f};
    const Vec4 ir_led{0.98f, 0.14f, 0.16f, 1.0f};

    // 1. Flush wall-mounting rear gasket plate (strictly z in [0.000, 0.018] — zero wall gap!)
    m.add_box({0.0f, 1.28f, 0.009f}, {0.165f, 0.205f, 0.009f}, gasket);
    // 2. Sculpted main enameled housing body (z in [0.018, 0.168]) + tapered front cowl (z in [0.168, 0.184])
    m.add_box({0.0f, 1.29f, 0.093f}, {0.158f, 0.190f, 0.075f}, body);
    m.add_box({0.0f, 1.295f, 0.174f}, {0.138f, 0.165f, 0.010f}, body);
    // Subtle beveled top cap & side accent ribs
    m.add_box({0.0f, 1.484f, 0.090f}, {0.146f, 0.009f, 0.070f}, bevel);
    m.add_box({-0.159f, 1.29f, 0.092f}, {0.004f, 0.160f, 0.056f}, bevel);
    m.add_box({ 0.159f, 1.29f, 0.092f}, {0.004f, 0.160f, 0.056f}, bevel);
    // Top intake ventilation louver slits
    for (int li = -1; li <= 1; ++li) {
        m.add_box({0.0f, 1.494f, 0.068f + static_cast<float>(li) * 0.024f}, {0.105f, 0.003f, 0.006f}, vent_dark);
    }
    // 3. Recessed dark bottom air-vent slot + gleaming chrome nozzle lip!
    m.add_box({0.0f, 1.095f, 0.102f}, {0.118f, 0.014f, 0.054f}, vent_dark);
    m.add_box({0.0f, 1.084f, 0.106f}, {0.096f, 0.010f, 0.036f}, chrome);
    m.add_box({0.0f, 1.076f, 0.106f}, {0.076f, 0.005f, 0.022f}, vent_dark);
    // 4. Brushed metallic faceplate brand badge + sleek recessed stripe
    m.add_box({0.0f, 1.375f, 0.186f}, {0.084f, 0.024f, 0.004f}, chrome);
    m.add_box({0.0f, 1.375f, 0.190f}, {0.064f, 0.011f, 0.002f}, badge);
    m.add_box({0.0f, 1.265f, 0.185f}, {0.108f, 0.005f, 0.003f}, bevel);
    // 5. Tiny glowing red infrared sensor lens & LED indicator along lower front lip!
    m.add_box({0.0f, 1.158f, 0.185f}, {0.030f, 0.014f, 0.004f}, vent_dark);
    m.add_box({0.0f, 1.158f, 0.189f}, {0.008f, 0.008f, 0.003f}, ir_led);
    return m;
}

// Hinged Restroom Exit Door Leaf (local origin at left hinge X=0, swings open smoothly for OpenDoorPassersby / Wedding!)
[[nodiscard]] inline MeshData build_exit_door_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    m.add_box({0.55f, 1.10f, 0.0f}, {0.55f, 1.10f, 0.04f}, {0.32f, 0.42f, 0.38f, 1.0f});
    m.add_box({0.91f, 1.05f, -0.06f}, {0.03f, 0.14f, 0.035f}, chrome); // Interior handle
    m.add_box({0.91f, 1.05f,  0.06f}, {0.03f, 0.14f, 0.035f}, chrome); // Exterior handle
    return m;
}

// Canonical Local Highlightable Diegetic Fixtures (back wall at local z=0, facing local +Z into room!)
[[nodiscard]] inline MeshData build_mirror_fixture_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    // Back frame strictly proud of wall (+1.8 cm) and glass cleanly proud of frame (ZERO coplanar overlap!)
    m.add_box({0.0f, 1.62f, 0.036f}, {0.92f, 0.60f, 0.018f}, chrome);
    m.add_box({0.0f, 1.62f, 0.068f}, {0.88f, 0.56f, 0.013f}, {0.66f, 0.80f, 0.86f, 1.0f});
    return m;
}

// Wall Hygiene Scoreboard: strictly proud of wall (+1.6 cm backing frame), non-overlapping header & chart layers -> ZERO Z-fighting!
[[nodiscard]] inline MeshData build_hygiene_board_mesh() {
    MeshData m;
    const Vec4 frame_dk{0.18f, 0.24f, 0.22f, 1.0f};
    const Vec4 board_cr{0.95f, 0.93f, 0.84f, 1.0f};
    const Vec4 header_g{0.16f, 0.46f, 0.32f, 1.0f};
    // 1. Clean backing frame mounted +1.6 cm proud of wall (z in [0.016, 0.042])
    m.add_box({0.0f, 1.56f, 0.029f}, {0.445f, 0.475f, 0.013f}, frame_dk);
    // 2. Cream board body (y in [1.110, 1.836], z in [0.043, 0.068]) — strictly below header!
    m.add_box({0.0f, 1.473f, 0.0555f}, {0.415f, 0.363f, 0.0125f}, board_cr);
    // 3. Green header plaque (y in [1.842, 2.008], z in [0.043, 0.077]) — strictly separate Y & proud Z!
    m.add_box({0.0f, 1.925f, 0.060f}, {0.415f, 0.083f, 0.017f}, header_g);
    // 4. Score chart bars strictly proud of cream board face (z in [0.070, 0.082])
    m.add_box({0.0f, 1.66f, 0.076f}, {0.30f, 0.038f, 0.006f}, {0.26f, 0.52f, 0.40f, 1.0f});
    m.add_box({0.0f, 1.50f, 0.076f}, {0.24f, 0.038f, 0.006f}, {0.88f, 0.68f, 0.18f, 1.0f});
    m.add_box({0.0f, 1.34f, 0.076f}, {0.32f, 0.038f, 0.006f}, {0.72f, 0.28f, 0.24f, 1.0f});
    return m;
}

[[nodiscard]] inline MeshData build_vending_machine_mesh() {
    MeshData m;
    m.add_box({0.0f, 1.05f, 0.38f}, {0.52f, 1.05f, 0.35f}, {0.20f, 0.34f, 0.46f, 1.0f});
    m.add_box({0.0f, 1.25f, 0.74f}, {0.38f, 0.56f, 0.02f}, {0.72f, 0.88f, 0.96f, 1.0f});
    const Vec4 cans[5] = {
        {0.82f, 0.92f, 0.98f, 1.0f}, {0.36f, 0.22f, 0.12f, 1.0f},
        {0.96f, 0.92f, 0.42f, 1.0f}, {0.72f, 0.46f, 0.14f, 1.0f},
        {0.68f, 0.98f, 0.20f, 1.0f}
    };
    for (int i = 0; i < 5; ++i) {
        m.add_box({0.0f, 1.52f - i * 0.16f, 0.76f}, {0.26f, 0.05f, 0.03f}, cans[i]);
    }
    return m;
}

// High-contrast 3D world PUSH / PULL signage mounted in Exit-Door-Leaf local coordinates (swings WITH the door!)
[[nodiscard]] inline MeshData build_door_sign_mesh(bool is_push) {
    MeshData m;
    const Vec4 plate = is_push ? Vec4{0.10f, 0.58f, 0.36f, 1.0f} : Vec4{0.82f, 0.30f, 0.16f, 1.0f};
    const Vec4 border{0.96f, 0.96f, 0.94f, 1.0f};
    const Vec4 letter{1.0f, 0.99f, 0.95f, 1.0f};

    // Placard centered on door leaf at local (0.55, 1.50, -0.052) facing -Z into restroom
    m.add_box({0.55f, 1.50f, -0.048f}, {0.34f, 0.14f, 0.012f}, border);
    m.add_box({0.55f, 1.50f, -0.058f}, {0.32f, 0.12f, 0.010f}, plate);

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
    const float start_x = 0.55f + total_w * 0.5f;
    const float top_y = 1.50f + 3.5f * px;

    for (int ci = 0; ci < 4; ++ci) {
        const auto rows = glyph(word[ci]);
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if ((rows[static_cast<std::size_t>(r)] & (1u << (4 - c))) != 0u) {
                    const float x = start_x - (static_cast<float>(ci * 6 + c) + 0.5f) * px;
                    const float y = top_y - (static_cast<float>(r) + 0.5f) * px;
                    m.add_box({x, y, -0.072f}, {px * 0.48f, px * 0.48f, 0.008f}, letter);
                }
            }
        }
    }
    return m;
}

// Enclosed Restroom Toilet Stall Partitions in stall_bank_pose local coordinates (supports 1..3 stalls, back z=0, faces +Z!)
[[nodiscard]] inline MeshData build_stall_enclosure_mesh(const RestroomTheme& th, uint8_t stall_count) {
    MeshData m;
    if (stall_count == 0u) return m;
    const Vec4 panel{
        lerp_f(th.tile_secondary_rgb.x, 0.30f, 0.35f),
        lerp_f(th.tile_secondary_rgb.y, 0.36f, 0.35f),
        lerp_f(th.tile_secondary_rgb.z, 0.35f, 0.35f),
        1.0f
    };
    const Vec4 pilaster{panel.x * 0.86f, panel.y * 0.88f, panel.z * 0.88f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};

    const uint8_t n = (stall_count > 3u) ? 3u : stall_count;
    const float x_start = -0.5f * static_cast<float>(n) * 0.86f;
    for (uint8_t s = 0; s <= n; ++s) {
        const float px = x_start + static_cast<float>(s) * 0.86f;
        m.add_box({px, 1.15f, 0.575f}, {0.020f, 0.97f, 0.575f}, panel);
        m.add_box({px, 1.15f, 1.15f},  {0.036f, 0.97f, 0.032f}, pilaster);
        m.add_cylinder_y({px, 0.0f, 1.15f}, 0.022f, 0.022f, 0.18f, 8, chrome);
    }
    const float total_half = 0.5f * static_cast<float>(n) * 0.86f;
    m.add_box({0.0f, 2.14f, 1.15f}, {total_half + 0.03f, 0.030f, 0.038f}, chrome);
    return m;
}

// Hinged Stall Door Leaf in stall_door_hinge_pose local coords (hinge at X=0, panel extends X in [0..0.80], faces +Z!)
[[nodiscard]] inline MeshData build_stall_door_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 door_c{
        lerp_f(th.tile_primary_rgb.x, 0.34f, 0.38f),
        lerp_f(th.tile_primary_rgb.y, 0.42f, 0.38f),
        lerp_f(th.tile_primary_rgb.z, 0.40f, 0.38f),
        1.0f
    };
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 vacant_g{0.20f, 0.86f, 0.42f, 1.0f};
    m.add_box({0.40f, 1.11f, 0.0f}, {0.40f, 0.91f, 0.020f}, door_c);
    m.add_box({0.68f, 1.04f,  0.034f}, {0.016f, 0.09f, 0.016f}, chrome);
    m.add_box({0.68f, 1.04f, -0.034f}, {0.016f, 0.09f, 0.016f}, chrome);
    m.add_box({0.68f, 1.16f,  0.026f}, {0.022f, 0.022f, 0.012f}, vacant_g);
    return m;
}

// Low-Poly White Ceramic Toilet + Wall Toilet-Paper Roll (canonical local origin facing +Z!)
[[nodiscard]] inline MeshData build_toilet_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 porc{th.porcelain_rgb.x * 0.96f, th.porcelain_rgb.y * 0.97f, th.porcelain_rgb.z * 0.98f, 1.0f};
    const Vec4 porc_s{th.porcelain_rgb.x * 0.86f, th.porcelain_rgb.y * 0.88f, th.porcelain_rgb.z * 0.90f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.44f, 0.80f, 0.92f, 0.94f};
    const Vec4 paper{0.98f, 0.98f, 0.96f, 1.0f};

    m.add_box({0.0f, 0.16f, -0.02f}, {0.14f, 0.16f, 0.17f}, porc_s);
    m.add_box({0.0f, 0.36f,  0.04f}, {0.18f, 0.10f, 0.22f}, porc);
    m.add_box({-0.155f, 0.46f, 0.04f}, {0.026f, 0.022f, 0.20f}, porc);
    m.add_box({ 0.155f, 0.46f, 0.04f}, {0.026f, 0.022f, 0.20f}, porc);
    m.add_box({ 0.000f, 0.46f, 0.23f}, {0.18f, 0.022f, 0.026f}, porc);
    m.add_box({ 0.000f, 0.435f, 0.04f}, {0.11f, 0.012f, 0.14f}, water);
    m.add_box({ 0.0f, 0.62f, -0.21f}, {0.19f, 0.24f, 0.10f}, porc);
    m.add_box({ 0.0f, 0.87f, -0.21f}, {0.20f, 0.022f, 0.11f}, porc_s);
    m.add_box({-0.19f, 0.78f, -0.12f}, {0.045f, 0.016f, 0.02f}, chrome);
    m.add_cylinder_y({-0.34f, 0.58f, -0.02f}, 0.055f, 0.055f, 0.11f, 10, paper);
    m.add_box({-0.38f, 0.64f, -0.02f}, {0.02f, 0.02f, 0.06f}, chrome);
    return m;
}

// Countertop Tissue Dispenser Box in sink_pose local coordinates (sits neatly on countertop at x=+0.67, z=0.30!)
[[nodiscard]] inline MeshData build_tissue_dispenser_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 box_c{0.92f, 0.95f, 0.93f, 1.0f};
    const Vec4 trim_c{th.tile_secondary_rgb.x * 0.75f, th.tile_secondary_rgb.y * 0.88f, th.tile_secondary_rgb.z * 0.82f, 1.0f};
    const Vec4 slot_c{0.16f, 0.20f, 0.18f, 1.0f};
    const Vec4 paper{0.99f, 0.99f, 0.97f, 1.0f};

    m.add_box({0.67f, 0.948f, 0.30f}, {0.145f, 0.048f, 0.095f}, box_c);
    m.add_box({0.67f, 0.995f, 0.30f}, {0.148f, 0.008f, 0.098f}, trim_c);
    m.add_box({0.67f, 1.004f, 0.30f}, {0.075f, 0.005f, 0.024f}, slot_c);
    m.add_quad({0.62f, 1.005f, 0.30f}, {0.72f, 1.005f, 0.30f},
               {0.69f, 1.088f, 0.34f}, {0.64f, 1.072f, 0.27f}, paper);
    m.add_quad({0.72f, 1.005f, 0.30f}, {0.62f, 1.005f, 0.30f},
               {0.64f, 1.072f, 0.27f}, {0.69f, 1.088f, 0.34f}, paper);
    return m;
}

// First-Person View-Space Held Tissue Prop (Dry = bright crisp folded white; Wet = darker damp soggy sheet!)
[[nodiscard]] inline MeshData build_held_tissue_mesh(bool is_wet) {
    MeshData m;
    if (!is_wet) {
        const Vec4 p1{0.99f, 0.99f, 0.97f, 1.0f};
        const Vec4 p2{0.91f, 0.92f, 0.89f, 1.0f};
        // Crisp folded square dry paper sheet with lifted corner fold
        m.add_box({0.0f, 0.0f, 0.0f}, {0.052f, 0.052f, 0.004f}, p1);
        m.add_quad({-0.050f, 0.050f, 0.005f}, {0.050f, 0.050f, 0.005f},
                   { 0.036f, 0.005f, 0.022f}, {-0.036f, 0.015f, 0.016f}, p2);
    } else {
        const Vec4 wet_core{0.76f, 0.82f, 0.82f, 0.94f};
        const Vec4 wet_edge{0.58f, 0.68f, 0.69f, 0.92f};
        // Slightly slumped, damp gray-cyan soggy tissue hanging down
        m.add_box({ 0.000f, -0.008f, 0.000f}, {0.044f, 0.058f, 0.003f}, wet_core);
        m.add_box({ 0.006f, -0.024f, 0.004f}, {0.036f, 0.038f, 0.003f}, wet_edge);
    }
    return m;
}

// Modular Porcelain Urinal Mesh matching UrinalSdfParams visually (supports Classic, Compact & Oversized sub-variants!)
[[nodiscard]] inline MeshData build_urinal_mesh(
    const RestroomTheme& th,
    PorcelainSizeVariant size_variant = PorcelainSizeVariant::Classic)
{
    MeshData m;
    const Vec4 porc{th.porcelain_rgb.x * 0.94f, th.porcelain_rgb.y * 0.96f, th.porcelain_rgb.z * 0.97f, 1.0f};
    const Vec4 porc_back{th.porcelain_rgb.x * 0.84f, th.porcelain_rgb.y * 0.89f, th.porcelain_rgb.z * 0.92f, 1.0f};
    const Vec4 porc_inner{th.porcelain_rgb.x * 0.80f, th.porcelain_rgb.y * 0.85f, th.porcelain_rgb.z * 0.89f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.38f, 0.74f, 0.88f, 0.94f};

    // Match make_styled_urinal_sdf(style=0, size_variant) dimensions 1:1
    float half_w = 0.22f;
    float back_half_h = 0.36f;
    float back_y = 0.82f;
    float cheek_x = 0.20f;
    float cheek_thick = 0.035f;
    float cheek_y = 0.77f;
    float cheek_h = 0.32f;
    float cheek_z = -0.36f;
    float cheek_dz = 0.19f;
    float base_y = 0.42f;
    float base_dz = 0.21f;
    float front_lip_y = 0.495f;
    float front_lip_z = -0.17f;
    float cap_y = 1.15f;
    float water_y = 0.482f;
    float water_z = -0.35f;
    float water_r = 0.115f;
    float valve_scale = 1.0f;

    if (size_variant == PorcelainSizeVariant::Compact) {
        // Petite narrow & shallower bowl (matches SDF bowl_half_extents {0.155, 0.31, 0.195})
        half_w = 0.155f;
        back_half_h = 0.31f;
        back_y = 0.81f;
        cheek_x = 0.140f;
        cheek_thick = 0.026f;
        cheek_y = 0.78f;
        cheek_h = 0.27f;
        cheek_z = -0.39f;
        cheek_dz = 0.155f;
        base_y = 0.46f;
        base_dz = 0.165f;
        front_lip_y = 0.525f;
        front_lip_z = -0.235f;
        cap_y = 1.10f;
        water_y = 0.512f;
        water_z = -0.38f;
        water_r = 0.080f;
        valve_scale = 0.84f;
    } else if (size_variant == PorcelainSizeVariant::Oversized) {
        // Wide, deep sculpted basin (matches SDF bowl_half_extents {0.285, 0.38, 0.275})
        half_w = 0.285f;
        back_half_h = 0.39f;
        back_y = 0.79f;
        cheek_x = 0.262f;
        cheek_thick = 0.042f;
        cheek_y = 0.75f;
        cheek_h = 0.35f;
        cheek_z = -0.34f;
        cheek_dz = 0.225f;
        base_y = 0.39f;
        base_dz = 0.245f;
        front_lip_y = 0.468f;
        front_lip_z = -0.125f;
        cap_y = 1.18f;
        water_y = 0.452f;
        water_z = -0.33f;
        water_r = 0.148f;
        valve_scale = 1.16f;
    }

    // Back porcelain slab
    m.add_box({0.0f, back_y, -0.55f}, {half_w, back_half_h, 0.04f}, porc_back);
    // Left & right curved porcelain cheeks (framing silent side walls)
    m.add_box({-cheek_x, cheek_y, cheek_z}, {cheek_thick, cheek_h, cheek_dz}, porc_inner);
    m.add_box({ cheek_x, cheek_y, cheek_z}, {cheek_thick, cheek_h, cheek_dz}, porc_inner);
    // Lower bowl basin & deeper front porcelain rim lip (gives unmistakable brimming reservoir for clogged water!)
    m.add_box({0.0f, base_y, cheek_z}, {half_w, 0.06f, base_dz}, porc_inner);
    m.add_box({0.0f, front_lip_y + 0.020f, front_lip_z}, {half_w, 0.068f, 0.026f}, porc);
    if (size_variant == PorcelainSizeVariant::Oversized) {
        // Extra stately flared porcelain wing trim on Oversized basins for distinct silhouette
        m.add_box({0.0f, cap_y + 0.03f, -0.49f}, {half_w + 0.015f, 0.025f, 0.11f}, porc);
    }
    // Top cap & chrome flushometer valve
    m.add_box({0.0f, cap_y, -0.48f}, {half_w, 0.04f, 0.10f}, porc);
    const float pipe_h = std::fmax(0.24f, 1.52f - cap_y);
    m.add_cylinder_y({0.0f, cap_y + 0.03f, -0.50f}, 0.024f * valve_scale, 0.024f * valve_scale, pipe_h, 8, chrome);
    m.add_box({0.0f, 1.48f, -0.50f}, {0.06f * valve_scale, 0.07f * valve_scale, 0.06f * valve_scale}, chrome);

    // Standing water pit disk (rim wall + filled calm aqua top surface)
    m.add_cylinder_y({0.0f, water_y, water_z}, water_r, water_r, 0.012f, 16, water);
    {
        const Vec4 water_top{0.56f, 0.84f, 0.94f, 0.94f};
        const uint32_t center_idx = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({{0.0f, water_y + 0.012f, water_z}, {0.0f, 1.0f, 0.0f}, water_top, {}});
        constexpr int kWaterSegs = 16;
        for (int i = 0; i <= kWaterSegs; ++i) {
            const float a = (static_cast<float>(i) / static_cast<float>(kWaterSegs)) * kTwoPi;
            m.vertices.push_back({{std::cos(a) * water_r, water_y + 0.012f, water_z + std::sin(a) * water_r},
                                  {0.0f, 1.0f, 0.0f}, water_top, {}});
        }
        for (int i = 0; i < kWaterSegs; ++i) {
            m.indices.push_back(center_idx);
            m.indices.push_back(center_idx + static_cast<uint32_t>(i + 1));
            m.indices.push_back(center_idx + static_cast<uint32_t>(i + 2));
        }
    }
    return m;
}

// Standalone Privacy Divider Panel (drawn between individual wall units or separating a Trough from wall units!)
[[nodiscard]] inline MeshData build_privacy_divider_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 panel{
        lerp_f(th.tile_primary_rgb.x, 0.84f, 0.55f),
        lerp_f(th.tile_primary_rgb.y, 0.86f, 0.55f),
        lerp_f(th.tile_primary_rgb.z, 0.85f, 0.55f),
        1.0f
    };
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    m.add_box({0.0f, 1.08f, -0.32f}, {0.024f, 0.58f, 0.28f}, panel);
    m.add_box({0.0f, 1.48f, -0.58f}, {0.036f, 0.04f, 0.03f}, chrome);
    m.add_box({0.0f, 0.68f, -0.58f}, {0.036f, 0.04f, 0.03f}, chrome);
    return m;
}

// Broken / Tilted Privacy Divider Panel (upper bracket ripped off, chipped front corner, yellow duct-tape patch!)
[[nodiscard]] inline MeshData build_broken_divider_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 panel{
        lerp_f(th.tile_primary_rgb.x, 0.76f, 0.55f),
        lerp_f(th.tile_primary_rgb.y, 0.78f, 0.55f),
        lerp_f(th.tile_primary_rgb.z, 0.76f, 0.55f),
        1.0f
    };
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 tape{0.94f, 0.78f, 0.16f, 1.0f};
    const Vec4 crack{0.22f, 0.24f, 0.24f, 1.0f};
    // Lower half intact + upper half chipped back
    m.add_box({0.0f, 0.86f, -0.32f}, {0.024f, 0.34f, 0.28f}, panel);
    m.add_box({0.0f, 1.38f, -0.38f}, {0.024f, 0.20f, 0.22f}, panel);
    // Dark jagged crack seam + desperate yellow maintenance tape across the break!
    m.add_box({0.0f, 1.19f, -0.34f}, {0.028f, 0.014f, 0.24f}, crack);
    m.add_box({0.0f, 1.16f, -0.24f}, {0.030f, 0.034f, 0.08f}, tape);
    // Only the lower bracket still clings on; top bolt hangs loose!
    m.add_box({0.0f, 0.68f, -0.58f}, {0.036f, 0.04f, 0.03f}, chrome);
    m.add_box({0.0f, 1.46f, -0.54f}, {0.020f, 0.05f, 0.02f}, chrome);
    return m;
}

// Seamless Bridge Connector between adjacent VintageTrough bays (creates a continuous communal trough!)
[[nodiscard]] inline MeshData build_trough_bridge_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 ceramic{th.porcelain_rgb.x * 0.92f, th.porcelain_rgb.y * 0.91f, th.porcelain_rgb.z * 0.84f, 1.0f};
    const Vec4 inner{th.porcelain_rgb.x * 0.78f, th.porcelain_rgb.y * 0.81f, th.porcelain_rgb.z * 0.76f, 1.0f};
    const Vec4 trim{th.tile_secondary_rgb.x * 0.86f, th.tile_secondary_rgb.y * 0.88f, th.tile_secondary_rgb.z * 0.82f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.34f, 0.68f, 0.78f, 0.94f};

    // Spans the 0.31m gap between two adjacent VintageTrough slots spaced 1.05m apart (half_w = 0.175m overlaps cleanly)
    m.add_box({0.0f, 0.78f, -0.55f}, {0.175f, 0.40f, 0.04f}, inner);
    m.add_box({0.0f, 1.18f, -0.50f}, {0.175f, 0.035f, 0.08f}, trim);
    m.add_box({0.0f, 1.28f, -0.50f}, {0.185f, 0.018f, 0.018f}, chrome);
    m.add_box({0.0f, 0.35f, -0.36f}, {0.175f, 0.065f, 0.21f}, inner);
    m.add_box({0.0f, 0.452f, -0.17f}, {0.175f, 0.072f, 0.028f}, ceramic);
    m.add_box({0.0f, 0.422f, -0.35f}, {0.185f, 0.012f, 0.13f}, water);
    m.add_box({0.0f, 0.436f, -0.35f}, {0.185f, 0.005f, 0.032f}, chrome);
    return m;
}

// Vintage Communal School Trough Urinal Mesh (matches make_styled_urinal_sdf style=1)
[[nodiscard]] inline MeshData build_urinal_trough_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 ceramic{th.porcelain_rgb.x * 0.92f, th.porcelain_rgb.y * 0.91f, th.porcelain_rgb.z * 0.84f, 1.0f};
    const Vec4 inner{th.porcelain_rgb.x * 0.78f, th.porcelain_rgb.y * 0.81f, th.porcelain_rgb.z * 0.76f, 1.0f};
    const Vec4 trim{th.tile_secondary_rgb.x * 0.86f, th.tile_secondary_rgb.y * 0.88f, th.tile_secondary_rgb.z * 0.82f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.34f, 0.68f, 0.78f, 0.94f};

    // Wide retro tiled-porcelain trough back slab (half_w = 0.38m)
    m.add_box({0.0f, 0.78f, -0.55f}, {0.38f, 0.40f, 0.04f}, inner);
    // Top cap trim & vintage sparge header pipe with dual water trickle nozzles
    m.add_box({0.0f, 1.18f, -0.50f}, {0.39f, 0.035f, 0.08f}, trim);
    m.add_box({0.0f, 1.28f, -0.50f}, {0.36f, 0.018f, 0.018f}, chrome);
    m.add_cylinder_y({-0.20f, 1.20f, -0.50f}, 0.014f, 0.014f, 0.08f, 8, chrome);
    m.add_cylinder_y({ 0.20f, 1.20f, -0.50f}, 0.014f, 0.014f, 0.08f, 8, chrome);
    m.add_cylinder_y({ 0.00f, 1.28f, -0.50f}, 0.020f, 0.020f, 0.56f, 8, chrome);
    // Deep communal floor-level trough basin + front kick curb (open ends bridged cleanly across multi-slot trough spans!)
    m.add_box({0.0f, 0.35f, -0.36f}, {0.38f, 0.065f, 0.21f}, inner);
    m.add_box({0.0f, 0.452f, -0.17f}, {0.38f, 0.072f, 0.028f}, ceramic);
    // Wide shallow drain channel water + stainless center grate
    m.add_box({0.0f, 0.422f, -0.35f}, {0.34f, 0.012f, 0.13f}, water);
    m.add_box({0.0f, 0.436f, -0.35f}, {0.28f, 0.005f, 0.032f}, chrome);
    return m;
}

// Outer Endcap Cheek for VintageTrough (drawn only on the leftmost & rightmost ends of a contiguous trough span!)
[[nodiscard]] inline MeshData build_trough_endcap_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 ceramic{th.porcelain_rgb.x * 0.92f, th.porcelain_rgb.y * 0.91f, th.porcelain_rgb.z * 0.84f, 1.0f};
    m.add_box({0.0f, 0.64f, -0.36f}, {0.032f, 0.30f, 0.21f}, ceramic);
    return m;
}

// Brushed Stainless Steel Urinal Mesh (matches StandardPorcelain SDF with industrial metallic finish)
[[nodiscard]] inline MeshData build_urinal_steel_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 steel_outer{0.72f, 0.78f, 0.84f, 1.0f};
    const Vec4 steel_inner{0.54f, 0.62f, 0.70f, 1.0f};
    const Vec4 steel_rim{0.84f, 0.89f, 0.94f, 1.0f};
    const Vec4 chrome{th.pipe_chrome_rgb, 1.0f};
    const Vec4 water{0.36f, 0.72f, 0.86f, 0.94f};

    m.add_box({0.0f, 0.82f, -0.55f}, {0.22f, 0.36f, 0.04f}, steel_inner);
    m.add_box({-0.20f, 0.77f, -0.36f}, {0.032f, 0.32f, 0.19f}, steel_outer);
    m.add_box({ 0.20f, 0.77f, -0.36f}, {0.032f, 0.32f, 0.19f}, steel_outer);
    m.add_box({0.0f, 0.42f, -0.36f}, {0.22f, 0.06f, 0.21f}, steel_inner);
    m.add_box({0.0f, 0.515f, -0.17f}, {0.22f, 0.068f, 0.025f}, steel_rim);
    m.add_box({0.0f, 1.15f, -0.48f}, {0.22f, 0.04f, 0.10f}, steel_rim);
    // Angular industrial sensor flush box
    m.add_cylinder_y({0.0f, 1.18f, -0.50f}, 0.024f, 0.024f, 0.36f, 8, chrome);
    m.add_box({0.0f, 1.50f, -0.51f}, {0.08f, 0.08f, 0.05f}, steel_outer);
    m.add_box({0.0f, 1.50f, -0.458f}, {0.032f, 0.018f, 0.008f}, {0.10f, 0.12f, 0.16f, 1.0f});
    // Drain strainer & aqua water pit
    m.add_cylinder_y({0.0f, 0.482f, -0.35f}, 0.115f, 0.115f, 0.012f, 16, water);
    m.add_cylinder_y({0.0f, 0.495f, -0.35f}, 0.046f, 0.046f, 0.005f, 12, steel_rim);
    return m;
}

// Vertical Chrome Pipe Riser (connects High/Low mounted urinals cleanly to y=1.85m supply header)
[[nodiscard]] inline MeshData build_pipe_riser_mesh(const RestroomTheme& th) {
    MeshData m;
    m.add_cylinder_y({0.0f, 0.0f, 0.0f}, 0.022f, 0.022f, 1.0f, 8, {th.pipe_chrome_rgb, 1.0f});
    return m;
}

// Out-of-Order Shroud: Dark plastic trash-bag wrap + crisp tilted yellow/black caution tape X + warning placard
[[nodiscard]] inline MeshData build_out_of_order_mesh(const RestroomTheme& th) {
    MeshData m;
    const Vec4 bag{0.17f, 0.19f, 0.22f, 0.96f};
    const Vec4 bag_fold{0.23f, 0.26f, 0.30f, 0.96f};
    const Vec4 yel{th.caution_sign_rgb, 1.0f};
    const Vec4 blk{0.10f, 0.10f, 0.12f, 1.0f};
    const Vec4 red{0.92f, 0.20f, 0.16f, 1.0f};

    // Bagged shroud covering the bowl cavity (front face strictly at z <= -0.135m)
    m.add_box({0.0f, 0.76f, -0.32f}, {0.235f, 0.34f, 0.175f}, bag);
    m.add_box({0.0f, 0.52f, -0.27f}, {0.215f, 0.12f, 0.132f}, bag_fold);

    // Crisp continuous tilted yellow/black diagonal caution tape ribbons (X pattern cleanly in front of bag!)
    auto add_tape_ribbon = [&](Vec3 p0, Vec3 p1, float half_w) {
        const Vec3 d = p1 - p0;
        const Vec3 fwd = normalize_safe(d, {1.0f, 0.0f, 0.0f});
        const Vec3 perp{-fwd.y * half_w, fwd.x * half_w, 0.0f};
        constexpr int kStripes = 9;
        for (int i = 0; i < kStripes; ++i) {
            const float t0 = static_cast<float>(i) / static_cast<float>(kStripes);
            const float t1 = static_cast<float>(i + 1) / static_cast<float>(kStripes);
            const Vec3 a0 = lerp_v3(p0, p1, t0);
            const Vec3 a1 = lerp_v3(p0, p1, t1);
            const Vec4 col = (i % 2 == 0) ? yel : blk;
            m.add_quad(a0 - perp, a1 - perp, a1 + perp, a0 + perp, col);
        }
    };
    add_tape_ribbon({-0.235f, 0.45f, -0.124f}, { 0.235f, 1.08f, -0.124f}, 0.030f);
    add_tape_ribbon({ 0.235f, 0.45f, -0.116f}, {-0.235f, 1.08f, -0.116f}, 0.030f);

    // Crisp "OUT OF ORDER" warning placard pinned cleanly on top of the X tape center
    m.add_box({0.0f, 0.79f, -0.104f}, {0.155f, 0.095f, 0.008f}, yel);
    m.add_box({0.0f, 0.79f, -0.096f}, {0.135f, 0.075f, 0.006f}, blk);
    for (int i = -2; i <= 2; ++i) {
        const float d = static_cast<float>(i) * 0.022f;
        m.add_box({ d, 0.79f + d * 0.8f, -0.089f}, {0.014f, 0.014f, 0.005f}, red);
        m.add_box({-d, 0.79f + d * 0.8f, -0.089f}, {0.014f, 0.014f, 0.005f}, red);
    }
    return m;
}

// Unmistakably Brimming Full-Basin Murky Amber-Yellow Clogged Water Slab (unit [-1,1] X/Z scaled per urinal style/size!)
[[nodiscard]] inline MeshData build_clogged_water_mesh() {
    MeshData m;
    const Vec4 amber_top{0.94f, 0.76f, 0.14f, 0.96f};
    const Vec4 amber_deep{0.78f, 0.58f, 0.08f, 0.96f};
    const Vec4 foam{0.99f, 0.97f, 0.80f, 0.95f};
    // Full-basin depth volume + bright murky amber-yellow top surface
    m.add_box({0.0f, -0.022f, 0.0f}, {0.98f, 0.022f, 0.96f}, amber_deep);
    m.add_quad({-0.98f, 0.001f,  0.96f}, { 0.98f, 0.001f,  0.96f},
               { 0.98f, 0.001f, -0.96f}, {-0.98f, 0.001f, -0.96f}, amber_top);
    // Frothy pale cream-yellow foam bubbles clustered along rim edges & surface
    m.add_box({-0.56f, 0.006f,  0.48f}, {0.18f, 0.006f, 0.16f}, foam);
    m.add_box({ 0.52f, 0.006f,  0.54f}, {0.16f, 0.006f, 0.14f}, foam);
    m.add_box({ 0.18f, 0.006f, -0.46f}, {0.22f, 0.006f, 0.16f}, foam);
    m.add_box({-0.36f, 0.006f, -0.52f}, {0.14f, 0.006f, 0.14f}, foam);
    m.add_box({ 0.05f, 0.006f,  0.12f}, {0.12f, 0.006f, 0.10f}, foam);
    return m;
}

// Murky Amber-Yellow Rising Clogged Water Slab for VintageTrough (fills communal trough wall-to-wall!)
[[nodiscard]] inline MeshData build_clogged_trough_water_mesh() {
    MeshData m;
    const Vec4 amber_top{0.94f, 0.76f, 0.14f, 0.96f};
    const Vec4 amber_deep{0.78f, 0.58f, 0.08f, 0.96f};
    const Vec4 foam{0.99f, 0.97f, 0.80f, 0.95f};
    m.add_box({0.0f, -0.022f, 0.0f}, {0.375f, 0.022f, 0.162f}, amber_deep);
    m.add_quad({-0.375f, 0.001f,  0.162f}, { 0.375f, 0.001f,  0.162f},
               { 0.375f, 0.001f, -0.162f}, {-0.375f, 0.001f, -0.162f}, amber_top);
    m.add_box({-0.21f, 0.005f,  0.075f}, {0.048f, 0.005f, 0.028f}, foam);
    m.add_box({ 0.18f, 0.005f, -0.055f}, {0.042f, 0.005f, 0.024f}, foam);
    m.add_box({-0.02f, 0.005f,  0.088f}, {0.036f, 0.005f, 0.022f}, foam);
    m.add_box({ 0.25f, 0.005f,  0.068f}, {0.032f, 0.005f, 0.020f}, foam);
    return m;
}

// Low-Poly Female Hallway Passerby Silhouette (OpenDoorPassersby event)
[[nodiscard]] inline MeshData build_passerby_woman_mesh() {
    MeshData m;
    const Vec4 dress{0.86f, 0.38f, 0.52f, 1.0f};
    const Vec4 blazer{0.94f, 0.86f, 0.82f, 1.0f};
    const Vec4 hair{0.20f, 0.14f, 0.12f, 1.0f};
    const Vec4 skin{0.94f, 0.82f, 0.72f, 1.0f};
    const Vec4 bag{0.54f, 0.28f, 0.18f, 1.0f};
    // Legs / skirt / blouse / head / bob hair / handbag
    m.add_box({-0.06f, 0.28f, 0.0f}, {0.042f, 0.28f, 0.045f}, skin);
    m.add_box({ 0.06f, 0.28f, 0.0f}, {0.042f, 0.28f, 0.045f}, skin);
    m.add_box({ 0.00f, 0.78f, 0.0f}, {0.16f, 0.28f, 0.11f}, dress);
    m.add_box({ 0.00f, 1.22f, 0.0f}, {0.18f, 0.24f, 0.11f}, blazer);
    m.add_box({ 0.00f, 1.58f, 0.0f}, {0.10f, 0.12f, 0.10f}, skin);
    m.add_box({ 0.00f, 1.64f, -0.02f}, {0.115f, 0.11f, 0.115f}, hair);
    m.add_box({ 0.00f, 1.49f, -0.09f}, {0.065f, 0.12f, 0.05f}, hair); // Ponytail
    m.add_box({ 0.22f, 0.92f, 0.04f}, {0.045f, 0.12f, 0.09f}, bag);   // Shoulder handbag
    return m;
}

// Unfazed Cleaning Auntie with Apron, Bun & Long Mop (MoppingAuntie event)
[[nodiscard]] inline MeshData build_mopping_auntie_mesh() {
    MeshData m;
    const Vec4 pants{0.20f, 0.24f, 0.28f, 1.0f};
    const Vec4 smock{0.18f, 0.56f, 0.64f, 1.0f};
    const Vec4 apron{0.92f, 0.94f, 0.92f, 1.0f};
    const Vec4 skin{0.92f, 0.80f, 0.70f, 1.0f};
    const Vec4 hair{0.18f, 0.17f, 0.18f, 1.0f};
    const Vec4 wood{0.72f, 0.54f, 0.30f, 1.0f};
    const Vec4 mop_head{0.88f, 0.90f, 0.84f, 1.0f};
    // Body
    m.add_box({0.0f, 0.42f, 0.0f}, {0.14f, 0.42f, 0.10f}, pants);
    m.add_box({0.0f, 1.08f, 0.0f}, {0.20f, 0.30f, 0.13f}, smock);
    m.add_box({0.0f, 0.96f, 0.132f}, {0.15f, 0.26f, 0.015f}, apron);
    m.add_box({0.0f, 1.52f, 0.0f}, {0.105f, 0.12f, 0.105f}, skin);
    // Unfazed deadpan eyes & flat brows on +Z face so she visibly stares at the player when talking!
    m.add_box({-0.036f, 1.535f, 0.107f}, {0.015f, 0.012f, 0.005f}, hair);
    m.add_box({ 0.036f, 1.535f, 0.107f}, {0.015f, 0.012f, 0.005f}, hair);
    m.add_box({-0.036f, 1.562f, 0.107f}, {0.022f, 0.006f, 0.005f}, hair);
    m.add_box({ 0.036f, 1.562f, 0.107f}, {0.022f, 0.006f, 0.005f}, hair);
    m.add_box({ 0.000f, 1.482f, 0.107f}, {0.026f, 0.006f, 0.005f}, {0.58f, 0.36f, 0.34f, 1.0f});
    m.add_box({0.0f, 1.61f, -0.02f}, {0.11f, 0.07f, 0.11f}, hair);
    m.add_box({0.0f, 1.66f, -0.12f}, {0.055f, 0.055f, 0.055f}, hair); // Hair bun
    // Long wooden mop handle + fluffy mop head held casually in front!
    m.add_cylinder_y({0.18f, 0.05f, 0.28f}, 0.016f, 0.016f, 1.38f, 8, wood);
    m.add_box({0.18f, 0.05f, 0.28f}, {0.16f, 0.05f, 0.09f}, mop_head);
    return m;
}

// Bright Yellow Commercial Mop Bucket with Wringer
[[nodiscard]] inline MeshData build_mop_bucket_mesh() {
    MeshData m;
    const Vec4 yel{0.98f, 0.80f, 0.10f, 1.0f};
    const Vec4 dark{0.18f, 0.20f, 0.22f, 1.0f};
    const Vec4 suds{0.76f, 0.90f, 0.94f, 0.92f};
    m.add_box({0.0f, 0.22f, 0.0f}, {0.19f, 0.20f, 0.16f}, yel);
    m.add_box({0.0f, 0.42f, -0.08f}, {0.16f, 0.11f, 0.08f}, yel); // Wringer press
    m.add_box({0.0f, 0.40f,  0.04f}, {0.16f, 0.012f, 0.10f}, suds);
    m.add_box({-0.14f, 0.03f, -0.12f}, {0.03f, 0.03f, 0.03f}, dark);
    m.add_box({ 0.14f, 0.03f, -0.12f}, {0.03f, 0.03f, 0.03f}, dark);
    m.add_box({-0.14f, 0.03f,  0.12f}, {0.03f, 0.03f, 0.03f}, dark);
    m.add_box({ 0.14f, 0.03f,  0.12f}, {0.03f, 0.03f, 0.03f}, dark);
    return m;
}

// Hand-Holding Low-Poly Wedding Couple (used for both restroom hand-holding exit & Wedding Chapel altar!)
[[nodiscard]] inline MeshData build_wedding_couple_mesh() {
    MeshData m;
    const Vec4 suit_a{0.16f, 0.18f, 0.22f, 1.0f};
    const Vec4 suit_b{0.94f, 0.92f, 0.88f, 1.0f};
    const Vec4 shirt{0.98f, 0.98f, 0.98f, 1.0f};
    const Vec4 rose{0.95f, 0.28f, 0.44f, 1.0f};
    const Vec4 skin_a{0.92f, 0.80f, 0.70f, 1.0f};
    const Vec4 skin_b{0.88f, 0.76f, 0.66f, 1.0f};
    // Partner A (left, -0.28): dark tuxedo + red bow tie
    m.add_box({-0.28f, 0.44f, 0.0f}, {0.12f, 0.44f, 0.09f}, suit_a);
    m.add_box({-0.28f, 1.12f, 0.0f}, {0.18f, 0.30f, 0.12f}, suit_a);
    m.add_box({-0.28f, 1.24f, 0.122f}, {0.06f, 0.12f, 0.01f}, shirt);
    m.add_box({-0.28f, 1.34f, 0.130f}, {0.045f, 0.022f, 0.01f}, rose);
    m.add_box({-0.28f, 1.58f, 0.0f}, {0.105f, 0.12f, 0.105f}, skin_a);
    // Partner B (right, +0.28): ivory suit + rose boutonniere
    m.add_box({ 0.28f, 0.44f, 0.0f}, {0.12f, 0.44f, 0.09f}, suit_b);
    m.add_box({ 0.28f, 1.12f, 0.0f}, {0.18f, 0.30f, 0.12f}, suit_b);
    m.add_box({ 0.20f, 1.26f, 0.125f}, {0.028f, 0.028f, 0.015f}, rose);
    m.add_box({ 0.28f, 1.58f, 0.0f}, {0.105f, 0.12f, 0.105f}, skin_b);
    // Joined inward arms & holding hands right at X=0!
    m.add_box({-0.11f, 0.96f, 0.05f}, {0.11f, 0.045f, 0.045f}, suit_a);
    m.add_box({ 0.11f, 0.96f, 0.05f}, {0.11f, 0.045f, 0.045f}, suit_b);
    m.add_box({ 0.00f, 0.96f, 0.06f}, {0.055f, 0.048f, 0.052f}, skin_a); // Clasped hands!
    return m;
}

// Charming Sunlit Low-Poly Wedding Chapel (red velvet aisle, wooden pews, stained-glass window, floral arch, pipe organ!)
[[nodiscard]] inline MeshData build_wedding_chapel_mesh() {
    MeshData m;
    const Vec4 wall{0.97f, 0.95f, 0.89f, 1.0f};
    const Vec4 floor_oak{0.68f, 0.52f, 0.36f, 1.0f};
    const Vec4 ceil_c{0.94f, 0.92f, 0.86f, 1.0f};
    const Vec4 beam{0.46f, 0.30f, 0.18f, 1.0f};
    const Vec4 carpet{0.82f, 0.16f, 0.24f, 1.0f};
    const Vec4 gold{0.98f, 0.82f, 0.24f, 1.0f};
    const Vec4 pew{0.56f, 0.36f, 0.20f, 1.0f};
    const Vec4 rose{0.98f, 0.46f, 0.62f, 1.0f};
    const Vec4 leaf{0.26f, 0.68f, 0.34f, 1.0f};

    // Chapel Nave: X in [-4.8, 4.8], Y in [0, 4.8], Z in [-6.2, 4.0]
    m.add_quad({-4.8f, 0.0f, 4.0f}, {4.8f, 0.0f, 4.0f}, {4.8f, 0.0f, -6.2f}, {-4.8f, 0.0f, -6.2f}, floor_oak, 1.2f);
    m.add_quad({-4.8f, 4.8f, -6.2f}, {4.8f, 4.8f, -6.2f}, {4.8f, 4.8f, 4.0f}, {-4.8f, 4.8f, 4.0f}, ceil_c, 0.4f);
    m.add_quad({-4.8f, 0.0f, -6.2f}, {4.8f, 0.0f, -6.2f}, {4.8f, 4.8f, -6.2f}, {-4.8f, 4.8f, -6.2f}, wall, 0.8f);
    m.add_quad({-4.8f, 0.0f, 4.0f}, {-4.8f, 0.0f, -6.2f}, {-4.8f, 4.8f, -6.2f}, {-4.8f, 4.8f, 4.0f}, wall, 0.8f);
    m.add_quad({ 4.8f, 0.0f, -6.2f}, {4.8f, 0.0f, 4.0f}, {4.8f, 4.8f, 4.0f}, {4.8f, 4.8f, -6.2f}, wall, 0.8f);

    // Overhead wooden chapel rafters
    for (int i = 0; i < 4; ++i) {
        m.add_box({0.0f, 4.65f, -4.6f + static_cast<float>(i) * 2.2f}, {4.8f, 0.14f, 0.14f}, beam);
    }

    // Crimson red velvet center aisle carpet with golden side borders + altar dais
    m.add_box({0.0f, 0.01f, -0.4f}, {0.92f, 0.01f, 4.6f}, gold);
    m.add_box({0.0f, 0.016f, -0.4f}, {0.82f, 0.012f, 4.6f}, carpet);
    m.add_box({0.0f, 0.12f, -4.6f}, {3.2f, 0.12f, 1.3f}, {0.90f, 0.86f, 0.78f, 1.0f});

    // Symmetrical wooden church pews (4 rows on left & right)
    for (int i = 0; i < 4; ++i) {
        const float pz = -2.2f + static_cast<float>(i) * 1.25f;
        m.add_box({-2.45f, 0.42f, pz}, {1.25f, 0.08f, 0.26f}, pew);
        m.add_box({-2.45f, 0.76f, pz + 0.22f}, {1.25f, 0.30f, 0.06f}, pew);
        m.add_box({ 2.45f, 0.42f, pz}, {1.25f, 0.08f, 0.26f}, pew);
        m.add_box({ 2.45f, 0.76f, pz + 0.22f}, {1.25f, 0.30f, 0.06f}, pew);
    }

    // Radiant stained-glass rose/gold/sky altar window on back wall (-Z)
    m.add_box({0.0f, 2.95f, -6.12f}, {1.25f, 1.35f, 0.05f}, beam);
    m.add_box({-0.56f, 2.95f, -6.08f}, {0.48f, 1.18f, 0.03f}, {0.46f, 0.84f, 0.98f, 1.0f});
    m.add_box({ 0.56f, 2.95f, -6.08f}, {0.48f, 1.18f, 0.03f}, {0.98f, 0.56f, 0.74f, 1.0f});
    m.add_box({ 0.00f, 3.15f, -6.06f}, {0.42f, 0.42f, 0.03f}, gold);

    // Golden Floral Wedding Arch framing the couple on the altar!
    m.add_cylinder_y({-1.15f, 0.24f, -4.35f}, 0.07f, 0.07f, 2.55f, 10, gold);
    m.add_cylinder_y({ 1.15f, 0.24f, -4.35f}, 0.07f, 0.07f, 2.55f, 10, gold);
    m.add_box({0.0f, 2.78f, -4.35f}, {1.26f, 0.11f, 0.11f}, gold);
    // Rose & leaf floral garlands along arch top
    for (int i = -4; i <= 4; ++i) {
        const float fx = static_cast<float>(i) * 0.28f;
        m.add_box({fx, 2.86f, -4.25f}, {0.12f, 0.10f, 0.10f}, (i % 2 == 0) ? rose : leaf);
    }

    // Wooden Pipe Organ with gleaming golden pipes & tiny organist at left altar!
    m.add_box({-3.15f, 1.05f, -4.55f}, {0.65f, 0.82f, 0.42f}, beam);
    m.add_box({-3.15f, 1.06f, -4.12f}, {0.56f, 0.06f, 0.12f}, {0.98f, 0.98f, 0.95f, 1.0f}); // Keys
    for (int p = -3; p <= 3; ++p) {
        const float ph = 1.45f - std::fabs(static_cast<float>(p)) * 0.18f;
        m.add_cylinder_y({-3.15f + static_cast<float>(p) * 0.16f, 1.85f, -4.60f}, 0.05f, 0.05f, ph, 8, gold);
    }
    // Organist seated at organ bench
    m.add_box({-3.15f, 0.82f, -3.72f}, {0.18f, 0.28f, 0.14f}, {0.16f, 0.16f, 0.20f, 1.0f});
    m.add_box({-3.15f, 1.24f, -3.72f}, {0.10f, 0.11f, 0.10f}, {0.90f, 0.78f, 0.68f, 1.0f});
    return m;
}

// Interactive Dropped Ballpoint Pen (classic retro school blue-and-white clicked pen, aligned along X)
[[nodiscard]] inline MeshData build_ballpoint_pen_mesh() {
    MeshData m;
    const Vec4 barrel{0.96f, 0.96f, 0.94f, 1.0f};
    const Vec4 blue_cap{0.12f, 0.34f, 0.84f, 1.0f};
    const Vec4 brass{0.84f, 0.72f, 0.32f, 1.0f};
    const Vec4 ink_tip{0.12f, 0.14f, 0.22f, 1.0f};

    // Main white barrel (0.11m long)
    m.add_box({ 0.000f, 0.0f, 0.0f}, {0.052f, 0.0085f, 0.0085f}, barrel);
    // Blue end cap + click button + side pocket clip
    m.add_box({-0.062f, 0.0f, 0.0f}, {0.016f, 0.0098f, 0.0098f}, blue_cap);
    m.add_box({-0.042f, 0.011f, 0.0f}, {0.024f, 0.0028f, 0.0038f}, blue_cap);
    // Blue grip collar + brass cone + dark ink nib
    m.add_box({ 0.046f, 0.0f, 0.0f}, {0.012f, 0.0094f, 0.0094f}, blue_cap);
    m.add_box({ 0.064f, 0.0f, 0.0f}, {0.010f, 0.0062f, 0.0062f}, brass);
    m.add_box({ 0.075f, 0.0f, 0.0f}, {0.004f, 0.0030f, 0.0030f}, ink_tip);
    return m;
}

// Cheeky Back-Wall Target Sticker (bright red/white/yellow bullseye decal)
[[nodiscard]] inline MeshData build_urinal_sticker_mesh() {
    MeshData m;
    const Vec4 white{0.98f, 0.98f, 0.96f, 1.0f};
    const Vec4 red{0.92f, 0.18f, 0.16f, 1.0f};
    const Vec4 yel{0.98f, 0.84f, 0.16f, 1.0f};

    m.add_box({0.0f, 0.0f, 0.000f}, {0.044f, 0.044f, 0.003f}, white);
    m.add_box({0.0f, 0.0f, 0.003f}, {0.036f, 0.036f, 0.002f}, red);
    m.add_box({0.0f, 0.0f, 0.005f}, {0.024f, 0.024f, 0.002f}, yel);
    m.add_box({0.0f, 0.0f, 0.007f}, {0.011f, 0.011f, 0.002f}, red);
    return m;
}

// Melting Ice Cubes Cluster (5 glacial cyan-white low-poly cubes nestled in the basin)
[[nodiscard]] inline MeshData build_ice_cubes_mesh() {
    MeshData m;
    const Vec4 ice_a{0.78f, 0.95f, 1.00f, 0.90f};
    const Vec4 ice_b{0.66f, 0.89f, 0.98f, 0.88f};
    m.add_box({-0.036f, 0.018f,  0.020f}, {0.022f, 0.018f, 0.022f}, ice_a);
    m.add_box({ 0.030f, 0.017f,  0.015f}, {0.020f, 0.017f, 0.021f}, ice_b);
    m.add_box({-0.006f, 0.020f, -0.028f}, {0.023f, 0.020f, 0.020f}, ice_a);
    m.add_box({ 0.048f, 0.015f, -0.024f}, {0.018f, 0.015f, 0.018f}, ice_b);
    m.add_box({ 0.002f, 0.044f,  0.002f}, {0.019f, 0.017f, 0.019f}, ice_a);
    return m;
}

// Deodorizer Urinal Cake (bright mint-cyan puck resting on an anti-splash mesh screen)
[[nodiscard]] inline MeshData build_urinal_cake_mesh() {
    MeshData m;
    const Vec4 screen{0.16f, 0.44f, 0.42f, 1.0f};
    const Vec4 cake{0.34f, 0.92f, 0.78f, 1.0f};
    m.add_cylinder_y({0.0f, 0.000f, 0.0f}, 0.048f, 0.046f, 0.005f, 12, screen);
    m.add_cylinder_y({0.0f, 0.005f, 0.0f}, 0.030f, 0.028f, 0.016f, 8, cake);
    return m;
}

// Crumpled Stray Floor Tissue Wad (clean low-poly off-white paper folds, strictly decorative)
[[nodiscard]] inline MeshData build_floor_tissue_mesh() {
    MeshData m;
    const Vec4 paper_a{0.96f, 0.95f, 0.92f, 1.0f};
    const Vec4 paper_b{0.89f, 0.88f, 0.84f, 1.0f};
    m.add_box({ 0.000f, 0.016f,  0.000f}, {0.034f, 0.016f, 0.028f}, paper_a);
    m.add_box({ 0.018f, 0.024f,  0.010f}, {0.022f, 0.014f, 0.020f}, paper_b);
    m.add_box({-0.016f, 0.020f, -0.012f}, {0.020f, 0.015f, 0.022f}, paper_a);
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

    // Cartoon Wet-Pants Lobby puddle beneath the player's feet + trailing wet droplet steps!
    void build_lobby_puddle(Vec3 puddle_pos, Vec3 player_pos, Vec4 tint) noexcept {
        vertex_count_ = 0;
        index_count_ = 0;

        auto push_floor_puddle = [&](Vec3 center, float half_sz, float alpha, float lift, float rot) noexcept {
            if (vertex_count_ + 4u > kMaxVertices || index_count_ + 6u > kMaxIndices) return;
            const Vec3 n{0.0f, 1.0f, 0.0f};
            const float cr = std::cos(rot), sr = std::sin(rot);
            const Vec3 t1{cr, 0.0f, sr};
            const Vec3 t2{-sr, 0.0f, cr};
            const Vec3 c{center.x, lift, center.z};
            const Vec4 col{tint.x, tint.y, tint.z, alpha};
            const uint32_t base = static_cast<uint32_t>(vertex_count_);
            vertices_[vertex_count_++] = {c - t1 * half_sz - t2 * half_sz, n, col, {0.0f, 0.0f}};
            vertices_[vertex_count_++] = {c + t1 * half_sz - t2 * half_sz, n, col, {1.0f, 0.0f}};
            vertices_[vertex_count_++] = {c + t1 * half_sz + t2 * half_sz, n, col, {1.0f, 1.0f}};
            vertices_[vertex_count_++] = {c - t1 * half_sz + t2 * half_sz, n, col, {0.0f, 1.0f}};
            indices_[index_count_++] = base + 0u; indices_[index_count_++] = base + 1u; indices_[index_count_++] = base + 2u;
            indices_[index_count_++] = base + 0u; indices_[index_count_++] = base + 2u; indices_[index_count_++] = base + 3u;
        };

        // Prominent main cartoon puddle where the accident happened
        push_floor_puddle(puddle_pos, 0.44f, 0.92f, 0.005f, 0.42f);
        push_floor_puddle({puddle_pos.x + 0.22f, 0.0f, puddle_pos.z - 0.16f}, 0.22f, 0.85f, 0.006f, 1.55f);
        // Live small drip puddle following beneath the player's shoes as they roam to the sink!
        push_floor_puddle(player_pos, 0.26f, 0.78f, 0.007f, 2.30f);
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

// Zero-Alloc Placed Dry & Wet Tissue Builder ("Decorate Everything" Sandbox)
// - Dry tissues: crisp bright-white crinkled 3D folded paper meshes lifted slightly off the surface
// - Wet tissues: flat, gravity-drooped clinging quads drawn via dedicated WetTissue damp-edge shader!
class PlacedTissueBuilder {
public:
    static constexpr std::size_t kMaxTissues = 64u;
    static constexpr std::size_t kDryVertsPerTissue = 12u; // 3 crinkled layered triangles/quads
    static constexpr std::size_t kDryIndsPerTissue = 18u;
    static constexpr std::size_t kMaxDryVertices = kMaxTissues * kDryVertsPerTissue;
    static constexpr std::size_t kMaxDryIndices = kMaxTissues * kDryIndsPerTissue;
    static constexpr std::size_t kMaxWetVertices = kMaxTissues * 4u;
    static constexpr std::size_t kMaxWetIndices = kMaxTissues * 6u;

    void build(
        const std::array<PlacedTissueDecal, kMaxTissues>& tissues,
        const FloorPlanSpec& fp,
        float exit_door_angle = 0.0f,
        std::array<float, 3> stall_door_angles = {0.0f, 0.0f, 0.0f}) noexcept
    {
        dry_vcount_ = 0;
        dry_icount_ = 0;
        wet_vcount_ = 0;
        wet_icount_ = 0;

        for (std::size_t idx = 0; idx < kMaxTissues; ++idx) {
            const auto& t = tissues[idx];
            if (!t.active) continue;

            Vec3 wpos = t.position;
            Vec3 wnorm = t.normal;
            if (t.attached_door == 0) {
                const Pose2D leaf_pose{fp.door_pose.to_world({-0.55f, 0.0f, -0.04f}), fp.door_pose.yaw + exit_door_angle};
                wpos = leaf_pose.to_world(t.position);
                wnorm = leaf_pose.dir_to_world(t.normal);
            } else if (t.attached_door >= 1 && t.attached_door <= 3) {
                const uint8_t s = static_cast<uint8_t>(t.attached_door - 1);
                const Pose2D hinge = fp.stall_door_hinge_pose(s);
                const Pose2D leaf_pose{hinge.pos, hinge.yaw + stall_door_angles[s]};
                wpos = leaf_pose.to_world(t.position);
                wnorm = leaf_pose.dir_to_world(t.normal);
            }

            const Vec3 n = normalize_safe(wnorm, {0.0f, 0.0f, 1.0f});
            // Align local "up" (+b2) with world +Y on vertical surfaces so wet tissues droop downward with gravity!
            Vec3 b1{}, b2{};
            if (std::fabs(n.y) < 0.85f) {
                b1 = normalize_safe(cross({0.0f, 1.0f, 0.0f}, n), {1.0f, 0.0f, 0.0f});
                b2 = normalize_safe(cross(n, b1), {0.0f, 1.0f, 0.0f});
            } else {
                b1 = normalize_safe(cross({0.0f, 0.0f, 1.0f}, n), {1.0f, 0.0f, 0.0f});
                b2 = normalize_safe(cross(n, b1), {0.0f, 0.0f, 1.0f});
            }

            const float rot = t.is_wet ? (t.yaw_twist * 0.28f) : t.yaw_twist;
            const float cr = std::cos(rot), sr = std::sin(rot);
            const Vec3 right = b1 * cr + b2 * sr;
            const Vec3 up    = b2 * cr - b1 * sr;
            const float lift = 0.0045f + static_cast<float>(idx % 16u) * 0.0004f;

            if (!t.is_wet) {
                // Dry Tissue: bright crisp white, slightly lifted & crinkled 3D paper folds!
                const float h = 0.074f * t.scale;
                const Vec3 c = wpos + n * (lift + 0.005f);
                const Vec4 white_a{1.00f, 1.00f, 0.98f, 1.0f};
                const Vec4 white_b{0.89f, 0.90f, 0.86f, 1.0f};

                // Base crinkled square (two opposite corners lifted slightly off the wall)
                const Vec3 p0 = c - right * h - up * h + n * 0.008f;
                const Vec3 p1 = c + right * h - up * h + n * 0.002f;
                const Vec3 p2 = c + right * h + up * h + n * 0.015f;
                const Vec3 p3 = c - right * h + up * h + n * 0.003f;
                const Vec3 n_a = normalize_safe(n + right * 0.14f + up * 0.10f, n);
                const uint32_t b = static_cast<uint32_t>(dry_vcount_);
                dry_verts_[dry_vcount_++] = {p0, n_a, white_a, {0.0f, 0.0f}};
                dry_verts_[dry_vcount_++] = {p1, n_a, white_a, {0.0f, 0.0f}};
                dry_verts_[dry_vcount_++] = {p2, n_a, white_a, {0.0f, 0.0f}};
                dry_verts_[dry_vcount_++] = {p3, n_a, white_a, {0.0f, 0.0f}};
                dry_inds_[dry_icount_++] = b + 0; dry_inds_[dry_icount_++] = b + 1; dry_inds_[dry_icount_++] = b + 2;
                dry_inds_[dry_icount_++] = b + 0; dry_inds_[dry_icount_++] = b + 2; dry_inds_[dry_icount_++] = b + 3;

                // Crisp lifted corner-flap triangle proud of the wall (casts visible cel-shaded fold contrast!)
                const Vec3 f0 = c - right * (h * 0.65f) + up * (h * 0.72f) + n * 0.007f;
                const Vec3 f1 = c + right * (h * 0.78f) + up * (h * 0.65f) + n * 0.014f;
                const Vec3 f2 = c + right * (h * 0.20f) - up * (h * 0.18f) + n * 0.026f;
                const Vec3 n_b = normalize_safe(n - up * 0.35f + right * 0.18f, n);
                const uint32_t b2i = static_cast<uint32_t>(dry_vcount_);
                dry_verts_[dry_vcount_++] = {f0, n_b, white_b, {0.0f, 0.0f}};
                dry_verts_[dry_vcount_++] = {f1, n_b, white_b, {0.0f, 0.0f}};
                dry_verts_[dry_vcount_++] = {f2, n_b, white_b, {0.0f, 0.0f}};
                dry_inds_[dry_icount_++] = b2i + 0; dry_inds_[dry_icount_++] = b2i + 1; dry_inds_[dry_icount_++] = b2i + 2;
            } else {
                // Wet Tissue: clings flat against the wall with elongated vertical soggy droop & damp-edge shader!
                const float hw = 0.072f * t.scale;
                const float hh = 0.088f * t.scale;
                const Vec3 c = wpos + n * lift;
                const Vec4 col{1.0f, 1.0f, 1.0f, 0.94f};
                const uint32_t b = static_cast<uint32_t>(wet_vcount_);
                wet_verts_[wet_vcount_++] = {c - right * hw - up * hh, n, col, {0.0f, 0.0f}};
                wet_verts_[wet_vcount_++] = {c + right * hw - up * hh, n, col, {1.0f, 0.0f}};
                wet_verts_[wet_vcount_++] = {c + right * hw + up * hh, n, col, {1.0f, 1.0f}};
                wet_verts_[wet_vcount_++] = {c - right * hw + up * hh, n, col, {0.0f, 1.0f}};
                wet_inds_[wet_icount_++] = b + 0; wet_inds_[wet_icount_++] = b + 1; wet_inds_[wet_icount_++] = b + 2;
                wet_inds_[wet_icount_++] = b + 0; wet_inds_[wet_icount_++] = b + 2; wet_inds_[wet_icount_++] = b + 3;
            }
        }
    }

    [[nodiscard]] std::span<const rhi::Vertex3D> dry_vertices() const noexcept { return {dry_verts_.data(), dry_vcount_}; }
    [[nodiscard]] std::span<const uint32_t> dry_indices() const noexcept { return {dry_inds_.data(), dry_icount_}; }
    [[nodiscard]] std::span<const rhi::Vertex3D> wet_vertices() const noexcept { return {wet_verts_.data(), wet_vcount_}; }
    [[nodiscard]] std::span<const uint32_t> wet_indices() const noexcept { return {wet_inds_.data(), wet_icount_}; }

private:
    std::array<rhi::Vertex3D, kMaxDryVertices> dry_verts_{};
    std::array<uint32_t, kMaxDryIndices> dry_inds_{};
    std::size_t dry_vcount_{0};
    std::size_t dry_icount_{0};

    std::array<rhi::Vertex3D, kMaxWetVertices> wet_verts_{};
    std::array<uint32_t, kMaxWetIndices> wet_inds_{};
    std::size_t wet_vcount_{0};
    std::size_t wet_icount_{0};
};

// =============================================================================
// Full 88-Key Restroom Upright Piano, Concert Grand Piano & Dynamic Keybed
// =============================================================================

// Compact Wall-Hugging Upright Piano (glossy mahogany/ebony cabinet, sheet music desk, 3 brass pedals & bench)
[[nodiscard]] inline MeshData build_piano_upright_mesh(const PianoPlacement& pl) {
    MeshData m;
    const Vec4 wood_main{0.20f, 0.13f, 0.10f, 1.0f};
    const Vec4 wood_dark{0.13f, 0.08f, 0.07f, 1.0f};
    const Vec4 wood_trim{0.30f, 0.19f, 0.14f, 1.0f};
    const Vec4 brass{0.92f, 0.78f, 0.30f, 1.0f};
    const Vec4 felt_red{0.68f, 0.12f, 0.16f, 1.0f};
    const Vec4 paper{0.97f, 0.96f, 0.92f, 1.0f};
    const Vec4 ink{0.18f, 0.20f, 0.22f, 1.0f};

    const float cx = pl.keybed_center.x;
    const float kz = pl.keybed_center.z;
    const float ky = pl.keybed_center.y;

    // Lower cabinet body (behind keybed, from Z = kz + 0.15 to pl.body_max.z)
    m.add_box({cx, 0.37f, kz + 0.36f}, {0.74f, 0.37f, 0.21f}, wood_main);
    // Upper tall soundboard cabinet rising above fallboard (Y = 0.78..1.23)
    m.add_box({cx, 1.01f, kz + 0.39f}, {0.74f, 0.23f, 0.18f}, wood_main);
    // Top crown molding lid
    m.add_box({cx, 1.24f, kz + 0.38f}, {0.76f, 0.022f, 0.20f}, wood_trim);
    // Keybed shelf + left/right cheeks tightly framing the 1.248m 88-key span (keybed X in [cx-0.624, cx+0.624])
    m.add_box({cx, ky - 0.032f, kz + 0.09f}, {0.74f, 0.032f, 0.13f}, wood_dark);
    m.add_box({cx - 0.685f, ky + 0.014f, kz + 0.08f}, {0.056f, 0.044f, 0.12f}, wood_trim);
    m.add_box({cx + 0.685f, ky + 0.014f, kz + 0.08f}, {0.056f, 0.044f, 0.12f}, wood_trim);
    // Iconic crimson felt keybed strip right behind the 88 keys
    m.add_box({cx, ky + 0.022f, kz + 0.156f}, {0.626f, 0.010f, 0.008f}, felt_red);
    // Front slender support legs under keybed cheeks
    m.add_box({cx - 0.67f, 0.35f, kz + 0.04f}, {0.035f, 0.35f, 0.035f}, wood_dark);
    m.add_box({cx + 0.67f, 0.35f, kz + 0.04f}, {0.035f, 0.35f, 0.035f}, wood_dark);
    // Open sheet music stand + two crisp score pages with staff bars!
    m.add_box({cx, 0.92f, kz + 0.195f}, {0.34f, 0.014f, 0.035f}, wood_trim);
    m.add_box({cx - 0.11f, 1.03f, kz + 0.202f}, {0.095f, 0.11f, 0.006f}, paper);
    m.add_box({cx + 0.11f, 1.03f, kz + 0.202f}, {0.095f, 0.11f, 0.006f}, paper);
    for (int r = 0; r < 4; ++r) {
        const float sy = 0.965f + static_cast<float>(r) * 0.042f;
        m.add_box({cx - 0.11f, sy, kz + 0.195f}, {0.072f, 0.004f, 0.003f}, ink);
        m.add_box({cx + 0.11f, sy, kz + 0.195f}, {0.072f, 0.004f, 0.003f}, ink);
    }
    // 3 gleaming brass pedals at floor base
    for (int p = -1; p <= 1; ++p) {
        m.add_box({cx + static_cast<float>(p) * 0.085f, 0.065f, kz + 0.12f}, {0.016f, 0.012f, 0.055f}, brass);
    }
    // Matching cushioned piano bench right in front of the keyboard
    const Vec3 bc = (pl.bench_min + pl.bench_max) * 0.5f;
    const Vec3 bh = (pl.bench_max - pl.bench_min) * 0.5f;
    m.add_box({bc.x, pl.bench_max.y - 0.035f, bc.z}, {bh.x, 0.035f, bh.z}, {0.24f, 0.14f, 0.13f, 1.0f});
    m.add_box({bc.x, pl.bench_max.y - 0.085f, bc.z}, {bh.x - 0.02f, 0.025f, bh.z - 0.02f}, wood_main);
    m.add_box({pl.bench_min.x + 0.045f, 0.21f, pl.bench_min.z + 0.04f}, {0.024f, 0.21f, 0.024f}, wood_dark);
    m.add_box({pl.bench_max.x - 0.045f, 0.21f, pl.bench_min.z + 0.04f}, {0.024f, 0.21f, 0.024f}, wood_dark);
    m.add_box({pl.bench_min.x + 0.045f, 0.21f, pl.bench_max.z - 0.04f}, {0.024f, 0.21f, 0.024f}, wood_dark);
    m.add_box({pl.bench_max.x - 0.045f, 0.21f, pl.bench_max.z - 0.04f}, {0.024f, 0.21f, 0.024f}, wood_dark);
    return m;
}

// Absurdly Dignified Concert Grand Piano (glossy ebony S-curve tail, golden cast-iron harp & strings, propped lid on brass stick, 3 legs, pedal lyre & tufted bench!)
[[nodiscard]] inline MeshData build_piano_grand_mesh(const PianoPlacement& pl) {
    MeshData m;
    const Vec4 ebony{0.10f, 0.11f, 0.13f, 1.0f};
    const Vec4 ebony_hi{0.17f, 0.19f, 0.22f, 1.0f};
    const Vec4 gold_harp{0.86f, 0.68f, 0.22f, 1.0f};
    const Vec4 copper_str{0.76f, 0.50f, 0.24f, 1.0f};
    const Vec4 brass{0.95f, 0.80f, 0.30f, 1.0f};
    const Vec4 felt_red{0.72f, 0.12f, 0.16f, 1.0f};
    const Vec4 paper{0.98f, 0.97f, 0.93f, 1.0f};
    const Vec4 ink{0.16f, 0.18f, 0.20f, 1.0f};

    const float cx = pl.keybed_center.x;
    const float kz = pl.keybed_center.z;
    const float ky = pl.keybed_center.y;

    // 1. Keybed shelf + glossy ebony side cheeks + crimson felt strip framing all 88 keys
    m.add_box({cx, ky - 0.032f, kz + 0.09f}, {0.74f, 0.032f, 0.13f}, ebony);
    m.add_box({cx - 0.685f, ky + 0.030f, kz + 0.09f}, {0.056f, 0.060f, 0.13f}, ebony_hi);
    m.add_box({cx + 0.685f, ky + 0.030f, kz + 0.09f}, {0.056f, 0.060f, 0.13f}, ebony_hi);
    m.add_box({cx, ky + 0.022f, kz + 0.156f}, {0.626f, 0.010f, 0.008f}, felt_red);

    // 2. Iconic Grand Piano Rim — straight long bass spine on player's LEFT (+X) and graceful sweeping S-curve on treble RIGHT (-X)!
    //    Built as 5 stepped contour slices from Z = kz+0.16 back to Z = kz+1.66 (1.50m grand tail!)
    struct Slice { float z0; float z1; float x_right_edge; };
    const Slice slices[5] = {
        {kz + 0.16f, kz + 0.56f, cx - 0.74f}, // Full width across front action box
        {kz + 0.56f, kz + 0.90f, cx - 0.56f}, // Treble bentside curve begins sweeping inward
        {kz + 0.90f, kz + 1.22f, cx - 0.26f}, // Mid S-curve waist
        {kz + 1.22f, kz + 1.48f, cx - 0.04f}, // Tapered tail bend
        {kz + 1.48f, kz + 1.68f, cx + 0.22f}  // Rounded bass tail nose (long bass strings!)
    };
    const float x_bass = cx + 0.74f;
    for (int i = 0; i < 5; ++i) {
        const float xc = 0.5f * (slices[i].x_right_edge + x_bass);
        const float xh = 0.5f * (x_bass - slices[i].x_right_edge);
        const float zc = 0.5f * (slices[i].z0 + slices[i].z1);
        const float zh = 0.5f * (slices[i].z1 - slices[i].z0);
        // Solid lower rim box
        m.add_box({xc, 0.78f, zc}, {xh, 0.11f, zh}, ebony);
        // Perimeter glossy rim walls forming open soundboard cavity
        m.add_box({x_bass - 0.025f, 0.94f, zc}, {0.025f, 0.075f, zh}, ebony_hi);
        m.add_box({slices[i].x_right_edge + 0.025f, 0.94f, zc}, {0.025f, 0.075f, zh}, ebony_hi);
        // Gleaming golden cast-iron soundboard plate inside!
        m.add_box({xc, 0.905f, zc}, {std::fmax(0.06f, xh - 0.05f), 0.015f, zh - 0.02f}, gold_harp);
    }
    // Tail rear end rim wall
    m.add_box({0.5f * (slices[4].x_right_edge + x_bass), 0.94f, slices[4].z1 - 0.025f},
              {0.5f * (x_bass - slices[4].x_right_edge), 0.075f, 0.025f}, ebony_hi);
    // Gleaming stretched piano strings across the golden harp!
    for (int s = 0; s < 10; ++s) {
        const float t = static_cast<float>(s) / 9.0f;
        const float sx = lerp_f(cx + 0.64f, cx - 0.44f, t);
        const float sz_end = lerp_f(kz + 1.58f, kz + 0.78f, t);
        const float sz_mid = 0.5f * (kz + 0.26f + sz_end);
        const float sz_h = 0.5f * (sz_end - (kz + 0.26f));
        m.add_box({sx, 0.928f, sz_mid}, {0.007f, 0.004f, sz_h}, (s < 4) ? copper_str : brass);
    }

    // 3. Propped-Open Concert Grand Lid angled dramatically toward the player (+Y lift on treble/-X edge, hinged on bass/+X spine!)
    const Vec3 lid_hinge_f{x_bass, 1.02f, kz + 0.24f};
    const Vec3 lid_hinge_b{x_bass, 1.02f, kz + 1.66f};
    const Vec3 lid_open_f{cx - 0.52f, 1.62f, kz + 0.24f};
    const Vec3 lid_open_m{cx - 0.22f, 1.56f, kz + 0.96f};
    const Vec3 lid_open_b{cx + 0.24f, 1.44f, kz + 1.66f};
    // Top & underside faces of the grand open lid
    m.add_quad(lid_hinge_f, lid_open_f, lid_open_m, {x_bass, 1.02f, kz + 0.96f}, ebony_hi);
    m.add_quad(lid_open_f, lid_hinge_f, {x_bass, 1.02f, kz + 0.96f}, lid_open_m, ebony);
    m.add_quad({x_bass, 1.02f, kz + 0.96f}, lid_open_m, lid_open_b, lid_hinge_b, ebony_hi);
    m.add_quad(lid_open_m, {x_bass, 1.02f, kz + 0.96f}, lid_hinge_b, lid_open_b, ebony);
    // Shining brass lid prop stick supporting the open lid!
    m.add_cylinder_y({cx - 0.34f, 0.91f, kz + 0.56f}, 0.011f, 0.011f, 0.64f, 8, brass);

    // 4. Upright Carved Music Stand + Two White Score Pages
    m.add_box({cx, 1.00f, kz + 0.22f}, {0.36f, 0.016f, 0.032f}, ebony_hi);
    m.add_box({cx - 0.115f, 1.11f, kz + 0.23f}, {0.098f, 0.115f, 0.006f}, paper);
    m.add_box({cx + 0.115f, 1.11f, kz + 0.23f}, {0.098f, 0.115f, 0.006f}, paper);
    for (int r = 0; r < 4; ++r) {
        const float sy = 1.045f + static_cast<float>(r) * 0.042f;
        m.add_box({cx - 0.115f, sy, kz + 0.223f}, {0.074f, 0.004f, 0.003f}, ink);
        m.add_box({cx + 0.115f, sy, kz + 0.223f}, {0.074f, 0.004f, 0.003f}, ink);
    }

    // 5. Three Concert Grand Tapered Legs + Brass Casters + Pedal Lyre (3 golden pedals!)
    const Vec3 legs[3] = {
        {cx - 0.62f, 0.0f, kz + 0.28f},
        {cx + 0.62f, 0.0f, kz + 0.28f},
        {cx + 0.44f, 0.0f, kz + 1.52f}
    };
    for (int i = 0; i < 3; ++i) {
        m.add_cylinder_y({legs[i].x, 0.05f, legs[i].z}, 0.034f, 0.052f, 0.64f, 8, ebony);
        m.add_cylinder_y({legs[i].x, 0.00f, legs[i].z}, 0.026f, 0.026f, 0.05f, 8, brass);
    }
    // Central Pedal Lyre
    m.add_box({cx - 0.07f, 0.36f, kz + 0.42f}, {0.016f, 0.32f, 0.016f}, ebony_hi);
    m.add_box({cx + 0.07f, 0.36f, kz + 0.42f}, {0.016f, 0.32f, 0.016f}, ebony_hi);
    m.add_box({cx, 0.085f, kz + 0.42f}, {0.13f, 0.035f, 0.042f}, ebony);
    for (int p = -1; p <= 1; ++p) {
        m.add_box({cx + static_cast<float>(p) * 0.068f, 0.082f, kz + 0.35f}, {0.015f, 0.010f, 0.062f}, brass);
    }

    // 6. Plush Concert Piano Bench
    const Vec3 bc = (pl.bench_min + pl.bench_max) * 0.5f;
    const Vec3 bh = (pl.bench_max - pl.bench_min) * 0.5f;
    m.add_box({bc.x, pl.bench_max.y - 0.036f, bc.z}, {bh.x, 0.036f, bh.z}, {0.16f, 0.14f, 0.16f, 1.0f});
    m.add_box({bc.x, pl.bench_max.y - 0.086f, bc.z}, {bh.x - 0.02f, 0.024f, bh.z - 0.02f}, ebony_hi);
    m.add_box({pl.bench_min.x + 0.045f, 0.21f, pl.bench_min.z + 0.04f}, {0.025f, 0.21f, 0.025f}, ebony);
    m.add_box({pl.bench_max.x - 0.045f, 0.21f, pl.bench_min.z + 0.04f}, {0.025f, 0.21f, 0.025f}, ebony);
    m.add_box({pl.bench_min.x + 0.045f, 0.21f, pl.bench_max.z - 0.04f}, {0.025f, 0.21f, 0.025f}, ebony);
    m.add_box({pl.bench_max.x - 0.045f, 0.21f, pl.bench_max.z - 0.04f}, {0.025f, 0.21f, 0.025f}, ebony);
    return m;
}

// Zero-Alloc Dynamic 88-Key Animated Piano Keyboard Builder (A0..C8: 52 White + 36 Raised Black Keys!)
// Exact 1:1 geometry sync with compute_piano_key_bounds() + per-key hover highlight & depress animation!
class PianoKeyboardBuilder {
public:
    static constexpr std::size_t kVertsPerBox = 24u;
    static constexpr std::size_t kIndsPerBox = 36u;
    static constexpr std::size_t kMaxVertices = static_cast<std::size_t>(kPianoKeyCount) * kVertsPerBox;
    static constexpr std::size_t kMaxIndices  = static_cast<std::size_t>(kPianoKeyCount) * kIndsPerBox;

    void build(
        const PianoPlacement& pl,
        const std::array<float, kPianoKeyCount>& key_press,
        int8_t hovered_key) noexcept
    {
        vcount_ = 0;
        icount_ = 0;
        if (pl.style == PianoStyle::None) return;

        auto push_quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 n, Vec4 col) noexcept {
            if (vcount_ + 4u > kMaxVertices || icount_ + 6u > kMaxIndices) return;
            const uint32_t base = static_cast<uint32_t>(vcount_);
            verts_[vcount_++] = {a, n, col, {0.0f, 0.0f}};
            verts_[vcount_++] = {b, n, col, {0.0f, 0.0f}};
            verts_[vcount_++] = {c, n, col, {0.0f, 0.0f}};
            verts_[vcount_++] = {d, n, col, {0.0f, 0.0f}};
            inds_[icount_++] = base + 0; inds_[icount_++] = base + 1; inds_[icount_++] = base + 2;
            inds_[icount_++] = base + 0; inds_[icount_++] = base + 2; inds_[icount_++] = base + 3;
        };

        auto push_box = [&](Vec3 mn, Vec3 mx, Vec4 col) noexcept {
            const float x0 = mn.x, x1 = mx.x, y0 = mn.y, y1 = mx.y, z0 = mn.z, z1 = mx.z;
            push_quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, { 0, 0, 1}, col);
            push_quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, { 0, 0,-1}, col);
            push_quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, { 1, 0, 0}, col);
            push_quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0}, col);
            push_quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, { 0, 1, 0}, col);
            push_quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, { 0,-1, 0}, col);
        };

        for (int k = 0; k < kPianoKeyCount; ++k) {
            const PianoKeyBounds kb = compute_piano_key_bounds(pl, k);
            const float press = clamp_val(key_press[static_cast<std::size_t>(k)], 0.0f, 1.0f);
            const bool hov = (hovered_key == static_cast<int8_t>(k));
            const float dip = (kb.is_black ? 0.0085f : 0.0105f) * press;

            Vec4 col = kb.is_black
                ? Vec4{0.10f, 0.11f, 0.13f, 1.0f}
                : Vec4{0.97f, 0.96f, 0.92f, 1.0f};
            if (press > 0.05f) {
                col = kb.is_black
                    ? Vec4{lerp_f(0.10f, 0.32f, press), lerp_f(0.11f, 0.86f, press), lerp_f(0.13f, 0.98f, press), 1.0f}
                    : Vec4{lerp_f(0.97f, 1.00f, press), lerp_f(0.96f, 0.86f, press), lerp_f(0.92f, 0.30f, press), 1.0f};
            } else if (hov) {
                col = kb.is_black
                    ? Vec4{0.44f, 0.38f, 0.18f, 1.0f}
                    : Vec4{1.00f, 0.92f, 0.56f, 1.0f};
            }
            push_box({kb.bmin.x, kb.bmin.y - dip, kb.bmin.z},
                     {kb.bmax.x, kb.bmax.y - dip, kb.bmax.z}, col);
        }
    }

    [[nodiscard]] std::span<const rhi::Vertex3D> vertices() const noexcept { return {verts_.data(), vcount_}; }
    [[nodiscard]] std::span<const uint32_t> indices() const noexcept { return {inds_.data(), icount_}; }

private:
    std::array<rhi::Vertex3D, kMaxVertices> verts_{};
    std::array<uint32_t, kMaxIndices> inds_{};
    std::size_t vcount_{0};
    std::size_t icount_{0};
};

// Zero-Alloc Animated Faucet Water Stream Chain for ExitFaucet & Lobby Rinse/Tissue-Wetting (driven by fp.sink_pose!)
[[nodiscard]] inline StreamChain build_faucet_stream_chain(
    float time_sec, float flow_strength, Pose2D sink_pose) noexcept
{
    StreamChain chain{};
    if (flow_strength <= 0.02f) return chain;

    constexpr std::size_t kSegs = 14u;
    const Vec3 spout_l{0.0f, 1.040f, 0.415f};
    const Vec3 basin_l{0.0f, 0.905f, 0.335f};
    const float base_r = 0.0065f * (0.55f + 0.55f * clamp_val(flow_strength, 0.0f, 1.0f));

    for (std::size_t i = 0; i < kSegs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSegs - 1u);
        const float wobble_x = 0.0022f * t * std::sin(time_sec * 18.0f - t * 6.5f);
        const Vec3 local_p{
            wobble_x,
            lerp_f(spout_l.y, basin_l.y, t) - 0.012f * t * (1.0f - t),
            lerp_f(spout_l.z, basin_l.z, t * t)
        };
        const Vec3 local_v{0.0f, -1.65f - 1.2f * t, -0.35f * t};
        chain.nodes[i] = StreamNode{sink_pose.to_world(local_p), sink_pose.dir_to_world(local_v),
                                    base_r * (1.0f - 0.14f * t), true};
    }
    chain.active_count = kSegs;
    chain.impact.hit = true;
    chain.impact.point = sink_pose.to_world(basin_l);
    chain.impact.normal = {0.0f, 1.0f, 0.0f};
    chain.impact.zone = HitZone::WaterPit;
    chain.flow_rate = flow_strength;
    return chain;
}

} // namespace gp::app
