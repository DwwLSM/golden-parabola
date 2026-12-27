#pragma once
// =============================================================================
// src/app/characters/linglong_azure.hpp — "Linglong · Azure Tassel"
//   Procedural C++23 anime character builder (StylizedAnimeNPR render path)
// =============================================================================
// 1. State Invariants:
//    - Emits ONE flat POD MeshData (rhi::Vertex3D + uint32_t index buffer),
//      grounded at y = 0.0 m, facing +Z, standing ~1.69 m tall.
//    - Reuses the shared SDF body bake (bunny_sdf::bake_body_surface_nets) for
//      seamless head/neck/shoulder/limb continuity, then dresses it in a
//      custom cobalt-blue halter qipao gown, sheer detached sleeves, gold
//      filigree + blue tassels, chin-length dark-brown bob and side hair flower.
//    - Every vertex normal is unit length; zero NaN/Inf everywhere.
// 2. Vertex UV Material Channel Convention (see character_registry.hpp):
//      uv.x < -0.5        : 2D anime face texture
//      uv.x in (0.5,1.5]  : porcelain skin (torso / arms)
//      uv.x in (1.5,2.5]  : silky hair ribbons & bob shell
//      uv.x >  2.5        : satin outfit shell (bust halter, waist sash, collar)
//      uv.x in [-0.5,0.5] : accessories, gold trim, tassels, sheer sleeves,
//                           bare-skin legs (gloss = 0.20 skin path), hands (0.16)
// 3. Ownership & Boundaries:
//    - Pure header. Included by character_registry.hpp AFTER CharacterBuildContext
//      is defined; exposes linglong::build_linglong_azure(ctx).
// 4. Anti-Patterns / Do-Not List:
//    - Do NOT change shared body/head builders, existing registry entries or
//      their default params; this file only appends new geometry.
//    - Do NOT emit un-normalised normals or non-finite positions.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app {
namespace linglong {

// =============================================================================
// 1. Palette (cobalt / indigo satin, champagne gold filigree, dark-brown bob)
// =============================================================================
inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kCobalt{0.118f, 0.175f, 0.640f, 1.0f};      // main satin gown
inline constexpr Vec4 kCobaltDeep{0.070f, 0.100f, 0.400f, 1.0f};  // sash / collar / lining
inline constexpr Vec4 kCobaltLite{0.215f, 0.300f, 0.840f, 1.0f};  // sheer sleeves / sheer skirt
inline constexpr Vec4 kGold{0.870f, 0.700f, 0.335f, 1.0f};        // brushed filigree gold
inline constexpr Vec4 kGoldHi{0.965f, 0.855f, 0.565f, 1.0f};      // bright gold bead / clasp
inline constexpr Vec4 kGem{0.210f, 0.420f, 1.000f, 1.0f};         // sapphire cabochon
inline constexpr Vec4 kTassel{0.095f, 0.185f, 0.690f, 1.0f};      // silk tassel blue
inline constexpr Vec4 kHairRoot{0.205f, 0.140f, 0.125f, 1.0f};    // dark chestnut brown
inline constexpr Vec4 kHairTip{0.112f, 0.078f, 0.075f, 1.0f};     // deep espresso tips

// =============================================================================
// 2. Generic Procedural Helpers
// =============================================================================
[[nodiscard]] inline Vec3 nrm3(Vec3 v, Vec3 fallback = {0.0f, 1.0f, 0.0f}) noexcept {
    return normalize_safe(v, fallback);
}

// Ellipsoid with arbitrary orthogonal half-axes (exact analytic outward normals)
inline void add_ellipsoid_axes(
    MeshData& m, Vec3 c, Vec3 ax, Vec3 ay, Vec3 az,
    int stacks, int slices, Vec4 col, float gloss, float uvx = 0.0f)
{
    if (stacks < 3 || slices < 4) return;
    const float a2 = std::fmax(dot(ax, ax), 1e-8f);
    const float b2 = std::fmax(dot(ay, ay), 1e-8f);
    const float c2 = std::fmax(dot(az, az), 1e-8f);
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= stacks; ++i) {
        const float phi = -0.5f * kPi + kPi * (static_cast<float>(i) / static_cast<float>(stacks));
        const float cp = std::cos(phi), sp = std::sin(phi);
        for (int j = 0; j <= slices; ++j) {
            const float th = kTwoPi * (static_cast<float>(j) / static_cast<float>(slices));
            const float ct = std::cos(th), st = std::sin(th);
            const Vec3 u{cp * ct, sp, cp * st};
            const Vec3 p = c + ax * u.x + ay * u.y + az * u.z;
            const Vec3 n = nrm3(ax * (u.x / a2) + ay * (u.y / b2) + az * (u.z / c2), {0.0f, 0.0f, 1.0f});
            m.vertices.push_back({p, n, col, {uvx, gloss}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(slices + 1);
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + stride;
            const uint32_t cidx = b + 1u;
            const uint32_t d = a + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(cidx);
            m.indices.push_back(a); m.indices.push_back(cidx); m.indices.push_back(d);
        }
    }
}

// Round bead (uniform sphere in the accessory channel)
inline void add_bead(MeshData& m, Vec3 c, float r, Vec4 col, float gloss) {
    add_ellipsoid_axes(m, c, {r, 0.0f, 0.0f}, {0.0f, r, 0.0f}, {0.0f, 0.0f, r}, 4, 8, col, gloss);
}

// Sweep a smooth tube along a polyline with parallel-transport frame
inline void append_tube(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<float>& rads,
    int radial_segs, Vec4 col, float gloss, float uvx,
    bool cap_start, bool cap_end)
{
    const std::size_t n = pts.size();
    if (n < 2u || rads.size() != n) return;
    radial_segs = std::max(4, radial_segs);

    Vec3 t0 = nrm3(pts[1] - pts[0], {0.0f, -1.0f, 0.0f});
    const Vec3 ref = (std::fabs(t0.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    Vec3 fu = nrm3(cross(ref, t0), {1.0f, 0.0f, 0.0f});
    Vec3 fv = nrm3(cross(t0, fu), {0.0f, 0.0f, 1.0f});
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());

    for (std::size_t i = 0; i < n; ++i) {
        const Vec3 tang = nrm3(pts[std::min(n - 1u, i + 1u)] - pts[std::max<std::size_t>(0u, i - 1u)], t0);
        fu = nrm3(fu - tang * dot(fu, tang), fu);
        fv = nrm3(cross(tang, fu), fv);
        t0 = tang;
        const float r = std::fmax(rads[i], 0.0006f);
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radial_segs)) * kTwoPi;
            const Vec3 dir = fu * std::cos(ang) + fv * std::sin(ang);
            m.vertices.push_back({pts[i] + dir * r, dir, col, {uvx, gloss}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(radial_segs + 1);
    auto ring = [&](std::size_t i, int s) noexcept -> uint32_t {
        return base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
    };
    for (std::size_t i = 0; i + 1u < n; ++i) {
        for (int s = 0; s < radial_segs; ++s) {
            const uint32_t a = ring(i, s), b = a + 1u, c = ring(i + 1u, s), d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
    auto add_cap = [&](std::size_t i, bool at_end) {
        const uint32_t r = std::fmax(rads[i], 0.0006f);
        if (r < 1e-4f) return;
        const Vec3 tang = nrm3(at_end ? (pts[i] - pts[i - 1u]) : (pts[i] - pts[i + 1u]), {0.0f, at_end ? -1.0f : 1.0f, 0.0f});
        const uint32_t ci = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({pts[i], tang, col, {uvx, gloss}});
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radial_segs)) * kTwoPi;
            const Vec3 dir = fu * std::cos(ang) + fv * std::sin(ang);
            m.vertices.push_back({pts[i] + dir * r, tang, col, {uvx, gloss}});
        }
        for (int s = 0; s < radial_segs; ++s) {
            m.indices.push_back(ci);
            m.indices.push_back(ci + 1u + static_cast<uint32_t>(s));
            m.indices.push_back(ci + 2u + static_cast<uint32_t>(s));
        }
    };
    if (cap_start) add_cap(0u, false);
    if (cap_end) add_cap(n - 1u, true);
}

// Closed ring around a vertical axis (ellipse in XZ) swept as a round tube
inline void append_y_ring(
    MeshData& m, Vec3 center, float rx, float rz, float tube_r,
    Vec4 col, float gloss, int segs = 48)
{
    std::vector<Vec3> pts;
    pts.reserve(static_cast<std::size_t>(segs) + 1u);
    for (int i = 0; i <= segs; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(segs));
        pts.push_back({center.x + std::sin(a) * rx, center.y, center.z + std::cos(a) * rz});
    }
    append_tube(m, pts, std::vector<float>(pts.size(), tube_r), 8, col, gloss, 0.0f, false, false);
}

// Closed ring in a horizontal plane but tilted: circle around arbitrary axis
inline void append_axis_ring(
    MeshData& m, Vec3 center, Vec3 axis, float radius, float tube_r,
    Vec4 col, float gloss, int segs = 32)
{
    const Vec3 n = nrm3(axis, {0.0f, 1.0f, 0.0f});
    const Vec3 ref = (std::fabs(n.y) < 0.90f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 u = nrm3(cross(ref, n), {1.0f, 0.0f, 0.0f});
    const Vec3 v = nrm3(cross(n, u), {0.0f, 0.0f, 1.0f});
    std::vector<Vec3> pts;
    pts.reserve(static_cast<std::size_t>(segs) + 1u);
    for (int i = 0; i <= segs; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(segs));
        pts.push_back(center + u * (std::cos(a) * radius) + v * (std::sin(a) * radius));
    }
    append_tube(m, pts, std::vector<float>(pts.size(), tube_r), 8, col, gloss, 0.0f, false, false);
}

// Silk tassel: gold bead + gold cap + flared blue silk skirt
inline void append_tassel(
    MeshData& m, Vec3 top, float len, float r0, Vec4 body, Vec4 cap_col,
    float drift_x = 0.0f, float drift_z = 0.0f)
{
    const float hl = len * 0.14f;
    add_bead(m, top, r0 * 1.15f, cap_col, 0.90f);
    {
        std::vector<Vec3> pts{{top.x, top.y - hl * 0.20f, top.z}, {top.x + drift_x * 0.06f, top.y - hl, top.z + drift_z * 0.06f}};
        std::vector<float> rads{r0 * 1.75f, r0 * 1.35f};
        append_tube(m, pts, rads, 10, cap_col, 0.90f, 0.0f, true, false);
    }
    {
        const float b0 = top.y - hl;
        const float h = len - hl;
        std::vector<Vec3> pts{
            {top.x, b0, top.z},
            {top.x + drift_x * 0.28f, b0 - h * 0.34f, top.z + drift_z * 0.28f},
            {top.x + drift_x * 0.72f, b0 - h * 0.70f, top.z + drift_z * 0.72f},
            {top.x + drift_x, b0 - h, top.z + drift_z}
        };
        std::vector<float> rads{r0 * 1.15f, r0 * 1.55f, r0 * 1.50f, r0 * 0.72f};
        append_tube(m, pts, rads, 10, body, 0.34f, 0.0f, false, true);
    }
}

// Gold filigree flower: backing disc + 5 petals + centre bead + sapphire cabochon
inline void append_flower(
    MeshData& m, Vec3 c, Vec3 n, float R,
    Vec4 petal_col, float petal_gloss, Vec4 gem_col, Vec4 gold_col)
{
    const Vec3 nn = nrm3(n, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(nn.y) < 0.80f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 uu = nrm3(cross(ref, nn), {1.0f, 0.0f, 0.0f});
    const Vec3 vv = nrm3(cross(nn, uu), {0.0f, 0.0f, 1.0f});
    add_ellipsoid_axes(m, c - nn * (R * 0.08f), uu * (R * 1.10f), vv * (R * 1.10f), nn * (R * 0.16f),
                       5, 14, gold_col, 0.82f);
    for (int k = 0; k < 5; ++k) {
        const float a = kTwoPi * (static_cast<float>(k) / 5.0f) + 0.35f;
        const Vec3 rd = uu * std::cos(a) + vv * std::sin(a);
        const Vec3 sd = nrm3(cross(nn, rd), uu);
        const Vec3 pc = c + rd * (R * 0.60f) + nn * (R * 0.12f);
        add_ellipsoid_axes(m, pc, rd * (R * 0.47f), sd * (R * 0.37f), nn * (R * 0.15f),
                           5, 8, petal_col, petal_gloss);
    }
    add_ellipsoid_axes(m, c + nn * (R * 0.24f), uu * (R * 0.27f), vv * (R * 0.27f), nn * (R * 0.22f),
                       4, 8, gold_col, 0.90f);
    add_ellipsoid_axes(m, c + nn * (R * 0.36f), uu * (R * 0.175f), vv * (R * 0.175f), nn * (R * 0.15f),
                       4, 8, gem_col, 0.96f);
}

// =============================================================================
// 3. Thick Double-Sided Parametric Patch (skirt panels, hair bob shell)
//    Emits outer face, inner face and rim strips so open hems never show holes.
// =============================================================================
template <typename PosFn, typename CenterFn>
inline void append_thick_patch(
    MeshData& m, int nu, int nv, float thick,
    PosFn&& pos_fn, CenterFn&& center_fn,
    Vec4 col_out, float uvx_out, bool hair_v_out,
    Vec4 col_in, float gloss_in,
    Vec4 col_rim, float gloss_rim,
    bool rim_u0, bool rim_u1, bool rim_v0, bool rim_v1)
{
    const int su = nu + 1, sv = nv + 1;
    std::vector<Vec3> P(static_cast<std::size_t>(su) * sv), N(static_cast<std::size_t>(su) * sv);
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(nu);
            const Vec3 p = pos_fn(u, v);
            const Vec3 du = pos_fn(std::fmin(1.0f, u + 0.01f), v) - pos_fn(std::fmax(0.0f, u - 0.01f), v);
            const Vec3 dv = pos_fn(u, std::fmin(1.0f, v + 0.01f)) - pos_fn(u, std::fmax(0.0f, v - 0.01f));
            Vec3 n = nrm3(cross(dv, du), {0.0f, 0.0f, 1.0f});
            if (dot(n, p - center_fn(v)) < 0.0f) n = n * -1.0f;
            const std::size_t idx = static_cast<std::size_t>(iv) * su + iu;
            P[idx] = p;
            N[idx] = n;
        }
    }
    auto at = [su](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(su) + static_cast<std::size_t>(iu);
    };
    auto front_w_of = [](Vec3 p) noexcept -> float {
        return bunny_sdf::smoothstep_f(-0.02f, 0.04f, p.z - bunny_sdf::spine_z(p.y));
    };

    // Outer + inner grids
    const uint32_t outer_base = static_cast<uint32_t>(m.vertices.size());
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const std::size_t idx = at(iu, iv);
            const float uvy = hair_v_out ? v : front_w_of(P[idx]);
            m.vertices.push_back({P[idx], N[idx], col_out, {uvx_out, uvy}});
        }
    }
    const uint32_t inner_base = static_cast<uint32_t>(m.vertices.size());
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const std::size_t idx = at(iu, iv);
            m.vertices.push_back({P[idx] - N[idx] * thick, N[idx] * -1.0f, col_in, hair_v_out ? Vec2{2.0f, v} : Vec2{0.0f, gloss_in}});
        }
    }
    for (int iv = 0; iv < nv; ++iv) {
        for (int iu = 0; iu < nu; ++iu) {
            const uint32_t a = outer_base + static_cast<uint32_t>(at(iu, iv));
            const uint32_t b = outer_base + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t c = outer_base + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t d = outer_base + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            const uint32_t ia = inner_base + static_cast<uint32_t>(at(iu, iv));
            const uint32_t ib = inner_base + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t ic = inner_base + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t id = inner_base + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib);
            m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
        }
    }

    // Rim strips (unit-independent: normal = outward edge tangent blended with sheet normal)
    auto add_rim_quad = [&](std::size_t a, std::size_t b, Vec3 tout) {
        const Vec3 na = nrm3(tout + N[a] * 0.30f, tout);
        const Vec3 nb = nrm3(tout + N[b] * 0.30f, tout);
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({P[a], na, col_rim, {0.0f, gloss_rim}});
        m.vertices.push_back({P[b], nb, col_rim, {0.0f, gloss_rim}});
        m.vertices.push_back({P[b] - N[b] * thick, nb, col_rim, {0.0f, gloss_rim}});
        m.vertices.push_back({P[a] - N[a] * thick, na, col_rim, {0.0f, gloss_rim}});
        m.indices.push_back(base + 0u); m.indices.push_back(base + 1u); m.indices.push_back(base + 2u);
        m.indices.push_back(base + 0u); m.indices.push_back(base + 2u); m.indices.push_back(base + 3u);
    };
    if (rim_v0) {
        for (int iu = 0; iu < nu; ++iu) {
            const std::size_t a = at(iu, 0), b = at(iu + 1, 0);
            add_rim_quad(a, b, nrm3(nrm3(P[a] - P[b], {0.0f, 1.0f, 0.0f}) + N[a] * 0.10f, {0.0f, 1.0f, 0.0f}));
        }
    }
    if (rim_v1) {
        for (int iu = 0; iu < nu; ++iu) {
            const std::size_t a = at(iu, nv), b = at(iu + 1, nv);
            add_rim_quad(a, b, nrm3(nrm3(P[a] - P[b], {0.0f, -1.0f, 0.0f}) + N[a] * 0.10f, {0.0f, -1.0f, 0.0f}));
        }
    }
    if (rim_u0) {
        for (int iv = 0; iv < nv; ++iv) {
            const std::size_t a = at(0, iv), b = at(0, iv + 1);
            add_rim_quad(a, b, nrm3(nrm3(P[a] - P[b], {1.0f, 0.0f, 0.0f}) + N[a] * 0.10f, {1.0f, 0.0f, 0.0f}));
        }
    }
    if (rim_u1) {
        for (int iv = 0; iv < nv; ++iv) {
            const std::size_t a = at(nu, iv), b = at(nu, iv + 1);
            add_rim_quad(a, b, nrm3(nrm3(P[a] - P[b], {-1.0f, 0.0f, 0.0f}) + N[a] * 0.10f, {-1.0f, 0.0f, 0.0f}));
        }
    }
}

