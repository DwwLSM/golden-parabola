#pragma once
// =============================================================================
// src/app/mega_venues/mega_venue_types.hpp — Thin Shared Chunk & Low-Level
//   Architectural Primitives for Procedural Mega Venues (v0.1.15.1)
// =============================================================================
// 1. State Invariants:
//    - Keeps shared code strictly thin & low-level: static zone chunks with
//      tight local AABBs (for 6-plane frustum culling), Interior Mapping chunk,
//      textured signage chunk, translucent glass/beam chunk, and basic reusable
//      primitives (walkable staircase steps matching StairRamp 1:1, glass
//      balustrades, wall segments with doorways, textured sign quads).
//    - Each theme (Mega School, Mega Nightclub, Mega Office) owns its own
//      independent layout & storytelling builder in separate .cpp files.
// =============================================================================

#include "app/comic_con/comic_con_types.hpp"
#include "app/mesh_builder.hpp"
#include "core/exterior_venue.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace gp::app::mega_venues {

using Aabb3 = gp::app::comic_con::Aabb3;
using Frustum6 = gp::app::comic_con::Frustum6;

enum class MegaChunkPass : uint8_t {
    OpaqueScene = 0,
    TranslucentScene,
    TexturedSignage,
    InteriorMappingSkyline
};

struct MegaChunkData {
    MeshData mesh{};
    Aabb3 local_aabb{};
    float glossiness{0.24f};
    MegaChunkPass pass{MegaChunkPass::OpaqueScene};

    void finalize() noexcept {
        local_aabb = Aabb3::from_mesh(mesh);
    }
};

struct MegaVenueBundle {
    std::vector<MegaChunkData> chunks;
    Vec3 sky_color{0.58f, 0.78f, 0.96f};
    float skyline_night_mix{0.20f};

    void finalize_all() noexcept {
        for (auto& c : chunks) {
            c.finalize();
        }
    }
};

struct ProceduralRgbaTexture {
    uint32_t width{512u};
    uint32_t height{512u};
    std::vector<uint8_t> pixels;
};

