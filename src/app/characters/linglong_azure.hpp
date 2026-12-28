#pragma once
// =============================================================================
// src/app/characters/linglong_azure.hpp — "Linglong · Azure Tassel"
//   Procedural C++23 anime character builder (StylizedAnimeNPR render path)
// =============================================================================
// 1. State Invariants:
//    - Emits ONE flat POD MeshData (rhi::Vertex3D + uint32_t index buffer),
//      grounded at y = 0.0 m, facing +Z. Proportions follow the shared SDF
//      body/head anatomy (no hardcoded height band).
//    - Reuses the shared SDF body bake (bunny_sdf::bake_body_surface_nets) for
//      seamless torso/bust/hip/limb continuity, then dresses it in the
//      reference outfit: navy brocade mandarin collar + gold clasp & sapphire
//      drop, sheer navy tulle V yoke, cobalt satin cups with wide scalloped
//      navy lace trim and heart-shaped plunge, dark navy brocade waist sash
//      with gold embroidery/clasp/chains/tassels, sheer tulle abdomen with a
//      lace-edged navel oval cutout and gold shield pendant + long tassels,
//      high-slit sheer cobalt tulle long skirt with a centre V panel and big
//      back bow + streamers, off-shoulder sheer flared sleeves with gold
//      armbands & tassels, outer-thigh filigree, left-temple enamel/gold
//      flower with long tassels, tassel earrings and a chin-length dark-brown
//      bob with side-swept fringe.
//    - Every vertex normal is unit length; zero NaN/Inf everywhere.
// 2. Vertex UV Material Channel Convention (see character_registry.hpp):
//      uv.x < -0.5        : 2D anime face texture (alternate warm-amber face)
//      uv.x in (0.5,1.5]  : porcelain skin (torso/arms/legs)
//      uv.x in (1.5,2.5]  : silky hair ribbons & bob shell
//      uv.x in (3.5,4.5]  : satin / brocade / lace cloth (uv.y = sheen)
//      uv.x >  4.5        : sheer tulle / organza veil (alpha blended, uv.y = sheen)
//      uv.x in [-0.5,0.5] : accessories — gold filigree, gems, tassels, chains
//                           (uv.y = gloss), bare hands/legs skin (gloss 0.16..0.20)
// 3. Ownership & Boundaries:
//    - Pure header. Included by character_registry.hpp AFTER CharacterBuildContext
//      is defined; exposes linglong::build_linglong_azure(ctx) and
//      linglong::face_recipe() (consumed by main.cpp for the alternate face texture).
// 4. Anti-Patterns / Do-Not List:
//    - Never route non-patent cloth through uv.x in (2.5, 3.5] (hardcoded bunny
//      patent-leather shader!).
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

using bunny_sdf::CharacterGeomParams;

// =============================================================================
// 1. Palette & Material Channels
// =============================================================================
inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kSatin{0.090f, 0.145f, 0.660f, 1.0f};        // cobalt satin cups / bow
inline constexpr Vec4 kSatinDeep{0.032f, 0.050f, 0.250f, 1.0f};    // navy brocade sash / collar
inline constexpr Vec4 kLace{0.026f, 0.040f, 0.185f, 1.0f};         // deep navy lace trim
inline constexpr Vec4 kTulle{0.028f, 0.045f, 0.300f, 0.82f};       // sheer cobalt tulle
inline constexpr Vec4 kTulleDeep{0.016f, 0.028f, 0.170f, 0.92f};   // layered sheer front panel
inline constexpr Vec4 kTulleLace{0.010f, 0.018f, 0.100f, 0.95f};   // lace overlay on tulle
inline constexpr Vec4 kYoke{0.050f, 0.080f, 0.380f, 0.60f};        // lighter sheer yoke over bare upper chest
inline constexpr Vec4 kGold{0.820f, 0.660f, 0.300f, 1.0f};         // antique gold filigree
inline constexpr Vec4 kGoldHi{0.975f, 0.860f, 0.530f, 1.0f};       // bright gold bead / clasp
inline constexpr Vec4 kGem{0.110f, 0.320f, 0.960f, 1.0f};          // sapphire
inline constexpr Vec4 kEnamel{0.070f, 0.130f, 0.580f, 1.0f};       // blue enamel petals
inline constexpr Vec4 kTassel{0.072f, 0.155f, 0.730f, 1.0f};       // blue silk tassel
inline constexpr Vec4 kHairRoot{0.185f, 0.125f, 0.110f, 1.0f};     // dark chestnut brown
inline constexpr Vec4 kHairTip{0.095f, 0.065f, 0.062f, 1.0f};      // espresso tips

inline constexpr float kChSatin = 3.9f;   // satin / brocade / lace cloth channel
inline constexpr float kChTulle = 4.6f;   // sheer tulle / organza channel
inline constexpr float kGoldGloss = 0.88f;
inline constexpr float kGemGloss = 0.96f;
inline constexpr float kTasselGloss = 0.28f;

// =============================================================================
// 2. Generic Procedural Helpers
// =============================================================================
[[nodiscard]] inline Vec3 nrm3(Vec3 v, Vec3 fallback = {0.0f, 1.0f, 0.0f}) noexcept {
    return normalize_safe(v, fallback);
}

// Ellipsoid with arbitrary orthogonal half-axes (exact analytic outward normals)
inline void add_ellipsoid_axes(
    MeshData& m, Vec3 c, Vec3 ax, Vec3 ay, Vec3 az,
    int stacks, int slices, Vec4 col, float uvy = 0.0f, float uvx = 0.0f)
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
            m.vertices.push_back({p, n, col, {uvx, uvy}});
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

// Round bead (accessory channel)
inline void add_bead(MeshData& m, Vec3 c, float r, Vec4 col, float gloss = kGoldGloss) {
    add_ellipsoid_axes(m, c, {r, 0.0f, 0.0f}, {0.0f, r, 0.0f}, {0.0f, 0.0f, r}, 4, 8, col, gloss);
}

// Sweep a smooth tube along a polyline with parallel-transport frame
inline void append_tube(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<float>& rads,
    int radial_segs, Vec4 col, float uvy, float uvx,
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
        const std::size_t prev_i = (i > 0u) ? (i - 1u) : 0u;
        const Vec3 tang = nrm3(pts[std::min(n - 1u, i + 1u)] - pts[prev_i], t0);
        fu = nrm3(fu - tang * dot(fu, tang), fu);
        fv = nrm3(cross(tang, fu), fv);
        t0 = tang;
        const float r = std::fmax(rads[i], 0.0006f);
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radial_segs)) * kTwoPi;
            const Vec3 dir = fu * std::cos(ang) + fv * std::sin(ang);
            m.vertices.push_back({pts[i] + dir * r, dir, col, {uvx, uvy}});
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
        const Vec3 tang = nrm3(at_end ? (pts[i] - pts[i - 1u]) : (pts[i] - pts[i + 1u]), {0.0f, at_end ? -1.0f : 1.0f, 0.0f});
        const uint32_t ci = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({pts[i], tang, col, {uvx, uvy}});
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radial_segs)) * kTwoPi;
            const Vec3 dir = fu * std::cos(ang) + fv * std::sin(ang);
            m.vertices.push_back({pts[i] + dir * rads[i], tang, col, {uvx, uvy}});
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
    Vec4 col, float uvy, float uvx = 0.0f, int segs = 48)
{
    std::vector<Vec3> pts;
    pts.reserve(static_cast<std::size_t>(segs) + 1u);
    for (int i = 0; i <= segs; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(segs));
        pts.push_back({center.x + std::sin(a) * rx, center.y, center.z + std::cos(a) * rz});
    }
    append_tube(m, pts, std::vector<float>(pts.size(), tube_r), 8, col, uvy, uvx, false, false);
}

// Closed ring around an arbitrary axis
inline void append_axis_ring(
    MeshData& m, Vec3 center, Vec3 axis, float radius, float tube_r,
    Vec4 col, float uvy, float uvx = 0.0f, int segs = 32)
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
    append_tube(m, pts, std::vector<float>(pts.size(), tube_r), 8, col, uvy, uvx, false, false);
}

// Silk tassel: gold bead + gold cap + flared blue silk skirt
inline void append_tassel(
    MeshData& m, Vec3 top, float len, float r0, Vec4 body = kTassel, Vec4 cap_col = kGold,
    float drift_x = 0.0f, float drift_z = 0.0f)
{
    const float hl = len * 0.16f;
    add_bead(m, top, r0 * 1.12f, cap_col, kGoldGloss);
    {
        std::vector<Vec3> pts{{top.x, top.y - hl * 0.20f, top.z}, {top.x + drift_x * 0.06f, top.y - hl, top.z + drift_z * 0.06f}};
        std::vector<float> rads{r0 * 1.70f, r0 * 1.30f};
        append_tube(m, pts, rads, 10, cap_col, kGoldGloss, 0.0f, true, false);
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
        std::vector<float> rads{r0 * 1.10f, r0 * 1.52f, r0 * 1.46f, r0 * 0.70f};
        append_tube(m, pts, rads, 10, body, kTasselGloss, 0.0f, false, true);
    }
}

// Gold chain hanging between two points in a gentle catenary (beads strung along a tube)
inline void append_gold_chain(
    MeshData& m, Vec3 a, Vec3 b, float sag, float bead_r, int beads = 5)
{
    const int n = std::max(2, beads);
    for (int i = 1; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        const float drop = -sag * 4.0f * t * (1.0f - t);
        const Vec3 p = lerp_v3(a, b, t) + Vec3{0.0f, drop, 0.0f};
        add_bead(m, p, bead_r * (0.85f + 0.25f * std::sin(t * kPi)), kGoldHi, kGoldGloss);
    }
    std::vector<Vec3> pts;
    pts.reserve(static_cast<std::size_t>(n) + 1u);
    for (int i = 0; i <= n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n);
        pts.push_back(lerp_v3(a, b, t) + Vec3{0.0f, -sag * 4.0f * t * (1.0f - t), 0.0f});
    }
    append_tube(m, pts, std::vector<float>(pts.size(), bead_r * 0.46f), 6, kGold, kGoldGloss, 0.0f, true, true);
}

