#pragma once
// =============================================================================
// src/app/characters/comic_con_cosers.hpp — 5 Original Comic-Con Cosers
//   Registered in CharacterRegistry (3 Hilarious Crossdresser "女装大佬" Gags +
//   Cyber-Mecha Ronin + Stylized NPR Starlight Neko Idol!) (v0.1.15.0)
// =============================================================================
// 1. State Invariants:
//    - Every builder matches `BuildCharacterMeshFn` -> flat POD `MeshData`,
//      grounded cleanly at y = 0.0 m, facing +Z, with finite positions and
//      strictly unit-length vertex normals.
//    - `build_coser_neko_idol` routes through `StylizedAnimeNPR` (reusing the
//      verified SDF body + anime face texture + satin cloth UV channels!).
//    - The 4 stylized comedic cosers route through `StandardScene` (crisp cel
//      toon shading, zero runtime shader branching).
// 2. Ownership & Boundaries:
//    - Pure header included by `character_registry.hpp` AFTER
//      `CharacterBuildContext` is defined. Zero SDL/GL/audio dependencies.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gp::app::comic_con_cosers {

namespace detail {

inline void add_frilled_skirt(
    MeshData& m, float y_bot, float y_top, float r_bot, float r_top,
    int segs, Vec4 main_col, Vec4 trim_col, float wave_amp = 0.018f, int waves = 10)
{
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i <= segs; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(segs);
        const float a = u * kTwoPi;
        const float ca = std::cos(a), sa = std::sin(a);
        const float rb = r_bot + wave_amp * std::sin(a * static_cast<float>(waves));
        const Vec3 n = normalize_safe({ca, 0.25f, sa}, {0.0f, 1.0f, 0.0f});
        m.vertices.push_back({{ca * rb, y_bot, sa * rb}, n, main_col, {}});
        m.vertices.push_back({{ca * r_top, y_top, sa * r_top}, n, main_col, {}});
    }
    // Outward-CCW winding so front-facing gl_FrontFacing keeps bright lit normals!
    for (int i = 0; i < segs; ++i) {
        const uint32_t b = base + static_cast<uint32_t>(i * 2);
        m.indices.push_back(b + 0u); m.indices.push_back(b + 3u); m.indices.push_back(b + 2u);
        m.indices.push_back(b + 0u); m.indices.push_back(b + 1u); m.indices.push_back(b + 3u);
    }
    // Crisp hem ruffle trim ring
    m.add_cylinder_y({0.0f, y_bot - 0.015f, 0.0f}, r_bot + 0.012f, r_bot + 0.004f, 0.036f, segs, trim_col, false);
}

inline void add_deadpan_bro_face(MeshData& m, float head_y, float head_r, Vec4 skin, Vec4 brow_col, bool has_stache) {
    const Vec4 eye_w{0.97f, 0.97f, 0.96f, 1.0f};
    const Vec4 pupil{0.10f, 0.11f, 0.14f, 1.0f};
    const Vec4 stubble{0.66f, 0.56f, 0.50f, 1.0f};

    // Slightly square-jawed charismatic male head
    m.add_ellipsoid({0.0f, head_y, 0.0f}, {head_r * 0.96f, head_r * 1.06f, head_r * 0.95f}, 7, 12, skin);
    m.add_box({0.0f, head_y - head_r * 0.42f, 0.02f}, {head_r * 0.72f, head_r * 0.36f, head_r * 0.66f}, stubble);
    // Bold eyebrows + deadpan eyes
    for (float sx : {-1.0f, 1.0f}) {
        m.add_box({sx * 0.044f, head_y + 0.036f, head_r * 0.88f}, {0.026f, 0.009f, 0.014f}, brow_col);
        m.add_box({sx * 0.044f, head_y + 0.012f, head_r * 0.86f}, {0.022f, 0.012f, 0.012f}, eye_w);
        m.add_box({sx * 0.044f, head_y + 0.012f, head_r * 0.92f}, {0.010f, 0.010f, 0.008f}, pupil);
    }
    // Nose bridge
    m.add_box({0.0f, head_y - 0.006f, head_r * 0.94f}, {0.014f, 0.024f, 0.020f}, skin);
    if (has_stache) {
        // Heroic handlebar mustache!
        m.add_box({0.0f, head_y - 0.040f, head_r * 0.96f}, {0.058f, 0.015f, 0.016f}, brow_col);
        m.add_box({-0.068f, head_y - 0.036f, head_r * 0.92f}, {0.018f, 0.012f, 0.014f}, brow_col);
        m.add_box({ 0.068f, head_y - 0.036f, head_r * 0.92f}, {0.018f, 0.012f, 0.014f}, brow_col);
    } else {
        // Deadpan confident smirk
        m.add_box({0.0f, head_y - 0.046f, head_r * 0.90f}, {0.030f, 0.006f, 0.008f}, {0.42f, 0.24f, 0.22f, 1.0f});
    }
}

} // namespace detail

// =============================================================================
// 1. Maid-Cafe Crossdresser — Big Bro "Sakura" (女仆咖啡店女装大佬·小樱哥)
// =============================================================================
[[nodiscard]] inline MeshData build_coser_maid_crossdresser(const CharacterBuildContext& ctx) {
    MeshData m{};
    const Vec4 skin{0.93f, 0.78f, 0.67f, 1.0f};
    const Vec4 maid_bk{0.12f, 0.13f, 0.17f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 0.99f, 1.0f};
    const Vec4 wig_pink{1.00f, 0.56f, 0.78f, 1.0f};
    const Vec4 wig_tip{0.96f, 0.36f, 0.64f, 1.0f};
    const Vec4 bow_red{0.92f, 0.22f, 0.38f, 1.0f};
    const Vec4 brow_dk{0.18f, 0.14f, 0.14f, 1.0f};

    // Shoes & muscular calves in white knee-high maid socks
    for (float sx : {-1.0f, 1.0f}) {
        m.add_box({sx * 0.11f, 0.045f, 0.03f}, {0.065f, 0.045f, 0.13f}, maid_bk);
        m.add_cylinder_y({sx * 0.11f, 0.09f, 0.0f}, 0.056f, 0.064f, 0.44f, 10, white);
        m.add_cylinder_y({sx * 0.11f, 0.53f, 0.0f}, 0.066f, 0.072f, 0.20f, 10, skin);
    }

    // Frilly black Victorian maid skirt + crisp white lace hem + layered white apron cleanly clear of skirt flare!
    detail::add_frilled_skirt(m, 0.54f, 1.02f, 0.34f, 0.16f, 22, maid_bk, white, 0.020f, 12);
    m.add_box({0.0f, 0.89f, 0.225f}, {0.14f, 0.12f, 0.035f}, white); // Upper apron panel
    m.add_box({0.0f, 0.72f, 0.285f}, {0.16f, 0.11f, 0.035f}, white); // Lower flared apron panel (zero skirt clip!)
    m.add_box({0.0f, 1.02f, 0.00f}, {0.20f, 0.045f, 0.18f}, white); // Apron waist sash
    m.add_box({-0.08f, 1.00f, -0.20f}, {0.09f, 0.07f, 0.05f}, white); // Back apron bow L
    m.add_box({ 0.08f, 1.00f, -0.20f}, {0.09f, 0.07f, 0.05f}, white); // Back apron bow R

    // Broad muscular male torso & shoulders bursting gracefully out of the maid bodice!
    m.add_box({0.0f, 1.25f, 0.0f}, {0.24f, 0.23f, 0.14f}, maid_bk);
    m.add_box({0.0f, 1.24f, 0.142f}, {0.14f, 0.20f, 0.02f}, white); // Frilly apron bib
    m.add_box({0.0f, 1.44f, 0.14f}, {0.07f, 0.04f, 0.03f}, bow_red); // Neck ribbon bow

    // Puffed white maid sleeves + muscular forearms (right arm holding glowing Moe Energy tray!)
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.30f, 1.41f, 0.0f}, {0.095f, 0.085f, 0.090f}, 6, 10, white);
    }
    // Left arm resting confidently on hip
    m.add_tapered_limb({-0.31f, 1.38f, 0.0f}, {-0.37f, 1.15f, 0.04f}, 0.058f, 0.048f, 8, skin);
    m.add_tapered_limb({-0.37f, 1.15f, 0.04f}, {-0.23f, 1.02f, 0.09f}, 0.046f, 0.038f, 8, skin);
    // Right arm holding silver serving tray out front
    m.add_tapered_limb({0.31f, 1.38f, 0.0f}, {0.33f, 1.14f, 0.12f}, 0.058f, 0.048f, 8, skin);
    m.add_tapered_limb({0.33f, 1.14f, 0.12f}, {0.26f, 1.15f, 0.32f}, 0.046f, 0.038f, 8, skin);
    m.add_cylinder_y({0.26f, 1.17f, 0.35f}, 0.17f, 0.17f, 0.022f, 14, {0.82f, 0.85f, 0.90f, 1.0f});
    if (ctx.holding_drink) {
        m.add_cylinder_y({0.26f, 1.19f, 0.35f}, 0.048f, 0.056f, 0.16f, 10, {1.00f, 0.42f, 0.74f, 1.0f});
        m.add_cylinder_y({0.26f, 1.35f, 0.35f}, 0.010f, 0.010f, 0.07f, 6, white);
    }

    // Neck + Deadpan square-jawed bro head + Bright Pink Twin-Tails Wig + Frilly Maid Headband!
    m.add_cylinder_y({0.0f, 1.46f, 0.0f}, 0.058f, 0.054f, 0.11f, 8, skin);
    detail::add_deadpan_bro_face(m, 1.66f, 0.125f, skin, brow_dk, false);
    // Glossy pink wig cap & bangs
    m.add_ellipsoid({0.0f, 1.72f, -0.015f}, {0.145f, 0.115f, 0.142f}, 7, 12, wig_pink);
    m.add_box({0.0f, 1.73f, 0.11f}, {0.11f, 0.032f, 0.030f}, wig_pink);
    // Frilly white maid headband crown
    m.add_box({0.0f, 1.84f, 0.02f}, {0.14f, 0.042f, 0.025f}, white);
    m.add_box({0.0f, 1.85f, 0.035f}, {0.06f, 0.022f, 0.018f}, bow_red);
    // Twin bouncy pink twin-tails!
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.16f, 1.72f, -0.04f}, {0.032f, 0.032f, 0.032f}, 5, 8, bow_red);
        m.add_tapered_limb({sx * 0.17f, 1.71f, -0.04f}, {sx * 0.25f, 1.44f, -0.08f}, 0.052f, 0.038f, 8, wig_pink);
        m.add_tapered_limb({sx * 0.25f, 1.44f, -0.08f}, {sx * 0.28f, 1.18f, -0.06f}, 0.038f, 0.014f, 8, wig_tip);
    }
    return m;
}