// -----------------------------------------------------------------------------
// Low-level theme-agnostic geometry helpers (exact 1:1 StairRamp sync!)
// -----------------------------------------------------------------------------
inline void add_staircase_mesh(
    MeshData& m,
    const StairRamp& sr,
    int step_count,
    Vec4 tread_col,
    Vec4 riser_col,
    Vec4 stringer_col,
    Vec4 rail_col,
    bool neon_nosing = false,
    Vec4 neon_col = {0.20f, 0.96f, 1.0f, 1.0f})
{
    if (step_count < 4) step_count = 4;
    const float x0 = sr.min_x, x1 = sr.max_x;
    const float z0 = sr.min_z, z1 = sr.max_z;
    const float xm = 0.5f * (x0 + x1);
    const float zm = 0.5f * (z0 + z1);
    const float hw = 0.5f * (x1 - x0);
    const float hd = 0.5f * (z1 - z0);
    const float y_lo = std::fmin(sr.y0, sr.y1);
    const float dy = (sr.y1 - sr.y0) / static_cast<float>(step_count);

    for (int i = 0; i < step_count; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(step_count);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(step_count);
        const float sy_top = sr.y0 + dy * (static_cast<float>(i) + (dy >= 0.0f ? 1.0f : 0.0f));
        const float sy_bot = std::fmax(y_lo, sy_top - 0.34f);
        const float sy_mid = 0.5f * (sy_top + sy_bot);
        const float sy_hh  = std::fmax(0.06f, 0.5f * (sy_top - sy_bot));
        if (sr.along_z) {
            const float sz0 = z0 + (z1 - z0) * t0;
            const float sz1 = z0 + (z1 - z0) * t1;
            const float szm = 0.5f * (sz0 + sz1);
            const float szh = 0.5f * (sz1 - sz0);
            m.add_box({xm, sy_mid, szm}, {hw - 0.06f, sy_hh, szh + 0.01f}, riser_col);
            m.add_box({xm, sy_top - 0.025f, szm}, {hw - 0.04f, 0.025f, szh + 0.02f}, tread_col);
            if (neon_nosing) {
                const float edge_z = (dy >= 0.0f) ? sz0 : sz1;
                m.add_box({xm, sy_top - 0.015f, edge_z}, {hw - 0.08f, 0.014f, 0.018f}, neon_col);
            }
        } else {
            const float sx0 = x0 + (x1 - x0) * t0;
            const float sx1 = x0 + (x1 - x0) * t1;
            const float sxm = 0.5f * (sx0 + sx1);
            const float sxh = 0.5f * (sx1 - sx0);
            m.add_box({sxm, sy_mid, zm}, {sxh + 0.01f, sy_hh, hd - 0.06f}, riser_col);
            m.add_box({sxm, sy_top - 0.025f, zm}, {sxh + 0.02f, 0.025f, hd - 0.04f}, tread_col);
        }
    }

    // Sloped side stringers & handrails matching exact StairRamp endpoints!
    const int posts = 5;
    for (int side = -1; side <= 1; side += 2) {
        for (int p = 0; p < posts; ++p) {
            const float t = static_cast<float>(p) / static_cast<float>(posts - 1);
            const float py = sr.y0 + (sr.y1 - sr.y0) * t;
            if (sr.along_z) {
                const float px = (side < 0) ? (x0 + 0.06f) : (x1 - 0.06f);
                const float pz = z0 + (z1 - z0) * t;
                m.add_box({px, py + 0.52f, pz}, {0.045f, 0.52f, 0.045f}, stringer_col);
            } else {
                const float px = x0 + (x1 - x0) * t;
                const float pz = (side < 0) ? (z0 + 0.06f) : (z1 - 0.06f);
                m.add_box({px, py + 0.52f, pz}, {0.045f, 0.52f, 0.045f}, stringer_col);
            }
        }
        // Continuous sloped handrail bar (using tapered limb for crisp slope!)
        if (sr.along_z) {
            const float px = (side < 0) ? (x0 + 0.06f) : (x1 - 0.06f);
            m.add_tapered_limb({px, sr.y0 + 1.04f, z0}, {px, sr.y1 + 1.04f, z1}, 0.036f, 0.036f, 6, rail_col, true);
            m.add_tapered_limb({px, sr.y0 + 0.55f, z0}, {px, sr.y1 + 0.55f, z1}, 0.024f, 0.024f, 6, stringer_col, true);
        } else {
            const float pz = (side < 0) ? (z0 + 0.06f) : (z1 - 0.06f);
            m.add_tapered_limb({x0, sr.y0 + 1.04f, pz}, {x1, sr.y1 + 1.04f, pz}, 0.036f, 0.036f, 6, rail_col, true);
            m.add_tapered_limb({x0, sr.y0 + 0.55f, pz}, {x1, sr.y1 + 0.55f, pz}, 0.024f, 0.024f, 6, stringer_col, true);
        }
    }
}

// Helper for crisp textured 3D signage quad mapped to a sub-rect of a 1024x1024 atlas
// (atlas coords in pixels with y=0 at top, converted to bottom-up OpenGL V!)
inline void add_sign_quad_xy(
    MeshData& m, float x0, float x1, float y0, float y1, float z,
    bool face_neg_z,
    float px0, float py0, float px1, float py1,
    Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f}, float atlas_dim = 1024.0f)
{
    const float u0 = px0 / atlas_dim;
    const float u1 = px1 / atlas_dim;
    const float v_top = 1.0f - py0 / atlas_dim;
    const float v_bot = 1.0f - py1 / atlas_dim;
    const Vec3 n = face_neg_z ? Vec3{0.0f, 0.0f, -1.0f} : Vec3{0.0f, 0.0f, 1.0f};
    const uint32_t b = static_cast<uint32_t>(m.vertices.size());
    if (face_neg_z) {
        m.vertices.push_back({{x1, y0, z}, n, tint, {u0, v_bot}});
        m.vertices.push_back({{x0, y0, z}, n, tint, {u1, v_bot}});
        m.vertices.push_back({{x0, y1, z}, n, tint, {u1, v_top}});
        m.vertices.push_back({{x1, y1, z}, n, tint, {u0, v_top}});
    } else {
        m.vertices.push_back({{x0, y0, z}, n, tint, {u0, v_bot}});
        m.vertices.push_back({{x1, y0, z}, n, tint, {u1, v_bot}});
        m.vertices.push_back({{x1, y1, z}, n, tint, {u1, v_top}});
        m.vertices.push_back({{x0, y1, z}, n, tint, {u0, v_top}});
    }
    m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
    m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
}