// Raised gold filigree rosette / cloud-clasp (gold petals + optional enamel inlay + sapphire centre)
inline void append_gold_filigree(
    MeshData& m, Vec3 c, Vec3 n, float R,
    int petals = 5, bool enamel_inner = false, bool gem_centre = true, float phase = 0.35f)
{
    const Vec3 nn = nrm3(n, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(nn.y) < 0.80f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    const Vec3 uu = nrm3(cross(ref, nn), {1.0f, 0.0f, 0.0f});
    const Vec3 vv = nrm3(cross(nn, uu), {0.0f, 0.0f, 1.0f});
    add_ellipsoid_axes(m, c - nn * (R * 0.10f), uu * (R * 1.05f), vv * (R * 1.05f), nn * (R * 0.14f),
                       5, 14, kGold, kGoldGloss);
    for (int k = 0; k < petals; ++k) {
        const float a = kTwoPi * (static_cast<float>(k) / static_cast<float>(petals)) + phase;
        const Vec3 rd = uu * std::cos(a) + vv * std::sin(a);
        const Vec3 sd = nrm3(cross(nn, rd), uu);
        add_ellipsoid_axes(m, c + rd * (R * 0.58f) + nn * (R * 0.10f),
                           rd * (R * 0.44f), sd * (R * 0.33f), nn * (R * 0.13f),
                           4, 8, kGold, kGoldGloss);
        if (enamel_inner) {
            add_ellipsoid_axes(m, c + rd * (R * 0.56f) + nn * (R * 0.20f),
                               rd * (R * 0.28f), sd * (R * 0.20f), nn * (R * 0.10f),
                               4, 8, kEnamel, 0.62f);
        }
        const float a2 = a + kPi / static_cast<float>(petals);
        const Vec3 rd2 = uu * std::cos(a2) + vv * std::sin(a2);
        add_bead(m, c + rd2 * (R * 0.86f) + nn * (R * 0.08f), R * 0.11f, kGoldHi, kGoldGloss);
    }
    add_ellipsoid_axes(m, c + nn * (R * 0.22f), uu * (R * 0.30f), vv * (R * 0.30f), nn * (R * 0.18f),
                       4, 10, kGold, kGoldGloss);
    if (gem_centre) {
        add_ellipsoid_axes(m, c + nn * (R * 0.34f), uu * (R * 0.19f), vv * (R * 0.19f), nn * (R * 0.15f),
                           4, 8, kGem, kGemGloss);
    }
}

// Teardrop sapphire pendant hanging from a tiny gold cap
inline void append_gem_drop(MeshData& m, Vec3 top, float len, float r) {
    add_bead(m, top, r * 0.95f, kGoldHi, kGoldGloss);
    add_ellipsoid_axes(m, top + Vec3{0.0f, -len * 0.62f, 0.0f},
                       {r, 0.0f, 0.0f}, {0.0f, len * 0.56f, 0.0f}, {0.0f, 0.0f, r},
                       5, 10, kGem, kGemGloss);
}

// =============================================================================
// 3. Double-Sided Parametric Patch (tulle skirt panels, bob shell, ribbons)
// =============================================================================
struct PatchMat {
    Vec4 col{1.0f, 1.0f, 1.0f, 1.0f};
    float uvx{0.0f};
    float uvy{0.0f};
    bool v_as_y{false};
};

template <typename PosFn, typename CenterFn>
inline void append_thick_patch(
    MeshData& m, int nu, int nv, float thick,
    PosFn&& pos_fn, CenterFn&& center_fn,
    PatchMat out_m, PatchMat in_m, PatchMat rim_m,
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

    const uint32_t outer_base = static_cast<uint32_t>(m.vertices.size());
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const std::size_t idx = at(iu, iv);
            const float uvy = out_m.v_as_y ? v : out_m.uvy;
            m.vertices.push_back({P[idx], N[idx], out_m.col, {out_m.uvx, uvy}});
        }
    }
    const uint32_t inner_base = static_cast<uint32_t>(m.vertices.size());
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const std::size_t idx = at(iu, iv);
            const float uvy = in_m.v_as_y ? v : in_m.uvy;
            m.vertices.push_back({P[idx] - N[idx] * thick, N[idx] * -1.0f, in_m.col, {in_m.uvx, uvy}});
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

    auto add_rim_quad = [&](std::size_t a, std::size_t b, Vec3 tout) {
        const Vec3 na = nrm3(tout + N[a] * 0.30f, tout);
        const Vec3 nb = nrm3(tout + N[b] * 0.30f, tout);
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({P[a], na, rim_m.col, {rim_m.uvx, rim_m.uvy}});
        m.vertices.push_back({P[b], nb, rim_m.col, {rim_m.uvx, rim_m.uvy}});
        m.vertices.push_back({P[b] - N[b] * thick, nb, rim_m.col, {rim_m.uvx, rim_m.uvy}});
        m.vertices.push_back({P[a] - N[a] * thick, na, rim_m.col, {rim_m.uvx, rim_m.uvy}});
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
// 4. Torso Surface Projection & Clipped SDF-Offset Cloth Shell
// =============================================================================
[[nodiscard]] inline bool project_torso_point(
    float theta, float y, float offset, const CharacterGeomParams& gp,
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

// Body-conforming cloth shell: clips the base torso triangles against sdf(p, arm_mask) <= 0,
// pushes vertices outward along the body normal by `offset` (+ small thickness flange on edges).
template <typename SdfFn>
inline void append_clipped_shell(
    MeshData& m, const MeshData& base, const CharacterGeomParams& gp,
    float y_lo, float y_hi, float offset, float uvx, float uvy, Vec4 col, SdfFn&& sdf)
{
    auto make_vert = [&](Vec3 pos, Vec3 nrm) noexcept -> rhi::Vertex3D {
        const Vec3 n = nrm3(nrm, {0.0f, 0.0f, 1.0f});
        return {pos + n * offset, n, col, {uvx, uvy}};
    };
    auto interp_boundary = [&](const rhi::Vertex3D& va, float da, const rhi::Vertex3D& vb, float db) noexcept -> rhi::Vertex3D {
        float t0 = 0.0f, t1 = 1.0f, f0 = da;
        for (int it = 0; it < 5; ++it) {
            const float tm = 0.5f * (t0 + t1);
            const Vec3 pm = lerp_v3(va.pos, vb.pos, tm);
            const float am = lerp_f(va.uv.y, vb.uv.y, tm);
            const float fm = sdf(pm, am);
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
        return make_vert(pos, nrm);
    };
    auto push_tri = [&](const rhi::Vertex3D& a, const rhi::Vertex3D& b, const rhi::Vertex3D& c) {
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back(a); m.vertices.push_back(b); m.vertices.push_back(c);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
    };
    auto push_flange = [&](const rhi::Vertex3D& ea, const rhi::Vertex3D& eb) {
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        rhi::Vertex3D ia = ea, ib = eb;
        ia.pos = ea.pos - ea.normal * (offset + 0.0024f);
        ib.pos = eb.pos - eb.normal * (offset + 0.0024f);
        m.vertices.push_back(ea); m.vertices.push_back(eb); m.vertices.push_back(ib); m.vertices.push_back(ia);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
        m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
    };

    const std::size_t ic = base.indices.size();
    for (std::size_t k = 0; k + 2u < ic; k += 3u) {
        const auto& v0 = base.vertices[base.indices[k + 0u]];
        const auto& v1 = base.vertices[base.indices[k + 1u]];
        const auto& v2 = base.vertices[base.indices[k + 2u]];
        if (v0.uv.x < 0.5f || v0.uv.x > 1.5f || v0.uv.y > 0.45f) continue;
        if (v1.uv.x < 0.5f || v1.uv.x > 1.5f || v1.uv.y > 0.45f) continue;
        if (v2.uv.x < 0.5f || v2.uv.x > 1.5f || v2.uv.y > 0.45f) continue;
        const float ymax = std::fmax(v0.pos.y, std::fmax(v1.pos.y, v2.pos.y));
        const float ymin = std::fmin(v0.pos.y, std::fmin(v1.pos.y, v2.pos.y));
        if (ymax < y_lo || ymin > y_hi) continue;

        const float d[3] = {
            sdf(v0.pos, v0.uv.y),
            sdf(v1.pos, v1.uv.y),
            sdf(v2.pos, v2.uv.y)
        };
        const bool in0 = (d[0] <= 0.0f), in1 = (d[1] <= 0.0f), in2 = (d[2] <= 0.0f);
        const int cnt = (in0 ? 1 : 0) + (in1 ? 1 : 0) + (in2 ? 1 : 0);
        if (cnt == 0) continue;
        if (cnt == 3) {
            push_tri(make_vert(v0.pos, v0.normal), make_vert(v1.pos, v1.normal), make_vert(v2.pos, v2.normal));
            continue;
        }
        const rhi::Vertex3D vs[3] = {v0, v1, v2};
        const bool ins[3] = {in0, in1, in2};
        if (cnt == 1) {
            const int r = ins[0] ? 0 : (ins[1] ? 1 : 2);
            const int i0 = r, i1 = (r + 1) % 3, i2 = (r + 2) % 3;
            const auto a = make_vert(vs[i0].pos, vs[i0].normal);
            const auto c01 = interp_boundary(vs[i0], d[i0], vs[i1], d[i1]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_tri(a, c01, c02);
            push_flange(c01, c02);
        } else {
            const int oi = !ins[0] ? 0 : (!ins[1] ? 1 : 2);
            const int i0 = (oi + 1) % 3, i1 = (oi + 2) % 3, i2 = oi;
            const auto a = make_vert(vs[i0].pos, vs[i0].normal);
            const auto b = make_vert(vs[i1].pos, vs[i1].normal);
            const auto c12 = interp_boundary(vs[i1], d[i1], vs[i2], d[i2]);
            const auto c02 = interp_boundary(vs[i0], d[i0], vs[i2], d[i2]);
            push_tri(a, b, c12);
            push_tri(a, c12, c02);
            push_flange(c12, c02);
        }
    }
}

// Smooth body-conforming elliptical skin window + scalloped lace frame (navel / hip cutouts)
inline void append_body_oval(
    MeshData& m, const CharacterGeomParams& gp,
    float th_c, float y_c, float a_th, float a_y,
    float offset, float frame_lift, float scallop_freq,
    Vec4 skin_col, Vec4 frame_col)
{
    static constexpr int kRing = 5;
    static constexpr int kSeg = 40;
    auto surf = [&](float r, float ang, float off, Vec3& P, Vec3& N) noexcept -> bool {
        const float th = th_c + a_th * r * std::cos(ang);
        const float y = y_c + a_y * r * std::sin(ang);
        return project_torso_point(th, y, off, gp, P, N);
    };
    // Skin window (sits just above the sheer tulle wrap)
    {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        for (int ir = 0; ir <= kRing; ++ir) {
            const float r = static_cast<float>(ir) / static_cast<float>(kRing);
            for (int is = 0; is <= kSeg; ++is) {
                const float ang = kTwoPi * (static_cast<float>(is) / static_cast<float>(kSeg));
                Vec3 P{}, N{};
                surf(r, ang, offset, P, N);
                m.vertices.push_back({P, N, skin_col, {0.0f, 0.20f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSeg + 1);
        for (int ir = 0; ir < kRing; ++ir) {
            for (int is = 0; is < kSeg; ++is) {
                const uint32_t a = base + static_cast<uint32_t>(ir) * stride + static_cast<uint32_t>(is);
                const uint32_t b = a + 1u;
                const uint32_t c = a + stride;
                const uint32_t d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }
    }
    // Scalloped lace frame ring
    {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        for (int ir = 0; ir < 2; ++ir) {
            for (int is = 0; is <= kSeg; ++is) {
                const float ang = kTwoPi * (static_cast<float>(is) / static_cast<float>(kSeg));
                const float r_in = 1.0f - 0.070f * std::fabs(std::sin(ang * scallop_freq));
                const float r = (ir == 0) ? r_in : (r_in + 0.46f);
                Vec3 P{}, N{};
                surf(r, ang, offset + frame_lift, P, N);
                m.vertices.push_back({P, N, frame_col, {kChTulle, 0.45f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSeg + 1);
        for (int is = 0; is < kSeg; ++is) {
            const uint32_t a = base + static_cast<uint32_t>(is);
            const uint32_t b = a + 1u;
            const uint32_t c = base + stride + static_cast<uint32_t>(is);
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

// =============================================================================
// 5. Outfit Region Profiles (angle t = |atan2(lx, lz)|, 0 = centre front, pi = back)
// =============================================================================
[[nodiscard]] inline float torso_theta(Vec3 p) noexcept {
    return std::atan2(p.x - bunny_sdf::spine_x(p.y), p.z - bunny_sdf::spine_z(p.y) + 1e-6f);
}

[[nodiscard]] inline float bust_top_y(float t) noexcept {
    static constexpr float kT[9] = {0.00f, 0.15f, 0.35f, 0.60f, 0.85f, 1.10f, 1.35f, 1.62f, 1.80f};
    static constexpr float kY[9] = {1.248f, 1.298f, 1.322f, 1.322f, 1.306f, 1.280f, 1.252f, 1.234f, 1.230f};
    return bunny_sdf::eval_profile(std::fabs(t), kT, kY, 9);
}

[[nodiscard]] inline float cleavage_half(float y) noexcept {
    static constexpr float kY[8] = {1.060f, 1.100f, 1.140f, 1.180f, 1.220f, 1.260f, 1.300f, 1.360f};
    static constexpr float kT[8] = {0.030f, 0.075f, 0.125f, 0.155f, 0.160f, 0.135f, 0.068f, 0.016f};
    return bunny_sdf::eval_profile(y, kY, kT, 8) - 0.012f * std::fabs(std::sin(y * 168.0f));
}

[[nodiscard]] inline float cup_bottom_y(float t) noexcept {
    return 1.096f + 0.012f * bunny_sdf::smoothstep_f(0.20f, 1.40f, std::fabs(t));
}

[[nodiscard]] inline float sash_top_y(float t) noexcept {
    const float tt = t / 0.34f;
    return 1.098f + 0.014f * std::exp(-0.5f * tt * tt);
}

[[nodiscard]] inline float sash_bot_y(float t) noexcept {
    const float tt = t / 0.32f;
    return 0.986f - 0.024f * std::exp(-0.5f * tt * tt);
}

[[nodiscard]] inline float sdist_cups(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    const float yt = bust_top_y(t);
    const float yb = cup_bottom_y(t);
    const float tc = cleavage_half(p.y);
    float d = p.y - yt;
    d = std::fmax(d, yb - p.y);
    d = std::fmax(d, (tc - t) * 0.10f);
    d = std::fmax(d, (t - 1.62f) * 0.10f);
    return d;
}

[[nodiscard]] inline float sdist_lace_top(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    // Fixed upper edge meeting the sheer yoke; scalloped lace fringe hangs down over the satin
    const float yt = bust_top_y(t) + 0.002f;
    const float ylow = yt - 0.030f + 0.007f * std::fabs(std::sin(t * 30.0f));
    const float tc = cleavage_half(p.y);
    float d = p.y - yt;
    d = std::fmax(d, ylow - p.y);
    d = std::fmax(d, cup_bottom_y(t) - p.y);
    d = std::fmax(d, (tc - t) * 0.10f);
    d = std::fmax(d, (t - 1.62f) * 0.10f);
    return d;
}

[[nodiscard]] inline float sdist_lace_inner(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    const float yt = bust_top_y(t) + 0.004f;
    const float tc = cleavage_half(p.y);
    float d = p.y - yt;
    d = std::fmax(d, cup_bottom_y(t) - p.y);
    d = std::fmax(d, (tc - t) * 0.10f);
    d = std::fmax(d, (t - (tc + 0.078f)) * 0.10f);
    return d;
}

[[nodiscard]] inline float sdist_yoke(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    const float yt = bust_top_y(t) - 0.008f;
    static constexpr float kY[4] = {1.150f, 1.240f, 1.320f, 1.430f};
    static constexpr float kT[4] = {1.46f, 1.36f, 1.10f, 0.72f};
    const float tmax = bunny_sdf::eval_profile(p.y, kY, kT, 4);
    float d = p.y - 1.404f;
    d = std::fmax(d, yt - p.y);
    d = std::fmax(d, (t - tmax) * 0.10f);
    return d;
}

[[nodiscard]] inline float sdist_yoke_lace(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    const float yt = bust_top_y(t) - 0.010f + 0.007f * std::fabs(std::sin(t * 34.0f));
    static constexpr float kY[4] = {1.150f, 1.240f, 1.320f, 1.430f};
    static constexpr float kT[4] = {1.46f, 1.36f, 1.10f, 0.72f};
    const float tmax = bunny_sdf::eval_profile(p.y, kY, kT, 4);
    float d = p.y - (yt + 0.038f);
    d = std::fmax(d, (yt - 0.006f) - p.y);
    d = std::fmax(d, (t - tmax) * 0.10f);
    return d;
}

[[nodiscard]] inline float sdist_sash(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float t = std::fabs(torso_theta(p));
    float d = p.y - sash_top_y(t);
    d = std::fmax(d, sash_bot_y(t) - p.y);
    return d;
}

[[nodiscard]] inline float sdist_belly(Vec3 p, float arm_mask) noexcept {
    if (arm_mask > 0.45f) return 1.0f;
    const float y = p.y;
    float d = y - 0.996f;
    d = std::fmax(d, 0.690f - y);
    return d;
}

struct SkirtProf {
    float rx, rzf, rzb;
};

[[nodiscard]] inline SkirtProf skirt_prof(float y) noexcept {
    static constexpr int kN = 12;
    static constexpr float kY[kN]   = {0.035f, 0.120f, 0.280f, 0.420f, 0.520f, 0.620f, 0.720f, 0.800f, 0.860f, 0.900f, 0.950f, 1.000f};
    static constexpr float kRx[kN]  = {0.250f, 0.226f, 0.196f, 0.178f, 0.176f, 0.180f, 0.188f, 0.190f, 0.178f, 0.160f, 0.136f, 0.112f};
    static constexpr float kRzf[kN] = {0.205f, 0.172f, 0.138f, 0.118f, 0.118f, 0.124f, 0.130f, 0.132f, 0.124f, 0.106f, 0.088f, 0.070f};
    static constexpr float kRzb[kN] = {0.222f, 0.192f, 0.158f, 0.142f, 0.144f, 0.152f, 0.168f, 0.182f, 0.180f, 0.164f, 0.115f, 0.074f};
    return {bunny_sdf::eval_profile(y, kY, kRx, kN),
            bunny_sdf::eval_profile(y, kY, kRzf, kN),
            bunny_sdf::eval_profile(y, kY, kRzb, kN)};
}

inline constexpr float kSkirtSeamPhi = 1.55f;

// Front gap half-angle of the wrap skirt (edges frame the centre V panel)
[[nodiscard]] inline float skirt_phi0(float y) noexcept {
    static constexpr int kN = 6;
    static constexpr float kY[kN]   = {0.035f, 0.400f, 0.600f, 0.780f, 0.860f, 1.000f};
    static constexpr float kPhi[kN] = {0.52f,  0.55f,  0.58f,  0.60f,  0.55f,  0.42f};
    return bunny_sdf::eval_profile(y, kY, kPhi, kN);
}

// Outer edge of the front-side skirt panel: pulls in below the hip to open the high
// outer-thigh slit, then closes back onto the side seam toward the hem
[[nodiscard]] inline float skirt_side_edge(float y) noexcept {
    static constexpr int kN = 8;
    static constexpr float kY[kN] = {0.035f, 0.380f, 0.480f, 0.580f, 0.700f, 0.800f, 0.860f, 1.000f};
    static constexpr float kP[kN] = {1.55f,  1.55f,  1.43f,  1.29f,  1.26f,  1.31f,  1.46f,  1.55f};
    return bunny_sdf::eval_profile(y, kY, kP, kN);
}

[[nodiscard]] inline Vec3 skirt_point(float phi, float y, float radial_mul, float fold_amp) noexcept {
    const SkirtProf pr = skirt_prof(y);
    const float sx = bunny_sdf::spine_x(y);
    const float sz = bunny_sdf::spine_z(y);
    const float ct = std::cos(phi);
    const float rz = lerp_f(pr.rzb, pr.rzf, bunny_sdf::smoothstep_f(-0.05f, 0.05f, ct));
    const float drape = bunny_sdf::smoothstep_f(0.95f, 0.12f, y);
    const float fold = 1.0f + fold_amp * drape * std::sin(phi * 6.0f + 0.7f);
    return {sx + std::sin(phi) * pr.rx * radial_mul * fold,
            y,
            sz + ct * rz * radial_mul * fold};
}

[[nodiscard]] inline float front_panel_half(float y) noexcept {
    static constexpr int kN = 6;
    static constexpr float kY[kN] = {0.360f, 0.440f, 0.560f, 0.700f, 0.820f, 0.900f};
    static constexpr float kH[kN] = {0.014f, 0.050f, 0.080f, 0.098f, 0.106f, 0.104f};
    return bunny_sdf::eval_profile(y, kY, kH, kN);
}

[[nodiscard]] inline float front_panel_z(float y) noexcept {
    static constexpr int kN = 6;
    static constexpr float kY[kN] = {0.360f, 0.450f, 0.600f, 0.750f, 0.880f, 1.000f};
    static constexpr float kZ[kN] = {0.068f, 0.072f, 0.076f, 0.080f, 0.082f, 0.076f};
    return bunny_sdf::eval_profile(y, kY, kZ, kN) + bunny_sdf::spine_z(y);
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
    auto mx = [side](float xl) noexcept -> float { return xl * (-side); };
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
    for (std::size_t i = sh; i < m.vertices.size(); ++i) m.vertices[i].uv = {0.0f, 0.16f};
}

// Off-shoulder sheer tulle bell sleeve + lace ruffle top + gold armband & tassels

inline void append_sheer_sleeve(MeshData& m, float side, float sleeve_volume = 1.0f) {
    std::array<Vec3, kArmRings + 1> arm_c{};
    std::array<float, kArmRings + 1> arm_r{};
    sample_arm_rings(side, arm_c, arm_r);

    const int first = 2;
    const int extra = 3;
    std::vector<Vec3> centers_ext;
    centers_ext.reserve(static_cast<std::size_t>(kArmRings - first + 1 + extra));
    for (int r = first; r <= kArmRings; ++r) centers_ext.push_back(arm_c[r]);
    const Vec3 end_dir = nrm3(arm_c[kArmRings] - arm_c[kArmRings - 1], {0.0f, -1.0f, 0.0f});
    for (int e = 1; e <= extra; ++e) {
        centers_ext.push_back(arm_c[kArmRings] + end_dir * (0.020f * static_cast<float>(e)));
    }
    const int n = static_cast<int>(centers_ext.size());
    std::vector<Vec3> sp;
    std::vector<float> sr;
    sp.reserve(static_cast<std::size_t>(n));
    sr.reserve(static_cast<std::size_t>(n));
    const float vol = clamp_val(sleeve_volume, 0.65f, 1.55f);
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(n - 1);
        const int arm_idx = first + std::min(i, kArmRings - first);
        const float flare = (0.008f + 0.070f * std::pow(bunny_sdf::smoothstep_f(0.04f, 1.0f, t), 1.7f)) * vol;
        sp.push_back(centers_ext[i]);
        sr.push_back(arm_r[arm_idx] * (1.0f - 0.30f * t) + flare);
    }
    append_tube(m, sp, sr, 22, kTulle, 0.70f, kChTulle, false, false);

    // Lace ruffle crown around the off-shoulder top edge
    {
        const Vec4 lace_t{kLace.x, kLace.y, kLace.z, 0.88f};
        std::vector<Vec3> lp{
            arm_c[first] + Vec3{0.0f, 0.004f, 0.0f},
            arm_c[first + 1],
            arm_c[first + 2]
        };
        std::vector<float> lr{
            arm_r[first] + 0.005f,
            arm_r[first + 1] + 0.022f,
            arm_r[first + 2] + 0.036f
        };
        append_tube(m, lp, lr, 22, lace_t, 0.45f, kChTulle, true, false);
    }
    // Gold piping along the top edge
    append_axis_ring(m, arm_c[first] + Vec3{0.0f, 0.002f, 0.0f}, arm_c[first + 1] - arm_c[first],
                     arm_r[first] + 0.008f, 0.0030f, kGold, kGoldGloss, 0.0f, 30);

    // Upper-arm brocade band + gold rings
    Vec3 b0{}, b1{};
    float r0 = 0.0f, r1 = 0.0f;
    sample_arm(side, 1.22f, b0, r0);
    sample_arm(side, 1.60f, b1, r1);
    append_tube(m, {b0, b1}, {r0 + 0.010f, r1 + 0.010f}, 20, kSatinDeep, 0.55f, kChSatin, false, false);
    append_axis_ring(m, b0, b1 - b0, r0 + 0.0125f, 0.0032f, kGold, kGoldGloss, 0.0f, 28);
    append_axis_ring(m, b1, b1 - b0, r1 + 0.0125f, 0.0032f, kGold, kGoldGloss, 0.0f, 28);

    // Outer-side filigree rosette + beads + hanging tassels
    const Vec3 out_dir = nrm3({side * 1.0f, 0.0f, 0.30f}, {side, 0.0f, 0.0f});
    const Vec3 mid = 0.5f * (b0 + b1);
    const Vec3 oc = mid + out_dir * ((0.5f * (r0 + r1)) + 0.015f);
    append_gold_filigree(m, oc, out_dir, 0.027f, 5, true, true);
    add_bead(m, oc + Vec3{side * -0.018f, -0.024f, 0.010f}, 0.0055f, kGoldHi, kGoldGloss);
    add_bead(m, oc + Vec3{side * 0.016f, -0.022f, 0.012f}, 0.0050f, kGoldHi, kGoldGloss);
    append_tassel(m, oc + Vec3{0.0f, -0.034f, 0.004f}, 0.155f, 0.0095f, kTassel, kGold, side * 0.010f, 0.006f);
    append_tassel(m, oc + Vec3{side * 0.024f, -0.028f, -0.008f}, 0.112f, 0.0076f, kTassel, kGold, side * 0.006f, -0.004f);

    // Second small ornament + tassel lower on the forearm
    {
        Vec3 c2{};
        float r2 = 0.0f;
        sample_arm(side, 2.85f, c2, r2);
        const Vec3 oc2 = c2 + out_dir * (r2 + 0.018f);
        append_gold_filigree(m, oc2, out_dir, 0.017f, 4, true, true);
        append_tassel(m, oc2 + Vec3{0.0f, -0.022f, 0.004f}, 0.095f, 0.0068f, kTassel, kGold, side * 0.006f, 0.004f);
    }
}

// Cobalt satin stiletto pumps (planted cleanly at y = 0, mostly hidden under the long skirt)
inline void append_azure_heels(MeshData& m) {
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
        m.add_ellipsoid(tf({0.0f, 0.030f, 0.066f}), {0.031f, 0.023f, 0.066f}, 6, 10, kSatinDeep, 0.16f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.082f, -0.014f}), {0.029f, 0.030f, 0.030f}, 6, 8, kSatinDeep, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.076f, -0.008f}), tf({0.0f, 0.024f, 0.058f}), 0.022f, 0.026f, 8, kSatinDeep, true);
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.028f}), tf({0.0f, 0.082f, -0.016f}), 0.007f, 0.014f, 6, kSatinDeep, true);
        for (std::size_t i = s_shoe; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.70f};

        const std::size_t s_sole = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.009f, 0.062f}), {0.027f, 0.007f, 0.056f}, 5, 8, kGold, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.060f, -0.012f}), tf({0.0f, 0.012f, 0.044f}), 0.017f, 0.020f, 6, kGold, true);
        for (std::size_t i = s_sole; i < m.vertices.size(); ++i) m.vertices[i].uv = {0.0f, kGoldGloss};
    }
}

// =============================================================================
// 7. Mandarin Collar, Clasp & Sheer Yoke / Satin Cups / Lace Trim
// =============================================================================
inline void append_collar(MeshData& m) {
    const float ny0 = 1.380f, ny1 = 1.446f;
    const float nx = bunny_sdf::spine_x(1.40f), nz = bunny_sdf::spine_z(1.40f);
    const float r0 = 0.0528f, r1 = 0.0468f;
    auto rad_at = [&](float y) noexcept -> float {
        return lerp_f(r0, r1, clamp_val((y - ny0) / (ny1 - ny0), 0.0f, 1.0f));
    };

    // Stand collar wall (navy brocade, satin channel)
    append_tube(m, {{nx, ny0 - 0.004f, nz}, {nx, ny1, nz}}, {r0, r1}, 40, kSatinDeep, 0.55f, kChSatin, false, false);
    // Inner dark lip so the top edge reads thick
    append_tube(m, {{nx, ny1, nz}, {nx, ny1 - 0.005f, nz}}, {r1, r1 - 0.006f}, 40, kLace, 0.30f, kChSatin, false, false);

    // Gold bead rims at top and bottom
    append_y_ring(m, {nx, ny1 + 0.0012f, nz}, r1 + 0.0016f, r1 + 0.0016f, 0.0022f, kGold, kGoldGloss, 0.0f, 44);
    append_y_ring(m, {nx, ny0 + 0.0018f, nz}, r0 + 0.0016f, r0 + 0.0016f, 0.0022f, kGold, kGoldGloss, 0.0f, 44);

    // Gold brocade embroidery stripes following the collar surface
    for (float th : {-0.62f, -0.30f, 0.30f, 0.62f, 3.14159f}) {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 6; ++i) {
            const float t = static_cast<float>(i) / 6.0f;
            const float y = lerp_f(ny0 + 0.004f, ny1 - 0.004f, t);
            const float rr = rad_at(y) + 0.0014f;
            pts.push_back({nx + std::sin(th) * rr, y, nz + std::cos(th) * rr});
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0014f), 6, kGold, kGoldGloss, 0.0f, true, true);
    }
    // Embroidered cloud motifs on the collar front quarters
    for (float sx : {-1.0f, 1.0f}) {
        for (int k = 0; k < 2; ++k) {
            const float th = sx * (0.42f + 0.20f * static_cast<float>(k));
            const float y = 1.410f + 0.014f * static_cast<float>(k);
            const float rr = rad_at(y) + 0.0022f;
            add_bead(m, {nx + std::sin(th) * rr, y, nz + std::cos(th) * rr}, 0.0036f, kGoldHi, kGoldGloss);
        }
    }

    // Throat clasp: gold filigree cloud-knot + flanking lobes + sapphire centre + drop pendant
    {
        const float yc = 1.398f;
        const Vec3 fc{nx, yc, nz + rad_at(yc) + 0.006f};
        append_gold_filigree(m, fc, {0.0f, 0.10f, 1.0f}, 0.021f, 6, true, true);
        for (float sx : {-1.0f, 1.0f}) {
            append_gold_filigree(m, fc + Vec3{sx * 0.027f, -0.002f, -0.006f}, {0.0f, 0.10f, 1.0f}, 0.0135f, 5, true, true);
        }
        // Fine gold chain + sapphire drop hanging on the sheer yoke
        Vec3 p_prev = fc + Vec3{0.0f, -0.024f, 0.004f};
        for (int i = 1; i <= 3; ++i) {
            const Vec3 p = fc + Vec3{0.0f, -0.024f - 0.013f * static_cast<float>(i), 0.006f + 0.001f * static_cast<float>(i)};
            add_bead(m, 0.5f * (p_prev + p), 0.0026f, kGoldHi, kGoldGloss);
            p_prev = p;
        }
        append_gem_drop(m, p_prev, 0.030f, 0.0066f);
    }
}

