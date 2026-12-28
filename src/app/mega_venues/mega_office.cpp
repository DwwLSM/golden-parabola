// =============================================================================
// src/app/mega_venues/mega_office.cpp — Procedural Mega Institutional Office Tower
//   Vertical Multi-Story Complex (1F + 2F + 3F + 11.4m Rooftop Observation Deck)
//   Surrounded by 360-Degree Interior-Mapped Urban Skyscraper City Skyline!
//   MegaA: Central-Core Office Tower | MegaB: Bureaucratic Atrium Wing Complex
// =============================================================================

#include "app/mega_venues/interior_mapping.hpp"
#include "app/mega_venues/mega_venue_types.hpp"

#include <cmath>
#include <cstdint>

namespace gp::app::mega_venues {

namespace {

inline void add_office_sky_backdrop(MeshData& m, uint8_t mood) {
    Vec4 sky_lo{0.18f, 0.28f, 0.48f, 1.0f}, sky_hi{0.06f, 0.09f, 0.22f, 1.0f};
    if (mood == 1u) {
        sky_lo = {0.96f, 0.54f, 0.32f, 1.0f};
        sky_hi = {0.22f, 0.24f, 0.52f, 1.0f};
    } else if (mood == 2u) {
        sky_lo = {0.66f, 0.84f, 0.98f, 1.0f};
        sky_hi = {0.30f, 0.58f, 0.92f, 1.0f};
    }
    const float R = 215.0f;
    const float yb = -5.0f, ym = 42.0f, yt = 148.0f;
    auto wall = [&](Vec3 a, Vec3 b) {
        m.add_quad({a.x, yb, a.z}, {b.x, yb, b.z}, {b.x, ym, b.z}, {a.x, ym, a.z}, sky_lo);
        m.add_quad({a.x, ym, a.z}, {b.x, ym, b.z}, {b.x, yt, b.z}, {a.x, yt, a.z}, sky_hi);
    };
    wall({ R, 0.0f,  R + 20.0f}, {-R, 0.0f,  R + 20.0f});
    wall({-R, 0.0f, -R + 20.0f}, { R, 0.0f, -R + 20.0f});
    wall({-R, 0.0f,  R + 20.0f}, {-R, 0.0f, -R + 20.0f});
    wall({ R, 0.0f, -R + 20.0f}, { R, 0.0f,  R + 20.0f});
    m.add_quad({-R, yt, -R + 20.0f}, {R, yt, -R + 20.0f}, {R, yt, R + 20.0f}, {-R, yt, R + 20.0f}, sky_hi);
}

inline void add_curtain_wall_x(MeshData& op, MeshData& tr, float x0, float x1, float z, float y0, float y1,
                               Vec4 mullion_c, Vec4 glass_c, float bay = 4.0f)
{
    const float xm = 0.5f * (x0 + x1);
    const float hw = 0.5f * (x1 - x0);
    const float h = y1 - y0;
    op.add_box({xm, y0 + 0.14f, z}, {hw, 0.14f, 0.12f}, mullion_c); // Low spandrel sill
    op.add_box({xm, y1 - 0.12f, z}, {hw, 0.12f, 0.12f}, mullion_c); // Top header transom
    const int n = std::max(2, static_cast<int>(std::round((x1 - x0) / bay)) + 1);
    for (int i = 0; i < n; ++i) {
        const float px = x0 + (x1 - x0) * (static_cast<float>(i) / static_cast<float>(n - 1));
        op.add_box({px, y0 + 0.5f * h, z}, {0.06f, 0.5f * h, 0.10f}, mullion_c);
    }
    tr.add_box({xm, y0 + 0.5f * h, z}, {hw - 0.05f, 0.44f * h, 0.02f}, glass_c);
}

inline void add_curtain_wall_z(MeshData& op, MeshData& tr, float x, float z0, float z1, float y0, float y1,
                               Vec4 mullion_c, Vec4 glass_c, float bay = 4.0f)
{
    const float zm = 0.5f * (z0 + z1);
    const float hd = 0.5f * (z1 - z0);
    const float h = y1 - y0;
    op.add_box({x, y0 + 0.14f, zm}, {0.12f, 0.14f, hd}, mullion_c);
    op.add_box({x, y1 - 0.12f, zm}, {0.12f, 0.12f, hd}, mullion_c);
    const int n = std::max(2, static_cast<int>(std::round((z1 - z0) / bay)) + 1);
    for (int i = 0; i < n; ++i) {
        const float pz = z0 + (z1 - z0) * (static_cast<float>(i) / static_cast<float>(n - 1));
        op.add_box({x, y0 + 0.5f * h, pz}, {0.10f, 0.5f * h, 0.06f}, mullion_c);
    }
    tr.add_box({x, y0 + 0.5f * h, zm}, {0.02f, 0.44f * h, hd - 0.05f}, glass_c);
}

inline void add_office_department_props(MeshData& op, MeshData& tr, const MegaRoomRecord& r, Pcg32& rng) {
    const float xm = 0.5f * (r.min_x + r.max_x);
    const float zm = 0.5f * (r.min_z + r.max_z);
    const float fy = r.floor_y;
    const Vec4 glass_part{0.72f, 0.88f, 0.96f, 0.18f};
    const Vec4 alum{0.34f, 0.38f, 0.44f, 1.0f};
    const Vec4 desk_w{0.84f, 0.80f, 0.72f, 1.0f};
    const Vec4 mahog{0.44f, 0.24f, 0.14f, 1.0f};
    const Vec4 dark_m{0.16f, 0.18f, 0.22f, 1.0f};
    const Vec4 scr_bl{0.36f, 0.78f, 0.98f, 1.0f};
    const Vec4 scr_gr{0.30f, 0.92f, 0.56f, 1.0f};
    const Vec4 pot_c{0.76f, 0.72f, 0.66f, 1.0f};
    const Vec4 leaf_c{0.20f, 0.56f, 0.28f, 1.0f};
    const Vec4 paper_c{0.97f, 0.97f, 0.95f, 1.0f};

    // Light glass partition dividers along room North/South edges (preserving panoramic skyline views!)
    op.add_box({xm, fy + 0.45f, r.min_z}, {0.42f * (r.max_x - r.min_x), 0.45f, 0.05f}, {0.72f, 0.75f, 0.78f, 1.0f});
    tr.add_box({xm, fy + 1.65f, r.min_z}, {0.42f * (r.max_x - r.min_x), 0.75f, 0.02f}, glass_part);
    op.add_box({xm, fy + 2.42f, r.min_z}, {0.42f * (r.max_x - r.min_x), 0.04f, 0.06f}, alum);

    // Dual overhead recessed fluorescent office light bars
    op.add_box({xm - 1.15f, r.ceiling_y - 0.05f, zm}, {0.85f, 0.03f, 0.16f}, {0.96f, 0.99f, 1.00f, 1.0f});
    op.add_box({xm + 1.15f, r.ceiling_y - 0.05f, zm}, {0.85f, 0.03f, 0.16f}, {0.96f, 0.99f, 1.00f, 1.0f});

    // Seed-randomized corner potted office plant & trash bin
    const float px_corner = (r.door_side == 3u) ? (r.min_x + 0.55f) : (r.max_x - 0.55f);
    if (rng.next_bool(0.82f)) {
        op.add_cylinder_y({px_corner, fy, r.min_z + 0.55f}, 0.22f, 0.18f, 0.42f, 8, pot_c);
        op.add_cylinder_y({px_corner, fy + 0.42f, r.min_z + 0.55f}, 0.04f, 0.03f, 0.62f, 6, {0.44f, 0.30f, 0.18f, 1.0f});
        op.add_ellipsoid({px_corner, fy + 1.18f, r.min_z + 0.55f}, {0.36f, 0.44f, 0.36f}, 5, 8, leaf_c);
    }

    auto add_office_chair = [&](float cx, float cz, float face_z) {
        op.add_cylinder_y({cx, fy, cz}, 0.22f, 0.06f, 0.08f, 6, alum);
        op.add_cylinder_y({cx, fy + 0.08f, cz}, 0.035f, 0.035f, 0.36f, 6, dark_m);
        op.add_box({cx, fy + 0.45f, cz}, {0.23f, 0.045f, 0.23f}, dark_m);
        op.add_box({cx, fy + 0.72f, cz - face_z * 0.21f}, {0.22f, 0.24f, 0.045f}, {0.22f, 0.26f, 0.34f, 1.0f});
    };

    switch (r.facility) {
        case MegaFacilityKind::DirectorOffice: {
            // Panoramic Corner Director's Office: Grand mahogany desk, credenza, executive chair, guest sofa & coffee table!
            op.add_box({xm, fy + 0.40f, zm}, {1.45f, 0.40f, 0.68f}, mahog);
            op.add_box({xm, fy + 0.82f, zm}, {1.52f, 0.04f, 0.74f}, {0.56f, 0.32f, 0.18f, 1.0f});
            op.add_box({xm - 0.35f, fy + 1.04f, zm}, {0.28f, 0.18f, 0.04f}, dark_m);
            op.add_box({xm - 0.35f, fy + 1.04f, zm - 0.052f}, {0.25f, 0.15f, 0.008f}, scr_bl);
            op.add_box({xm + 0.48f, fy + 0.90f, zm + 0.12f}, {0.22f, 0.06f, 0.18f}, paper_c);
            op.add_cylinder_y({xm + 0.85f, fy + 0.84f, zm - 0.18f}, 0.05f, 0.05f, 0.11f, 8, {0.92f, 0.84f, 0.36f, 1.0f});
            add_office_chair(xm, zm + 0.85f, -1.0f);
            // Guest leather sofa & low glass coffee table
            op.add_box({xm, fy + 0.34f, zm - 1.55f}, {1.25f, 0.34f, 0.42f}, {0.26f, 0.20f, 0.18f, 1.0f});
            op.add_box({xm, fy + 0.68f, zm - 1.88f}, {1.25f, 0.28f, 0.10f}, {0.22f, 0.17f, 0.15f, 1.0f});
            op.add_box({xm, fy + 0.24f, zm - 0.92f}, {0.72f, 0.24f, 0.34f}, {0.34f, 0.38f, 0.44f, 1.0f});
            break;
        }
        case MegaFacilityKind::GlassConference: {
            // Long executive boardroom table + 6 ergonomic chairs + wall whiteboard & projector!
            op.add_box({xm, fy + 0.39f, zm}, {1.85f, 0.39f, 0.88f}, {0.54f, 0.38f, 0.24f, 1.0f});
            op.add_box({xm, fy + 0.80f, zm}, {1.90f, 0.03f, 0.92f}, {0.64f, 0.46f, 0.30f, 1.0f});
            for (int c = -1; c <= 1; ++c) {
                const float cx = xm + static_cast<float>(c) * 1.05f;
                add_office_chair(cx, zm - 1.22f, 1.0f);
                add_office_chair(cx, zm + 1.22f, -1.0f);
                op.add_box({cx, fy + 0.84f, zm - 0.38f}, {0.18f, 0.015f, 0.14f}, paper_c);
            }
            // Wall-mounted KPI Whiteboard on partition
            op.add_box({xm, fy + 1.55f, r.min_z + 0.09f}, {1.45f, 0.56f, 0.03f}, {0.96f, 0.98f, 0.99f, 1.0f});
            op.add_box({xm - 0.55f, fy + 1.48f, r.min_z + 0.12f}, {0.22f, 0.28f, 0.01f}, scr_bl);
            op.add_box({xm - 0.10f, fy + 1.56f, r.min_z + 0.12f}, {0.22f, 0.36f, 0.01f}, scr_gr);
            op.add_box({xm + 0.38f, fy + 1.42f, r.min_z + 0.12f}, {0.22f, 0.22f, 0.01f}, {0.96f, 0.42f, 0.28f, 1.0f});
            break;
        }
        case MegaFacilityKind::ServerRoom: {
            // Blinking 42U Data-Center Server Racks + overhead cable tray + diagnostic cart!
            for (int s = -1; s <= 1; s += 2) {
                const float sx = xm + static_cast<float>(s) * 1.55f;
                op.add_box({sx, fy + 1.15f, zm}, {0.55f, 1.15f, 1.55f}, {0.14f, 0.16f, 0.22f, 1.0f});
                for (int led = 0; led < 6; ++led) {
                    const float ly = fy + 0.38f + static_cast<float>(led) * 0.32f;
                    const Vec4 lc = (led % 2 == 0) ? Vec4{0.18f, 0.92f, 1.00f, 1.0f} : Vec4{0.24f, 0.96f, 0.46f, 1.0f};
                    op.add_box({sx - s * 0.56f, ly, zm}, {0.03f, 0.035f, 1.25f}, lc);
                }
            }
            op.add_box({xm, fy + 2.48f, zm}, {1.65f, 0.04f, 0.28f}, alum);
            op.add_box({xm, fy + 0.45f, zm - 1.15f}, {0.42f, 0.45f, 0.34f}, alum);
            op.add_box({xm, fy + 1.05f, zm - 1.15f}, {0.26f, 0.17f, 0.04f}, dark_m);
            op.add_box({xm, fy + 1.05f, zm - 1.10f}, {0.23f, 0.14f, 0.008f}, scr_gr);
            break;
        }
        case MegaFacilityKind::ArchiveRoom: {
            // Towering steel filing cabinets, rolling ladder cart & stacked banker boxes!
            for (int a = -1; a <= 1; ++a) {
                const float ax = xm + static_cast<float>(a) * 1.38f;
                op.add_box({ax, fy + 1.02f, zm - 1.22f}, {0.44f, 1.02f, 0.40f}, {0.52f, 0.56f, 0.58f, 1.0f});
                for (int dr = 0; dr < 4; ++dr) {
                    op.add_box({ax, fy + 0.32f + dr * 0.46f, zm - 0.80f}, {0.14f, 0.025f, 0.02f}, alum);
                }
                op.add_box({ax, fy + 0.34f, zm + 1.18f}, {0.42f, 0.34f, 0.36f}, {0.82f, 0.72f, 0.54f, 1.0f});
                if (rng.next_bool(0.65f)) {
                    op.add_box({ax + 0.06f, fy + 0.90f, zm + 1.18f}, {0.36f, 0.22f, 0.32f}, {0.86f, 0.76f, 0.58f, 1.0f});
                }
            }
            break;
        }
        case MegaFacilityKind::OfficePantry: {
            // Coffee bar counter, espresso machine, microwave, water cooler, snack rack & bistro tables
            op.add_box({xm, fy + 0.46f, zm - 1.28f}, {1.85f, 0.46f, 0.44f}, {0.82f, 0.84f, 0.82f, 1.0f});
            op.add_box({xm, fy + 0.94f, zm - 1.28f}, {1.90f, 0.03f, 0.48f}, {0.32f, 0.35f, 0.38f, 1.0f});
            op.add_box({xm - 0.95f, fy + 1.16f, zm - 1.28f}, {0.26f, 0.22f, 0.24f}, dark_m); // Espresso machine
            op.add_box({xm - 0.15f, fy + 1.14f, zm - 1.28f}, {0.34f, 0.18f, 0.24f}, {0.92f, 0.94f, 0.95f, 1.0f}); // Microwave
            op.add_box({xm + 1.35f, fy + 0.46f, zm - 1.28f}, {0.24f, 0.46f, 0.24f}, {0.94f, 0.96f, 0.98f, 1.0f});
            op.add_cylinder_y({xm + 1.35f, fy + 0.94f, zm - 1.28f}, 0.16f, 0.15f, 0.44f, 8, {0.46f, 0.82f, 0.98f, 1.0f});
            op.add_cylinder_y({xm - 0.65f, fy + 0.0f, zm + 0.95f}, 0.08f, 0.08f, 0.74f, 8, alum);
            op.add_cylinder_y({xm - 0.65f, fy + 0.74f, zm + 0.95f}, 0.56f, 0.56f, 0.04f, 10, desk_w);
            add_office_chair(xm - 1.35f, zm + 0.95f, 1.0f);
            add_office_chair(xm + 0.05f, zm + 0.95f, -1.0f);
            break;
        }
        case MegaFacilityKind::PrintCopyRoom: {
            // Chunky institutional photocopiers, shredder, sorting shelves & stacked white A4 paper reams
            op.add_box({xm - 1.05f, fy + 0.55f, zm}, {0.58f, 0.55f, 0.52f}, {0.84f, 0.86f, 0.88f, 1.0f});
            op.add_box({xm - 1.05f, fy + 1.12f, zm}, {0.52f, 0.06f, 0.44f}, dark_m);
            op.add_box({xm + 0.05f, fy + 0.36f, zm - 1.10f}, {0.28f, 0.36f, 0.24f}, dark_m); // Shredder
            op.add_box({xm + 1.05f, fy + 0.40f, zm}, {0.72f, 0.40f, 0.48f}, desk_w);
            op.add_box({xm + 0.82f, fy + 0.94f, zm}, {0.22f, 0.14f, 0.18f}, paper_c);
            op.add_box({xm + 1.32f, fy + 0.89f, zm + 0.08f}, {0.20f, 0.09f, 0.16f}, paper_c);
            break;
        }
        case MegaFacilityKind::OpenCubicles:
        default: {
            // Dense Corporate Cubicle Cluster: dual glowing monitors, keyboards, chairs, file pedestals & paper stacks
            for (int r_i = -1; r_i <= 1; r_i += 2) {
                const float dz = zm + static_cast<float>(r_i) * 1.18f;
                op.add_box({xm, fy + 0.39f, dz}, {1.80f, 0.39f, 0.44f}, desk_w);
                op.add_box({xm, fy + 0.68f, dz - 0.42f}, {1.80f, 0.68f, 0.05f}, {0.56f, 0.62f, 0.62f, 1.0f});
                for (float mx : {-0.72f, 0.72f}) {
                    op.add_box({xm + mx, fy + 0.98f, dz - 0.10f}, {0.26f, 0.17f, 0.04f}, dark_m);
                    op.add_box({xm + mx, fy + 0.98f, dz - 0.048f}, {0.23f, 0.14f, 0.008f},
                               rng.next_bool(0.35f) ? scr_gr : scr_bl);
                    op.add_box({xm + mx, fy + 0.80f, dz + 0.16f}, {0.18f, 0.015f, 0.07f}, dark_m); // Keyboard
                    add_office_chair(xm + mx, dz + 0.64f, -1.0f);
                }
                // Under-desk rolling drawer pedestal & stack of folders
                op.add_box({xm, fy + 0.30f, dz}, {0.24f, 0.30f, 0.36f}, {0.64f, 0.68f, 0.72f, 1.0f});
                if (rng.next_bool(0.75f)) {
                    op.add_box({xm, fy + 0.84f, dz - 0.05f}, {0.18f, 0.05f, 0.14f}, paper_c);
                }
            }
            break;
        }
    }
}

inline void add_rooftop_deck_furniture(MeshData& op, MeshData& tr, MeshData& sign_m,
                                       float x0, float x1, float z0, float z1, float y_roof,
                                       bool has_helipad,
                                       std::span<const SlabOpening> openings,
                                       uint64_t seed)
{
    Pcg32 rng(splitmix64(seed ^ 0x0FF1CE00F70BULL), 0x800F7001ULL);
    const Vec4 deck_c{0.46f, 0.49f, 0.52f, 1.0f};
    const Vec4 tile_alt{0.52f, 0.54f, 0.56f, 1.0f};
    const Vec4 rail_c{0.76f, 0.80f, 0.86f, 1.0f};
    const Vec4 glass_r{0.68f, 0.86f, 0.98f, 0.16f};
    const Vec4 wood_b{0.62f, 0.42f, 0.24f, 1.0f};
    const Vec4 brass{0.90f, 0.74f, 0.30f, 1.0f};
    const Vec4 hvac_m{0.58f, 0.62f, 0.66f, 1.0f};
    const Vec4 duct_c{0.72f, 0.75f, 0.78f, 1.0f};
    const Vec4 dark_m{0.18f, 0.20f, 0.24f, 1.0f};
    const Vec4 leaf_dk{0.18f, 0.48f, 0.24f, 1.0f};
    const Vec4 leaf_lt{0.28f, 0.64f, 0.32f, 1.0f};

    // Main rooftop terrace paver deck partitioned cleanly around stairwell openings (ZERO buried stairs!)
    add_slab_with_openings(op, x0, x1, z0, z1, y_roof, 0.36f, deck_c, openings);

    // Frame every stairwell opening on its 3 non-entry sides with safety glass guardrails!
    for (const auto& h : openings) {
        add_stairwell_opening_guardrails(op, tr, h, y_roof, 1.18f, rail_c, glass_r);
    }

    // 360-degree unobstructed frameless glass safety balustrades around roof perimeter!
    add_glass_railing_x(op, tr, x0, x1, y_roof, z0 + 0.08f, 1.24f, rail_c, glass_r);
    add_glass_railing_x(op, tr, x0, x1, y_roof, z1 - 0.08f, 1.24f, rail_c, glass_r);
    add_glass_railing_z(op, tr, x0 + 0.08f, y_roof, z0, z1, 1.24f, rail_c, glass_r);
    add_glass_railing_z(op, tr, x1 - 0.08f, y_roof, z0, z1, 1.24f, rail_c, glass_r);

    // Decorative promenade walkway border tiles along North scenic viewing strip
    op.add_box({0.5f * (x0 + x1), y_roof + 0.014f, z1 - 2.2f}, {0.46f * (x1 - x0), 0.014f, 1.55f}, tile_alt);

    // Corner red aircraft warning beacons on parapet corners
    for (float bx : {x0 + 0.2f, x1 - 0.2f}) {
        for (float bz : {z0 + 0.2f, z1 - 0.2f}) {
            op.add_cylinder_y({bx, y_roof + 1.24f, bz}, 0.06f, 0.06f, 0.35f, 6, rail_c);
            op.add_ellipsoid({bx, y_roof + 1.65f, bz}, {0.10f, 0.10f, 0.10f}, 5, 8, {0.98f, 0.22f, 0.18f, 1.0f});
        }
    }

    // Painted Rooftop "H" Helipad (MegaA)
    if (has_helipad) {
        const float hx = 13.5f, hz = 25.0f;
        op.add_cylinder_y({hx, y_roof + 0.015f, hz}, 5.6f, 5.6f, 0.02f, 20, {0.96f, 0.80f, 0.18f, 1.0f});
        op.add_cylinder_y({hx, y_roof + 0.024f, hz}, 5.1f, 5.1f, 0.02f, 20, {0.34f, 0.37f, 0.42f, 1.0f});
        op.add_box({hx - 1.5f, y_roof + 0.036f, hz}, {0.38f, 0.01f, 2.5f}, {0.96f, 0.96f, 0.94f, 1.0f});
        op.add_box({hx + 1.5f, y_roof + 0.036f, hz}, {0.38f, 0.01f, 2.5f}, {0.96f, 0.96f, 0.94f, 1.0f});
        op.add_box({hx,        y_roof + 0.036f, hz}, {1.50f, 0.01f, 0.38f}, {0.96f, 0.96f, 0.94f, 1.0f});
    }

    // --- Rich Rooftop Mechanical & Landscape Dressing ---
    // 1. Rooftop Water Tower on 4 Steel Stilts (South-West Quadrant)
    {
        const float wx = x0 + 4.4f;
        const float wz = z0 + 4.4f;
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                op.add_cylinder_y({wx + sx * 0.95f, y_roof, wz + sz * 0.95f}, 0.09f, 0.09f, 2.45f, 6, dark_m);
            }
        }
        op.add_box({wx, y_roof + 2.42f, wz}, {1.45f, 0.09f, 1.45f}, dark_m);
        op.add_cylinder_y({wx, y_roof + 2.50f, wz}, 1.28f, 1.28f, 2.65f, 14, {0.62f, 0.50f, 0.36f, 1.0f});
        // Steel tension hoops around wooden water tank + conical zinc roof
        for (float hy : {2.95f, 3.75f, 4.55f}) {
            op.add_cylinder_y({wx, y_roof + hy, wz}, 1.33f, 1.33f, 0.06f, 14, dark_m);
        }
        op.add_cylinder_y({wx, y_roof + 5.15f, wz}, 1.44f, 0.08f, 0.85f, 14, hvac_m);
    }

