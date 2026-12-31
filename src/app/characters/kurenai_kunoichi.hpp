#pragma once
// =============================================================================
// src/app/characters/kurenai_kunoichi.hpp — "Kurenai — Crimson Kunoichi"
//   Original Comic-Con Showcase Coser Built Natively on Universal
//   BodyProportionParams + Spine Sway + Data-Driven Wide-Range Custom Params!
// =============================================================================
// 1. State Invariants:
//    - Emits ONE flat POD `MeshData` grounded cleanly at y = 0.0 m, facing +Z,
//      with finite vertices, unit normals, and 100% outward-CCW winding.
//    - Real 3D Layered Cloth Geometry (ZERO body paint, ZERO trim color bleed!):
//        * Shared-crest sleeveless crimson/white kimono bodice with independent
//          `front_bodice_width` & `back_bodice_width`, seamlessly stitched
//          shoulder straps, cleanly tucked left-over-right white `eri` lapels,
//          and hard-edged duplicated-boundary Crimson/Gold/White trims.
//        * Smooth parametric high-cut undershorts tucked cleanly below the obi
//          and strictly inside skirt clearance (ZERO black sawtooth triangles!).
//        * Independent rectangular front & back hanging kimono skirt panels
//          (`front_skirt_width`, `back_skirt_width`, `skirt_flare`, `kimono_hem_length`)
//          that drape straight vertically rather than fanning into trapezoids.
//        * Wide SDF-conforming obi waist sash with gold obijime cord/clasp
//          and a prominent sculpted 3D back ribbon bow + flowing tails.
//        * Dedicated rigged kunoichi arms, curved-spline `kote` wrist guards
//          (ZERO forearm poke-through!), sculpted hands with natural splay &
//          knuckle curl, folding fan (`sensu`, scales up to ~3m giant comedy fan!),
//          grounded sandals with shin lacing, and 12-strand flowing ponytail.
// 2. Ownership & Boundaries:
//    - Pure C++23 header included by `character_registry.hpp` AFTER
//      `CharacterBuildContext` is defined. Zero SDL/GL/audio dependencies.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"
#include "app/skin_compression.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app::kurenai {

struct KurenaiCustomParams {
    float front_hem_length{0.275f};   // Front skirt drop below obi bottom (m) [0.05 .. 1.20]
    float back_hem_length{0.275f};    // Back skirt drop below obi bottom (m) [0.05 .. 1.20]
    float cloth_thickness{0.0040f};   // Double-sided kimono cloth thickness (m) [0.001 .. 0.030]
    float collar_depth{0.300f};       // V-neck collar plunge depth (m) [0.010 .. 0.350]
    float front_bodice_width{0.73f};  // Front kimono top fabric width multiplier [0.35 .. 1.65]
    float back_bodice_width{1.00f};   // Back kimono top fabric width multiplier [0.35 .. 1.65]
    float lapel_width{1.00f};         // Front white `eri` collar lapel width multiplier [0.00 .. 3.00]
    float bodice_trim_width{1.00f};   // White/gold trim width on bodice, back collar & straps [0.00 .. 3.00]
    float front_skirt_width{0.090f};  // Front rectangular skirt half-width (m) [0.04 .. 0.45]
    float back_skirt_width{0.100f};   // Back rectangular skirt half-width (m) [0.04 .. 0.45]
    float skirt_flare{0.000f};        // Skirt bottom width expansion (m, 0 = straight vertical) [-0.08 .. 0.45]
    float obi_height{0.112f};         // Wide obi waist sash vertical height (m) [0.030 .. 0.380]
    float back_bow_scale{1.05f};      // Sculpted 3D back ribbon bow scale [0.00 .. 4.50]
    float shorts_top_y{0.862f};       // Undershorts waistline Y (m) [0.810 .. 0.945]
    float shorts_front_arch{0.026f};  // Undershorts front diagonal arch scoop (m) [-0.030 .. 0.040]
    float shorts_back_cut{0.023f};    // Undershorts back leg-cut height (m) [-0.045 .. 0.050]
    float ponytail_length{1.00f};     // High flowing ponytail length multiplier [0.20 .. 3.50]
    float fan_scale{1.00f};           // Right-hand folding fan scale (0 hides; ~14 => ~3m giant fan!) [0.00 .. 15.0]
};

namespace detail {

inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kCrimson{0.84f, 0.10f, 0.16f, 1.0f};
inline constexpr Vec4 kCrimsonDeep{0.54f, 0.05f, 0.10f, 1.0f};
inline constexpr Vec4 kWhiteSilk{0.97f, 0.96f, 0.94f, 1.0f};
inline constexpr Vec4 kGold{0.94f, 0.76f, 0.28f, 1.0f};
inline constexpr Vec4 kGoldHi{0.99f, 0.88f, 0.48f, 1.0f};
inline constexpr Vec4 kObiDark{0.14f, 0.09f, 0.14f, 1.0f};
inline constexpr Vec4 kUnderCloth{0.12f, 0.06f, 0.09f, 1.0f};
inline constexpr Vec4 kTabiBlack{0.11f, 0.10f, 0.13f, 1.0f};
inline constexpr Vec4 kHairRoot{0.17f, 0.10f, 0.10f, 1.0f};
inline constexpr Vec4 kHairTip{0.08f, 0.05f, 0.06f, 1.0f};

inline constexpr float kChSatin = 3.95f;

[[nodiscard]] inline Vec4 darken(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

[[nodiscard]] inline bool same_col(Vec4 a, Vec4 b) noexcept {
    return std::fabs(a.x - b.x) < 1e-3f &&
           std::fabs(a.y - b.y) < 1e-3f &&
           std::fabs(a.z - b.z) < 1e-3f;
}

// Sample outermost radial distance from parameterized spine to torso/bust/glute SDF
[[nodiscard]] inline float sample_torso_r(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x_for(y, gp), y, bunny_sdf::spine_z_for(y, gp)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    const float r_max = 0.28f * std::fmax(1.0f, std::fmax(gp.body.shoulder_width_scale, gp.body.hip_width_scale));
    float r_lo = 0.015f;
    float r_hi = r_max;
    bool hit = false;
    for (float r = r_max; r >= 0.015f; r -= 0.0025f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(r_max, r + 0.0025f);
            hit = true;
            break;
        }
    }
    if (!hit) return 0.055f;
    for (int it = 0; it < 10; ++it) {
        const float rm = 0.5f * (r_lo + r_hi);
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * rm, gp) <= 0.0f) r_lo = rm;
        else r_hi = rm;
    }
    return 0.5f * (r_lo + r_hi);
}

// Push radius strictly clear of 3D torso SDF by at least min_clear meters
[[nodiscard]] inline float enforce_sdf_clear_r(
    float theta, float y, float r_init, float min_clear,
    const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const float sx = bunny_sdf::spine_x_for(y, gp);
    const float sz = bunny_sdf::spine_z_for(y, gp);
    const float st = std::sin(theta), ct = std::cos(theta);
    float r = r_init;
    for (int it = 0; it < 5; ++it) {
        const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * r, y, sz + ct * r}, gp);
        if (d >= min_clear) break;
        r += (min_clear + 0.0004f - d) * 1.15f;
    }
    return r;
}

// Build sorted knot list inserting exact color-transition seams into a base uniform grid
[[nodiscard]] inline std::vector<float> build_knot_grid(
    int base_segs, std::initializer_list<float> exact_seams)
{
    std::vector<float> k;
    k.reserve(static_cast<std::size_t>(base_segs) + 1u + exact_seams.size());
    for (int i = 0; i <= base_segs; ++i) {
        k.push_back(static_cast<float>(i) / static_cast<float>(base_segs));
    }
    for (float s : exact_seams) {
        if (s > 1e-4f && s < 1.0f - 1e-4f) k.push_back(s);
    }
    std::sort(k.begin(), k.end());
    std::vector<float> out;
    out.reserve(k.size());
    for (float v : k) {
        if (out.empty() || (v - out.back()) > 2e-3f) {
            out.push_back(v);
        }
    }
    if (out.empty() || out.front() > 1e-4f) out.insert(out.begin(), 0.0f);
    out.front() = 0.0f;
    if (out.back() < 1.0f - 1e-4f) out.push_back(1.0f);
    out.back() = 1.0f;
    return out;
}

// =============================================================================
// Double-Sided Thick Cloth Patch with Razor-Crisp Hard-Edged Color Borders!
//   - Evaluates smooth analytical surface positions P & normals N at exact
//     knot coordinates `u_knots` x `v_knots`.
//   - Emits per-cell uniform color quads with duplicated vertices ONLY at
//     color boundaries -> 100% smooth shading + ZERO GPU color-bleed halos!
// =============================================================================
template <typename PosFn, typename CellColFn>
inline void append_crisp_cloth_patch(
    MeshData& m,
    const std::vector<float>& u_knots,
    const std::vector<float>& v_knots,
    float thick,
    PosFn&& pos_fn,
    CellColFn&& cell_col_fn,
    Vec2 uv_out,
    Vec2 uv_in,
    bool close_u0 = true,
    bool close_u1 = true,
    bool close_v0 = true,
    bool close_v1 = true)
{
    const int su = static_cast<int>(u_knots.size());
    const int sv = static_cast<int>(v_knots.size());
    if (su < 2 || sv < 2) return;
    const int nu = su - 1;
    const int nv = sv - 1;
    const std::size_t total = static_cast<std::size_t>(su) * static_cast<std::size_t>(sv);
    std::vector<Vec3> P(total), N(total);

    auto at = [su](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(su) + static_cast<std::size_t>(iu);
    };

    const float eps = 1e-3f;
    for (int iv = 0; iv < sv; ++iv) {
        const float v = v_knots[static_cast<std::size_t>(iv)];
        for (int iu = 0; iu < su; ++iu) {
            const float u = u_knots[static_cast<std::size_t>(iu)];
            const Vec3 p = pos_fn(u, v);
            const Vec3 du = normalize_safe(
                pos_fn(std::fmin(1.0f, u + eps), v) - pos_fn(std::fmax(0.0f, u - eps), v),
                {1.0f, 0.0f, 0.0f});
            const Vec3 dv = normalize_safe(
                pos_fn(u, std::fmin(1.0f, v + eps)) - pos_fn(u, std::fmax(0.0f, v - eps)),
                {0.0f, 1.0f, 0.0f});
            const Vec3 n = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            const std::size_t idx = at(iu, iv);
            P[idx] = p;
            N[idx] = n;
        }
    }

    // Emit crisp per-cell outer & inner quads with exact shared P/N and unblended cell color
    for (int iv = 0; iv < nv; ++iv) {
        const float vm = 0.5f * (v_knots[static_cast<std::size_t>(iv)] + v_knots[static_cast<std::size_t>(iv + 1)]);
        for (int iu = 0; iu < nu; ++iu) {
            const float um = 0.5f * (u_knots[static_cast<std::size_t>(iu)] + u_knots[static_cast<std::size_t>(iu + 1)]);
            const Vec4 c_out = cell_col_fn(um, vm);
            const Vec4 c_in  = darken(c_out, 0.72f);
            const bool is_gold_cell = (c_out.x > 0.82f && c_out.y > 0.62f && c_out.z < 0.48f);
            const Vec2 cell_uv_out = is_gold_cell ? Vec2{6.00f, 0.90f} : uv_out;
            const Vec2 cell_uv_in  = is_gold_cell ? Vec2{6.00f, 0.70f} : uv_in;

            const std::size_t i00 = at(iu,     iv);
            const std::size_t i10 = at(iu + 1, iv);
            const std::size_t i01 = at(iu,     iv + 1);
            const std::size_t i11 = at(iu + 1, iv + 1);

            const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({P[i00], N[i00], c_out, cell_uv_out});
            m.vertices.push_back({P[i10], N[i10], c_out, cell_uv_out});
            m.vertices.push_back({P[i11], N[i11], c_out, cell_uv_out});
            m.vertices.push_back({P[i01], N[i01], c_out, cell_uv_out});
            m.indices.push_back(ob + 0u); m.indices.push_back(ob + 1u); m.indices.push_back(ob + 2u);
            m.indices.push_back(ob + 0u); m.indices.push_back(ob + 2u); m.indices.push_back(ob + 3u);

            const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({P[i00] - N[i00] * thick, N[i00] * -1.0f, c_in, cell_uv_in});
            m.vertices.push_back({P[i10] - N[i10] * thick, N[i10] * -1.0f, c_in, cell_uv_in});
            m.vertices.push_back({P[i11] - N[i11] * thick, N[i11] * -1.0f, c_in, cell_uv_in});
            m.vertices.push_back({P[i01] - N[i01] * thick, N[i01] * -1.0f, c_in, cell_uv_in});
            m.indices.push_back(ib + 0u); m.indices.push_back(ib + 2u); m.indices.push_back(ib + 1u);
            m.indices.push_back(ib + 0u); m.indices.push_back(ib + 3u); m.indices.push_back(ib + 2u);
        }
    }

    auto emit_rim = [&](std::size_t ia, std::size_t ib2, Vec4 cell_c, bool flip_w) {
        const Vec3 pa = P[ia], pb = P[ib2];
        const Vec3 pai = pa - N[ia] * thick;
        const Vec3 pbi = pb - N[ib2] * thick;
        const Vec3 e1 = flip_w ? (pai - pa) : (pb - pa);
        const Vec3 e2 = flip_w ? (pb - pa) : (pai - pa);
        const Vec3 rn = normalize_safe(cross(e1, e2), N[ia]);
        const Vec4 rc = darken(cell_c, 0.92f);
        const uint32_t bi = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({pa,  rn, rc, uv_out});
        m.vertices.push_back({pb,  rn, rc, uv_out});
        m.vertices.push_back({pbi, rn, rc, uv_out});
        m.vertices.push_back({pai, rn, rc, uv_out});
        if (!flip_w) {
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 1u); m.indices.push_back(bi + 2u);
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 3u);
        } else {
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 3u); m.indices.push_back(bi + 2u);
            m.indices.push_back(bi + 0u); m.indices.push_back(bi + 2u); m.indices.push_back(bi + 1u);
        }
    };

    if (close_v0) {
        const float vm = 0.5f * (v_knots[0] + v_knots[1]);
        for (int iu = 0; iu < nu; ++iu) {
            const float um = 0.5f * (u_knots[static_cast<std::size_t>(iu)] + u_knots[static_cast<std::size_t>(iu + 1)]);
            emit_rim(at(iu, 0), at(iu + 1, 0), cell_col_fn(um, vm), true);
        }
    }
    if (close_v1) {
        const float vm = 0.5f * (v_knots[static_cast<std::size_t>(nv - 1)] + v_knots[static_cast<std::size_t>(nv)]);
        for (int iu = 0; iu < nu; ++iu) {
            const float um = 0.5f * (u_knots[static_cast<std::size_t>(iu)] + u_knots[static_cast<std::size_t>(iu + 1)]);
            emit_rim(at(iu, nv), at(iu + 1, nv), cell_col_fn(um, vm), false);
        }
    }
    if (close_u0) {
        const float um = 0.5f * (u_knots[0] + u_knots[1]);
        for (int iv = 0; iv < nv; ++iv) {
            const float vm = 0.5f * (v_knots[static_cast<std::size_t>(iv)] + v_knots[static_cast<std::size_t>(iv + 1)]);
            emit_rim(at(0, iv), at(0, iv + 1), cell_col_fn(um, vm), false);
        }
    }
    if (close_u1) {
        const float um = 0.5f * (u_knots[static_cast<std::size_t>(nu - 1)] + u_knots[static_cast<std::size_t>(nu)]);
        for (int iv = 0; iv < nv; ++iv) {
            const float vm = 0.5f * (v_knots[static_cast<std::size_t>(iv)] + v_knots[static_cast<std::size_t>(iv + 1)]);
            emit_rim(at(nu, iv), at(nu, iv + 1), cell_col_fn(um, vm), true);
        }
    }
}