// =============================================================================
// 2. Magical-Girl Crossdresser — Uncle "Starlight" (魔法少女女装大佬·星光叔)
// =============================================================================
[[nodiscard]] inline MeshData build_coser_magical_uncle(const CharacterBuildContext&) {
    MeshData m{};
    const Vec4 skin{0.92f, 0.76f, 0.64f, 1.0f};
    const Vec4 mg_pink{1.00f, 0.46f, 0.74f, 1.0f};
    const Vec4 mg_lt{1.00f, 0.78f, 0.90f, 1.0f};
    const Vec4 gold{0.98f, 0.82f, 0.22f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 0.99f, 1.0f};
    const Vec4 blonde{0.98f, 0.86f, 0.36f, 1.0f};
    const Vec4 brow_dk{0.18f, 0.14f, 0.12f, 1.0f};

    // Pink magical boots & sturdy uncle legs
    for (float sx : {-1.0f, 1.0f}) {
        m.add_cylinder_y({sx * 0.115f, 0.0f, 0.0f}, 0.068f, 0.062f, 0.34f, 10, mg_pink);
        m.add_cylinder_y({sx * 0.115f, 0.32f, 0.0f}, 0.070f, 0.070f, 0.04f, 10, gold);
        m.add_cylinder_y({sx * 0.115f, 0.36f, 0.0f}, 0.064f, 0.074f, 0.36f, 10, skin);
    }

    // Tiered pastel pink & gold magical-girl skirt + dad-bod magical bodice + giant back ribbon bow!
    detail::add_frilled_skirt(m, 0.62f, 0.96f, 0.36f, 0.20f, 22, mg_lt, gold, 0.022f, 10);
    detail::add_frilled_skirt(m, 0.74f, 1.00f, 0.31f, 0.21f, 22, mg_pink, white, 0.020f, 12);
    // Proud dad-bod belly + magical star brooch
    m.add_ellipsoid({0.0f, 1.12f, 0.04f}, {0.23f, 0.20f, 0.19f}, 8, 12, mg_pink);
    m.add_box({0.0f, 1.26f, 0.0f}, {0.24f, 0.16f, 0.14f}, white);
    m.add_ellipsoid({0.0f, 1.32f, 0.155f}, {0.055f, 0.055f, 0.022f}, 6, 8, gold); // Star brooch!
    // Giant dramatic back ribbon bow + trailing streamers
    m.add_box({-0.14f, 1.02f, -0.22f}, {0.15f, 0.11f, 0.05f}, mg_pink);
    m.add_box({ 0.14f, 1.02f, -0.22f}, {0.15f, 0.11f, 0.05f}, mg_pink);
    m.add_box({-0.08f, 0.78f, -0.24f}, {0.06f, 0.22f, 0.03f}, mg_pink);
    m.add_box({ 0.08f, 0.78f, -0.24f}, {0.06f, 0.22f, 0.03f}, mg_pink);

    // Puffed shoulder ruffles + arms (right arm proudly hoisting the giant gold Starlight Wand!)
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.29f, 1.37f, 0.0f}, {0.095f, 0.085f, 0.090f}, 6, 10, mg_lt);
    }
    m.add_tapered_limb({-0.30f, 1.34f, 0.0f}, {-0.38f, 1.10f, 0.04f}, 0.056f, 0.046f, 8, skin);
    m.add_tapered_limb({-0.38f, 1.10f, 0.04f}, {-0.24f, 0.98f, 0.10f}, 0.046f, 0.038f, 8, white); // White glove
    m.add_tapered_limb({0.30f, 1.34f, 0.0f}, {0.40f, 1.48f, 0.12f}, 0.056f, 0.046f, 8, skin);
    m.add_tapered_limb({0.40f, 1.48f, 0.12f}, {0.36f, 1.66f, 0.22f}, 0.046f, 0.038f, 8, white); // Raised gloved hand!
    // Star-tipped Magical Girl Wand!
    m.add_tapered_limb({0.36f, 1.50f, 0.22f}, {0.42f, 1.96f, 0.26f}, 0.018f, 0.018f, 8, mg_pink);
    m.add_ellipsoid({0.43f, 2.02f, 0.27f}, {0.085f, 0.085f, 0.032f}, 6, 10, gold);
    m.add_ellipsoid({0.43f, 2.02f, 0.29f}, {0.040f, 0.040f, 0.025f}, 5, 8, {0.22f, 0.90f, 1.0f, 1.0f});

    // Burly mustachioed Uncle Head + Blonde Twin-Buns Wig!
    m.add_cylinder_y({0.0f, 1.42f, 0.0f}, 0.060f, 0.056f, 0.10f, 8, skin);
    detail::add_deadpan_bro_face(m, 1.62f, 0.126f, skin, brow_dk, true);
    m.add_ellipsoid({0.0f, 1.68f, -0.015f}, {0.146f, 0.112f, 0.142f}, 7, 12, blonde);
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.145f, 1.77f, -0.02f}, {0.070f, 0.070f, 0.070f}, 6, 10, blonde); // Odango buns!
        m.add_box({sx * 0.145f, 1.77f, 0.05f}, {0.045f, 0.026f, 0.018f}, mg_pink);
    }
    return m;
}

// =============================================================================
// 3. Cyber-Mecha Ronin Coser — "Zero-Blade" (赛博机甲浪客·零刃)
// =============================================================================
[[nodiscard]] inline MeshData build_coser_cyber_swordsman(const CharacterBuildContext&) {
    MeshData m{};
    const Vec4 skin{0.95f, 0.84f, 0.76f, 1.0f};
    const Vec4 suit{0.13f, 0.15f, 0.22f, 1.0f};
    const Vec4 armor{0.24f, 0.28f, 0.38f, 1.0f};
    const Vec4 cyan{0.18f, 0.92f, 1.00f, 1.0f};
    const Vec4 crimson{0.94f, 0.20f, 0.36f, 1.0f};
    const Vec4 hair{0.76f, 0.84f, 0.96f, 1.0f};

    // Armored cyber boots & greaves
    for (float sx : {-1.0f, 1.0f}) {
        m.add_box({sx * 0.11f, 0.055f, 0.03f}, {0.068f, 0.055f, 0.14f}, suit);
        m.add_cylinder_y({sx * 0.11f, 0.11f, 0.0f}, 0.062f, 0.072f, 0.42f, 8, armor);
        m.add_box({sx * 0.11f, 0.36f, 0.075f}, {0.035f, 0.16f, 0.018f}, cyan); // Glowing shin stripe
        m.add_cylinder_y({sx * 0.11f, 0.53f, 0.0f}, 0.070f, 0.076f, 0.38f, 8, suit);
    }

    // Tactical chest armor + asymmetric crimson/dark cyber haori coat + glowing scarf!
    m.add_box({0.0f, 1.15f, 0.0f}, {0.22f, 0.26f, 0.13f}, suit);
    m.add_box({0.0f, 1.24f, 0.132f}, {0.18f, 0.14f, 0.03f}, armor);
    m.add_box({0.0f, 1.24f, 0.165f}, {0.08f, 0.04f, 0.015f}, cyan); // Chest core glow
    m.add_box({0.0f, 0.86f, -0.14f}, {0.26f, 0.34f, 0.04f}, crimson); // Flowing haori coat tail
    m.add_box({0.0f, 1.44f, 0.02f}, {0.18f, 0.055f, 0.16f}, crimson); // High tech scarf collar

    // Asymmetric Mecha Shoulder Pauldron (Left) + Arms + Glowing Foam Katana w/ Yellow Prop-Check Tag!
    m.add_box({-0.31f, 1.40f, 0.0f}, {0.13f, 0.11f, 0.14f}, armor);
    m.add_box({-0.36f, 1.44f, 0.0f}, {0.04f, 0.09f, 0.15f}, cyan);
    m.add_tapered_limb({-0.28f, 1.36f, 0.0f}, {-0.30f, 1.06f, 0.08f}, 0.052f, 0.044f, 8, suit);
    m.add_tapered_limb({-0.30f, 1.06f, 0.08f}, {-0.18f, 0.96f, 0.22f}, 0.044f, 0.036f, 8, armor);
    m.add_tapered_limb({ 0.26f, 1.36f, 0.0f}, { 0.30f, 1.08f, 0.06f}, 0.052f, 0.044f, 8, suit);
    m.add_tapered_limb({ 0.30f, 1.08f, 0.06f}, { 0.20f, 0.96f, 0.18f}, 0.044f, 0.036f, 8, armor);
    // Glowing Cyan Cyber-Katana held across front hip + yellow "PROP CHECKED" ribbon tag!
    m.add_tapered_limb({-0.22f, 0.94f, 0.22f}, {0.16f, 1.02f, 0.24f}, 0.022f, 0.022f, 6, suit); // Hilt
    m.add_tapered_limb({-0.22f, 0.94f, 0.22f}, {-0.88f, 0.72f, 0.16f}, 0.026f, 0.012f, 6, cyan); // Glowing blade!
    m.add_box({-0.18f, 0.88f, 0.25f}, {0.03f, 0.07f, 0.01f}, {0.98f, 0.82f, 0.14f, 1.0f}); // Yellow inspection tag!

    // Stylized anime head + glowing cyan Cyber-Visor + spiky silver-blue hair!
    m.add_cylinder_y({0.0f, 1.46f, 0.0f}, 0.050f, 0.048f, 0.10f, 8, skin);
    m.add_ellipsoid({0.0f, 1.64f, 0.0f}, {0.112f, 0.125f, 0.114f}, 7, 12, skin);
    m.add_box({0.0f, 1.66f, 0.105f}, {0.105f, 0.032f, 0.028f}, cyan); // Glowing visor!
    m.add_ellipsoid({0.0f, 1.71f, -0.02f}, {0.132f, 0.105f, 0.134f}, 7, 12, hair);
    // Spiky anime hair tufts
    for (int s = -2; s <= 2; ++s) {
        const float fx = static_cast<float>(s) * 0.055f;
        m.add_tapered_limb({fx, 1.76f, -0.02f}, {fx * 1.45f, 1.88f - std::fabs(fx) * 0.4f, -0.10f},
                           0.034f, 0.008f, 5, hair);
    }
    return m;
}

// =============================================================================
// 4. Seifuku Crossdresser — "Senpai Kev" (JK水手服女装大佬·阿凯, 1.88m tall!)
// =============================================================================
[[nodiscard]] inline MeshData build_coser_sailor_bro(const CharacterBuildContext&) {
    MeshData m{};
    const Vec4 skin{0.93f, 0.78f, 0.68f, 1.0f};
    const Vec4 navy{0.10f, 0.16f, 0.34f, 1.0f};
    const Vec4 white{0.97f, 0.98f, 0.99f, 1.0f};
    const Vec4 red{0.88f, 0.18f, 0.26f, 1.0f};
    const Vec4 gold{0.96f, 0.80f, 0.24f, 1.0f};
    const Vec4 wig_lav{0.76f, 0.58f, 0.96f, 1.0f};
    const Vec4 brow_dk{0.16f, 0.14f, 0.14f, 1.0f};

    // Towering 1.88m gym-bro legs in brown loafers & navy knee-high JK socks!
    for (float sx : {-1.0f, 1.0f}) {
        m.add_box({sx * 0.12f, 0.048f, 0.03f}, {0.068f, 0.048f, 0.14f}, {0.36f, 0.22f, 0.14f, 1.0f});
        m.add_cylinder_y({sx * 0.12f, 0.095f, 0.0f}, 0.058f, 0.068f, 0.48f, 10, navy);
        m.add_cylinder_y({sx * 0.12f, 0.575f, 0.0f}, 0.070f, 0.076f, 0.26f, 10, skin);
    }

    // Crisp pleated navy JK skirt + broad-shouldered white sailor blouse + navy sailor collar w/ gold stripe!
    detail::add_frilled_skirt(m, 0.68f, 1.08f, 0.30f, 0.19f, 24, navy, navy, 0.015f, 16);
    m.add_box({0.0f, 1.32f, 0.0f}, {0.26f, 0.24f, 0.15f}, white);
    // Iconic square navy sailor back-collar flap + front V-collar + big crimson scarf ribbon!
    m.add_box({0.0f, 1.44f, -0.155f}, {0.24f, 0.13f, 0.025f}, navy);
    m.add_box({0.0f, 1.34f, -0.170f}, {0.22f, 0.018f, 0.012f}, gold);
    m.add_box({0.0f, 1.44f,  0.155f}, {0.16f, 0.09f, 0.020f}, navy);
    m.add_box({0.0f, 1.34f,  0.165f}, {0.06f, 0.10f, 0.025f}, red); // Crimson JK scarf tie!

    // Muscular arms + Giant Oversized Anime Merch Haul Bag hanging from right hand!
    m.add_tapered_limb({-0.31f, 1.48f, 0.0f}, {-0.34f, 1.18f, 0.02f}, 0.062f, 0.050f, 8, skin);
    m.add_tapered_limb({-0.34f, 1.18f, 0.02f}, {-0.30f, 0.92f, 0.05f}, 0.048f, 0.040f, 8, skin);
    m.add_tapered_limb({ 0.31f, 1.48f, 0.0f}, { 0.35f, 1.18f, 0.04f}, 0.062f, 0.050f, 8, skin);
    m.add_tapered_limb({ 0.35f, 1.18f, 0.04f}, { 0.36f, 0.92f, 0.06f}, 0.048f, 0.040f, 8, skin);
    // Giant colorful merch bag ("痛袋") + rolled poster sticking out!
    m.add_box({0.42f, 0.54f, 0.06f}, {0.11f, 0.30f, 0.25f}, {0.22f, 0.80f, 0.98f, 1.0f});
    m.add_box({0.42f, 0.56f, 0.06f}, {0.118f, 0.18f, 0.16f}, {1.00f, 0.44f, 0.72f, 1.0f});
    m.add_cylinder_y({0.42f, 0.78f, -0.06f}, 0.042f, 0.042f, 0.42f, 8, {0.98f, 0.96f, 0.88f, 1.0f});

    // Deadpan bro face + Pastel Lavender Bob Wig!
    m.add_cylinder_y({0.0f, 1.54f, 0.0f}, 0.062f, 0.058f, 0.10f, 8, skin);
    detail::add_deadpan_bro_face(m, 1.74f, 0.128f, skin, brow_dk, false);
    m.add_ellipsoid({0.0f, 1.80f, -0.015f}, {0.150f, 0.118f, 0.146f}, 7, 12, wig_lav);
    m.add_box({-0.13f, 1.66f, 0.01f}, {0.035f, 0.14f, 0.11f}, wig_lav);
    m.add_box({ 0.13f, 1.66f, 0.01f}, {0.035f, 0.14f, 0.11f}, wig_lav);
    m.add_box({ 0.00f, 1.68f, -0.12f}, {0.14f, 0.15f, 0.04f}, wig_lav);
    return m;
}