    // 2. Industrial HVAC Chiller Bank & Galvanized Ductwork (West Utility Strip)
    {
        const float ux = x0 + 4.2f;
        const float uz = z1 - 6.5f;
        op.add_box({ux, y_roof + 0.82f, uz}, {1.95f, 0.82f, 1.65f}, hvac_m);
        op.add_box({ux, y_roof + 0.82f, uz - 4.2f}, {1.65f, 0.72f, 1.35f}, duct_c);
        // Spinning fan shrouds on top of HVAC units
        for (float fz : {uz - 0.65f, uz + 0.65f}) {
            op.add_cylinder_y({ux, y_roof + 1.64f, fz}, 0.56f, 0.56f, 0.16f, 10, dark_m);
            op.add_box({ux, y_roof + 1.78f, fz}, {0.48f, 0.02f, 0.10f}, rail_c);
        }
        // Horizontal galvanized steel air duct linking the two units
        op.add_box({ux + 1.15f, y_roof + 0.68f, uz - 2.1f}, {0.36f, 0.34f, 2.35f}, duct_c);
        op.add_box({ux + 1.15f, y_roof + 0.20f, uz - 2.1f}, {0.10f, 0.20f, 0.10f}, dark_m);
    }

    // 3. Perimeter Cedar Planter Boxes with Trees & Hedges!
    auto add_planter_tree = [&](float px, float pz, float sc) {
        op.add_box({px, y_roof + 0.36f, pz}, {1.15f * sc, 0.36f, 0.82f * sc}, wood_b);
        op.add_box({px, y_roof + 0.68f, pz}, {1.05f * sc, 0.06f, 0.72f * sc}, {0.26f, 0.20f, 0.14f, 1.0f});
        op.add_cylinder_y({px, y_roof + 0.70f, pz}, 0.09f * sc, 0.06f * sc, 1.10f * sc, 6, {0.44f, 0.28f, 0.16f, 1.0f});
        op.add_ellipsoid({px, y_roof + 1.88f * sc, pz}, {0.82f * sc, 0.62f * sc, 0.76f * sc}, 5, 8, leaf_dk);
        op.add_ellipsoid({px + 0.22f * sc, y_roof + 2.22f * sc, pz - 0.14f * sc}, {0.58f * sc, 0.46f * sc, 0.56f * sc}, 5, 8, leaf_lt);
    };
    add_planter_tree(x0 + 2.2f, z0 + 11.5f, 1.0f);
    add_planter_tree(x0 + 2.2f, z0 + 18.5f, 0.92f);
    add_planter_tree(x1 - 2.2f, z0 + 6.5f,  1.05f);
    add_planter_tree(x1 - 2.2f, z1 - 3.6f,  0.96f);
    add_planter_tree(x0 + 2.2f, z1 - 2.4f,  0.95f);