// Closed smooth 3D piping tube along a loop of points
inline void append_piping_loop(
    MeshData& m, const std::vector<Vec3>& pts, const std::vector<Vec3>& out_nrms,
    float radius, Vec4 col, Vec2 uv, int radial_segs = 8)
{
    const std::size_t n = pts.size();
    if (n < 4u) return;
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i <= n; ++i) {
        const std::size_t idx = i % n;
        const std::size_t ip  = (idx + n - 1u) % n;
        const std::size_t in  = (idx + 1u) % n;
        const Vec3 tang = normalize_safe(pts[in] - pts[ip], {1.0f, 0.0f, 0.0f});
        const Vec3 e1 = normalize_safe(out_nrms[idx] - tang * dot(out_nrms[idx], tang), {0.0f, 0.0f, 1.0f});
        const Vec3 e2 = normalize_safe(cross(e1, tang), {0.0f, 1.0f, 0.0f});
        for (int s = 0; s <= radial_segs; ++s) {
            const float ang = kTwoPi * (static_cast<float>(s) / static_cast<float>(radial_segs));
            const Vec3 nrm = normalize_safe(e1 * std::cos(ang) + e2 * std::sin(ang), e1);
            m.vertices.push_back({pts[idx] + nrm * radius, nrm, col, uv});
        }
    }
    const uint32_t stride = static_cast<uint32_t>(radial_segs + 1);
    for (std::size_t i = 0; i < n; ++i) {
        for (int s = 0; s < radial_segs; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + stride, c = a + 1u, d = b + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }
}

// =============================================================================
// 1. Smooth Parametric High-Cut Under-Shorts (ZERO Sawtooth Ring, ZERO Skirt Clip!)
//    Tucked safely below obi bottom and strictly inside skirt radial clearance!
// =============================================================================
inline void append_kunoichi_undershorts(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp)
{
    static constexpr int kSegs = 64;
    static constexpr int kRings = 10;
    static constexpr float kOff = 0.0018f; // Snug skin-hugging inner layer strictly under skirt (>= 0.015m)
    const float top_y_base = clamp_val(kp.shorts_top_y,      0.810f, 0.945f);
    const float front_arch = clamp_val(kp.shorts_front_arch, -0.030f, 0.040f);
    const float back_cut   = clamp_val(kp.shorts_back_cut,   -0.045f, 0.050f);

    auto eval_y_top = [&](float th) noexcept -> float {
        const float abs_th = std::fabs(th);
        const float side_w = std::sin(clamp_val(abs_th, 0.0f, kPi));
        return top_y_base + 0.004f * side_w;
    };
    auto eval_y_leg = [&](float th) noexcept -> float {
        const float y_ing = bunny_sdf::eval_inguinal_crease_y(th, gp);
        const float abs_th = std::fabs(th);
        const float back_w = bunny_sdf::smoothstep_f(1.35f, 2.05f, abs_th);
        const float front_arc = 1.0f - back_w;
        const float arch_w = bunny_sdf::smoothstep_f(0.0f, 0.65f, abs_th)
                           * (1.0f - bunny_sdf::smoothstep_f(0.65f, 1.55f, abs_th));
        const float y_cut = y_ing + 0.006f * front_arc + front_arch * arch_w + back_cut * back_w;
        return clamp_val(y_cut, 0.720f, eval_y_top(th) - 0.014f);
    };

    std::vector<Vec3> P(static_cast<std::size_t>((kRings + 1) * (kSegs + 1)));
    std::vector<Vec3> N(static_cast<std::size_t>((kRings + 1) * (kSegs + 1)));
    auto idx = [](int r, int s) noexcept -> std::size_t {
        return static_cast<std::size_t>(r) * static_cast<std::size_t>(kSegs + 1) + static_cast<std::size_t>(s);
    };

    for (int s = 0; s <= kSegs; ++s) {
        const float th = -kPi + kTwoPi * (static_cast<float>(s) / static_cast<float>(kSegs));
        const float y_top_rim = eval_y_top(th);
        const float y_leg = eval_y_leg(th);
        const float st = std::sin(th), ct = std::cos(th);
        for (int r = 0; r <= kRings; ++r) {
            const float v = static_cast<float>(r) / static_cast<float>(kRings);
            const float y = lerp_f(y_leg, y_top_rim, v);
            const float rad = sample_torso_r(th, y, gp) + kOff;
            const Vec3 pos{bunny_sdf::spine_x_for(y, gp) + st * rad, y, bunny_sdf::spine_z_for(y, gp) + ct * rad};
            const Vec3 nrm = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(pos, gp), {st, 0.0f, ct});
            P[idx(r, s)] = pos;
            N[idx(r, s)] = nrm;
        }
    }

    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t i = 0; i < P.size(); ++i) {
        m.vertices.push_back({P[i], N[i], kUnderCloth, {kChSatin, 0.36f}});
    }
    const uint32_t stride = static_cast<uint32_t>(kSegs + 1);
    for (int r = 0; r < kRings; ++r) {
        for (int s = 0; s < kSegs; ++s) {
            const uint32_t a = base + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }

    // Sleek fitted underside crotch gusset strip bridging front bottom edge smoothly to back bottom edge
    static constexpr int kGU = 10;
    static constexpr int kGV = 8;
    const float yf = eval_y_leg(0.0f) + 0.008f;
    const float yb = eval_y_leg(kPi)  + 0.008f;
    const float rf = sample_torso_r(0.0f, yf, gp) + kOff;
    const float rb = sample_torso_r(kPi,  yb, gp) + kOff;
    const Vec3 pf{bunny_sdf::spine_x_for(yf, gp), yf, bunny_sdf::spine_z_for(yf, gp) + rf};
    const Vec3 pb{bunny_sdf::spine_x_for(yb, gp), yb, bunny_sdf::spine_z_for(yb, gp) - rb};
    const Vec3 pm{bunny_sdf::spine_x_for(0.736f, gp), 0.716f, bunny_sdf::spine_z_for(0.736f, gp)};
    const uint32_t gbase = static_cast<uint32_t>(m.vertices.size());
    const uint32_t gstride = static_cast<uint32_t>(kGV + 1);
    for (int iu = 0; iu <= kGU; ++iu) {
        const float u = static_cast<float>(iu) / static_cast<float>(kGU);
        const float omu = 1.0f - u;
        const Vec3 pc = pf * (omu * omu) + pm * (2.0f * omu * u) + pb * (u * u);
        const float hw = (lerp_f(0.032f, 0.022f, u) - 0.004f * std::sin(u * kPi)) * gp.body.hip_width_scale;
        for (int iv = 0; iv <= kGV; ++iv) {
            const float v = -1.0f + 2.0f * (static_cast<float>(iv) / static_cast<float>(kGV));
            Vec3 p = pc + Vec3{v * hw, 0.0f, 0.0f};
            Vec3 n{0.0f, -1.0f, 0.0f};
            for (int it = 0; it < 5; ++it) {
                const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), n);
                p = p - n * clamp_val(d - kOff, -0.015f, 0.015f);
                if (std::fabs(d - kOff) < 0.0002f) break;
            }
            n = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), {0.0f, -1.0f, 0.0f});
            m.vertices.push_back({p, n, kUnderCloth, {kChSatin, 0.36f}});
        }
    }
    for (int iu = 0; iu < kGU; ++iu) {
        for (int iv = 0; iv < kGV; ++iv) {
            const uint32_t a = gbase + static_cast<uint32_t>(iu) * gstride + static_cast<uint32_t>(iv);
            const uint32_t b = a + 1u, c = a + gstride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
        }
    }
}