inline void add_sign_quad_zy(
    MeshData& m, float x, float z0, float z1, float y0, float y1,
    bool face_pos_x,
    float px0, float py0, float px1, float py1,
    Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f}, float atlas_dim = 1024.0f)
{
    const float u0 = px0 / atlas_dim;
    const float u1 = px1 / atlas_dim;
    const float v_top = 1.0f - py0 / atlas_dim;
    const float v_bot = 1.0f - py1 / atlas_dim;
    const Vec3 n = face_pos_x ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{-1.0f, 0.0f, 0.0f};
    const uint32_t b = static_cast<uint32_t>(m.vertices.size());
    if (face_pos_x) {
        m.vertices.push_back({{x, y0, z1}, n, tint, {u0, v_bot}});
        m.vertices.push_back({{x, y0, z0}, n, tint, {u1, v_bot}});
        m.vertices.push_back({{x, y1, z0}, n, tint, {u1, v_top}});
        m.vertices.push_back({{x, y1, z1}, n, tint, {u0, v_top}});
    } else {
        m.vertices.push_back({{x, y0, z0}, n, tint, {u0, v_bot}});
        m.vertices.push_back({{x, y0, z1}, n, tint, {u1, v_bot}});
        m.vertices.push_back({{x, y1, z1}, n, tint, {u1, v_top}});
        m.vertices.push_back({{x, y1, z0}, n, tint, {u0, v_top}});
    }
    m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 2u);
    m.indices.push_back(b + 0u); m.indices.push_back(b + 2u); m.indices.push_back(b + 3u);
}

// Helper for a wall along X or Z with an open doorway gap
inline void add_wall_with_door_x(
    MeshData& m, float x0, float x1, float z, float y0, float y1,
    float door_x, float door_hw, float door_h, float thick, Vec4 col, Vec4 frame_col)
{
    const float dl = std::fmax(x0, door_x - door_hw);
    const float dr = std::fmin(x1, door_x + door_hw);
    const float h = y1 - y0;
    const float ht = 0.5f * thick;
    if (dl > x0 + 0.04f) m.add_box({0.5f * (x0 + dl), y0 + 0.5f * h, z}, {0.5f * (dl - x0), 0.5f * h, ht}, col);
    if (dr < x1 - 0.04f) m.add_box({0.5f * (dr + x1), y0 + 0.5f * h, z}, {0.5f * (x1 - dr), 0.5f * h, ht}, col);
    if (y1 > y0 + door_h + 0.04f) {
        const float lh = y1 - (y0 + door_h);
        m.add_box({0.5f * (dl + dr), y0 + door_h + 0.5f * lh, z}, {0.5f * (dr - dl), 0.5f * lh, ht}, col);
    }
    // Crisp door jambs & header
    m.add_box({dl, y0 + 0.5f * door_h, z}, {0.06f, 0.5f * door_h, ht + 0.02f}, frame_col);
    m.add_box({dr, y0 + 0.5f * door_h, z}, {0.06f, 0.5f * door_h, ht + 0.02f}, frame_col);
    m.add_box({0.5f * (dl + dr), y0 + door_h, z}, {0.5f * (dr - dl) + 0.06f, 0.06f, ht + 0.02f}, frame_col);
}