// =============================================================================
// 4. Torso Surface Projection (place trims / straps exactly on the body shell)
// =============================================================================
[[nodiscard]] inline bool project_torso_point(
    float theta, float y, float offset, const bunny_sdf::CharacterGeomParams& gp,
    Vec3& out_pos, Vec3& out_nrm) noexcept
{
    const Vec3 c{bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    float r_lo = 0.012f, r_hi = 0.30f;
    bool found = false;
    for (float r = 0.30f; r >= 0.012f; r -= 0.003f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) - offset <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(0.30f, r + 0.003f);
            found = true;
            break;
        }
    }
    if (!found) return false;
    for (int it = 0; it < 8; ++it) {
        const float rm = 0.5f * (r_lo + r_hi);
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * rm, gp) - offset <= 0.0f) r_lo = rm;
        else r_hi = rm;
    }
    Vec3 pos = c + dir * (0.5f * (r_lo + r_hi));
    for (int it = 0; it < 2; ++it) {
        const float f = bunny_sdf::evaluate_torso_shell_sdf(pos, gp) - offset;
        const Vec3 g = bunny_sdf::evaluate_torso_shell_grad(pos, gp);
        const float g2 = dot(g, g);
        if (g2 > 1e-8f) pos = pos - g * clamp_val(f / g2, -0.006f, 0.006f);
    }
    out_pos = pos;
    out_nrm = nrm3(bunny_sdf::evaluate_torso_shell_grad(pos, gp), dir);
    return true;
}