// =============================================================================
// 2. Real 3D Sleeveless Open-Side Short-Kimono Bodice + Connected Shoulder Straps
//    + Cleanly Tucked White `Eri` Lapels + Hard-Edged Crisp Crimson/Gold/White Trim
// =============================================================================
inline void append_kimono_bodice_and_collar(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp,
    float obi_yc, float obi_y_top)
{
    const float thick = clamp_val(kp.cloth_thickness, 0.0010f, 0.030f);
    const float base_off = std::fmax(0.0056f, thick + 0.0018f);
    const float y_bot = 0.992f;
    const float y_top = 1.352f;
    // Lower clamp at 0.920 m guarantees collar_depth up to 0.350 m (including new 0.300 m default -> 1.018 m) is NEVER capped!
    const float y_v_apex = clamp_val(1.318f - kp.collar_depth, 0.920f, 1.315f);
    const float front_bw = clamp_val(kp.front_bodice_width, 0.35f, 1.65f);
    const float back_bw  = clamp_val(kp.back_bodice_width,  0.35f, 1.65f);
    const float lapel_w_mult = clamp_val(kp.lapel_width, 0.00f, 3.00f);
    const float trim_w_mult  = clamp_val(kp.bodice_trim_width, 0.00f, 3.00f);

    // Helper: evaluate SDF surface point at (theta, y) with smooth fabric bridging + strict under-bust clearance
    auto eval_bodice_pt = [&](float theta, float y, float extra_off) noexcept -> Vec3 {
        float r0 = sample_torso_r(theta, y, gp);
        const float r_l = sample_torso_r(theta - 0.24f, y, gp);
        const float r_r = sample_torso_r(theta + 0.24f, y, gp);
        const float r_bridge = std::fmax(r0, 0.5f * (r_l + r_r) * 0.975f);
        const float front_w = bunny_sdf::smoothstep_f(-0.20f, 0.35f, std::cos(theta));
        // Gentle extra clearance across the steep under-bust overhang (y in [1.04, 1.15]) so chords never graze skin!
        const float under_bust = front_w *
            bunny_sdf::smoothstep_f(1.035f, 1.075f, y) *
            (1.0f - bunny_sdf::smoothstep_f(1.115f, 1.165f, y));
        const float ub_pad = 0.0042f * under_bust;
        float r = lerp_f(r0, r_bridge, lerp_f(0.75f, 0.82f, front_w)) + base_off + extra_off + ub_pad;
        r = enforce_sdf_clear_r(theta, y, r, base_off + extra_off + ub_pad - 0.0004f, gp);
        return {bunny_sdf::spine_x_for(y, gp) + std::sin(theta) * r, y,
                bunny_sdf::spine_z_for(y, gp) + std::cos(theta) * r};
    };

    // Shared exact crest angles at y = y_top so front panels, shoulder straps & back panel stitch seamlessly!
    const float crest_inner_abs = 0.42f;
    const float crest_front_outer_abs = clamp_val(0.96f * front_bw, crest_inner_abs + 0.16f, 1.48f);
    const float crest_back_outer_abs  = clamp_val(0.92f * back_bw,  crest_inner_abs + 0.16f, 1.48f);

    // Shared front panel evaluation (used by BOTH front panel & front boundary of shoulder strap!)
    auto eval_front_panel = [&](bool is_over, float u_ord, float v) noexcept -> Vec3 {
        const float sgn = is_over ? -1.0f : 1.0f;
        const float layer_off = is_over ? (thick + 0.0018f) : 0.0f;
        const float y = lerp_f(y_bot, y_top, v);

        const float above_v = clamp_val((y - y_v_apex) / std::fmax(y_top - y_v_apex, 0.03f), 0.0f, 1.0f);
        const float below_v = clamp_val((y_v_apex - y) / std::fmax(y_v_apex - y_bot, 0.03f), 0.0f, 1.0f);
        // Generous crossover below V-apex so there is ZERO red triangular gap at the chest crossover!
        const float th_inner = sgn * (crest_inner_abs * std::pow(above_v, 0.92f) - 0.44f * below_v);

        const float side_scoop = 0.22f * std::sin(clamp_val((v - 0.08f) / 0.72f, 0.0f, 1.0f) * kPi);
        const float mid_outer  = clamp_val((1.16f - side_scoop) * front_bw, crest_inner_abs + 0.14f, 1.54f);
        const float th_outer   = sgn * lerp_f(mid_outer, crest_front_outer_abs, bunny_sdf::smoothstep_f(0.76f, 1.0f, v));

        const float th = lerp_f(th_inner, th_outer, u_ord);
        return eval_bodice_pt(th, y, layer_off);
    };

    // Shared back panel evaluation (used by BOTH back panel & back boundary of shoulder strap!)
    auto eval_back_panel = [&](float u_sym, float v) noexcept -> Vec3 {
        // u_sym in [-1, 1]: -1 = character's right (+X), +1 = character's left (-X)
        const float y = lerp_f(y_bot, y_top, v);
        const float side_scoop = 0.22f * std::sin(clamp_val((v - 0.08f) / 0.72f, 0.0f, 1.0f) * kPi);
        const float mid_back   = clamp_val((1.12f - side_scoop) * back_bw, crest_inner_abs + 0.14f, 1.54f);
        const float half_back  = lerp_f(mid_back, crest_back_outer_abs, bunny_sdf::smoothstep_f(0.76f, 1.0f, v));
        const float th = kPi + u_sym * half_back;
        return eval_bodice_pt(th, y, 0.0f);
    };

    // --- 2a. Front Left-Over-Right Overlapping Kimono Bodice Panels (Crisp Dynamic Hard-Edged Trim!) ---
    const float f_w_band = clamp_val(0.06f * trim_w_mult, 0.0f, 0.30f);
    const float f_g_band = clamp_val(0.04f * trim_w_mult, 0.0f, 0.16f);
    const float f_w_cut  = 1.0f - f_w_band;
    const float f_g_cut  = 1.0f - f_w_band - f_g_band;
    const auto u_front_knots = build_knot_grid(20, {f_w_band, f_w_band + f_g_band, f_g_cut, f_w_cut});
    const auto v_front_knots = build_knot_grid(22, {});
    const auto u_lapel_knots = build_knot_grid(8,  {0.18f, 0.82f});
    const auto v_lapel_knots = build_knot_grid(20, {});

    for (int pass = 0; pass < 2; ++pass) {
        const bool is_over = (pass == 1);
        const float sgn = is_over ? -1.0f : 1.0f;
        const float layer_off = is_over ? (thick + 0.0018f) : 0.0f;

        auto panel_pos = [&](float u, float v) noexcept -> Vec3 {
            const float u_ord = is_over ? (1.0f - u) : u;
            return eval_front_panel(is_over, u_ord, v);
        };
        auto panel_col = [&](float u, float) noexcept -> Vec4 {
            const float u_ord = is_over ? (1.0f - u) : u;
            if (f_w_band > 1e-4f && u_ord > f_w_cut) return kWhiteSilk;
            if (f_g_band > 1e-4f && u_ord > f_g_cut) return kGold;
            return kCrimson;
        };
        append_crisp_cloth_patch(
            m, u_front_knots, v_front_knots, thick, panel_pos, panel_col,
            {kChSatin, 0.78f}, {kChSatin, 0.30f},
            true, true, false, false);

        // --- Layered 3D White Silk Collar Lapel (`Eri`) — Cleanly Tucked Inside Upper Obi! ---
        // Terminates cleanly inside obi interior (y_lapel_bot > obi_y_bot) and tapers offset flush
        // underneath obi rim even when collar_depth = 0.300..0.350 m pushes y_v_apex <= y_lapel_bot!
        if (lapel_w_mult > 0.02f) {
            const float y_lapel_bot = clamp_val(obi_yc + 0.008f, y_bot + 0.010f, obi_y_top - 0.010f);
            const float inner_tuck_shift = 0.032f * clamp_val(lapel_w_mult, 0.25f, 1.25f);
            auto lapel_pos = [&](float u, float v) noexcept -> Vec3 {
                const float u_ord = is_over ? (1.0f - u) : u;
                const float y = lerp_f(y_lapel_bot, y_top + 0.003f, v);
                const float above_v = clamp_val((y - y_v_apex) / std::fmax(y_top - y_v_apex, 0.03f), 0.0f, 1.0f);
                const float below_v = clamp_val((y_v_apex - y) / std::fmax(y_v_apex - y_bot, 0.03f), 0.0f, 1.0f);
                const float th_inner = sgn * (crest_inner_abs * std::pow(above_v, 0.92f) - 0.44f * below_v);
                const float lapel_w = lerp_f(0.17f, 0.23f, v) * lapel_w_mult;
                const float th = clamp_val(th_inner + sgn * (u_ord * lapel_w - inner_tuck_shift), -1.56f, 1.56f);
                // Smoothly tuck lapel cleanly inside upper obi below obi_y_top + 0.018f (ZERO protrusion over black obi!)
                const float tuck_w = bunny_sdf::smoothstep_f(obi_y_top - 0.004f, obi_y_top + 0.020f, y);
                const float proud_off = (layer_off + thick * 0.62f + 0.0018f) * tuck_w + layer_off * (1.0f - tuck_w) * 0.15f;
                return eval_bodice_pt(th, y, proud_off);
            };
            auto lapel_col = [&](float u, float) noexcept -> Vec4 {
                const float u_ord = is_over ? (1.0f - u) : u;
                if (u_ord > 0.82f) return kGold;
                return kWhiteSilk;
            };
            append_crisp_cloth_patch(
                m, u_lapel_knots, v_lapel_knots, thick * 0.80f, lapel_pos, lapel_col,
                {kChSatin, 0.84f}, {kChSatin, 0.36f},
                true, true, false, true);
        }
    }

    // --- 2b. Back Sleeveless Kimono Bodice Panel (Dynamic Hard-Edged White/Gold Collar & Side Borders!) ---
    {
        const float b_sw = clamp_val(0.06f * trim_w_mult, 0.0f, 0.28f);
        const float b_sg = clamp_val(0.04f * trim_w_mult, 0.0f, 0.14f);
        const float b_tw = clamp_val(0.12f * trim_w_mult, 0.0f, 0.32f);
        const float b_tg = clamp_val(0.04f * trim_w_mult, 0.0f, 0.14f);
        const auto u_back_knots = build_knot_grid(24, {b_sw, b_sw + b_sg, 1.0f - b_sw - b_sg, 1.0f - b_sw});
        const auto v_back_knots = build_knot_grid(20, {1.0f - b_tw - b_tg, 1.0f - b_tw});
        auto back_pos = [&](float u, float v) noexcept -> Vec3 {
            return eval_back_panel(lerp_f(-1.0f, 1.0f, u), v);
        };
        auto back_col = [&](float u, float v) noexcept -> Vec4 {
            if (b_tw > 1e-4f && v > 1.0f - b_tw) return kWhiteSilk;
            if (b_tg > 1e-4f && v > 1.0f - b_tw - b_tg) return kGold;
            if (b_sw > 1e-4f && (u < b_sw || u > 1.0f - b_sw)) return kWhiteSilk;
            if (b_sg > 1e-4f && (u < b_sw + b_sg || u > 1.0f - b_sw - b_sg)) return kGold;
            return kCrimson;
        };
        append_crisp_cloth_patch(
            m, u_back_knots, v_back_knots, thick, back_pos, back_col,
            {kChSatin, 0.76f}, {kChSatin, 0.30f},
            true, true, false, false);
    }

    // --- 2c. Continuously Stitched Shoulder Straps (EXACT Match to Front & Back Top Rings!) ---
    float si_w = clamp_val(0.20f * trim_w_mult, 0.0f, 0.38f);
    float si_g = clamp_val(0.05f * trim_w_mult, 0.0f, 0.11f);
    float so_w = clamp_val(0.08f * trim_w_mult, 0.0f, 0.24f);
    float so_g = clamp_val(0.04f * trim_w_mult, 0.0f, 0.10f);
    const float sh_sum = si_w + si_g + so_w + so_g;
    if (sh_sum > 0.90f) {
        const float sc = 0.90f / sh_sum;
        si_w *= sc; si_g *= sc; so_w *= sc; so_g *= sc;
    }
    const auto u_sh_knots = build_knot_grid(12, {
        si_w, si_w + si_g, 1.0f - so_w - so_g, 1.0f - so_w,
        so_w, so_w + so_g, 1.0f - si_w - si_g, 1.0f - si_w
    });
    const auto v_sh_knots = build_knot_grid(14, {});
    for (int pass = 0; pass < 2; ++pass) {
        const bool is_over = (pass == 1); // Left shoulder (-X) meets over-panel; right (+X) meets under-panel
        const float sgn = is_over ? -1.0f : 1.0f;

        auto sh_pos = [&](float u, float v) noexcept -> Vec3 {
            // u_ord in [0, 1]: inner neck collar -> outer shoulder strap edge
            // v in [0, 1]: EXACT front crest (v=0) -> arched shoulder crown -> EXACT back crest (v=1)
            const float u_ord = (sgn > 0.0f) ? u : (1.0f - u);
            const Vec3 p_front = eval_front_panel(is_over, u_ord, 1.0f);
            // Map inner..outer on this side to back panel's u_sym in [-1, 1]
            const float back_u_inner = -sgn * (crest_inner_abs / std::fmax(crest_back_outer_abs, 0.45f));
            const float back_u_outer = -sgn * 1.0f;
            const Vec3 p_back = eval_back_panel(lerp_f(back_u_inner, back_u_outer, u_ord), 1.0f);

            // Smooth quadratic arch rising cleanly over the trapezius/deltoid crown
            const float arch = std::sin(v * kPi);
            const float crown_lift = lerp_f(0.052f, 0.022f, u_ord) * arch;
            Vec3 p = lerp_v3(p_front, p_back, v);
            p.y += crown_lift;
            // Push cleanly above torso SDF only on interior of strap (v in (0, 1)) so endpoints stay welded!
            const float end_mask = bunny_sdf::smoothstep_f(0.0f, 0.14f, v) * (1.0f - bunny_sdf::smoothstep_f(0.86f, 1.0f, v));
            if (end_mask > 1e-3f) {
                for (int it = 0; it < 4; ++it) {
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                    const float req = base_off + 0.0022f;
                    if (d >= req) break;
                    const Vec3 g = normalize_safe(bunny_sdf::evaluate_torso_shell_grad(p, gp), {0.0f, 1.0f, 0.0f});
                    p = p + g * ((req + 0.0005f - d) * end_mask);
                }
            }
            return p;
        };
        auto sh_col = [&](float u, float) noexcept -> Vec4 {
            const float u_ord = (sgn > 0.0f) ? u : (1.0f - u);
            if (si_w > 1e-4f && u_ord < si_w) return kWhiteSilk;
            if (si_g > 1e-4f && u_ord < si_w + si_g) return kGold;
            if (so_w > 1e-4f && u_ord > 1.0f - so_w) return kWhiteSilk;
            if (so_g > 1e-4f && u_ord > 1.0f - so_w - so_g) return kGold;
            return kCrimson;
        };
        append_crisp_cloth_patch(
            m, u_sh_knots, v_sh_knots, thick, sh_pos, sh_col,
            {kChSatin, 0.78f}, {kChSatin, 0.32f},
            true, true, false, false);
    }
}