inline void add_wall_with_door_z(
    MeshData& m, float x, float z0, float z1, float y0, float y1,
    float door_z, float door_hw, float door_h, float thick, Vec4 col, Vec4 frame_col)
{
    const float dl = std::fmax(z0, door_z - door_hw);
    const float dr = std::fmin(z1, door_z + door_hw);
    const float h = y1 - y0;
    const float ht = 0.5f * thick;
    if (dl > z0 + 0.04f) m.add_box({x, y0 + 0.5f * h, 0.5f * (z0 + dl)}, {ht, 0.5f * h, 0.5f * (dl - z0)}, col);
    if (dr < z1 - 0.04f) m.add_box({x, y0 + 0.5f * h, 0.5f * (dr + z1)}, {ht, 0.5f * h, 0.5f * (z1 - dr)}, col);
    if (y1 > y0 + door_h + 0.04f) {
        const float lh = y1 - (y0 + door_h);
        m.add_box({x, y0 + door_h + 0.5f * lh, 0.5f * (dl + dr)}, {ht, 0.5f * lh, 0.5f * (dr - dl)}, col);
    }
    m.add_box({x, y0 + 0.5f * door_h, dl}, {ht + 0.02f, 0.5f * door_h, 0.06f}, frame_col);
    m.add_box({x, y0 + 0.5f * door_h, dr}, {ht + 0.02f, 0.5f * door_h, 0.06f}, frame_col);
    m.add_box({x, y0 + door_h, 0.5f * (dl + dr)}, {ht + 0.02f, 0.06f, 0.5f * (dr - dl) + 0.06f}, frame_col);
}

// Glass balustrade with metal posts & top handrail
inline void add_glass_railing_x(MeshData& op, MeshData& tr, float x0, float x1, float y, float z,
                                float height, Vec4 post_c, Vec4 glass_c)
{
    const float xm = 0.5f * (x0 + x1);
    const float hw = 0.5f * (x1 - x0);
    op.add_box({xm, y + height, z}, {hw, 0.035f, 0.045f}, post_c);
    op.add_box({xm, y + 0.06f,  z}, {hw, 0.06f,  0.055f}, post_c);
    const int n = std::max(2, static_cast<int>(std::ceil((x1 - x0) / 3.2f)) + 1);
    for (int i = 0; i < n; ++i) {
        const float px = x0 + (x1 - x0) * (static_cast<float>(i) / static_cast<float>(n - 1));
        op.add_box({px, y + 0.5f * height, z}, {0.035f, 0.5f * height, 0.035f}, post_c);
    }
    tr.add_box({xm, y + 0.52f * height, z}, {hw - 0.03f, 0.44f * height, 0.015f}, glass_c);
}

inline void add_glass_railing_z(MeshData& op, MeshData& tr, float x, float y, float z0, float z1,
                                float height, Vec4 post_c, Vec4 glass_c)
{
    const float zm = 0.5f * (z0 + z1);
    const float hd = 0.5f * (z1 - z0);
    op.add_box({x, y + height, zm}, {0.045f, 0.035f, hd}, post_c);
    op.add_box({x, y + 0.06f,  zm}, {0.055f, 0.06f,  hd}, post_c);
    const int n = std::max(2, static_cast<int>(std::ceil((z1 - z0) / 3.2f)) + 1);
    for (int i = 0; i < n; ++i) {
        const float pz = z0 + (z1 - z0) * (static_cast<float>(i) / static_cast<float>(n - 1));
        op.add_box({x, y + 0.5f * height, pz}, {0.035f, 0.5f * height, 0.035f}, post_c);
    }
    tr.add_box({x, y + 0.52f * height, zm}, {0.015f, 0.44f * height, hd - 0.03f}, glass_c);
}

// Forward declarations of theme-independent modular builders (.cpp files)
[[nodiscard]] MegaVenueBundle build_mega_school_meshes(const ExteriorVenueSpec& ev);
[[nodiscard]] MegaVenueBundle build_mega_nightclub_meshes(const ExteriorVenueSpec& ev);
[[nodiscard]] MegaVenueBundle build_mega_office_meshes(const ExteriorVenueSpec& ev);

} // namespace gp::app::mega_venues