// =============================================================================
// 5. Outfit Region SDF (cobalt halter bustier + wrapped waist sash)
// =============================================================================
[[nodiscard]] inline float eval_bust_top_y(float t) noexcept {
    static constexpr float kT[6] = {0.00f, 0.16f, 0.34f, 0.56f, 0.80f, 1.00f};
    static constexpr float kY[6] = {1.238f, 1.268f, 1.304f, 1.296f, 1.252f, 1.216f};
    return bunny_sdf::eval_profile(t, kT, kY, 6);
}

[[nodiscard]] inline float eval_bust_bot_y(float t) noexcept {
    return 1.084f + 0.010f * t * t;
}

[[nodiscard]] inline float eval_garment_sdist(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float sx = bunny_sdf::spine_x(p.y);
    const float sz = bunny_sdf::spine_z(p.y);
    const float t = std::fabs(std::atan2(p.x - sx, p.z - sz + 1e-6f));
    const float d_bust = std::fmax(std::fmax(p.y - eval_bust_top_y(t), eval_bust_bot_y(t) - p.y), (t - 1.02f) * 0.12f);
    const float d_sash = std::fmax(p.y - 1.098f, 0.984f - p.y);
    return std::fmin(d_bust, d_sash);
}

// Exact triangle-clipped SDF-offset garment shell (+4.0 mm satin thickness, return flange on every edge)
inline void append_garment_shell(MeshData& m, const MeshData& base, const bunny_sdf::CharacterGeomParams& gp) {
    static constexpr float kShellOffset = 0.0040f;
    auto front_w_of = [](Vec3 p) noexcept -> float {
        return bunny_sdf::smoothstep_f(-0.02f, 0.04f, p.z - bunny_sdf::spine_z(p.y));
    };
    auto make_vert = [&](Vec3 pos, Vec3 nrm, float y_hint) noexcept -> rhi::Vertex3D {
        const Vec3 n = nrm3(nrm, {0.0f, 0.0f, 1.0f});
        const Vec4 col = (y_hint < 1.100f) ? kCobaltDeep : kCobalt;
        return {pos + n * kShellOffset, n, col, {3.0f, front_w_of(pos)}};
    };
    auto interp_boundary = [&](const rhi::Vertex3D& va, float da, const rhi::Vertex3D& vb, float db) noexcept -> rhi::Vertex3D {
        float t0 = 0.0f, t1 = 1.0f, f0 = da;
        for (int it = 0; it < 5; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const Vec3 pm = lerp_v3(va.pos, vb.pos, tm);
            const float am = lerp_f(va.uv.y, vb.uv.y, tm);
            const float fm = eval_garment_sdist(pm, am);
            if ((fm <= 0.0f) == (f0 <= 0.0f)) { t0 = tm; f0 = fm; }
            else { t1 = tm; }
        }
        const float t = (std::fabs(db - da) > 1e-7f) ? (0.5f * (t0 + t1)) : 0.5f;
        Vec3 pos = lerp_v3(va.pos, vb.pos, t);
        Vec3 nrm = nrm3(lerp_v3(va.normal, vb.normal, t), va.normal);
        const float f = bunny_sdf::evaluate_torso_shell_sdf(pos, gp);
        const Vec3 g = bunny_sdf::evaluate_torso_shell_grad(pos, gp);
        const float g2 = dot(g, g);
        if (g2 > 1e-8f) {
            pos = pos - g * clamp_val(f / g2, -0.005f, 0.005f);
            nrm = nrm3(bunny_sdf::evaluate_torso_shell_grad(pos, gp), nrm);
        }
        return make_vert(pos, nrm, pos.y);
    };
    auto push_tri = [&](const rhi::Vertex3D& a, const rhi::Vertex3D& b, const rhi::Vertex3D& c) {
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(a); m.vertices.push_back(b); m.vertices.push_back(c);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
    };
    auto push_flange = [&](const rhi::Vertex3D& ea, const rhi::Vertex3D& eb) {
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        rhi::Vertex3D ia = ea, ib = eb;
        ia.pos = ea.pos - ea.normal * (kShellOffset + 0.0022f);
        ib.pos = eb.pos - eb.normal * (kShellOffset + 0.0022f);
        m.vertices.push_back(ea); m.vertices.push_back(eb); m.vertices.push_back(ib); m.vertices.push_back(ia);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
    };

    const std::size_t ic = base.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const auto& v0 = base.vertices[base.indices[k + 0u]];
        const auto& v1 = base.vertices[base.indices[k + 1u]];
        const auto& v2 = base.vertices[base.indices[k + 2u]];
        if (v0.uv.x < 0.5f || v0.uv.y > 0.45f || v1.uv.y > 0.45f || v2.uv.y > 0.45f) continue;
        if (v0.pos.y < 0.955f || v1.pos.y < 0.955f || v2.pos.y < 0.955f) continue;
        if (v0.pos.y > 1.345f && v1.pos.y > 1.345f && v2.pos.y > 1.345f) continue;

        const float d[3] = {
            eval_garment_sdist(v0.pos, v0.uv.y),
            eval_garment_sdist(v1.pos, v1.uv.y),
            eval_garment_sdist(v2.pos, v2.uv.y)
        };
        const bool in0 = (d[0] <= 0.0f), in1 = (d[1] <= 0.0f), in2 = (d[2] <= 0.0f);
        const int cnt = (in0 ? 1 : 0) + (in1 ? 1 : 0) + (in2 ? 1 : 0);
        if (cnt == 0) continue;
        if (cnt == 3) {
            push_tri(make_vert(v0.pos, v0.normal, v0.pos.y),
                     make_vert(v1.pos, v1.normal, v1.pos.y),
                     make_vert(v2.pos, v2.normal, v2.pos.y));
            continue;
        }
        const rhi::Vertex3D vs[3] = {v0, v1, v2};
        const bool ins[3] = {in0, in1, in2};
        if (cnt == 1) {
            const int r = ins[0] ? 0 : (ins[1] ? 1 : 2);
            const int i0 = r, i1 = (r + 1) % 3, i2 = (r + 2) % 3;
            const auto a = make_vert(vs[i0].pos, vs[i0].normal, vs[i0].pos.y);
            const auto c01 = interp_boundary(vs[i0], d[i0], vs[i1], d[i1]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_tri(a, c01, c02);
            push_flange(c01, c02);
        } else {
            const int oi = !ins[0] ? 0 : (!ins[1] ? 1 : 2);
            const int i0 = (oi + 1) % 3, i1 = (oi + 2) % 3, i2 = oi;
            const auto a = make_vert(vs[i0].pos, vs[i0].normal, vs[i0].pos.y);
            const auto b = make_vert(vs[i1].pos, vs[i1].normal, vs[i1].pos.y);
            const auto c12 = interp_boundary(vs[i1], d[i1], vs[i2], d[i2]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_tri(a, b, c12);
            push_tri(a, c12, c02);
            push_flange(c12, c02);
        }
    }
}

// =============================================================================
// 6. Relaxed Downward Arms + Slim Hands (custom pose for the gown)
// =============================================================================
struct ArmKey {
    Vec3 c;
    float r;
};

[[nodiscard]] inline const std::array<ArmKey, 6>& arm_keys(float side) noexcept {
    static constexpr std::array<ArmKey, 6> kLeft = {{
        {{-0.154f, 1.306f, -0.008f}, 0.0340f},
        {{-0.172f, 1.264f, -0.011f}, 0.0310f},
        {{-0.196f, 1.206f, -0.013f}, 0.0285f},
        {{-0.219f, 1.116f, -0.004f}, 0.0255f},
        {{-0.205f, 1.036f,  0.018f}, 0.0235f},
        {{-0.173f, 0.962f,  0.044f}, 0.0195f}
    }};
    static constexpr std::array<ArmKey, 6> kRight = {{
        {{ 0.158f, 1.308f, -0.004f}, 0.0340f},
        {{ 0.176f, 1.267f,  0.004f}, 0.0310f},
        {{ 0.200f, 1.212f,  0.012f}, 0.0285f},
        {{ 0.223f, 1.120f,  0.020f}, 0.0255f},
        {{ 0.211f, 1.038f,  0.036f}, 0.0235f},
        {{ 0.178f, 0.966f,  0.050f}, 0.0195f}
    }};
    return (side < 0.0f) ? kLeft : kRight;
}

// Sample the relaxed arm centreline at u in [1, 5] (key 1 = inside arm band, key 5 = wrist)
inline void sample_arm(float side, float u, Vec3& out_c, float& out_r) noexcept {
    const auto& k = arm_keys(side);
    const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
    const float t = clamp_val(u - static_cast<float>(i1), 0.0f, 1.0f);
    const int i0 = std::max(0, i1 - 1);
    const int i2 = std::min(5, i1 + 1);
    const int i3 = std::min(5, i1 + 2);
    out_c = bunny_sdf::catmull_rom(k[i0].c, k[i1].c, k[i2].c, k[i3].c, t);
    out_r = bunny_sdf::catmull_rom_f(k[i0].r, k[i1].r, k[i2].r, k[i3].r, t);
}

inline constexpr int kArmRings = 26;

inline void sample_arm_rings(float side, std::array<Vec3, kArmRings + 1>& centers, std::array<float, kArmRings + 1>& rads) noexcept {
    for (int r = 0; r <= kArmRings; ++r) {
        const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kArmRings));
        sample_arm(side, u, centers[r], rads[r]);
    }
}