// =============================================================================
// 3. Wide Sculpted Obi Waist Sash + Independent Rectangular Front/Back Skirt Panels
// =============================================================================
struct ObiAnchors {
    float y_bot{0.960f};
    float y_top{1.072f};
    float y_mid{1.016f};
    Vec3 back_bow_pos{0.0f, 1.015f, -0.085f};
    Vec3 back_bow_nrm{0.0f, 0.0f, -1.0f};
    std::array<float, 16> back_panel_y{};
    std::array<float, 16> back_panel_z{};

    [[nodiscard]] float eval_back_z(float y) const noexcept {
        if (y >= back_panel_y.front()) return back_panel_z.front();
        if (y <= back_panel_y.back()) return back_panel_z.back();
        for (std::size_t k = 0; k + 1u < back_panel_y.size(); ++k) {
            if (y <= back_panel_y[k] && y >= back_panel_y[k + 1u]) {
                const float sp = back_panel_y[k] - back_panel_y[k + 1u];
                const float t = (sp > 1e-6f) ? ((back_panel_y[k] - y) / sp) : 0.0f;
                return lerp_f(back_panel_z[k], back_panel_z[k + 1u], clamp_val(t, 0.0f, 1.0f));
            }
        }
        return back_panel_z.back();
    }
};

[[nodiscard]] inline ObiAnchors append_obi_and_skirt_panels(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp,
    float obi_cinch_m = 0.0f)
{
    ObiAnchors anc{};
    const float obi_h = clamp_val(kp.obi_height, 0.030f, 0.380f);
    anc.y_mid = 1.016f;
    anc.y_bot = std::fmax(0.78f, anc.y_mid - 0.5f * obi_h);
    anc.y_top = std::fmin(1.28f, anc.y_mid + 0.5f * obi_h);

    const float thick = clamp_val(kp.cloth_thickness, 0.0010f, 0.030f);
    const float obi_thick = thick + 0.0032f;
    const float obi_base_off = std::fmax(0.0120f, thick * 2.1f + 0.0040f);
    const float obi_off = std::fmax(obi_thick - 0.008f, obi_base_off - std::fmax(0.0f, obi_cinch_m));

    // --- 3a. 360-deg Wide Sculpted Obi Waistband (White + Deep Plum Brocade + Gold Piping) ---
    static constexpr int kOSegs = 96;
    static constexpr int kORings = 7;
    const float doth = kTwoPi / static_cast<float>(kOSegs);

    std::array<std::vector<Vec3>, kORings> oP_out{}, oP_in{}, oN_out{};
    std::array<float, kORings> oY{};
    for (int j = 0; j < kORings; ++j) {
        const float v = static_cast<float>(j) / static_cast<float>(kORings - 1);
        oY[j] = lerp_f(anc.y_bot, anc.y_top, v);
        const float sx = bunny_sdf::spine_x_for(oY[j], gp);
        const float sz = bunny_sdf::spine_z_for(oY[j], gp);
        oP_out[j].resize(static_cast<std::size_t>(kOSegs));
        oP_in[j].resize(static_cast<std::size_t>(kOSegs));
        oN_out[j].resize(static_cast<std::size_t>(kOSegs));

        std::vector<float> r_ring(static_cast<std::size_t>(kOSegs));
        for (int i = 0; i < kOSegs; ++i) {
            const float th = static_cast<float>(i) * doth;
            const float r0 = sample_torso_r(th, oY[j], gp);
            r_ring[static_cast<std::size_t>(i)] = enforce_sdf_clear_r(th, oY[j], r0 + obi_off, obi_off, gp);
        }
        std::vector<float> tmp(static_cast<std::size_t>(kOSegs));
        for (int p = 0; p < 3; ++p) {
            for (int i = 0; i < kOSegs; ++i) {
                const int im = (i + kOSegs - 1) % kOSegs;
                const int ip = (i + 1) % kOSegs;
                tmp[static_cast<std::size_t>(i)] = std::fmax(
                    r_ring[static_cast<std::size_t>(i)],
                    0.25f * r_ring[static_cast<std::size_t>(im)] + 0.50f * r_ring[static_cast<std::size_t>(i)] + 0.25f * r_ring[static_cast<std::size_t>(ip)]);
            }
            r_ring.swap(tmp);
        }
        for (int i = 0; i < kOSegs; ++i) {
            const float th = static_cast<float>(i) * doth;
            const float st = std::sin(th), ct = std::cos(th);
            const float ro = r_ring[static_cast<std::size_t>(i)];
            const float ri = std::fmax(0.03f, ro - obi_thick);
            oP_out[j][static_cast<std::size_t>(i)] = {sx + st * ro, oY[j], sz + ct * ro};
            oP_in[j][static_cast<std::size_t>(i)]  = {sx + st * ri, oY[j], sz + ct * ri};
        }
    }
    for (int j = 0; j < kORings; ++j) {
        const int jm = std::max(0, j - 1);
        const int jp = std::min(kORings - 1, j + 1);
        for (int i = 0; i < kOSegs; ++i) {
            const int im = (i + kOSegs - 1) % kOSegs;
            const int ip = (i + 1) % kOSegs;
            const float th = static_cast<float>(i) * doth;
            const Vec3 dt = oP_out[j][static_cast<std::size_t>(ip)] - oP_out[j][static_cast<std::size_t>(im)];
            const Vec3 dy = oP_out[jp][static_cast<std::size_t>(i)] - oP_out[jm][static_cast<std::size_t>(i)];
            oN_out[j][static_cast<std::size_t>(i)] = normalize_safe(cross(dt, dy), {std::sin(th), 0.0f, std::cos(th)});
        }
    }

    const Vec4 obi_band_cols[kORings - 1] = {
        kWhiteSilk, kObiDark, kObiDark, kObiDark, kObiDark, kWhiteSilk
    };
    const uint32_t stride = static_cast<uint32_t>(kOSegs + 1);
    for (int j = 0; j < kORings - 1; ++j) {
        const Vec4 col = obi_band_cols[j];
        const Vec4 col_in = darken(col, 0.78f);
        const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
        for (int r : {j, j + 1}) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                m.vertices.push_back({oP_out[r][idx], oN_out[r][idx], col, {kChSatin, 0.80f}});
            }
        }
        const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
        for (int r : {j, j + 1}) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                m.vertices.push_back({oP_in[r][idx], oN_out[r][idx] * -1.0f, col_in, {kChSatin, 0.30f}});
            }
        }
        for (int i = 0; i < kOSegs; ++i) {
            const uint32_t a = ob + static_cast<uint32_t>(i);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);

            const uint32_t ia = ib + static_cast<uint32_t>(i);
            const uint32_t ib2 = ia + 1u, ic = ia + stride, id = ic + 1u;
            m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib2);
            m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
        }
    }
    auto emit_obi_cap = [&](int jr, bool is_top) {
        const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
        const Vec3 ydir = is_top ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{0.0f, -1.0f, 0.0f};
        for (int row = 0; row < 2; ++row) {
            for (int i = 0; i <= kOSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kOSegs);
                const Vec3 pos = (row == 0) ? oP_out[jr][idx] : oP_in[jr][idx];
                m.vertices.push_back({pos, ydir, kWhiteSilk, {kChSatin, 0.80f}});
            }
        }
        for (int i = 0; i < kOSegs; ++i) {
            const uint32_t a = cb + static_cast<uint32_t>(i);
            const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
            if (is_top) {
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            } else {
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
            }
        }
    };
    emit_obi_cap(kORings - 1, true);
    emit_obi_cap(0, false);

    std::vector<Vec3> p_top(kOSegs), p_bot(kOSegs), p_mid(kOSegs);
    for (int i = 0; i < kOSegs; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        p_top[idx] = oP_out[kORings - 1][idx] + oN_out[kORings - 1][idx] * 0.0010f;
        p_bot[idx] = oP_out[0][idx] + oN_out[0][idx] * 0.0010f;
        p_mid[idx] = oP_out[kORings / 2][idx] + oN_out[kORings / 2][idx] * 0.0022f;
    }
    append_piping_loop(m, p_top, oN_out[kORings - 1], 0.0018f, kGold, {kChSatin, 0.90f}, 6);
    append_piping_loop(m, p_bot, oN_out[0],           0.0018f, kGold, {kChSatin, 0.90f}, 6);
    append_piping_loop(m, p_mid, oN_out[kORings / 2], 0.0036f, kCrimson, {kChSatin, 0.85f}, 8);

    {
        const Vec3 fc = p_mid[0] + oN_out[kORings / 2][0] * 0.004f;
        const std::size_t s0 = m.vertices.size();
        m.add_ellipsoid(fc, {0.015f, 0.015f, 0.007f}, 6, 10, kGold);
        m.add_ellipsoid(fc + Vec3{0.0f, 0.0f, 0.005f}, {0.007f, 0.007f, 0.005f}, 5, 8, kCrimson);
        m.add_ellipsoid(fc + Vec3{0.0f, 0.0f, 0.008f}, {0.0035f, 0.0035f, 0.003f}, 4, 6, kGoldHi);
        bunny_sdf::tag_accessory_range(m, s0, 0.88f);
    }

    const std::size_t back_idx = static_cast<std::size_t>(kOSegs / 2);
    anc.back_bow_pos = oP_out[kORings / 2][back_idx];
    anc.back_bow_nrm = normalize_safe(oN_out[kORings / 2][back_idx], {0.0f, 0.0f, -1.0f});

    // --- 3b. Independent Rectangular Front & Back Hanging Skirt Panels! ---
    //     Single C-inf smooth strictly-monotonic lateral wrap across [0.04 .. 0.45 m]
    //     eliminates discontinuous back-skirt self-folding & normal inversion at all widths/flares!
    const float y_sk_top = anc.y_bot + 0.018f;
    const float sk_thick = clamp_val(thick * 0.92f, 0.0010f, 0.025f);
    const float sk_flare = clamp_val(kp.skirt_flare, -0.080f, 0.450f);

    const auto u_sk_knots = build_knot_grid(26, {0.055f, 0.088f, 0.912f, 0.945f});
    const auto v_sk_knots = build_knot_grid(18, {0.075f, 0.120f});

    auto build_rect_skirt_panel = [&](bool is_back, float base_half_w, float hem_len_in) {
        const float hw0 = clamp_val(base_half_w, 0.040f, 0.450f);
        const float hem_len = clamp_val(hem_len_in, 0.050f, 1.200f);
        const float y_sk_bot = std::fmax(0.04f, anc.y_bot - hem_len);
        static constexpr int kGU = 32;
        static constexpr int kGV = 20;

        // One consistent per-panel reference wrap radius so lateral angle stays straight vertically when flare == 0!
        const float y_hip_ref = clamp_val(anc.y_bot - 0.10f, 0.72f, 0.96f);
        const float r_body_hip = sample_torso_r(is_back ? kPi : 0.0f, y_hip_ref, gp);
        const float r_panel = std::fmax(0.125f * gp.body.hip_width_scale, r_body_hip + 0.024f);
        constexpr float kMaxWrapAngle = 1.44f; // Strictly < pi/2 -> strictly monotonic sin(a) & cos(a) > 0.13!

        std::array<std::array<Vec3, kGU + 1>, kGV + 1> grid{};
        std::array<float, kGU + 1> prev_r{};
        prev_r.fill(0.0f);

        for (int iv = 0; iv <= kGV; ++iv) {
            const float v_down = static_cast<float>(iv) / static_cast<float>(kGV); // 0 = top, 1 = bottom hem
            const float y = lerp_f(y_sk_top, y_sk_bot, v_down);
            const float sx = bunny_sdf::spine_x_for(y, gp);
            const float sz = bunny_sdf::spine_z_for(y, gp);
            const float target_hw = std::fmax(0.028f, hw0 + sk_flare * v_down);

            for (int iu = 0; iu <= kGU; ++iu) {
                const float u = static_cast<float>(iu) / static_cast<float>(kGU);
                // Orient u so du x (+Y) always points OUTWARD (+Z for front, -Z for back)!
                const float u_signed = is_back ? (1.0f - 2.0f * u) : (2.0f * u - 1.0f);
                const float x_off = u_signed * target_hw;

                // Single smooth strictly-monotonic wrap angle (ZERO piecewise jump / ZERO self-fold!)
                const float a = kMaxWrapAngle * std::tanh(x_off / (r_panel * kMaxWrapAngle));
                const float th = is_back ? (kPi - a) : a;

                const float width_excess = std::fmax(0.0f, std::fabs(x_off) - r_panel * 1.02f);
                const float base_clear = 0.0155f + width_excess * 0.48f + std::fmax(0.0f, sk_flare) * 0.24f * v_down;
                float r = sample_torso_r(th, y, gp) + base_clear;
                r = enforce_sdf_clear_r(th, y, r, 0.0145f, gp);
                // Subtle vertical silk drape ripple preserving clean rectangular silhouette
                const float drape = 0.0024f * std::sin((u * 3.0f - 1.5f) * kPi) * bunny_sdf::smoothstep_f(0.10f, 0.85f, v_down);
                r = std::fmax(0.04f, r + drape);

                // Gravity hang: never cave inward below hip/glute apex as fabric drops straight down
                if (iv > 0) {
                    const float flare_step = std::fmax(0.0f, sk_flare) * (0.28f / static_cast<float>(kGV));
                    if (r < prev_r[static_cast<std::size_t>(iu)] + flare_step) {
                        r = prev_r[static_cast<std::size_t>(iu)] + flare_step;
                    }
                }

                Vec3 pt{sx + std::sin(th) * r, y, sz + std::cos(th) * r};
                for (int it = 0; it < 3; ++it) {
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(pt, gp);
                    if (d >= 0.0140f) break;
                    r += (0.0148f - d);
                    pt.x = sx + std::sin(th) * r;
                    pt.z = sz + std::cos(th) * r;
                }
                prev_r[static_cast<std::size_t>(iu)] = r;
                grid[static_cast<std::size_t>(iv)][static_cast<std::size_t>(iu)] = pt;
            }
        }

        auto panel_pos = [&](float u, float v) noexcept -> Vec3 {
            // v = 0 at BOTTOM, v = 1 at TOP -> cross(du, dv) points OUTWARD!
            const float v_down = 1.0f - v;
            const float fiv = clamp_val(v_down, 0.0f, 1.0f) * static_cast<float>(kGV);
            const float fiu = clamp_val(u, 0.0f, 1.0f) * static_cast<float>(kGU);
            const int iv0 = std::min(static_cast<int>(std::floor(fiv)), kGV - 1);
            const int iu0 = std::min(static_cast<int>(std::floor(fiu)), kGU - 1);
            const float fv = fiv - static_cast<float>(iv0);
            const float fu = fiu - static_cast<float>(iu0);
            const Vec3 p0 = lerp_v3(grid[iv0][iu0], grid[iv0][iu0 + 1], fu);
            const Vec3 p1 = lerp_v3(grid[iv0 + 1][iu0], grid[iv0 + 1][iu0 + 1], fu);
            return lerp_v3(p0, p1, fv);
        };

        auto panel_col = [](float u, float v) noexcept -> Vec4 {
            if (v < 0.075f || u < 0.055f || u > 0.945f) return kWhiteSilk;
            if (v < 0.120f || u < 0.088f || u > 0.912f) return kGold;
            return kCrimson;
        };

        append_crisp_cloth_patch(
            m, u_sk_knots, v_sk_knots, sk_thick, panel_pos, panel_col,
            {kChSatin, 0.78f}, {kChSatin, 0.30f},
            true, true, true, false);

        if (is_back) {
            for (std::size_t k = 0; k < anc.back_panel_y.size(); ++k) {
                const float v_down = static_cast<float>(k) / static_cast<float>(anc.back_panel_y.size() - 1u);
                const float y = lerp_f(y_sk_top, y_sk_bot, v_down);
                anc.back_panel_y[k] = y;
                float min_z = bunny_sdf::spine_z_for(y, gp) - 0.08f;
                for (int iu = kGU / 4; iu <= (3 * kGU) / 4; ++iu) {
                    const float u = static_cast<float>(iu) / static_cast<float>(kGU);
                    min_z = std::fmin(min_z, panel_pos(u, 1.0f - v_down).z);
                }
                anc.back_panel_z[k] = min_z;
            }
        }
    };

    build_rect_skirt_panel(false, kp.front_skirt_width, kp.front_hem_length);
    build_rect_skirt_panel(true,  kp.back_skirt_width,  kp.back_hem_length);
    return anc;
}