    // 4. Shaded Rooftop Cafe Umbrella & Coffee Table Patio Sets (Seed-Varied Colors!)
    static constexpr Vec4 kUmbrellas[4] = {
        {0.86f, 0.24f, 0.22f, 1.0f},
        {0.18f, 0.54f, 0.78f, 1.0f},
        {0.24f, 0.66f, 0.44f, 1.0f},
        {0.92f, 0.64f, 0.18f, 1.0f}
    };
    auto add_patio_set = [&](float px, float pz, int color_idx) {
        const Vec4 umb_c = kUmbrellas[color_idx % 4];
        op.add_cylinder_y({px, y_roof, pz}, 0.10f, 0.08f, 0.76f, 8, dark_m);
        op.add_cylinder_y({px, y_roof + 0.76f, pz}, 0.64f, 0.64f, 0.045f, 12, {0.92f, 0.91f, 0.88f, 1.0f});
        // Coffee mugs on table
        op.add_cylinder_y({px - 0.22f, y_roof + 0.81f, pz + 0.12f}, 0.045f, 0.045f, 0.09f, 6, {0.96f, 0.96f, 0.96f, 1.0f});
        op.add_cylinder_y({px + 0.20f, y_roof + 0.81f, pz - 0.14f}, 0.045f, 0.045f, 0.09f, 6, brass);
        // Sun umbrella pole + wide canopy
        op.add_cylinder_y({px, y_roof + 0.78f, pz}, 0.032f, 0.032f, 1.85f, 6, rail_c);
        op.add_cylinder_y({px, y_roof + 2.42f, pz}, 1.38f, 0.12f, 0.48f, 10, umb_c);
        // Two patio chairs flanking table
        for (int s = -1; s <= 1; s += 2) {
            const float cx = px + static_cast<float>(s) * 0.96f;
            op.add_box({cx, y_roof + 0.24f, pz}, {0.22f, 0.24f, 0.22f}, dark_m);
            op.add_box({cx, y_roof + 0.48f, pz}, {0.26f, 0.04f, 0.26f}, wood_b);
            op.add_box({cx + static_cast<float>(s) * 0.22f, y_roof + 0.74f, pz}, {0.04f, 0.24f, 0.26f}, wood_b);
        }
    };
    const int c_off = static_cast<int>(rng.next_bounded(4u));
    add_patio_set(x0 + 8.6f, z0 + 6.8f,  c_off + 0);
    add_patio_set(x1 - 7.8f, z0 + 6.8f,  c_off + 1);
    add_patio_set(x0 + 9.2f, z0 + 13.8f, c_off + 2);
    if (!has_helipad) {
        add_patio_set(x1 - 8.6f, z0 + 21.0f, c_off + 3);
        add_patio_set(x0 + 8.8f, z0 + 24.0f, c_off + 1);
    }