inline void append_bust_threads(MeshData& m, const CharacterGeomParams& gp) {
    // Gold thread line hugging the lower fringe of the cup-top lace (both cups)
    for (float sx : {-1.0f, 1.0f}) {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 48; ++i) {
            const float t = sx * lerp_f(0.24f, 1.30f, static_cast<float>(i) / 48.0f);
            const float y = bust_top_y(std::fabs(t)) - 0.030f;
            Vec3 pp{}, nn{};
            if (project_torso_point(t, y, 0.0076f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0019f), 6, kGold, kGoldGloss, 0.0f, true, true);
        }
    }
    // Delicate gold thread line along the inner cleavage lace border (both sides)
    for (float sx : {-1.0f, 1.0f}) {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 22; ++i) {
            const float y = lerp_f(1.115f, 1.285f, static_cast<float>(i) / 22.0f);
            const float t = sx * (cleavage_half(y) + 0.080f);
            Vec3 pp{}, nn{};
            if (project_torso_point(t, y, 0.0078f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0018f), 6, kGold, kGoldGloss, 0.0f, true, true);
        }
    }
    // Gold edge line along the bottom of the sheer yoke + centre chain from clasp to V point
    {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 72; ++i) {
            const float t = lerp_f(-1.42f, 1.42f, static_cast<float>(i) / 72.0f);
            const float y = bust_top_y(t) - 0.014f;
            Vec3 pp{}, nn{};
            if (project_torso_point(t, y, 0.0064f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0020f), 6, kGold, kGoldGloss, 0.0f, true, true);
        }
    }
    {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 14; ++i) {
            const float y = lerp_f(1.360f, 1.252f, static_cast<float>(i) / 14.0f);
            Vec3 pp{}, nn{};
            if (project_torso_point(0.0f, y, 0.0058f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0018f), 6, kGold, kGoldGloss, 0.0f, true, true);
        }
    }
}