// =============================================================================
// 4. Prominent Sculpted 3D Back Obi Ribbon Bow + Long Flowing Tails (Crisp Trim!)
// =============================================================================
inline void append_back_obi_bow(
    MeshData& m, const ObiAnchors& anc, const KurenaiCustomParams& kp)
{
    const float s = clamp_val(kp.back_bow_scale, 0.0f, 4.50f);
    if (s < 0.04f) return;
    const Vec3 W = normalize_safe(anc.back_bow_nrm, {0.0f, 0.0f, -1.0f});
    const Vec3 U = normalize_safe(cross({0.0f, 1.0f, 0.0f}, W), {-1.0f, 0.0f, 0.0f});
    const Vec3 V = normalize_safe(cross(W, U), {0.0f, 1.0f, 0.0f});
    const Vec3 C = anc.back_bow_pos + W * 0.004f;

    const float bow_thick = clamp_val(kp.cloth_thickness * 0.90f, 0.0014f, 0.020f);
    const Vec2 uv_out{kChSatin, 0.82f};
    const Vec2 uv_in{kChSatin, 0.34f};

    const auto u_loop = build_knot_grid(24, {});
    const auto v_loop = build_knot_grid(10, {0.10f, 0.16f, 0.84f, 0.90f});
    for (float side : {-1.0f, 1.0f}) {
        auto loop_pos = [&](float u, float v) noexcept -> Vec3 {
            const float sp = (side > 0.0f) ? u : (1.0f - u);
            const float ang = sp * kPi;
            const float sa = std::fmax(0.0f, std::sin(ang));
            const float ca = std::cos(ang);

            const float reach = (0.125f * std::pow(sa, 0.72f) + 0.015f * sa) * s;
            const float depth = (0.032f + 0.028f * ca * std::pow(sa, 0.40f) - 0.006f * (1.0f - sa)) * s;
            const float lift  = (0.016f * std::pow(sa, 0.80f) + 0.008f * ca * sa) * s;

            const float vv = v * 2.0f - 1.0f;
            const float half_h = lerp_f(0.018f, 0.048f, std::pow(sa, 0.60f)) * s;
            const float pinch = (-0.005f * std::exp(-(vv * vv) / 0.18f) * (1.0f - 0.55f * sa)
                                + 0.004f * (1.0f - vv * vv) * sa) * s;
            return C + U * (side * reach) + V * (lift + vv * half_h) + W * (depth + pinch * (ca >= 0.0f ? 1.0f : -0.4f));
        };
        auto loop_col = [](float, float v) noexcept -> Vec4 {
            if (v < 0.10f || v > 0.90f) return kWhiteSilk;
            if (v < 0.16f || v > 0.84f) return kGold;
            return kCrimson;
        };
        append_crisp_cloth_patch(m, u_loop, v_loop, bow_thick, loop_pos, loop_col, uv_out, uv_in, false, false, true, true);
    }

    {
        const auto u_kn = build_knot_grid(10, {0.15f, 0.85f});
        const auto v_kn = build_knot_grid(14, {});
        auto knot_pos = [&](float u, float v) noexcept -> Vec3 {
            const float uu = u * 2.0f - 1.0f;
            const float th = (v - 0.5f) * (kPi * 1.15f);
            const float ct = std::cos(th), st = std::sin(th);
            const float cinch = 1.0f - 0.12f * (ct * ct);
            const float hw = 0.022f * cinch * s;
            const float rv = 0.028f * (1.0f + 0.08f * (1.0f - uu * uu)) * s;
            const float rw = 0.030f * (1.0f + 0.14f * (1.0f - uu * uu)) * s;
            return C + U * (uu * hw) + V * (st * rv) + W * ((0.020f * s) + ct * rw);
        };
        auto knot_col = [](float u, float) noexcept -> Vec4 {
            if (u < 0.15f || u > 0.85f) return kGold;
            return kWhiteSilk;
        };
        append_crisp_cloth_patch(m, u_kn, v_kn, bow_thick, knot_pos, knot_col, {kChSatin, 0.86f}, uv_in, true, true, false, false);
    }

    const auto u_tl = build_knot_grid(18, {0.80f, 0.86f});
    const auto v_tl = build_knot_grid(8,  {0.12f, 0.88f});
    for (float side : {-1.0f, 1.0f}) {
        const float tail_len = ((side < 0.0f) ? 0.34f : 0.31f) * s;
        const float y_start = C.y - 0.015f * s;
        const float y_end = std::fmax(0.05f, y_start - tail_len);

        auto tail_pos = [&](float u, float v) noexcept -> Vec3 {
            const float vv = v * 2.0f - 1.0f;
            const float notch = 0.026f * s * (1.0f - std::fabs(vv)) * bunny_sdf::smoothstep_f(0.78f, 1.0f, u);
            const float y = lerp_f(y_start, y_end, u) + notch;
            const float x_ctr = C.x + side * (0.024f + 0.095f * std::pow(u, 1.15f)) * s;
            const float hw = lerp_f(0.018f, 0.034f, std::pow(u, 0.78f)) * s;
            const float z_back = anc.eval_back_z(y);
            const float z_knot = C.z - 0.032f * s;
            const float z_base = std::fmin(lerp_f(z_knot, z_back - 0.022f, bunny_sdf::smoothstep_f(0.0f, 0.32f, u)),
                                           z_back - 0.016f);
            const float z_wave = -0.010f * std::sin(u * kPi * 1.6f) * u + 0.004f * (vv * vv);
            return {x_ctr - vv * hw, y, z_base + z_wave};
        };
        auto tail_col = [](float u, float v) noexcept -> Vec4 {
            if (u > 0.80f && u < 0.86f) return kGold;
            if (v < 0.12f || v > 0.88f) return kWhiteSilk;
            return kCrimson;
        };
        append_crisp_cloth_patch(m, u_tl, v_tl, bow_thick * 0.85f, tail_pos, tail_col, uv_out, uv_in, false, true, true, true);
    }
}