    // 5. Rooftop Hydration Vending Machine & Warm Bollard Path Lights
    {
        const float vx = x1 - 2.0f;
        const float vz = z0 + 13.5f;
        op.add_box({vx, y_roof + 1.05f, vz}, {0.48f, 1.05f, 0.65f}, {0.20f, 0.44f, 0.72f, 1.0f});
        op.add_box({vx - 0.49f, y_roof + 1.25f, vz}, {0.03f, 0.55f, 0.50f}, {0.86f, 0.95f, 1.00f, 1.0f});
        op.add_box({vx - 0.49f, y_roof + 0.42f, vz}, {0.04f, 0.16f, 0.44f}, dark_m);
    }
    for (float bx = x0 + 6.0f; bx <= x1 - 6.0f; bx += 7.5f) {
        op.add_cylinder_y({bx, y_roof, z1 - 3.9f}, 0.08f, 0.07f, 0.72f, 6, dark_m);
        op.add_cylinder_y({bx, y_roof + 0.72f, z1 - 3.9f}, 0.075f, 0.075f, 0.14f, 6, {1.00f, 0.90f, 0.62f, 1.0f});
    }

    // Wooden Sky-Terrace Lounge Benches & Brass Panoramic Observation Telescopes!
    const float north_b = z1 - 2.6f;
    for (float bx : {-9.5f, 9.5f}) {
        op.add_box({bx, y_roof + 0.26f, north_b}, {1.55f, 0.26f, 0.42f}, wood_b);
        op.add_box({bx, y_roof + 0.62f, north_b - 0.36f}, {1.55f, 0.22f, 0.06f}, wood_b);
    }
    // Dual Brass Sightseeing Telescopes pointed straight out over the panoramic city skyline!
    for (float tx : {-3.6f, 3.6f}) {
        op.add_cylinder_y({tx, y_roof, z1 - 1.25f}, 0.12f, 0.08f, 1.28f, 8, rail_c);
        op.add_box({tx, y_roof + 1.38f, z1 - 1.15f}, {0.10f, 0.10f, 0.38f}, brass);
    }