// =============================================================================
// 8. Ruched Waist Sash, Gold Embroidery, Clasp & Hanging Chains
// =============================================================================
inline void append_sash_ornaments(MeshData& m, const CharacterGeomParams& gp) {
    // Gold piping along the top & bottom edges of the sash
    for (int edge = 0; edge < 2; ++edge) {
        std::vector<Vec3> pts;
        const int n = 96;
        for (int i = 0; i <= n; ++i) {
            const float th = lerp_f(-kPi, kPi, static_cast<float>(i) / static_cast<float>(n));
            const float y = (edge == 0) ? (sash_top_y(std::fabs(th)) - 0.004f) : (sash_bot_y(std::fabs(th)) + 0.004f);
            Vec3 pp{}, nn{};
            if (project_torso_point(th, y, 0.0074f, gp, pp, nn)) pts.push_back(pp);
        }
        if (pts.size() >= 2u) {
            append_tube(m, pts, std::vector<float>(pts.size(), 0.0032f), 8, kGold, kGoldGloss, 0.0f, true, true);
        }
    }

    // Embossed gold thread scrolls across the front quarters of the sash
    for (float sx : {-1.0f, 1.0f}) {
        {
            std::vector<Vec3> pts;
            for (int i = 0; i <= 14; ++i) {
                const float u = static_cast<float>(i) / 14.0f;
                const float th = sx * lerp_f(0.16f, 0.72f, u);
                const float y = lerp_f(1.062f, 1.030f, u) - 0.022f * std::sin(u * kPi);
                Vec3 pp{}, nn{};
                if (project_torso_point(th, y, 0.0092f, gp, pp, nn)) pts.push_back(pp);
            }
            if (pts.size() >= 2u) {
                append_tube(m, pts, std::vector<float>(pts.size(), 0.0026f), 6, kGold, kGoldGloss, 0.0f, true, true);
            }
        }
        {
            std::vector<Vec3> pts;
            for (int i = 0; i <= 14; ++i) {
                const float u = static_cast<float>(i) / 14.0f;
                const float th = sx * lerp_f(0.34f, 0.96f, u);
                const float y = lerp_f(1.006f, 1.020f, u) + 0.012f * std::sin(u * kPi);
                Vec3 pp{}, nn{};
                if (project_torso_point(th, y, 0.0092f, gp, pp, nn)) pts.push_back(pp);
            }
            if (pts.size() >= 2u) {
                append_tube(m, pts, std::vector<float>(pts.size(), 0.0024f), 6, kGold, kGoldGloss, 0.0f, true, true);
            }
        }
        for (float th : {0.56f, 0.98f, 1.42f}) {
            Vec3 pp{}, nn{};
            if (project_torso_point(sx * th, 1.048f, 0.0095f, gp, pp, nn)) {
                append_gold_filigree(m, pp, nn, 0.014f, 5, true, false);
            }
        }
    }

    // Centre sash clasp: big gold cloud filigree + sapphire + drop pendant
    {
        Vec3 pp{}, nn{};
        if (project_torso_point(0.0f, 1.046f, 0.0105f, gp, pp, nn)) {
            append_gold_filigree(m, pp, nn, 0.040f, 6, true, true, 0.30f);
            for (float sx : {-1.0f, 1.0f}) {
                append_gold_filigree(m, pp + Vec3{sx * 0.050f, 0.004f, 0.0f}, nn, 0.021f, 5, true, true);
            }
            append_gold_filigree(m, pp + Vec3{0.0f, -0.038f, 0.004f}, nn, 0.021f, 4, true, true);
            append_gem_drop(m, pp + Vec3{0.0f, -0.060f, 0.008f}, 0.034f, 0.0072f);
            add_bead(m, pp + Vec3{0.0f, -0.104f, 0.010f}, 0.0048f, kGem, kGemGloss);
        }
    }

    // Gold chains + silk tassels hanging off both hip sides of the sash
    for (float sx : {-1.0f, 1.0f}) {
        Vec3 pp{}, nn{};
        if (project_torso_point(sx * 1.12f, 1.000f, 0.0105f, gp, pp, nn)) {
            add_bead(m, pp, 0.0085f, kGoldHi, kGoldGloss);
            const Vec3 drop = pp + Vec3{sx * 0.012f, -0.052f, 0.012f};
            append_gold_chain(m, pp, drop, 0.010f, 0.0042f, 4);
            append_tassel(m, drop, 0.150f, 0.0095f, kTassel, kGold, sx * 0.006f, 0.008f);
        }
        if (project_torso_point(sx * 0.86f, 1.004f, 0.0110f, gp, pp, nn)) {
            const Vec3 drop = pp + Vec3{sx * 0.010f, -0.040f, 0.014f};
            append_gold_chain(m, pp, drop, 0.008f, 0.0038f, 3);
            append_tassel(m, drop, 0.105f, 0.0076f, kTassel, kGold, sx * 0.004f, 0.008f);
        }
    }
}