inline void append_arm_tube(MeshData& m, float side) {
    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = kArmRings;
    const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
    std::array<Vec3, kRings + 1> centers{};
    std::array<float, kRings + 1> rads{};
    sample_arm_rings(side, centers, rads);
    Vec3 prev_t = nrm3(centers[1] - centers[0], {0.0f, -1.0f, 0.0f});
    Vec3 frame_u = nrm3(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
    Vec3 frame_v = nrm3(cross(prev_t, frame_u), {0.0f, 0.0f, 1.0f});
    for (int r = 0; r <= kRings; ++r) {
        const Vec3 tang = nrm3(centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
        frame_u = nrm3(frame_u - tang * dot(frame_u, tang), frame_u);
        frame_v = nrm3(cross(tang, frame_u), frame_v);
        prev_t = tang;
        for (int s = 0; s <= kRadialSegs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
            const Vec3 nrm{frame_u * std::cos(ang) + frame_v * std::sin(ang)};
            m.vertices.push_back({centers[r] + nrm * rads[r], nrm, kSkin, {1.0f, 1.0f}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
    for (int r = 0; r < kRings; ++r) {
        for (int s = 0; s < kRadialSegs; ++s) {
            const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

inline void append_relaxed_hand(MeshData& m, float side, Vec3 wrist) {
    const std::size_t sh = m.vertices.size();
    auto mx = [side](float xl) noexcept -> float { return xl * (-side); }; // xl = original left-arm value
    const Vec3 palm_mid{mx(-0.157f), 0.922f, 0.062f};
    m.add_ellipsoid(palm_mid, {0.015f, 0.034f, 0.025f}, 6, 8, kSkin, 0.28f, side * 0.30f, -side * 0.32f);
    m.add_tapered_limb(wrist, palm_mid, 0.018f, 0.016f, 8, kSkin, true);

    const float fz[4]   = {0.078f, 0.068f, 0.056f, 0.045f};
    const float flen[4] = {0.052f, 0.058f, 0.053f, 0.042f};
    const float frad[4] = {0.0062f, 0.0064f, 0.0060f, 0.0052f};
    for (int fi = 0; fi < 4; ++fi) {
        const Vec3 k0{side * 0.150f, 0.896f, fz[fi]};
        const Vec3 k1{side * 0.136f, 0.896f - flen[fi] * 0.56f, fz[fi] + 0.006f};
        const Vec3 k2{side * 0.125f, 0.896f - flen[fi], fz[fi] + 0.002f};
        m.add_tapered_limb(k0, k1, frad[fi], frad[fi] * 0.82f, 6, kSkin, true);
        m.add_tapered_limb(k1, k2, frad[fi] * 0.82f, frad[fi] * 0.52f, 6, kSkin, true);
    }
    const Vec3 t0{side * 0.156f, 0.930f, 0.066f};
    const Vec3 t1{side * 0.146f, 0.908f, 0.086f};
    const Vec3 t2{side * 0.136f, 0.892f, 0.093f};
    m.add_tapered_limb(t0, t1, 0.0072f, 0.0056f, 6, kSkin, true);
    m.add_tapered_limb(t1, t2, 0.0056f, 0.0042f, 6, kSkin, true);
    bunny_sdf::tag_accessory_range(m, sh, 0.16f);
}

// Sheer detached sleeve: flared tube hugging the arm centreline + gold arm band + tassels
inline void append_sheer_sleeve(MeshData& m, float side) {
    std::array<Vec3, kArmRings + 1> arm_c{};
    std::array<float, kArmRings + 1> arm_r{};
    sample_arm_rings(side, arm_c, arm_r);

    // Sleeve runs from u ~ 1.24 (tucked under the arm band) down to the wrist (last ring)
    const int first = 3, last = kArmRings;
    std::vector<Vec3> sp;
    std::vector<float> sr;
    for (int r = first; r <= last; ++r) {
        const float t = static_cast<float>(r - first) / static_cast<float>(last - first);
        sp.push_back(arm_c[r]);
        sr.push_back(arm_r[r] + 0.0055f + 0.030f * std::pow(bunny_sdf::smoothstep_f(0.62f, 1.0f, t), 1.6f));
    }
    append_tube(m, sp, sr, 20, kCobaltLite, 0.50f, 0.0f, false, false);

    // Gold wrist cuff ring + sheer hem ring
    append_axis_ring(m, sp.back(), sp.back() - sp[sp.size() - 2u], sr.back() + 0.001f, 0.0045f, kGold, 0.86f, 26);

    // Upper-arm band (conceals SDF deltoid -> parametric arm join, mirrors original band placement)
    const auto& k = arm_keys(side);
    const Vec3 b0 = lerp_v3(k[1].c, k[2].c, 0.39f);
    const Vec3 b1 = lerp_v3(k[1].c, k[2].c, 0.57f);
    const Vec3 ax = nrm3(b1 - b0, {0.0f, -1.0f, 0.0f});
    append_tube(m, {b0, b1}, {0.0378f, 0.0358f}, 20, kCobaltDeep, 0.50f, 0.0f, true, true);
    append_axis_ring(m, b0, ax, 0.0382f, 0.0042f, kGold, 0.86f, 26);
    append_axis_ring(m, b1, ax, 0.0362f, 0.0042f, kGold, 0.86f, 26);

    // Ornament + two silk tassels on the outer side of the band
    const Vec3 out_dir = nrm3({side * 1.0f, 0.0f, 0.25f}, {side, 0.0f, 0.0f});
    const Vec3 oc = 0.5f * (b0 + b1) + out_dir * 0.036f;
    append_flower(m, oc, out_dir, 0.019f, kCobaltLite, 0.55f, kGem, kGold);
    append_tassel(m, oc + Vec3{0.0f, -0.014f, 0.0f}, 0.105f, 0.0075f, kTassel, kGold, out_dir.x * 0.012f, out_dir.z * 0.012f);
    append_tassel(m, oc + Vec3{side * -0.020f, -0.016f, -0.012f}, 0.072f, 0.0062f, kTassel, kGold, side * -0.004f, -0.004f);
}

// =============================================================================
// 7. Cobalt Stiletto Pumps (planted cleanly on y = 0 with gold sole)
// =============================================================================
inline void append_azure_heels(MeshData& m) {
    const Vec4 shoe{0.095f, 0.145f, 0.520f, 1.0f};
    const Vec4 sole{0.840f, 0.680f, 0.330f, 1.0f};
    const Vec3 ankles[2] = {{-0.076f, 0.0f, -0.014f}, {0.088f, 0.0f, 0.002f}};
    const float yaws[2] = {-0.05f, 0.16f};
    for (int fi = 0; fi < 2; ++fi) {
        const Vec3 base = ankles[fi];
        const float yaw = yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };
        const std::size_t s_shoe = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.030f, 0.066f}), {0.031f, 0.023f, 0.066f}, 6, 10, shoe, 0.16f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.082f, -0.014f}), {0.029f, 0.030f, 0.030f}, 6, 8, shoe, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.076f, -0.008f}), tf({0.0f, 0.024f, 0.058f}), 0.022f, 0.026f, 8, shoe, true);
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.028f}), tf({0.0f, 0.082f, -0.016f}), 0.007f, 0.014f, 6, shoe, true);
        bunny_sdf::tag_accessory_range(m, s_shoe, 0.92f);

        const std::size_t s_sole = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.009f, 0.062f}), {0.027f, 0.007f, 0.056f}, 5, 8, sole, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.060f, -0.012f}), tf({0.0f, 0.012f, 0.044f}), 0.017f, 0.020f, 6, sole, true);
        bunny_sdf::tag_accessory_range(m, s_sole, 0.72f);

        // Gold toe-cap buckle accent
        const std::size_t s_buck = m.vertices.size();
        add_ellipsoid_axes(m, tf({0.0f, 0.058f, 0.060f}), {0.019f, 0.0f, 0.0f}, {0.0f, 0.006f, 0.0f}, {0.0f, 0.0f, 0.010f},
                           4, 10, kGold, 0.88f);
        bunny_sdf::tag_accessory_range(m, s_buck, 0.88f);
    }
}