    // Rooftop Observation Deck Signboard
    add_sign_quad_xy(sign_m, -3.2f, 3.2f, y_roof + 1.65f, y_roof + 3.05f, z0 + 1.4f, false,
                     0.0f, 540.0f, 512.0f, 760.0f);
}

} // namespace

MegaVenueBundle build_mega_office_meshes(const ExteriorVenueSpec& ev) {
    MegaVenueBundle bundle{};
    Pcg32 rng(splitmix64(ev.mega_seed ^ 0x0FF1CE3E54ULL), 0x0FF1CE99ULL);
    if (ev.mega_accent_palette == 0u) {
        // Dramatic Blue-Hour Twilight City Lights!
        bundle.sky_color = {0.18f, 0.26f, 0.46f};
        bundle.skyline_night_mix = 0.78f;
    } else if (ev.mega_accent_palette == 1u) {
        // Golden Sunset Horizon!
        bundle.sky_color = {0.86f, 0.52f, 0.36f};
        bundle.skyline_night_mix = 0.44f;
    } else {
        // Crisp Corporate Metropolis Daylight!
        bundle.sky_color = {0.58f, 0.78f, 0.96f};
        bundle.skyline_night_mix = 0.14f;
    }

    const Vec4 marble_lt{0.84f, 0.86f, 0.85f, 1.0f};
    const Vec4 marble_dk{0.34f, 0.38f, 0.42f, 1.0f};
    const Vec4 wall_off{0.86f, 0.88f, 0.86f, 1.0f};
    const Vec4 steel{0.36f, 0.42f, 0.48f, 1.0f};
    const Vec4 brass{0.88f, 0.72f, 0.34f, 1.0f};
    const Vec4 glass_cw{0.62f, 0.82f, 0.96f, 0.15f};
    const Vec4 carpet{0.44f, 0.49f, 0.54f, 1.0f};

    MegaChunkData ch_lobby{};   ch_lobby.glossiness = 0.42f;   ch_lobby.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_floors{};  ch_floors.glossiness = 0.24f;  ch_floors.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_rooftop{}; ch_rooftop.glossiness = 0.22f; ch_rooftop.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_glass{};   ch_glass.glossiness = 0.65f;   ch_glass.pass = MegaChunkPass::TranslucentScene;
    MegaChunkData ch_signs{};   ch_signs.glossiness = 0.16f;   ch_signs.pass = MegaChunkPass::TexturedSignage;
    MegaChunkData ch_skyline{}; ch_skyline.glossiness = 0.28f; ch_skyline.pass = MegaChunkPass::InteriorMappingSkyline;

    // 1. Open Sky Dome Backdrop + 360-Degree Interior-Mapped Urban Skyscraper City Skyline!
    add_office_sky_backdrop(ch_lobby.mesh, ev.mega_accent_palette);
    append_office_panoramic_skyline(ch_skyline.mesh, ev.mega_seed, ev.mega_accent_palette);

    constexpr float kF1 = 0.0f, kF3 = 7.60f, kRoof = 11.40f, kH = 3.45f;

    if (ev.edition == ExteriorEdition::MegaA) {
        // ---------------------------------------------------------------------
        // Office MegaA: CENTRAL-CORE SKYSCRAPER TOWER (48m x 46m + 11.4m Rooftop!)
        // ---------------------------------------------------------------------
        // 1F Grand Lobby Floor + Outdoor City Entry Plaza (z in [36, 46])
        ch_lobby.mesh.add_box({0.0f, -0.14f, 18.03f}, {22.2f, 0.14f, 18.03f}, marble_lt);
        ch_lobby.mesh.add_box({0.0f, -0.14f, 41.00f}, {22.4f, 0.14f, 5.20f}, {0.64f, 0.65f, 0.66f, 1.0f});
        // Decorative marble inlay runway
        ch_lobby.mesh.add_box({0.0f, 0.015f, 7.6f}, {2.4f, 0.015f, 7.2f}, marble_dk);
        add_wall_with_door_x(ch_lobby.mesh, -22.0f, 22.0f, 0.06f, kF1, kF1 + kH, 0.0f, 0.58f, 2.24f, 0.14f, wall_off, steel);

        // 1F Grand Lobby Recessed LED Ceiling Strips & Marble Structural Columns!
        for (float lx : {-12.0f, -4.5f, 4.5f, 12.0f}) {
            ch_lobby.mesh.add_box({lx, kF1 + kH + 0.10f, 8.2f}, {0.24f, 0.04f, 6.2f}, {0.95f, 0.98f, 1.00f, 1.0f});
        }
        for (float cx : {-10.0f, 10.0f}) {
            for (float cz : {7.5f, 14.5f, 28.5f}) {
                ch_lobby.mesh.add_box({cx, 1.78f, cz}, {0.36f, 1.78f, 0.36f}, marble_lt);
                ch_lobby.mesh.add_box({cx, 0.25f, cz}, {0.42f, 0.25f, 0.42f}, brass);
            }
        }
        // 1F Security Turnstiles (Left & Right banks leaving wide 4.4m center VIP aisle!)
        for (int s = -1; s <= 1; s += 2) {
            for (int k = 0; k < 3; ++k) {
                const float tx = static_cast<float>(s) * (2.6f + static_cast<float>(k) * 1.65f);
                ch_lobby.mesh.add_box({tx, 0.52f, 7.70f}, {0.16f, 0.52f, 0.72f}, steel);
                ch_lobby.mesh.add_box({tx, 1.06f, 7.70f}, {0.18f, 0.03f, 0.24f}, {0.18f, 0.94f, 0.42f, 1.0f});
                if (k < 2) {
                    ch_glass.mesh.add_box({tx + static_cast<float>(s) * 0.82f, 0.65f, 7.70f}, {0.62f, 0.28f, 0.02f}, glass_cw);
                }
            }
        }
        // 1F Grand Reception Desk + Lobby Coffee Kiosk + 4-Car Stainless Elevator Bank!
        ch_lobby.mesh.add_box({-14.0f, 0.55f, 11.3f}, {2.4f, 0.55f, 0.95f}, {0.42f, 0.28f, 0.18f, 1.0f});
        ch_lobby.mesh.add_box({-14.0f, 1.12f, 11.3f}, {2.48f, 0.04f, 1.02f}, marble_lt);
        ch_lobby.mesh.add_box({ 14.7f, 0.54f, 11.4f}, {2.6f, 0.54f, 1.25f}, {0.36f, 0.44f, 0.42f, 1.0f});
        ch_lobby.mesh.add_box({ 14.7f, 1.10f, 11.4f}, {2.68f, 0.05f, 1.32f}, brass);

        // Central Core Elevator Bank (z = 23.2..26.6 on 1F)
        ch_lobby.mesh.add_box({0.0f, 1.75f, 24.9f}, {6.1f, 1.75f, 1.65f}, marble_dk);
        for (int e = -1; e <= 2; ++e) {
            const float ex = -4.2f + static_cast<float>(e + 1) * 2.8f;
            ch_lobby.mesh.add_box({ex, 1.18f, 26.60f}, {0.95f, 1.18f, 0.06f}, {0.74f, 0.78f, 0.82f, 1.0f});
            ch_lobby.mesh.add_box({ex, 2.52f, 26.62f}, {0.42f, 0.14f, 0.04f}, {0.16f, 0.92f, 0.62f, 1.0f});
        }
        // Outdoor Entry Plaza Stone Planters & Bollard Lamps!
        for (float px : {-16.0f, -8.5f, 8.5f, 16.0f}) {
            ch_lobby.mesh.add_box({px, 0.42f, 42.5f}, {1.6f, 0.42f, 1.1f}, marble_dk);
            ch_lobby.mesh.add_ellipsoid({px, 1.45f, 42.5f}, {1.15f, 0.85f, 0.95f}, 5, 8, {0.22f, 0.56f, 0.28f, 1.0f});
        }

        // 2F & 3F Panoramic Floor Slabs (exact non-overlapping partition around central stair core opening!)
        const SlabOpening core_hole{-6.0f, 6.0f, 15.4f, 23.0f, 4u};
        for (int fl = 1; fl <= 2; ++fl) {
            const float fy = static_cast<float>(fl) * 3.80f;
            add_slab_with_openings(ch_floors.mesh, -22.2f, 22.2f, 2.0f, 36.0f, fy, 0.28f, carpet,
                                   std::span<const SlabOpening>(&core_hole, 1u));
            // Clean safety guardrails framing the central core stairwell (leaving arrival sides open!)
            add_glass_railing_z(ch_floors.mesh, ch_glass.mesh, -6.05f, fy, 15.35f, 23.05f, 1.12f, steel, glass_cw);
            add_glass_railing_z(ch_floors.mesh, ch_glass.mesh,  6.05f, fy, 15.35f, 23.05f, 1.12f, steel, glass_cw);
            if (fl == 1) {
                add_glass_railing_x(ch_floors.mesh, ch_glass.mesh, -6.05f, 6.05f, fy, 15.35f, 1.12f, steel, glass_cw);
            } else {
                add_glass_railing_x(ch_floors.mesh, ch_glass.mesh, -6.05f, 6.05f, fy, 23.05f, 1.12f, steel, glass_cw);
            }
            // Perimeter floor-to-ceiling panoramic glass curtain walls (West, East, North & South!)
            add_curtain_wall_z(ch_floors.mesh, ch_glass.mesh, -22.0f, 2.0f, 36.0f, fy, fy + kH, steel, glass_cw, 4.2f);
            add_curtain_wall_z(ch_floors.mesh, ch_glass.mesh,  22.0f, 2.0f, 36.0f, fy, fy + kH, steel, glass_cw, 4.2f);
            add_curtain_wall_x(ch_floors.mesh, ch_glass.mesh, -22.0f, 22.0f, 36.0f, fy, fy + kH, steel, glass_cw, 4.4f);
            add_curtain_wall_x(ch_floors.mesh, ch_glass.mesh, -22.0f, 22.0f,  2.0f, fy, fy + kH, steel, glass_cw, 4.4f);
            // Hallway lounge benches & corridor potted plants flanking the core
            for (float px : {-9.2f, 9.2f}) {
                ch_floors.mesh.add_box({px, fy + 0.25f, 19.2f}, {0.36f, 0.25f, 1.25f}, {0.34f, 0.38f, 0.44f, 1.0f});
                ch_floors.mesh.add_cylinder_y({px, fy, 16.5f}, 0.22f, 0.18f, 0.42f, 8, marble_dk);
                ch_floors.mesh.add_ellipsoid({px, fy + 1.05f, 16.5f}, {0.36f, 0.45f, 0.36f}, 5, 8, {0.20f, 0.56f, 0.28f, 1.0f});
            }
        }
        // 1F Perimeter Glass Curtain Walls (leaving North central plaza doors x in [-5, 5] wide open!)
        add_curtain_wall_z(ch_lobby.mesh, ch_glass.mesh, -22.0f, 0.06f, 36.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);
        add_curtain_wall_z(ch_lobby.mesh, ch_glass.mesh,  22.0f, 0.06f, 36.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);
        add_curtain_wall_x(ch_lobby.mesh, ch_glass.mesh, -22.0f, -5.0f, 36.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);
        add_curtain_wall_x(ch_lobby.mesh, ch_glass.mesh,   5.0f, 22.0f, 36.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);

        // Rooftop 11.4m Deck with TRUE rectangular opening for Flight 3 (x in [2.35, 5.85], z in [15.35, 23.05], North open!)
        const SlabOpening roof_hole_a{2.35f, 5.85f, 15.35f, 23.05f, 1u};
        add_rooftop_deck_furniture(ch_rooftop.mesh, ch_glass.mesh, ch_signs.mesh,
                                   -22.0f, 22.0f, 2.0f, 36.0f, kRoof, true,
                                   std::span<const SlabOpening>(&roof_hole_a, 1u), ev.mega_seed);
        // Mechanical Penthouse (with service door, louvers & roof cap — cleanly clear of Flight 3 opening!)
        ch_rooftop.mesh.add_box({-2.0f, kRoof + 1.55f, 19.0f}, {3.8f, 1.55f, 3.6f}, {0.58f, 0.62f, 0.66f, 1.0f});
        ch_rooftop.mesh.add_box({-2.0f, kRoof + 3.16f, 19.0f}, {3.95f, 0.10f, 3.75f}, steel);
        ch_rooftop.mesh.add_box({-2.0f, kRoof + 1.08f, 22.64f}, {0.62f, 1.08f, 0.05f}, {0.32f, 0.36f, 0.42f, 1.0f}); // Steel access door
        ch_rooftop.mesh.add_box({-5.84f, kRoof + 1.95f, 19.0f}, {0.05f, 0.52f, 2.2f}, {0.26f, 0.30f, 0.34f, 1.0f}); // Exhaust louvers

        // Textured 3D Signage: Corporate Marble Logo Wall centered cleanly to the right of Flight 1 (x in [-1.5, 6.0])!
        add_sign_quad_xy(ch_signs.mesh, -1.6f, 6.0f, 1.35f, 3.25f, 23.14f, true, 0.0f, 0.0f, 1024.0f, 320.0f);
        add_sign_quad_xy(ch_signs.mesh, -10.8f, -7.2f, 1.05f, 2.75f, 0.22f, false, 0.0f, 320.0f, 512.0f, 540.0f);
        add_sign_quad_xy(ch_signs.mesh,   7.2f, 10.8f, 1.05f, 2.75f, 0.22f, false, 512.0f, 540.0f, 1024.0f, 760.0f);
    } else {
        // ---------------------------------------------------------------------
        // Office MegaB: BUREAUCRATIC ATRIUM WING COMPLEX (54m x 46m + 11.4m Rooftop!)
        // ---------------------------------------------------------------------
        // 1F Grand 11.4m Skylight Atrium Floor + Red Carpet + Administrative Counter!
        ch_lobby.mesh.add_box({0.0f, -0.14f, 18.03f}, {26.2f, 0.14f, 18.03f}, marble_lt);
        ch_lobby.mesh.add_box({0.0f, 0.018f, 12.5f}, {3.0f, 0.018f, 11.8f}, {0.76f, 0.16f, 0.18f, 1.0f}); // Ceremonial red carpet!
        add_wall_with_door_x(ch_lobby.mesh, -10.0f, 10.0f, 0.06f, kF1, kF1 + kH, 0.0f, 0.58f, 2.24f, 0.14f, wall_off, brass);
        // Monumental Atrium Marble Pilasters rising 11.4m!
        for (float pz : {6.2f, 14.0f, 22.0f, 30.0f, 35.8f}) {
            ch_lobby.mesh.add_box({-9.8f, 5.7f, pz}, {0.42f, 5.7f, 0.42f}, marble_lt);
            ch_lobby.mesh.add_box({ 9.8f, 5.7f, pz}, {0.42f, 5.7f, 0.42f}, marble_lt);
        }
        // Grand Administrative Service Counter + Planters
        ch_lobby.mesh.add_box({0.0f, 0.58f, 26.0f}, {4.0f, 0.58f, 1.35f}, {0.44f, 0.24f, 0.16f, 1.0f});
        ch_lobby.mesh.add_box({0.0f, 1.18f, 26.0f}, {4.1f, 0.05f, 1.42f}, marble_lt);
        for (float px : {-4.5f, 4.5f}) {
            ch_lobby.mesh.add_box({px, 0.45f, 7.8f}, {0.9f, 0.45f, 0.9f}, marble_dk);
            ch_lobby.mesh.add_ellipsoid({px, 1.55f, 7.8f}, {0.85f, 0.85f, 0.85f}, 5, 8, {0.20f, 0.54f, 0.28f, 1.0f});
        }

        // 2F & 3F West/East Departmental Wings with TRUE rectangular stairwell openings + Atrium Bridges!
        for (int fl = 1; fl <= 2; ++fl) {
            const float fy = static_cast<float>(fl) * 3.80f;
            const SlabOpening hole_w = (fl == 1)
                ? SlabOpening{-9.85f, -6.55f, 11.95f, 19.65f, 1u}
                : SlabOpening{-9.85f, -6.55f, 22.35f, 30.05f, 1u};
            const SlabOpening hole_e = (fl == 1)
                ? SlabOpening{ 6.55f,  9.85f, 11.95f, 19.65f, 1u}
                : SlabOpening{ 6.55f,  9.85f, 22.35f, 30.05f, 1u};
            add_slab_with_openings(ch_floors.mesh, -26.0f, -6.4f, 6.0f, 34.0f, fy, 0.28f, carpet,
                                   std::span<const SlabOpening>(&hole_w, 1u));
            add_slab_with_openings(ch_floors.mesh,   6.4f, 26.0f, 6.0f, 34.0f, fy, 0.28f, carpet,
                                   std::span<const SlabOpening>(&hole_e, 1u));
            add_stairwell_opening_guardrails(ch_floors.mesh, ch_glass.mesh, hole_w, fy, 1.12f, brass, glass_cw, false, false, false, true);
            add_stairwell_opening_guardrails(ch_floors.mesh, ch_glass.mesh, hole_e, fy, 1.12f, brass, glass_cw, false, false, true, false);
            if (fl == 1) {
                ch_floors.mesh.add_box({0.0f, fy - 0.14f, 8.1f}, {6.4f, 0.14f, 2.1f}, marble_lt); // 2F South Bridge
                add_glass_railing_x(ch_floors.mesh, ch_glass.mesh, -6.4f, 6.4f, fy, 10.15f, 1.12f, brass, glass_cw);
            } else {
                ch_floors.mesh.add_box({0.0f, fy - 0.14f, 31.0f}, {6.4f, 0.14f, 3.0f}, marble_lt); // 3F North Bridge
                add_glass_railing_x(ch_floors.mesh, ch_glass.mesh, -6.4f, 6.4f, fy, 28.05f, 1.12f, brass, glass_cw);
            }
            // Atrium overlook glass railings along x = +-6.4
            add_glass_railing_z(ch_floors.mesh, ch_glass.mesh, -6.45f, fy, 10.2f, 28.0f, 1.12f, brass, glass_cw);
            add_glass_railing_z(ch_floors.mesh, ch_glass.mesh,  6.45f, fy, 10.2f, 28.0f, 1.12f, brass, glass_cw);

            // Outer floor-to-ceiling panoramic glass curtain walls (West x=-26, East x=+26, North z=34)
            add_curtain_wall_z(ch_floors.mesh, ch_glass.mesh, -26.0f, 6.0f, 34.0f, fy, fy + kH, steel, glass_cw, 4.2f);
            add_curtain_wall_z(ch_floors.mesh, ch_glass.mesh,  26.0f, 6.0f, 34.0f, fy, fy + kH, steel, glass_cw, 4.2f);
            add_curtain_wall_x(ch_floors.mesh, ch_glass.mesh, -26.0f, -6.4f, 34.0f, fy, fy + kH, steel, glass_cw, 4.2f);
            add_curtain_wall_x(ch_floors.mesh, ch_glass.mesh,   6.4f, 26.0f, 34.0f, fy, fy + kH, steel, glass_cw, 4.2f);
        }
        // 1F Outer Panoramic Glass Curtain Walls + North Atrium Grand Glass Wall (3 stories tall!)
        add_curtain_wall_z(ch_lobby.mesh, ch_glass.mesh, -26.0f, 6.0f, 34.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);
        add_curtain_wall_z(ch_lobby.mesh, ch_glass.mesh,  26.0f, 6.0f, 34.0f, kF1, kF1 + kH, steel, glass_cw, 4.2f);
        add_curtain_wall_x(ch_lobby.mesh, ch_glass.mesh, -10.0f, 10.0f, 36.0f, kF1, kF3, steel, glass_cw, 4.0f);

        // Rooftop Panoramic Observation Terrace (y = 11.40m) with TRUE rectangular opening for North Glass Stair!
        const SlabOpening roof_hole_b{-2.25f, 2.25f, 31.95f, 39.65f, 1u};
        add_rooftop_deck_furniture(ch_rooftop.mesh, ch_glass.mesh, ch_signs.mesh,
                                   -26.0f, 26.0f, 6.0f, 41.6f, kRoof, false,
                                   std::span<const SlabOpening>(&roof_hole_b, 1u), ev.mega_seed);
        ch_rooftop.mesh.add_box({0.0f, kRoof + 0.55f, 19.5f}, {8.4f, 0.55f, 6.4f}, steel); // Skylight curb
        ch_glass.mesh.add_box({0.0f, kRoof + 1.15f, 19.5f}, {8.1f, 0.12f, 6.1f}, {0.68f, 0.88f, 1.00f, 0.24f});

        // Bureaucratic Atrium Slogan Banner + Corporate Wall + Directory!
        add_sign_quad_xy(ch_signs.mesh, -6.4f, 6.4f, 5.20f, 7.35f, 35.6f, true, 512.0f, 320.0f, 1024.0f, 540.0f);
        add_sign_quad_xy(ch_signs.mesh, -5.4f, 5.4f, 1.85f, 3.55f, 27.6f, true, 0.0f, 0.0f, 1024.0f, 320.0f);
        add_sign_quad_xy(ch_signs.mesh, -8.8f, -5.2f, 1.05f, 2.75f, 0.22f, false, 0.0f, 320.0f, 512.0f, 540.0f);
    }

    // Walkable Multi-Floor Staircases (exact 1:1 StairRamp match!)
    for (uint8_t si = 0u; si < ev.stair_count; ++si) {
        add_staircase_mesh(ch_floors.mesh, ev.stairs[si], 18,
                           marble_lt, marble_dk, steel, brass);
    }

    // All Seed-Driven Procedural Office Departments across 2F & 3F!
    for (uint8_t ri = 0u; ri < ev.room_count; ++ri) {
        add_office_department_props(ch_floors.mesh, ch_glass.mesh, ev.rooms[ri], rng);
    }

    bundle.chunks.push_back(std::move(ch_lobby));
    bundle.chunks.push_back(std::move(ch_floors));
    bundle.chunks.push_back(std::move(ch_rooftop));
    bundle.chunks.push_back(std::move(ch_glass));
    bundle.chunks.push_back(std::move(ch_signs));
    bundle.chunks.push_back(std::move(ch_skyline));
    bundle.finalize_all();
    return bundle;
}

} // namespace gp::app::mega_venues
