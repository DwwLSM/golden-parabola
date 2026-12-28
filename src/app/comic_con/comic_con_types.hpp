#pragma once
// =============================================================================
// src/app/comic_con/comic_con_types.hpp — Modular Mega Comic-Con Chunk Types,
//   Tight AABBs & 6-Plane Gribb-Hartmann View Frustum Culling (v0.1.15.0)
// =============================================================================
// 1. State Invariants:
//    - Every static zone chunk owns a flat POD MeshData + tight local AABB in
//      FloorPlanSpec::door_pose coordinates (z >= 0.06 exterior).
//    - Frustum6 extracts normalized clip planes directly from the OpenGL
//      column-major ViewProj matrix for zero-allocation O(1) chunk & coser
//      frustum culling at 60 FPS across Desktop OpenGL & WebAssembly WebGL2.
// 2. Ownership & Boundaries:
//    - Pure header shared between comic_con_hall.cpp, comic_con_zones.cpp,
//      main.cpp, and headless tests. Zero SDL/GL/audio dependencies.
// =============================================================================

#include "app/mesh_builder.hpp"
#include "core/floor_plan.hpp"
#include "core/math.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp::app::comic_con {

struct Aabb3 {
    Vec3 bmin{ 1e9f,  1e9f,  1e9f};
    Vec3 bmax{-1e9f, -1e9f, -1e9f};

    [[nodiscard]] bool valid() const noexcept {
        return bmin.x <= bmax.x && bmin.y <= bmax.y && bmin.z <= bmax.z;
    }

    void expand(Vec3 p) noexcept {
        bmin.x = std::fmin(bmin.x, p.x);
        bmin.y = std::fmin(bmin.y, p.y);
        bmin.z = std::fmin(bmin.z, p.z);
        bmax.x = std::fmax(bmax.x, p.x);
        bmax.y = std::fmax(bmax.y, p.y);
        bmax.z = std::fmax(bmax.z, p.z);
    }

    [[nodiscard]] static Aabb3 from_mesh(const MeshData& md) noexcept {
        Aabb3 box{};
        for (const auto& v : md.vertices) {
            box.expand(v.pos);
        }
        return box;
    }

    [[nodiscard]] Aabb3 transformed(Pose2D pose) const noexcept {
        if (!valid()) return {};
        Aabb3 out{};
        const float xs[2] = {bmin.x, bmax.x};
        const float ys[2] = {bmin.y, bmax.y};
        const float zs[2] = {bmin.z, bmax.z};
        for (int ix = 0; ix < 2; ++ix) {
            for (int iy = 0; iy < 2; ++iy) {
                for (int iz = 0; iz < 2; ++iz) {
                    out.expand(pose.to_world({xs[ix], ys[iy], zs[iz]}));
                }
            }
        }
        return out;
    }
};

// 6-plane Gribb-Hartmann frustum extracted from column-major OpenGL ViewProj Mat4
struct Frustum6 {
    // Plane equation: a*x + b*y + c*z + d >= 0 is inside
    std::array<Vec4, 6> planes{};

    [[nodiscard]] static Frustum6 extract(const Mat4& vp) noexcept {
        // Row r of column-major matrix vp: {vp.m[0*4+r], vp.m[1*4+r], vp.m[2*4+r], vp.m[3*4+r]}
        auto row = [&](int r) noexcept -> Vec4 {
            return {vp.m[r], vp.m[4 + r], vp.m[8 + r], vp.m[12 + r]};
        };
        auto norm_plane = [](Vec4 p) noexcept -> Vec4 {
            const float len = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            if (len <= 1e-7f) return {0.0f, 1.0f, 0.0f, 1.0f};
            const float inv = 1.0f / len;
            return {p.x * inv, p.y * inv, p.z * inv, p.w * inv};
        };
        const Vec4 r0 = row(0);
        const Vec4 r1 = row(1);
        const Vec4 r2 = row(2);
        const Vec4 r3 = row(3);
        Frustum6 f{};
        f.planes[0] = norm_plane({r3.x + r0.x, r3.y + r0.y, r3.z + r0.z, r3.w + r0.w}); // Left
        f.planes[1] = norm_plane({r3.x - r0.x, r3.y - r0.y, r3.z - r0.z, r3.w - r0.w}); // Right
        f.planes[2] = norm_plane({r3.x + r1.x, r3.y + r1.y, r3.z + r1.z, r3.w + r1.w}); // Bottom
        f.planes[3] = norm_plane({r3.x - r1.x, r3.y - r1.y, r3.z - r1.z, r3.w - r1.w}); // Top
        f.planes[4] = norm_plane({r3.x + r2.x, r3.y + r2.y, r3.z + r2.z, r3.w + r2.w}); // Near
        f.planes[5] = norm_plane({r3.x - r2.x, r3.y - r2.y, r3.z - r2.z, r3.w - r2.w}); // Far
        return f;
    }

    [[nodiscard]] bool intersects_aabb(const Aabb3& box, float pad = 0.25f) const noexcept {
        if (!box.valid()) return false;
        for (const auto& p : planes) {
            const float px = (p.x >= 0.0f) ? (box.bmax.x + pad) : (box.bmin.x - pad);
            const float py = (p.y >= 0.0f) ? (box.bmax.y + pad) : (box.bmin.y - pad);
            const float pz = (p.z >= 0.0f) ? (box.bmax.z + pad) : (box.bmin.z - pad);
            if (p.x * px + p.y * py + p.z * pz + p.w < 0.0f) {
                return false;
            }
        }
        return true;
    }
};

enum class ChunkId : uint8_t {
    HallArchitecture = 0, // Mega hall shell, trusses, columns, floor, restroom wing & queue
    GrandConcourse,       // Entry arch, map kiosks, ticket gates, weapon check, lockers, swag
    CommercialWest,       // A1 Mecha/Figure Pavilion, A2 Gacha, A3 Indie Demo, A4 Maid-Cafe
    ArtistAlleyEast,      // B1-B6 24 handcrafted doujin tables, pegboards, crates, banners
    StageAndPhoto,        // Elevated main stage, truss lighting rig, speakers, photo ring
    FoodAndRest,          // West food court stalls/tables, East vending alley, rest wall & tired crowd
    TranslucentAccents,   // Stage spotlight cones, skylight beams, vitrine glass panes
    SignagePanels,        // 3D textured signage & Stage LED screen quads (1024x1024 atlas)
    Count
};

inline constexpr std::size_t kChunkCount = static_cast<std::size_t>(ChunkId::Count);

struct ZoneChunkData {
    MeshData mesh{};
    Aabb3 local_aabb{};
    float glossiness{0.24f};
    bool transparent{false};
    bool textured{false};
};

struct ComicConVenueMeshes {
    std::array<ZoneChunkData, kChunkCount> chunks{};
};

// Modular builders implemented in comic_con_hall.cpp & comic_con_zones.cpp
void build_comic_con_hall_chunk(ZoneChunkData& out_hall, ZoneChunkData& out_translucent);
void build_comic_con_zone_chunks(ComicConVenueMeshes& out);
[[nodiscard]] ComicConVenueMeshes build_all_comic_con_meshes();

} // namespace gp::app::comic_con
