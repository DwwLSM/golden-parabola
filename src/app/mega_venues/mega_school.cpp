// =============================================================================
// src/app/mega_venues/mega_school.cpp — Procedural Mega 90s School Campus
//   MegaA: U-Shape Courtyard Campus | MegaB: Twin-Wing Skybridge Campus
//   Open-Air Sky, Sports Field, Basketball Court, Track, Flag Podium & 8 Room Types
// =============================================================================

#include "app/mega_venues/interior_mapping.hpp"
#include "app/mega_venues/mega_venue_types.hpp"

#include <cmath>
#include <cstdint>

namespace gp::app::mega_venues {

namespace {

inline void add_campus_tree(MeshData& m, float tx, float y0, float tz, float sc,
                            Vec4 trunk_c, Vec4 l_dk, Vec4 l_md, Vec4 l_lt, int var)
{
    const float th = 2.9f * sc;
    m.add_cylinder_y({tx, y0, tz}, 0.19f * sc, 0.11f * sc, th, 7, trunk_c);
    const float cy = y0 + th + 0.65f * sc;
    const float fl = (var % 2 == 0) ? 1.0f : -1.0f;
    m.add_ellipsoid({tx, cy - 0.18f * sc, tz}, {1.25f * sc, 0.72f * sc, 1.18f * sc}, 5, 9, l_dk);
    m.add_ellipsoid({tx - 0.56f * fl * sc, cy + 0.22f * sc, tz + 0.20f * sc}, {0.92f * sc, 0.66f * sc, 0.88f * sc}, 5, 8, l_md);
    m.add_ellipsoid({tx + 0.56f * fl * sc, cy + 0.16f * sc, tz - 0.18f * sc}, {0.90f * sc, 0.64f * sc, 0.86f * sc}, 5, 8, l_md);
    m.add_ellipsoid({tx + 0.08f * fl * sc, cy + 0.66f * sc, tz + 0.06f * sc}, {0.82f * sc, 0.58f * sc, 0.78f * sc}, 5, 8, l_lt);
}

inline void add_sky_dome_backdrop(MeshData& m, Vec4 sky_lo, Vec4 sky_hi, Vec4 cloud_c, Vec4 sun_c, bool show_sun) {
    // Expansive open-air sky box far outside campus fences (never clips interior!)
    const float x0 = -155.0f, x1 = 155.0f;
    const float z0 = -75.0f,  z1 = 165.0f;
    const float yb = -2.0f,   ym = 26.0f, yt = 92.0f;

    auto wall_grad = [&](Vec3 a, Vec3 b) {
        m.add_quad({a.x, yb, a.z}, {b.x, yb, b.z}, {b.x, ym, b.z}, {a.x, ym, a.z}, sky_lo);
        m.add_quad({a.x, ym, a.z}, {b.x, ym, b.z}, {b.x, yt, b.z}, {a.x, yt, a.z}, sky_hi);
    };
    wall_grad({x1, 0.0f, z1}, {x0, 0.0f, z1}); // North
    wall_grad({x0, 0.0f, z0}, {x1, 0.0f, z0}); // South
    wall_grad({x0, 0.0f, z1}, {x0, 0.0f, z0}); // West
    wall_grad({x1, 0.0f, z0}, {x1, 0.0f, z1}); // East
    m.add_quad({x0, yt, z0}, {x1, yt, z0}, {x1, yt, z1}, {x0, yt, z1}, sky_hi);

    // Fluffy stylized low-poly cloud clusters floating high above the campus
    static constexpr struct { float x, y, z, s; } kClouds[8] = {
        {-48.0f, 38.0f, 88.0f, 5.2f}, {  6.0f, 44.0f, 108.0f, 6.4f},
        { 58.0f, 36.0f, 84.0f, 4.8f}, {-72.0f, 42.0f,  42.0f, 5.6f},
        { 74.0f, 40.0f, 36.0f, 5.0f}, {-22.0f, 46.0f,  62.0f, 4.4f},
        { 34.0f, 45.0f, 66.0f, 4.9f}, { -4.0f, 48.0f,  18.0f, 5.2f}
    };
    for (const auto& c : kClouds) {
        m.add_ellipsoid({c.x, c.y, c.z}, {c.s * 1.8f, c.s * 0.55f, c.s * 0.95f}, 5, 8, cloud_c);
        m.add_ellipsoid({c.x - c.s * 1.1f, c.y - c.s * 0.12f, c.z + 0.4f}, {c.s * 1.1f, c.s * 0.45f, c.s * 0.78f}, 5, 7, cloud_c);
        m.add_ellipsoid({c.x + c.s * 1.1f, c.y - c.s * 0.10f, c.z - 0.3f}, {c.s * 1.2f, c.s * 0.48f, c.s * 0.80f}, 5, 7, cloud_c);
    }
    if (show_sun) {
        m.add_ellipsoid({64.0f, 46.0f, 128.0f}, {7.0f, 7.0f, 3.0f}, 6, 10, sun_c);
    }
}

inline void add_sports_playground(MeshData& m, float court_cz, float track_cz, float flag_cz,
                                  Vec4 grass, Vec4 track, Vec4 court, Vec4 line_w, Vec4 concrete)
{
    // Flag-Raising Podium (marble tiered base, chrome pole, fluttering red flag!)
    m.add_box({0.0f, 0.22f, flag_cz}, {2.20f, 0.22f, 1.45f}, {0.86f, 0.85f, 0.82f, 1.0f});
    m.add_box({0.0f, 0.54f, flag_cz}, {1.65f, 0.12f, 1.05f}, {0.92f, 0.91f, 0.88f, 1.0f});
    m.add_box({0.0f, 0.72f, flag_cz}, {1.20f, 0.06f, 0.72f}, {0.78f, 0.22f, 0.18f, 1.0f});
    m.add_cylinder_y({0.0f, 0.75f, flag_cz}, 0.065f, 0.042f, 9.6f, 8, {0.86f, 0.88f, 0.92f, 1.0f});
    m.add_ellipsoid({0.0f, 10.42f, flag_cz}, {0.10f, 0.10f, 0.10f}, 5, 8, {0.96f, 0.82f, 0.22f, 1.0f});
    // Fluttering red flag + gold star accent
    m.add_box({0.95f, 9.65f, flag_cz + 0.05f}, {0.92f, 0.60f, 0.03f}, {0.88f, 0.14f, 0.14f, 1.0f});
    m.add_box({0.42f, 9.86f, flag_cz + 0.09f}, {0.14f, 0.14f, 0.02f}, {0.99f, 0.86f, 0.18f, 1.0f});

    // Full-Size Painted Basketball Court (22m x 13m) with Dual Hoops & Benches!
    m.add_box({0.0f, 0.03f, court_cz}, {11.4f, 0.03f, 6.8f}, court);
    // Crisp white boundary lines & center line
    m.add_box({0.0f, 0.065f, court_cz - 6.4f}, {10.8f, 0.008f, 0.08f}, line_w);
    m.add_box({0.0f, 0.065f, court_cz + 6.4f}, {10.8f, 0.008f, 0.08f}, line_w);
    m.add_box({-10.8f, 0.065f, court_cz}, {0.08f, 0.008f, 6.48f}, line_w);
    m.add_box({ 10.8f, 0.065f, court_cz}, {0.08f, 0.008f, 6.48f}, line_w);
    m.add_box({  0.0f, 0.065f, court_cz}, {0.08f, 0.008f, 6.40f}, line_w);
    // Center court red circle + painted key boxes
    m.add_cylinder_y({0.0f, 0.062f, court_cz}, 1.85f, 1.85f, 0.012f, 16, {0.86f, 0.36f, 0.24f, 1.0f});
    m.add_cylinder_y({0.0f, 0.068f, court_cz}, 1.65f, 1.65f, 0.012f, 16, court);
    m.add_box({-8.6f, 0.066f, court_cz}, {2.2f, 0.008f, 2.1f}, {0.84f, 0.36f, 0.24f, 1.0f});
    m.add_box({ 8.6f, 0.066f, court_cz}, {2.2f, 0.008f, 2.1f}, {0.84f, 0.36f, 0.24f, 1.0f});

    // Dual Steel Basketball Hoops (West & East ends)
    for (int side = -1; side <= 1; side += 2) {
        const float sx = static_cast<float>(side);
        const float px = sx * 12.1f;
        m.add_box({px, 0.35f, court_cz}, {0.55f, 0.35f, 0.55f}, concrete);
        m.add_box({px, 1.95f, court_cz}, {0.14f, 1.65f, 0.14f}, {0.22f, 0.44f, 0.36f, 1.0f});
        m.add_box({px - sx * 0.65f, 3.45f, court_cz}, {0.72f, 0.11f, 0.11f}, {0.22f, 0.44f, 0.36f, 1.0f});
        // Backboard + red shooter square + orange rim!
        m.add_box({px - sx * 1.28f, 3.45f, court_cz}, {0.06f, 0.62f, 0.96f}, {0.96f, 0.97f, 0.98f, 1.0f});
        m.add_box({px - sx * 1.35f, 3.28f, court_cz}, {0.02f, 0.24f, 0.32f}, {0.88f, 0.22f, 0.18f, 1.0f});
        m.add_box({px - sx * 1.56f, 3.06f, court_cz}, {0.26f, 0.03f, 0.26f}, {0.96f, 0.44f, 0.12f, 1.0f});
    }
    // Stray basketball resting on the court + sideline team benches & flip scoreboard!
    m.add_ellipsoid({2.4f, 0.18f, court_cz - 1.2f}, {0.15f, 0.15f, 0.15f}, 6, 10, {0.92f, 0.42f, 0.12f, 1.0f});
    for (float bx : {-5.4f, 5.4f}) {
        m.add_box({bx, 0.24f, court_cz - 7.55f}, {1.65f, 0.24f, 0.34f}, {0.64f, 0.44f, 0.24f, 1.0f});
        m.add_box({bx, 0.50f, court_cz - 7.55f}, {1.70f, 0.04f, 0.38f}, {0.72f, 0.52f, 0.30f, 1.0f});
    }
    m.add_box({0.0f, 0.48f, court_cz - 7.55f}, {0.85f, 0.48f, 0.28f}, {0.26f, 0.32f, 0.36f, 1.0f});
    m.add_box({-0.36f, 0.96f, court_cz - 7.55f}, {0.26f, 0.22f, 0.08f}, {0.88f, 0.20f, 0.18f, 1.0f});
    m.add_box({ 0.36f, 0.96f, court_cz - 7.55f}, {0.26f, 0.22f, 0.08f}, {0.18f, 0.48f, 0.84f, 1.0f});

    // Red Rubberized Running Track & Green Infield Lawn
    m.add_box({0.0f, 0.025f, track_cz}, {21.5f, 0.025f, 9.6f}, track);
    m.add_box({0.0f, 0.040f, track_cz}, {15.5f, 0.020f, 5.4f}, grass);
    for (int lane = 0; lane < 4; ++lane) {
        const float lz = track_cz - 8.6f + static_cast<float>(lane) * 0.95f;
        m.add_box({0.0f, 0.056f, lz}, {20.2f, 0.006f, 0.05f}, line_w);
        const float lz2 = track_cz + 8.6f - static_cast<float>(lane) * 0.95f;
        m.add_box({0.0f, 0.056f, lz2}, {20.2f, 0.006f, 0.05f}, line_w);
    }

    // North Stepped Concrete Sports Bleachers
    const float bz = track_cz + 11.4f;
    for (int step = 0; step < 4; ++step) {
        const float sy = 0.28f + static_cast<float>(step) * 0.42f;
        const float sz = bz - 1.2f + static_cast<float>(step) * 0.72f;
        m.add_box({0.0f, sy * 0.5f, sz}, {15.5f, sy * 0.5f, 0.36f}, concrete);
        m.add_box({0.0f, sy + 0.03f, sz}, {15.5f, 0.03f, 0.34f}, {0.66f, 0.44f, 0.24f, 1.0f});
    }
    // Horizontal Pull-Up Bars
    for (int b = 0; b < 3; ++b) {
        const float bx = -18.5f + static_cast<float>(b) * 1.9f;
        const float bh = 2.0f + 0.25f * static_cast<float>(b);
        m.add_cylinder_y({bx, 0.0f, track_cz - 10.5f}, 0.045f, 0.045f, bh, 6, {0.26f, 0.58f, 0.84f, 1.0f});
        m.add_cylinder_y({bx + 1.5f, 0.0f, track_cz - 10.5f}, 0.045f, 0.045f, bh, 6, {0.26f, 0.58f, 0.84f, 1.0f});
        m.add_box({bx + 0.75f, bh, track_cz - 10.5f}, {0.78f, 0.035f, 0.035f}, {0.88f, 0.90f, 0.92f, 1.0f});
    }
}

inline void add_tuck_shop_pavilion(MeshData& op, MeshData& sign_m, float cx, float cz) {
    const Vec4 wall_c{0.92f, 0.88f, 0.76f, 1.0f};
    const Vec4 wood_c{0.58f, 0.36f, 0.20f, 1.0f};
    const Vec4 red_a{0.86f, 0.22f, 0.18f, 1.0f};
    const Vec4 wht_a{0.96f, 0.95f, 0.90f, 1.0f};

    op.add_box({cx, 1.35f, cz - 1.2f}, {2.65f, 1.35f, 0.65f}, wall_c); // Rear booth body
    op.add_box({cx, 0.48f, cz + 0.95f}, {2.65f, 0.48f, 0.45f}, {0.38f, 0.56f, 0.46f, 1.0f}); // Counter base
    op.add_box({cx, 0.96f, cz + 0.98f}, {2.72f, 0.05f, 0.52f}, wood_c); // Counter top
    op.add_box({cx - 2.52f, 1.40f, cz + 0.95f}, {0.10f, 1.40f, 0.10f}, wood_c);
    op.add_box({cx + 2.52f, 1.40f, cz + 0.95f}, {0.10f, 1.40f, 0.10f}, wood_c);
    // Striped 90s awning roof
    for (int i = 0; i < 8; ++i) {
        const float sx = (cx - 2.45f) + (static_cast<float>(i) + 0.5f) * (4.90f / 8.0f);
        op.add_box({sx, 2.74f, cz + 0.15f}, {0.31f, 0.09f, 1.75f}, (i % 2 == 0) ? red_a : wht_a);
    }
    // Retro blue ice-cream freezer + snack jars on shelves
    op.add_box({cx + 1.85f, 0.44f, cz + 0.95f}, {0.58f, 0.44f, 0.38f}, {0.26f, 0.66f, 0.90f, 1.0f});
    for (int j = 0; j < 5; ++j) {
        const float jx = cx - 1.6f + static_cast<float>(j) * 0.72f;
        op.add_box({jx, 1.56f, cz - 0.50f}, {0.18f, 0.22f, 0.16f},
                   (j % 2 == 0) ? Vec4{0.96f, 0.58f, 0.16f, 1.0f} : Vec4{0.92f, 0.28f, 0.26f, 1.0f});
    }
    // Textured Tuck Shop Signboard on front fascia + beverage crates & patio stool set!
    add_sign_quad_xy(sign_m, cx - 2.35f, cx + 2.35f, 2.02f, 2.66f, cz + 1.94f, false,
                     0.0f, 256.0f, 512.0f, 512.0f);
    op.add_box({cx - 2.25f, 0.28f, cz + 1.75f}, {0.36f, 0.28f, 0.36f}, {0.94f, 0.56f, 0.14f, 1.0f});
    op.add_box({cx - 2.25f, 0.68f, cz + 1.75f}, {0.34f, 0.14f, 0.34f}, {0.24f, 0.64f, 0.36f, 1.0f});
    for (float sx : {cx - 0.9f, cx + 0.9f}) {
        op.add_cylinder_y({sx, 0.0f, cz + 2.45f}, 0.20f, 0.18f, 0.46f, 8, red_a);
    }
}

inline void add_school_room_interior(MeshData& op, MeshData& sign_m, const MegaRoomRecord& r, Pcg32& rng) {
    const float xm = 0.5f * (r.min_x + r.max_x);
    const float zm = 0.5f * (r.min_z + r.max_z);
    const float fy = r.floor_y;
    const float wy = r.ceiling_y - r.floor_y;
    const Vec4 wall_cr{0.92f, 0.89f, 0.78f, 1.0f};
    const Vec4 dado_gr{0.60f, 0.73f, 0.62f, 1.0f};
    const Vec4 frame_br{0.46f, 0.30f, 0.18f, 1.0f};
    const Vec4 wood{0.72f, 0.52f, 0.30f, 1.0f};
    const Vec4 floor_c = (r.facility == MegaFacilityKind::ComputerRoom)
        ? Vec4{0.48f, 0.58f, 0.68f, 1.0f}
        : ((r.facility == MegaFacilityKind::Infirmary) ? Vec4{0.84f, 0.88f, 0.86f, 1.0f} : Vec4{0.68f, 0.65f, 0.58f, 1.0f});

    // Floor slab & ceiling slab + overhead fluorescent strip
    op.add_box({xm, fy - 0.12f, zm}, {0.5f * (r.max_x - r.min_x), 0.12f, 0.5f * (r.max_z - r.min_z)}, floor_c);
    op.add_box({xm, r.ceiling_y + 0.12f, zm}, {0.5f * (r.max_x - r.min_x), 0.12f, 0.5f * (r.max_z - r.min_z)}, {0.93f, 0.92f, 0.88f, 1.0f});
    op.add_box({xm, r.ceiling_y - 0.06f, zm}, {0.85f, 0.04f, 0.12f}, {0.99f, 0.98f, 0.88f, 1.0f});

    // Partition walls (north, south, outer wall, and corridor-facing wall with open doorway!)
    op.add_box({xm, fy + 0.5f * wy, r.min_z}, {0.5f * (r.max_x - r.min_x), 0.5f * wy, 0.09f}, wall_cr);
    op.add_box({xm, fy + 0.55f, r.min_z}, {0.5f * (r.max_x - r.min_x) - 0.05f, 0.55f, 0.105f}, dado_gr);
    op.add_box({xm, fy + 0.5f * wy, r.max_z}, {0.5f * (r.max_x - r.min_x), 0.5f * wy, 0.09f}, wall_cr);
    const float outer_x = (r.door_side == 3u) ? r.min_x : r.max_x;
    const float door_wx = (r.door_side == 3u) ? r.max_x : r.min_x;
    // Outer wall with generous sunlit window opening!
    op.add_box({outer_x, fy + 0.55f, zm}, {0.10f, 0.55f, 0.5f * (r.max_z - r.min_z)}, wall_cr);
    op.add_box({outer_x, r.ceiling_y - 0.42f, zm}, {0.10f, 0.42f, 0.5f * (r.max_z - r.min_z)}, wall_cr);
    op.add_box({outer_x, fy + 1.12f, zm}, {0.13f, 0.04f, 0.5f * (r.max_z - r.min_z)}, frame_br);
    add_wall_with_door_z(op, door_wx, r.min_z, r.max_z, fy, r.ceiling_y, r.door_z, 0.88f, 2.25f, 0.16f, wall_cr, frame_br);

    // Facility-specific furniture (keeping central doorway aisle cleanly navigable!)
    const float back_x = (r.door_side == 3u) ? (r.min_x + 0.85f) : (r.max_x - 0.85f);
    switch (r.facility) {
        case MegaFacilityKind::ScienceLab: {
            // Black slate lab benches with chrome faucets & colorful glass flasks
            for (int k = -1; k <= 1; k += 2) {
                const float bz = zm + static_cast<float>(k) * 1.15f;
                op.add_box({xm, fy + 0.44f, bz}, {1.65f, 0.44f, 0.42f}, {0.22f, 0.24f, 0.28f, 1.0f});
                op.add_box({xm, fy + 0.90f, bz}, {1.70f, 0.04f, 0.46f}, {0.12f, 0.14f, 0.16f, 1.0f});
                op.add_cylinder_y({xm - 0.55f, fy + 0.92f, bz}, 0.08f, 0.04f, 0.22f, 7, {0.20f, 0.86f, 0.98f, 1.0f});
                op.add_cylinder_y({xm + 0.45f, fy + 0.92f, bz}, 0.08f, 0.04f, 0.20f, 7, {0.98f, 0.42f, 0.68f, 1.0f});
            }
            break;
        }
        case MegaFacilityKind::ComputerRoom: {
            // Rows of beige 90s CRT monitors with glowing cyan screens!
            for (int row = -1; row <= 1; row += 2) {
                const float bz = zm + static_cast<float>(row) * 1.18f;
                op.add_box({xm, fy + 0.39f, bz}, {1.85f, 0.39f, 0.36f}, {0.82f, 0.80f, 0.74f, 1.0f});
                for (int c = -1; c <= 1; ++c) {
                    const float cx = xm + static_cast<float>(c) * 1.05f;
                    op.add_box({cx, fy + 0.98f, bz}, {0.20f, 0.18f, 0.20f}, {0.86f, 0.83f, 0.74f, 1.0f});
                    op.add_box({cx, fy + 0.99f, bz + 0.18f}, {0.16f, 0.13f, 0.03f}, {0.28f, 0.82f, 0.98f, 1.0f});
                }
            }
            break;
        }
        case MegaFacilityKind::Library: {
            // Tall wooden bookshelves packed with colorful books + reading table
            for (int s = -1; s <= 1; s += 2) {
                const float sz = (s < 0) ? (r.min_z + 0.45f) : (r.max_z - 0.45f);
                op.add_box({xm, fy + 1.08f, sz}, {1.85f, 1.08f, 0.24f}, {0.48f, 0.32f, 0.18f, 1.0f});
                for (int sh = 0; sh < 4; ++sh) {
                    const float by = fy + 0.42f + static_cast<float>(sh) * 0.46f;
                    const Vec4 bc = (sh % 2 == 0) ? Vec4{0.82f, 0.28f, 0.24f, 1.0f} : Vec4{0.24f, 0.52f, 0.78f, 1.0f};
                    op.add_box({xm, by, sz + (s < 0 ? 0.12f : -0.12f)}, {1.65f, 0.16f, 0.10f}, bc);
                }
            }
            op.add_box({back_x, fy + 0.40f, zm}, {0.55f, 0.40f, 0.95f}, wood);
            op.add_cylinder_y({back_x, fy + 0.82f, zm}, 0.14f, 0.08f, 0.22f, 7, {0.16f, 0.68f, 0.34f, 1.0f});
            break;
        }
        case MegaFacilityKind::MusicArtRoom: {
            // Upright classroom piano + painting easels with colorful art canvases
            op.add_box({back_x, fy + 0.64f, zm}, {0.34f, 0.64f, 0.78f}, {0.22f, 0.14f, 0.10f, 1.0f});
            op.add_box({back_x + (r.door_side == 3u ? 0.22f : -0.22f), fy + 0.74f, zm}, {0.12f, 0.04f, 0.72f}, {0.97f, 0.97f, 0.95f, 1.0f});
            for (int e = -1; e <= 1; e += 2) {
                const float ez = zm + static_cast<float>(e) * 1.25f;
                op.add_box({xm, fy + 0.75f, ez}, {0.06f, 0.75f, 0.35f}, wood);
                op.add_box({xm + 0.06f, fy + 1.15f, ez}, {0.03f, 0.36f, 0.44f},
                           (e < 0) ? Vec4{0.98f, 0.78f, 0.26f, 1.0f} : Vec4{0.34f, 0.76f, 0.94f, 1.0f});
            }
            break;
        }
        case MegaFacilityKind::TeachersOffice: {
            // Crowded desks with exam stacks + green steel filing cabinets
            op.add_box({back_x, fy + 0.95f, r.min_z + 0.75f}, {0.32f, 0.95f, 0.48f}, {0.36f, 0.52f, 0.44f, 1.0f});
            op.add_box({xm, fy + 0.39f, zm - 1.05f}, {0.95f, 0.39f, 0.45f}, wood);
            op.add_box({xm, fy + 0.39f, zm + 1.05f}, {0.95f, 0.39f, 0.45f}, wood);
            op.add_box({xm - 0.25f, fy + 0.88f, zm - 1.05f}, {0.22f, 0.10f, 0.18f}, {0.96f, 0.96f, 0.94f, 1.0f});
            break;
        }
        case MegaFacilityKind::Infirmary: {
            // White clinic exam bed + red-cross cabinet + privacy screen
            op.add_box({back_x, fy + 0.36f, zm - 0.85f}, {0.52f, 0.36f, 0.98f}, {0.95f, 0.97f, 0.98f, 1.0f});
            op.add_box({back_x, fy + 0.76f, zm - 1.55f}, {0.42f, 0.08f, 0.22f}, {0.82f, 0.92f, 0.98f, 1.0f});
            op.add_box({xm, fy + 0.95f, zm + 1.15f}, {0.34f, 0.95f, 0.42f}, {0.94f, 0.96f, 0.97f, 1.0f});
            op.add_box({xm, fy + 1.38f, zm + 0.71f}, {0.16f, 0.05f, 0.02f}, {0.90f, 0.18f, 0.18f, 1.0f});
            op.add_box({xm, fy + 1.38f, zm + 0.71f}, {0.05f, 0.16f, 0.02f}, {0.90f, 0.18f, 0.18f, 1.0f});
            break;
        }
        case MegaFacilityKind::Classroom:
        default: {
            // Classic 90s Classroom: Green chalkboard + teacher's podium + denser student desks, chairs & backpacks!
            add_sign_quad_xy(sign_m, r.min_x + 0.9f, r.max_x - 0.9f, fy + 1.05f, fy + 2.25f,
                             r.min_z + 0.14f, false, 512.0f, 256.0f, 1024.0f, 512.0f);
            op.add_box({xm, fy + 0.48f, r.min_z + 0.85f}, {0.65f, 0.48f, 0.32f}, wood);
            op.add_box({xm, fy + 0.99f, r.min_z + 0.82f}, {0.24f, 0.04f, 0.16f}, {0.96f, 0.95f, 0.90f, 1.0f});
            for (int r_i = 0; r_i < 3; ++r_i) {
                const float dz = zm - 0.45f + static_cast<float>(r_i) * 1.05f;
                if (dz > r.max_z - 0.65f) break;
                for (float dx : {-1.15f, 0.0f, 1.15f}) {
                    if (xm + dx < r.min_x + 0.72f || xm + dx > r.max_x - 0.72f) continue;
                    op.add_box({xm + dx, fy + 0.38f, dz}, {0.44f, 0.38f, 0.26f}, wood);
                    op.add_box({xm + dx, fy + 0.24f, dz + 0.40f}, {0.22f, 0.24f, 0.20f}, {0.52f, 0.36f, 0.22f, 1.0f});
                    op.add_box({xm + dx, fy + 0.56f, dz + 0.56f}, {0.22f, 0.18f, 0.04f}, {0.52f, 0.36f, 0.22f, 1.0f});
                    if (rng.next_bool(0.68f)) {
                        op.add_box({xm + dx - 0.08f, fy + 0.79f, dz}, {0.16f, 0.03f, 0.14f}, {0.96f, 0.95f, 0.90f, 1.0f});
                    }
                    if (rng.next_bool(0.35f)) {
                        op.add_box({xm + dx + 0.26f, fy + 0.42f, dz + 0.42f}, {0.09f, 0.18f, 0.14f},
                                   rng.next_bool(0.5f) ? Vec4{0.22f, 0.44f, 0.76f, 1.0f} : Vec4{0.82f, 0.26f, 0.24f, 1.0f});
                    }
                }
            }
            break;
        }
    }
}

} // namespace

MegaVenueBundle build_mega_school_meshes(const ExteriorVenueSpec& ev) {
    MegaVenueBundle bundle{};
    Pcg32 rng(splitmix64(ev.mega_seed ^ 0x5C40013E54ULL), 0x905C4009ULL);

    // Mood-aware outdoor sunlight & sky colors!
    Vec4 sky_lo{0.60f, 0.84f, 0.99f, 1.0f}, sky_hi{0.30f, 0.64f, 0.96f, 1.0f};
    Vec4 cloud_c{0.98f, 0.99f, 1.00f, 1.0f}, sun_c{1.00f, 0.94f, 0.50f, 1.0f};
    Vec4 grass{0.34f, 0.65f, 0.30f, 1.0f}, concrete{0.78f, 0.77f, 0.72f, 1.0f};
    Vec4 track{0.80f, 0.34f, 0.23f, 1.0f}, court{0.25f, 0.54f, 0.42f, 1.0f};
    Vec4 line_w{0.96f, 0.97f, 0.94f, 1.0f};
    Vec4 trunk{0.44f, 0.29f, 0.16f, 1.0f};
    Vec4 l_dk{0.16f, 0.46f, 0.21f, 1.0f}, l_md{0.24f, 0.62f, 0.28f, 1.0f}, l_lt{0.36f, 0.76f, 0.36f, 1.0f};
    bool show_sun = true;
    bundle.sky_color = {0.58f, 0.82f, 0.98f};
    bundle.skyline_night_mix = 0.12f;

    if (ev.school_mood == SchoolTimeMood::RainyRecess) {
        sky_lo = {0.54f, 0.63f, 0.74f, 1.0f}; sky_hi = {0.36f, 0.44f, 0.56f, 1.0f};
        cloud_c = {0.72f, 0.76f, 0.82f, 1.0f};
        grass = {0.22f, 0.46f, 0.26f, 1.0f}; concrete = {0.58f, 0.60f, 0.62f, 1.0f};
        track = {0.58f, 0.28f, 0.22f, 1.0f}; court = {0.20f, 0.40f, 0.36f, 1.0f};
        l_dk = {0.12f, 0.34f, 0.19f, 1.0f}; l_md = {0.17f, 0.45f, 0.24f, 1.0f}; l_lt = {0.24f, 0.54f, 0.29f, 1.0f};
        show_sun = false;
        bundle.sky_color = {0.52f, 0.62f, 0.73f};
        bundle.skyline_night_mix = 0.28f;
    } else if (ev.school_mood == SchoolTimeMood::EveningDusk) {
        sky_lo = {0.98f, 0.56f, 0.28f, 1.0f}; sky_hi = {0.30f, 0.24f, 0.56f, 1.0f};
        cloud_c = {0.98f, 0.70f, 0.48f, 1.0f}; sun_c = {1.00f, 0.64f, 0.22f, 1.0f};
        grass = {0.22f, 0.42f, 0.24f, 1.0f}; concrete = {0.68f, 0.58f, 0.52f, 1.0f};
        track = {0.68f, 0.29f, 0.21f, 1.0f}; court = {0.22f, 0.36f, 0.34f, 1.0f};
        l_dk = {0.14f, 0.30f, 0.17f, 1.0f}; l_md = {0.20f, 0.40f, 0.21f, 1.0f}; l_lt = {0.30f, 0.48f, 0.24f, 1.0f};
        bundle.sky_color = {0.88f, 0.52f, 0.34f};
        bundle.skyline_night_mix = 0.62f;
    }

    MegaChunkData ch_campus{};    ch_campus.glossiness = 0.18f;    ch_campus.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_buildings{}; ch_buildings.glossiness = 0.22f; ch_buildings.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_rooms{};     ch_rooms.glossiness = 0.20f;     ch_rooms.pass = MegaChunkPass::OpaqueScene;
    MegaChunkData ch_glass{};     ch_glass.glossiness = 0.60f;     ch_glass.pass = MegaChunkPass::TranslucentScene;
    MegaChunkData ch_signs{};     ch_signs.glossiness = 0.16f;     ch_signs.pass = MegaChunkPass::TexturedSignage;
    MegaChunkData ch_skyline{};   ch_skyline.glossiness = 0.25f;   ch_skyline.pass = MegaChunkPass::InteriorMappingSkyline;

    // 1. Open-Air Sky Dome, Campus Grounds, Perimeter Brick Fence & Trees!
    add_sky_dome_backdrop(ch_campus.mesh, sky_lo, sky_hi, cloud_c, sun_c, show_sun);
    ch_campus.mesh.add_box({0.0f, -0.15f, 36.0f}, {72.0f, 0.15f, 44.0f}, grass); // Vast green campus turf
    ch_campus.mesh.add_box({0.0f, -0.02f, 20.0f}, {34.0f, 0.04f, 20.0f}, concrete); // Paved campus quad

    // Perimeter brick campus wall & green iron fence posts around z = 65 & |x| = 38
    const Vec4 brick{0.76f, 0.42f, 0.30f, 1.0f};
    const Vec4 roof_tile{0.76f, 0.28f, 0.22f, 1.0f};
    const Vec4 facade_cr{0.92f, 0.89f, 0.78f, 1.0f};
    const Vec4 dado_gr{0.58f, 0.72f, 0.62f, 1.0f};
    const Vec4 rail_c{0.82f, 0.84f, 0.86f, 1.0f};
    const Vec4 wood_tr{0.58f, 0.42f, 0.26f, 1.0f};

    ch_campus.mesh.add_box({0.0f, 0.85f, 66.0f}, {38.0f, 0.85f, 0.25f}, brick);
    ch_campus.mesh.add_box({-38.0f, 0.85f, 34.0f}, {0.25f, 0.85f, 32.0f}, brick);
    ch_campus.mesh.add_box({ 38.0f, 0.85f, 34.0f}, {0.25f, 0.85f, 32.0f}, brick);

    // 18 Lush Layered Campus Trees framing the courtyard & sports field!
    for (int i = 0; i < 9; ++i) {
        const float tx = -33.0f + static_cast<float>(i) * 8.25f;
        add_campus_tree(ch_campus.mesh, tx, 0.0f, 67.8f, 1.15f + 0.12f * (i % 3), trunk, l_dk, l_md, l_lt, i);
    }
    for (int i = 0; i < 5; ++i) {
        const float tz = 38.0f + static_cast<float>(i) * 6.5f;
        add_campus_tree(ch_campus.mesh, -35.8f, 0.0f, tz, 1.08f, trunk, l_dk, l_md, l_lt, i);
        add_campus_tree(ch_campus.mesh,  35.8f, 0.0f, tz, 1.12f, trunk, l_dk, l_md, l_lt, i + 1);
    }

    // 2. Classic 7 Recessed Openable Hallway Locker Carcasses right outside restroom doorway (x in [-5.05, -1.55])!
    {
        const Vec4 l_body{0.46f, 0.56f, 0.52f, 1.0f};
        const Vec4 l_in{0.24f, 0.30f, 0.28f, 1.0f};
        ch_buildings.mesh.add_box({-3.30f, 0.98f, 0.10f}, {1.76f, 0.98f, 0.04f}, l_body);
        ch_buildings.mesh.add_box({-3.30f, 1.94f, 0.30f}, {1.76f, 0.03f, 0.24f}, l_body);
        ch_buildings.mesh.add_box({-3.30f, 0.04f, 0.30f}, {1.76f, 0.04f, 0.24f}, l_body);
        for (uint8_t li = 0u; li <= ExteriorVenueSpec::kSchoolLockerCount; ++li) {
            const float lx = -5.05f + static_cast<float>(li) * 0.50f;
            ch_buildings.mesh.add_box({lx, 0.98f, 0.30f}, {0.02f, 0.94f, 0.22f}, l_in);
        }
    }

    // 3. Archetype-Specific Multi-Story Teaching Building Architecture!
    constexpr float kF1 = 0.0f, kF2 = 3.80f, kF3 = 7.60f, kH = 3.45f;
    if (ev.edition == ExteriorEdition::MegaA) {
        // U-Shape Courtyard Campus: South 3F Teaching Block + West & East 3F Wings!
        add_sports_playground(ch_campus.mesh, 29.0f, 47.0f, 13.0f, grass, track, court, line_w, concrete);
        add_tuck_shop_pavilion(ch_campus.mesh, ch_signs.mesh, -18.4f, 13.0f);

        // Campus Bicycle Shed on East Courtyard (with stylized parked 90s bicycles!)
        ch_campus.mesh.add_box({18.5f, 2.35f, 12.75f}, {3.0f, 0.08f, 2.25f}, {0.24f, 0.54f, 0.78f, 1.0f});
        for (int p = -1; p <= 1; p += 2) {
            for (int q = -1; q <= 1; q += 2) {
                ch_campus.mesh.add_cylinder_y({18.5f + p * 2.7f, 0.0f, 12.75f + q * 1.9f}, 0.06f, 0.06f, 2.35f, 6, rail_c);
            }
        }
        for (int bi = 0; bi < 4; ++bi) {
            const float bx = 16.4f + static_cast<float>(bi) * 1.35f;
            const Vec4 bike_c = (bi % 2 == 0) ? Vec4{0.16f, 0.42f, 0.34f, 1.0f} : Vec4{0.76f, 0.22f, 0.20f, 1.0f};
            ch_campus.mesh.add_box({bx, 0.34f, 12.1f}, {0.06f, 0.34f, 0.34f}, {0.14f, 0.15f, 0.18f, 1.0f});
            ch_campus.mesh.add_box({bx, 0.34f, 13.4f}, {0.06f, 0.34f, 0.34f}, {0.14f, 0.15f, 0.18f, 1.0f});
            ch_campus.mesh.add_box({bx, 0.68f, 12.75f}, {0.05f, 0.05f, 0.65f}, bike_c);
            ch_campus.mesh.add_box({bx, 0.94f, 12.15f}, {0.24f, 0.03f, 0.03f}, rail_c);
        }

        // South Corridor Restroom-Side Wall (0..11.4m, with 1F open restroom doorway!)
        add_wall_with_door_x(ch_buildings.mesh, -28.0f, 28.0f, 0.06f, kF1, kF1 + kH, 0.0f, 0.58f, 2.24f, 0.14f, facade_cr, wood_tr);
        ch_buildings.mesh.add_box({0.0f, kF2 + 0.5f * kH, 0.06f}, {28.0f, 0.5f * kH, 0.08f}, facade_cr);
        ch_buildings.mesh.add_box({0.0f, kF3 + 0.5f * kH, 0.06f}, {28.0f, 0.5f * kH, 0.08f}, facade_cr);

        // 3 Stacked U-Shape Floor Slabs + Parapet Balconies + Veranda Columns + Red Roof Eaves!
        for (int fl = 0; fl < 3; ++fl) {
            const float fy = static_cast<float>(fl) * 3.80f;
            const Vec4 slab_c{0.76f, 0.74f, 0.68f, 1.0f};
            // South + West + East corridor slabs
            ch_buildings.mesh.add_box({0.0f, fy - 0.14f, 2.23f}, {28.2f, 0.14f, 2.23f}, slab_c);
            ch_buildings.mesh.add_box({-25.8f, fy - 0.14f, 17.4f}, {2.2f, 0.14f, 13.2f}, slab_c);
            ch_buildings.mesh.add_box({ 25.8f, fy - 0.14f, 17.4f}, {2.2f, 0.14f, 13.2f}, slab_c);
            // Corridor columns along courtyard edge (keep center x=0 wide open on all 3 floors!)
            for (float cx = -24.0f; cx <= 24.0f; cx += 6.0f) {
                if (std::fabs(cx) < 4.5f) continue;
                ch_buildings.mesh.add_box({cx, fy + 0.5f * kH, 4.35f}, {0.22f, 0.5f * kH, 0.22f}, facade_cr);
            }
            for (float cz = 8.0f; cz <= 28.0f; cz += 5.0f) {
                ch_buildings.mesh.add_box({-23.65f, fy + 0.5f * kH, cz}, {0.22f, 0.5f * kH, 0.22f}, facade_cr);
                ch_buildings.mesh.add_box({ 23.65f, fy + 0.5f * kH, cz}, {0.22f, 0.5f * kH, 0.22f}, facade_cr);
            }
            // Waist-high open-air balcony parapets on 2F & 3F overlooking the sunny courtyard!
            if (fl >= 1) {
                ch_buildings.mesh.add_box({0.0f, fy + 0.54f, 4.36f}, {23.6f, 0.54f, 0.10f}, dado_gr);
                ch_buildings.mesh.add_box({0.0f, fy + 1.12f, 4.36f}, {23.6f, 0.05f, 0.14f}, rail_c);
                ch_buildings.mesh.add_box({-23.65f, fy + 0.54f, 16.2f}, {0.10f, 0.54f, 11.8f}, dado_gr);
                ch_buildings.mesh.add_box({-23.65f, fy + 1.12f, 16.2f}, {0.14f, 0.05f, 11.8f}, rail_c);
                ch_buildings.mesh.add_box({ 23.65f, fy + 0.54f, 16.2f}, {0.10f, 0.54f, 11.8f}, dado_gr);
                ch_buildings.mesh.add_box({ 23.65f, fy + 1.12f, 16.2f}, {0.14f, 0.05f, 11.8f}, rail_c);
            }
        }
        // 2F North Stair Landings & Bypass Walkways + 3F Top Stair Landings
        ch_buildings.mesh.add_box({-26.0f, kF2 - 0.14f, 39.0f}, {5.8f, 0.14f, 1.6f}, concrete);
        ch_buildings.mesh.add_box({ 26.0f, kF2 - 0.14f, 39.0f}, {5.8f, 0.14f, 1.6f}, concrete);
        ch_buildings.mesh.add_box({-21.9f, kF2 - 0.14f, 32.6f}, {1.7f, 0.14f, 5.0f}, concrete);
        ch_buildings.mesh.add_box({ 21.9f, kF2 - 0.14f, 32.6f}, {1.7f, 0.14f, 5.0f}, concrete);
        ch_buildings.mesh.add_box({-29.8f, kF3 - 0.14f, 29.1f}, {2.0f, 0.14f, 1.5f}, concrete);
        ch_buildings.mesh.add_box({ 29.8f, kF3 - 0.14f, 29.1f}, {2.0f, 0.14f, 1.5f}, concrete);
        // Parapet guardrails on stair landings
        ch_buildings.mesh.add_box({-26.0f, kF2 + 0.56f, 40.55f}, {5.8f, 0.56f, 0.10f}, dado_gr);
        ch_buildings.mesh.add_box({ 26.0f, kF2 + 0.56f, 40.55f}, {5.8f, 0.56f, 0.10f}, dado_gr);

        // Red-Tiled 90s School Roof Cap raised cleanly & trimmed back from exterior staircases (>= 3.4m headroom!)
        const float y_roof = kF3 + kH + 0.45f;
        ch_buildings.mesh.add_box({  0.0f, y_roof, 2.23f}, {34.6f, 0.30f, 2.8f}, roof_tile);
        ch_buildings.mesh.add_box({-28.8f, y_roof, 16.4f}, { 6.0f, 0.30f, 13.2f}, roof_tile);
        ch_buildings.mesh.add_box({ 28.8f, y_roof, 16.4f}, { 6.0f, 0.30f, 13.2f}, roof_tile);

        // Hallway Bulletin Boards, Potted Plants & Corridor Benches across 1F/2F/3F
        for (int fl = 0; fl < 3; ++fl) {
            const float fy = static_cast<float>(fl) * 3.80f;
            for (float bx : {-15.0f, 15.0f}) {
                ch_buildings.mesh.add_box({bx, fy + 1.55f, 0.22f}, {1.65f, 0.62f, 0.04f}, wood_tr);
                ch_buildings.mesh.add_box({bx, fy + 1.55f, 0.26f}, {1.50f, 0.50f, 0.02f}, {0.22f, 0.44f, 0.34f, 1.0f});
                ch_buildings.mesh.add_box({bx - 0.52f, fy + 1.62f, 0.28f}, {0.24f, 0.18f, 0.01f}, {0.97f, 0.96f, 0.90f, 1.0f});
                ch_buildings.mesh.add_box({bx + 0.36f, fy + 1.50f, 0.28f}, {0.28f, 0.20f, 0.01f}, {0.98f, 0.88f, 0.42f, 1.0f});
            }
            if (fl >= 1) {
                for (float px : {-11.0f, 11.0f}) {
                    ch_buildings.mesh.add_cylinder_y({px, fy, 3.85f}, 0.20f, 0.16f, 0.38f, 7, brick);
                    ch_buildings.mesh.add_ellipsoid({px, fy + 0.72f, 3.85f}, {0.32f, 0.34f, 0.32f}, 5, 7, l_md);
                }
            }
        }

        // Prominent 3D Textured Signage Banners & Campus Directory!
        add_sign_quad_xy(ch_signs.mesh, -7.2f, 7.2f, 3.05f, 4.95f, 4.52f, false, 0.0f, 0.0f, 512.0f, 256.0f);
        add_sign_quad_xy(ch_signs.mesh, -6.4f, 6.4f, 6.95f, 8.65f, 4.52f, false, 512.0f, 0.0f, 1024.0f, 256.0f);
        add_sign_quad_xy(ch_signs.mesh, 2.2f, 5.4f, 1.15f, 2.65f, 0.22f, false, 0.0f, 512.0f, 512.0f, 768.0f);
        add_sign_quad_xy(ch_signs.mesh, -9.8f, -6.2f, 1.15f, 2.65f, 0.22f, false, 512.0f, 512.0f, 1024.0f, 768.0f);
    } else {
        // School MegaB: Twin-Wing Skybridge Campus!
        // Separate Basketball Court (z=43.2) & Running Track (z=56.5) cleanly on the North Playground!
        add_sports_playground(ch_campus.mesh, 43.2f, 56.5f, 26.0f, grass, track, court, line_w, concrete);
        add_tuck_shop_pavilion(ch_campus.mesh, ch_signs.mesh, -24.8f, 46.0f);

        // Restroom-side South Entry Wall
        add_wall_with_door_x(ch_buildings.mesh, -13.6f, 13.6f, 0.06f, kF1, kF1 + kH, 0.0f, 0.58f, 2.24f, 0.14f, facade_cr, wood_tr);

        // West & East Independent 3-Story Academic Wings (x in [-24.2,-13.6] & [13.6,24.2], z in [4.0,32.0])
        for (int fl = 0; fl < 3; ++fl) {
            const float fy = static_cast<float>(fl) * 3.80f;
            const Vec4 slab_c{0.76f, 0.74f, 0.68f, 1.0f};
            ch_buildings.mesh.add_box({-15.7f, fy - 0.14f, 18.0f}, {2.1f, 0.14f, 14.2f}, slab_c);
            ch_buildings.mesh.add_box({ 15.7f, fy - 0.14f, 18.0f}, {2.1f, 0.14f, 14.2f}, slab_c);
            for (float cz = 5.0f; cz <= 31.0f; cz += 5.2f) {
                ch_buildings.mesh.add_box({-13.65f, fy + 0.5f * kH, cz}, {0.22f, 0.5f * kH, 0.22f}, facade_cr);
                ch_buildings.mesh.add_box({ 13.65f, fy + 0.5f * kH, cz}, {0.22f, 0.5f * kH, 0.22f}, facade_cr);
            }
            if (fl >= 1) {
                // Leave Skybridge opening on 2F (z in [15.0, 21.0]) cleanly unobstructed!
                if (fl == 1) {
                    ch_buildings.mesh.add_box({-13.65f, fy + 0.54f,  9.5f}, {0.10f, 0.54f, 5.5f}, dado_gr);
                    ch_buildings.mesh.add_box({-13.65f, fy + 0.54f, 26.5f}, {0.10f, 0.54f, 5.5f}, dado_gr);
                    ch_buildings.mesh.add_box({ 13.65f, fy + 0.54f,  9.5f}, {0.10f, 0.54f, 5.5f}, dado_gr);
                    ch_buildings.mesh.add_box({ 13.65f, fy + 0.54f, 26.5f}, {0.10f, 0.54f, 5.5f}, dado_gr);
                } else {
                    ch_buildings.mesh.add_box({-13.65f, fy + 0.54f, 18.0f}, {0.10f, 0.54f, 14.0f}, dado_gr);
                    ch_buildings.mesh.add_box({ 13.65f, fy + 0.54f, 18.0f}, {0.10f, 0.54f, 14.0f}, dado_gr);
                }
            }
        }
        // HERO 2F PANORAMIC GLASS SKYBRIDGE spanning x in [-13.6, 13.6], z in [15.0, 21.0], y = 3.80!
        const Vec4 steel_bl{0.22f, 0.34f, 0.44f, 1.0f};
        const Vec4 glass_sky{0.68f, 0.88f, 0.98f, 0.22f};
        ch_buildings.mesh.add_box({0.0f, kF2 - 0.18f, 18.0f}, {13.8f, 0.18f, 3.10f}, {0.72f, 0.74f, 0.76f, 1.0f});
        ch_buildings.mesh.add_box({0.0f, kF2 + kH + 0.16f, 18.0f}, {13.8f, 0.18f, 3.15f}, steel_bl);
        // Steel arch ribs + transparent glass curtain sides!
        for (float bx = -12.0f; bx <= 12.0f; bx += 4.0f) {
            ch_buildings.mesh.add_box({bx, kF2 + 0.5f * kH, 15.02f}, {0.12f, 0.5f * kH, 0.12f}, steel_bl);
            ch_buildings.mesh.add_box({bx, kF2 + 0.5f * kH, 20.98f}, {0.12f, 0.5f * kH, 0.12f}, steel_bl);
            ch_buildings.mesh.add_box({bx, kF2 + kH, 18.0f}, {0.12f, 0.12f, 3.05f}, steel_bl);
        }
        add_glass_railing_x(ch_buildings.mesh, ch_glass.mesh, -13.6f, 13.6f, kF2, 15.02f, 2.85f, steel_bl, glass_sky);
        add_glass_railing_x(ch_buildings.mesh, ch_glass.mesh, -13.6f, 13.6f, kF2, 20.98f, 2.85f, steel_bl, glass_sky);

        // 2F & 3F Stair Landings (flush alignment: ZERO overhang over 2F->3F stairs, ZERO Z-fighting!)
        ch_buildings.mesh.add_box({-16.0f, kF2 - 0.14f, 41.0f}, {5.8f, 0.14f, 1.6f}, concrete);
        ch_buildings.mesh.add_box({ 16.0f, kF2 - 0.14f, 41.0f}, {5.8f, 0.14f, 1.6f}, concrete);
        ch_buildings.mesh.add_box({-11.9f, kF2 - 0.14f, 35.6f}, {1.7f, 0.14f, 3.8f}, concrete);
        ch_buildings.mesh.add_box({ 11.9f, kF2 - 0.14f, 35.6f}, {1.7f, 0.14f, 3.8f}, concrete);
        // 3F top landings sit cleanly South of z=32.2 (z in [29.0, 32.2]) -> open sky & >= 3.8m headroom above stairs!
        ch_buildings.mesh.add_box({-19.7f, kF3 - 0.14f, 30.6f}, {2.1f, 0.14f, 1.6f}, concrete);
        ch_buildings.mesh.add_box({ 19.7f, kF3 - 0.14f, 30.6f}, {2.1f, 0.14f, 1.6f}, concrete);
        // Clean waist-high safety parapets around 3F landing outer edges (west/east/south of stair arrival)
        ch_buildings.mesh.add_box({-21.75f, kF3 + 0.54f, 30.6f}, {0.10f, 0.54f, 1.6f}, dado_gr);
        ch_buildings.mesh.add_box({-21.75f, kF3 + 1.10f, 30.6f}, {0.14f, 0.05f, 1.6f}, rail_c);
        ch_buildings.mesh.add_box({ 21.75f, kF3 + 0.54f, 30.6f}, {0.10f, 0.54f, 1.6f}, dado_gr);
        ch_buildings.mesh.add_box({ 21.75f, kF3 + 1.10f, 30.6f}, {0.14f, 0.05f, 1.6f}, rail_c);
        // Safety parapets around 2F North stair landings
        ch_buildings.mesh.add_box({-16.0f, kF2 + 0.54f, 42.55f}, {5.8f, 0.54f, 0.10f}, dado_gr);
        ch_buildings.mesh.add_box({-16.0f, kF2 + 1.12f, 42.55f}, {5.8f, 0.05f, 0.14f}, rail_c);
        ch_buildings.mesh.add_box({ 16.0f, kF2 + 0.54f, 42.55f}, {5.8f, 0.54f, 0.10f}, dado_gr);
        ch_buildings.mesh.add_box({ 16.0f, kF2 + 1.12f, 42.55f}, {5.8f, 0.05f, 0.14f}, rail_c);
        ch_buildings.mesh.add_box({-21.75f, kF2 + 0.54f, 41.0f}, {0.10f, 0.54f, 1.6f}, dado_gr);
        ch_buildings.mesh.add_box({ 21.75f, kF2 + 0.54f, 41.0f}, {0.10f, 0.54f, 1.6f}, dado_gr);

        // Red-Tiled Roofs over West & East Academic Wings — pulled cleanly back to z <= 27.6 (100% open sky over 3F
        // stair landings & 2F->3F stairs!) with a bright cream ceiling soffit underneath so no dark-red slab looms!
        const float y_roof = kF3 + kH + 0.55f;
        ch_buildings.mesh.add_box({-19.0f, y_roof - 0.18f, 15.4f}, {6.1f, 0.10f, 12.1f}, facade_cr);
        ch_buildings.mesh.add_box({ 19.0f, y_roof - 0.18f, 15.4f}, {6.1f, 0.10f, 12.1f}, facade_cr);
        ch_buildings.mesh.add_box({-19.0f, y_roof + 0.14f, 15.4f}, {6.2f, 0.22f, 12.2f}, roof_tile);
        ch_buildings.mesh.add_box({ 19.0f, y_roof + 0.14f, 15.4f}, {6.2f, 0.22f, 12.2f}, roof_tile);

        // Corridor Bulletin Boards, Potted Plants & Courtyard Benches in Twin-Wing Campus
        for (float pz : {8.5f, 14.5f, 22.5f, 29.5f}) {
            ch_campus.mesh.add_box({-9.8f, 0.25f, pz}, {0.38f, 0.25f, 1.15f}, wood_tr);
            ch_campus.mesh.add_box({ 9.8f, 0.25f, pz}, {0.38f, 0.25f, 1.15f}, wood_tr);
            if (rng.next_bool(0.70f)) {
                ch_campus.mesh.add_cylinder_y({-9.8f, 0.0f, pz + 1.65f}, 0.24f, 0.20f, 0.42f, 7, brick);
                ch_campus.mesh.add_ellipsoid({-9.8f, 0.78f, pz + 1.65f}, {0.38f, 0.38f, 0.38f}, 5, 7, l_md);
            }
        }
        // Skybridge indoor planters & student notice boards
        for (float sx : {-8.5f, 0.0f, 8.5f}) {
            ch_buildings.mesh.add_cylinder_y({sx, kF2, 15.55f}, 0.20f, 0.16f, 0.38f, 7, brick);
            ch_buildings.mesh.add_ellipsoid({sx, kF2 + 0.72f, 15.55f}, {0.32f, 0.34f, 0.32f}, 5, 7, l_lt);
        }

        // Giant Hero Banner mounted cleanly on BOTH faces of the 2F Glass Skybridge!
        add_sign_quad_xy(ch_signs.mesh, -7.8f, 7.8f, kF2 + kH - 0.10f, kF2 + kH + 1.85f, 14.82f, true,
                         0.0f, 0.0f, 512.0f, 256.0f);
        add_sign_quad_xy(ch_signs.mesh, -7.8f, 7.8f, kF2 + kH - 0.10f, kF2 + kH + 1.85f, 21.18f, false,
                         512.0f, 0.0f, 1024.0f, 256.0f);
        add_sign_quad_xy(ch_signs.mesh, 2.2f, 5.4f, 1.15f, 2.65f, 0.22f, false, 0.0f, 512.0f, 512.0f, 768.0f);
    }

    // 4. Exact 1:1 Walkable Staircases for every StairRamp!
    for (uint8_t si = 0u; si < ev.stair_count; ++si) {
        add_staircase_mesh(ch_buildings.mesh, ev.stairs[si], 18,
                           {0.78f, 0.76f, 0.70f, 1.0f}, {0.62f, 0.60f, 0.56f, 1.0f},
                           {0.44f, 0.52f, 0.48f, 1.0f}, {0.82f, 0.84f, 0.86f, 1.0f});
    }

    // 5. All Seed-Driven Procedural Enterable Rooms (3..5 per wing x 2 floors)!
    for (uint8_t ri = 0u; ri < ev.room_count; ++ri) {
        add_school_room_interior(ch_rooms.mesh, ch_signs.mesh, ev.rooms[ri], rng);
    }

    // 6. Distant Interior-Mapped Dormitories & Neighborhood Blocks around campus horizon!
    append_school_distant_buildings(ch_skyline.mesh, ev.mega_seed);

    bundle.chunks.push_back(std::move(ch_campus));
    bundle.chunks.push_back(std::move(ch_buildings));
    bundle.chunks.push_back(std::move(ch_rooms));
    bundle.chunks.push_back(std::move(ch_glass));
    bundle.chunks.push_back(std::move(ch_signs));
    bundle.chunks.push_back(std::move(ch_skyline));
    bundle.finalize_all();
    return bundle;
}

} // namespace gp::app::mega_venues