// =============================================================================
// 9. Sheer Tulle Skirt (high side slits, lace trims, centre V panel, overskirt)
// =============================================================================
inline void append_skirt(MeshData& m) {
    auto center_fn = [](float v) noexcept -> Vec3 {
        const float y = lerp_f(1.000f, 0.035f, v);
        return {bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y)};
    };
    auto wrap_phi = [](float phi) noexcept -> float {
        phi = std::fmod(phi, kTwoPi);
        return (phi < 0.0f) ? (phi + kTwoPi) : phi;
    };

    PatchMat om_all{kTulle, kChTulle, 0.65f, false};
    PatchMat im_all{{kTulle.x * 0.72f, kTulle.y * 0.72f, kTulle.z * 0.82f, 0.55f}, kChTulle, 0.40f, false};

    // --- 9a. Back panel (side seam to side seam around the back) ---
    {
        auto pos_fn = [](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(1.000f, 0.035f, v);
            const float phi = lerp_f(kSkirtSeamPhi, kTwoPi - kSkirtSeamPhi, u);
            return skirt_point(phi, y, 1.0f, 0.016f);
        };
        append_thick_patch(m, 52, 30, 0.0016f, pos_fn, center_fn, om_all, im_all, om_all, false, false, false, true);
    }

    // --- 9b. Front-side panels (front gap edge -> high outer-thigh slit -> side seam) ---
    for (float sgn : {-1.0f, 1.0f}) {
        auto pos_fn = [sgn](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(1.000f, 0.035f, v);
            const float a = skirt_phi0(y);
            const float b = std::fmax(a + 0.06f, skirt_side_edge(y));
            const float p = lerp_f(a, b, u);
            const float phi = (sgn > 0.0f) ? p : (kTwoPi - p);
            return skirt_point(phi, y, 1.0f, 0.016f);
        };
        append_thick_patch(m, 22, 30, 0.0016f, pos_fn, center_fn, om_all, im_all, om_all, true, false, false, true);
    }

    // --- 9c. Scalloped lace strips on every exposed skirt edge ---
    auto add_edge_lace = [&](bool front_side, float sgn, int which, float y_top, float y_bot) {
        // which: 0 = front gap edge, 1 = slit/side-seam edge
        auto pos_fn = [=](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(y_top, y_bot, v);
            float base = 0.0f;
            bool into_pos = true;
            if (which == 0) {
                base = (sgn > 0.0f) ? skirt_phi0(y) : (kTwoPi - skirt_phi0(y));
                into_pos = (sgn > 0.0f);
            } else if (front_side) {
                base = (sgn > 0.0f) ? skirt_side_edge(y) : (kTwoPi - skirt_side_edge(y));
                into_pos = (sgn < 0.0f);
            } else {
                base = (sgn > 0.0f) ? kSkirtSeamPhi : (kTwoPi - kSkirtSeamPhi);
                into_pos = (sgn > 0.0f);
            }
            const float w = 0.055f * (1.0f + 0.22f * std::fabs(std::sin(y * 64.0f)));
            const float phi = wrap_phi(into_pos ? (base + u * w) : (base - u * w));
            return skirt_point(phi, y, 1.004f, 0.016f);
        };
        PatchMat om{kTulleLace, kChTulle, 0.55f, false};
        PatchMat im{{kTulleLace.x, kTulleLace.y, kTulleLace.z, 0.55f}, kChTulle, 0.45f, false};
        PatchMat rm = om;
        append_thick_patch(m, 2, 26, 0.0018f, pos_fn, center_fn, om, im, rm, true, false, false, true);
    };
    for (float sgn : {-1.0f, 1.0f}) {
        add_edge_lace(true, sgn, 0, 0.990f, 0.040f);   // front gap edge
        add_edge_lace(true, sgn, 1, 0.990f, 0.040f);   // slit / side edge
        add_edge_lace(false, sgn, 1, 0.990f, 0.040f);  // back panel seam edge
    }

    // --- 9d. Scalloped lace hem strips (back panel + both front-side panels) ---
    {
        auto pos_fn = [](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(0.036f, 0.100f, v);
            const float phi = lerp_f(kSkirtSeamPhi + 0.01f, kTwoPi - kSkirtSeamPhi - 0.01f, u);
            return skirt_point(phi, y, 1.004f, 0.016f);
        };
        PatchMat om{kTulleLace, kChTulle, 0.55f, false};
        PatchMat im{{kTulleLace.x, kTulleLace.y, kTulleLace.z, 0.55f}, kChTulle, 0.45f, false};
        PatchMat rm = om;
        append_thick_patch(m, 48, 2, 0.0018f, pos_fn, center_fn, om, im, rm, false, false, true, false);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        auto pos_fn = [sgn](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(0.036f, 0.100f, v);
            const float a = skirt_phi0(0.100f);
            const float b = std::fmax(a + 0.07f, skirt_side_edge(0.100f));
            const float p = lerp_f(a + 0.01f, b - 0.01f, u);
            const float phi = (sgn > 0.0f) ? p : (kTwoPi - p);
            return skirt_point(phi, y, 1.004f, 0.016f);
        };
        PatchMat om{kTulleLace, kChTulle, 0.55f, false};
        PatchMat im{{kTulleLace.x, kTulleLace.y, kTulleLace.z, 0.55f}, kChTulle, 0.45f, false};
        PatchMat rm = om;
        append_thick_patch(m, 20, 2, 0.0018f, pos_fn, center_fn, om, im, rm, false, false, true, false);
    }

    // --- 9e. Gold piping along every skirt edge + hem ---
    auto add_edge_gold = [&](auto&& phi_fn, float y_top, float y_bot) {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 28; ++i) {
            const float t = static_cast<float>(i) / 28.0f;
            const float y = lerp_f(y_top, y_bot, t);
            pts.push_back(skirt_point(wrap_phi(phi_fn(y)), y, 1.010f, 0.016f));
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0028f), 6, kGold, kGoldGloss, 0.0f, true, true);
    };
    for (float sgn : {-1.0f, 1.0f}) {
        add_edge_gold([sgn](float y) noexcept { return (sgn > 0.0f) ? (skirt_phi0(y) - 0.004f) : (kTwoPi - skirt_phi0(y) + 0.004f); }, 0.990f, 0.042f);
        add_edge_gold([sgn](float y) noexcept { return (sgn > 0.0f) ? (skirt_side_edge(y) + 0.004f) : (kTwoPi - skirt_side_edge(y) - 0.004f); }, 0.990f, 0.042f);
        add_edge_gold([sgn](float) noexcept { return (sgn > 0.0f) ? (kSkirtSeamPhi - 0.004f) : (kTwoPi - kSkirtSeamPhi + 0.004f); }, 0.990f, 0.042f);
    }
    {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 64; ++i) {
            const float t = static_cast<float>(i) / 64.0f;
            const float phi = lerp_f(kSkirtSeamPhi + 0.005f, kTwoPi - kSkirtSeamPhi - 0.005f, t);
            pts.push_back(skirt_point(phi, 0.040f, 1.010f, 0.016f));
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0028f), 6, kGold, kGoldGloss, 0.0f, true, true);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        std::vector<Vec3> pts;
        const float a = skirt_phi0(0.042f) + 0.005f;
        const float b = std::fmax(a + 0.05f, skirt_side_edge(0.042f)) - 0.005f;
        for (int i = 0; i <= 26; ++i) {
            const float p = lerp_f(a, b, static_cast<float>(i) / 26.0f);
            const float phi = (sgn > 0.0f) ? p : (kTwoPi - p);
            pts.push_back(skirt_point(phi, 0.040f, 1.010f, 0.016f));
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0028f), 6, kGold, kGoldGloss, 0.0f, true, true);
    }

    // --- 9f. Flowing sheer overskirt layer behind/sides ---
    {
        auto pos_fn = [](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(0.985f, 0.030f, v);
            const float phi = lerp_f(1.32f, kTwoPi - 1.32f, u);
            const float mul = 1.02f + 0.14f * bunny_sdf::smoothstep_f(0.92f, 0.08f, y);
            return skirt_point(phi, y, mul, 0.032f);
        };
        const Vec4 oc{0.045f, 0.070f, 0.380f, 0.42f};
        PatchMat om{oc, kChTulle, 0.80f, false};
        PatchMat im{{oc.x, oc.y, oc.z, 0.22f}, kChTulle, 0.55f, false};
        PatchMat rm = om;
        append_thick_patch(m, 52, 24, 0.0012f, pos_fn, center_fn, om, im, rm, false, false, false, true);
    }

    // --- 9g. Centre front hanging V panel (layered deep cobalt tulle + lace edges) ---
    auto panel_pos = [](float tx, float y) noexcept -> Vec3 {
        const float half = front_panel_half(y);
        const float zc = front_panel_z(y);
        const float wrap = 0.032f * (0.45f + 0.55f * bunny_sdf::smoothstep_f(0.70f, 0.96f, y));
        return {bunny_sdf::spine_x(y) + tx * half, y, zc - wrap * tx * tx};
    };
    {
        auto pos_fn = [&](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(0.808f, 0.355f, v);
            return panel_pos(u * 2.0f - 1.0f, y);
        };
        auto center_fn_p = [](float v) noexcept -> Vec3 {
            const float y = lerp_f(0.808f, 0.355f, v);
            return {bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y) - 0.06f};
        };
        PatchMat om{kTulleDeep, kChTulle, 0.45f, false};
        PatchMat im{{kTulleDeep.x * 0.7f, kTulleDeep.y * 0.7f, kTulleDeep.z * 0.8f, 0.60f}, kChTulle, 0.30f, false};
        PatchMat rm = om;
        append_thick_patch(m, 18, 22, 0.0018f, pos_fn, center_fn_p, om, im, rm, true, true, false, true);
    }
    for (float sgn : {-1.0f, 1.0f}) {
        auto pos_fn = [&, sgn](float u, float v) noexcept -> Vec3 {
            const float y = lerp_f(0.806f, 0.360f, v);
            const float tx = sgn * lerp_f(0.80f, 1.0f, u);
            Vec3 p = panel_pos(tx, y);
            p.z += 0.0016f;
            return p;
        };
        auto center_fn_p = [](float v) noexcept -> Vec3 {
            const float y = lerp_f(0.806f, 0.360f, v);
            return {bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y) - 0.06f};
        };
        PatchMat om{kTulleLace, kChTulle, 0.50f, false};
        PatchMat im{{kTulleLace.x, kTulleLace.y, kTulleLace.z, 0.55f}, kChTulle, 0.40f, false};
        PatchMat rm = om;
        append_thick_patch(m, 2, 22, 0.0016f, pos_fn, center_fn_p, om, im, rm, true, false, false, true);

        std::vector<Vec3> pts;
        for (int i = 0; i <= 22; ++i) {
            const float y = lerp_f(0.804f, 0.362f, static_cast<float>(i) / 22.0f);
            Vec3 p = panel_pos(sgn * 0.99f, y);
            p.z += 0.0032f;
            pts.push_back(p);
        }
        append_tube(m, pts, std::vector<float>(pts.size(), 0.0026f), 6, kGold, kGoldGloss, 0.0f, true, true);
    }
    {
        for (int i = 0; i < 4; ++i) {
            const float y = 0.640f - 0.060f * static_cast<float>(i);
            Vec3 p = panel_pos(0.0f, y);
            p.z += 0.0045f;
            append_gold_filigree(m, p, {0.0f, 0.05f, 1.0f}, 0.016f - 0.002f * static_cast<float>(i), 4, true, false);
        }
    }
}