// =============================================================================
// 8. Long Flowing Cobalt Skirt with High Side Slits (front + back panels)
// =============================================================================
[[nodiscard]] inline float skirt_slit_half_angle(float y) noexcept {
    // High hip slit: closed under the sash, opening wide over the outer thigh
    static constexpr int kN = 7;
    static constexpr float kYs[kN] = {0.165f, 0.450f, 0.700f, 0.820f, 0.900f, 0.955f, 1.000f};
    static constexpr float kSl[kN] = {0.620f, 0.660f, 0.760f, 0.820f, 0.620f, 0.070f, 0.020f};
    return bunny_sdf::eval_profile(y, kYs, kSl, kN);
}

inline void append_skirt(MeshData& m) {
    static constexpr int kY = 11;
    static constexpr float kYs[kY]  = {0.165f, 0.340f, 0.520f, 0.700f, 0.820f, 0.875f, 0.935f, 0.972f, 0.986f, 1.035f, 1.095f};
    static constexpr float kRx[kY]  = {0.262f, 0.240f, 0.224f, 0.214f, 0.222f, 0.214f, 0.186f, 0.132f, 0.076f, 0.062f, 0.070f};
    static constexpr float kRzf[kY] = {0.190f, 0.170f, 0.152f, 0.138f, 0.132f, 0.120f, 0.104f, 0.088f, 0.056f, 0.052f, 0.058f};
    static constexpr float kRzb[kY] = {0.192f, 0.174f, 0.156f, 0.144f, 0.190f, 0.202f, 0.162f, 0.112f, 0.060f, 0.054f, 0.060f};

    struct Prof { float rx, rzf, rzb; };
    auto prof = [](float y) noexcept -> Prof {
        return {bunny_sdf::eval_profile(y, kYs, kRx, kY),
                bunny_sdf::eval_profile(y, kYs, kRzf, kY),
                bunny_sdf::eval_profile(y, kYs, kRzb, kY)};
    };
    // Shared skirt surface: soft vertical satin pleats growing toward the hem
    auto fold_at = [](float theta, float y, bool front, float v_hint) noexcept -> float {
        const float v = clamp_val((v_hint >= 0.0f) ? v_hint : (1.095f - y) / 0.930f, 0.0f, 1.0f);
        const float w = bunny_sdf::smoothstep_f(0.35f, 1.0f, v) * 0.5f * (1.0f + std::cos(theta * 5.0f + (front ? 0.0f : 1.2f)));
        return 1.0f + 0.016f * w;
    };
    auto point = [&](float theta, float y, float radial_scale, bool front, float v_hint) noexcept -> Vec3 {
        const Prof pr = prof(y);
        const float sx = bunny_sdf::spine_x(y);
        const float sz = bunny_sdf::spine_z(y);
        const float ct = std::cos(theta);
        const float rz = lerp_f(pr.rzb, pr.rzf, bunny_sdf::smoothstep_f(-0.03f, 0.03f, ct));
        const float rs = radial_scale * fold_at(theta, y, front, v_hint);
        return {sx + std::sin(theta) * pr.rx * rs, y, sz + ct * rz * rs};
    };
    auto hem_lift_at = [](float u) noexcept -> float {
        return 0.020f * std::fabs(u - 0.5f) * 2.0f;
    };

    for (int panel = 0; panel < 2; ++panel) {
        const bool front = (panel == 0);
        auto pos_fn = [&](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(1.095f, 0.165f, v);
            const float slit = skirt_slit_half_angle(y);
            const float a0 = front ? (-0.5f * kPi + slit) : (0.5f * kPi + slit);
            const float a1 = front ? ( 0.5f * kPi - slit) : (1.5f * kPi - slit);
            const float theta = lerp_f(a0, a1, u);
            Vec3 p = point(theta, y, 1.0f, front, v);
            p.y += hem_lift_at(u) * bunny_sdf::smoothstep_f(0.86f, 1.0f, v);
            return p;
        };
        auto center_fn = [](float v) noexcept -> Vec3 {
            const float y = lerp_f(1.095f, 0.165f, v);
            return {bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y)};
        };
        append_thick_patch(m, 44, 30, 0.0035f, pos_fn, center_fn,
                           kCobalt, 3.0f, false,
                           kCobaltLite, 0.42f,
                           kGold, 0.80f,
                           true, true, false, true);
    }

    // Gold hem piping following the exact hem curve of both panels
    auto hem_piping = [&](bool front) {
        const int n = 56;
        std::vector<Vec3> pts;
        for (int i = 0; i <= n; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(n);
            const float y_hem = 0.167f + hem_lift_at(u);
            const float slit = skirt_slit_half_angle(0.165f);
            const float a0 = front ? (-0.5f * kPi + slit) : (0.5f * kPi + slit);
            const float a1 = front ? ( 0.5f * kPi - slit) : (1.5f * kPi - slit);
            const float theta = lerp_f(a0, a1, u);
            Vec3 p = point(theta, y_hem, 1.004f, front, 1.0f);
            pts.push_back(p);
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0062f), 8, kGold, 0.86f, 0.0f, true, true);
    };
    hem_piping(true);
    hem_piping(false);

    // Gold piping along all four slit edges (hip top -> hem)
    for (int panel = 0; panel < 2; ++panel) {
        const bool front = (panel == 0);
        for (int edge = 0; edge < 2; ++edge) {
            const float tbase = (panel == 0) ? ((edge == 0) ? -0.5f * kPi : 0.5f * kPi)
                                             : ((edge == 0) ? 0.5f * kPi : 1.5f * kPi);
            const float sgn = (edge == 0) ? 1.0f : -1.0f;
            std::vector<Vec3> pts;
            const int n = 26;
            for (int i = 0; i <= n; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(n);
                const float y = lerp_f(0.930f, 0.185f, t);
                const float slit = skirt_slit_half_angle(y);
                const float theta = tbase + sgn * slit;
                const float v_hint = clamp_val((1.095f - y) / 0.930f, 0.0f, 1.0f);
                pts.push_back(point(theta, y, 1.006f, front, v_hint));
            }
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0056f), 8, kGold, 0.86f, 0.0f, true, true);
        }
    }
}