// =============================================================================
// 5. Starlight Neko Idol Coser — "Mimi" (星光猫耳偶像·咪咪 — StylizedAnimeNPR!)
//    Pure-skin SDF body + dedicated 3D strapless tube-top (1.11/1.15/1.21) +
//    body-fitted elliptical pleated stage skirt + sculpted 3D waist ribbon bow!
// =============================================================================
namespace mimi_detail {

inline constexpr Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
inline constexpr Vec4 kIdolPink{0.98f, 0.34f, 0.66f, 1.0f};
inline constexpr Vec4 kIdolCyan{0.22f, 0.86f, 0.98f, 1.0f};
inline constexpr Vec4 kIdolWhite{0.98f, 0.98f, 1.00f, 1.0f};
inline constexpr Vec4 kGold{0.98f, 0.82f, 0.24f, 1.0f};
inline constexpr Vec4 kHairRoot{1.00f, 0.74f, 0.86f, 1.0f};
inline constexpr Vec4 kHairTip{0.84f, 0.44f, 0.72f, 1.0f};

inline constexpr float kChSatin = 3.95f;

[[nodiscard]] inline Vec4 darken_cloth(Vec4 c, float k) noexcept {
    return {c.x * k, c.y * k, c.z * k, c.w};
}

// Sample outermost radial distance from the contrapposto spine (spine_x(y), y, spine_z(y))
// to the shared torso/bust/glute SDF along horizontal direction (sin(theta), 0, cos(theta)).
[[nodiscard]] inline float sample_torso_radius_out(
    float theta, float y, const bunny_sdf::CharacterGeomParams& gp) noexcept
{
    const Vec3 c{bunny_sdf::spine_x(y), y, bunny_sdf::spine_z(y)};
    const Vec3 dir{std::sin(theta), 0.0f, std::cos(theta)};
    float r_lo = 0.015f;
    float r_hi = 0.28f;
    bool hit = false;
    for (float r = 0.28f; r >= 0.015f; r -= 0.0025f) {
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * r, gp) <= 0.0f) {
            r_lo = r;
            r_hi = std::fmin(0.28f, r + 0.0025f);
            hit = true;
            break;
        }
    }
    if (!hit) return 0.06f;
    for (int it = 0; it < 10; ++it) {
        const float rm = 0.5f * (r_lo + r_hi);
        if (bunny_sdf::evaluate_torso_shell_sdf(c + dir * rm, gp) <= 0.0f) r_lo = rm;
        else r_hi = rm;
    }
    return 0.5f * (r_lo + r_hi);
}

// Elastic fabric tension bridging across horizontal concavities (front bust cleavage &
// back spine groove) using exact polar chord intersection:
//   r_chord = (r_a * r_b * sin(d1 + d2)) / (r_a * sin(d1) + r_b * sin(d2))
// Guarantees output r[i] >= input r_raw[i] everywhere.
inline void bridge_concave_ring(
    const std::vector<float>& r_raw,
    std::vector<float>& r_out,
    int n_seg,
    float tau_front,
    float tau_back,
    int max_span)
{
    r_out = r_raw;
    const float dth = kTwoPi / static_cast<float>(n_seg);
    std::vector<float> r_hull = r_raw;

    for (int i = 0; i < n_seg; ++i) {
        float best = r_raw[static_cast<std::size_t>(i)];
        for (int k1 = 1; k1 <= max_span; ++k1) {
            const float a1 = static_cast<float>(k1) * dth;
            const float s1 = std::sin(a1);
            const int i1 = (i - k1 + n_seg * 4) % n_seg;
            const float r1 = r_raw[static_cast<std::size_t>(i1)];
            for (int k2 = 1; k2 <= max_span; ++k2) {
                const float a12 = static_cast<float>(k1 + k2) * dth;
                if (a12 >= 1.15f) break; // Stay well within convex chord span (< 66 deg)
                const float s2 = std::sin(static_cast<float>(k2) * dth);
                const int i2 = (i + k2) % n_seg;
                const float r2 = r_raw[static_cast<std::size_t>(i2)];
                const float denom = r1 * s1 + r2 * s2;
                if (denom > 1e-6f) {
                    const float rc = (r1 * r2 * std::sin(a12)) / denom;
                    if (rc > best) best = rc;
                }
            }
        }
        r_hull[static_cast<std::size_t>(i)] = best;
    }

    for (int i = 0; i < n_seg; ++i) {
        const float th = static_cast<float>(i) * dth;
        const float front_w = bunny_sdf::smoothstep_f(-0.25f, 0.25f, std::cos(th));
        const float tau = lerp_f(tau_back, tau_front, front_w);
        r_out[static_cast<std::size_t>(i)] = lerp_f(
            r_raw[static_cast<std::size_t>(i)],
            r_hull[static_cast<std::size_t>(i)],
            tau);
    }

    // 2 light periodic smoothing passes strictly above r_raw so tension transitions stay silky
    std::vector<float> tmp(static_cast<std::size_t>(n_seg));
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < n_seg; ++i) {
            const int ip = (i + n_seg - 1) % n_seg;
            const int in = (i + 1) % n_seg;
            const float avg = 0.25f * r_out[static_cast<std::size_t>(ip)]
                            + 0.50f * r_out[static_cast<std::size_t>(i)]
                            + 0.25f * r_out[static_cast<std::size_t>(in)];
            tmp[static_cast<std::size_t>(i)] = std::fmax(avg, r_raw[static_cast<std::size_t>(i)]);
        }
        r_out.swap(tmp);
    }
}

// Closed smooth 3D piping cord swept along a closed loop of points & outward normals.
// Strictly outward-CCW winding around the loop tangent.
inline void append_closed_piping_cord(
    MeshData& m,
    const std::vector<Vec3>& pts,
    const std::vector<Vec3>& out_nrms,
    float radius,
    Vec4 col,
    Vec2 uv,
    int radial_segs = 8)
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
            const uint32_t b = a + stride;
            const uint32_t c = a + 1u;
            const uint32_t d = b + 1u;
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
        }
    }
}

// Double-sided thick parametric ribbon patch with exact finite-difference outward normals
// (oriented along cross(du, dv)) and closed 4-edge thickness walls.
template <typename PosFn, typename ColFn>
inline void append_thick_ribbon_patch(
    MeshData& m,
    int nu,
    int nv,
    float thick,
    PosFn&& pos_fn,
    ColFn&& col_fn,
    Vec2 uv_out,
    Vec2 uv_in,
    bool close_u0 = true,
    bool close_u1 = true,
    bool close_v0 = true,
    bool close_v1 = true)
{
    const int su = nu + 1;
    const int sv = nv + 1;
    const std::size_t total = static_cast<std::size_t>(su) * static_cast<std::size_t>(sv);
    std::vector<Vec3> P(total);
    std::vector<Vec3> N(total);
    std::vector<Vec4> C(total);

    auto at = [su](int iu, int iv) noexcept -> std::size_t {
        return static_cast<std::size_t>(iv) * static_cast<std::size_t>(su) + static_cast<std::size_t>(iu);
    };

    const float eps = 1e-3f;
    for (int iv = 0; iv < sv; ++iv) {
        const float v = static_cast<float>(iv) / static_cast<float>(nv);
        for (int iu = 0; iu < su; ++iu) {
            const float u = static_cast<float>(iu) / static_cast<float>(nu);
            const Vec3 p = pos_fn(u, v);
            const Vec3 du = pos_fn(std::fmin(1.0f, u + eps), v) - pos_fn(std::fmax(0.0f, u - eps), v);
            const Vec3 dv = pos_fn(u, std::fmin(1.0f, v + eps)) - pos_fn(u, std::fmax(0.0f, v - eps));
            const Vec3 n = normalize_safe(cross(du, dv), {0.0f, 0.0f, 1.0f});
            const std::size_t idx = at(iu, iv);
            P[idx] = p;
            N[idx] = n;
            C[idx] = col_fn(u, v);
        }
    }

    const uint32_t out_base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t idx = 0; idx < total; ++idx) {
        m.vertices.push_back({P[idx], N[idx], C[idx], uv_out});
    }
    const uint32_t in_base = static_cast<uint32_t>(m.vertices.size());
    for (std::size_t idx = 0; idx < total; ++idx) {
        m.vertices.push_back({P[idx] - N[idx] * thick, N[idx] * -1.0f, darken_cloth(C[idx], 0.84f), uv_in});
    }

    for (int iv = 0; iv < nv; ++iv) {
        for (int iu = 0; iu < nu; ++iu) {
            const uint32_t a = out_base + static_cast<uint32_t>(at(iu, iv));
            const uint32_t b = out_base + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t c = out_base + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t d = out_base + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
            m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);

            const uint32_t ia = in_base + static_cast<uint32_t>(at(iu, iv));
            const uint32_t ib = in_base + static_cast<uint32_t>(at(iu + 1, iv));
            const uint32_t ic = in_base + static_cast<uint32_t>(at(iu, iv + 1));
            const uint32_t id = in_base + static_cast<uint32_t>(at(iu + 1, iv + 1));
            m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib);
            m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
        }
    }

    auto emit_rim = [&](std::size_t ia, std::size_t ib, bool flip_w) {
        const Vec3 pa = P[ia], pb = P[ib];
        const Vec3 pai = pa - N[ia] * thick;
        const Vec3 pbi = pb - N[ib] * thick;
        const Vec3 e1 = flip_w ? (pai - pa) : (pb - pa);
        const Vec3 e2 = flip_w ? (pb - pa) : (pai - pa);
        const Vec3 rn = normalize_safe(cross(e1, e2), N[ia]);
        const Vec4 rc = darken_cloth(C[ia], 0.94f);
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
        for (int iu = 0; iu < nu; ++iu) emit_rim(at(iu, 0), at(iu + 1, 0), true);
    }
    if (close_v1) {
        for (int iu = 0; iu < nu; ++iu) emit_rim(at(iu, nv), at(iu + 1, nv), false);
    }
    if (close_u0) {
        for (int iv = 0; iv < nv; ++iv) emit_rim(at(0, iv), at(0, iv + 1), false);
    }
    if (close_u1) {
        for (int iv = 0; iv < nv; ++iv) emit_rim(at(nu, iv), at(nu, iv + 1), true);
    }
}

struct MimiCustomParams {
    float tube_bot_y{1.110f};
    float tube_seam_y{1.150f};
    float tube_top_y{1.210f};
    float cloth_thickness{0.0038f};
    float skirt_length{0.236f};
    float skirt_flare{0.152f};
    float bow_scale{1.00f};
    float cat_ear_scale{1.00f};
};