// =============================================================================
// 10. Navel Pendant, Back Bow & Thigh Filigree
// =============================================================================
inline void append_waist_cascade(MeshData& m, const CharacterGeomParams& gp) {
    // Gold shield pendant hanging below the navel cutout with a triple tassel cascade
    Vec3 c{}, nn{};
    if (project_torso_point(0.0f, 0.790f, 0.0105f, gp, c, nn)) {
        // link chain from navel bottom to the pendant
        Vec3 top_c{};
        Vec3 n2{};
        if (project_torso_point(0.0f, 0.816f, 0.0095f, gp, top_c, n2)) {
            append_gold_chain(m, top_c, c + Vec3{0.0f, 0.026f, 0.004f}, 0.0f, 0.0036f, 3);
        }
        append_gold_filigree(m, c, nn, 0.034f, 4, true, true, 0.78f);
        for (float sx : {-1.0f, 1.0f}) {
            append_gold_filigree(m, c + Vec3{sx * 0.040f, -0.004f, -0.004f}, nn, 0.016f, 4, true, true);
        }
        add_bead(m, c + Vec3{0.0f, -0.030f, 0.006f}, 0.0065f, kGem, kGemGloss);
        append_tassel(m, c + Vec3{0.0f, -0.038f, 0.008f}, 0.260f, 0.0120f, kTassel, kGold, 0.0f, 0.020f);
        append_tassel(m, c + Vec3{-0.028f, -0.034f, 0.006f}, 0.195f, 0.0098f, kTassel, kGold, -0.004f, 0.018f);
        append_tassel(m, c + Vec3{0.028f, -0.034f, 0.006f}, 0.210f, 0.0100f, kTassel, kGold, 0.004f, 0.018f);
    }
}

inline void append_back_bow_and_ornaments(MeshData& m, const CharacterGeomParams& gp) {
    // ---- 10a. Collar back filigree + spine tassel ----
    {
        Vec3 c{}, nn{};
        if (project_torso_point(kPi, 1.404f, 0.010f, gp, c, nn)) {
            append_gold_filigree(m, c, nn, 0.020f, 5, true, true);
            Vec3 p0 = c + Vec3{0.0f, -0.020f, -0.004f};
            for (int i = 0; i < 3; ++i) {
                add_bead(m, p0 + Vec3{0.0f, -0.018f * static_cast<float>(i + 1), -0.006f * static_cast<float>(i + 1)}, 0.0036f, kGoldHi, kGoldGloss);
            }
            const Vec3 top_t = p0 + Vec3{0.0f, -0.074f, -0.020f};
            append_tassel(m, top_t, 0.135f, 0.0090f, kTassel, kGold, 0.0f, -0.010f);
        }
    }

    // ---- 10b. Satin bow at the back waist ----
    Vec3 bp{}, bn{};
    if (!project_torso_point(kPi, 1.046f, 0.013f, gp, bp, bn)) return;
    // two satin loops
    for (float sx : {-1.0f, 1.0f}) {
        add_ellipsoid_axes(m, bp + Vec3{sx * 0.058f, 0.012f, 0.0f} + bn * 0.016f,
                           {0.062f, sx * 0.014f, 0.0f}, {sx * 0.016f, 0.038f, 0.0f}, bn * 0.024f,
                           6, 16, kSatin, 0.62f, kChSatin);
        add_ellipsoid_axes(m, bp + Vec3{sx * 0.048f, 0.030f, 0.0f} + bn * 0.012f,
                           {0.030f, sx * 0.010f, 0.0f}, {sx * 0.010f, 0.024f, 0.0f}, bn * 0.016f,
                           5, 12, kSatin, 0.70f, kChSatin);
    }
    // knot + gold centrepiece
    add_ellipsoid_axes(m, bp + bn * 0.020f, {0.024f, 0.0f, 0.0f}, {0.0f, 0.030f, 0.0f}, bn * 0.020f,
                       5, 12, kSatin, 0.66f, kChSatin);
    append_gold_filigree(m, bp + bn * 0.042f, bn, 0.030f, 6, true, true);

    // two long satin streamers draped OUTSIDE the skirt with gold ends + tassels
    auto back_z_out = [](float y) noexcept -> float {
        return bunny_sdf::spine_z(y) - skirt_prof(y).rzb - 0.030f;
    };
    const float bx = bp.x;
    {
        const Vec3 p0{bx + 0.010f, 1.026f, bp.z - 0.035f};
        const Vec3 p1{bx + 0.022f, 0.930f, back_z_out(0.930f)};
        const Vec3 p2{bx + 0.044f, 0.810f, back_z_out(0.810f)};
        const Vec3 p3{bx + 0.036f, 0.690f, back_z_out(0.690f)};
        auto pos_fn = [&](float u, float v) noexcept -> Vec3 {
            const Vec3 cc = bunny_head::eval_cubic_bezier(p0, p1, p2, p3, v);
            const float wv = 0.040f * (1.0f - 0.12f * v);
            return cc + Vec3{(u - 0.5f) * wv, 0.0f, 0.0f};
        };
        auto center_fn = [&](float v) noexcept -> Vec3 {
            return bunny_head::eval_cubic_bezier(p0, p1, p2, p3, v) + Vec3{0.0f, 0.0f, 0.04f};
        };
        PatchMat om{kSatin, kChSatin, 0.62f, false};
        PatchMat im{{kSatin.x * 0.7f, kSatin.y * 0.7f, kSatin.z * 0.8f, 1.0f}, kChSatin, 0.35f, false};
        PatchMat rm = om;
        append_thick_patch(m, 4, 16, 0.0030f, pos_fn, center_fn, om, im, rm, true, true, false, true);
        append_gold_filigree(m, p3 + Vec3{0.0f, -0.012f, -0.004f}, bn, 0.018f, 5, true, true);
        append_tassel(m, p3 + Vec3{0.0f, -0.030f, -0.004f}, 0.135f, 0.0088f, kTassel, kGold, 0.0f, -0.008f);
    }
    {
        const Vec3 p0{bx - 0.012f, 1.026f, bp.z - 0.035f};
        const Vec3 p1{bx - 0.030f, 0.950f, back_z_out(0.950f)};
        const Vec3 p2{bx - 0.056f, 0.860f, back_z_out(0.860f)};
        const Vec3 p3{bx - 0.048f, 0.770f, back_z_out(0.770f)};
        auto pos_fn = [&](float u, float v) noexcept -> Vec3 {
            const Vec3 cc = bunny_head::eval_cubic_bezier(p0, p1, p2, p3, v);
            const float wv = 0.036f * (1.0f - 0.12f * v);
            return cc + Vec3{(u - 0.5f) * wv, 0.0f, 0.0f};
        };
        auto center_fn = [&](float v) noexcept -> Vec3 {
            return bunny_head::eval_cubic_bezier(p0, p1, p2, p3, v) + Vec3{0.0f, 0.0f, 0.04f};
        };
        PatchMat om{kSatin, kChSatin, 0.62f, false};
        PatchMat im{{kSatin.x * 0.7f, kSatin.y * 0.7f, kSatin.z * 0.8f, 1.0f}, kChSatin, 0.35f, false};
        PatchMat rm = om;
        append_thick_patch(m, 4, 14, 0.0030f, pos_fn, center_fn, om, im, rm, true, true, false, true);
    }
}