// =============================================================================
// 9. Chin-Length Dark Chestnut Bob + Straight Fringe + Face-Framing Locks
// =============================================================================
inline void append_bob_hair(MeshData& m, float hx, float hz) {
    // --- 9a. Smooth thick bob bell (crown -> jaw-length hem), open at the face window ---
    // v-profile keys: v, y, rx, rz
    static constexpr float kV[6]  = {0.00f, 0.12f, 0.30f, 0.55f, 0.80f, 1.00f};
    static constexpr float kHy[6] = {1.690f, 1.664f, 1.620f, 1.548f, 1.482f, 1.441f};
    static constexpr float kRx[6] = {0.030f, 0.086f, 0.110f, 0.119f, 0.121f, 0.116f};
    static constexpr float kRz[6] = {0.032f, 0.088f, 0.113f, 0.118f, 0.114f, 0.111f};
    static constexpr float kGap[6] = {0.05f, 0.62f, 1.08f, 1.20f, 1.14f, 1.10f};
    const float ccx = hx;
    const float ccz = hz + 0.004f;

    auto hair_pos = [&](float u, float v) noexcept -> Vec3 {
        const float y = bunny_sdf::eval_profile(v, kV, kHy, 6);
        const float rx = bunny_sdf::eval_profile(v, kV, kRx, 6);
        const float rz = bunny_sdf::eval_profile(v, kV, kRz, 6);
        const float gap = bunny_sdf::eval_profile(v, kV, kGap, 6);
        const float theta = lerp_f(gap, kTwoPi - gap, u);
        // Gentle bob-end outward "bounce" for the last 20% of the length
        const float bounce = 1.0f + 0.035f * std::sin(clamp_val((v - 0.72f) / 0.28f, 0.0f, 1.0f) * kPi) * (1.0f - 0.55f * bunny_sdf::smoothstep_f(0.90f, 1.0f, v));
        return {ccx + std::sin(theta) * rx * bounce, y, ccz + std::cos(theta) * rz * bounce};
    };
    auto hair_center = [&](float v) noexcept -> Vec3 {
        const float y = bunny_sdf::eval_profile(v, kV, kHy, 6);
        return {ccx, y - 0.020f, ccz};
    };
    append_thick_patch(m, 44, 26, 0.014f, hair_pos, hair_center,
                       kHairRoot, 2.0f, true,
                       kHairTip, 0.40f,
                       kHairTip, 0.40f,
                       false, false, true, true);
    // Crown dome plugging the top opening (keeps the silhouette a single closed bob crown)
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({ccx, 1.664f, ccz - 0.002f}, {0.072f, 0.030f, 0.076f}, 8, 16, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {2.0f, clamp_val((1.70f - m.vertices[i].pos.y) / 0.22f, 0.0f, 1.0f)};
        }
    }

    // --- 9b. Full layered straight fringe (13 slim overlapping wisps ending above the brows) ---
    struct BangSpec { float x0, y0, z0; float x1, y1, z1; float x2, y2, z2; float x3, y3, z3; float w0, w1, w2, th; };
    const BangSpec bangs[15] = {
        // centre-bridge wisps (softly staggered around the nose bridge)
        { 0.002f, 1.652f, 0.040f,  0.004f, 1.634f, 0.090f,  0.002f, 1.598f, 0.106f, -0.002f, 1.572f, 0.105f, 0.0130f, 0.0120f, 0.0014f, 0.0042f},
        {-0.011f, 1.652f, 0.039f, -0.014f, 1.633f, 0.089f, -0.012f, 1.594f, 0.106f, -0.009f, 1.581f, 0.104f, 0.0135f, 0.0125f, 0.0014f, 0.0042f},
        { 0.015f, 1.652f, 0.039f,  0.018f, 1.633f, 0.089f,  0.016f, 1.596f, 0.106f,  0.013f, 1.577f, 0.104f, 0.0135f, 0.0125f, 0.0014f, 0.0042f},
        // inner brow-framing locks
        {-0.025f, 1.650f, 0.037f, -0.031f, 1.630f, 0.087f, -0.028f, 1.592f, 0.104f, -0.023f, 1.568f, 0.103f, 0.0150f, 0.0138f, 0.0016f, 0.0044f},
        { 0.029f, 1.650f, 0.037f,  0.035f, 1.630f, 0.087f,  0.032f, 1.594f, 0.104f,  0.027f, 1.585f, 0.102f, 0.0150f, 0.0138f, 0.0016f, 0.0044f},
        {-0.040f, 1.648f, 0.035f, -0.049f, 1.627f, 0.085f, -0.046f, 1.590f, 0.102f, -0.040f, 1.586f, 0.100f, 0.0160f, 0.0145f, 0.0017f, 0.0046f},
        { 0.043f, 1.648f, 0.035f,  0.052f, 1.627f, 0.085f,  0.050f, 1.588f, 0.102f,  0.044f, 1.573f, 0.100f, 0.0160f, 0.0145f, 0.0017f, 0.0046f},
        // mid outer locks sweeping over outer brows
        {-0.055f, 1.645f, 0.030f, -0.067f, 1.622f, 0.080f, -0.066f, 1.584f, 0.097f, -0.059f, 1.567f, 0.095f, 0.0168f, 0.0152f, 0.0018f, 0.0048f},
        { 0.058f, 1.645f, 0.030f,  0.070f, 1.622f, 0.080f,  0.070f, 1.586f, 0.097f,  0.063f, 1.571f, 0.095f, 0.0168f, 0.0152f, 0.0018f, 0.0048f},
        // temple locks cascading in front of the ears toward the jaw (bob face-framing)
        {-0.069f, 1.642f, 0.024f, -0.086f, 1.614f, 0.072f, -0.090f, 1.560f, 0.090f, -0.082f, 1.514f, 0.089f, 0.0180f, 0.0165f, 0.0020f, 0.0052f},
        { 0.072f, 1.642f, 0.024f,  0.088f, 1.614f, 0.072f,  0.092f, 1.564f, 0.090f,  0.084f, 1.522f, 0.089f, 0.0180f, 0.0165f, 0.0020f, 0.0052f},
        {-0.079f, 1.640f, 0.016f, -0.100f, 1.606f, 0.064f, -0.104f, 1.530f, 0.080f, -0.096f, 1.462f, 0.080f, 0.0195f, 0.0180f, 0.0024f, 0.0056f},
        { 0.079f, 1.640f, 0.016f,  0.100f, 1.606f, 0.064f,  0.104f, 1.534f, 0.080f,  0.096f, 1.466f, 0.080f, 0.0195f, 0.0180f, 0.0024f, 0.0056f},
        // temple-corner fill wisps closing the forehead corners
        {-0.088f, 1.638f, 0.008f, -0.106f, 1.596f, 0.054f, -0.108f, 1.540f, 0.072f, -0.100f, 1.494f, 0.074f, 0.0215f, 0.0195f, 0.0026f, 0.0056f},
        { 0.088f, 1.638f, 0.008f,  0.106f, 1.596f, 0.054f,  0.108f, 1.544f, 0.072f,  0.100f, 1.498f, 0.074f, 0.0215f, 0.0195f, 0.0026f, 0.0056f},
    };
    for (const auto& b : bangs) {
        const Vec3 out_h = nrm3({b.x2 * 1.3f, 0.24f, 1.0f}, {0.0f, 0.0f, 1.0f});
        bunny_head::add_hair_ribbon(m,
            {hx + b.x0, b.y0, hz + b.z0},
            {hx + b.x1, b.y1, hz + b.z1},
            {hx + b.x2, b.y2, hz + b.z2},
            {hx + b.x3, b.y3, hz + b.z3},
            out_h, b.w0, b.w1, b.w2, b.th, 10, kHairRoot, kHairTip);
    }

    // --- 9c. Inner cheek-hugging side locks (soft jaw-length curve) ---
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 out_s = nrm3({sx * 0.90f, 0.04f, 0.45f}, {sx, 0.0f, 0.0f});
        bunny_head::add_hair_ribbon(m,
            {hx + sx * 0.086f, 1.630f, hz + 0.030f},
            {hx + sx * 0.104f, 1.565f, hz + 0.058f},
            {hx + sx * 0.100f, 1.500f, hz + 0.068f},
            {hx + sx * 0.082f, 1.458f, hz + 0.062f},
            out_s, 0.019f, 0.018f, 0.0026f, 0.0060f, 12, kHairRoot, kHairTip);
    }

    // --- 9d. Surface strand accents lying over the bob shell for glossy strand separation ---
    struct StrandSpec { float th; float y1, y2, y3; float w0, w1; };
    const StrandSpec strands[10] = {
        { 1.25f, 1.640f, 1.560f, 1.452f, 0.020f, 0.030f},
        { 1.62f, 1.648f, 1.560f, 1.446f, 0.022f, 0.032f},
        { 2.00f, 1.652f, 1.560f, 1.444f, 0.024f, 0.034f},
        { 2.36f, 1.652f, 1.560f, 1.442f, 0.024f, 0.034f},
        { 2.70f, 1.650f, 1.560f, 1.442f, 0.024f, 0.034f},
        { 3.05f, 1.650f, 1.560f, 1.444f, 0.024f, 0.034f},
        { 3.40f, 1.652f, 1.560f, 1.446f, 0.024f, 0.032f},
        { 3.78f, 1.650f, 1.560f, 1.448f, 0.022f, 0.030f},
        { 4.16f, 1.642f, 1.560f, 1.452f, 0.020f, 0.030f},
        { 4.55f, 1.636f, 1.556f, 1.456f, 0.018f, 0.028f},
    };
    for (const auto& s : strands) {
        const float dx = std::sin(s.th), dz = std::cos(s.th);
        const Vec3 out_h = nrm3({dx, 0.10f, dz}, {0.0f, 0.0f, 1.0f});
        auto at = [&](float y, float r) noexcept -> Vec3 { return {hx + dx * r, y, hz + 0.004f + dz * r}; };
        bunny_head::add_hair_ribbon(m,
            at(1.672f, 0.052f),
            {hx + dx * 0.105f, s.y1, hz + 0.004f + dz * 0.105f},
            at(s.y2, 0.122f),
            at(s.y3, 0.111f),
            out_h, s.w0, s.w1, 0.004f, 0.0075f, 12, kHairRoot, kHairTip);
    }
}