// =============================================================================
// 5a. Dedicated 3D Strapless Tube-Top / Bodice (y = 1.11 / 1.15 / 1.21 default)
//     - Lower band [bot..seam]: crisp kIdolWhite satin
//     - Upper band [seam..top]: crisp kIdolPink satin (separate duplicated seam ring -> 0 bleed!)
//     - Real outer+inner cloth thickness with rolled beveled top & bottom hems
//     - Natural strapless fabric tension bridging across front cleavage & under-bust
//     - Guaranteed 3D SDF clearance -> ZERO skin poke-through!
//     - Fine satin-gold seam piping right at y = seam
// =============================================================================
inline void append_mimi_strapless_tube_top(
    MeshData& m,
    const bunny_sdf::CharacterGeomParams& gp,
    const MimiCustomParams& mp = {},
    float top_rim_overlap = 0.0f,
    float bot_rim_overlap = 0.0f)
{
    static constexpr int kSegs = 96;
    static constexpr int kRings = 11; // Index 0 = bot, Index 4 = seam, Index 10 = top
    static constexpr int kSeamIdx = 4;
    static constexpr float kHemRollH = 0.0014f;

    const float y_bot  = clamp_val(mp.tube_bot_y, 0.960f, 1.220f);
    const float y_top  = clamp_val(mp.tube_top_y, y_bot + 0.030f, 1.360f);
    const float y_seam = clamp_val(mp.tube_seam_y, y_bot + 0.010f, y_top - 0.010f);

    std::array<float, kRings> y_outer{};
    for (int j = 0; j <= kSeamIdx; ++j) {
        const float t = static_cast<float>(j) / static_cast<float>(kSeamIdx);
        y_outer[j] = lerp_f(y_bot, y_seam, t);
    }
    for (int j = kSeamIdx; j < kRings; ++j) {
        const float t = static_cast<float>(j - kSeamIdx) / static_cast<float>(kRings - 1 - kSeamIdx);
        y_outer[j] = lerp_f(y_seam, y_top, t);
    }
    y_outer[0] = y_bot + kHemRollH;
    y_outer[kRings - 1] = y_top - kHemRollH;

    const float cloth_thick = clamp_val(mp.cloth_thickness, 0.0015f, 0.0085f);
    const float base_offset = std::fmax(0.0054f, cloth_thick + 0.0016f);

    const float dth = kTwoPi / static_cast<float>(kSegs);
    std::array<std::vector<float>, kRings> r_skin{};
    std::array<std::vector<float>, kRings> r_cloth{};

    // 1. Sample exact outermost torso/bust SDF contours + apply horizontal cleavage & back bridging
    for (int j = 0; j < kRings; ++j) {
        r_skin[j].resize(static_cast<std::size_t>(kSegs));
        for (int i = 0; i < kSegs; ++i) {
            r_skin[j][static_cast<std::size_t>(i)] =
                sample_torso_radius_out(static_cast<float>(i) * dth, y_outer[j], gp);
        }
        bridge_concave_ring(r_skin[j], r_cloth[j], kSegs, 0.80f, 0.88f, 14);
    }

    // 2. Vertical fabric tension bridging (smoothly spans under-bust crease so cloth doesn't
    //    suck inward into the lower breast fold like vacuum-sealed body paint)
    for (int i = 0; i < kSegs; ++i) {
        const float th = static_cast<float>(i) * dth;
        const float front_w = bunny_sdf::smoothstep_f(-0.10f, 0.40f, std::cos(th));
        const float tau_v = lerp_f(0.35f, 0.68f, front_w);
        std::array<float, kRings> col_in{};
        for (int j = 0; j < kRings; ++j) col_in[j] = r_cloth[j][static_cast<std::size_t>(i)];
        for (int j = 1; j < kRings - 1; ++j) {
            float best = col_in[j];
            for (int a = 0; a < j; ++a) {
                for (int b = j + 1; b < kRings; ++b) {
                    const float t = (y_outer[j] - y_outer[a]) / std::fmax(y_outer[b] - y_outer[a], 1e-5f);
                    const float r_ch = lerp_f(col_in[a], col_in[b], t);
                    if (r_ch > best) best = r_ch;
                }
            }
            r_cloth[j][static_cast<std::size_t>(i)] = lerp_f(col_in[j], best, tau_v);
        }
    }

    // 3. Add garment stand-off + enforce strict true 3D SDF clearance everywhere
    auto enforce_sdf_clearance = [&](float min_clear) {
        for (int j = 0; j < kRings; ++j) {
            const float y = y_outer[j];
            const float sx = bunny_sdf::spine_x(y);
            const float sz = bunny_sdf::spine_z(y);
            for (int i = 0; i < kSegs; ++i) {
                const float th = static_cast<float>(i) * dth;
                const float st = std::sin(th), ct = std::cos(th);
                float r = r_cloth[j][static_cast<std::size_t>(i)];
                for (int it = 0; it < 5; ++it) {
                    const Vec3 p{sx + st * r, y, sz + ct * r};
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(p, gp);
                    if (d >= min_clear) break;
                    r += (min_clear + 0.0003f - d) * 1.15f;
                }
                r_cloth[j][static_cast<std::size_t>(i)] = r;
            }
        }
    };

    for (int j = 0; j < kRings; ++j) {
        for (int i = 0; i < kSegs; ++i) {
            r_cloth[j][static_cast<std::size_t>(i)] += base_offset;
        }
    }
    enforce_sdf_clearance(base_offset);

    // 1 light 2D smoothing pass on the tensioned surface + final clearance clamp for glassy normals
    {
        auto prev = r_cloth;
        for (int j = 0; j < kRings; ++j) {
            const int jm = std::max(0, j - 1);
            const int jp = std::min(kRings - 1, j + 1);
            for (int i = 0; i < kSegs; ++i) {
                const int im = (i + kSegs - 1) % kSegs;
                const int ip = (i + 1) % kSegs;
                const float hor = 0.25f * prev[j][static_cast<std::size_t>(im)]
                                + 0.50f * prev[j][static_cast<std::size_t>(i)]
                                + 0.25f * prev[j][static_cast<std::size_t>(ip)];
                const float ver = (j == 0 || j == kRings - 1)
                                ? hor
                                : (0.20f * prev[jm][static_cast<std::size_t>(i)]
                                 + 0.60f * hor
                                 + 0.20f * prev[jp][static_cast<std::size_t>(i)]);
                r_cloth[j][static_cast<std::size_t>(i)] = ver;
            }
        }
        enforce_sdf_clearance(base_offset - 0.0003f);
    }

    // 4. Precompute outer & inner grid positions and smooth analytical finite-difference normals
    std::array<std::vector<Vec3>, kRings> P_out{};
    std::array<std::vector<Vec3>, kRings> N_out{};
    std::array<std::vector<Vec3>, kRings> P_in{};
    std::array<std::vector<Vec3>, kRings> N_in{};

    for (int j = 0; j < kRings; ++j) {
        const float y = y_outer[j];
        const float sx = bunny_sdf::spine_x(y);
        const float sz = bunny_sdf::spine_z(y);
        // For AboveOnly/BelowOnly rim compression, covered interior rings stay flush over
        // uncompressed skin while ONLY the exact top/bottom rim rings cinch into the rim pinch!
        float rim_inward = 0.0f;
        if (j == kRings - 1 && top_rim_overlap > 1e-6f) rim_inward = top_rim_overlap;
        else if (j == 0     && bot_rim_overlap > 1e-6f) rim_inward = bot_rim_overlap;
        P_out[j].resize(static_cast<std::size_t>(kSegs));
        P_in[j].resize(static_cast<std::size_t>(kSegs));
        N_out[j].resize(static_cast<std::size_t>(kSegs));
        N_in[j].resize(static_cast<std::size_t>(kSegs));
        for (int i = 0; i < kSegs; ++i) {
            const float th = static_cast<float>(i) * dth;
            const float st = std::sin(th), ct = std::cos(th);
            const float ro = r_cloth[j][static_cast<std::size_t>(i)] - rim_inward * 0.45f;
            const float ri = (rim_inward > 1e-6f)
                ? (r_cloth[j][static_cast<std::size_t>(i)] - cloth_thick - rim_inward)
                : std::fmax(r_skin[j][static_cast<std::size_t>(i)] + 0.0012f, ro - cloth_thick);
            P_out[j][static_cast<std::size_t>(i)] = {sx + st * ro, y, sz + ct * ro};
            P_in[j][static_cast<std::size_t>(i)]  = {sx + st * ri, y, sz + ct * ri};
        }
    }

    for (int j = 0; j < kRings; ++j) {
        const int jm = std::max(0, j - 1);
        const int jp = std::min(kRings - 1, j + 1);
        for (int i = 0; i < kSegs; ++i) {
            const int im = (i + kSegs - 1) % kSegs;
            const int ip = (i + 1) % kSegs;
            const float th = static_cast<float>(i) * dth;
            const Vec3 rad{std::sin(th), 0.0f, std::cos(th)};
            const Vec3 dt_o = P_out[j][static_cast<std::size_t>(ip)] - P_out[j][static_cast<std::size_t>(im)];
            const Vec3 dy_o = P_out[jp][static_cast<std::size_t>(i)] - P_out[jm][static_cast<std::size_t>(i)];
            N_out[j][static_cast<std::size_t>(i)] = normalize_safe(cross(dt_o, dy_o), rad);

            const Vec3 dt_i = P_in[j][static_cast<std::size_t>(ip)] - P_in[j][static_cast<std::size_t>(im)];
            const Vec3 dy_i = P_in[jp][static_cast<std::size_t>(i)] - P_in[jm][static_cast<std::size_t>(i)];
            N_in[j][static_cast<std::size_t>(i)] = normalize_safe(cross(dy_i, dt_i), rad * -1.0f);
        }
    }

    auto emit_band = [&](int j_start, int j_end, bool outer, Vec4 col, Vec2 uv) {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        const int nrows = j_end - j_start + 1;
        for (int r = 0; r < nrows; ++r) {
            const int j = j_start + r;
            for (int i = 0; i <= kSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kSegs);
                const Vec3 pos = outer ? P_out[j][idx] : P_in[j][idx];
                const Vec3 nrm = outer ? N_out[j][idx] : N_in[j][idx];
                m.vertices.push_back({pos, nrm, col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSegs + 1);
        for (int r = 0; r < nrows - 1; ++r) {
            for (int i = 0; i < kSegs; ++i) {
                const uint32_t a = base + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u;
                const uint32_t c = a + stride;
                const uint32_t d = c + 1u;
                if (outer) {
                    m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
                } else {
                    m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                    m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                }
            }
        }
    };

    // 5. Emit SEPARATE outer bands (duplicated seam ring at j=4 -> ZERO white/pink color bleed!)
    emit_band(0, kSeamIdx, true, kIdolWhite, {kChSatin, 0.78f});            // 1.11 .. 1.15 White
    emit_band(kSeamIdx, kRings - 1, true, kIdolPink, {kChSatin, 0.80f});    // 1.15 .. 1.21 Pink

    // Inner lining wall (cleanly shaded interior fabric, separate bands matching outer colors)
    emit_band(0, kSeamIdx, false, darken_cloth(kIdolWhite, 0.82f), {kChSatin, 0.30f});
    emit_band(kSeamIdx, kRings - 1, false, darken_cloth(kIdolPink, 0.82f), {kChSatin, 0.30f});

    // 6. Rolled / Beveled Top Hem (exact crest at y = 1.210f) & Bottom Hem (exact edge at y = 1.110f)
    auto emit_rolled_hem = [&](int j_ring, bool is_top, Vec4 col, Vec2 uv) {
        static constexpr int kBevelSteps = 4;
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        const float y_sign = is_top ? 1.0f : -1.0f;

        for (int p = 0; p <= kBevelSteps; ++p) {
            // Top: outer (phi=0) -> top crest (pi/2) -> inner (pi)
            // Bot: inner (phi=0) -> bot crest (pi/2) -> outer (pi)
            const float phi = kPi * (static_cast<float>(p) / static_cast<float>(kBevelSteps));
            const float cp = std::cos(phi);
            const float sp = std::sin(phi);
            const float rad_w = is_top ? cp : -cp; // +1 at outer, -1 at inner

            for (int i = 0; i <= kSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kSegs);
                const Vec3 po = P_out[j_ring][idx];
                const Vec3 pi = P_in[j_ring][idx];
                const Vec3 mid = (po + pi) * 0.5f;
                const Vec3 half_vec = (po - pi) * 0.5f;
                const Vec3 out_dir = normalize_safe(half_vec, N_out[j_ring][idx]);
                const Vec3 pos = mid + half_vec * rad_w + Vec3{0.0f, y_sign * kHemRollH * sp, 0.0f};
                const Vec3 nrm = normalize_safe(out_dir * rad_w + Vec3{0.0f, y_sign * sp, 0.0f}, {0.0f, y_sign, 0.0f});
                m.vertices.push_back({pos, nrm, col, uv});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kSegs + 1);
        for (int p = 0; p < kBevelSteps; ++p) {
            for (int i = 0; i < kSegs; ++i) {
                const uint32_t a = base + static_cast<uint32_t>(p) * stride + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u;
                const uint32_t c = a + stride;
                const uint32_t d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }
    };

    emit_rolled_hem(kRings - 1, true,  kIdolPink,  {kChSatin, 0.82f}); // Top hem at y = 1.210f
    emit_rolled_hem(0,          false, kIdolWhite, {kChSatin, 0.80f}); // Bottom hem at y = 1.110f

    // 7. Crisp Tailored Seam Piping right at y = 1.150f (satin-gold welt standing proud by 1.2 mm)
    std::vector<Vec3> seam_pts(static_cast<std::size_t>(kSegs));
    for (int i = 0; i < kSegs; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        seam_pts[idx] = P_out[kSeamIdx][idx] + N_out[kSeamIdx][idx] * 0.0012f;
    }
    append_closed_piping_cord(m, seam_pts, N_out[kSeamIdx], 0.0016f, kGold, {kChSatin, 0.88f}, 8);
}

// =============================================================================
// 5b. Body-Fitted Elliptical Layered Pleated Skirt (合身百褶裙)
//     - Snug SDF-sampled elliptical waistband at y = 1.010..1.046 (clean bare
//       midriff below the y = 1.110 tube-top, zero front/back floating gap!)
//     - Inner cyan pleated underskirt (0.998..0.715) + white hem band
//     - Outer pink knife-pleated skirt (1.014..0.778) + gold & white stage trim
//     - Every pleat trough mathematically guaranteed clear of hips/glutes/thighs
//       AND outer pink skirt strictly clears inner cyan underskirt!
// =============================================================================
struct SkirtBowAnchor {
    Vec3 bow_pos{0.0f, 1.028f, 0.075f};
    Vec3 bow_nrm{0.0f, 0.0f, 1.0f};
    std::array<float, 16> front_y{};
    std::array<float, 16> front_z{};

    [[nodiscard]] float eval_front_z(float y) const noexcept {
        if (y >= front_y.front()) return front_z.front();
        if (y <= front_y.back()) return front_z.back();
        for (std::size_t k = 0; k + 1u < front_y.size(); ++k) {
            if (y <= front_y[k] && y >= front_y[k + 1u]) {
                const float span = front_y[k] - front_y[k + 1u];
                const float t = (span > 1e-6f) ? ((front_y[k] - y) / span) : 0.0f;
                return lerp_f(front_z[k], front_z[k + 1u], clamp_val(t, 0.0f, 1.0f));
            }
        }
        return front_z.back();
    }
};

// Crisp knife-pleat waveform in [-1, +1] for phase ph in [0, 1):
// Sharp pressed outer crest around ph = 0.25, tucked valley around ph = 0.92
[[nodiscard]] inline float knife_pleat_wave(float ph) noexcept {
    ph = ph - std::floor(ph);
    if (ph < 0.26f) {
        const float t = ph / 0.26f;
        return -1.0f + 2.0f * (0.5f - 0.5f * std::cos(t * kPi));
    }
    const float t = (ph - 0.26f) / 0.74f;
    return 1.0f - 2.0f * (0.5f - 0.5f * std::cos(t * kPi));
}

[[nodiscard]] inline SkirtBowAnchor append_mimi_fitted_pleated_skirt(
    MeshData& m,
    const bunny_sdf::CharacterGeomParams& gp,
    const MimiCustomParams& mp = {})
{
    SkirtBowAnchor anchor{};

    // --- Part A: Snug SDF-Conforming Elliptical Waistband (y = 1.010..1.046) ---
    static constexpr int kWSegs = 96;
    static constexpr int kWRings = 4;
    static constexpr float kWY[kWRings] = {1.010f, 1.022f, 1.034f, 1.045f};
    static constexpr float kWOffset = 0.0046f;
    static constexpr float kWThick  = 0.0032f;
    const float dwth = kTwoPi / static_cast<float>(kWSegs);

    std::array<std::vector<float>, kWRings> wr_skin{};
    std::array<std::vector<float>, kWRings> wr_out{};
    std::array<std::vector<Vec3>, kWRings> wP_out{};
    std::array<std::vector<Vec3>, kWRings> wN_out{};
    std::array<std::vector<Vec3>, kWRings> wP_in{};

    for (int j = 0; j < kWRings; ++j) {
        const float y = kWY[j];
        const float sx = bunny_sdf::spine_x(y);
        const float sz = bunny_sdf::spine_z(y);
        wr_skin[j].resize(static_cast<std::size_t>(kWSegs));
        for (int i = 0; i < kWSegs; ++i) {
            wr_skin[j][static_cast<std::size_t>(i)] =
                sample_torso_radius_out(static_cast<float>(i) * dwth, y, gp);
        }
        bridge_concave_ring(wr_skin[j], wr_out[j], kWSegs, 0.22f, 0.78f, 10);
        wP_out[j].resize(static_cast<std::size_t>(kWSegs));
        wP_in[j].resize(static_cast<std::size_t>(kWSegs));
        wN_out[j].resize(static_cast<std::size_t>(kWSegs));
        for (int i = 0; i < kWSegs; ++i) {
            const float th = static_cast<float>(i) * dwth;
            const float st = std::sin(th), ct = std::cos(th);
            float ro = wr_out[j][static_cast<std::size_t>(i)] + kWOffset;
            for (int it = 0; it < 4; ++it) {
                const float d = bunny_sdf::evaluate_torso_shell_sdf({sx + st * ro, y, sz + ct * ro}, gp);
                if (d >= 0.0045f) break;
                ro += (0.0048f - d) * 1.12f;
            }
            wr_out[j][static_cast<std::size_t>(i)] = ro;
            const float ri = std::fmax(wr_skin[j][static_cast<std::size_t>(i)] + 0.0008f, ro - kWThick);
            wP_out[j][static_cast<std::size_t>(i)] = {sx + st * ro, y, sz + ct * ro};
            wP_in[j][static_cast<std::size_t>(i)]  = {sx + st * ri, y, sz + ct * ri};
        }
    }
    for (int j = 0; j < kWRings; ++j) {
        const int jm = std::max(0, j - 1);
        const int jp = std::min(kWRings - 1, j + 1);
        for (int i = 0; i < kWSegs; ++i) {
            const int im = (i + kWSegs - 1) % kWSegs;
            const int ip = (i + 1) % kWSegs;
            const float th = static_cast<float>(i) * dwth;
            const Vec3 rad{std::sin(th), 0.0f, std::cos(th)};
            const Vec3 dt = wP_out[j][static_cast<std::size_t>(ip)] - wP_out[j][static_cast<std::size_t>(im)];
            const Vec3 dy = wP_out[jp][static_cast<std::size_t>(i)] - wP_out[jm][static_cast<std::size_t>(i)];
            wN_out[j][static_cast<std::size_t>(i)] = normalize_safe(cross(dt, dy), rad);
        }
    }

    // Emit waistband outer + inner + rolled top rim at y = 1.046f + gold trim piping
    {
        const uint32_t out_b = static_cast<uint32_t>(m.vertices.size());
        for (int j = 0; j < kWRings; ++j) {
            for (int i = 0; i <= kWSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kWSegs);
                m.vertices.push_back({wP_out[j][idx], wN_out[j][idx], kIdolPink, {kChSatin, 0.80f}});
            }
        }
        const uint32_t in_b = static_cast<uint32_t>(m.vertices.size());
        const Vec4 w_in_col = darken_cloth(kIdolPink, 0.82f);
        for (int j = 0; j < kWRings; ++j) {
            for (int i = 0; i <= kWSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kWSegs);
                m.vertices.push_back({wP_in[j][idx], wN_out[j][idx] * -1.0f, w_in_col, {kChSatin, 0.30f}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kWSegs + 1);
        for (int j = 0; j < kWRings - 1; ++j) {
            for (int i = 0; i < kWSegs; ++i) {
                const uint32_t a = out_b + static_cast<uint32_t>(j) * stride + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);

                const uint32_t ia = in_b + static_cast<uint32_t>(j) * stride + static_cast<uint32_t>(i);
                const uint32_t ib = ia + 1u, ic = ia + stride, id = ic + 1u;
                m.indices.push_back(ia); m.indices.push_back(id); m.indices.push_back(ib);
                m.indices.push_back(ia); m.indices.push_back(ic); m.indices.push_back(id);
            }
        }
        // Rolled top edge of waistband (y = 1.045 -> 1.0462)
        static constexpr int kRimS = 3;
        const uint32_t rb = static_cast<uint32_t>(m.vertices.size());
        for (int p = 0; p <= kRimS; ++p) {
            const float phi = kPi * (static_cast<float>(p) / static_cast<float>(kRimS));
            const float cp = std::cos(phi), sp = std::sin(phi);
            for (int i = 0; i <= kWSegs; ++i) {
                const std::size_t idx = static_cast<std::size_t>(i % kWSegs);
                const Vec3 po = wP_out[kWRings - 1][idx];
                const Vec3 pi = wP_in[kWRings - 1][idx];
                const Vec3 mid = (po + pi) * 0.5f;
                const Vec3 hv = (po - pi) * 0.5f;
                const Vec3 od = normalize_safe(hv, wN_out[kWRings - 1][idx]);
                m.vertices.push_back({
                    mid + hv * cp + Vec3{0.0f, 0.0012f * sp, 0.0f},
                    normalize_safe(od * cp + Vec3{0.0f, sp, 0.0f}, {0.0f, 1.0f, 0.0f}),
                    kIdolPink,
                    {kChSatin, 0.82f}
                });
            }
        }
        for (int p = 0; p < kRimS; ++p) {
            for (int i = 0; i < kWSegs; ++i) {
                const uint32_t a = rb + static_cast<uint32_t>(p) * stride + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }
        // Delicate gold piping along top & bottom seams of the fitted waistband
        std::vector<Vec3> p_top(static_cast<std::size_t>(kWSegs));
        std::vector<Vec3> p_bot(static_cast<std::size_t>(kWSegs));
        for (int i = 0; i < kWSegs; ++i) {
            const std::size_t idx = static_cast<std::size_t>(i);
            p_top[idx] = wP_out[kWRings - 1][idx] + wN_out[kWRings - 1][idx] * 0.0005f;
            p_bot[idx] = wP_out[0][idx] + wN_out[0][idx] * 0.0006f;
        }
        append_closed_piping_cord(m, p_top, wN_out[kWRings - 1], 0.0014f, kGold, {kChSatin, 0.88f}, 6);
        append_closed_piping_cord(m, p_bot, wN_out[0],           0.0015f, kGold, {kChSatin, 0.88f}, 6);
    }

    // Exact front-center waistband anchor (theta = 0, y = 1.028f) for the sculpted waist bow!
    anchor.bow_pos = lerp_v3(wP_out[1][0], wP_out[2][0], 0.5f);
    anchor.bow_nrm = normalize_safe(wN_out[1][0] + wN_out[2][0], {0.0f, 0.0f, 1.0f});

    // Helper: smoothly sample the fitted waist bottom contour at any angle theta
    auto sample_waist_r = [&](float th) noexcept -> float {
        float u = std::fmod(th, kTwoPi);
        if (u < 0.0f) u += kTwoPi;
        const float fi = (u / kTwoPi) * static_cast<float>(kWSegs);
        const int i0 = static_cast<int>(std::floor(fi)) % kWSegs;
        const int i1 = (i0 + 1) % kWSegs;
        const float f = fi - std::floor(fi);
        return lerp_f(wr_out[0][static_cast<std::size_t>(i0)], wr_out[0][static_cast<std::size_t>(i1)], f);
    };

    // --- Shared Pleated Layer Builder (Guaranteed ZERO body/layer penetration!) ---
    static constexpr int kPleats = 20;
    static constexpr int kSubPerPleat = 8;
    static constexpr int kPSegs = kPleats * kSubPerPleat; // 160 crisp pleated segments
    const float dpth = kTwoPi / static_cast<float>(kPSegs);

    struct PleatLayerResult {
        std::vector<float> ys;
        std::vector<std::vector<float>> r_outer_max; // [j][i] maximum outer radius envelope
        std::vector<std::vector<Vec3>> P_out;
    };

    auto build_pleated_layer = [&](
        const std::vector<float>& ys,
        const std::vector<Vec4>& band_cols, // size = ys.size() - 1 (exact per-ring-span solid color, 0 bleed!)
        float start_r_delta,
        float flare_amt,
        float flare_pow,
        float max_pleat_amp,
        float pleat_phase_off,
        float hem_y_wave,
        float skin_clear_lo,
        float skin_clear_hi,
        float thick,
        const PleatLayerResult* inner_layer) -> PleatLayerResult
    {
        const int nr = static_cast<int>(ys.size());
        const float y_top = ys.front();
        const float y_bot = ys.back();
        const float y_span = std::fmax(y_top - y_bot, 1e-4f);

        std::vector<std::vector<float>> r_base(static_cast<std::size_t>(nr), std::vector<float>(static_cast<std::size_t>(kPSegs), 0.0f));
        std::vector<std::vector<float>> r_min_req(static_cast<std::size_t>(nr), std::vector<float>(static_cast<std::size_t>(kPSegs), 0.0f));

        // 1. Sample skin contour at 80 angular stations per ring & interpolate to 160 for fast exact clearance
        static constexpr int kSkinS = 80;
        const float dsth = kTwoPi / static_cast<float>(kSkinS);
        std::array<float, kSkinS> sk_ring{};

        for (int j = 0; j < nr; ++j) {
            const float y = ys[static_cast<std::size_t>(j)];
            const float t = clamp_val((y_top - y) / y_span, 0.0f, 1.0f);
            const float p_amp = max_pleat_amp * bunny_sdf::smoothstep_f(0.02f, 0.85f, t);
            const float s_clr = lerp_f(skin_clear_lo, skin_clear_hi, bunny_sdf::smoothstep_f(0.0f, 0.55f, t));

            for (int ks = 0; ks < kSkinS; ++ks) {
                sk_ring[static_cast<std::size_t>(ks)] = sample_torso_radius_out(static_cast<float>(ks) * dsth, y, gp);
            }
            for (int i = 0; i < kPSegs; ++i) {
                const float th = static_cast<float>(i) * dpth;
                const float fks = (th / kTwoPi) * static_cast<float>(kSkinS);
                const int k0 = static_cast<int>(std::floor(fks)) % kSkinS;
                const int k1 = (k0 + 1) % kSkinS;
                const float fk = fks - std::floor(fks);
                const float r_sk = lerp_f(sk_ring[static_cast<std::size_t>(k0)], sk_ring[static_cast<std::size_t>(k1)], fk);

                // Elliptical waist anchor + natural A-line flare (slight extra grace over back glutes)
                const float back_w = bunny_sdf::smoothstep_f(0.25f, -0.55f, std::cos(th));
                const float r_w = sample_waist_r(th) + start_r_delta;
                const float flare = flare_amt * std::pow(t, flare_pow) * (1.0f + 0.14f * back_w);
                float r_req = r_sk + p_amp + s_clr;

                // Strictly clear inner cyan underskirt wherever overlapping
                if (inner_layer != nullptr && y <= inner_layer->ys.front() && y >= inner_layer->ys.back()) {
                    float r_in_max = 0.0f;
                    for (std::size_t ij = 0; ij + 1u < inner_layer->ys.size(); ++ij) {
                        if (y <= inner_layer->ys[ij] && y >= inner_layer->ys[ij + 1u]) {
                            const float sp = inner_layer->ys[ij] - inner_layer->ys[ij + 1u];
                            const float u = (sp > 1e-6f) ? ((inner_layer->ys[ij] - y) / sp) : 0.0f;
                            r_in_max = lerp_f(
                                inner_layer->r_outer_max[ij][static_cast<std::size_t>(i)],
                                inner_layer->r_outer_max[ij + 1u][static_cast<std::size_t>(i)],
                                clamp_val(u, 0.0f, 1.0f));
                            break;
                        }
                    }
                    const float layer_gap = lerp_f(0.004f, 0.011f, bunny_sdf::smoothstep_f(0.04f, 0.40f, t));
                    r_req = std::fmax(r_req, r_in_max + p_amp + thick + layer_gap);
                }

                float r_cur = std::fmax(r_w + flare, r_req);
                if (j > 0) {
                    // Skirt hangs smoothly outward/downward under gravity; never pinches back inward below hips
                    r_cur = std::fmax(r_cur, r_base[static_cast<std::size_t>(j - 1)][static_cast<std::size_t>(i)] + 0.0012f);
                }
                r_min_req[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = r_req;
                r_base[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = r_cur;
            }

            // Smooth base oval lightly around circumference while keeping strict clearance >= r_min_req
            std::vector<float> tmp(static_cast<std::size_t>(kPSegs));
            for (int pass = 0; pass < 3; ++pass) {
                for (int i = 0; i < kPSegs; ++i) {
                    const int im = (i + kPSegs - 1) % kPSegs;
                    const int ip = (i + 1) % kPSegs;
                    const float avg = 0.25f * r_base[static_cast<std::size_t>(j)][static_cast<std::size_t>(im)]
                                    + 0.50f * r_base[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)]
                                    + 0.25f * r_base[static_cast<std::size_t>(j)][static_cast<std::size_t>(ip)];
                    tmp[static_cast<std::size_t>(i)] = std::fmax(avg, r_min_req[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)]);
                }
                r_base[static_cast<std::size_t>(j)].swap(tmp);
            }
        }

        // 2. Build pleated 3D outer & inner surface grids
        PleatLayerResult res{};
        res.ys = ys;
        res.r_outer_max.assign(static_cast<std::size_t>(nr), std::vector<float>(static_cast<std::size_t>(kPSegs), 0.0f));
        res.P_out.assign(static_cast<std::size_t>(nr), std::vector<Vec3>(static_cast<std::size_t>(kPSegs)));
        std::vector<std::vector<Vec3>> P_in(static_cast<std::size_t>(nr), std::vector<Vec3>(static_cast<std::size_t>(kPSegs)));
        std::vector<std::vector<Vec3>> N_out(static_cast<std::size_t>(nr), std::vector<Vec3>(static_cast<std::size_t>(kPSegs)));
        std::vector<std::vector<Vec3>> N_in(static_cast<std::size_t>(nr), std::vector<Vec3>(static_cast<std::size_t>(kPSegs)));

        for (int j = 0; j < nr; ++j) {
            const float y0 = ys[static_cast<std::size_t>(j)];
            const float t = clamp_val((y_top - y0) / y_span, 0.0f, 1.0f);
            const float p_amp = max_pleat_amp * bunny_sdf::smoothstep_f(0.02f, 0.85f, t);
            const float sx = bunny_sdf::spine_x(y0);
            const float sz = bunny_sdf::spine_z(y0);
            for (int i = 0; i < kPSegs; ++i) {
                const float th = static_cast<float>(i) * dpth;
                const float ph = (static_cast<float>(i) / static_cast<float>(kSubPerPleat)) + pleat_phase_off;
                const float pw = knife_pleat_wave(ph);
                const float rb = r_base[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)];
                float r_final = rb + p_amp * pw;
                const float y_mod = y0 + hem_y_wave * (t * t) * pw;
                const float st = std::sin(th), ct = std::cos(th);
                Vec3 pos{sx + st * r_final, y_mod, sz + ct * r_final};
                // Enforce true 3D SDF clearance even at deepest inward pleat valleys over steep hips/glutes!
                for (int it = 0; it < 3; ++it) {
                    const float d = bunny_sdf::evaluate_torso_shell_sdf(pos, gp);
                    if (d >= 0.0042f) break;
                    r_final += (0.0046f - d) * 1.15f;
                    pos = {sx + st * r_final, y_mod, sz + ct * r_final};
                }
                res.r_outer_max[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = std::fmax(rb + p_amp, r_final);
                res.P_out[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = pos;
            }
        }

        // Compute outward normals via finite differences (Note: j increases DOWNWARD, so dy = P[jm] - P[jp] points +Y!)
        for (int j = 0; j < nr; ++j) {
            const int jm = std::max(0, j - 1);
            const int jp = std::min(nr - 1, j + 1);
            for (int i = 0; i < kPSegs; ++i) {
                const int im = (i + kPSegs - 1) % kPSegs;
                const int ip = (i + 1) % kPSegs;
                const float th = static_cast<float>(i) * dpth;
                const Vec3 rad{std::sin(th), 0.0f, std::cos(th)};
                const Vec3 dt = res.P_out[static_cast<std::size_t>(j)][static_cast<std::size_t>(ip)]
                              - res.P_out[static_cast<std::size_t>(j)][static_cast<std::size_t>(im)];
                const Vec3 dy_up = res.P_out[static_cast<std::size_t>(jm)][static_cast<std::size_t>(i)]
                                 - res.P_out[static_cast<std::size_t>(jp)][static_cast<std::size_t>(i)];
                const Vec3 n_o = normalize_safe(cross(dt, dy_up), rad);
                N_out[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = n_o;
                P_in[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] =
                    res.P_out[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] - n_o * thick;
                N_in[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = n_o * -1.0f;
            }
        }

        // 3. Emit per-color-band strips with DUPLICATED seam rings -> ZERO triangle color bleed!
        const uint32_t stride = static_cast<uint32_t>(kPSegs + 1);
        for (int j = 0; j < nr - 1; ++j) {
            const Vec4 col = band_cols[static_cast<std::size_t>(j)];
            const Vec4 col_in = darken_cloth(col, 0.80f);

            // Outer strip for ring j (upper) -> j+1 (lower)
            // Note: moving j -> j+1 goes DOWN (-Y), so (a=j,i; b=j,i+1; c=j+1,i; d=j+1,i+1)
            // has cross(b - a, c - a) = (+X) x (-Y) = -Z (inward!), therefore outward-CCW is (a, d, b) and (a, c, d)!
            const uint32_t ob = static_cast<uint32_t>(m.vertices.size());
            for (int r : {j, j + 1}) {
                for (int i = 0; i <= kPSegs; ++i) {
                    const std::size_t idx = static_cast<std::size_t>(i % kPSegs);
                    m.vertices.push_back({res.P_out[static_cast<std::size_t>(r)][idx],
                                          N_out[static_cast<std::size_t>(r)][idx],
                                          col, {kChSatin, 0.78f}});
                }
            }
            const uint32_t ib = static_cast<uint32_t>(m.vertices.size());
            for (int r : {j, j + 1}) {
                for (int i = 0; i <= kPSegs; ++i) {
                    const std::size_t idx = static_cast<std::size_t>(i % kPSegs);
                    m.vertices.push_back({P_in[static_cast<std::size_t>(r)][idx],
                                          N_in[static_cast<std::size_t>(r)][idx],
                                          col_in, {kChSatin, 0.30f}});
                }
            }
            for (int i = 0; i < kPSegs; ++i) {
                const uint32_t a = ob + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);

                const uint32_t ia = ib + static_cast<uint32_t>(i);
                const uint32_t ib2 = ia + 1u, ic = ia + stride, id = ic + 1u;
                m.indices.push_back(ia); m.indices.push_back(ib2); m.indices.push_back(id);
                m.indices.push_back(ia); m.indices.push_back(id);  m.indices.push_back(ic);
            }
        }

        // 4. Closed bottom hem thickness edge (inner -> outer so cross(+X, +Z) = -Y downward outward!)
        {
            const std::size_t jb = static_cast<std::size_t>(nr - 1);
            const Vec4 hcol = band_cols.back();
            const uint32_t hb = static_cast<uint32_t>(m.vertices.size());
            for (int row = 0; row < 2; ++row) {
                for (int i = 0; i <= kPSegs; ++i) {
                    const std::size_t idx = static_cast<std::size_t>(i % kPSegs);
                    const Vec3 pos = (row == 0) ? P_in[jb][idx] : res.P_out[jb][idx];
                    const Vec3 nrm = normalize_safe(
                        Vec3{0.0f, -1.0f, 0.0f} + N_out[jb][idx] * (row == 1 ? 0.35f : -0.25f),
                        {0.0f, -1.0f, 0.0f});
                    m.vertices.push_back({pos, nrm, hcol, {kChSatin, 0.78f}});
                }
            }
            for (int i = 0; i < kPSegs; ++i) {
                const uint32_t a = hb + static_cast<uint32_t>(i);
                const uint32_t b = a + 1u, c = a + stride, d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(b); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(c);
            }
        }
        return res;
    };

    // --- Part B: Inner Cyan Pleated Underskirt with White Hem Band (scales cleanly with skirt_length & flare!) ---
    const float pink_len = clamp_val(mp.skirt_length, 0.160f, 0.340f);
    const float pink_flare = clamp_val(mp.skirt_flare, 0.080f, 0.240f);
    const float pink_thick = clamp_val(mp.cloth_thickness * (0.0028f / 0.0038f), 0.0014f, 0.0065f);
    const float cyan_thick = clamp_val(mp.cloth_thickness * (0.0024f / 0.0038f), 0.0012f, 0.0055f);

    const float len_ratio = pink_len / 0.236f;
    auto scale_ys = [&](const std::vector<float>& ref_ys) -> std::vector<float> {
        std::vector<float> out = ref_ys;
        const float y0 = ref_ys.front();
        for (std::size_t k = 1; k < out.size(); ++k) {
            out[k] = y0 - (y0 - ref_ys[k]) * len_ratio;
        }
        return out;
    };

    const std::vector<float> cyan_ys = scale_ys({
        0.998f, 0.976f, 0.952f, 0.926f, 0.900f, 0.872f, 0.844f, 0.816f, 0.788f, 0.760f, 0.736f, 0.715f
    });
    std::vector<Vec4> cyan_cols(cyan_ys.size() - 1u, kIdolCyan);
    cyan_cols.back() = kIdolWhite; // Crisp white petticoat hem border

    const PleatLayerResult cyan_res = build_pleated_layer(
        cyan_ys, cyan_cols,
        -0.0020f, // Tucked neatly under waistband/pink layer
        pink_flare * (0.118f / 0.152f), 1.06f,
        0.0135f,  // Crisp underskirt pleats
        0.50f,    // Half-pleat offset so cyan pleats peek rhythmically beneath pink folds!
        0.0030f,
        0.005f, 0.018f,
        cyan_thick,
        nullptr);

    // --- Part C: Outer Pink Knife-Pleated Skirt with Gold & White Trim ---
    const std::vector<float> pink_ys = scale_ys({
        1.014f, 0.998f, 0.980f, 0.960f, 0.938f, 0.916f, 0.892f, 0.868f, 0.844f, 0.822f,
        0.810f, // Start of gold stage ribbon stripe
        0.799f, // End of gold stripe / lower pink edge
        0.787f, // Start of crisp white hem trim
        0.778f  // Bottom hem
    });
    std::vector<Vec4> pink_cols(pink_ys.size() - 1u, kIdolPink);
    pink_cols[pink_cols.size() - 3u] = kGold;      // Gold stripe
    pink_cols[pink_cols.size() - 2u] = kIdolPink;  // Pink strip
    pink_cols[pink_cols.size() - 1u] = kIdolWhite; // White hem

    const PleatLayerResult pink_res = build_pleated_layer(
        pink_ys, pink_cols,
        0.0002f, // Sewn flush into the bottom of the fitted elliptical waistband!
        pink_flare, 1.04f,
        0.0205f, // Lush crisp idol knife pleats
        0.0f,
        0.0042f,
        0.006f, 0.024f,
        pink_thick,
        &cyan_res);

    // Record front-skirt maximum Z profile across theta in [-0.45, +0.45] so waist bow tails drape cleanly outside!
    const float pink_y_bot = pink_ys.back();
    for (std::size_t k = 0; k < anchor.front_y.size(); ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(anchor.front_y.size() - 1u);
        const float y = lerp_f(1.014f, pink_y_bot, t);
        anchor.front_y[k] = y;
        float max_z = bunny_sdf::spine_z(y) + 0.07f;
        for (std::size_t j = 0; j + 1u < pink_res.ys.size(); ++j) {
            if (y <= pink_res.ys[j] && y >= pink_res.ys[j + 1u]) {
                const float sp = pink_res.ys[j] - pink_res.ys[j + 1u];
                const float u = (sp > 1e-6f) ? ((pink_res.ys[j] - y) / sp) : 0.0f;
                for (int di = -14; di <= 14; ++di) {
                    const int idx = (di + kPSegs) % kPSegs;
                    const float z0 = pink_res.P_out[j][static_cast<std::size_t>(idx)].z;
                    const float z1 = pink_res.P_out[j + 1u][static_cast<std::size_t>(idx)].z;
                    max_z = std::fmax(max_z, lerp_f(z0, z1, clamp_val(u, 0.0f, 1.0f)));
                }
                break;
            }
        }
        anchor.front_z[k] = max_z;
    }

    return anchor;
}

// =============================================================================
// 5c. Sculpted 3D Satin Waist Ribbon Bow (Two Pinched Loops + Wrapped Knot +
//     Gold Idol Clasp + Two Angled Swallowtail Ribbon Tails)
// =============================================================================
inline void append_mimi_sculpted_waist_bow(
    MeshData& m,
    const SkirtBowAnchor& anchor)
{
    const Vec3 W = normalize_safe(anchor.bow_nrm, {0.0f, 0.0f, 1.0f});
    const Vec3 U = normalize_safe(cross({0.0f, 1.0f, 0.0f}, W), {1.0f, 0.0f, 0.0f});
    const Vec3 V = normalize_safe(cross(W, U), {0.0f, 1.0f, 0.0f});
    const Vec3 C = anchor.bow_pos + W * 0.003f; // Seated flush against waistband outer wall

    const Vec2 uv_bow{kChSatin, 0.84f};
    const Vec2 uv_in{kChSatin, 0.34f};

    // 1. Two Curved, Pinched 3D Ribbon Loops (Left & Right)
    for (float side : {-1.0f, 1.0f}) {
        auto loop_pos = [&](float u, float v) noexcept -> Vec3 {
            // s = 0 (front knot exit) -> 0.5 (outer rounded ear tip) -> 1.0 (back knot return)
            // Reversing parameter for side < 0 keeps cross(du, dv) strictly OUTWARD on both loops!
            const float s = (side > 0.0f) ? u : (1.0f - u);
            const float ang = s * kPi; // 0 -> pi
            const float sa = std::fmax(0.0f, std::sin(ang)); // Clamp >= 0 (std::sin(kPi) can be -8e-8f!)
            const float ca = std::cos(ang);

            // Teardrop bow loop silhouette: pinched narrow at knot, lush puffy ear outward
            const float reach = 0.068f * std::pow(sa, 0.72f) + 0.008f * sa;
            // Front lobe arches forward (+0.033 m), outer ear rounds back to +0.017 m, back returns at +0.005 m
            const float depth = 0.017f + 0.0155f * ca * std::pow(sa, 0.38f) - 0.004f * (1.0f - sa);
            // Gentle cheerful upward lilt toward the outer ear tip
            const float lift = 0.007f * std::pow(sa, 0.85f) + 0.004f * ca * sa;

            // Ribbon half-height pinched tight inside the knot (0.008 m), flaring gracefully to 0.025 m
            const float vv = v * 2.0f - 1.0f; // [-1, +1]
            const float half_h = lerp_f(0.0085f, 0.0245f, std::pow(sa, 0.62f));
            // Subtle central fabric pinch crease + gentle vertical barrel fullness
            const float pinch_d = -0.0032f * std::exp(-(vv * vv) / 0.18f) * (1.0f - 0.55f * sa)
                                +  0.0024f * (1.0f - vv * vv) * sa;

            const float local_u = side * reach;
            const float local_v = lift + vv * half_h;
            const float local_w = depth + pinch_d * (ca >= 0.0f ? 1.0f : -0.4f);
            return C + U * local_u + V * local_v + W * local_w;
        };

        auto loop_col = [](float, float v) noexcept -> Vec4 {
            // Subtle delicate white-gold highlight border near top/bottom hem edges of the satin ribbon
            if (v < 0.09f || v > 0.91f) return kIdolWhite;
            return kIdolCyan;
        };

        append_thick_ribbon_patch(
            m, 28, 10, 0.0032f, loop_pos, loop_col, uv_bow, uv_in,
            false, false, true, true);
    }

    // 2. Sculpted Wrapped Center Knot (slightly waist-cinched satin pillow wrap + gold idol clasp!)
    {
        auto knot_pos = [&](float u, float v) noexcept -> Vec3 {
            // u in [0,1] -> left (-X) to right (+X); v in [0,1] -> bottom-back -> front -> top-back
            // Wait: to keep cross(du, dv) = (+X) x (+Y) = +Z (OUTWARD), let u = left->right, v = bottom->top!
            const float uu = u * 2.0f - 1.0f;           // [-1, +1] along U
            const float th = (v - 0.5f) * (kPi * 1.18f); // Wraps snugly around top & bottom into waistband
            const float ct = std::cos(th), st = std::sin(th);
            // Slight central horizontal cinch at the middle of the wrap
            const float cinch = 1.0f - 0.14f * (ct * ct);
            const float half_w = 0.0115f * cinch;
            const float rad_v = 0.0145f * (1.0f + 0.08f * (1.0f - uu * uu));
            const float rad_w = 0.0165f * (1.0f + 0.14f * (1.0f - uu * uu));
            return C + U * (uu * half_w) + V * (st * rad_v) + W * (0.011f + ct * rad_w);
        };
        auto knot_col = [](float, float) noexcept -> Vec4 { return kIdolCyan; };
        append_thick_ribbon_patch(
            m, 10, 14, 0.0030f, knot_pos, knot_col, {kChSatin, 0.86f}, uv_in,
            true, true, false, false);

        // Sparkling gold idol centerpiece clasp nestled on the front of the knot
        const std::size_t gem_s = m.vertices.size();
        m.add_ellipsoid(C + W * 0.030f, {0.0082f, 0.0082f, 0.0052f}, 6, 10, kGold);
        m.add_ellipsoid(C + W * 0.0345f, {0.0042f, 0.0042f, 0.0028f}, 5, 8, kIdolWhite);
        for (std::size_t i = gem_s; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {0.0f, 0.90f};
        }
    }

    // 3. Two Soft Angled Swallowtail Ribbon Tails draping cleanly OVER the outer pink pleated skirt!
    for (float side : {-1.0f, 1.0f}) {
        const float tail_len = (side < 0.0f) ? 0.172f : 0.158f; // Subtle organic asymmetry
        const float y_start = C.y - 0.010f;
        const float y_end   = y_start - tail_len;

        auto tail_pos = [&](float u, float v) noexcept -> Vec3 {
            // u in [0,1] top -> bottom (du = -Y), v in [0,1] left -> right (dv = +X)
            // cross(du, dv) = (-Y) x (+X) = +Z (OUTWARD!)
            const float vv = v * 2.0f - 1.0f; // [-1, +1]
            // Classic swallowtail V-notch cutout at the bottom tip (u -> 1)
            const float notch = 0.018f * (1.0f - std::fabs(vv)) * bunny_sdf::smoothstep_f(0.76f, 1.0f, u);
            const float y = lerp_f(y_start, y_end, u) + notch;

            // Gentle outward splay + soft S-wave flutter
            const float x_ctr = C.x + side * (0.012f + 0.054f * std::pow(u, 1.12f) + 0.006f * std::sin(u * kPi * 1.4f));
            const float half_w = lerp_f(0.0095f, 0.0165f, std::pow(u, 0.78f));

            // Explicitly track outer pink pleated skirt surface + 11 mm clearance -> ZERO skirt clipping!
            const float z_skirt = anchor.eval_front_z(y);
            const float z_knot = C.z + 0.015f;
            const float z_base = std::fmax(lerp_f(z_knot, z_skirt + 0.013f, bunny_sdf::smoothstep_f(0.0f, 0.28f, u)),
                                           z_skirt + 0.011f);
            const float z_flutter = 0.005f * std::sin(u * kPi * 1.8f) * u
                                  - 0.0030f * (vv * vv); // Gentle natural transverse curl
            // Soft twist following the skirt's outward flare around X
            const float x_pos = x_ctr + vv * half_w;
            const float z_pos = z_base + z_flutter - side * vv * half_w * 0.14f;
            return {x_pos, y, z_pos};
        };

        auto tail_col = [](float u, float) noexcept -> Vec4 {
            if (u >= 0.78f && u <= 0.85f) return kGold;
            return kIdolCyan;
        };

        append_thick_ribbon_patch(
            m, 18, 6, 0.0028f, tail_pos, tail_col, {kChSatin, 0.82f}, uv_in,
            false, true, true, true);
    }
}

} // namespace mimi_detail

[[nodiscard]] inline MeshData build_coser_neko_idol(const CharacterBuildContext& ctx) {
    using namespace mimi_detail;
    const bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    const bunny_sdf::BodyRigFrame rig = bunny_sdf::BodyRigFrame::from(gp.body);

    MimiCustomParams mp{};
    mp.tube_bot_y      = ctx.custom_param("tube_bot_y", 1.110f);
    mp.tube_seam_y     = ctx.custom_param("tube_seam_y", 1.150f);
    mp.tube_top_y      = ctx.custom_param("tube_top_y", 1.210f);
    mp.cloth_thickness = ctx.custom_param("cloth_thickness", 0.0038f);
    mp.skirt_length    = ctx.custom_param("skirt_length", 0.236f);
    mp.skirt_flare     = ctx.custom_param("skirt_flare", 0.152f);
    mp.bow_scale       = clamp_val(ctx.custom_param("bow_scale", 1.00f), 0.00f, 4.50f);
    mp.cat_ear_scale   = clamp_val(ctx.custom_param("cat_ear_scale", 1.00f), 0.00f, 5.00f);

    MeshData m = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    const std::size_t base_vc = m.vertices.size();
    const std::size_t torso_legs_end = (base_vc >= bunny_sdf::kParametricArmVertCount)
        ? (base_vc - bunny_sdf::kParametricArmVertCount)
        : base_vc;

    // 1. Keep the underlying SDF body mesh 100% pure porcelain skin (uv.x = 1.0, kSkin)!
    const float y_bot_ao = clamp_val(mp.tube_bot_y, 0.960f, 1.220f);
    const float y_top_ao = clamp_val(mp.tube_top_y, y_bot_ao + 0.030f, 1.360f);
    for (std::size_t vi = 0; vi < base_vc; ++vi) {
        auto& v = m.vertices[vi];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            v.color = kSkin;
        }
    }

    // 1b. Dynamic One-Sided Tube-Top Compression (`tube_top_rim` AboveOnly + `tube_bot_rim` BelowOnly),
    //     passing the tube-top's ACTUAL rendered inner-wall clearance (`base_offset - cloth_thick`)!
    const float tube_thick = clamp_val(mp.cloth_thickness, 0.0015f, 0.0085f);
    const float tube_base_off = std::fmax(0.0054f, tube_thick + 0.0016f);
    const float tube_inner_clear = std::fmax(0.0012f, tube_base_off - tube_thick);

    std::vector<skin_comp::CompressionBandDef> dyn_bands(ctx.compression_bands.begin(), ctx.compression_bands.end());
    for (auto& b : dyn_bands) {
        if (b.key == "tube_top_rim") b.center_y = y_top_ao;
        else if (b.key == "tube_bot_rim") b.center_y = y_bot_ao;
    }
    if (!dyn_bands.empty() && ctx.compression.enabled) {
        skin_comp::OverlapColliders tube_col{};
        tube_col.set_band_clearance("tube_top_rim", tube_inner_clear);
        tube_col.set_band_clearance("tube_bot_rim", tube_inner_clear);
        (void)skin_comp::apply_skin_compression_to_range(
            m, 0u, torso_legs_end, dyn_bands, ctx.compression, gp,
            bunny_sdf::BunnyOutfitCut::StraightDrop, &tube_col);
    }

    // 1c. Subtle directional contact-shadow AO strictly gated on positive overlap > 0!
    const float top_ov = ctx.compression.query_band_overlap(dyn_bands, "tube_top_rim", tube_inner_clear);
    const float bot_ov = ctx.compression.query_band_overlap(dyn_bands, "tube_bot_rim", tube_inner_clear);
    skin_comp::ResolvedBandParams rb_top{}, rb_bot{};
    const bool on_top = ctx.compression.enabled && ctx.compression.find_resolved_band(dyn_bands, "tube_top_rim", rb_top) && (top_ov > 1e-6f);
    const bool on_bot = ctx.compression.enabled && ctx.compression.find_resolved_band(dyn_bands, "tube_bot_rim", rb_bot) && (bot_ov > 1e-6f);
    for (std::size_t vi = 0; vi < base_vc; ++vi) {
        auto& v = m.vertices[vi];
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            const float y = v.pos.y;
            if (vi < torso_legs_end && y < 0.985f) {
                v.uv = {1.0f, 0.95f}; // Pure bare porcelain legs & hips (zero fishnets)
            } else if (v.uv.y < 0.45f) {
                float ao_top = 0.0f;
                if (on_top) {
                    const float s = y - y_top_ao;
                    const bool ok = (rb_top.side == skin_comp::SquishSide::Both)
                        || (rb_top.side == skin_comp::SquishSide::AboveOnly && s >= 0.0f)
                        || (rb_top.side == skin_comp::SquishSide::BelowOnly && s <= 0.0f);
                    if (ok) ao_top = bunny_sdf::smoothstep_f(0.014f, 0.0f, std::fabs(s));
                }
                float ao_bot = 0.0f;
                if (on_bot) {
                    const float s = y - y_bot_ao;
                    const bool ok = (rb_bot.side == skin_comp::SquishSide::Both)
                        || (rb_bot.side == skin_comp::SquishSide::AboveOnly && s >= 0.0f)
                        || (rb_bot.side == skin_comp::SquishSide::BelowOnly && s <= 0.0f);
                    if (ok) ao_bot = bunny_sdf::smoothstep_f(0.014f, 0.0f, std::fabs(s));
                }
                const float ao_wst = bunny_sdf::smoothstep_f(1.058f, 1.046f, y)
                                   * bunny_sdf::smoothstep_f(1.036f, 1.045f, y);
                const float ao = clamp_val(std::fmax(ao_top * 0.85f, std::fmax(ao_bot * 0.85f, ao_wst * 0.80f)), 0.0f, 1.0f);
                if (ao > 0.001f) {
                    v.color = {
                        lerp_f(v.color.x, v.color.x * 0.90f, ao),
                        lerp_f(v.color.y, v.color.y * 0.83f, ao),
                        lerp_f(v.color.z, v.color.z * 0.82f, ao),
                        1.0f
                    };
                }
            }
        }
    }

    // 2. Real 3D Strapless Tube-Top / Bodice (built in canonical Y against SDF, rims synced to overlap!)
    const std::size_t outfit_start = m.vertices.size();
    append_mimi_strapless_tube_top(m, gp, mp, top_ov, bot_ov);

    // 3. Body-Fitted Elliptical Layered Pleated Stage Skirt (snug waistband + cyan/pink knife pleats)
    const SkirtBowAnchor bow_anchor = append_mimi_fitted_pleated_skirt(m, gp, mp);

    // 4. Proper Sculpted 3D Waist Ribbon Bow seated neatly on the skirt waistband (scalable via bow_scale!)
    const std::size_t bow_start = m.vertices.size();
    append_mimi_sculpted_waist_bow(m, bow_anchor);
    if (std::fabs(mp.bow_scale - 1.0f) > 1e-4f) {
        const Vec3 bc = bow_anchor.bow_pos + bow_anchor.bow_nrm * 0.003f;
        for (std::size_t i = bow_start; i < m.vertices.size(); ++i) {
            m.vertices[i].pos = bc + (m.vertices[i].pos - bc) * mp.bow_scale;
        }
    }
    const std::size_t outfit_end = m.vertices.size();

    // Apply vertical anatomical rig to torso/legs + canonical outfits (arms already in rigged Y!)
    if (!gp.body.is_default()) {
        bunny_sdf::apply_vertical_rig_to_range(m, 0u, torso_legs_end, rig);
        bunny_sdf::apply_vertical_rig_to_range(m, outfit_start, outfit_end, rig);
    }

    // 5. Grounded cyan & white idol stage boots (y = 0.0m, aligned to rigged ankles!) + slender rigged hands + mic!
    const std::size_t acc_start = m.vertices.size();
    Vec3 ankle_l{bunny_sdf::spine_x(0.08f) - 0.078f, 0.0f, bunny_sdf::spine_z(0.08f) + 0.008f};
    Vec3 ankle_r{bunny_sdf::spine_x(0.08f) + 0.082f, 0.0f, bunny_sdf::spine_z(0.08f) + 0.008f};
    if (!gp.body.is_default()) {
        Vec3 al{}, ar{}; float rx = 0.0f, rz = 0.0f;
        bunny_sdf::sample_leg_spline(false, 1.0f, al, rx, rz, gp);
        bunny_sdf::sample_leg_spline(true,  1.0f, ar, rx, rz, gp);
        ankle_l = {al.x, 0.0f, al.z + 0.012f};
        ankle_r = {ar.x, 0.0f, ar.z + 0.006f};
    }
    for (const Vec3& ak : {ankle_l, ankle_r}) {
        const float bx = ak.x;
        const float bz_f = ak.z;
        m.add_box({bx, 0.022f, bz_f + 0.032f}, {0.044f, 0.022f, 0.095f}, kIdolWhite); // Platform sole (y = 0.0!)
        m.add_box({bx, 0.062f, bz_f + 0.026f}, {0.042f, 0.028f, 0.086f}, kIdolCyan);  // Boot toe box
        m.add_cylinder_y({bx, 0.045f, bz_f - 0.004f}, 0.042f, 0.052f, 0.34f, 12, kIdolCyan); // Boot shaft
        m.add_cylinder_y({bx, 0.375f, bz_f - 0.004f}, 0.056f, 0.056f, 0.026f, 12, kIdolWhite); // Top cuff trim
        m.add_box({bx, 0.375f, bz_f + 0.050f}, {0.022f, 0.014f, 0.014f}, kGold); // Boot buckle!
    }
    // Stage Microphone anchored cleanly to rigged right wrist!
    const bunny_sdf::RiggedArmChain arm_chain = bunny_sdf::RiggedArmChain::build(gp);
    const Vec3 r_wr = arm_chain.right[5].c;
    const Vec3 r_wr_canon{0.248f, 1.242f, 0.212f};
    const Vec3 mic_off = r_wr - r_wr_canon;
    m.add_tapered_limb(Vec3{0.25f, 1.06f, 0.18f} + mic_off, Vec3{0.21f, 1.24f, 0.24f} + mic_off,
                       0.014f, 0.016f, 8, {0.18f, 0.20f, 0.26f, 1.0f});
    m.add_ellipsoid(Vec3{0.205f, 1.27f, 0.25f} + mic_off, {0.026f, 0.032f, 0.026f}, 6, 8, kIdolCyan);
    for (std::size_t i = acc_start; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {0.0f, 0.75f};
    }

    // Slender rigged idol hands & fingers on both wrists (responds to hand_scale & finger_length_scale!)
    {
        const std::size_t hs_start = m.vertices.size();
        const float hs = gp.body.hand_scale;
        const float fl = gp.body.finger_length_scale;
        const Vec3 l_wr = arm_chain.left[5].c;
        const Vec3 lp = l_wr + Vec3{0.012f, -0.036f, 0.016f} * hs;
        m.add_tapered_limb(l_wr, lp, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(lp, {0.014f * hs, 0.030f * hs, 0.023f * hs}, 6, 8, kSkin, 0.24f, -0.25f, 0.28f);
        for (int fi = 0; fi < 4; ++fi) {
            const float fz = (0.015f - 0.010f * static_cast<float>(fi)) * hs;
            const float flen = (0.050f - 0.003f * std::fabs(static_cast<float>(fi) - 1.3f)) * hs * fl;
            const Vec3 k0 = lp + Vec3{0.005f * hs, -0.024f * hs, fz};
            const Vec3 k1 = k0 + Vec3{0.011f * hs * fl, -flen * 0.56f, 0.004f * hs * fl};
            const Vec3 k2 = k0 + Vec3{0.020f * hs * fl, -flen, 0.001f * hs * fl};
            m.add_tapered_limb(k0, k1, 0.0056f * hs, 0.0046f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, 0.0046f * hs, 0.0032f * hs, 6, kSkin, true);
        }
        const Vec3 rp = r_wr + Vec3{-0.012f, -0.010f, 0.024f} * hs;
        m.add_tapered_limb(r_wr, rp, 0.017f * hs, 0.015f * hs, 8, kSkin, true);
        m.add_ellipsoid(rp, {0.022f * hs, 0.018f * hs, 0.026f * hs}, 6, 8, kSkin);
        for (int fi = 0; fi < 4; ++fi) {
            const float fy = (0.014f - 0.009f * static_cast<float>(fi)) * hs;
            const float flen = 0.044f * hs * fl;
            const Vec3 k0 = rp + Vec3{-0.010f * hs, fy, 0.014f * hs};
            const Vec3 k1 = k0 + Vec3{-flen * 0.52f, 0.0f, flen * 0.30f};
            const Vec3 k2 = k0 + Vec3{-flen * 0.72f, 0.0f, -flen * 0.08f};
            m.add_tapered_limb(k0, k1, 0.0056f * hs, 0.0046f * hs, 6, kSkin, true);
            m.add_tapered_limb(k1, k2, 0.0046f * hs, 0.0032f * hs, 6, kSkin, true);
        }
        bunny_sdf::tag_accessory_range(m, hs_start, 0.16f);
    }

    // 6. Sculpted Anime Head + Pastel Sakura Crown, Bangs & Flowing Idol Twin-Tails (NO bunny ears!)
    const std::size_t head_start = m.vertices.size();
    const float hx = bunny_sdf::spine_x(1.44f);
    const float hz = bunny_sdf::spine_z(1.44f);
    const Vec3 head_c{hx, 1.545f, hz + 0.008f};
    bunny_head::BunnyHeadRecipe hrec{};
    hrec.face_style = BunnyFaceStyle::ProceduralAnime;
    hrec.ear_pose = BunnyEarPose::Upright;
    hrec.skin_color = kSkin;
    hrec.hair_root = kHairRoot;
    hrec.hair_tip = kHairTip;
    bunny_head::append_sculpted_anime_head(m, head_c, hrec);
    // Hair crown cap
    {
        const std::size_t sc = m.vertices.size();
        m.add_ellipsoid({hx, 1.576f, hz - 0.008f}, {0.110f, 0.108f, 0.112f}, 10, 14, kHairRoot);
        m.add_ellipsoid({hx, 1.535f, hz - 0.038f}, {0.104f, 0.090f, 0.090f}, 8, 12, kHairTip);
        for (std::size_t i = sc; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {2.0f, clamp_val((1.68f - m.vertices[i].pos.y) / 0.24f, 0.0f, 1.0f)};
        }
    }
    // Layered Bezier idol bangs & cheek-framing locks
    for (int bi = -3; bi <= 3; ++bi) {
        const float fx = static_cast<float>(bi) * 0.022f;
        const float tip_y = 1.545f + (std::abs(bi) == 1 ? 0.012f : 0.0f) - (std::abs(bi) == 3 ? 0.030f : 0.0f);
        const Vec3 out_h = normalize_safe({fx * 1.4f, 0.25f, 1.0f}, {0.0f, 0.0f, 1.0f});
        bunny_head::add_hair_ribbon(m,
            {hx + fx * 0.85f, 1.660f, hz + 0.034f - std::fabs(fx) * 0.25f},
            {hx + fx * 1.15f, 1.638f, hz + 0.094f - std::fabs(fx) * 0.30f},
            {hx + fx * 1.18f, 1.590f, hz + 0.110f - std::fabs(fx) * 0.30f},
            {hx + fx * 1.05f, tip_y,  hz + 0.106f - std::fabs(fx) * 0.28f},
            out_h, 0.018f, 0.016f, 0.0022f, 0.0052f, 10, kHairRoot, kHairTip);
    }
    // High bouncy sakura idol twin-tails with cyan ribbon ties!
    for (float sx : {-1.0f, 1.0f}) {
        const Vec3 out_s = normalize_safe({sx * 0.90f, 0.10f, 0.35f}, {sx, 0.0f, 0.0f});
        bunny_head::add_hair_ribbon(m,
            {hx + sx * 0.095f, 1.620f, hz - 0.015f},
            {hx + sx * 0.180f, 1.580f, hz - 0.055f},
            {hx + sx * 0.220f, 1.410f, hz - 0.080f},
            {hx + sx * 0.195f, 1.180f, hz - 0.060f},
            out_s, 0.034f, 0.044f, 0.006f, 0.016f, 12, kHairRoot, kHairTip);
        bunny_head::add_hair_ribbon(m,
            {hx + sx * 0.088f, 1.615f, hz + 0.018f},
            {hx + sx * 0.112f, 1.535f, hz + 0.052f},
            {hx + sx * 0.102f, 1.445f, hz + 0.068f},
            {hx + sx * 0.080f, 1.355f, hz + 0.062f},
            out_s, 0.020f, 0.019f, 0.0025f, 0.0055f, 10, kHairRoot, kHairTip);
    }

    // 7. Cute Triangular Neko Cat-Ear Headband (satin & plush pink inner ear, scaled via cat_ear_scale!)
    const std::size_t ear_start = m.vertices.size();
    const float es = mp.cat_ear_scale;
    if (es > 0.04f) {
        for (float sx : {-1.0f, 1.0f}) {
            const Vec3 eroot{hx + sx * 0.072f, 1.665f, hz + 0.010f};
            const Vec3 etip = eroot + Vec3{sx * 0.040f, 0.100f, 0.010f} * es;
            const Vec3 iroot{hx + sx * 0.074f, 1.672f, hz + 0.024f};
            const Vec3 itip = iroot + Vec3{sx * 0.032f, 0.076f, 0.004f} * es;
            m.add_tapered_limb(eroot, etip, 0.034f * es, 0.006f * es, 6, kIdolPink);
            m.add_tapered_limb(iroot, itip, 0.020f * es, 0.004f * es, 6, kIdolWhite);
        }
        for (std::size_t i = ear_start; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {kChSatin, 0.65f};
        }
    }

    // Apply isotropic head rig & overall height scale (no-op at default 1.0/0.0!)
    if (!gp.body.is_default()) {
        bunny_sdf::apply_head_rig_to_range(m, head_start, m.vertices.size(), head_c, rig);
        bunny_sdf::apply_height_scale(m, gp.body.height_scale);
    }
    bunny_head::ensure_outward_ccw_winding(m);
    return m;
}

} // namespace gp::app::comic_con_cosers