inline void append_thigh_filigree(MeshData& m) {
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 ctr = (sx < 0.0f) ? Vec3{-0.092f, 0.675f, -0.004f} : Vec3{0.078f, 0.668f, 0.010f};
        const float rr = (sx < 0.0f) ? 0.075f : 0.073f;
        const Vec3 dir = nrm3({sx * 0.93f, 0.0f, 0.36f}, {sx, 0.0f, 0.0f});
        const Vec3 c = ctr + dir * (rr + 0.004f);
        append_gold_filigree(m, c, dir, 0.030f, 6, true, true);
        for (float s : {-1.0f, 1.0f}) {
            append_gold_filigree(m, c + Vec3{sx * 0.014f, 0.032f * s, 0.008f * s}, dir, 0.015f, 4, true, true);
        }
        // chain rising toward the hip + sapphire bead
        append_gold_chain(m, c + Vec3{sx * 0.004f, 0.050f, 0.002f}, c + Vec3{sx * 0.022f, 0.130f, -0.008f}, 0.012f, 0.0040f, 5);
        add_bead(m, c + Vec3{sx * 0.020f, -0.026f, 0.006f}, 0.0056f, kGem, kGemGloss);
        // long silk tassel down the outer thigh
        append_tassel(m, c + Vec3{sx * 0.006f, -0.032f, 0.004f}, 0.180f, 0.0105f, kTassel, kGold, sx * 0.006f, 0.006f);
        append_tassel(m, c + Vec3{sx * -0.012f, -0.028f, 0.012f}, 0.120f, 0.0080f, kTassel, kGold, sx * 0.002f, 0.004f);
    }
}

// =============================================================================
// 11. Chin-Length Dark Chestnut Bob + Side-Swept Fringe + Face-Framing Locks
// =============================================================================
inline void append_bob_hair(MeshData& m, float hx, float hz) {
    static constexpr float kV[6]  = {0.00f, 0.12f, 0.30f, 0.55f, 0.80f, 1.00f};
    static constexpr float kHy[6] = {1.690f, 1.664f, 1.620f, 1.548f, 1.482f, 1.438f};
    static constexpr float kRx[6] = {0.030f, 0.086f, 0.110f, 0.119f, 0.120f, 0.113f};
    static constexpr float kRz[6] = {0.032f, 0.088f, 0.113f, 0.118f, 0.113f, 0.107f};
    static constexpr float kGap[6] = {0.05f, 0.62f, 1.06f, 1.16f, 1.10f, 1.06f};
    const float ccx = hx;
    const float ccz = hz + 0.004f;

    auto hair_pos = [&](float u, float v) noexcept -> Vec3 {
        const float y = bunny_sdf::eval_profile(v, kV, kHy, 6);
        const float rx = bunny_sdf::eval_profile(v, kV, kRx, 6);
        const float rz = bunny_sdf::eval_profile(v, kV, kRz, 6);
        const float gap = bunny_sdf::eval_profile(v, kV, kGap, 6);
        const float theta = lerp_f(gap, kTwoPi - gap, u);
        // Chin-length inward curl at the hem: slight bounce at 80% then tuck inward
        const float t_end = clamp_val((v - 0.68f) / 0.32f, 0.0f, 1.0f);
        const float curl = 1.0f + 0.045f * std::sin(t_end * kPi) - 0.055f * bunny_sdf::smoothstep_f(0.80f, 1.0f, v);
        return {ccx + std::sin(theta) * rx * curl, y, ccz + std::cos(theta) * rz * curl};
    };
    auto hair_center = [&](float v) noexcept -> Vec3 {
        const float y = bunny_sdf::eval_profile(v, kV, kHy, 6);
        return {ccx, y - 0.020f, ccz};
    };
    PatchMat om{kHairRoot, 2.0f, 0.0f, true};
    PatchMat im{kHairTip, 2.0f, 0.0f, true};
    PatchMat rm{kHairTip, 0.0f, 0.40f, false};
    append_thick_patch(m, 44, 26, 0.014f, hair_pos, hair_center, om, im, rm, false, false, true, true);
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({ccx, 1.664f, ccz - 0.002f}, {0.072f, 0.030f, 0.076f}, 8, 16, kHairRoot);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {2.0f, clamp_val((1.70f - m.vertices[i].pos.y) / 0.22f, 0.0f, 1.0f)};
        }
    }

    // Side-swept layered fringe: longer sweeping locks on the -X (viewer left) brow side
    struct BangSpec { float x0, y0, z0; float x1, y1, z1; float x2, y2, z2; float x3, y3, z3; float w0, w1, w2, th; };
    const BangSpec bangs[15] = {
        // centre wisps softly crossing the brow line
        { 0.004f, 1.652f, 0.040f,  0.006f, 1.634f, 0.090f,  0.006f, 1.596f, 0.107f,  0.004f, 1.566f, 0.105f, 0.0150f, 0.0140f, 0.0032f, 0.0042f},
        {-0.010f, 1.652f, 0.039f, -0.016f, 1.633f, 0.089f, -0.018f, 1.590f, 0.106f, -0.022f, 1.562f, 0.104f, 0.0155f, 0.0145f, 0.0034f, 0.0042f},
        { 0.018f, 1.652f, 0.039f,  0.022f, 1.633f, 0.089f,  0.022f, 1.594f, 0.106f,  0.020f, 1.572f, 0.104f, 0.0150f, 0.0140f, 0.0032f, 0.0042f},
        // inner brow-framing locks (longer on the -X side, shorter swept lock on +X)
        {-0.026f, 1.650f, 0.037f, -0.034f, 1.630f, 0.087f, -0.036f, 1.588f, 0.104f, -0.040f, 1.556f, 0.102f, 0.0155f, 0.0142f, 0.0016f, 0.0044f},
        { 0.031f, 1.650f, 0.037f,  0.038f, 1.630f, 0.087f,  0.038f, 1.592f, 0.104f,  0.034f, 1.578f, 0.102f, 0.0150f, 0.0138f, 0.0016f, 0.0044f},
        {-0.042f, 1.648f, 0.035f, -0.052f, 1.627f, 0.085f, -0.055f, 1.586f, 0.102f, -0.058f, 1.552f, 0.100f, 0.0165f, 0.0150f, 0.0017f, 0.0046f},
        { 0.045f, 1.648f, 0.035f,  0.054f, 1.627f, 0.085f,  0.055f, 1.586f, 0.102f,  0.050f, 1.568f, 0.100f, 0.0160f, 0.0145f, 0.0017f, 0.0046f},
        {-0.058f, 1.645f, 0.030f, -0.071f, 1.622f, 0.080f, -0.075f, 1.580f, 0.097f, -0.076f, 1.540f, 0.095f, 0.0172f, 0.0156f, 0.0018f, 0.0048f},
        { 0.061f, 1.645f, 0.030f,  0.074f, 1.622f, 0.080f,  0.076f, 1.582f, 0.097f,  0.070f, 1.562f, 0.095f, 0.0172f, 0.0156f, 0.0018f, 0.0048f},
        // temple locks cascading in front of the ears toward the jaw
        {-0.072f, 1.642f, 0.024f, -0.089f, 1.614f, 0.072f, -0.094f, 1.556f, 0.090f, -0.086f, 1.506f, 0.089f, 0.0185f, 0.0170f, 0.0020f, 0.0052f},
        { 0.075f, 1.642f, 0.024f,  0.091f, 1.614f, 0.072f,  0.096f, 1.560f, 0.090f,  0.086f, 1.512f, 0.089f, 0.0185f, 0.0170f, 0.0020f, 0.0052f},
        {-0.082f, 1.640f, 0.016f, -0.102f, 1.606f, 0.064f, -0.107f, 1.526f, 0.080f, -0.098f, 1.458f, 0.080f, 0.0200f, 0.0185f, 0.0024f, 0.0056f},
        { 0.082f, 1.640f, 0.016f,  0.102f, 1.606f, 0.064f,  0.107f, 1.530f, 0.080f,  0.098f, 1.464f, 0.080f, 0.0200f, 0.0185f, 0.0024f, 0.0056f},
        // temple-corner fill wisps closing the forehead corners
        {-0.090f, 1.638f, 0.008f, -0.108f, 1.596f, 0.054f, -0.111f, 1.536f, 0.072f, -0.102f, 1.486f, 0.074f, 0.0215f, 0.0195f, 0.0026f, 0.0056f},
        { 0.090f, 1.638f, 0.008f,  0.108f, 1.596f, 0.054f,  0.111f, 1.540f, 0.072f,  0.102f, 1.492f, 0.074f, 0.0215f, 0.0195f, 0.0026f, 0.0056f},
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

    // Inner cheek-hugging side locks (curling inward at the jaw)
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 out_s = nrm3({sx * 0.90f, 0.04f, 0.45f}, {sx, 0.0f, 0.0f});
        bunny_head::add_hair_ribbon(m,
            {hx + sx * 0.086f, 1.630f, hz + 0.030f},
            {hx + sx * 0.104f, 1.565f, hz + 0.058f},
            {hx + sx * 0.099f, 1.498f, hz + 0.068f},
            {hx + sx * 0.076f, 1.452f, hz + 0.058f},
            out_s, 0.019f, 0.018f, 0.0026f, 0.0060f, 12, kHairRoot, kHairTip);
    }

    // Surface strand accents over the bob shell
    struct StrandSpec { float th; float y1, y2, y3; float w0, w1; };
    const StrandSpec strands[10] = {
        { 1.25f, 1.640f, 1.560f, 1.450f, 0.020f, 0.030f},
        { 1.62f, 1.648f, 1.560f, 1.444f, 0.022f, 0.032f},
        { 2.00f, 1.652f, 1.560f, 1.442f, 0.024f, 0.034f},
        { 2.36f, 1.652f, 1.560f, 1.440f, 0.024f, 0.034f},
        { 2.70f, 1.650f, 1.560f, 1.440f, 0.024f, 0.034f},
        { 3.05f, 1.650f, 1.560f, 1.442f, 0.024f, 0.034f},
        { 3.40f, 1.652f, 1.560f, 1.444f, 0.024f, 0.032f},
        { 3.78f, 1.650f, 1.560f, 1.446f, 0.022f, 0.030f},
        { 4.16f, 1.642f, 1.560f, 1.450f, 0.020f, 0.030f},
        { 4.55f, 1.636f, 1.556f, 1.454f, 0.018f, 0.028f},
    };
    for (const auto& s : strands) {
        const float dx = std::sin(s.th), dz = std::cos(s.th);
        const Vec3 out_h = nrm3({dx, 0.10f, dz}, {0.0f, 0.0f, 1.0f});
        auto at = [&](float y, float r) noexcept -> Vec3 { return {hx + dx * r, y, hz + 0.004f + dz * r}; };
        bunny_head::add_hair_ribbon(m,
            at(1.672f, 0.052f),
            {hx + dx * 0.105f, s.y1, hz + 0.004f + dz * 0.105f},
            at(s.y2, 0.121f),
            at(s.y3, 0.108f),
            out_h, s.w0, s.w1, 0.004f, 0.0075f, 12, kHairRoot, kHairTip);
    }
}