// =============================================================================
// 5. Dedicated Rigged Kunoichi Arms, Curved-Spline `Kote` Forearm Guards (ZERO
//    Skin Poke-Through!), Natural Splayed Left Hand & Wide-Range Folding Fan!
// =============================================================================
inline void append_kunoichi_arms_hands_and_fan(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp,
    float armband_cinch_m = 0.0f)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float sw = gp.body.shoulder_width_scale;
    const float ua = gp.body.upper_arm_length_scale;
    const float la = gp.body.lower_arm_length_scale;
    const float hs = gp.body.hand_scale;
    const float fl = gp.body.finger_length_scale;

    struct AKey { Vec3 c; float r; };
    const std::array<AKey, 6> kBaseL = {{
        {{-0.154f, 1.306f, -0.008f}, 0.034f},
        {{-0.172f, 1.262f, -0.010f}, 0.031f},
        {{-0.194f, 1.202f, -0.012f}, 0.0280f},
        {{-0.214f, 1.114f, -0.006f}, 0.0250f},
        {{-0.198f, 1.032f,  0.018f}, 0.0230f},
        {{-0.174f, 0.958f,  0.044f}, 0.0190f}
    }};
    const std::array<AKey, 6> kBaseR = {{
        {{ 0.158f, 1.308f, -0.004f}, 0.034f},
        {{ 0.178f, 1.266f,  0.006f}, 0.031f},
        {{ 0.206f, 1.208f,  0.022f}, 0.0280f},
        {{ 0.238f, 1.142f,  0.064f}, 0.0250f},
        {{ 0.252f, 1.186f,  0.132f}, 0.0230f},
        {{ 0.246f, 1.226f,  0.194f}, 0.0190f}
    }};

    auto rig_arm = [&](const std::array<AKey, 6>& src) noexcept -> std::array<AKey, 6> {
        std::array<AKey, 6> dst = src;
        if (gp.body.is_default()) return dst;
        const Vec3 sh0 = src[0].c;
        const Vec3 sh_rig{sh0.x * sw, rig.map_y(sh0.y), sh0.z};
        const Vec3 el0 = src[3].c;
        const Vec3 el_rig = sh_rig + (el0 - sh0) * ua;
        dst[0] = {sh_rig, src[0].r};
        dst[1] = {sh_rig + (src[1].c - sh0) * lerp_f(1.0f, ua, 0.55f), src[1].r};
        dst[2] = {sh_rig + (src[2].c - sh0) * ua, src[2].r};
        dst[3] = {el_rig, src[3].r};
        dst[4] = {el_rig + (src[4].c - el0) * la, src[4].r};
        dst[5] = {el_rig + (src[5].c - el0) * la, src[5].r};
        return dst;
    };

    const auto arm_l = rig_arm(kBaseL);
    const auto arm_r = rig_arm(kBaseR);

    // 1. Sleek 20-segment smooth parametric arms + Curved-Spline `Kote` Forearm Guards!
    //    Lofting each kote directly along the exact Catmull-Rom forearm spline rings guarantees
    //    100% uniform radial clearance over keys[4] -> ZERO forearm skin poke-through!
    static constexpr int kRadialSegs = 20;
    static constexpr int kRings = 26;

    for (int side = 0; side < 2; ++side) {
        const auto& keys = (side == 0) ? arm_l : arm_r;
        std::array<Vec3, kRings + 1> centers{};
        std::array<float, kRings + 1> rads{};
        std::array<Vec3, kRings + 1> frames_u{}, frames_v{};

        for (int r = 0; r <= kRings; ++r) {
            const float u = 1.0f + 4.0f * (static_cast<float>(r) / static_cast<float>(kRings));
            const int i1 = std::min(static_cast<int>(std::floor(u)), 4);
            const float t = u - static_cast<float>(i1);
            const int i0 = std::max(0, i1 - 1);
            const int i2 = std::min(5, i1 + 1);
            const int i3 = std::min(5, i1 + 2);
            centers[r] = bunny_sdf::catmull_rom(keys[i0].c, keys[i1].c, keys[i2].c, keys[i3].c, t);
            rads[r]    = bunny_sdf::catmull_rom_f(keys[i0].r, keys[i1].r, keys[i2].r, keys[i3].r, t);
        }

        Vec3 prev_t = normalize_safe(centers[1] - centers[0], {0.0f, -1.0f, 0.0f});
        Vec3 fu = normalize_safe(cross(prev_t, {0.0f, 0.0f, 1.0f}), {1.0f, 0.0f, 0.0f});
        if (length_sq(fu) < 0.01f) fu = {1.0f, 0.0f, 0.0f};
        Vec3 fv = normalize_safe(cross(prev_t, fu), {0.0f, 0.0f, 1.0f});
        for (int r = 0; r <= kRings; ++r) {
            const Vec3 tang = normalize_safe(centers[std::min(kRings, r + 1)] - centers[std::max(0, r - 1)], prev_t);
            fu = normalize_safe(fu - tang * dot(fu, tang), fu);
            fv = normalize_safe(cross(tang, fu), fv);
            prev_t = tang;
            frames_u[r] = fu;
            frames_v[r] = fv;
        }

        // Emit arm skin tube
        {
            const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
            for (int r = 0; r <= kRings; ++r) {
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                    const Vec3 nrm = normalize_safe(frames_u[r] * std::cos(ang) + frames_v[r] * std::sin(ang), frames_u[r]);
                    m.vertices.push_back({centers[r] + nrm * rads[r], nrm, kSkin, {1.0f, 1.0f}});
                }
            }
            const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
            for (int r = 0; r < kRings; ++r) {
                for (int s = 0; s < kRadialSegs; ++s) {
                    const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                }
            }
        }

        // Emit Curved-Spline `Kote` Forearm Guard directly along rings [15..25] (crisp separate color sleeves!)
        auto emit_spline_sleeve = [&](int r0, int r1, float rad_add, Vec4 col) {
            const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());
            const int cnt = r1 - r0;
            if (cnt <= 0) return;
            for (int r = r0; r <= r1; ++r) {
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                    const Vec3 nrm = normalize_safe(frames_u[r] * std::cos(ang) + frames_v[r] * std::sin(ang), frames_u[r]);
                    m.vertices.push_back({centers[r] + nrm * (rads[r] + rad_add), nrm, col, {kChSatin, 0.78f}});
                }
            }
            const uint32_t stride = static_cast<uint32_t>(kRadialSegs + 1);
            for (int r = 0; r < cnt; ++r) {
                for (int s = 0; s < kRadialSegs; ++s) {
                    const uint32_t a = base_v + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
                    const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                }
            }
            // End-cap bevel rings closing the sleeve cleanly against the arm
            for (int end_idx : {0, 1}) {
                const int rr = (end_idx == 0) ? r0 : r1;
                const Vec3 cap_n = normalize_safe(
                    (end_idx == 0) ? (centers[rr] - centers[rr + 1]) : (centers[rr] - centers[rr - 1]),
                    {0.0f, 1.0f, 0.0f});
                const uint32_t cb = static_cast<uint32_t>(m.vertices.size());
                for (int s = 0; s <= kRadialSegs; ++s) {
                    const float ang = (static_cast<float>(s) / static_cast<float>(kRadialSegs)) * kTwoPi;
                    const Vec3 nrm = normalize_safe(frames_u[rr] * std::cos(ang) + frames_v[rr] * std::sin(ang), frames_u[rr]);
                    m.vertices.push_back({centers[rr] + nrm * (rads[rr] + rad_add), cap_n, col, {kChSatin, 0.72f}});
                    m.vertices.push_back({centers[rr] + nrm * (rads[rr] - 0.0005f), cap_n, darken(col, 0.76f), {kChSatin, 0.35f}});
                }
                for (int s = 0; s < kRadialSegs; ++s) {
                    const uint32_t a = cb + static_cast<uint32_t>(s * 2);
                    const uint32_t b = a + 1u, c = a + 2u, d = a + 3u;
                    if (end_idx == 0) {
                        m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                    } else {
                        m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                        m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                    }
                }
            }
        };

        emit_spline_sleeve(15, 16, 0.0068f, kWhiteSilk); // Upper white silk cuff
        emit_spline_sleeve(16, 24, 0.0054f, kCrimson);   // Main curved crimson kote guard
        emit_spline_sleeve(24, 25, 0.0068f, kWhiteSilk); // Lower white silk wrist cuff
    }

    // 2. Crimson Silk Upper Armbands (concealing deltoid-to-arm seam cleanly, cinched consistently with overlap!)
    {
        const float ab_c = std::fmax(0.0f, armband_cinch_m);
        const std::size_t sb = m.vertices.size();
        m.add_tapered_limb(lerp_v3(arm_l[0].c, arm_l[2].c, 0.36f), lerp_v3(arm_l[0].c, arm_l[2].c, 0.56f),
                           std::fmax(0.024f, 0.037f - ab_c), std::fmax(0.023f, 0.0355f - ab_c), 18, kCrimson, true);
        m.add_tapered_limb(lerp_v3(arm_r[0].c, arm_r[2].c, 0.36f), lerp_v3(arm_r[0].c, arm_r[2].c, 0.56f),
                           std::fmax(0.024f, 0.037f - ab_c), std::fmax(0.023f, 0.0355f - ab_c), 18, kCrimson, true);
        for (std::size_t i = sb; i < m.vertices.size(); ++i) m.vertices[i].uv = {kChSatin, 0.78f};
    }

    // 3. Sculpted Slender Kunoichi Hands & 2-Segment Fingers (Natural Splay & Gentle Knuckle Curl!)
    const Vec3 l_wr = arm_l[5].c;
    const Vec3 r_wr = arm_r[5].c;
    const Vec3 rp_mid = r_wr + Vec3{-0.012f, 0.018f, 0.028f} * hs;
    {
        const std::size_t sh = m.vertices.size();
        // Left graceful martial hand: natural finger splay + gentle progressive knuckle curl (reads cleanly from front!)
        const Vec3 lp_mid = l_wr + Vec3{0.010f, -0.036f, 0.020f} * hs;
        m.add_tapered_limb(l_wr, lp_mid, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(lp_mid, {0.016f * hs, 0.031f * hs, 0.024f * hs}, 6, 8, kSkin, 0.22f, -0.44f, 0.24f);
        const float lf_dx[4]   = {-0.010f, -0.003f,  0.005f,  0.012f}; // Natural front-readable finger splay
        const float lf_dz[4]   = { 0.017f,  0.006f, -0.005f, -0.016f};
        const float lf_len[4]  = { 0.052f,  0.058f,  0.053f,  0.042f};
        const float lf_rad[4]  = { 0.0058f, 0.0060f, 0.0056f, 0.0048f};
        const float lf_curl[4] = { 0.22f,   0.32f,   0.44f,   0.56f};  // Progressive ergonomic curl index -> pinky!
        for (int fi = 0; fi < 4; ++fi) {
            const float curl = lf_curl[fi];
            const Vec3 k0 = lp_mid + Vec3{lf_dx[fi] * 0.65f, -0.025f, lf_dz[fi]} * hs;
            const Vec3 k1 = k0 + Vec3{lf_dx[fi] * 0.55f + 0.014f * curl, -lf_len[fi] * 0.54f, 0.009f + 0.008f * (1.0f - curl)} * (hs * fl);
            const Vec3 k2 = k1 + Vec3{0.022f * curl + 0.004f, -lf_len[fi] * (0.46f - 0.10f * curl), 0.006f - 0.012f * curl} * (hs * fl);
            m.add_tapered_limb(k0, k1, lf_rad[fi] * hs,         lf_rad[fi] * 0.80f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, lf_rad[fi] * 0.80f * hs, lf_rad[fi] * 0.48f * hs, 6, kSkin, true);
        }
        {
            const Vec3 t0 = lp_mid + Vec3{0.005f, 0.005f, 0.015f} * hs;
            const Vec3 t1 = t0 + Vec3{0.014f, -0.019f, 0.020f} * (hs * fl);
            const Vec3 t2 = t1 + Vec3{0.012f, -0.015f, 0.008f} * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0068f * hs, 0.0052f * hs, 6, kSkin, true);
            m.add_tapered_limb(t1, t2, 0.0052f * hs, 0.0038f * hs, 6, kSkin, true);
        }

        // Right fan-holding hand
        m.add_tapered_limb(r_wr, rp_mid, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(rp_mid, {0.022f * hs, 0.024f * hs, 0.018f * hs}, 6, 8, kSkin, -0.15f, -0.25f, 0.15f);
        for (int fi = 0; fi < 4; ++fi) {
            const float fy = (0.015f - 0.010f * static_cast<float>(fi)) * hs;
            const float flen = (0.048f - 0.003f * std::fabs(static_cast<float>(fi) - 1.3f)) * hs * fl;
            const Vec3 k0 = rp_mid + Vec3{-0.010f * hs, fy, 0.012f * hs};
            const Vec3 k1 = k0 + Vec3{-flen * 0.48f, 0.004f * hs, flen * 0.34f};
            const Vec3 k2 = k0 + Vec3{-flen * 0.68f, 0.002f * hs, -flen * 0.06f};
            m.add_tapered_limb(k0, k1, 0.0058f * hs, 0.0048f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, 0.0048f * hs, 0.0034f * hs, 6, kSkin, true);
        }
        {
            const Vec3 t0 = rp_mid + Vec3{0.010f, 0.014f, 0.012f} * hs;
            const Vec3 t1 = t0 + Vec3{-0.016f, 0.016f, 0.014f} * (hs * fl);
            const Vec3 t2 = t0 + Vec3{-0.028f, 0.020f, 0.008f} * (hs * fl);
            m.add_tapered_limb(t0, t1, 0.0068f * hs, 0.0052f * hs, 6, kSkin, true);
            m.add_tapered_limb(t1, t2, 0.0052f * hs, 0.0038f * hs, 6, kSkin, true);
        }
        bunny_sdf::tag_accessory_range(m, sh, 0.16f);
    }

    // 4. Sculpted Japanese Folding Fan (`Sensu`) — Generous Wide Range up to ~3m Giant Comedy Fan!
    const float fs = clamp_val(kp.fan_scale, 0.0f, 15.0f);
    if (fs > 0.04f) {
        const Vec3 pivot = rp_mid + Vec3{0.012f, 0.006f, 0.014f} * hs;
        const Vec3 fan_up = normalize_safe({0.42f, 0.89f, 0.18f}, {0.0f, 1.0f, 0.0f});
        const Vec3 fan_rt = normalize_safe(cross(fan_up, {-0.20f, -0.14f, 0.97f}), {1.0f, 0.0f, 0.0f});
        const Vec3 fan_n  = normalize_safe(cross(fan_rt, fan_up), {0.0f, 0.0f, 1.0f});

        const float r_inner = 0.070f * fs;
        const float r_outer = 0.215f * fs; // At fs = 14.0 -> r_outer = 3.01 m (~3-meter giant fan!)
        const float thick_scale = std::pow(fs, 0.62f); // Crisp structural thickness even at 3m scale!
        const float arc_half = 1.05f;

        const std::size_t sf_acc = m.vertices.size();
        m.add_ellipsoid(pivot, {0.007f * thick_scale, 0.007f * thick_scale, 0.007f * thick_scale}, 5, 8, kGoldHi);
        for (int ri = 0; ri <= 10; ++ri) {
            const float a = lerp_f(-arc_half, arc_half, static_cast<float>(ri) / 10.0f);
            const Vec3 dir = fan_up * std::cos(a) + fan_rt * std::sin(a);
            const float rib_len = (ri == 0 || ri == 10) ? r_outer : (r_outer * 0.96f);
            const float rib_r = ((ri == 0 || ri == 10) ? 0.0036f : 0.0020f) * thick_scale;
            m.add_tapered_limb(pivot, pivot + dir * rib_len, rib_r, rib_r * 0.72f, 5, kGold, true);
        }
        const Vec3 t_top = pivot + Vec3{0.0f, -0.014f * thick_scale, 0.0f};
        m.add_tapered_limb(pivot, t_top, 0.0022f * thick_scale, 0.0022f * thick_scale, 5, kGold, true);
        for (std::size_t i = sf_acc; i < m.vertices.size(); ++i) m.vertices[i].uv = {6.00f, 0.90f};
        const std::size_t sf_tas = m.vertices.size();
        m.add_tapered_limb(t_top, t_top + Vec3{0.004f * thick_scale, -0.062f * thick_scale, 0.004f * thick_scale},
                           0.0045f * thick_scale, 0.0095f * thick_scale, 8, kCrimson, true);
        bunny_sdf::tag_accessory_range(m, sf_tas, 0.55f);

        const auto u_fan = build_knot_grid(24, {});
        const auto v_fan = build_knot_grid(10, {0.71f, 0.76f});
        auto fan_pos = [&](float u, float v) noexcept -> Vec3 {
            const float a = lerp_f(-arc_half, arc_half, u);
            const float r = lerp_f(r_inner, r_outer, v);
            const float pleat = 0.0048f * thick_scale * std::sin(u * 10.0f * kPi) * (0.4f + 0.6f * v);
            const Vec3 dir = fan_up * std::cos(a) + fan_rt * std::sin(a);
            return pivot + dir * r + fan_n * pleat;
        };
        auto fan_col = [](float u, float v) noexcept -> Vec4 {
            if (v > 0.76f) return kCrimson;
            if (v > 0.71f) return kGold;
            const float dx = (u - 0.50f) * 2.1f;
            const float dy = (v - 0.36f) * 2.4f;
            if (dx * dx + dy * dy < 0.22f) return kCrimson;
            return kWhiteSilk;
        };
        append_crisp_cloth_patch(
            m, u_fan, v_fan, 0.0020f * thick_scale, fan_pos, fan_col,
            {kChSatin, 0.80f}, {kChSatin, 0.45f},
            true, true, true, true);
    }
}