// =============================================================================
// 10. Hair Flower (character-left / +X), Dangling Tassels & Tassel Earrings
// =============================================================================
inline void append_hair_ornament_and_earrings(MeshData& m, float hx, float hz) {
    // --- 10a. Sapphire-enamel flower with gold filigree backing on the +X temple ---
    const Vec3 n_side = nrm3({0.86f, 0.34f, 0.38f}, {1.0f, 0.0f, 0.0f});
    const Vec3 fc{hx + 0.118f, 1.636f, hz + 0.036f};
    append_flower(m, fc, n_side, 0.044f, kCobaltLite, 0.60f, kGem, kGold);

    // Gold filigree fan blades behind the flower (3 slim gold leaves)
    {
        const Vec3 up = nrm3({-0.48f, 1.0f, 0.10f}, {0.0f, 1.0f, 0.0f});
        const Vec3 fw = nrm3({0.42f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f});
        for (int k = 0; k < 3; ++k) {
            const float a = (static_cast<float>(k) - 1.0f) * 0.52f;
            const Vec3 rd = nrm3(up * std::cos(a) + fw * std::sin(a), up);
            const Vec3 sd = nrm3(cross(n_side, rd), {0.0f, 0.0f, 1.0f});
            add_ellipsoid_axes(m, fc + rd * 0.040f - n_side * 0.010f, rd * 0.030f, sd * 0.012f, n_side * 0.006f,
                               4, 8, kGold, 0.86f);
        }
        // Long gilt hairpin passing behind the flower
        const Vec3 pin_a = fc + nrm3({0.55f, 0.62f, -0.30f}, {0.6f, 0.6f, 0.0f}) * 0.060f - n_side * 0.012f;
        const Vec3 pin_b = fc + nrm3({-0.70f, -0.30f, -0.36f}, {-0.7f, -0.3f, 0.0f}) * 0.085f - n_side * 0.012f;
        m.add_tapered_limb(pin_a, pin_b, 0.0042f, 0.0028f, 6, kGold, true);
        add_bead(m, pin_a, 0.0075f, kGoldHi, 0.92f);
    }

    // --- 10b. Two dangling gold-bead strands + silk tassels below the ornament ---
    {
        const Vec3 d0 = fc + Vec3{0.010f, -0.036f, 0.008f};
        const float chain_y[3] = {0.030f, 0.052f, 0.074f};
        for (int i = 0; i < 3; ++i) {
            add_bead(m, d0 + Vec3{0.002f * i, -chain_y[i], 0.0f}, 0.0058f - 0.0006f * i, kGoldHi, 0.92f);
        }
        append_tassel(m, d0 + Vec3{0.008f, -0.098f, 0.0f}, 0.100f, 0.0088f, kTassel, kGold, 0.002f, 0.006f);
    }
    {
        const Vec3 d1 = fc + Vec3{-0.026f, -0.030f, -0.018f};
        add_bead(m, d1 + Vec3{0.0f, -0.026f, 0.0f}, 0.0052f, kGoldHi, 0.92f);
        append_tassel(m, d1 + Vec3{0.0f, -0.060f, 0.0f}, 0.078f, 0.0068f, kTassel, kGold, 0.0f, -0.004f);
    }

    // --- 10c. Tassel earrings (emerge just below the bob hem on both sides) ---
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 stud{hx + sx * 0.106f, 1.436f, hz + 0.058f};
        add_bead(m, stud, 0.0058f, kGoldHi, 0.92f);
        add_bead(m, stud + Vec3{0.0f, -0.020f, 0.0f}, 0.0046f, kGold, 0.90f);
        append_tassel(m, stud + Vec3{0.0f, -0.048f, 0.0f}, 0.062f, 0.0066f, kTassel, kGold, sx * 0.004f, 0.004f);
    }
}

