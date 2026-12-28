#pragma once
// =============================================================================
// src/app/characters/suyue_sapphire.hpp — "Suyue — Sapphire Filigree"
//   Clean-slate Showcase character authored ONLY from the attached reference
//   art (front 3/4 + back view): cobalt satin halter cups with scalloped navy
//   lace, navy brocade mandarin collar and wide filigree belt, sheer tulle
//   halter / floor-length slit skirt / off-shoulder bell sleeves, gold
//   filigree + sapphire gems + blue tassels, chin-length dark-brown bob with
//   side-swept fringe, warm brown eyes (face_variant = 2).
//
//   Proportions: the shared verified SDF body (bunny_sdf_body.hpp) is reused as
//   the anatomical base; every outfit landmark (collar 1.383-1.437, cups around
//   the lobe centres, under-bust band 1.086-1.135, belt 1.022-1.100, navel
//   0.985, hip ornaments 0.92, armlets 1.20) was measured off the reference
//   image using the chin (y = 1.441 m) and the under-bust line as anchors.
//   The reference is cropped at mid-thigh, so lower legs and shoes are an
//   explicit inference (cobalt satin pumps with gold heels, grounded at y = 0).
//
//   Vertex UV channels (see character_registry.hpp):
//     uv.x < -0.5        face texture (variant 2, own warm-brown recipe)
//     uv.x in (0.5,1.5]  porcelain skin (uv.y >= 0.9 below y = 1.0 => no fishnets)
//     uv.x in (1.5,2.5]  silky hair ribbons (uv.y = strand t)
//     uv.x in (3.5,4.5]  satin / brocade / lace cloth (uv.y = sheen)
//     uv.x >  4.5        sheer tulle (vColor.a = opacity) - emitted LAST
//     uv.x in [-0.5,0.5] gold filigree, gems, tassels, hands, shoes (uv.y = gloss)
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app {
namespace suyue {

using bunny_sdf::CharacterGeomParams;

// =============================================================================
// 0. Palette (sampled from the reference art)
// =============================================================================
namespace pal {
inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kSkinDim{0.780f, 0.640f, 0.590f, 1.0f};
inline constexpr Vec4 kCobalt{0.130f, 0.190f, 0.720f, 1.0f};   // satin cups / front panel
inline constexpr Vec4 kNavy{0.060f, 0.080f, 0.300f, 1.0f};     // brocade collar / belt
inline constexpr Vec4 kLace{0.085f, 0.105f, 0.390f, 1.0f};     // scalloped lace trim
inline constexpr Vec4 kGold{0.840f, 0.630f, 0.250f, 1.0f};
inline constexpr Vec4 kGoldDeep{0.620f, 0.440f, 0.160f, 1.0f};
inline constexpr Vec4 kGem{0.100f, 0.200f, 0.950f, 1.0f};
inline constexpr Vec4 kEnamel{0.140f, 0.190f, 0.800f, 1.0f};
inline constexpr Vec4 kTasselBlue{0.130f, 0.180f, 0.780f, 1.0f};
inline constexpr Vec4 kTasselGold{0.860f, 0.700f, 0.340f, 1.0f};
inline constexpr Vec4 kHairRoot{0.300f, 0.210f, 0.170f, 1.0f};
inline constexpr Vec4 kHairTip{0.190f, 0.130f, 0.110f, 1.0f};
inline constexpr Vec4 kTulle{0.060f, 0.110f, 0.600f, 0.800f};
inline constexpr Vec4 kTulleDense{0.080f, 0.130f, 0.600f, 0.620f};
inline constexpr Vec4 kTulleSleeve{0.080f, 0.130f, 0.600f, 0.560f};
} // namespace pal

// =============================================================================
// 1. Own face recipe (CharacterSpec::face_variant = 2 - warm brown eyes)
// =============================================================================
[[nodiscard]] inline bunny_head::BunnyHeadRecipe face_recipe() noexcept {
    bunny_head::BunnyHeadRecipe r{};
    r.face_style = BunnyFaceStyle::ProceduralAnime;
    r.skin_color = pal::kSkin;
    r.hair_root = pal::kHairRoot;
    r.hair_tip = pal::kHairTip;
    r.iris_top = {0.200f, 0.100f, 0.050f};
    r.iris_mid = {0.520f, 0.300f, 0.150f};
    r.iris_glow = {0.930f, 0.680f, 0.400f};
    r.brow_color = {0.320f, 0.210f, 0.170f};
    r.blush_color = {0.980f, 0.540f, 0.560f};
    r.lip_color = {0.800f, 0.330f, 0.370f};
    return r;
}

// =============================================================================
// 2. Geometry helpers
// =============================================================================
struct Basis {
    Vec3 u{1.0f, 0.0f, 0.0f};
    Vec3 v{0.0f, 1.0f, 0.0f};
    Vec3 w{0.0f, 0.0f, 1.0f};
};

[[nodiscard]] inline Basis make_basis(Vec3 n) noexcept {
    Basis b{};
    b.w = normalize_safe(n, {0.0f, 0.0f, 1.0f});
    const Vec3 ref = (std::fabs(b.w.y) < 0.92f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    b.u = normalize_safe(cross(ref, b.w), {1.0f, 0.0f, 0.0f});
    b.v = normalize_safe(cross(b.w, b.u), {0.0f, 1.0f, 0.0f});
    return b;
}

// Ellipsoid with an explicit orthonormal frame (thin axis = w) and explicit UV channel.
inline void add_ellipsoid_basis(
    MeshData& m, Vec3 c, const Basis& b, Vec3 radii, int stacks, int slices, Vec4 col, Vec2 uv)
{
    if (stacks < 3 || slices < 4) return;
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    const float irx = 1.0f / std::fmax(radii.x, 1e-5f);
    const float iry = 1.0f / std::fmax(radii.y, 1e-5f);
    const float irz = 1.0f / std::fmax(radii.z, 1e-5f);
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
            const Vec3 nl = normalize_safe({unit.x * irx, unit.y * iry, unit.z * irz}, {0.0f, 1.0f, 0.0f});
            const Vec3 pos = c + b.u * local.x + b.v * local.y + b.w * local.z;
            const Vec3 nrm = normalize_safe(b.u * nl.x + b.v * nl.y + b.w * nl.z, {0.0f, 1.0f, 0.0f});
            m.vertices.push_back({pos, nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(slices + 1);
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b2 = a + stride;
            const uint32_t c2 = b2 + 1u;
            const uint32_t d2 = a + 1u;
            m.indices.push_back(a); m.indices.push_back(b2); m.indices.push_back(c2);
            m.indices.push_back(a); m.indices.push_back(c2); m.indices.push_back(d2);
        }
    }
}

// Body-axis centre (contrapposto spine) clamped to the torso range.
[[nodiscard]] inline Vec3 torso_center(float y) noexcept {
    const float yc = clamp_val(y, 0.85f, 1.44f);
    return {bunny_sdf::spine_x(yc), y, bunny_sdf::spine_z(yc)};
}

struct SurfPoint {
    Vec3 pos{};
    Vec3 nrm{0.0f, 0.0f, 1.0f};
};

// Newton-project a seed onto the shared torso/bust/glute SDF and lift it by offset.
[[nodiscard]] inline SurfPoint project_on_torso(Vec3 seed, float offset, const CharacterGeomParams& gp) noexcept {
    Vec3 p = seed;
    Vec3 g{0.0f, 0.0f, 1.0f};
    for (int it = 0; it < 3; ++it) {
        const float f = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
        g = bunny_sdf::evaluate_torso_shell_grad(p, gp);
        const float g2 = dot(g, g);
        if (g2 < 1e-8f) break;
        p = p - g * clamp_val(f / g2, -0.02f, 0.02f);
    }
    g = bunny_sdf::evaluate_torso_shell_grad(p, gp);
    SurfPoint sp{};
    sp.nrm = normalize_safe(g, {0.0f, 0.0f, 1.0f});
    sp.pos = p + sp.nrm * offset;
    return sp;
}

// Cloth patch that hugs the body: seed(u, v) is projected onto the SDF surface.
template <typename SeedFn>
inline void add_projected_patch(
    MeshData& m, int nu, int nv, SeedFn&& seed, float offset,
    const CharacterGeomParams& gp, Vec4 col, Vec2 uv)
{
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= nu; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(nu);
        for (int j = 0; j <= nv; ++j) {
            const float v = static_cast<float>(j) / static_cast<float>(nv);
            const SurfPoint sp = project_on_torso(seed(u, v), offset, gp);
            m.vertices.push_back({sp.pos, sp.nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(nv + 1);
    for (int i = 0; i < nu; ++i) {
        for (int j = 0; j < nv; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

// Free-hanging sheet (skirt, sleeves, panels) with finite-difference normals.
template <typename PosFn, typename SkipFn>
inline void add_sheet_ex(
    MeshData& m, int nu, int nv, PosFn&& pos_fn, Vec4 col, Vec2 uv, Vec3 ref, SkipFn&& skip)
{
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    const float e = 1e-3f;
    auto normal_at = [&](float u, float v) noexcept -> Vec3 {
        const Vec3 du = pos_fn(std::fmin(u + e, 1.0f), v) - pos_fn(std::fmax(u - e, 0.0f), v);
        const Vec3 dv = pos_fn(u, std::fmin(v + e, 1.0f)) - pos_fn(u, std::fmax(v - e, 0.0f));
        return normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
    };
    const float sign = (dot(normal_at(0.5f, 0.5f), pos_fn(0.5f, 0.5f) - ref) < 0.0f) ? -1.0f : 1.0f;

    for (int i = 0; i <= nu; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(nu);
        for (int j = 0; j <= nv; ++j) {
            const float v = static_cast<float>(j) / static_cast<float>(nv);
            const Vec3 p = pos_fn(u, v);
            m.vertices.push_back({p, normal_at(u, v) * sign, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(nv + 1);
    for (int i = 0; i < nu; ++i) {
        for (int j = 0; j < nv; ++j) {
            const float uc = (static_cast<float>(i) + 0.5f) / static_cast<float>(nu);
            const float vc = (static_cast<float>(j) + 0.5f) / static_cast<float>(nv);
            if (skip(uc, vc)) continue;
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

template <typename PosFn>
inline void add_sheet(MeshData& m, int nu, int nv, PosFn&& pos_fn, Vec4 col, Vec2 uv, Vec3 ref) {
    add_sheet_ex(m, nu, nv, pos_fn, col, uv, ref, [](float, float) { return false; });
}

// Round trim tube swept along a polyline (gold piping, cords, tassel cores).
inline void add_polyline_tube(
    MeshData& m, const std::vector<Vec3>& pts, float r, int radial, Vec4 col, Vec2 uv, bool capped = true)
{
    const std::size_t n = pts.size();
    if (n < 2 || radial < 3) return;
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    Vec3 prev_t = normalize_safe(pts[1] - pts[0], {0.0f, 1.0f, 0.0f});
    Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
    if (length_sq(fu) < 0.01f) fu = normalize_safe(cross(prev_t, {1.0f, 0.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 1.0f, 0.0f});

    for (std::size_t i = 0; i < n; ++i) {
        const Vec3 t = normalize_safe(
            pts[std::min(i + 1, n - 1)] - pts[(i > 0) ? (i - 1) : 0], prev_t);
        fu = normalize_safe(fu - t * dot(fu, t), fu);
        fv = normalize_safe(cross(t, fu), fv);
        prev_t = t;
        for (int s = 0; s <= radial; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(radial));
            const Vec3 nrm = fu * std::cos(ang) + fv * std::sin(ang);
            m.vertices.push_back({pts[i] + nrm * r, nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(radial + 1);
    for (std::size_t i = 0; i + 1 < n; ++i) {
        for (int s = 0; s < radial; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
    if (capped) {
        for (std::size_t end = 0; end < 2; ++end) {
            const std::size_t ring = (end == 0) ? 0 : (n - 1);
            const Vec3 cpos = pts[ring];
            const Vec3 cnrm = normalize_safe(
                (end == 0) ? (pts[0] - pts[1]) : (pts[n - 1] - pts[n - 2]), {0.0f, 1.0f, 0.0f});
            const uint32_t ci = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({cpos, cnrm, col, uv});
            for (int s = 0; s < radial; ++s) {
                const uint32_t a = base + static_cast<uint32_t>(ring) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u;
                if (end == 0) { m.indices.push_back(ci); m.indices.push_back(b); m.indices.push_back(a); }
                else          { m.indices.push_back(ci); m.indices.push_back(a); m.indices.push_back(b); }
            }
        }
    }
}

// Hanging silk tassel: gold cap bead + flared cone skirt.
inline void add_tassel(MeshData& m, Vec3 top, float length, float radius, Vec4 col, Vec4 cap_col) {
    const std::size_t s0 = m.vertices.size();
    m.add_ellipsoid({top.x, top.y, top.z}, {radius * 0.80f, radius * 0.62f, radius * 0.80f}, 4, 8, cap_col);
    m.add_ellipsoid({top.x, top.y - radius * 0.9f, top.z}, {radius * 0.55f, radius * 0.40f, radius * 0.55f}, 3, 6, cap_col);
    bunny_sdf::tag_accessory_range(m, s0, 0.86f);

    static constexpr int kRings = 5;
    static constexpr int kRadial = 10;
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= kRings; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kRings);
        const float y = top.y - radius * 1.1f - length * t;
        const float r = radius * (0.62f + 0.38f * t) * (1.0f + 0.10f * std::sin(t * kPi));
        for (int s = 0; s <= kRadial; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadial));
            const float ca = std::cos(ang), sa = std::sin(ang);
            const Vec3 nrm = normalize_safe({ca, 0.18f, sa}, {ca, 0.0f, sa});
            m.vertices.push_back({{top.x + ca * r, y, top.z + sa * r}, nrm, col, {0.0f, 0.24f}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kRadial + 1);
    for (int i = 0; i < kRings; ++i) {
        for (int s = 0; s < kRadial; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
    const uint32_t ci = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{top.x, top.y - radius * 1.1f - length, top.z}, {0.0f, -1.0f, 0.0f}, col, {0.0f, 0.24f}});
    for (int s = 0; s < kRadial; ++s) {
        const uint32_t a = base + static_cast<uint32_t>(kRings) * stride + static_cast<uint32_t>(s);
        m.indices.push_back(ci); m.indices.push_back(a); m.indices.push_back(a + 1u);
    }
}

// Bead chain with a parabolic sag between two anchor points.
inline void add_chain(MeshData& m, Vec3 a, Vec3 b, float sag, int links, float r, Vec4 col, float gloss = 0.86f) {
    const std::size_t s0 = m.vertices.size();
    links = std::max(2, links);
    for (int i = 0; i <= links; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(links);
        Vec3 p = lerp_v3(a, b, t);
        p.y -= sag * 4.0f * t * (1.0f - t);
        m.add_ellipsoid(p, {r, r * 1.25f, r}, 3, 6, col);
    }
    bunny_sdf::tag_accessory_range(m, s0, gloss);
}

// Gold filigree rosette with enamel petals, gem centre and an outer bead ring.
inline void add_rosette(
    MeshData& m, Vec3 center, Vec3 normal, float radius, int petals,
    Vec4 petal_col, Vec4 gold, Vec4 gem, float petal_gloss, float gem_gloss, bool bead_ring = true)
{
    const Basis b = make_basis(normal);
    for (int i = 0; i < petals; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(petals));
        const Vec3 dir = b.u * std::cos(a) + b.v * std::sin(a);
        Basis pb{};
        pb.u = dir;
        pb.w = b.w;
        pb.v = normalize_safe(cross(b.w, dir), b.v);
        const Vec3 pc = center + dir * (radius * 0.56f);
        add_ellipsoid_basis(m, pc - b.w * (radius * 0.03f), pb,
                            {radius * 0.50f, radius * 0.36f, radius * 0.09f}, 4, 8, gold, {0.0f, 0.86f});
        add_ellipsoid_basis(m, pc + b.w * (radius * 0.05f), pb,
                            {radius * 0.40f, radius * 0.28f, radius * 0.10f}, 4, 8, petal_col, {0.0f, petal_gloss});
    }
    add_ellipsoid_basis(m, center + b.w * (radius * 0.16f), b,
                        {radius * 0.27f, radius * 0.27f, radius * 0.17f}, 5, 8, gem, {0.0f, gem_gloss});
    if (bead_ring) {
        const int beads = std::max(8, petals * 3);
        for (int i = 0; i < beads; ++i) {
            const float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(beads));
            const Vec3 dir = b.u * std::cos(a) + b.v * std::sin(a);
            add_ellipsoid_basis(m, center + dir * (radius * 1.04f), b,
                                {radius * 0.085f, radius * 0.085f, radius * 0.085f}, 3, 6, gold, {0.0f, 0.86f});
        }
    }
}

// Row of flattened lace scallops along a curve.
inline void add_scallops(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<Vec3>& nrms,
    float r, Vec4 col, Vec2 uv, float squash = 0.34f)
{
    const std::size_t n = std::min(pts.size(), nrms.size());
    for (std::size_t i = 0; i < n; ++i) {
        const Basis b = make_basis(nrms[i]);
        add_ellipsoid_basis(m, pts[i], b, {r, r, r * squash}, 3, 6, col, uv);
    }
}

inline void add_projected_edge_tube(
    MeshData& m, const std::vector<Vec3>& seeds, float offset, float r, int radial,
    const CharacterGeomParams& gp, Vec4 col, float gloss)
{
    std::vector<Vec3> pts;
    pts.reserve(seeds.size());
    for (const Vec3& s : seeds) pts.push_back(project_on_torso(s, offset, gp).pos);
    add_polyline_tube(m, pts, r, radial, col, {0.0f, gloss}, true);
}

// =============================================================================
// 3. Body: shared SDF base (bunny arms stripped) + own arms / hands / shoes
// =============================================================================
struct ArmKey {
    Vec3 c;
    float r;
};

[[nodiscard]] inline const std::array<ArmKey, 6>& arm_keys(bool plus_x) noexcept {
    static constexpr std::array<ArmKey, 6> kNegX = {{
        {{-0.154f, 1.306f, -0.008f}, 0.0340f},
        {{-0.172f, 1.262f, -0.011f}, 0.0310f},
        {{-0.194f, 1.206f, -0.014f}, 0.0285f},
        {{-0.214f, 1.118f, -0.012f}, 0.0255f},
        {{-0.222f, 1.030f,  0.004f}, 0.0235f},
        {{-0.216f, 0.948f,  0.022f}, 0.0195f}
    }};
    static constexpr std::array<ArmKey, 6> kPosX = {{
        {{ 0.158f, 1.308f, -0.004f}, 0.0340f},
        {{ 0.176f, 1.266f,  0.006f}, 0.0310f},
        {{ 0.198f, 1.214f,  0.022f}, 0.0285f},
        {{ 0.216f, 1.128f,  0.030f}, 0.0255f},
        {{ 0.226f, 1.040f,  0.040f}, 0.0235f},
        {{ 0.222f, 0.958f,  0.052f}, 0.0195f}
    }};
    return plus_x ? kPosX : kNegX;
}

// Linear lookup of the arm centreline by height (keys are monotonic in y).
[[nodiscard]] inline Vec3 arm_point(bool plus_x, float y, float& out_r) noexcept {
    const auto& k = arm_keys(plus_x);
    if (y >= k[0].c.y) { out_r = k[0].r; return k[0].c; }
    for (std::size_t i = 0; i + 1 < k.size(); ++i) {
        if (y <= k[i].c.y && y >= k[i + 1].c.y) {
            const float t = (k[i].c.y - y) / std::fmax(k[i].c.y - k[i + 1].c.y, 1e-6f);
            out_r = lerp_f(k[i].r, k[i + 1].r, t);
            return lerp_v3(k[i].c, k[i + 1].c, t);
        }
    }
    out_r = k[k.size() - 1].r;
    return k[k.size() - 1].c;
}

// The shared bake appends the bunny-pose arm tubes (right arm bent for the drink tray)
// after the legs; drop that trailing block so this character can pose its own arms.
inline void strip_bunny_arms(MeshData& m) {
    std::size_t arm_start = m.vertices.size();
    for (std::size_t i = m.vertices.size(); i-- > 0;) {
        if (m.vertices[i].pos.y < 0.10f) { arm_start = i + 1u; break; }
    }
    if (arm_start >= m.vertices.size()) return;
    std::vector<uint32_t> keep;
    keep.reserve(m.indices.size());
    for (std::size_t k = 0; k + 2u < m.indices.size(); k += 3u) {
        const uint32_t a = m.indices[k + 0u];
        const uint32_t b = m.indices[k + 1u];
        const uint32_t c = m.indices[k + 2u];
        if (a < arm_start && b < arm_start && c < arm_start) {
            keep.push_back(a); keep.push_back(b); keep.push_back(c);
        }
    }
    m.indices.swap(keep);
    m.vertices.resize(arm_start);
}

// Bare porcelain legs / hips: lift the skin arm-mask so the fishnet stocking shader
// never activates below the waist (the cleavage AO above y = 1.0 stays untouched).
inline void retag_bare_skin(MeshData& m) noexcept {
    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 1.0f) v.uv.y = 0.90f;
    }
}

inline void append_arms(MeshData& m) {
    static constexpr int kRadial = 20;
    static constexpr int kRings = 26;
    for (int side = 0; side < 2; ++side) {
        const bool plus_x = (side == 1);
        const auto& keys = arm_keys(plus_x);
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());

        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        for (int r = 0; r <= kRings; ++r) {
            const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            centers[r] = bunny_sdf::catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            rads[r] = bunny_sdf::catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
        }

        Vec3 prev_t = normalize_safe(centers[1] - centers[0], {0.0f, -1.0f, 0.0f});
        Vec3 frame_u = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
        if (length_sq(frame_u) < 0.01f) frame_u = {1.0f, 0.0f, 0.0f};
        Vec3 frame_v = normalize_safe(cross(prev_t, frame_u), {0.0f, 0.0f, 1.0f});

        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(
                centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
            frame_u = normalize_safe(frame_u - tang * dot(frame_u, tang), frame_u);
            frame_v = normalize_safe(cross(tang, frame_u), frame_v);
            prev_t = tang;
            for (int s = 0; s <= kRadial; ++s) {
                const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(kRadial));
                const Vec3 nrm = normalize_safe(frame_u * std::cos(ang) + frame_v * std::sin(ang), frame_u);
                m.vertices.push_back({centers[r] + nrm * rads[r], nrm, pal::kSkin, {1.0f, 1.0f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kRadial + 1);
        for (int r = 0; r < kRings; ++r) {
            for (int s = 0; s < kRadial; ++s) {
                const uint32_t a = base + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                const uint32_t b = a + 1u;
                const uint32_t c = a + stride;
                const uint32_t d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    }
}

inline void append_hands(MeshData& m) {
    for (int side = 0; side < 2; ++side) {
        const bool plus_x = (side == 1);
        const auto& keys = arm_keys(plus_x);
        const Vec3 wrist = keys[keys.size() - 1].c;
        const Vec3 down = normalize_safe(keys[keys.size() - 1].c - keys[keys.size() - 2].c, {0.0f, -1.0f, 0.0f});
        const Basis b = make_basis(down); // w = finger direction
        const std::size_t s0 = m.vertices.size();

        const Vec3 palm = wrist + down * 0.036f;
        add_ellipsoid_basis(m, palm, b, {0.024f, 0.013f, 0.037f}, 5, 8, pal::kSkin, {0.0f, 0.16f});
        m.add_tapered_limb(wrist - down * 0.004f, palm, 0.0185f, 0.0170f, 8, pal::kSkin, true);

        const float f_u[4]    = {-0.017f, -0.006f, 0.005f, 0.016f};
        const float f_len[4]  = {0.050f, 0.056f, 0.052f, 0.042f};
        const float f_rad[4]  = {0.0060f, 0.0063f, 0.0059f, 0.0051f};
        for (int f = 0; f < 4; ++f) {
            const Vec3 k0 = palm + down * 0.028f + b.u * f_u[f];
            const Vec3 k1 = k0 + down * (f_len[f] * 0.55f) + b.u * (f_u[f] * 0.10f);
            const Vec3 k2 = k1 + down * (f_len[f] * 0.45f) - b.u * (f_u[f] * 0.18f);
            m.add_tapered_limb(k0, k1, f_rad[f], f_rad[f] * 0.84f, 6, pal::kSkin, true);
            m.add_tapered_limb(k1, k2, f_rad[f] * 0.84f, f_rad[f] * 0.54f, 6, pal::kSkin, true);
        }
        const float tsign = plus_x ? -1.0f : 1.0f;
        const Vec3 t0 = palm + down * 0.004f + b.u * (0.020f * tsign);
        const Vec3 t1 = t0 + down * 0.030f + b.u * (0.014f * tsign);
        const Vec3 t2 = t1 + down * 0.024f + b.u * (0.004f * tsign);
        m.add_tapered_limb(t0, t1, 0.0074f, 0.0062f, 6, pal::kSkin, true);
        m.add_tapered_limb(t1, t2, 0.0062f, 0.0046f, 6, pal::kSkin, true);
        bunny_sdf::tag_accessory_range(m, s0, 0.16f);
    }
}

inline void append_shoes(MeshData& m) {
    const Vec3 ankles[2] = {{-0.076f, 0.0f, -0.014f}, {0.088f, 0.0f, 0.002f}};
    const float yaws[2] = {-0.05f, 0.16f};
    for (int fi = 0; fi < 2; ++fi) {
        const Vec3 base = ankles[fi];
        const float yaw = yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };

        const std::size_t s0 = m.vertices.size();
        m.add_ellipsoid(tf({0.0f, 0.031f, 0.066f}), {0.031f, 0.023f, 0.066f}, 6, 10, pal::kCobalt, 0.0f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.082f, -0.014f}), {0.029f, 0.030f, 0.030f}, 6, 8, pal::kCobalt, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.076f, -0.008f}), tf({0.0f, 0.024f, 0.058f}), 0.022f, 0.026f, 8, pal::kCobalt, true);
        for (std::size_t i = s0; i < m.vertices.size(); ++i) m.vertices[i].uv = {4.0f, 0.90f};

        const std::size_t s1 = m.vertices.size();
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.028f}), tf({0.0f, 0.082f, -0.016f}), 0.0065f, 0.0135f, 6, pal::kGold, true);
        m.add_ellipsoid(tf({0.0f, 0.008f, 0.060f}), {0.027f, 0.007f, 0.056f}, 5, 8, pal::kGoldDeep, 0.0f, yaw, 0.0f);
        m.add_tapered_limb(tf({0.0f, 0.108f, -0.012f}), tf({0.0f, 0.114f, -0.012f}), 0.0300f, 0.0295f, 12, pal::kGold, false);
        bunny_sdf::tag_accessory_range(m, s1, 0.86f);
    }
}


// =============================================================================
// 4. Head, chin-length bob, side-swept fringe
// =============================================================================
inline void append_hair(MeshData& m, Vec3 hc, const bunny_head::BunnyHeadRecipe& recipe) {
    // Crown cap (sits just inside the front facial plane, outside everywhere else)
    const std::size_t s0 = m.vertices.size();
    m.add_ellipsoid({hc.x, 1.578f, hc.z - 0.018f}, {0.107f, 0.104f, 0.109f}, 10, 16, recipe.hair_root);
    m.add_ellipsoid({hc.x, 1.535f, hc.z - 0.048f}, {0.103f, 0.090f, 0.088f}, 8, 14, recipe.hair_tip);
    for (std::size_t i = s0; i < m.vertices.size(); ++i) {
        const float t = clamp_val((1.68f - m.vertices[i].pos.y) / 0.24f, 0.0f, 1.0f);
        m.vertices[i].uv = {2.0f, t};
    }

    // Back and side bob strands (chin-length, tips curling inward)
    const int kBack = 11;
    for (int i = 0; i < kBack; ++i) {
        const float a = lerp_f(100.0f, 260.0f, static_cast<float>(i) / static_cast<float>(kBack - 1)) * kDegToRad;
        const float sa = std::sin(a), ca = std::cos(a);
        const float hem = 1.452f + 0.010f * std::cos(a * 3.0f);
        bunny_head::add_hair_ribbon(m,
            {hc.x + 0.030f * sa, 1.674f, hc.z - 0.020f + 0.030f * ca},
            {hc.x + 0.118f * sa, 1.640f, hc.z - 0.020f + 0.118f * ca},
            {hc.x + 0.130f * sa, 1.530f, hc.z - 0.020f + 0.130f * ca},
            {hc.x + 0.100f * sa, hem,    hc.z - 0.020f + 0.100f * ca},
            {sa, 0.0f, ca}, 0.030f, 0.034f, 0.007f, 0.0078f, 12, recipe.hair_root, recipe.hair_tip);
    }
    // Cheek-framing side locks (in front of the ears)
    for (float s : {-1.0f, 1.0f}) {
        const float a = s * 64.0f * kDegToRad;
        const float sa = std::sin(a), ca = std::cos(a);
        bunny_head::add_hair_ribbon(m,
            {hc.x + 0.026f * sa, 1.672f, hc.z - 0.010f + 0.026f * ca},
            {hc.x + 0.112f * sa, 1.642f, hc.z - 0.010f + 0.112f * ca},
            {hc.x + 0.124f * sa, 1.545f, hc.z - 0.010f + 0.124f * ca},
            {hc.x + 0.098f * sa, 1.468f, hc.z - 0.010f + 0.098f * ca},
            {sa, 0.0f, ca}, 0.024f, 0.028f, 0.005f, 0.0070f, 12, recipe.hair_root, recipe.hair_tip);
    }
    // Side-swept fringe (part near the crown, sweeping toward -X / her right)
    struct Bang { Vec3 p0, p1, p2, p3; float w_root, w_mid, w_tip, thick; };
    const Bang bangs[] = {
        {{ 0.012f, 1.668f, 0.030f}, { 0.002f, 1.660f, 0.096f}, {-0.020f, 1.612f, 0.118f}, {-0.036f, 1.548f, 0.112f}, 0.0210f, 0.0240f, 0.0030f, 0.0050f},
        {{ 0.016f, 1.668f, 0.028f}, {-0.020f, 1.660f, 0.090f}, {-0.052f, 1.615f, 0.108f}, {-0.072f, 1.552f, 0.098f}, 0.0220f, 0.0250f, 0.0030f, 0.0052f},
        {{ 0.020f, 1.666f, 0.022f}, {-0.046f, 1.655f, 0.080f}, {-0.082f, 1.610f, 0.092f}, {-0.098f, 1.520f, 0.072f}, 0.0220f, 0.0250f, 0.0030f, 0.0052f},
        {{ 0.016f, 1.668f, 0.030f}, { 0.036f, 1.655f, 0.090f}, { 0.056f, 1.615f, 0.106f}, { 0.064f, 1.566f, 0.098f}, 0.0200f, 0.0220f, 0.0028f, 0.0048f},
        {{ 0.006f, 1.668f, 0.034f}, { 0.010f, 1.655f, 0.098f}, { 0.012f, 1.615f, 0.116f}, { 0.006f, 1.574f, 0.112f}, 0.0160f, 0.0170f, 0.0022f, 0.0044f},
        {{-0.004f, 1.667f, 0.032f}, {-0.026f, 1.655f, 0.092f}, {-0.046f, 1.612f, 0.110f}, {-0.052f, 1.566f, 0.104f}, 0.0170f, 0.0185f, 0.0024f, 0.0046f},
        {{ 0.022f, 1.667f, 0.026f}, { 0.050f, 1.655f, 0.084f}, { 0.074f, 1.612f, 0.098f}, { 0.084f, 1.540f, 0.086f}, 0.0190f, 0.0210f, 0.0028f, 0.0048f},
        {{ 0.002f, 1.668f, 0.032f}, {-0.008f, 1.658f, 0.094f}, {-0.030f, 1.618f, 0.114f}, {-0.040f, 1.580f, 0.110f}, 0.0160f, 0.0175f, 0.0024f, 0.0044f},
        {{ 0.026f, 1.666f, 0.024f}, { 0.062f, 1.652f, 0.078f}, { 0.088f, 1.606f, 0.088f}, { 0.098f, 1.552f, 0.070f}, 0.0180f, 0.0200f, 0.0028f, 0.0048f},
    };
    for (const Bang& bg : bangs) {
        bunny_head::add_hair_ribbon(m,
            {hc.x + bg.p0.x, bg.p0.y, hc.z + bg.p0.z},
            {hc.x + bg.p1.x, bg.p1.y, hc.z + bg.p1.z},
            {hc.x + bg.p2.x, bg.p2.y, hc.z + bg.p2.z},
            {hc.x + bg.p3.x, bg.p3.y, hc.z + bg.p3.z},
            {0.0f, 0.15f, 1.0f}, bg.w_root, bg.w_mid, bg.w_tip, bg.thick, 11,
            recipe.hair_root, recipe.hair_tip);
    }
}

inline void append_head_and_hair(MeshData& m) {
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    const bunny_head::BunnyHeadRecipe recipe = face_recipe();
    bunny_head::append_sculpted_anime_head(m, head_c, recipe);
    append_hair(m, head_c, recipe);
}

// =============================================================================
// 5. Mandarin collar, clasp flowers, pendant, nape chain
// =============================================================================
// Radius of the neck surface along a horizontal ray from the spine axis. Sphere-traced
// outward from INSIDE the body so the trapezius / shoulder blend can never be picked up
// (a plain SDF projection from outside lands on the shoulder slope and flares the collar).
[[nodiscard]] inline float neck_radius(float th, float y, const CharacterGeomParams& gp) noexcept {
    const Vec3 c = torso_center(y);
    const float st = std::sin(th), ct = std::cos(th);
    // Fixed 1.5 mm march from the spine axis: the blended interior SDF is NOT a true
    // distance (smin inflates |f| inside), so sphere tracing would overshoot the neck.
    static constexpr float kStep = 0.0015f;
    float r_prev = 0.0f;
    float r = 0.0f;
    for (int i = 0; i < 64; ++i) {
        r += kStep;
        if (bunny_sdf::evaluate_torso_shell_sdf({c.x + r * st, y, c.z + r * ct}, gp) > 0.0f) {
            float lo = r_prev;
            float hi = r;
            for (int k = 0; k < 6; ++k) {
                const float mid = 0.5f * (lo + hi);
                if (bunny_sdf::evaluate_torso_shell_sdf({c.x + mid * st, y, c.z + mid * ct}, gp) > 0.0f) hi = mid;
                else                                                                              lo = mid;
            }
            return 0.5f * (lo + hi);
        }
        r_prev = r;
    }
    return r;
}

inline void append_collar(MeshData& m, const CharacterGeomParams& gp) {
    auto top_y = [](float th) noexcept -> float {
        return 1.436f - 0.022f * std::exp(-std::pow(th / 0.26f, 2.0f));
    };
    // Neck radius profile from the front/back rays only: near the shoulder line the side
    // rays merge into the trapezius, so a snug circular collar must not follow them.
    std::array<float, 9> r_prof{};
    for (int i = 0; i < 9; ++i) {
        const float y = lerp_f(1.392f, 1.440f, static_cast<float>(i) / 8.0f);
        r_prof[i] = 0.5f * (neck_radius(0.0f, y, gp) + neck_radius(kPi, y, gp));
    }
    auto neck_r = [&](float y) noexcept -> float {
        const float t = clamp_val((y - 1.392f) / (1.440f - 1.392f), 0.0f, 1.0f) * 8.0f;
        const int i0 = std::min(static_cast<int>(t), 7);
        return lerp_f(r_prof[i0], r_prof[i0 + 1], t - static_cast<float>(i0));
    };
    auto collar_point = [&](float u, float v, float offset) noexcept -> SurfPoint {
        const float th = -kPi + u * kTwoPi;
        const float y = lerp_f(1.396f, top_y(th), v);
        const Vec3 c = torso_center(y);
        const Vec3 dir{std::sin(th), 0.0f, std::cos(th)};
        const float r = neck_r(y) + offset;
        SurfPoint sp{};
        sp.pos = {c.x + dir.x * r, y, c.z + dir.z * r};
        sp.nrm = normalize_safe(dir + Vec3{0.0f, 0.22f, 0.0f}, dir);
        return sp;
    };

    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    static constexpr int kCollarT = 64;
    static constexpr int kCollarY = 5;
    for (int i = 0; i <= kCollarT; ++i) {
        for (int j = 0; j <= kCollarY; ++j) {
            const SurfPoint sp = collar_point(static_cast<float>(i) / static_cast<float>(kCollarT),
                                              static_cast<float>(j) / static_cast<float>(kCollarY), 0.0055f);
            m.vertices.push_back({sp.pos, sp.nrm, pal::kNavy, {4.0f, 0.45f}});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(kCollarY + 1);
    for (int i = 0; i < kCollarT; ++i) {
        for (int j = 0; j < kCollarY; ++j) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
            const uint32_t b = a + 1u;
            const uint32_t c = a + stride;
            const uint32_t d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }

    std::vector<Vec3> top_pts;
    top_pts.reserve(65);
    for (int i = 0; i <= 64; ++i) {
        top_pts.push_back(collar_point(static_cast<float>(i) / 64.0f, 1.0f, 0.0066f).pos);
    }
    add_polyline_tube(m, top_pts, 0.0021f, 6, pal::kGold, {0.0f, 0.88f}, true);

    // Front clasp: stacked gold flowers with sapphire centres + gem drop
    const Vec3 c0 = torso_center(1.398f);
    const SurfPoint f1 = collar_point(0.5f, 0.42f, 0.0105f);
    add_rosette(m, f1.pos, f1.nrm, 0.0170f, 6, pal::kEnamel, pal::kGold, pal::kGem, 0.72f, 0.95f);
    const SurfPoint f2 = project_on_torso({c0.x, 1.366f, c0.z + 0.095f}, 0.0085f, gp);
    add_rosette(m, f2.pos, f2.nrm, 0.0210f, 6, pal::kEnamel, pal::kGold, pal::kGem, 0.72f, 0.95f);
    const SurfPoint f3 = project_on_torso({c0.x, 1.326f, c0.z + 0.110f}, 0.0060f, gp);
    add_chain(m, f2.pos - Vec3{0.0f, 0.016f, 0.0f}, f3.pos, 0.0f, 5, 0.0026f, pal::kGold);
    add_ellipsoid_basis(m, f3.pos, make_basis(f3.nrm), {0.0058f, 0.0080f, 0.0045f}, 5, 8, pal::kGem, {0.0f, 0.95f});

    // Nape clasp + long gold chain down the spine ending in a blue tassel
    const SurfPoint b1 = collar_point(0.0f, 0.45f, 0.0105f);
    add_rosette(m, b1.pos, b1.nrm, 0.0150f, 6, pal::kEnamel, pal::kGold, pal::kGem, 0.72f, 0.95f);
    Vec3 prev = b1.pos - Vec3{0.0f, 0.014f, 0.0f};
    for (int i = 1; i <= 8; ++i) {
        const float y = lerp_f(1.386f, 1.236f, static_cast<float>(i) / 8.0f);
        const Vec3 c = torso_center(y);
        const SurfPoint sp = project_on_torso({c.x, y, c.z - 0.110f}, 0.0045f, gp);
        add_chain(m, prev, sp.pos, 0.0f, 3, 0.0024f, pal::kGold);
        prev = sp.pos;
    }
    add_tassel(m, prev, 0.070f, 0.0085f, pal::kTasselBlue, pal::kGold);
}

// =============================================================================
// 6. Sheer halter straps (tulle emitted later) + lace edging
// =============================================================================
struct HalterPath {
    Vec3 p0;
    Vec3 p1;
    Vec3 lat;
};

[[nodiscard]] inline HalterPath halter_path(float s, const CharacterGeomParams& gp) noexcept {
    const float cx = bunny_sdf::spine_x(1.20f);
    const float cz = bunny_sdf::spine_z(1.20f);
    const Vec3 c0 = torso_center(1.392f);
    HalterPath h{};
    h.p0 = {c0.x + s * 0.036f, 1.392f, c0.z + 0.088f};
    const Vec3 lc{cx + s * gp.lobe_x, gp.lobe_y, cz + gp.lobe_z_off};
    const float phi = 68.0f * kDegToRad;
    const float psi = 44.0f * kDegToRad;
    h.p1 = {lc.x + s * 0.125f * std::sin(phi) * std::cos(psi),
            lc.y + 0.125f * std::sin(psi),
            lc.z + 0.125f * std::cos(phi) * std::cos(psi)};
    h.lat = normalize_safe(cross(h.p1 - h.p0, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
    return h;
}

inline void append_halter_lace(MeshData& m, const CharacterGeomParams& gp) {
    for (float s : {-1.0f, 1.0f}) {
        const HalterPath h = halter_path(s, gp);
        for (float edge : {-1.0f, 1.0f}) {
            std::vector<Vec3> pts;
            std::vector<Vec3> nrms;
            for (int i = 0; i <= 15; ++i) {
                const float u = static_cast<float>(i) / 15.0f;
                const float hw = lerp_f(0.0180f, 0.0120f, u);
                const Vec3 sd = lerp_v3(h.p0, h.p1, u) + h.lat * (edge * hw);
                const SurfPoint sp = project_on_torso(sd, 0.0050f, gp);
                pts.push_back(sp.pos);
                nrms.push_back(sp.nrm);
            }
            add_scallops(m, pts, nrms, 0.0058f, pal::kLace, {4.0f, 0.18f}, 0.42f);
        }
    }
}

inline void append_halter_tulle(MeshData& m, const CharacterGeomParams& gp) {
    for (float s : {-1.0f, 1.0f}) {
        const HalterPath h = halter_path(s, gp);
        add_projected_patch(m, 14, 4, [&](float u, float v) noexcept -> Vec3 {
            const float hw = lerp_f(0.0180f, 0.0120f, u);
            return lerp_v3(h.p0, h.p1, u) + h.lat * ((v * 2.0f - 1.0f) * hw);
        }, 0.0040f, gp, pal::kTulleDense, {5.0f, 0.55f});
    }
}

// =============================================================================
// 7. Cobalt satin cups with scalloped navy lace
// =============================================================================
inline void append_cups(MeshData& m, const CharacterGeomParams& gp) {
    const float cx = bunny_sdf::spine_x(1.20f);
    const float cz = bunny_sdf::spine_z(1.20f);
    const float phiA = -62.0f * kDegToRad, psiA = -56.0f * kDegToRad;
    const float phiB =  70.0f * kDegToRad, psiB =  44.0f * kDegToRad;
    const float phiC =  70.0f * kDegToRad, psiC = -58.0f * kDegToRad;

    for (float s : {-1.0f, 1.0f}) {
        const Vec3 lc{cx + s * gp.lobe_x, gp.lobe_y, cz + gp.lobe_z_off};
        auto seed = [&](float u, float v) noexcept -> Vec3 {
            const float phi = phiA + u * (phiB - phiA) + v * (1.0f - u) * (phiC - phiA);
            const float psi = psiA + u * (psiB - psiA) + v * (1.0f - u) * (psiC - psiA);
            const float cp = std::cos(psi);
            return {lc.x + s * 0.125f * std::sin(phi) * cp,
                    lc.y + 0.125f * std::sin(psi),
                    lc.z + 0.125f * std::cos(phi) * cp};
        };
        add_projected_patch(m, 24, 16, seed, 0.0032f, gp, pal::kCobalt, {4.0f, 0.92f});

        std::vector<Vec3> pts;
        std::vector<Vec3> nrms;
        for (int i = 0; i <= 22; ++i) {
            const SurfPoint sp = project_on_torso(seed(static_cast<float>(i) / 22.0f, 0.0f), 0.0048f, gp);
            pts.push_back(sp.pos);
            nrms.push_back(sp.nrm);
        }
        add_scallops(m, pts, nrms, 0.0072f, pal::kLace, {4.0f, 0.18f}, 0.40f);
    }
}

// =============================================================================
// 8. Under-bust band + low open-back V
// =============================================================================
inline void append_underbust_band(MeshData& m, const CharacterGeomParams& gp) {
    auto band_top = [](float th) noexcept -> float {
        // Front centre rises into a small navy triangle that closes the gap between the cups
        const float front_peak = 0.030f * std::exp(-std::pow(th / 0.24f, 2.0f));
        return lerp_f(1.135f, 1.090f, bunny_sdf::smoothstep_f(1.75f, kPi, std::fabs(th))) + front_peak;
    };
    auto seed = [&](float u, float v) noexcept -> Vec3 {
        const float th = -kPi + u * kTwoPi;
        const float y = lerp_f(1.086f, band_top(th), v);
        const Vec3 c = torso_center(y);
        return {c.x + 0.150f * std::sin(th), y, c.z + 0.120f * std::cos(th)};
    };
    add_projected_patch(m, 72, 3, seed, 0.0036f, gp, pal::kNavy, {4.0f, 0.50f});

    for (float s : {-1.0f, 1.0f}) {
        std::vector<Vec3> seeds;
        for (int i = 0; i <= 24; ++i) {
            const float th = s * lerp_f(1.75f, kPi, static_cast<float>(i) / 24.0f);
            const float y = band_top(th);
            const Vec3 c = torso_center(y);
            seeds.push_back({c.x + 0.150f * std::sin(th), y, c.z + 0.120f * std::cos(th)});
        }
        add_projected_edge_tube(m, seeds, 0.0050f, 0.0022f, 6, gp, pal::kGold, 0.88f);
    }
}

// =============================================================================
// 9. Wide navy brocade belt, gold filigree buckle, scrolls and chains
// =============================================================================
inline void append_belt(MeshData& m, const CharacterGeomParams& gp) {
    auto seed = [&](float u, float v) noexcept -> Vec3 {
        const float th = -kPi + u * kTwoPi;
        const float y = lerp_f(1.022f, 1.100f, v);
        const Vec3 c = torso_center(y);
        return {c.x + 0.160f * std::sin(th), y, c.z + 0.130f * std::cos(th)};
    };
    add_projected_patch(m, 96, 5, seed, 0.0052f, gp, pal::kNavy, {4.0f, 0.45f});

    for (float v : {0.0f, 1.0f}) {
        std::vector<Vec3> seeds;
        seeds.reserve(97);
        for (int i = 0; i <= 96; ++i) seeds.push_back(seed(static_cast<float>(i) / 96.0f, v));
        add_projected_edge_tube(m, seeds, 0.0066f, 0.0026f, 6, gp, pal::kGold, 0.88f);
    }

    const Vec3 cb = torso_center(1.061f);
    const SurfPoint bk = project_on_torso({cb.x, 1.061f, cb.z + 0.130f}, 0.0105f, gp);
    add_rosette(m, bk.pos, bk.nrm, 0.0340f, 8, pal::kGold, pal::kGoldDeep, pal::kGem, 0.86f, 0.95f);
    const SurfPoint drop = project_on_torso({cb.x, 1.000f, cb.z + 0.130f}, 0.0080f, gp);
    add_chain(m, bk.pos - Vec3{0.0f, 0.030f, 0.0f}, drop.pos, 0.0f, 4, 0.0026f, pal::kGold);
    add_ellipsoid_basis(m, drop.pos, make_basis(drop.nrm), {0.0062f, 0.0088f, 0.0048f}, 5, 8, pal::kGem, {0.0f, 0.95f});

    for (float s : {-1.0f, 1.0f}) {
        const SurfPoint s1 = project_on_torso({cb.x + s * 0.062f, 1.066f, cb.z + 0.125f}, 0.0070f, gp);
        const Basis b1 = make_basis(s1.nrm);
        add_ellipsoid_basis(m, s1.pos, b1, {0.0230f, 0.0105f, 0.0040f}, 4, 10, pal::kGold, {0.0f, 0.86f});
        add_ellipsoid_basis(m, s1.pos + b1.v * 0.013f, b1, {0.0140f, 0.0075f, 0.0036f}, 4, 8, pal::kGoldDeep, {0.0f, 0.86f});
        const SurfPoint s2 = project_on_torso({cb.x + s * 0.105f, 1.048f, cb.z + 0.085f}, 0.0070f, gp);
        add_chain(m, s1.pos - Vec3{0.0f, 0.008f, 0.0f}, s2.pos, 0.012f, 7, 0.0024f, pal::kGold);
        add_tassel(m, s2.pos - Vec3{0.0f, 0.004f, 0.0f}, 0.050f, 0.0070f, pal::kTasselBlue, pal::kGold);
    }
}


// =============================================================================
// 10. Skirt (sheer tulle, lace-trimmed slits), front satin panel, back bow
// =============================================================================
struct SkirtProfile {
    static constexpr int kN = 7;
    static constexpr float kY[kN] = {0.020f, 0.300f, 0.550f, 0.750f, 0.870f, 0.950f, 1.030f};
    static constexpr float kRx[kN] = {0.285f, 0.245f, 0.215f, 0.200f, 0.196f, 0.150f, 0.092f};
    static constexpr float kRf[kN] = {0.215f, 0.185f, 0.155f, 0.125f, 0.108f, 0.094f, 0.070f};
    // Back radii clear the plush glutes (z ~ -0.164 at y = 0.87) so the sheer skirt drapes OVER them
    static constexpr float kRb[kN] = {0.205f, 0.178f, 0.162f, 0.172f, 0.202f, 0.152f, 0.070f};
};

[[nodiscard]] inline Vec3 skirt_point(float th, float y) noexcept {
    const float rx = bunny_sdf::eval_profile(y, SkirtProfile::kY, SkirtProfile::kRx, SkirtProfile::kN);
    const float rf = bunny_sdf::eval_profile(y, SkirtProfile::kY, SkirtProfile::kRf, SkirtProfile::kN);
    const float rb = bunny_sdf::eval_profile(y, SkirtProfile::kY, SkirtProfile::kRb, SkirtProfile::kN);
    const float fold = 1.0f + 0.030f * std::sin(7.0f * th + 2.5f * y) * bunny_sdf::smoothstep_f(1.00f, 0.35f, y);
    const Vec3 c = torso_center(y);
    const float st = std::sin(th), ct = std::cos(th);
    return {c.x + rx * fold * st, y, c.z + ((ct >= 0.0f) ? rf : rb) * fold * ct};
}

inline constexpr float kSlitTheta = 1.34f; // +-77 deg (outer-front thighs)
inline constexpr float kSlitTop = 0.800f;

inline void append_skirt_tulle(MeshData& m) {
    const Vec3 ref = torso_center(0.70f);
    add_sheet_ex(m, 96, 40, [&](float u, float v) noexcept -> Vec3 {
        const float th = -kPi + u * kTwoPi;
        const float y = lerp_f(1.030f, 0.020f, v);
        return skirt_point(th, y);
    }, pal::kTulle, {5.0f, 0.50f}, ref, [](float uc, float vc) noexcept -> bool {
        const float th = -kPi + uc * kTwoPi;
        const float y = lerp_f(1.030f, 0.020f, vc);
        return (y < kSlitTop) && (std::fabs(std::fabs(th) - kSlitTheta) < 0.075f);
    });
}

inline void append_skirt_lace(MeshData& m, const CharacterGeomParams& gp) {
    for (float s : {-1.0f, 1.0f}) {
        for (float edge : {-1.0f, 1.0f}) {
            std::vector<Vec3> pts;
            std::vector<Vec3> nrms;
            for (int i = 0; i <= 30; ++i) {
                const float y = lerp_f(kSlitTop, 0.060f, static_cast<float>(i) / 30.0f);
                const float th = s * (kSlitTheta + edge * 0.085f);
                const Vec3 p = skirt_point(th, y);
                const Vec3 c = torso_center(y);
                pts.push_back(p);
                nrms.push_back(normalize_safe(p - c, {0.0f, 0.0f, 1.0f}));
            }
            add_scallops(m, pts, nrms, 0.0085f, pal::kLace, {4.0f, 0.18f}, 0.40f);
        }
    }
    // Lace ring around the navel cut-out of the sheer abdomen panel
    std::vector<Vec3> pts;
    std::vector<Vec3> nrms;
    const Vec3 cn = torso_center(0.985f);
    for (int i = 0; i < 24; ++i) {
        const float a = kTwoPi * (static_cast<float>(i) / 24.0f);
        const Vec3 sd{cn.x + 0.040f * std::cos(a), 0.985f + 0.070f * std::sin(a), cn.z + 0.140f};
        const SurfPoint sp = project_on_torso(sd, 0.0060f, gp);
        pts.push_back(sp.pos);
        nrms.push_back(sp.nrm);
    }
    add_scallops(m, pts, nrms, 0.0060f, pal::kLace, {4.0f, 0.18f}, 0.40f);
}

inline void append_front_panel(MeshData& m) {
    const Vec3 ref = torso_center(0.60f);
    add_sheet(m, 8, 30, [&](float u, float v) noexcept -> Vec3 {
        const float y = lerp_f(0.930f, 0.030f, v);
        const float hw = lerp_f(0.012f, 0.078f, std::pow(v, 0.80f));
        const Vec3 front = skirt_point(0.0f, y);
        const Vec3 c = torso_center(y);
        return {c.x + (u * 2.0f - 1.0f) * hw, y, front.z + 0.010f + 0.012f * v};
    }, pal::kCobalt, {4.0f, 0.90f}, ref);
}

inline void append_back_bow(MeshData& m, const CharacterGeomParams& gp) {
    const Vec3 cb = torso_center(1.078f);
    const SurfPoint bp = project_on_torso({cb.x, 1.078f, cb.z - 0.130f}, 0.0120f, gp);
    const Basis b = make_basis(bp.nrm);
    add_ellipsoid_basis(m, bp.pos + b.u * 0.052f + b.v * 0.004f, b, {0.052f, 0.034f, 0.016f}, 6, 12, pal::kCobalt, {4.0f, 0.90f});
    add_ellipsoid_basis(m, bp.pos - b.u * 0.052f + b.v * 0.004f, b, {0.052f, 0.034f, 0.016f}, 6, 12, pal::kCobalt, {4.0f, 0.90f});
    add_ellipsoid_basis(m, bp.pos, b, {0.020f, 0.026f, 0.020f}, 6, 10, pal::kCobalt, {4.0f, 0.90f});
    for (float s : {-1.0f, 1.0f}) {
        std::vector<Vec3> pts;
        for (int i = 0; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8.0f;
            const float y = lerp_f(1.060f, 0.930f, t);
            const Vec3 c = torso_center(y);
            const SurfPoint sp = project_on_torso({c.x + s * (0.016f + 0.020f * t), y, c.z - 0.140f}, 0.0120f + 0.010f * t, gp);
            pts.push_back(sp.pos);
        }
        add_polyline_tube(m, pts, 0.0085f, 6, pal::kCobalt, {4.0f, 0.90f}, true);
    }
    add_rosette(m, bp.pos + b.w * 0.018f, bp.nrm, 0.0300f, 8, pal::kGold, pal::kGoldDeep, pal::kGem, 0.86f, 0.95f);
}

// =============================================================================
// 11. Ornaments: armlets, hip filigree, front pendant, hair flower, earrings
// =============================================================================
inline void append_armlets(MeshData& m) {
    for (int side = 0; side < 2; ++side) {
        const bool plus_x = (side == 1);
        float r0 = 0.0f, r1 = 0.0f;
        const Vec3 a0 = arm_point(plus_x, 1.218f, r0);
        const Vec3 a1 = arm_point(plus_x, 1.190f, r1);
        const std::size_t s0 = m.vertices.size();
        m.add_tapered_limb(a0, a1, r0 + 0.0045f, r1 + 0.0045f, 16, pal::kGold, false);
        m.add_tapered_limb(arm_point(plus_x, 1.186f, r0), arm_point(plus_x, 1.180f, r1), r0 + 0.0052f, r1 + 0.0052f, 16, pal::kGoldDeep, false);
        bunny_sdf::tag_accessory_range(m, s0, 0.88f);

        const Vec3 mid = (a0 + a1) * 0.5f;
        const Vec3 out = normalize_safe({plus_x ? 1.0f : -1.0f, 0.0f, 0.25f}, {1.0f, 0.0f, 0.0f});
        const Vec3 oc = mid + out * (r0 + 0.0060f);
        add_rosette(m, oc, out, 0.0170f, 6, pal::kEnamel, pal::kGold, pal::kGem, 0.72f, 0.95f);
        add_chain(m, oc - Vec3{0.0f, 0.012f, 0.0f}, oc + Vec3{0.0f, -0.058f, 0.004f}, 0.0f, 5, 0.0024f, pal::kGold);
        add_tassel(m, oc + Vec3{0.004f, -0.060f, 0.004f}, 0.070f, 0.0080f, pal::kTasselBlue, pal::kGold);
        add_tassel(m, oc + Vec3{-0.010f, -0.050f, 0.010f}, 0.052f, 0.0068f, pal::kTasselGold, pal::kGold);
    }
}

inline void append_hip_ornaments(MeshData& m) {
    for (float s : {-1.0f, 1.0f}) {
        const float th = s * 1.02f;
        const Vec3 p = skirt_point(th, 0.925f);
        const Vec3 c = torso_center(0.925f);
        const Vec3 out = normalize_safe(p - c, {0.0f, 0.0f, 1.0f});
        add_rosette(m, p + out * 0.006f, out, 0.0240f, 6, pal::kEnamel, pal::kGold, pal::kGem, 0.72f, 0.95f);
        const Vec3 h0 = p + out * 0.010f - Vec3{0.0f, 0.022f, 0.0f};
        add_chain(m, h0, h0 + Vec3{0.0f, -0.070f, 0.0f}, 0.0f, 6, 0.0026f, pal::kGold);
        add_tassel(m, h0 + Vec3{0.0f, -0.072f, 0.0f}, 0.085f, 0.0090f, pal::kTasselBlue, pal::kGold);
        add_chain(m, h0 + Vec3{s * 0.014f, 0.0f, 0.0f}, h0 + Vec3{s * 0.020f, -0.050f, 0.0f}, 0.0f, 5, 0.0024f, pal::kGold);
        add_tassel(m, h0 + Vec3{s * 0.020f, -0.052f, 0.0f}, 0.055f, 0.0072f, pal::kTasselGold, pal::kGold);
    }
}

inline void append_front_pendant(MeshData& m) {
    const Vec3 top = skirt_point(0.0f, 0.900f) + Vec3{0.0f, 0.0f, 0.014f};
    const Basis b = make_basis({0.0f, 0.0f, 1.0f});
    add_ellipsoid_basis(m, top, b, {0.0170f, 0.0260f, 0.0050f}, 5, 10, pal::kGold, {0.0f, 0.86f});
    add_ellipsoid_basis(m, top + Vec3{0.0f, 0.0f, 0.004f}, b, {0.0110f, 0.0180f, 0.0050f}, 5, 8, pal::kEnamel, {0.0f, 0.74f});
    add_ellipsoid_basis(m, top + Vec3{0.0f, 0.0f, 0.008f}, b, {0.0052f, 0.0078f, 0.0042f}, 5, 8, pal::kGem, {0.0f, 0.95f});
    for (float s : {-1.0f, 1.0f}) {
        add_ellipsoid_basis(m, top + Vec3{s * 0.0230f, 0.0f, 0.0f}, b, {0.0080f, 0.0080f, 0.0040f}, 4, 8, pal::kGold, {0.0f, 0.86f});
    }
    const float xs[3] = {-0.022f, 0.0f, 0.022f};
    const float lens[3] = {0.085f, 0.120f, 0.085f};
    for (int i = 0; i < 3; ++i) {
        const Vec3 a = top + Vec3{xs[i], -0.028f, 0.0f};
        const Vec3 bb = a + Vec3{0.0f, -0.030f, 0.0f};
        add_chain(m, a, bb, 0.0f, 3, 0.0024f, pal::kGold);
        add_tassel(m, bb, lens[i], 0.0085f, pal::kTasselBlue, pal::kGold);
    }
}

inline void append_hair_ornament(MeshData& m) {
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 hc{hx, 1.545f, hz + 0.008f};
    const Vec3 c = hc + Vec3{0.086f, 0.062f, 0.030f};
    const Vec3 n = normalize_safe({0.82f, 0.30f, 0.48f}, {1.0f, 0.0f, 0.0f});
    const Basis b = make_basis(n);
    add_rosette(m, c, n, 0.0360f, 5, pal::kEnamel, pal::kGold, pal::kGem, 0.74f, 0.95f);
    add_ellipsoid_basis(m, c + b.v * 0.048f - b.w * 0.004f, b, {0.0130f, 0.0260f, 0.0040f}, 5, 10, pal::kGold, {0.0f, 0.86f});
    add_ellipsoid_basis(m, c + b.v * 0.048f - b.w * 0.001f, b, {0.0080f, 0.0180f, 0.0040f}, 5, 8, pal::kEnamel, {0.0f, 0.74f});
    const Vec3 c2 = c - b.v * 0.052f + b.u * 0.006f;
    add_rosette(m, c2, n, 0.0180f, 5, pal::kEnamel, pal::kGold, pal::kGem, 0.74f, 0.95f, false);

    const Vec3 h0 = c - b.v * 0.030f;
    add_chain(m, h0 + b.u * 0.016f, h0 + b.u * 0.016f - Vec3{0.0f, 0.060f, 0.0f}, 0.0f, 5, 0.0024f, pal::kGold);
    add_tassel(m, h0 + b.u * 0.016f - Vec3{0.0f, 0.062f, 0.0f}, 0.062f, 0.0068f, pal::kTasselGold, pal::kGold);
    add_chain(m, h0 - b.u * 0.004f, h0 - b.u * 0.004f - Vec3{0.0f, 0.085f, 0.0f}, 0.0f, 6, 0.0024f, pal::kGold);
    add_tassel(m, h0 - b.u * 0.004f - Vec3{0.0f, 0.087f, 0.0f}, 0.105f, 0.0088f, pal::kTasselBlue, pal::kGold);
    add_chain(m, c2 - b.v * 0.018f, c2 - b.v * 0.018f - Vec3{0.0f, 0.052f, 0.0f}, 0.0f, 4, 0.0024f, pal::kGold);
    add_tassel(m, c2 - b.v * 0.018f - Vec3{0.0f, 0.054f, 0.0f}, 0.080f, 0.0076f, pal::kTasselBlue, pal::kGold);
}

inline void append_earrings(MeshData& m) {
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 hc{hx, 1.545f, hz + 0.008f};
    for (float s : {-1.0f, 1.0f}) {
        const Vec3 top{hc.x + s * 0.095f, hc.y - 0.036f, hc.z - 0.006f};
        add_rosette(m, top, {s, 0.0f, 0.0f}, 0.0085f, 5, pal::kEnamel, pal::kGold, pal::kGem, 0.74f, 0.95f, false);
        add_chain(m, top - Vec3{0.0f, 0.008f, 0.0f}, top - Vec3{0.0f, 0.030f, 0.0f}, 0.0f, 3, 0.0022f, pal::kGold);
        add_tassel(m, top - Vec3{0.0f, 0.032f, 0.0f}, 0.050f, 0.0064f, pal::kTasselBlue, pal::kGold);
    }
}

inline void append_navel(MeshData& m, const CharacterGeomParams& gp) {
    const Vec3 c = torso_center(0.985f);
    const SurfPoint sp = project_on_torso({c.x, 0.985f, c.z + 0.140f}, 0.0002f, gp);
    add_ellipsoid_basis(m, sp.pos, make_basis(sp.nrm), {0.0052f, 0.0078f, 0.0016f}, 4, 8, pal::kSkinDim, {0.0f, 0.16f});
}

// =============================================================================
// 12. Off-shoulder sheer bell sleeves
// =============================================================================
inline void append_sleeves(MeshData& m) {
    for (int side = 0; side < 2; ++side) {
        const bool plus_x = (side == 1);
        float r0 = 0.0f, r1 = 0.0f;
        const Vec3 top = arm_point(plus_x, 1.212f, r0);
        const Vec3 bot = arm_point(plus_x, 0.750f, r1);
        const Vec3 ref = (top + bot) * 0.5f;
        add_sheet(m, 20, 22, [&](float u, float v) noexcept -> Vec3 {
            const Vec3 c = lerp_v3(top, bot, v);
            const float r = lerp_f(r0 + 0.016f, 0.092f, std::pow(v, 0.85f));
            const float th = u * kTwoPi;
            const float ripple = 1.0f + 0.050f * std::sin(th * 5.0f) * v;
            return {c.x + r * ripple * std::cos(th), c.y, c.z + r * ripple * std::sin(th)};
        }, pal::kTulleSleeve, {5.0f, 0.50f}, ref);
    }
}

// =============================================================================
// 13. Character assembly
// =============================================================================
[[nodiscard]] inline MeshData build_suyue_sapphire(const CharacterBuildContext& ctx) {
    const CharacterGeomParams gp = ctx.geom ? *ctx.geom : CharacterGeomParams{};

    MeshData m = ctx.cached_sdf_base ? *ctx.cached_sdf_base
                                     : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    strip_bunny_arms(m);
    retag_bare_skin(m);

    // --- opaque pass (drawn first so the sheer tulle can blend over it) ---
    append_arms(m);
    append_hands(m);
    append_shoes(m);
    append_head_and_hair(m);
    append_navel(m, gp);
    append_collar(m, gp);
    append_halter_lace(m, gp);
    append_cups(m, gp);
    append_underbust_band(m, gp);
    append_belt(m, gp);
    append_front_panel(m);
    append_back_bow(m, gp);
    append_armlets(m);
    append_hip_ornaments(m);
    append_front_pendant(m);
    append_skirt_lace(m, gp);
    append_hair_ornament(m);
    append_earrings(m);

    // --- alpha-blended sheer tulle (must be emitted LAST) ---
    append_halter_tulle(m, gp);
    append_skirt_tulle(m);
    append_sleeves(m);

    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace suyue
} // namespace gp::app