// =============================================================================
// 12. Left-Temple Enamel/Gold Flower, Tassels & Tassel Earrings
// =============================================================================
inline void append_hair_ornament_and_earrings(MeshData& m, float hx, float hz) {
    const Vec3 n_side = nrm3({0.86f, 0.34f, 0.38f}, {1.0f, 0.0f, 0.0f});
    const Vec3 fc{hx + 0.116f, 1.632f, hz + 0.036f};

    // Gold twin loops arching above the flower
    for (int k = 0; k < 2; ++k) {
        const Vec3 lc = fc + Vec3{-0.012f + 0.026f * static_cast<float>(k), 0.046f, -0.006f} - n_side * 0.006f;
        append_axis_ring(m, lc, n_side, 0.019f, 0.0036f, kGold, kGoldGloss, 0.0f, 22);
    }
    // Main blue-enamel flower with gold filigree petals & sapphire centre
    append_gold_filigree(m, fc, n_side, 0.042f, 5, true, true, 0.45f);
    // Gold fan blades behind the flower
    {
        const Vec3 up = nrm3({-0.48f, 1.0f, 0.10f}, {0.0f, 1.0f, 0.0f});
        const Vec3 fw = nrm3({0.42f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f});
        for (int k = 0; k < 3; ++k) {
            const float a = (static_cast<float>(k) - 1.0f) * 0.52f;
            const Vec3 rd = nrm3(up * std::cos(a) + fw * std::sin(a), up);
            const Vec3 sd = nrm3(cross(n_side, rd), {0.0f, 0.0f, 1.0f});
            add_ellipsoid_axes(m, fc + rd * 0.040f - n_side * 0.010f, rd * 0.030f, sd * 0.012f, n_side * 0.006f,
                               4, 8, kGold, kGoldGloss);
        }
        const Vec3 pin_a = fc + nrm3({0.55f, 0.62f, -0.30f}, {0.6f, 0.6f, 0.0f}) * 0.060f - n_side * 0.012f;
        const Vec3 pin_b = fc + nrm3({-0.70f, -0.30f, -0.36f}, {-0.7f, -0.3f, 0.0f}) * 0.085f - n_side * 0.012f;
        m.add_tapered_limb(pin_a, pin_b, 0.0042f, 0.0028f, 6, kGold, true);
        add_bead(m, pin_a, 0.0075f, kGoldHi, kGoldGloss);
    }

    // Small dangling blue flower + bead chain + two long silk tassels below the ornament
    {
        const Vec3 d0 = fc + Vec3{0.012f, -0.040f, 0.008f};
        append_gold_filigree(m, d0 + Vec3{0.0f, -0.022f, 0.004f}, {0.0f, 0.0f, 1.0f}, 0.013f, 5, true, true);
        for (int i = 0; i < 3; ++i) {
            add_bead(m, d0 + Vec3{0.004f * static_cast<float>(i), -0.056f - 0.016f * static_cast<float>(i), 0.004f}, 0.0048f - 0.0004f * static_cast<float>(i), kGoldHi, kGoldGloss);
        }
        append_tassel(m, d0 + Vec3{0.010f, -0.112f, 0.004f}, 0.150f, 0.0105f, kTassel, kGold, 0.006f, 0.012f);
    }
    {
        const Vec3 d1 = fc + Vec3{-0.024f, -0.034f, -0.010f};
        for (int i = 0; i < 2; ++i) {
            add_bead(m, d1 + Vec3{0.0f, -0.020f - 0.014f * static_cast<float>(i), 0.0f}, 0.0042f, kGoldHi, kGoldGloss);
        }
        append_tassel(m, d1 + Vec3{0.0f, -0.060f, 0.0f}, 0.110f, 0.0082f, kTassel, kGold, 0.0f, 0.008f);
    }
    // Gold fan pin with a third short tassel on the upper temple
    {
        const Vec3 p0 = fc + Vec3{0.030f, 0.020f, -0.026f};
        append_gold_filigree(m, p0, n_side, 0.018f, 4, true, false);
        append_tassel(m, p0 + Vec3{0.004f, -0.020f, 0.0f}, 0.085f, 0.0064f, kTassel, kGold, 0.002f, 0.006f);
    }

    // Tassel earrings on both ears (gold filigree stud + gem bead + long tassel)
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 stud{hx + sx * 0.108f, 1.456f, hz + 0.066f};
        append_gold_filigree(m, stud, {sx * 0.45f, 0.10f, 1.0f}, 0.010f, 4, false, true);
        add_bead(m, stud + Vec3{0.0f, -0.020f, 0.002f}, 0.0046f, kGoldHi, kGoldGloss);
        add_bead(m, stud + Vec3{0.0f, -0.034f, 0.002f}, 0.0040f, kGem, kGemGloss);
        append_tassel(m, stud + Vec3{0.0f, -0.044f, 0.002f}, 0.105f, 0.0068f, kTassel, kGold, sx * 0.004f, 0.004f);
    }
}

// =============================================================================
// 13. Warm-Amber Face Recipe (alternate face texture slot: CharacterSpec.face_variant = 1)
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
// 14. Top-Level Character Builder (CharacterRegistry BuildCharacterMeshFn)
// =============================================================================
[[nodiscard]] inline MeshData build_linglong_azure(const CharacterBuildContext& ctx) {
    const CharacterGeomParams gp = ctx.geom ? *ctx.geom : CharacterGeomParams{};

    // 1. Shared SDF base body (torso + bust + glutes + legs + arms sockets), or caller cache
    MeshData base;
    if (ctx.cached_sdf_base) {
        base = *ctx.cached_sdf_base;
    } else {
        base = bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    }
    MeshData m = base;

    // 1b. Strip the baked-in legacy parametric arms (last 2 x 27 x 21 verts: hanging arm + tray arm)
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

    // 2. Bare lower body: bypass the fishnet-stocking shader channel into bare porcelain skin path
    for (auto& v : m.vertices) {
        if (v.pos.y < 1.000f && v.uv.x > 0.5f && v.uv.x < 1.5f) {
            v.uv = {0.0f, 0.20f};
        }
    }

    // 3. Opaque cloth shells: satin cups, lace trims, brocade sash
    append_clipped_shell(m, base, gp, 1.06f, 1.36f, 0.0046f, kChSatin, 0.95f, kSatin, sdist_cups);
    append_clipped_shell(m, base, gp, 1.06f, 1.36f, 0.0064f, kChSatin, 0.32f, kLace, sdist_lace_top);
    append_clipped_shell(m, base, gp, 1.06f, 1.36f, 0.0060f, kChSatin, 0.32f, kLace, sdist_lace_inner);
    append_clipped_shell(m, base, gp, 0.93f, 1.13f, 0.0058f, kChSatin, 0.55f, kSatinDeep, sdist_sash);

    // 4. Collar + throat clasp + gold thread work on the bodice
    append_collar(m);
    append_bust_threads(m, gp);

    // 5. Sheer tulle layers (alpha blended): yoke, abdomen wrap, skirt, overskirt, centre panel
    const float tulle_opacity = clamp_val(ctx.custom_param("tulle_opacity", 0.82f), 0.20f, 1.00f);
    const float skirt_flare   = clamp_val(ctx.custom_param("skirt_flare", 1.00f), 0.70f, 1.45f);
    const float sleeve_volume = clamp_val(ctx.custom_param("sleeve_volume", 1.00f), 0.70f, 1.45f);

    append_clipped_shell(m, base, gp, 1.22f, 1.42f, 0.0030f, kChTulle, 0.75f, kYoke, sdist_yoke);
    append_clipped_shell(m, base, gp, 1.22f, 1.36f, 0.0048f, kChTulle, 0.55f, kTulleLace, sdist_yoke_lace);
    append_clipped_shell(m, base, gp, 0.69f, 1.01f, 0.0034f, kChTulle, 0.60f, kTulle, sdist_belly);
    // Smooth skin windows with scalloped lace frames: navel oval + both hip side cutouts
    append_body_oval(m, gp, 0.0f, 0.900f, 0.205f, 0.080f, 0.0042f, 0.0014f, 9.0f, kSkin, kTulleLace);
    append_body_oval(m, gp, 1.26f, 0.938f, 0.230f, 0.048f, 0.0042f, 0.0014f, 8.0f, kSkin, kTulleLace);
    append_body_oval(m, gp, -1.26f, 0.938f, 0.230f, 0.048f, 0.0042f, 0.0014f, 8.0f, kSkin, kTulleLace);
    const std::size_t skirt_v0 = m.vertices.size();
    append_skirt(m);
    if (std::fabs(skirt_flare - 1.0f) > 1e-4f) {
        for (std::size_t i = skirt_v0; i < m.vertices.size(); ++i) {
            auto& v = m.vertices[i];
            const float drop_t = clamp_val((0.98f - v.pos.y) / 0.94f, 0.0f, 1.0f);
            const float rad_mul = lerp_f(1.0f, skirt_flare, drop_t * drop_t);
            const float cx = bunny_sdf::spine_x(v.pos.y);
            const float cz = bunny_sdf::spine_z(v.pos.y);
            v.pos.x = cx + (v.pos.x - cx) * rad_mul;
            v.pos.z = cz + (v.pos.z - cz) * rad_mul;
        }
    }

    // 6. Gold ornaments: sash clasp/chains, navel cascade, back bow, thigh filigree
    append_sash_ornaments(m, gp);
    append_waist_cascade(m, gp);
    append_back_bow_and_ornaments(m, gp);
    append_thigh_filigree(m);

    // 7. Relaxed arms, hands, off-shoulder bell sleeves, pumps
    append_arm_tube(m, -1.0f);
    append_relaxed_hand(m, -1.0f, arm_keys(-1.0f)[5].c);
    append_arm_tube(m,  1.0f);
    append_relaxed_hand(m,  1.0f, arm_keys( 1.0f)[5].c);
    append_sheer_sleeve(m, -1.0f, sleeve_volume);
    append_sheer_sleeve(m,  1.0f, sleeve_volume);
    append_azure_heels(m);

    // Apply custom sheer tulle opacity override (identity at default 0.82f!)
    if (std::fabs(tulle_opacity - 0.82f) > 1e-4f) {
        const float ratio = tulle_opacity / 0.82f;
        for (auto& v : m.vertices) {
            if (v.uv.x > 4.5f) {
                v.color.w = clamp_val(v.color.w * ratio, 0.10f, 1.0f);
            }
        }
    }

    // 8. Head (shared sculpted anime head) + bob, flower & earrings
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    bunny_head::BunnyHeadRecipe hr = face_recipe();
    bunny_head::append_sculpted_anime_head(m, head_c, hr);
    append_bob_hair(m, hx, hz);
    append_hair_ornament_and_earrings(m, hx, hz);

    // 9. Outward CCW winding everywhere (inverted-hull outline correctness)
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace linglong
} // namespace gp::app