// =============================================================================
// 11. Collar, Halter Straps, Gold Trim Piping, Waist / Back / Hip Ornaments
// =============================================================================
inline void append_collar_and_straps(MeshData& m, const bunny_sdf::CharacterGeomParams& gp) {
    const float ny0 = 1.372f, ny1 = 1.428f;
    const float nx = bunny_sdf::spine_x(1.40f), nz = bunny_sdf::spine_z(1.40f);
    const float r0 = 0.0562f, r1 = 0.0505f;

    // Mandarin stand collar (NPR satin shell channel) — slight front slit overlap look
    {
        const std::size_t cs = m.vertices.size();
        m.add_cylinder_y({nx, ny0, nz}, r0, r1, ny1 - ny0, 36, kCobalt);
        for (std::size_t i = cs; i < m.vertices.size(); ++i) {
            const float fw = bunny_sdf::smoothstep_f(-0.02f, 0.04f, m.vertices[i].pos.z - nz);
            m.vertices[i].uv = {3.0f, fw};
        }
        // gold rim at the collar top + bottom
        append_y_ring(m, {nx, ny1 + 0.0015f, nz}, r1 + 0.0016f, r1 + 0.0016f, 0.0046f, kGold, 0.86f, 44);
        append_y_ring(m, {nx, ny0 + 0.004f, nz}, r0 + 0.0022f, r0 + 0.0022f, 0.0042f, kGold, 0.86f, 44);
        // gold cloud-embroidery bands on the collar front sides
        for (float sx : {-1.0f, 1.0f}) {
            add_ellipsoid_axes(m, {nx + sx * 0.028f, 1.400f, nz + r0 * 0.86f},
                               {0.014f, 0.0f, 0.0f}, {0.0f, 0.008f, 0.0f}, {0.0f, 0.0f, 0.005f},
                               4, 8, kGold, 0.84f);
        }
    }

    // Throat clasp: gold filigree knot + sapphire + small drop
    {
        const Vec3 cc{nx, 1.402f, nz + 0.058f};
        append_flower(m, cc, {0.0f, 0.10f, 1.0f}, 0.022f, kCobaltLite, 0.6f, kGem, kGold);
        add_bead(m, cc + Vec3{0.0f, -0.036f, 0.004f}, 0.0052f, kGem, 0.95f);
        append_tassel(m, cc + Vec3{0.0f, -0.052f, 0.006f}, 0.052f, 0.0058f, kTassel, kGold, 0.0f, 0.0f);
    }

    // Halter straps: collar front -> bust top peaks (projected snug on the chest)
    for (float sx : {-1.0f, 1.0f}) {
        std::vector<Vec3> pts;
        const int n = 12;
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float theta = sx * lerp_f(0.10f, 0.42f, t);
            const float y = lerp_f(1.398f, eval_bust_top_y(0.42f) - 0.004f, t);
            Vec3 pp{}, nn{};
            if (project_torso_point(theta, y, 0.008f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            std::vector<float> rads(pts.size());
            for (std::size_t i = 0; i < pts.size(); ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(pts.size() - 1u);
                rads[i] = lerp_f(0.0092f, 0.0070f, t);
            }
            append_tube(m, pts, rads, 10, kCobalt, 0.55f, 3.0f, true, true);
        }
    }

    // Back halter strap: collar back -> back waist sash (snug along spine)
    {
        std::vector<Vec3> pts;
        const int n = 22;
        for (int i = 0; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float y = lerp_f(1.398f, 1.070f, t);
            Vec3 pp{}, nn{};
            if (project_torso_point(kPi, y, 0.008f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            std::vector<float> rads(pts.size());
            for (std::size_t i = 0; i < pts.size(); ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(pts.size() - 1u);
                rads[i] = lerp_f(0.0090f, 0.0105f, t);
            }
            append_tube(m, pts, rads, 10, kCobalt, 0.55f, 3.0f, true, true);
        }
    }
}

inline void append_gold_trim_and_ornaments(MeshData& m, const bunny_sdf::CharacterGeomParams& gp) {
    // --- 11a. Gold piping along the bust neckline (heart-shaped plunge) ---
    {
        const int n = 84;
        std::vector<Vec3> pts;
        for (int i = 0; i <= n; ++i) {
            const float th = lerp_f(-1.02f, 1.02f, static_cast<float>(i) / static_cast<float>(n));
            const float y = eval_bust_top_y(std::fabs(th));
            Vec3 pp{}, nn{};
            if (project_torso_point(th, y, 0.0052f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0052f), 8, kGold, 0.86f, 0.0f, true, true);
        }
    }
    // Secondary delicate lace-line piping 14 mm under the neckline
    {
        const int n = 84;
        std::vector<Vec3> pts;
        for (int i = 0; i <= n; ++i) {
            const float th = lerp_f(-0.98f, 0.98f, static_cast<float>(i) / static_cast<float>(n));
            const float y = eval_bust_top_y(std::fabs(th)) - 0.016f;
            Vec3 pp{}, nn{};
            if (project_torso_point(th, y, 0.0052f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0030f), 6, kGold, 0.86f, 0.0f, true, true);
        }
    }

    // --- 11b. Waist sash gold rings (top + bottom edges) ---
    for (float yy : {1.092f, 0.990f}) {
        std::vector<Vec3> pts;
        const int n = 72;
        for (int i = 0; i <= n; ++i) {
            const float th = kTwoPi * (static_cast<float>(i) / static_cast<float>(n));
            Vec3 pp{}, nn{};
            if (project_torso_point(th, yy, 0.0046f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0052f), 8, kGold, 0.86f, 0.0f, false, false);
        }
    }
    // Decorative gold lozenges on the sash (sides & front quarters)
    for (float th : {-0.55f, 0.55f, -1.30f, 1.30f, 2.40f, -2.40f}) {
        Vec3 pp{}, nn{};
        if (project_torso_point(th, 1.042f, 0.0060f, gp, pp, nn)) {
            add_ellipsoid_axes(m, pp, {0.014f, 0.0f, 0.0f}, {0.0f, 0.010f, 0.0f}, nn * 0.005f, 4, 8, kGold, 0.86f);
            add_bead(m, pp + nn * 0.006f, 0.0050f, kGem, 0.95f);
        }
    }

    // --- 11c. Waist front centre ornament + long silk tassel ---
    {
        Vec3 pp{}, nn{};
        if (project_torso_point(0.0f, 1.042f, 0.0075f, gp, pp, nn)) {
            append_flower(m, pp, nn, 0.036f, kCobaltLite, 0.58f, kGem, kGold);
            append_tassel(m, pp + Vec3{0.0f, -0.046f, 0.006f}, 0.170f, 0.0115f, kTassel, kGold, 0.004f, 0.036f);
            append_tassel(m, pp + Vec3{-0.036f, -0.034f, 0.002f}, 0.088f, 0.0072f, kTassel, kGold, -0.004f, 0.030f);
            append_tassel(m, pp + Vec3{ 0.036f, -0.034f, 0.002f}, 0.088f, 0.0072f, kTassel, kGold,  0.004f, 0.030f);
        }
    }

    // --- 11d. Back sash bow + tassels ---
    {
        Vec3 pp{}, nn{};
        if (project_torso_point(kPi, 1.046f, 0.0080f, gp, pp, nn)) {
            // two satin bow loops
            for (float sx : {-1.0f, 1.0f}) {
                add_ellipsoid_axes(m, pp + Vec3{sx * 0.046f, 0.008f, -0.008f},
                                   {0.044f, sx * 0.010f, -0.006f}, {sx * 0.006f, 0.026f, 0.0f}, nn * 0.016f,
                                   5, 10, kCobalt, 0.62f);
                add_ellipsoid_axes(m, pp + Vec3{sx * 0.030f, -0.040f, -0.006f},
                                   {0.018f, sx * 0.020f, -0.004f}, {sx * 0.014f, -0.050f, 0.0f}, nn * 0.010f,
                                   4, 8, kCobaltDeep, 0.55f);
            }
            append_flower(m, pp + nn * 0.010f, nn, 0.026f, kCobaltLite, 0.58f, kGem, kGold);
            append_tassel(m, pp + Vec3{0.0f, -0.058f, -0.012f}, 0.150f, 0.0100f, kTassel, kGold, 0.0f, -0.046f);
        }
    }

    // --- 11e. Front skirt drop ornament (gold knot + gem at the front panel top) ---
    {
        const float y0 = 0.900f;
        const float sx = bunny_sdf::spine_x(y0), sz = bunny_sdf::spine_z(y0);
        const Vec3 c{sx, y0, sz + 0.106f};
        append_flower(m, c, {0.0f, 0.05f, 1.0f}, 0.040f, kCobaltLite, 0.58f, kGem, kGold);
        append_tassel(m, c + Vec3{0.0f, -0.050f, 0.008f}, 0.230f, 0.0125f, kTassel, kGold, 0.0f, 0.036f);
        append_tassel(m, c + Vec3{-0.044f, -0.034f, 0.004f}, 0.110f, 0.0078f, kTassel, kGold, 0.0f, 0.030f);
        append_tassel(m, c + Vec3{ 0.044f, -0.034f, 0.004f}, 0.110f, 0.0078f, kTassel, kGold, 0.0f, 0.030f);
        // gold chain from the waist sash down to the knot
        m.add_tapered_limb({sx, 0.992f, sz + 0.070f}, {sx, 0.940f, sz + 0.100f}, 0.0045f, 0.0040f, 6, kGold, true);
    }

    // --- 11f. Hip slit-top ornaments on both sides ---
    for (float sx : {-1.0f, 1.0f}) {
        const float y0 = 0.905f;
        const float cx = bunny_sdf::spine_x(y0) + sx * 0.168f;
        const float cz = bunny_sdf::spine_z(y0) + 0.020f;
        const Vec3 c{cx, y0, cz};
        append_flower(m, c, {sx * 0.90f, 0.12f, 0.42f}, 0.032f, kCobaltLite, 0.58f, kGem, kGold);
        append_tassel(m, c + Vec3{sx * 0.012f, -0.040f, 0.004f}, 0.180f, 0.0105f, kTassel, kGold, sx * 0.024f, 0.006f);
    }

    // --- 11g. Thigh ornaments: slim gold bands + gem + tassel on both outer thighs ---
    for (float sx : {-1.0f, 1.0f}) {
        const float cy = 0.660f;
        const float cx = (sx < 0.0f) ? -0.092f : 0.078f;
        const float cz = (sx < 0.0f) ? -0.004f : 0.010f;
        append_tube(m, {{cx, cy - 0.010f, cz}, {cx, cy + 0.010f, cz}}, {0.0762f, 0.0772f}, 24, kCobaltDeep, 0.55f, 0.0f, false, false);
        append_y_ring(m, {cx, cy + 0.011f, cz}, 0.0778f, 0.0770f, 0.0040f, kGold, 0.86f, 32);
        append_y_ring(m, {cx, cy - 0.011f, cz}, 0.0772f, 0.0764f, 0.0040f, kGold, 0.86f, 32);
        const Vec3 oc{cx + sx * 0.072f, cy, cz + 0.016f};
        const Vec3 on = nrm3({sx * 0.94f, 0.0f, 0.34f}, {sx, 0.0f, 0.0f});
        append_flower(m, oc, on, 0.022f, kCobaltLite, 0.58f, kGem, kGold);
        append_tassel(m, oc + Vec3{sx * 0.004f, -0.028f, 0.0f}, 0.105f, 0.0080f, kTassel, kGold, sx * 0.004f, 0.0f);
    }
}

// =============================================================================
// 12. Warm-Amber Face Recipe (for the optional alternate face texture slot)
// =============================================================================
[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe() noexcept {
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.skin_color = kSkin;
    r.hair_root = kHairRoot;
    r.hair_tip = kHairTip;
    r.iris_top = {0.190f, 0.095f, 0.050f};
    r.iris_mid = {0.640f, 0.375f, 0.165f};
    r.iris_glow = {0.985f, 0.790f, 0.430f};
    r.brow_color = {0.225f, 0.165f, 0.150f};
    r.blush_color = {0.985f, 0.545f, 0.560f};
    r.lip_color = {0.810f, 0.360f, 0.370f};
    return r;
}

// =============================================================================
// 13. Top-Level Character Builder (CharacterRegistry BuildCharacterMeshFn)
// =============================================================================
[[nodiscard]] inline MeshData build_linglong_azure(const CharacterBuildContext& ctx) {
    const bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};

    // 1. Shared SDF base body (torso + bust + glutes + legs + arms sockets), or caller cache
    MeshData base;
    if (ctx.cached_sdf_base) {
        base = *ctx.cached_sdf_base;
    } else {
        base = bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    }

    MeshData m = base;

    // 1b. Strip the baked-in legacy parametric arms (last 2 x 27 x 21 vertices of the SDF bake:
    //     one hanging arm + one tray-holding arm) — this character uses its own relaxed arm pose.
    {
        constexpr std::size_t kLegacyArmVerts = 2u * 27u * 21u;
        if (m.vertices.size() > kLegacyArmVerts) {
            const std::size_t keep = m.vertices.size() - kLegacyArmVerts;
            const auto& probe = m.vertices[keep];
            if (probe.uv.x > 0.9f && probe.uv.x < 1.1f && probe.uv.y > 0.9f) {
                std::vector<uint32_t> filtered;
                filtered.reserve(m.indices.size());
                for (std::size_t k = 0; k + 2u < m.indices.size(); k += 3u) {
                    const uint32_t a = m.indices[k], b = m.indices[k + 1u], c = m.indices[k + 2u];
                    if (a < keep && b < keep && c < keep) {
                        filtered.push_back(a); filtered.push_back(b); filtered.push_back(c);
                    }
                }
                m.indices.swap(filtered);
                m.vertices.resize(keep);
            }
        }
    }

    // 2. Bare legs: move lower body out of the sheer-stocking shader channel into the
    //    accessory skin path (gloss 0.20) so legs render as luminous porcelain skin.
    for (auto& v : m.vertices) {
        if (v.pos.y < 0.985f && v.uv.x > 0.5f && v.uv.x < 1.5f) {
            v.uv = {0.0f, 0.20f};
        }
    }

    // 3. Gown: cobalt halter bustier + wrapped waist sash (SDF offset shell from base body)
    append_garment_shell(m, base, gp);

    // 4. Skirt panels + gold trim
    append_skirt(m);

    // 5. Relaxed arms, hands, sheer sleeves, shoes
    append_arm_tube(m, -1.0f);
    append_relaxed_hand(m, -1.0f, arm_keys(-1.0f)[5].c);
    append_arm_tube(m,  1.0f);
    append_relaxed_hand(m,  1.0f, arm_keys( 1.0f)[5].c);
    append_sheer_sleeve(m, -1.0f);
    append_sheer_sleeve(m,  1.0f);
    append_azure_heels(m);

    // 6. Head (shared sculpted anime head) + custom bob, flower & earrings
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    bunny_head::BunnyHeadRecipe hr = face_recipe();
    bunny_head::append_sculpted_anime_head(m, head_c, hr);
    append_bob_hair(m, hx, hz);
    append_hair_ornament_and_earrings(m, hx, hz);

    // 7. Collar, halter straps, gold piping, ornaments & tassels
    append_collar_and_straps(m, gp);
    append_gold_trim_and_ornaments(m, gp);

    // 8. Outward CCW winding everywhere (inverted-hull outline correctness)
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace linglong
} // namespace gp::app