// =============================================================================
// 6. Grounded Kunoichi Sandals + White Tabi + Crimson Criss-Cross Shin Lacing
// =============================================================================
inline void append_kunoichi_footwear(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp)
{
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);
    const float shoe_yaws[2] = {-0.05f, 0.16f};

    for (int fi = 0; fi < 2; ++fi) {
        const bool is_right = (fi == 1);
        Vec3 ac{}, kc{};
        float arx = 0.0f, arz = 0.0f, krx = 0.0f, krz = 0.0f;
        bunny_sdf::sample_leg_spline(is_right, 1.0f, ac, arx, arz, gp);
        bunny_sdf::sample_leg_spline(is_right, 0.72f, kc, krx, krz, gp);
        const Vec3 base{ac.x, 0.0f, ac.z};
        const float yaw = shoe_yaws[fi];
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        auto tf = [&](Vec3 loc) noexcept -> Vec3 {
            return {base.x + loc.x * cy + loc.z * sy, base.y + loc.y, base.z - loc.x * sy + loc.z * cy};
        };

        const std::size_t s_sole = m.vertices.size();
        m.add_box(tf({0.0f, 0.011f, 0.044f}), {0.036f, 0.011f, 0.090f}, kTabiBlack);
        m.add_tapered_limb(tf({0.0f, 0.001f, -0.026f}), tf({0.0f, 0.068f, -0.014f}), 0.010f, 0.016f, 8, kTabiBlack, true);
        m.add_ellipsoid(tf({0.0f, 0.036f, 0.064f}), {0.032f, 0.024f, 0.064f}, 6, 10, kWhiteSilk, 0.12f, yaw, 0.0f);
        m.add_ellipsoid(tf({0.0f, 0.072f, -0.010f}), {0.029f, 0.028f, 0.030f}, 6, 8, kWhiteSilk, 0.0f, yaw, 0.0f);
        bunny_sdf::tag_accessory_range(m, s_sole, 0.55f);

        const Vec3 ankle_rig{ac.x, rig.map_y(ac.y), ac.z};
        const Vec3 midcalf_rig{kc.x, rig.map_y(kc.y), kc.z};
        const std::size_t s_wrap = m.vertices.size();
        m.add_tapered_limb(ankle_rig, lerp_v3(ankle_rig, midcalf_rig, 0.92f),
                           std::fmax(arx, arz) + 0.0045f, std::fmax(krx, krz) + 0.0045f, 20, kTabiBlack, false);
        m.add_tapered_limb(tf({-0.028f, 0.022f, 0.068f}), tf({0.000f, 0.046f, 0.095f}), 0.0055f, 0.0055f, 6, kCrimson, true);
        m.add_tapered_limb(tf({ 0.028f, 0.022f, 0.068f}), tf({0.000f, 0.046f, 0.095f}), 0.0055f, 0.0055f, 6, kCrimson, true);
        for (int b = 0; b < 4; ++b) {
            const float t0 = 0.08f + 0.24f * static_cast<float>(b);
            const float t1 = t0 + 0.055f;
            const float rb = lerp_f(std::fmax(arx, arz), std::fmax(krx, krz), t0) + 0.0068f;
            m.add_tapered_limb(lerp_v3(ankle_rig, midcalf_rig, t0),
                               lerp_v3(ankle_rig, midcalf_rig, t1),
                               rb, rb + 0.0008f, 18, (b == 3) ? kGold : kCrimson, true);
        }
        for (std::size_t i = s_wrap; i < m.vertices.size(); ++i) {
            const auto& vc = m.vertices[i].color;
            const bool is_g = (vc.x > 0.82f && vc.y > 0.62f && vc.z < 0.48f);
            m.vertices[i].uv = is_g ? Vec2{6.00f, 0.90f} : Vec2{kChSatin, 0.62f};
        }
    }
}

