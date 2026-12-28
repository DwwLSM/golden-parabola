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

#include <cmath>
#include <cstdint>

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
//    Reuses the verified sculpted SDF body + 512x512 anime face + satin cloth!
// =============================================================================
[[nodiscard]] inline MeshData build_coser_neko_idol(const CharacterBuildContext& ctx) {
    const bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    MeshData m = ctx.cached_sdf_base
        ? *ctx.cached_sdf_base
        : bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);

    // Retag lower legs on SDF body to bare skin (uv.y = 0.95 disables fishnets below y=1.0!)
    // and paint upper bodice in sparkling strawberry-pink & cyan idol satin (channel 3.95!)
    const Vec4 kSkin{0.975f, 0.855f, 0.780f, 1.0f};
    const Vec4 kIdolPink{0.98f, 0.34f, 0.66f, 1.0f};
    const Vec4 kIdolCyan{0.22f, 0.86f, 0.98f, 1.0f};
    const Vec4 kIdolWhite{0.98f, 0.98f, 1.00f, 1.0f};
    const Vec4 kGold{0.98f, 0.82f, 0.24f, 1.0f};
    const Vec4 kHairRoot{1.00f, 0.74f, 0.86f, 1.0f}; // Pastel sakura-blonde idol hair!
    const Vec4 kHairTip{0.84f, 0.44f, 0.72f, 1.0f};

    for (auto& v : m.vertices) {
        if (v.uv.x > 0.5f && v.uv.x <= 1.5f) {
            const float y = v.pos.y;
            if (y < 0.95f) {
                v.color = kSkin;
                v.uv = {1.0f, 0.95f}; // Bare skin legs (no fishnets)
            } else if (y >= 1.06f && y <= 1.27f && v.uv.y < 0.45f) {
                // Idol corset bodice routed to satin cloth channel (3.95)
                v.color = (y > 1.16f) ? kIdolPink : kIdolWhite;
                v.uv = {3.95f, 0.78f};
            } else {
                v.color = kSkin;
            }
        }
    }

    // Layered Starlight Idol Ruffled Stage Skirt (satin cloth channel uv.x = 3.95!)
    auto add_satin_skirt = [&](float y0, float y1, float r0, float r1, Vec4 col, Vec4 trim, float wamp) {
        const std::size_t start = m.vertices.size();
        detail::add_frilled_skirt(m, y0, y1, r0, r1, 28, col, trim, wamp, 12);
        for (std::size_t i = start; i < m.vertices.size(); ++i) {
            m.vertices[i].uv = {3.95f, 0.76f};
        }
    };
    const float sx_w = bunny_sdf::spine_x(0.95f);
    const float sz_w = bunny_sdf::spine_z(0.95f);
    const std::size_t sk_start = m.vertices.size();
    add_satin_skirt(0.68f, 1.02f, 0.30f, 0.135f, kIdolCyan, kIdolWhite, 0.024f);
    add_satin_skirt(0.78f, 1.04f, 0.25f, 0.130f, kIdolPink, kGold, 0.022f);
    for (std::size_t i = sk_start; i < m.vertices.size(); ++i) {
        m.vertices[i].pos.x += sx_w;
        m.vertices[i].pos.z += sz_w;
    }

    // Idol waist ribbon bow + cyan/white knee-high idol boots grounded at y = 0.0m + glowing stage microphone!
    const std::size_t acc_start = m.vertices.size();
    m.add_box({sx_w, 1.04f, sz_w + 0.115f}, {0.08f, 0.045f, 0.03f}, kIdolCyan);
    m.add_box({sx_w, 1.04f, sz_w + 0.135f}, {0.028f, 0.028f, 0.02f}, kGold);
    // Grounded cyan & white idol stage boots covering SDF ankles down to y = 0.0f
    const float bx_l = bunny_sdf::spine_x(0.08f) - 0.078f;
    const float bx_r = bunny_sdf::spine_x(0.08f) + 0.082f;
    const float bz_f = bunny_sdf::spine_z(0.08f) + 0.008f;
    for (float bx : {bx_l, bx_r}) {
        m.add_box({bx, 0.022f, bz_f + 0.032f}, {0.044f, 0.022f, 0.095f}, kIdolWhite); // Platform sole (y = 0.0!)
        m.add_box({bx, 0.062f, bz_f + 0.026f}, {0.042f, 0.028f, 0.086f}, kIdolCyan);  // Boot toe box
        m.add_cylinder_y({bx, 0.045f, bz_f - 0.004f}, 0.042f, 0.052f, 0.34f, 12, kIdolCyan); // Boot shaft
        m.add_cylinder_y({bx, 0.375f, bz_f - 0.004f}, 0.056f, 0.056f, 0.026f, 12, kIdolWhite); // Top cuff trim
        m.add_box({bx, 0.375f, bz_f + 0.050f}, {0.022f, 0.014f, 0.014f}, kGold); // Boot buckle!
    }
    // Stage Microphone held by right hand!
    m.add_tapered_limb({0.25f, 1.06f, 0.18f}, {0.21f, 1.24f, 0.24f}, 0.014f, 0.016f, 8, {0.18f, 0.20f, 0.26f, 1.0f});
    m.add_ellipsoid({0.205f, 1.27f, 0.25f}, {0.026f, 0.032f, 0.026f}, 6, 8, kIdolCyan);
    for (std::size_t i = acc_start; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {0.0f, 0.75f};
    }

    // Sculpted Anime Head + Pastel Sakura Crown, Bangs & Flowing Idol Twin-Tails (NO bunny ears!)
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

    // Cute Triangular Neko Cat-Ear Headband (satin & plush pink inner ear!)
    const std::size_t ear_start = m.vertices.size();
    for (float sx : {-1.0f, 1.0f}) {
        m.add_tapered_limb({hx + sx * 0.072f, 1.665f, hz + 0.010f},
                           {hx + sx * 0.112f, 1.765f, hz + 0.020f}, 0.034f, 0.006f, 6, kIdolPink);
        m.add_tapered_limb({hx + sx * 0.074f, 1.672f, hz + 0.024f},
                           {hx + sx * 0.106f, 1.748f, hz + 0.028f}, 0.020f, 0.004f, 6, kIdolWhite);
    }
    for (std::size_t i = ear_start; i < m.vertices.size(); ++i) {
        m.vertices[i].uv = {3.95f, 0.65f};
    }
    return m;
}

} // namespace gp::app::comic_con_cosers
