// =============================================================================
// src/app/mega_venues/mega_nightclub.cpp — Procedural Mega Cyber Nightclub Complex
//   Low Verticality (1-2 Levels) + Huge Horizontal Neon Sprawl!
//   MegaA: Atrium Megaclub (9.5m Arena + 2F Wrap-Around VIP Mezzanine)
//   MegaB: Neon Back-Alley & Multi-Wing Complex (Interior-Mapped Cyber Alley)
// =============================================================================

#include "app/mega_venues/interior_mapping.hpp"
#include "app/mega_venues/mega_venue_types.hpp"

#include <cmath>
#include <cstdint>

namespace gp::app::mega_venues {

namespace {

struct NeonPalette {
    Vec4 primary;
    Vec4 secondary;
    Vec4 gold;
    Vec4 beam_a;
    Vec4 beam_b;
};

inline NeonPalette get_neon_palette(uint8_t idx) noexcept {
    if (idx == 1u) {
        return {
            {0.72f, 0.30f, 1.00f, 1.0f}, {1.00f, 0.80f, 0.24f, 1.0f}, {0.98f, 0.84f, 0.32f, 1.0f},
            {0.72f, 0.30f, 1.00f, 0.14f}, {1.00f, 0.78f, 0.26f, 0.13f}
        };
    }
    if (idx == 2u) {
        return {
            {0.62f, 0.98f, 0.22f, 1.0f}, {1.00f, 0.22f, 0.38f, 1.0f}, {0.96f, 0.84f, 0.28f, 1.0f},
            {0.58f, 0.98f, 0.24f, 0.14f}, {1.00f, 0.24f, 0.40f, 0.14f}
        };
    }
    return {
        {0.16f, 0.94f, 1.00f, 1.0f}, {1.00f, 0.22f, 0.72f, 1.0f}, {0.98f, 0.84f, 0.28f, 1.0f},
        {0.16f, 0.94f, 1.00f, 0.14f}, {1.00f, 0.22f, 0.72f, 0.14f}
    };
}

inline void add_dj_stage_and_truss(
    MeshData& op, MeshData& tr, MeshData& sign_m,
    float cx, float z_stage, float ceil_h, const NeonPalette& pal)
{
    const Vec4 dark_m{0.10f, 0.11f, 0.18f, 1.0f};
    const Vec4 steel{0.20f, 0.22f, 0.32f, 1.0f};
    const Vec4 cone{0.16f, 0.18f, 0.24f, 1.0f};

    // Main Elevated DJ Deck & Dual Subwoofer Towers
    op.add_box({cx, 0.55f, z_stage}, {8.2f, 0.55f, 2.2f}, dark_m);
    op.add_box({cx, 1.12f, z_stage - 2.15f}, {8.2f, 0.06f, 0.08f}, pal.primary);
    op.add_box({cx, 1.48f, z_stage - 0.85f}, {2.4f, 0.42f, 0.52f}, {0.14f, 0.15f, 0.24f, 1.0f}); // DJ Console
    op.add_box({cx, 1.92f, z_stage - 0.85f}, {2.45f, 0.04f, 0.56f}, pal.secondary);
    // Twin glowing turntables
    op.add_cylinder_y({cx - 0.85f, 1.94f, z_stage - 0.85f}, 0.26f, 0.26f, 0.05f, 12, pal.primary);
    op.add_cylinder_y({cx + 0.85f, 1.94f, z_stage - 0.85f}, 0.26f, 0.26f, 0.05f, 12, pal.secondary);

    // Subwoofer Speaker Stacks on Left & Right
    for (int side = -1; side <= 1; side += 2) {
        const float sx = cx + static_cast<float>(side) * 6.4f;
        op.add_box({sx, 2.65f, z_stage - 0.4f}, {1.25f, 2.10f, 0.95f}, dark_m);
        for (int w = 0; w < 3; ++w) {
            const float wy = 1.45f + static_cast<float>(w) * 1.15f;
            op.add_cylinder_y({sx, wy, z_stage - 1.38f}, 0.42f, 0.36f, 0.08f, 10, cone);
            op.add_box({sx, wy, z_stage - 1.36f}, {0.58f, 0.04f, 0.04f}, (w % 2 == 0) ? pal.primary : pal.secondary);
        }
    }

    // Giant Glowing DJ Equalizer LED Backdrop Screen (Textured Panel 0!)
    op.add_box({cx, 4.45f, z_stage + 1.55f}, {8.4f, 2.85f, 0.22f}, dark_m);
    add_sign_quad_xy(sign_m, cx - 8.1f, cx + 8.1f, 1.85f, 7.05f, z_stage + 1.30f, true,
                     0.0f, 0.0f, 1024.0f, 340.0f);

    // Overhead Steel Lighting Trusses + Translucent Angled Laser Spotlight Cones!
    const float ty = ceil_h - 1.25f;
    op.add_box({cx, ty, z_stage - 3.5f}, {11.5f, 0.20f, 0.24f}, steel);
    op.add_box({cx, ty, z_stage - 11.5f}, {11.5f, 0.20f, 0.24f}, steel);
    op.add_box({cx - 10.5f, ty, z_stage - 7.5f}, {0.22f, 0.20f, 4.2f}, steel);
    op.add_box({cx + 10.5f, ty, z_stage - 7.5f}, {0.22f, 0.20f, 4.2f}, steel);

    for (int i = -2; i <= 2; ++i) {
        const float lx = cx + static_cast<float>(i) * 4.2f;
        const Vec4 beam_c = (i % 2 == 0) ? pal.beam_a : pal.beam_b;
        const Vec4 lamp_c = (i % 2 == 0) ? pal.primary : pal.secondary;
        op.add_box({lx, ty - 0.25f, z_stage - 3.5f}, {0.22f, 0.16f, 0.22f}, lamp_c);
        // Dramatic translucent volumetric spotlight beam cutting down onto the dancefloor!
        tr.add_tapered_limb({lx, ty - 0.35f, z_stage - 3.5f},
                            {lx * 0.65f, 0.20f, z_stage - 11.2f},
                            0.18f, 1.75f, 8, beam_c, false);
    }
}

inline void add_club_booth_interior(MeshData& op, const MegaRoomRecord& r, const NeonPalette& pal) {
    const float xm = 0.5f * (r.min_x + r.max_x);
    const float zm = 0.5f * (r.min_z + r.max_z);
    const float fy = r.floor_y;
    const float wy = r.ceiling_y - r.floor_y;
    const Vec4 wall_dk{0.12f, 0.11f, 0.20f, 1.0f};
    const Vec4 trim_c = (r.wing_index % 2 == 0) ? pal.primary : pal.secondary;
    const Vec4 velvet{0.46f, 0.12f, 0.34f, 1.0f};

    // Floor, ceiling & glowing neon cove ceiling frame
    op.add_box({xm, fy - 0.08f, zm}, {0.5f * (r.max_x - r.min_x), 0.08f, 0.5f * (r.max_z - r.min_z)}, {0.10f, 0.10f, 0.16f, 1.0f});
    op.add_box({xm, r.ceiling_y + 0.08f, zm}, {0.5f * (r.max_x - r.min_x), 0.08f, 0.5f * (r.max_z - r.min_z)}, {0.08f, 0.08f, 0.14f, 1.0f});
    op.add_box({xm, r.ceiling_y - 0.06f, zm}, {0.42f * (r.max_x - r.min_x), 0.04f, 0.08f}, trim_c);

    // Side & rear booth partitions + open neon archway into corridor/arena
    op.add_box({xm, fy + 0.5f * wy, r.min_z}, {0.5f * (r.max_x - r.min_x), 0.5f * wy, 0.09f}, wall_dk);
    op.add_box({xm, fy + 0.5f * wy, r.max_z}, {0.5f * (r.max_x - r.min_x), 0.5f * wy, 0.09f}, wall_dk);
    op.add_box({r.max_x, fy + 0.5f * wy, zm}, {0.10f, 0.5f * wy, 0.5f * (r.max_z - r.min_z)}, wall_dk);
    add_wall_with_door_z(op, r.min_x, r.min_z, r.max_z, fy, r.ceiling_y, r.door_z, 1.15f, 2.55f, 0.16f, wall_dk, trim_c);

    switch (r.facility) {
        case MegaFacilityKind::RetroArcade: {
            // Glowing neon arcade cabinets along the back wall!
            for (int k = -1; k <= 1; ++k) {
                const float az = zm + static_cast<float>(k) * 1.15f;
                if (az < r.min_z + 0.6f || az > r.max_z - 0.6f) continue;
                op.add_box({r.max_x - 0.55f, fy + 0.92f, az}, {0.42f, 0.92f, 0.36f}, {0.16f, 0.14f, 0.28f, 1.0f});
                op.add_box({r.max_x - 0.98f, fy + 1.24f, az}, {0.04f, 0.28f, 0.30f}, (k % 2 == 0) ? pal.primary : pal.secondary);
                op.add_box({r.max_x - 0.98f, fy + 1.72f, az}, {0.06f, 0.10f, 0.34f}, pal.gold);
            }
            break;
        }
        case MegaFacilityKind::CocktailBar: {
            // Intimate glowing mini-bar & backlit bottle display
            op.add_box({r.max_x - 1.4f, fy + 0.52f, zm}, {0.42f, 0.52f, 1.55f}, {0.18f, 0.16f, 0.28f, 1.0f});
            op.add_box({r.max_x - 1.4f, fy + 1.06f, zm}, {0.48f, 0.04f, 1.62f}, pal.primary);
            for (int b = -2; b <= 2; ++b) {
                op.add_cylinder_y({r.max_x - 0.30f, fy + 1.18f, zm + b * 0.42f}, 0.055f, 0.03f, 0.26f, 6,
                                  (b % 2 == 0) ? pal.secondary : pal.gold);
            }
            break;
        }
        case MegaFacilityKind::NeonPhotoBooth: {
            // Glowing neon ring-light photo arch & cyber backdrop!
            op.add_box({r.max_x - 0.22f, fy + 1.50f, zm}, {0.06f, 1.30f, 1.65f}, {0.26f, 0.10f, 0.42f, 1.0f});
            op.add_box({r.max_x - 0.28f, fy + 2.60f, zm}, {0.08f, 0.08f, 1.72f}, pal.primary);
            op.add_box({r.max_x - 0.28f, fy + 0.24f, zm}, {0.08f, 0.08f, 1.72f}, pal.secondary);
            op.add_cylinder_y({xm - 0.4f, fy + 0.0f, zm}, 0.05f, 0.05f, 1.45f, 6, {0.22f, 0.24f, 0.30f, 1.0f});
            op.add_box({xm - 0.4f, fy + 1.58f, zm}, {0.06f, 0.28f, 0.28f}, pal.primary);
            break;
        }
        case MegaFacilityKind::DjGearRoom: {
            // Flight cases & glowing synth/mixer racks
            op.add_box({r.max_x - 0.9f, fy + 0.48f, zm - 0.8f}, {0.65f, 0.48f, 0.65f}, {0.22f, 0.24f, 0.30f, 1.0f});
            op.add_box({r.max_x - 0.9f, fy + 0.98f, zm - 0.8f}, {0.62f, 0.05f, 0.62f}, pal.primary);
            op.add_box({r.max_x - 0.8f, fy + 0.72f, zm + 0.9f}, {0.42f, 0.72f, 0.55f}, {0.16f, 0.18f, 0.26f, 1.0f});
            op.add_box({r.max_x - 1.24f, fy + 0.95f, zm + 0.9f}, {0.03f, 0.35f, 0.42f}, pal.secondary);
            break;
        }
        case MegaFacilityKind::ChilloutSofa:
        case MegaFacilityKind::ChampagneVip:
        default: {
            // Plush U-shaped velvet VIP sofa + glowing cocktail table + champagne ice bucket!
            op.add_box({r.max_x - 0.55f, fy + 0.38f, zm}, {0.45f, 0.38f, 1.55f}, velvet);
            op.add_box({r.max_x - 0.22f, fy + 0.76f, zm}, {0.14f, 0.42f, 1.55f}, velvet);
            op.add_box({xm + 0.15f, fy + 0.34f, zm}, {0.55f, 0.34f, 0.88f}, {0.16f, 0.16f, 0.24f, 1.0f});
            op.add_box({xm + 0.15f, fy + 0.70f, zm}, {0.58f, 0.04f, 0.92f}, pal.secondary);
            op.add_cylinder_y({xm + 0.15f, fy + 0.74f, zm}, 0.14f, 0.11f, 0.22f, 8, {0.82f, 0.86f, 0.94f, 1.0f});
            op.add_cylinder_y({xm + 0.15f, fy + 0.94f, zm}, 0.04f, 0.025f, 0.24f, 7, pal.gold);
            break;
        }
    }
}

} // namespace

MegaVenueBundle build_mega_nightclub_meshes(const ExteriorVenueSpec& ev) {
    MegaVenueBundle bundle{};
    Pcg32 rng(splitmix64(ev.mega_seed ^ 0xC7BE73E54ULL), 0x4E04D345ULL);
    const NeonPalette pal = get_neon_palette(ev.mega_accent_palette);
    bundle.sky_color = {0.09f, 0.07f, 0.18f};
    bundle.skyline_night_mix = 0.90f;

    const Vec4 floor_dk{0.10f, 0.11f, 0.18f, 1.0f};
    const Vec4 wall_dk{0.12f, 0.13f, 0.22f, 1.0f};
    const Vec4 ceil_dk{0.08f, 0.09f, 0.15f, 1.0f};
    const Vec4 steel{0.20f, 0.22f, 0.32f, 1.0f};
    const Vec4 glass_n{0.32f, 0.86f, 1.00f, 0.20f};

    MegaChunkData ch_arch{};    ch_arch.glossiness = 0.46f;    ch_arch.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_arena{};   ch_arena.glossiness = 0.54f;   ch_arena.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_wings{};   ch_wings.glossiness = 0.40f;   ch_wings.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_beams{};   ch_beams.glossiness = 0.65f;   ch_beams.pass = MegaChunkPass::TranslucentScene;
    MegaChunkData ch_signs{};   ch_signs.glossiness = 0.18f;   ch_signs.pass = MegaChunkPass::TexturedSignage;
    MegaChunkData ch_skyline{}; ch_skyline.glossiness = 0.30f; ch_skyline.pass = MegaChunkPass::InteriorMappingSkyline;

    if (ev.edition == ExteriorEdition::MegaA) {
        // ---------------------------------------------------------------------
        // Nightclub MegaA: ATRIUM MEGACLUB (58m x 54m, 9.5m Dancefloor + 2F VIP Mezzanine)
        // ---------------------------------------------------------------------
        constexpr float kF2 = 3.80f, kH = 9.50f;
        // Entry Foyer & Coat Check (z in [0.06, 8.0])
        ch_arch.mesh.add_box({0.0f, -0.10f, 4.03f}, {10.2f, 0.10f, 4.03f}, floor_dk);
        ch_arch.mesh.add_box({0.0f, 3.68f, 4.03f}, {10.2f, 0.10f, 4.03f}, ceil_dk);
        add_wall_with_door_x(ch_arch.mesh, -10.0f, 10.0f, 0.06f, 0.0f, 3.60f, 0.0f, 0.58f, 2.24f, 0.14f, wall_dk, pal.primary);
        ch_arch.mesh.add_box({-10.0f, 1.80f, 4.03f}, {0.14f, 1.80f, 4.03f}, wall_dk);
        ch_arch.mesh.add_box({ 10.0f, 1.80f, 4.03f}, {0.14f, 1.80f, 4.03f}, wall_dk);
        // Coat-Check Counter + Neon Archway into Arena!
        ch_arch.mesh.add_box({-7.0f, 0.52f, 2.80f}, {2.1f, 0.52f, 1.45f}, {0.16f, 0.14f, 0.26f, 1.0f});
        ch_arch.mesh.add_box({-7.0f, 1.06f, 2.80f}, {2.15f, 0.05f, 1.50f}, pal.secondary);
        add_sign_quad_xy(ch_signs.mesh, -4.6f, 4.6f, 2.45f, 3.55f, 7.82f, true, 0.0f, 340.0f, 512.0f, 540.0f);

        // Main 9.5m Dancefloor Arena Shell (x in [-27, 27], z in [8.0, 44.6])
        ch_arena.mesh.add_box({0.0f, -0.10f, 26.2f}, {27.2f, 0.10f, 18.4f}, floor_dk);
        ch_arena.mesh.add_box({0.0f, kH + 0.12f, 26.2f}, {27.2f, 0.14f, 18.4f}, ceil_dk);
        ch_arena.mesh.add_box({0.0f, 0.5f * kH, 44.6f}, {27.2f, 0.5f * kH, 0.16f}, wall_dk);
        ch_arena.mesh.add_box({-27.0f, 0.5f * kH, 26.2f}, {0.16f, 0.5f * kH, 18.4f}, wall_dk);
        ch_arena.mesh.add_box({ 27.0f, 0.5f * kH, 26.2f}, {0.16f, 0.5f * kH, 18.4f}, wall_dk);
        ch_arena.mesh.add_box({-18.5f, 0.5f * kH, 8.0f}, {8.5f, 0.5f * kH, 0.16f}, wall_dk);
        ch_arena.mesh.add_box({ 18.5f, 0.5f * kH, 8.0f}, {8.5f, 0.5f * kH, 0.16f}, wall_dk);
        ch_arena.mesh.add_box({  0.0f, 6.55f, 8.0f}, {10.0f, 2.95f, 0.16f}, wall_dk);

        // Glowing Checkerboard LED Dancefloor Grid!
        for (int gx = -5; gx <= 5; ++gx) {
            for (int gz = 0; gz < 10; ++gz) {
                const bool lit = ((gx + gz) % 2 == 0);
                const Vec4 tc = lit ? (((gx + gz) % 4 == 0) ? Vec4{0.14f, 0.42f, 0.54f, 1.0f}
                                                            : Vec4{0.44f, 0.14f, 0.36f, 1.0f})
                                    : Vec4{0.09f, 0.10f, 0.17f, 1.0f};
                ch_arena.mesh.add_box({static_cast<float>(gx) * 2.1f, 0.015f, 16.5f + static_cast<float>(gz) * 2.0f},
                                      {0.96f, 0.015f, 0.92f}, tc);
            }
        }

        // Giant DJ Stage + Subwoofer Stacks + Overhead Trusses + Laser Cones!
        add_dj_stage_and_truss(ch_arena.mesh, ch_beams.mesh, ch_signs.mesh, 0.0f, 40.4f, kH, pal);

        // 2F Wrap-Around VIP Mezzanine Balconies + South Sky-Bar Overlook Bridge (y = 3.80)!
        // Cut TRUE rectangular stairwell openings around West & East staircases (ZERO buried stairs!)
        const SlabOpening club_hole_w{-19.05f, -15.55f, 34.15f, 41.45f, 1u};
        const SlabOpening club_hole_e{ 15.55f,  19.05f, 34.15f, 41.45f, 1u};
        const Vec4 mezz_fl{0.14f, 0.14f, 0.24f, 1.0f};
        // Extend outer VIP lounge floor platforms to the outer walls (+-27.0) for lush furnished wings!
        add_slab_with_openings(ch_wings.mesh, -27.0f, -13.2f, 10.0f, 44.4f, kF2, 0.28f, mezz_fl,
                               std::span<const SlabOpening>(&club_hole_w, 1u));
        add_slab_with_openings(ch_wings.mesh,  13.2f,  27.0f, 10.0f, 44.4f, kF2, 0.28f, mezz_fl,
                               std::span<const SlabOpening>(&club_hole_e, 1u));
        ch_wings.mesh.add_box({  0.0f, kF2 - 0.14f, 12.0f}, {13.2f, 0.14f, 2.4f}, mezz_fl);
        // Frame the 3 non-entry edges of both 2F stairwell openings with neon-accented glass guardrails!
        add_stairwell_opening_guardrails(ch_wings.mesh, ch_beams.mesh, club_hole_w, kF2, 1.12f, pal.primary, glass_n);
        add_stairwell_opening_guardrails(ch_wings.mesh, ch_beams.mesh, club_hole_e, kF2, 1.12f, pal.secondary, glass_n);

        // Glowing neon underside trim lining the entire 2F Mezzanine!
        ch_wings.mesh.add_box({-13.2f, kF2 - 0.18f, 27.2f}, {0.06f, 0.06f, 17.2f}, pal.primary);
        ch_wings.mesh.add_box({ 13.2f, kF2 - 0.18f, 27.2f}, {0.06f, 0.06f, 17.2f}, pal.primary);
        ch_wings.mesh.add_box({  0.0f, kF2 - 0.18f, 14.4f}, {13.2f, 0.06f, 0.06f}, pal.secondary);

        // --- Rich Seed-Randomized 2F VIP Mezzanine Furnishing (Zero Empty Dark Boxes!) ---
        const Vec4 velvet_a{0.44f, 0.11f, 0.34f, 1.0f};
        const Vec4 velvet_b{0.18f, 0.14f, 0.42f, 1.0f};
        const Vec4 rope_red{0.82f, 0.14f, 0.26f, 1.0f};
        const Vec4 dark_c{0.14f, 0.15f, 0.24f, 1.0f};

        for (int side = -1; side <= 1; side += 2) {
            const float sx = static_cast<float>(side);
            const Vec4 accent = (side < 0) ? pal.primary : pal.secondary;
            const Vec4 accent2 = (side < 0) ? pal.secondary : pal.primary;
            const float wall_x = sx * 26.75f;
            const float lounge_x = sx * 23.4f;
            const float walkway_x = sx * 15.2f;

            // Overhead steel lighting truss spanning each 2F wing + angled volumetric spotlights!
            ch_wings.mesh.add_box({sx * 20.5f, kH - 1.25f, 26.0f}, {0.22f, 0.22f, 16.5f}, steel);
            for (float tz = 14.0f; tz <= 38.0f; tz += 6.0f) {
                ch_wings.mesh.add_box({sx * 20.5f, kH - 1.50f, tz}, {0.26f, 0.18f, 0.26f}, accent);
                ch_beams.mesh.add_tapered_limb({sx * 20.5f, kH - 1.58f, tz},
                                               {sx * 23.2f, kF2 + 0.15f, tz},
                                               0.14f, 1.25f, 7, (side < 0) ? pal.beam_a : pal.beam_b, false);
            }

            // 4 Seed-Randomized VIP Lounge / Arcade / Cocktail Side-Bar Bays per Wing (z = 13..31)!
            for (int bay = 0; bay < 4; ++bay) {
                const float bz = 13.5f + static_cast<float>(bay) * 5.8f;
                const uint32_t kind = rng.next_bounded(3u); // 0=VIP Booth, 1=Retro Arcade Corner, 2=Mini Neon Bar

                // Framed glowing neon art poster + vertical LED strip on the outer wall!
                ch_wings.mesh.add_box({wall_x, kF2 + 2.35f, bz}, {0.06f, 1.10f, 1.85f}, {0.16f, 0.12f, 0.28f, 1.0f});
                ch_wings.mesh.add_box({wall_x - sx * 0.05f, kF2 + 2.35f, bz}, {0.03f, 0.94f, 1.65f},
                                      (bay % 2 == 0) ? accent : accent2);
                ch_wings.mesh.add_box({wall_x - sx * 0.08f, kF2 + 2.35f, bz}, {0.02f, 0.45f, 0.92f}, pal.gold);
                ch_wings.mesh.add_box({wall_x - sx * 0.04f, kF2 + 2.6f, bz - 2.6f}, {0.06f, 2.2f, 0.10f}, accent);

                if (kind == 0u) {
                    // Plush U-Shaped Velvet VIP Sofa Booth + Glowing Cocktail Table + Bottles/Ice Bucket + Velvet Ropes!
                    const Vec4 vcol = (bay % 2 == 0) ? velvet_a : velvet_b;
                    ch_wings.mesh.add_box({sx * 25.4f, kF2 + 0.36f, bz}, {0.65f, 0.36f, 2.10f}, vcol);
                    ch_wings.mesh.add_box({sx * 26.1f, kF2 + 0.78f, bz}, {0.18f, 0.44f, 2.10f}, vcol);
                    ch_wings.mesh.add_box({sx * 23.8f, kF2 + 0.36f, bz - 1.85f}, {1.65f, 0.36f, 0.48f}, vcol);
                    ch_wings.mesh.add_box({sx * 23.8f, kF2 + 0.36f, bz + 1.85f}, {1.65f, 0.36f, 0.48f}, vcol);
                    // Glowing cocktail table with silver champagne ice bucket, gold bottle & neon glasses!
                    ch_wings.mesh.add_box({lounge_x, kF2 + 0.32f, bz}, {0.68f, 0.32f, 1.05f}, dark_c);
                    ch_wings.mesh.add_box({lounge_x, kF2 + 0.66f, bz}, {0.72f, 0.04f, 1.10f}, accent);
                    ch_wings.mesh.add_cylinder_y({lounge_x, kF2 + 0.70f, bz}, 0.14f, 0.11f, 0.24f, 8, {0.86f, 0.88f, 0.96f, 1.0f});
                    ch_wings.mesh.add_cylinder_y({lounge_x, kF2 + 0.90f, bz}, 0.045f, 0.025f, 0.28f, 7, pal.gold);
                    ch_wings.mesh.add_cylinder_y({lounge_x - sx * 0.25f, kF2 + 0.70f, bz - 0.42f}, 0.045f, 0.03f, 0.14f, 6, accent2);
                    ch_wings.mesh.add_cylinder_y({lounge_x - sx * 0.25f, kF2 + 0.70f, bz + 0.42f}, 0.045f, 0.03f, 0.14f, 6, pal.primary);
                    // Brass stanchions & velvet rope flanking VIP booth entry!
                    for (float rz : {bz - 1.45f, bz + 1.45f}) {
                        ch_wings.mesh.add_cylinder_y({sx * 20.6f, kF2, rz}, 0.12f, 0.04f, 0.95f, 6, pal.gold);
                        ch_wings.mesh.add_ellipsoid({sx * 20.6f, kF2 + 0.98f, rz}, {0.06f, 0.06f, 0.06f}, 4, 6, pal.gold);
                    }
                    ch_wings.mesh.add_box({sx * 20.6f, kF2 + 0.72f, bz - 0.85f}, {0.03f, 0.035f, 0.58f}, rope_red);
                } else if (kind == 1u) {
                    // Retro Glowing Arcade Cabinet Trio + High Stools!
                    for (int a = -1; a <= 1; ++a) {
                        const float az = bz + static_cast<float>(a) * 1.25f;
                        ch_wings.mesh.add_box({sx * 25.4f, kF2 + 0.96f, az}, {0.58f, 0.96f, 0.46f}, dark_c);
                        ch_wings.mesh.add_box({sx * 24.80f, kF2 + 1.26f, az}, {0.04f, 0.30f, 0.36f}, (a % 2 == 0) ? accent : accent2);
                        ch_wings.mesh.add_box({sx * 24.80f, kF2 + 1.76f, az}, {0.06f, 0.11f, 0.40f}, pal.gold);
                        ch_wings.mesh.add_cylinder_y({sx * 23.6f, kF2, az}, 0.18f, 0.05f, 0.68f, 6, steel);
                        ch_wings.mesh.add_cylinder_y({sx * 23.6f, kF2 + 0.68f, az}, 0.22f, 0.22f, 0.06f, 8, velvet_a);
                    }
                } else {
                    // Stocked 2F Side Neon Bar Counter + Barstools + Lit Multi-Tier Bottle Shelf!
                    ch_wings.mesh.add_box({sx * 23.4f, kF2 + 0.54f, bz}, {0.55f, 0.54f, 2.05f}, dark_c);
                    ch_wings.mesh.add_box({sx * 23.4f, kF2 + 1.10f, bz}, {0.62f, 0.045f, 2.12f}, accent);
                    ch_wings.mesh.add_box({sx * 26.2f, kF2 + 1.25f, bz}, {0.32f, 0.95f, 2.05f}, {0.10f, 0.10f, 0.18f, 1.0f});
                    for (int b = -3; b <= 3; ++b) {
                        const float bzp = bz + static_cast<float>(b) * 0.48f;
                        ch_wings.mesh.add_cylinder_y({sx * 25.95f, kF2 + 1.15f, bzp}, 0.055f, 0.03f, 0.26f, 6, (b % 2 == 0) ? pal.primary : pal.gold);
                        ch_wings.mesh.add_cylinder_y({sx * 25.95f, kF2 + 1.65f, bzp}, 0.055f, 0.03f, 0.26f, 6, (b % 2 == 0) ? pal.secondary : pal.primary);
                    }
                    for (int s = -1; s <= 1; ++s) {
                        const float szp = bz + static_cast<float>(s) * 1.10f;
                        ch_wings.mesh.add_cylinder_y({sx * 22.1f, kF2, szp}, 0.16f, 0.045f, 0.76f, 6, steel);
                        ch_wings.mesh.add_cylinder_y({sx * 22.1f, kF2 + 0.76f, szp}, 0.22f, 0.22f, 0.06f, 8, velvet_b);
                    }
                }

                // Walkway cocktail high-top table near the glass balcony overlook (leaving wide clear path!)
                if (bay < 3) {
                    ch_wings.mesh.add_cylinder_y({walkway_x, kF2, bz + 2.2f}, 0.28f, 0.08f, 0.96f, 8, dark_c);
                    ch_wings.mesh.add_cylinder_y({walkway_x, kF2 + 0.96f, bz + 2.2f}, 0.46f, 0.46f, 0.045f, 10, accent);
                    ch_wings.mesh.add_cylinder_y({walkway_x - sx * 0.14f, kF2 + 1.01f, bz + 2.1f}, 0.04f, 0.025f, 0.16f, 6, pal.gold);
                    ch_wings.mesh.add_cylinder_y({walkway_x + sx * 0.14f, kF2 + 1.01f, bz + 2.3f}, 0.045f, 0.03f, 0.14f, 6, accent2);
                }
            }

            // North End 2F Speaker Stack & DJ Overlook Lounge Sofa (z = 42.8, behind stair arrival!)
            ch_wings.mesh.add_box({sx * 24.8f, kF2 + 1.35f, 43.2f}, {1.05f, 1.35f, 0.85f}, {0.10f, 0.11f, 0.18f, 1.0f});
            ch_wings.mesh.add_box({sx * 24.8f, kF2 + 2.05f, 42.32f}, {0.72f, 0.06f, 0.04f}, accent);
            ch_wings.mesh.add_box({sx * 24.8f, kF2 + 1.15f, 42.32f}, {0.72f, 0.06f, 0.04f}, accent2);
        }

        // Glass balustrades along 2F Mezzanine overlooking the dancefloor
        add_glass_railing_z(ch_wings.mesh, ch_beams.mesh, -13.25f, kF2, 14.4f, 44.2f, 1.12f, steel, glass_n);
        add_glass_railing_z(ch_wings.mesh, ch_beams.mesh,  13.25f, kF2, 14.4f, 44.2f, 1.12f, steel, glass_n);
        add_glass_railing_x(ch_wings.mesh, ch_beams.mesh, -13.25f, 13.25f, kF2, 14.38f, 1.12f, steel, glass_n);

        // Stocked 2F South Sky-Bar Counter + Barstools + Backlit Liquor Shelf + Overhead Glass Rack + Sign!
        ch_wings.mesh.add_box({0.0f, kF2 + 0.54f, 10.75f}, {3.5f, 0.54f, 0.58f}, {0.18f, 0.16f, 0.30f, 1.0f});
        ch_wings.mesh.add_box({0.0f, kF2 + 1.10f, 10.75f}, {3.6f, 0.045f, 0.64f}, pal.gold);
        // 5 Barstools facing Sky-Bar
        for (int s = -2; s <= 2; ++s) {
            const float bx = static_cast<float>(s) * 1.25f;
            ch_wings.mesh.add_cylinder_y({bx, kF2, 11.78f}, 0.18f, 0.05f, 0.74f, 6, steel);
            ch_wings.mesh.add_cylinder_y({bx, kF2 + 0.74f, 11.78f}, 0.22f, 0.22f, 0.06f, 8, velvet_a);
        }
        // Backlit multi-tier bottle wall behind Sky-Bar (z = 8.95) & overhead neon canopy frame
        ch_wings.mesh.add_box({0.0f, kF2 + 1.25f, 8.85f}, {3.8f, 1.05f, 0.28f}, {0.10f, 0.10f, 0.18f, 1.0f});
        for (int b = -5; b <= 5; ++b) {
            const float bx = static_cast<float>(b) * 0.62f;
            ch_wings.mesh.add_cylinder_y({bx, kF2 + 1.12f, 9.05f}, 0.055f, 0.03f, 0.28f, 6, (b % 2 == 0) ? pal.primary : pal.gold);
            ch_wings.mesh.add_cylinder_y({bx, kF2 + 1.66f, 9.05f}, 0.055f, 0.03f, 0.28f, 6, (b % 2 == 0) ? pal.secondary : pal.primary);
        }
        ch_wings.mesh.add_box({0.0f, kF2 + 2.72f, 10.75f}, {3.7f, 0.08f, 0.72f}, steel);
        ch_wings.mesh.add_box({0.0f, kF2 + 2.66f, 11.45f}, {3.7f, 0.04f, 0.04f}, pal.primary);
        add_sign_quad_xy(ch_signs.mesh, -4.4f, 4.4f, kF2 + 2.95f, kF2 + 4.35f, 8.22f, false, 0.0f, 540.0f, 512.0f, 760.0f);

        // West 1F Long Illuminated Cocktail Bar + Retro Arcade Hall!
        ch_wings.mesh.add_box({-23.8f, 0.54f, 20.5f}, {1.85f, 0.54f, 7.4f}, {0.16f, 0.16f, 0.28f, 1.0f});
        ch_wings.mesh.add_box({-23.8f, 1.10f, 20.5f}, {1.95f, 0.05f, 7.5f}, pal.primary);
        for (int b = 0; b < 10; ++b) {
            const float bz = 14.0f + static_cast<float>(b) * 1.4f;
            ch_wings.mesh.add_cylinder_y({-26.4f, 1.25f, bz}, 0.07f, 0.04f, 0.32f, 6, (b % 2 == 0) ? pal.secondary : pal.gold);
        }
        // Retro Arcade Row on West North End
        for (int a = 0; a < 5; ++a) {
            const float az = 30.8f + static_cast<float>(a) * 1.35f;
            ch_wings.mesh.add_box({-25.0f, 0.92f, az}, {0.55f, 0.92f, 0.48f}, {0.16f, 0.14f, 0.28f, 1.0f});
            ch_wings.mesh.add_box({-24.42f, 1.25f, az}, {0.04f, 0.30f, 0.38f}, (a % 2 == 0) ? pal.primary : pal.secondary);
        }
        add_sign_quad_zy(ch_signs.mesh, -26.75f, 16.0f, 25.0f, 1.80f, 3.30f, true, 512.0f, 340.0f, 1024.0f, 540.0f);
    } else {
        // ---------------------------------------------------------------------
        // Nightclub MegaB: NEON BACK-ALLEY & MULTI-WING COMPLEX (62m x 56m)
        //   Rain-slicked Open-Sky Neon Alley flanked by Interior-Mapped Cyber Towers!
        // ---------------------------------------------------------------------
        constexpr float kDeck = 3.40f, kH = 8.60f;
        // Open-Night Sky Dome above the Neon Back-Alley
        const Vec4 night_lo{0.10f, 0.07f, 0.20f, 1.0f}, night_hi{0.04f, 0.03f, 0.10f, 1.0f};
        ch_arch.mesh.add_quad({-130.0f, 68.0f, -40.0f}, {130.0f, 68.0f, -40.0f}, {130.0f, 68.0f, 140.0f}, {-130.0f, 68.0f, 140.0f}, night_hi);
        ch_arch.mesh.add_quad({ 130.0f, -2.0f, 140.0f}, {-130.0f, -2.0f, 140.0f}, {-130.0f, 68.0f, 140.0f}, {130.0f, 68.0f, 140.0f}, night_lo);

        // Entry Foyer (z in [0.06, 7.0])
        ch_arch.mesh.add_box({0.0f, -0.10f, 3.53f}, {8.2f, 0.10f, 3.53f}, floor_dk);
        ch_arch.mesh.add_box({0.0f, 3.58f, 3.53f}, {8.2f, 0.10f, 3.53f}, ceil_dk);
        add_wall_with_door_x(ch_arch.mesh, -8.0f, 8.0f, 0.06f, 0.0f, 3.50f, 0.0f, 0.58f, 2.24f, 0.14f, wall_dk, pal.primary);
        add_sign_quad_xy(ch_signs.mesh, -4.4f, 4.4f, 2.45f, 3.50f, 6.84f, true, 512.0f, 540.0f, 1024.0f, 760.0f);

        // Wet Asphalt Neon Back-Alley Floor (z in [7.0, 26.5], open to night sky!)
        ch_arch.mesh.add_box({0.0f, -0.10f, 16.75f}, {9.2f, 0.10f, 9.75f}, {0.07f, 0.08f, 0.13f, 1.0f});
        // Glowing neon curb stripes, reflective wet neon lane strips, vertical blade signs & alley vending machines
        ch_arch.mesh.add_box({-8.7f, 0.04f, 16.75f}, {0.14f, 0.04f, 9.5f}, pal.primary);
        ch_arch.mesh.add_box({ 8.7f, 0.04f, 16.75f}, {0.14f, 0.04f, 9.5f}, pal.secondary);
        ch_arch.mesh.add_box({-3.6f, 0.012f, 16.75f}, {0.10f, 0.012f, 8.8f}, {pal.primary.x * 0.45f, pal.primary.y * 0.45f, pal.primary.z * 0.45f, 1.0f});
        ch_arch.mesh.add_box({ 3.6f, 0.012f, 16.75f}, {0.10f, 0.012f, 8.8f}, {pal.secondary.x * 0.45f, pal.secondary.y * 0.45f, pal.secondary.z * 0.45f, 1.0f});
        for (float bz : {11.0f, 16.5f, 22.0f}) {
            ch_arch.mesh.add_box({-8.4f, 3.2f, bz}, {0.55f, 1.15f, 0.10f}, {0.12f, 0.10f, 0.24f, 1.0f});
            ch_arch.mesh.add_box({-8.4f, 3.2f, bz - 0.06f}, {0.48f, 1.05f, 0.03f}, pal.primary);
            ch_arch.mesh.add_box({ 8.4f, 3.2f, bz}, {0.55f, 1.15f, 0.10f}, {0.12f, 0.10f, 0.24f, 1.0f});
            ch_arch.mesh.add_box({ 8.4f, 3.2f, bz - 0.06f}, {0.48f, 1.05f, 0.03f}, pal.secondary);
        }
        ch_arch.mesh.add_box({-7.7f, 1.05f, 16.0f}, {0.82f, 1.05f, 1.85f}, {0.18f, 0.22f, 0.36f, 1.0f});
        ch_arch.mesh.add_box({-6.86f, 1.25f, 16.0f}, {0.04f, 0.65f, 1.45f}, pal.primary);
        // Overhead Neon Alley Gantry Sign!
        ch_arch.mesh.add_box({0.0f, 4.85f, 16.5f}, {9.2f, 0.16f, 0.18f}, steel);
        add_sign_quad_xy(ch_signs.mesh, -4.8f, 4.8f, 4.10f, 5.45f, 16.28f, true, 0.0f, 340.0f, 512.0f, 540.0f);

        // West Arcade & Cocktail Bar Wing (x in [-28, -9], z in [8.0, 28.0])
        ch_wings.mesh.add_box({-18.5f, -0.10f, 18.0f}, {9.5f, 0.10f, 10.0f}, floor_dk);
        ch_wings.mesh.add_box({-18.5f, 3.88f, 18.0f}, {9.5f, 0.10f, 10.0f}, ceil_dk);
        ch_wings.mesh.add_box({-28.0f, 1.90f, 18.0f}, {0.16f, 1.90f, 10.0f}, wall_dk);
        ch_wings.mesh.add_box({-24.9f, 0.54f, 17.5f}, {1.85f, 0.54f, 6.8f}, {0.16f, 0.16f, 0.28f, 1.0f});
        ch_wings.mesh.add_box({-24.9f, 1.10f, 17.5f}, {1.95f, 0.05f, 6.9f}, pal.secondary);
        ch_wings.mesh.add_box({-16.0f, 0.90f, 17.0f}, {1.65f, 0.90f, 4.8f}, {0.14f, 0.15f, 0.26f, 1.0f});
        ch_wings.mesh.add_box({-16.0f, 1.82f, 17.0f}, {1.70f, 0.06f, 4.85f}, pal.primary);
        add_sign_quad_zy(ch_signs.mesh, -27.78f, 13.0f, 22.0f, 1.85f, 3.35f, true, 512.0f, 340.0f, 1024.0f, 540.0f);

        // East VIP Corridor Spine (x in [9, 14.2], z in [8.0, 28.0])
        ch_wings.mesh.add_box({11.6f, -0.10f, 18.0f}, {2.6f, 0.10f, 10.0f}, floor_dk);
        ch_wings.mesh.add_box({11.6f, 3.68f, 18.0f}, {2.6f, 0.10f, 10.0f}, ceil_dk);

        // North Underground Rave Hall & Main DJ Arena (x in [-24, 24], z in [26.5, 52.0], H = 8.6m)
        ch_arena.mesh.add_box({0.0f, -0.10f, 39.25f}, {24.2f, 0.10f, 12.75f}, floor_dk);
        ch_arena.mesh.add_box({0.0f, kH + 0.12f, 39.25f}, {24.2f, 0.14f, 12.75f}, ceil_dk);
        ch_arena.mesh.add_box({0.0f, 0.5f * kH, 52.0f}, {24.2f, 0.5f * kH, 0.16f}, wall_dk);
        ch_arena.mesh.add_box({-24.0f, 0.5f * kH, 39.25f}, {0.16f, 0.5f * kH, 12.75f}, wall_dk);
        ch_arena.mesh.add_box({ 24.0f, 0.5f * kH, 39.25f}, {0.16f, 0.5f * kH, 12.75f}, wall_dk);
        add_dj_stage_and_truss(ch_arena.mesh, ch_beams.mesh, ch_signs.mesh, 0.0f, 49.4f, kH, pal);

        // Elevated VIP DJ Overlook Deck (y = 3.40m) on West Flank of Rave Hall — richly furnished!
        ch_wings.mesh.add_box({-18.3f, kDeck - 0.14f, 41.6f}, {5.3f, 0.14f, 6.4f}, {0.16f, 0.14f, 0.26f, 1.0f});
        ch_wings.mesh.add_box({-13.0f, kDeck - 0.18f, 41.6f}, {0.06f, 0.06f, 6.4f}, pal.gold);
        add_glass_railing_z(ch_wings.mesh, ch_beams.mesh, -13.05f, kDeck, 35.2f, 48.0f, 1.12f, steel, glass_n);
        add_glass_railing_x(ch_wings.mesh, ch_beams.mesh, -18.75f, -13.05f, kDeck, 35.25f, 1.12f, steel, glass_n);
        add_glass_railing_x(ch_wings.mesh, ch_beams.mesh, -23.55f, -13.05f, kDeck, 47.95f, 1.12f, steel, glass_n);
        // VIP Deck Velvet Sofa, Glowing Champagne Table, Speaker Stack & Overhead Truss Spotlight
        ch_wings.mesh.add_box({-22.4f, kDeck + 0.38f, 42.0f}, {0.65f, 0.38f, 2.8f}, {0.44f, 0.12f, 0.34f, 1.0f});
        ch_wings.mesh.add_box({-23.1f, kDeck + 0.80f, 42.0f}, {0.18f, 0.44f, 2.8f}, {0.44f, 0.12f, 0.34f, 1.0f});
        ch_wings.mesh.add_box({-20.0f, kDeck + 0.34f, 42.0f}, {0.72f, 0.34f, 1.35f}, {0.14f, 0.15f, 0.24f, 1.0f});
        ch_wings.mesh.add_box({-20.0f, kDeck + 0.70f, 42.0f}, {0.76f, 0.04f, 1.40f}, pal.primary);
        ch_wings.mesh.add_cylinder_y({-20.0f, kDeck + 0.74f, 42.0f}, 0.14f, 0.11f, 0.24f, 8, {0.86f, 0.88f, 0.96f, 1.0f});
        ch_wings.mesh.add_cylinder_y({-20.0f, kDeck + 0.94f, 42.0f}, 0.045f, 0.025f, 0.26f, 7, pal.gold);
        ch_wings.mesh.add_box({-22.6f, kDeck + 1.25f, 46.8f}, {0.85f, 1.25f, 0.75f}, {0.10f, 0.11f, 0.18f, 1.0f});
        ch_wings.mesh.add_box({-18.5f, kH - 1.15f, 41.6f}, {0.22f, 0.22f, 5.8f}, steel);
        ch_beams.mesh.add_tapered_limb({-18.5f, kH - 1.35f, 42.0f}, {-20.0f, kDeck + 0.4f, 42.0f}, 0.14f, 1.15f, 7, pal.beam_a, false);
        add_sign_quad_zy(ch_signs.mesh, -23.75f, 38.0f, 45.2f, kDeck + 1.4f, kDeck + 3.0f, true, 0.0f, 540.0f, 512.0f, 760.0f);
    }

    // Walkable Neon Staircases (exact 1:1 StairRamp match!)
    for (uint8_t si = 0u; si < ev.stair_count; ++si) {
        add_staircase_mesh(ch_wings.mesh, ev.stairs[si], 18,
                           {0.16f, 0.17f, 0.28f, 1.0f}, {0.10f, 0.10f, 0.18f, 1.0f},
                           steel, pal.primary, true, pal.secondary);
    }

    // All Seed-Driven Procedural Nightlife VIP / Karaoke / Arcade / Photo Booths!
    for (uint8_t ri = 0u; ri < ev.room_count; ++ri) {
        add_club_booth_interior(ch_wings.mesh, ev.rooms[ri], pal);
    }

    // Looming Cyberpunk Interior-Mapped Skyline Towers!
    append_nightclub_neon_skyline(ch_skyline.mesh, ev.mega_seed, ev.edition);

    bundle.chunks.push_back(std::move(ch_arch));
    bundle.chunks.push_back(std::move(ch_arena));
    bundle.chunks.push_back(std::move(ch_wings));
    bundle.chunks.push_back(std::move(ch_beams));
    bundle.chunks.push_back(std::move(ch_signs));
    bundle.chunks.push_back(std::move(ch_skyline));
    bundle.finalize_all();
    return bundle;
}

} // namespace gp::app::mega_venues