// =============================================================================
// 7. Anime Head + Dark Chestnut High Flowing Kunoichi Ponytail + Floral Kanzashi
// =============================================================================
inline void append_kunoichi_head_and_hair(
    MeshData& m, const bunny_sdf::CharacterGeomParams& gp, const KurenaiCustomParams& kp,
    bunny_head::AnimeFaceVariant face_variant = bunny_head::AnimeFaceVariant::ClassicAnime)
{
    const float hx = bunny_sdf::spine_x_for(1.44f, gp);
    const float hz = bunny_sdf::spine_z_for(1.44f, gp);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};

    bunny_head::BunnyHeadRecipe hr{};
    hr.face_style = BunnyFaceStyle::ProceduralAnime;
    hr.face_variant = face_variant;
    hr.skin_color = kSkin;
    hr.hair_root  = kHairRoot;
    hr.hair_tip   = kHairTip;
    bunny_head::append_sculpted_anime_head(m, head_c, hr);

    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.008f}, {0.109f, 0.107f, 0.111f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.535f, hz - 0.038f}, {0.103f, 0.089f, 0.089f}, 8, 12, kHairTip);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {2.0f, clamp_val((1.68f - m.vertices[i].pos.y) / 0.24f, 0.0f, 1.0f)};
        }
    }

    {
        struct Bang { float x0,y0,z0, x1,y1,z1, x2,y2,z2, x3,y3,z3, wr,wm,wt,th; };
        const Bang bangs[9] = {
            {-0.006f, 1.662f, 0.036f,  0.004f, 1.644f, 0.098f,  0.012f, 1.594f, 0.115f,  0.018f, 1.536f, 0.112f, 0.012f, 0.010f, 0.0014f, 0.0046f},
            {-0.024f, 1.660f, 0.034f, -0.026f, 1.640f, 0.095f, -0.018f, 1.592f, 0.112f, -0.008f, 1.544f, 0.110f, 0.016f, 0.014f, 0.0018f, 0.0052f},
            { 0.022f, 1.660f, 0.034f,  0.034f, 1.642f, 0.095f,  0.042f, 1.596f, 0.111f,  0.044f, 1.552f, 0.108f, 0.016f, 0.014f, 0.0018f, 0.0052f},
            {-0.044f, 1.655f, 0.028f, -0.060f, 1.632f, 0.086f, -0.064f, 1.586f, 0.102f, -0.056f, 1.548f, 0.098f, 0.020f, 0.018f, 0.0024f, 0.0058f},
            { 0.044f, 1.655f, 0.028f,  0.064f, 1.632f, 0.086f,  0.070f, 1.586f, 0.102f,  0.066f, 1.544f, 0.098f, 0.020f, 0.018f, 0.0024f, 0.0058f},
            {-0.066f, 1.642f, 0.018f, -0.090f, 1.612f, 0.072f, -0.096f, 1.556f, 0.088f, -0.086f, 1.498f, 0.085f, 0.022f, 0.019f, 0.0026f, 0.0060f},
            { 0.066f, 1.642f, 0.018f,  0.090f, 1.612f, 0.072f,  0.096f, 1.556f, 0.088f,  0.086f, 1.498f, 0.085f, 0.022f, 0.019f, 0.0026f, 0.0060f},
            {-0.084f, 1.618f, 0.014f, -0.114f, 1.536f, 0.048f, -0.106f, 1.436f, 0.066f, -0.084f, 1.335f, 0.062f, 0.022f, 0.020f, 0.0028f, 0.0064f},
            { 0.084f, 1.618f, 0.014f,  0.114f, 1.536f, 0.048f,  0.106f, 1.436f, 0.066f,  0.084f, 1.335f, 0.062f, 0.022f, 0.020f, 0.0028f, 0.0064f}
        };
        for (const auto& b : bangs) {
            const Vec3 out_h = normalize_safe({b.x2 * 1.4f, 0.22f, 1.0f}, {0.0f, 0.0f, 1.0f});
            const bool brow_trans = (face_variant == bunny_head::AnimeFaceVariant::NextGenAnime) && (std::fabs(b.x2) < 0.080f);
            bunny_head::add_hair_ribbon(m,
                {hx + b.x0, b.y0, hz + b.z0}, {hx + b.x1, b.y1, hz + b.z1},
                {hx + b.x2, b.y2, hz + b.z2}, {hx + b.x3, b.y3, hz + b.z3},
                out_h, b.wr, b.wm, b.wt, b.th, 10, kHairRoot, kHairTip, brow_trans);
        }
    }

    const Vec3 tie_c{hx, 1.644f, hz - 0.102f};
    {
        const std::size_t st = m.vertices.size();
        m.add_ellipsoid(tie_c, {0.045f, 0.036f, 0.030f}, 7, 10, kWhiteSilk);
        m.add_ellipsoid(tie_c + Vec3{-0.036f, -0.004f, -0.018f}, {0.026f, 0.015f, 0.011f}, 6, 8, kCrimson, 0.0f, 0.0f, 0.36f);
        m.add_ellipsoid(tie_c + Vec3{ 0.036f, -0.004f, -0.018f}, {0.026f, 0.015f, 0.011f}, 6, 8, kCrimson, 0.0f, 0.0f, -0.36f);
        const Vec3 fl_c{hx + 0.068f, 1.658f, hz - 0.068f};
        m.add_ellipsoid(fl_c, {0.010f, 0.010f, 0.010f}, 5, 8, kGoldHi);
        for (int p = 0; p < 5; ++p) {
            const float ang = kTwoPi * (static_cast<float>(p) / 5.0f);
            const Vec3 off{std::cos(ang) * 0.016f, std::sin(ang) * 0.016f, -0.003f};
            m.add_ellipsoid(fl_c + off, {0.011f, 0.011f, 0.007f}, 5, 8, (p % 2 == 0) ? kCrimson : kWhiteSilk);
        }
        m.add_tapered_limb(tie_c + Vec3{-0.095f, -0.032f, -0.012f}, tie_c + Vec3{0.105f, 0.044f, -0.012f}, 0.0038f, 0.0026f, 6, kGold, true);
        m.add_ellipsoid(tie_c + Vec3{0.108f, 0.046f, -0.012f}, {0.009f, 0.009f, 0.009f}, 5, 8, kCrimson);
        for (std::size_t i = st; i < m.vertices.size(); ++i) {
            const auto& vc = m.vertices[i].color;
            const bool is_g = (vc.x > 0.82f && vc.y > 0.62f && vc.z < 0.48f);
            m.vertices[i].uv = is_g ? Vec2{6.00f, 0.92f} : Vec2{0.0f, 0.78f};
        }
    }

    {
        const float pl = clamp_val(kp.ponytail_length, 0.20f, 3.50f);
        struct TStrand { Vec3 d1, d2, d3; float wr, wm, wt, th, ox, oz; };
        const TStrand strands[12] = {
            {{-0.018f, 0.022f, -0.105f}, {-0.072f, -0.220f, -0.175f}, {-0.068f, -0.580f, -0.165f}, 0.026f, 0.044f, 0.004f, 0.012f, -0.10f, -1.0f},
            {{ 0.020f, 0.020f, -0.105f}, { 0.062f, -0.225f, -0.175f}, { 0.056f, -0.575f, -0.162f}, 0.026f, 0.044f, 0.004f, 0.012f,  0.15f, -1.0f},
            {{-0.048f, 0.008f, -0.098f}, {-0.128f, -0.245f, -0.162f}, {-0.122f, -0.560f, -0.148f}, 0.024f, 0.038f, 0.004f, 0.010f, -0.45f, -0.88f},
            {{ 0.048f, 0.008f, -0.098f}, { 0.124f, -0.245f, -0.162f}, { 0.118f, -0.555f, -0.148f}, 0.024f, 0.038f, 0.004f, 0.010f,  0.45f, -0.88f},
            {{ 0.000f, 0.042f, -0.112f}, {-0.010f, -0.185f, -0.192f}, {-0.014f, -0.530f, -0.185f}, 0.022f, 0.036f, 0.003f, 0.010f,  0.00f, -1.0f},
            {{-0.030f, 0.038f, -0.110f}, {-0.095f, -0.195f, -0.188f}, {-0.102f, -0.510f, -0.176f}, 0.018f, 0.028f, 0.003f, 0.008f, -0.30f, -0.95f},
            {{ 0.030f, 0.038f, -0.110f}, { 0.092f, -0.195f, -0.188f}, { 0.096f, -0.505f, -0.176f}, 0.018f, 0.028f, 0.003f, 0.008f,  0.30f, -0.95f},
            {{-0.072f, -0.012f,-0.090f}, {-0.165f, -0.265f, -0.148f}, {-0.175f, -0.520f, -0.132f}, 0.016f, 0.024f, 0.002f, 0.007f, -0.70f, -0.70f},
            {{ 0.072f, -0.012f,-0.090f}, { 0.162f, -0.265f, -0.148f}, { 0.168f, -0.515f, -0.132f}, 0.016f, 0.024f, 0.002f, 0.007f,  0.70f, -0.70f},
            {{-0.016f, -0.024f,-0.092f}, {-0.052f, -0.280f, -0.156f}, {-0.048f, -0.595f, -0.155f}, 0.020f, 0.030f, 0.003f, 0.009f, -0.15f, -0.98f},
            {{ 0.016f, -0.024f,-0.092f}, { 0.048f, -0.280f, -0.156f}, { 0.044f, -0.590f, -0.155f}, 0.020f, 0.030f, 0.003f, 0.009f,  0.15f, -0.98f},
            {{ 0.000f, 0.056f, -0.118f}, { 0.012f, -0.145f, -0.205f}, { 0.024f, -0.455f, -0.195f}, 0.014f, 0.022f, 0.002f, 0.006f,  0.08f, -1.0f}
        };
        const Vec3 p0 = tie_c + Vec3{0.0f, 0.004f, -0.008f};
        for (const auto& s : strands) {
            const float spread = clamp_val(lerp_f(0.85f, 1.15f, pl - 0.5f), 0.72f, 1.45f);
            const Vec3 p1 = p0 + Vec3{s.d1.x, s.d1.y, s.d1.z};
            const Vec3 p2 = p0 + Vec3{s.d2.x * spread, s.d2.y * pl, s.d2.z};
            const Vec3 p3 = p0 + Vec3{s.d3.x * spread, s.d3.y * pl, s.d3.z};
            const Vec3 out_h = normalize_safe({s.ox, 0.14f, s.oz}, {0.0f, 0.0f, -1.0f});
            bunny_head::add_hair_ribbon(m, p0, p1, p2, p3, out_h, s.wr, s.wm, s.wt, s.th, 14, kHairRoot, kHairTip);
        }
    }
}

} // namespace detail

// =============================================================================
// Top-Level Builder Registered in CharacterRegistry (`kurenai_kunoichi`)
// =============================================================================
[[nodiscard]] inline MeshData build_kurenai_kunoichi(const CharacterBuildContext& ctx) {
    using namespace detail;
    bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    if (!ctx.geom) {
        // Standalone default Kurenai builds in clean symmetric straight rest pose!
        gp.body.spine_sway_x = 0.0f;
        gp.body.spine_sway_z = 0.0f;
    }
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    KurenaiCustomParams kp{};
    const float legacy_hem = ctx.custom_param("kimono_hem_length", 0.275f);
    kp.front_hem_length   = ctx.custom_param("front_hem_length",   legacy_hem);
    kp.back_hem_length    = ctx.custom_param("back_hem_length",    legacy_hem);
    kp.cloth_thickness    = ctx.custom_param("cloth_thickness",    0.0040f);
    kp.collar_depth       = ctx.custom_param("collar_depth",       0.300f);
    kp.front_bodice_width = ctx.custom_param("front_bodice_width", 0.73f);
    kp.back_bodice_width  = ctx.custom_param("back_bodice_width",  1.00f);
    kp.lapel_width        = ctx.custom_param("lapel_width",        1.00f);
    kp.bodice_trim_width  = ctx.custom_param("bodice_trim_width",  1.00f);
    kp.front_skirt_width  = ctx.custom_param("front_skirt_width",  0.090f);
    kp.back_skirt_width   = ctx.custom_param("back_skirt_width",   0.100f);
    kp.skirt_flare        = ctx.custom_param("skirt_flare",        0.000f);
    kp.obi_height         = ctx.custom_param("obi_height",         0.112f);
    kp.back_bow_scale     = ctx.custom_param("back_bow_scale",     1.05f);
    kp.shorts_top_y       = ctx.custom_param("shorts_top_y",       0.862f);
    kp.shorts_front_arch  = ctx.custom_param("shorts_front_arch",  0.026f);
    kp.shorts_back_cut    = ctx.custom_param("shorts_back_cut",    0.023f);
    kp.ponytail_length    = ctx.custom_param("ponytail_length",    1.00f);
    kp.fan_scale          = ctx.custom_param("fan_scale",          1.00f);

    // 1. Shared SDF base body (strip legacy bunny tray arms -> Kurenai builds her own rigged arms!)
    const MeshData base_body = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    MeshData m = base_body;

    if (m.vertices.size() > bunny_sdf::kParametricArmVertCount) {
        const std::size_t keep = m.vertices.size() - bunny_sdf::kParametricArmVertCount;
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

    // Pure porcelain skin everywhere + Selective Skin Compression passing ACTUAL rendered inner clearances!
    const float k_thick = clamp_val(kp.cloth_thickness, 0.0010f, 0.030f);
    const float obi_base_off = std::fmax(0.0120f, k_thick * 2.1f + 0.0040f);
    const float obi_thick_m  = k_thick + 0.0032f;
    const float obi_inner_clear = std::fmax(0.0015f, obi_base_off - obi_thick_m);
    static constexpr float kArmbandInnerClear = 0.0055f;

    skin_comp::OverlapColliders kurenai_col{};
    kurenai_col.set_band_clearance("obi_waist", obi_inner_clear);
    kurenai_col.set_band_clearance("armbands",  kArmbandInnerClear);

    const std::size_t body_skin_end = m.vertices.size();
    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            v.color = kSkin;
        }
    }
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, body_skin_end, ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &kurenai_col);
    }

    // 2. Real 3D Layered Kimono Outfit (built in canonical Y against canonical SDF!)
    const float obi_h = clamp_val(kp.obi_height, 0.030f, 0.380f);
    const float obi_yc = 1.016f;
    const float obi_y_bot = std::fmax(0.78f, obi_yc - 0.5f * obi_h);
    const float obi_y_top = std::fmin(1.28f, obi_yc + 0.5f * obi_h);

    const float obi_ov = ctx.compression.query_band_overlap(ctx.compression_bands, "obi_waist", obi_inner_clear);
    const float armband_ov = ctx.compression.query_band_overlap(ctx.compression_bands, "armbands", kArmbandInnerClear);

    // Subtle cloth-to-skin contact AO right under obi top/bottom rims (strictly gated on POSITIVE overlap > 0!)
    if (!ctx.compression_bands.empty() && ctx.compression.enabled && obi_ov > 1e-6f) {
        skin_comp::apply_garment_contact_ao(
            m, 0u, body_skin_end,
            [&](Vec3 p) noexcept -> float {
                return std::fmin(std::fabs(p.y - obi_y_top), std::fabs(p.y - obi_y_bot));
            },
            0.015f, 0.11f, false);
    }

    // Disable legacy bunny fishnets on legs cleanly
    for (std::size_t i = 0; i < body_skin_end; ++i) {
        auto& v = m.vertices[i];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f && v.pos.y < 0.985f) {
            v.uv = {1.0f, 0.95f};
        }
    }

    append_kunoichi_undershorts(m, gp, kp);
    append_kimono_bodice_and_collar(m, gp, kp, obi_yc, obi_y_top);
    const float obi_cinch = (obi_ov > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "obi_waist") : 0.0f;
    const ObiAnchors obi_anc = append_obi_and_skirt_panels(m, gp, kp, obi_cinch);
    append_back_obi_bow(m, obi_anc, kp);

    // Apply piecewise-monotonic vertical rig to body + canonical 3D kimono outfit!
    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, m.vertices.size(), rig);
    }

    // 3. Dedicated Rigged Kunoichi Arms, Curved-Spline Kote, Natural Left Hand & Folding Fan
    const std::size_t arms_start = m.vertices.size();
    const float armband_cinch = (armband_ov > 1e-6f) ? ctx.compression.query_band_groove_depth(ctx.compression_bands, "armbands") : 0.0f;
    append_kunoichi_arms_hands_and_fan(m, gp, kp, armband_cinch);
    if (!ctx.compression_bands.empty() && ctx.compression.enabled) {
        (void)skin_comp::apply_skin_compression_to_range(
            m, arms_start, m.vertices.size(), ctx.compression_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &kurenai_col);
    }

    // 4. Grounded Kunoichi Footwear + Shin Wraps (y = 0.0 m!)
    append_kunoichi_footwear(m, gp);

    // 5. Sculpted Anime Head + High Flowing Ponytail + Kanzashi (isotropically rigged to neck seat!)
    const std::size_t head_start = m.vertices.size();
    const auto k_fv = (ctx.face_variant_override == 1)
        ? bunny_head::AnimeFaceVariant::NextGenAnime
        : bunny_head::AnimeFaceVariant::ClassicAnime;
    append_kunoichi_head_and_hair(m, gp, kp, k_fv);
    if (!gp.body.is_default()) {
        const Vec3 head_c_canon{bunny_sdf::spine_x_for(1.44f, gp), 1.545f, bunny_sdf::spine_z_for(1.44f, gp) + 0.008f};
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c_canon, rig);
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }

    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::kurenai
