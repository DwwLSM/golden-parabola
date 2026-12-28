#pragma once
// =============================================================================
// src/app/exterior_mesh_builder.hpp — 3D Explorable Exterior Venues, Pickups & Bunny Girl NPC
// =============================================================================
// 1. State Invariants:
//    - All exterior venue geometry is constructed in FloorPlanSpec::door_pose
//      canonical local coordinates (doorway threshold at z=0, exterior z>=0.06)
//      and rendered with model = fp.door_pose.to_mat4() — guaranteeing 100%
//      seamless alignment across all 9 world restroom topologies with zero
//      z-fighting or doorway gaps.
//    - Builds all 3 rich theme exteriors:
//        * 90s School Mini-Campus (Hallway + Enterable Classroom + Tuck Shop +
//          Stairwell / Balcony Overlook + Sunlit Schoolyard Vista)
//        * Cyber Nightclub (Neon Foyer + Illuminated Bar Counter + Liquor
//          Shelves + VIP Velvet Booths + DJ Wall + Bunny Girl Server NPC)
//        * Institutional Office (Fluorescent Hallway + Boss's Door + Breakroom
//          Pantry / Water Cooler / Vending + Open Cubicle Edge)
//    - Keeps all character & prop designs clean, PG-13, Toon/Cel-Shaded Low-Poly.
// 2. Ownership & Boundaries:
//    - Pure geometry generation producing MeshData uploaded into rhi::IRenderBackend
//      when theme changes. Zero simulation state mutation.
// 3. Concurrency & Performance Contract:
//    - Built on theme/round transition (cold path); zero per-frame allocations.
// 4. Anti-Patterns / Do-Not List:
//    - NEVER duplicate the interior restroom doorway wall at z=0.00; keep
//      exterior restroom-facing wall strictly at z=0.06 with clean 6cm jambs.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/mesh_builder.hpp"
#include "core/exterior_venue.hpp"

namespace gp::app {

namespace detail_ext {

inline void add_campus_tree(MeshData& m, float tx, float y_ground, float tz, float scale,
                            Vec4 trunk_c, Vec4 leaf_dk, Vec4 leaf_md, Vec4 leaf_lt, int variant) {
    const float trunk_h = 2.65f * scale;
    const float r0 = 0.16f * scale;
    const float r1 = 0.095f * scale;
    // Tapered organic bark trunk + subtle upper fork branches
    m.add_cylinder_y({tx, y_ground, tz}, r0, r1, trunk_h, 8, trunk_c);
    const float fork_y = y_ground + trunk_h * 0.76f;
    m.add_tapered_limb({tx, fork_y, tz}, {tx - 0.36f * scale, fork_y + 0.72f * scale, tz + 0.14f * scale},
                       r1 * 0.75f, r1 * 0.36f, 6, trunk_c, true);
    m.add_tapered_limb({tx, fork_y, tz}, {tx + 0.38f * scale, fork_y + 0.68f * scale, tz - 0.12f * scale},
                       r1 * 0.75f, r1 * 0.36f, 6, trunk_c, true);

    // Layered, soft-faceted rounded multi-cluster canopies (ZERO giant Minecraft cubes!)
    const float cy = y_ground + trunk_h + 0.55f * scale;
    const float flip = (variant % 2 == 0) ? 1.0f : -1.0f;
    m.add_ellipsoid({tx, cy - 0.18f * scale, tz}, {1.05f * scale, 0.62f * scale, 0.98f * scale}, 6, 10, leaf_dk);
    m.add_ellipsoid({tx - 0.48f * flip * scale, cy + 0.16f * scale, tz + 0.18f * scale},
                    {0.78f * scale, 0.58f * scale, 0.76f * scale}, 6, 10, leaf_md);
    m.add_ellipsoid({tx + 0.50f * flip * scale, cy + 0.12f * scale, tz - 0.14f * scale},
                    {0.80f * scale, 0.56f * scale, 0.74f * scale}, 6, 10, leaf_md);
    m.add_ellipsoid({tx + 0.06f * flip * scale, cy + 0.56f * scale, tz + 0.05f * scale},
                    {0.72f * scale, 0.52f * scale, 0.68f * scale}, 6, 10, leaf_lt);
    m.add_ellipsoid({tx - 0.24f * flip * scale, cy + 0.42f * scale, tz - 0.28f * scale},
                    {0.58f * scale, 0.44f * scale, 0.56f * scale}, 5, 8, leaf_lt);
}

inline void add_schoolyard_vista(MeshData& m, float x0, float x1, float z_base, SchoolTimeMood mood) {
    // Unified single-call 90s Campus Schoolyard Vista visible cleanly from BOTH the Hallway/Balcony
    // (x in [0.8, 9.2], z = 2.8..3.4) AND the Classroom outer windows (x in [-5.8, 0.8], z = 7.60)!
    const float xm = 0.5f * (x0 + x1);
    const float hw = 0.5f * (x1 - x0) + 12.0f;
    const float y_ground = -3.40f; // True 2nd-floor elevation above ground-floor schoolyard!
    const float z_far = z_base + 24.5f; // z ~ 27.95 m

    Vec4 sky_lo{0.62f, 0.86f, 0.99f, 1.0f};
    Vec4 sky_hi{0.34f, 0.68f, 0.96f, 1.0f};
    Vec4 grass{0.34f, 0.66f, 0.30f, 1.0f};
    Vec4 concrete{0.78f, 0.77f, 0.72f, 1.0f};
    Vec4 track{0.80f, 0.35f, 0.24f, 1.0f};
    Vec4 court{0.26f, 0.54f, 0.42f, 1.0f};
    Vec4 line_w{0.96f, 0.97f, 0.94f, 1.0f};
    Vec4 cloud{0.98f, 0.99f, 1.00f, 1.0f};
    Vec4 brick{0.82f, 0.48f, 0.34f, 1.0f};
    Vec4 facade_cr{0.90f, 0.87f, 0.78f, 1.0f};
    Vec4 trunk{0.44f, 0.29f, 0.16f, 1.0f};
    Vec4 leaf_dk{0.16f, 0.46f, 0.21f, 1.0f};
    Vec4 leaf_md{0.23f, 0.62f, 0.27f, 1.0f};
    Vec4 leaf_lt{0.34f, 0.76f, 0.35f, 1.0f};
    Vec4 sun_col{1.0f, 0.94f, 0.46f, 1.0f};
    Vec4 win_col{0.72f, 0.88f, 0.98f, 1.0f};
    Vec4 win_fr{0.34f, 0.31f, 0.28f, 1.0f};

    if (mood == SchoolTimeMood::RainyRecess) {
        sky_lo    = {0.54f, 0.64f, 0.74f, 1.0f};
        sky_hi    = {0.36f, 0.44f, 0.56f, 1.0f};
        grass     = {0.22f, 0.46f, 0.26f, 1.0f};
        concrete  = {0.58f, 0.61f, 0.63f, 1.0f};
        track     = {0.58f, 0.28f, 0.22f, 1.0f};
        court     = {0.22f, 0.40f, 0.36f, 1.0f};
        line_w    = {0.78f, 0.82f, 0.84f, 1.0f};
        cloud     = {0.70f, 0.75f, 0.81f, 1.0f};
        brick     = {0.60f, 0.38f, 0.30f, 1.0f};
        facade_cr = {0.70f, 0.72f, 0.70f, 1.0f};
        leaf_dk   = {0.12f, 0.34f, 0.19f, 1.0f};
        leaf_md   = {0.17f, 0.45f, 0.24f, 1.0f};
        leaf_lt   = {0.24f, 0.54f, 0.29f, 1.0f};
        win_col   = {0.54f, 0.66f, 0.78f, 1.0f};
    } else if (mood == SchoolTimeMood::EveningDusk) {
        sky_lo    = {0.98f, 0.54f, 0.26f, 1.0f};
        sky_hi    = {0.34f, 0.24f, 0.54f, 1.0f};
        grass     = {0.20f, 0.40f, 0.22f, 1.0f};
        concrete  = {0.66f, 0.56f, 0.50f, 1.0f};
        track     = {0.66f, 0.28f, 0.20f, 1.0f};
        court     = {0.22f, 0.35f, 0.33f, 1.0f};
        line_w    = {0.90f, 0.82f, 0.72f, 1.0f};
        cloud     = {0.98f, 0.68f, 0.46f, 1.0f};
        brick     = {0.66f, 0.34f, 0.26f, 1.0f};
        facade_cr = {0.78f, 0.66f, 0.56f, 1.0f};
        leaf_dk   = {0.13f, 0.28f, 0.16f, 1.0f};
        leaf_md   = {0.19f, 0.38f, 0.20f, 1.0f};
        leaf_lt   = {0.29f, 0.46f, 0.23f, 1.0f};
        sun_col   = {1.00f, 0.62f, 0.20f, 1.0f};
        win_col   = {1.00f, 0.90f, 0.56f, 1.0f}; // Glowing evening self-study windows across the yard!
    }

    // Wide expansive sky dome backdrop (side walls pushed far out so they never cut through the balcony view!)
    const float sx0 = xm - hw - 6.0f;
    const float sx1 = xm + hw + 6.0f;
    const float sz0 = z_base - 1.2f;
    m.add_quad({sx1, y_ground, z_far}, {sx0, y_ground, z_far},
               {sx0, 4.2f,     z_far}, {sx1, 4.2f,     z_far}, sky_lo);
    m.add_quad({sx1, 4.2f,     z_far}, {sx0, 4.2f,     z_far},
               {sx0, 12.0f,    z_far}, {sx1, 12.0f,    z_far}, sky_hi);
    m.add_quad({sx0, y_ground, z_far}, {sx0, y_ground, sz0}, {sx0, 12.0f, sz0}, {sx0, 12.0f, z_far}, sky_lo);
    m.add_quad({sx1, y_ground, sz0},   {sx1, y_ground, z_far}, {sx1, 12.0f, z_far}, {sx1, 12.0f, sz0}, sky_lo);
    m.add_quad({sx0, 12.0f,    sz0},   {sx1, 12.0f,    sz0}, {sx1, 12.0f, z_far}, {sx0, 12.0f, z_far}, sky_hi);
    // Single continuous schoolyard lawn plane at true 2nd-floor ground drop
    m.add_quad({sx0, y_ground, z_far}, {sx1, y_ground, z_far},
               {sx1, y_ground, sz0},   {sx0, y_ground, sz0}, grass);

    // 1st-Floor Building Facade directly beneath our 2nd-floor Hallway/Balcony & Classroom Wing!
    m.add_quad({ 0.80f, y_ground, 2.86f}, { 6.60f, y_ground, 2.86f},
               { 6.60f, 0.02f,    2.86f}, { 0.80f, 0.02f,    2.86f}, facade_cr);
    m.add_quad({ 6.60f, y_ground, 3.42f}, { 9.35f, y_ground, 3.42f},
               { 9.35f, 0.02f,    3.42f}, { 6.60f, 0.02f,    3.42f}, facade_cr);
    m.add_quad({-5.95f, y_ground, 7.64f}, { 0.86f, y_ground, 7.64f},
               { 0.86f, 0.02f,    7.64f}, {-5.95f, 0.02f,    7.64f}, facade_cr);
    // Exterior side wall of the Classroom wing facing +X toward the courtyard (x = 0.84, z in [2.86, 7.64])!
    m.add_quad({0.84f, y_ground, 7.64f}, {0.84f, y_ground, 2.86f},
               {0.84f, 3.02f,    2.86f}, {0.84f, 3.02f,    7.64f}, facade_cr);
    // Clean concrete ground-floor courtyard walkway apron right below the balcony & hallway
    m.add_box({6.2f, y_ground + 0.04f, 5.2f}, {6.4f, 0.04f, 2.0f}, concrete);
    m.add_box({6.2f, y_ground + 0.09f, 7.2f}, {6.4f, 0.05f, 0.10f}, {0.64f, 0.64f, 0.60f, 1.0f});

    // Single Unified Paved Basketball Court with crisp painted boundary lines & dual hoops (z in [9.4, 15.6])!
    const float cx = 4.6f;
    const float cz = z_base + 9.05f; // z = 12.50 m -> well clear of BOTH the balcony (z=3.4) and classroom (z=7.6)!
    m.add_box({cx, y_ground + 0.04f, cz}, {5.40f, 0.04f, 3.10f}, court);
    m.add_box({cx, y_ground + 0.085f, cz - 2.95f}, {5.20f, 0.008f, 0.06f}, line_w);
    m.add_box({cx, y_ground + 0.085f, cz + 2.95f}, {5.20f, 0.008f, 0.06f}, line_w);
    m.add_box({cx - 5.15f, y_ground + 0.085f, cz}, {0.06f, 0.008f, 3.00f}, line_w);
    m.add_box({cx + 5.15f, y_ground + 0.085f, cz}, {0.06f, 0.008f, 3.00f}, line_w);
    m.add_box({cx, y_ground + 0.085f, cz},         {0.06f, 0.008f, 2.95f}, line_w);
    m.add_cylinder_y({cx, y_ground + 0.082f, cz}, 0.85f, 0.85f, 0.010f, 18, line_w, false);
    for (float s : {-1.0f, 1.0f}) {
        const float px = cx + s * 5.40f;
        m.add_cylinder_y({px, y_ground + 0.04f, cz}, 0.08f, 0.065f, 3.20f, 8, {0.78f, 0.82f, 0.84f, 1.0f});
        m.add_box({px - s * 0.28f, y_ground + 3.08f, cz}, {0.32f, 0.055f, 0.055f}, {0.78f, 0.82f, 0.84f, 1.0f});
        m.add_box({px - s * 0.56f, y_ground + 3.12f, cz}, {0.05f, 0.48f, 0.72f}, {0.97f, 0.97f, 0.95f, 1.0f});
        m.add_box({px - s * 0.62f, y_ground + 2.94f, cz}, {0.02f, 0.16f, 0.24f}, {0.90f, 0.22f, 0.16f, 1.0f});
        m.add_box({px - s * 0.76f, y_ground + 2.86f, cz}, {0.18f, 0.03f, 0.18f}, {0.96f, 0.40f, 0.12f, 1.0f});
    }

    // Single Continuous Red Running Track with white lane lines spanning across BOTH classroom & balcony views!
    const float tz_track = z_base + 14.9f; // z = 18.35 m
    m.add_box({xm + 1.0f, y_ground + 0.04f, tz_track}, {16.5f, 0.04f, 2.05f}, track);
    for (int lane = -2; lane <= 2; ++lane) {
        m.add_box({xm + 1.0f, y_ground + 0.085f, tz_track + static_cast<float>(lane) * 0.78f},
                  {16.2f, 0.008f, 0.04f}, line_w);
    }

    // Sun & Soft Rounded Clouds
    if (mood != SchoolTimeMood::RainyRecess) {
        const float sun_y = (mood == SchoolTimeMood::EveningDusk) ? 3.5f : 7.2f;
        m.add_ellipsoid({xm + 8.5f, sun_y, z_far - 0.8f}, {1.05f, 1.05f, 0.14f}, 8, 12, sun_col);
    }
    m.add_ellipsoid({xm - 5.5f, 6.8f, z_far - 1.4f}, {2.6f, 0.60f, 0.45f}, 6, 10, cloud);
    m.add_ellipsoid({xm - 3.9f, 7.2f, z_far - 1.2f}, {1.7f, 0.52f, 0.40f}, 6, 10, cloud);
    m.add_ellipsoid({xm + 4.8f, 6.9f, z_far - 1.6f}, {2.4f, 0.54f, 0.42f}, 6, 10, cloud);

    // Subtle slanting exterior rain streaks outside hallway, balcony & classroom windows during RainyRecess
    if (mood == SchoolTimeMood::RainyRecess) {
        const Vec4 rain_col{0.78f, 0.88f, 0.96f, 0.85f};
        for (int ri = 0; ri < 24; ++ri) {
            const float rx = 0.8f + static_cast<float>(ri) * 0.42f;
            const float ry = 0.1f + static_cast<float>((ri * 37) % 12) * 0.28f;
            const float rz = z_base + 1.5f + static_cast<float>((ri * 19) % 6) * 0.58f;
            m.add_tapered_limb({rx, ry, rz}, {rx - 0.14f, ry - 0.62f, rz}, 0.009f, 0.006f, 4, rain_col, false);
        }
        for (int ri = 0; ri < 12; ++ri) {
            const float rx = -5.6f + static_cast<float>(ri) * 0.55f;
            const float ry = 0.4f + static_cast<float>((ri * 29) % 10) * 0.26f;
            const float rz = 8.6f + static_cast<float>((ri * 17) % 4) * 0.55f;
            m.add_tapered_limb({rx, ry, rz}, {rx - 0.14f, ry - 0.62f, rz}, 0.009f, 0.006f, 4, rain_col, false);
        }
    }

    // Single Grand Distant 3-Story Teaching Building across the schoolyard (z_far - 3.0m = 24.95m!)
    const float bx = 2.6f;
    const float bz = z_far - 3.0f;
    const float bw = 12.4f; // 24.8 m wide campus teaching block spanning both views cleanly!
    const float bh = 4.6f;  // 9.2 m tall (3 crisp stories)
    m.add_box({bx, y_ground + bh, bz}, {bw, bh, 1.6f}, brick);
    for (int fl = 1; fl <= 3; ++fl) {
        const float fy = y_ground + static_cast<float>(fl) * 3.05f;
        m.add_box({bx, fy, bz - 0.04f}, {bw + 0.16f, 0.13f, 1.72f}, facade_cr);
    }
    m.add_box({bx, y_ground + 9.48f, bz}, {bw + 0.18f, 0.26f, 1.70f}, facade_cr);
    m.add_box({bx + 7.2f, y_ground + 10.15f, bz}, {1.15f, 0.55f, 0.95f}, concrete); // Rooftop water tank
    m.add_box({bx, y_ground + 1.40f, bz - 1.72f}, {1.80f, 1.40f, 0.22f}, facade_cr); // Central entrance portico
    m.add_box({bx, y_ground + 1.25f, bz - 1.86f}, {1.12f, 1.25f, 0.05f}, win_fr);
    // 3 Crisp Stories x 11 Columns of Framed Classroom Windows
    for (int fl = 0; fl < 3; ++fl) {
        const float wy = y_ground + 1.65f + static_cast<float>(fl) * 3.05f;
        for (int w = -5; w <= 5; ++w) {
            if (fl == 0 && w == 0) continue;
            const float wx = bx + static_cast<float>(w) * 2.08f;
            m.add_box({wx, wy, bz - 1.63f}, {0.64f, 0.68f, 0.05f}, win_fr);
            m.add_box({wx, wy, bz - 1.66f}, {0.56f, 0.58f, 0.04f}, win_col);
            m.add_box({wx, wy + 0.18f, bz - 1.69f}, {0.58f, 0.03f, 0.02f}, win_fr);
        }
    }

    // Layered Rounded Multi-Cluster Campus Trees (placed cleanly with genuine spatial depth, ZERO overlapping court or railing!)
    // Flanking courtyard lawn trees (well clear of z=3.4 balcony rail AND well clear of classroom wing x<1.0, z<8.4!)
    add_campus_tree(m,  2.2f, y_ground,  8.1f, 0.96f, trunk, leaf_dk, leaf_md, leaf_lt, 0);
    add_campus_tree(m, 11.4f, y_ground,  8.4f, 1.06f, trunk, leaf_dk, leaf_md, leaf_lt, 1);
    add_campus_tree(m, 12.6f, y_ground, 13.8f, 1.12f, trunk, leaf_dk, leaf_md, leaf_lt, 2);
    add_campus_tree(m, -2.6f, y_ground, 11.4f, 1.02f, trunk, leaf_dk, leaf_md, leaf_lt, 3);
    add_campus_tree(m, -6.4f, y_ground, 13.2f, 1.10f, trunk, leaf_dk, leaf_md, leaf_lt, 4);
    // Far-edge tree boulevard behind the red running track (z = 21.4 m) framing the 3-story teaching building!
    for (int i = 0; i < 6; ++i) {
        const float tx = -7.5f + static_cast<float>(i) * 4.4f;
        const float tz = z_base + 18.0f + static_cast<float>(i % 2) * 0.85f;
        add_campus_tree(m, tx, y_ground, tz, 1.08f + 0.08f * static_cast<float>(i % 2),
                        trunk, leaf_dk, leaf_md, leaf_lt, i + 5);
    }
}

inline void add_doorway_bridge(MeshData& m, Vec4 floor_c, Vec4 jamb_c) {
    // Seamless 6cm doorway floor threshold & jamb reveal connecting interior z=0.00 to exterior z=0.06
    m.add_quad({-0.56f, 0.002f, 0.06f}, {0.56f, 0.002f, 0.06f},
               { 0.56f, 0.002f, 0.00f}, {-0.56f, 0.002f, 0.00f}, floor_c, 1.0f);
    m.add_box({-0.56f, 1.10f, 0.03f}, {0.025f, 1.10f, 0.04f}, jamb_c);
    m.add_box({ 0.56f, 1.10f, 0.03f}, {0.025f, 1.10f, 0.04f}, jamb_c);
    m.add_box({ 0.00f, 2.22f, 0.03f}, {0.60f, 0.035f, 0.04f}, jamb_c);
}

inline void add_dado_wall_x(MeshData& m, float x0, float x1, float z, float h, bool face_pos_z,
                            Vec4 low_c, Vec4 trim_c, Vec4 high_c) {
    const float dy = 1.18f;
    const float ty = 1.24f;
    if (face_pos_z) {
        m.add_quad({x0, 0.0f, z}, {x1, 0.0f, z}, {x1, dy, z}, {x0, dy, z}, low_c, 1.6f);
        m.add_quad({x0, dy, z}, {x1, dy, z}, {x1, ty, z}, {x0, ty, z}, trim_c);
        m.add_quad({x0, ty, z}, {x1, ty, z}, {x1, h, z}, {x0, h, z}, high_c, 1.2f);
    } else {
        m.add_quad({x1, 0.0f, z}, {x0, 0.0f, z}, {x0, dy, z}, {x1, dy, z}, low_c, 1.6f);
        m.add_quad({x1, dy, z}, {x0, dy, z}, {x0, ty, z}, {x1, ty, z}, trim_c);
        m.add_quad({x1, ty, z}, {x0, ty, z}, {x0, h, z}, {x1, h, z}, high_c, 1.2f);
    }
}

inline void add_dado_wall_z(MeshData& m, float x, float z0, float z1, float h, bool face_pos_x,
                            Vec4 low_c, Vec4 trim_c, Vec4 high_c) {
    const float dy = 1.18f;
    const float ty = 1.24f;
    if (face_pos_x) {
        m.add_quad({x, 0.0f, z1}, {x, 0.0f, z0}, {x, dy, z0}, {x, dy, z1}, low_c, 1.6f);
        m.add_quad({x, dy, z1}, {x, dy, z0}, {x, ty, z0}, {x, ty, z1}, trim_c);
        m.add_quad({x, ty, z1}, {x, ty, z0}, {x, h, z0}, {x, h, z1}, high_c, 1.2f);
    } else {
        m.add_quad({x, 0.0f, z0}, {x, 0.0f, z1}, {x, dy, z1}, {x, dy, z0}, low_c, 1.6f);
        m.add_quad({x, dy, z0}, {x, dy, z1}, {x, ty, z1}, {x, ty, z0}, trim_c);
        m.add_quad({x, ty, z0}, {x, ty, z1}, {x, h, z1}, {x, h, z0}, high_c, 1.2f);
    }
}

} // namespace detail_ext

// Build full explorable 3D Exterior Venue mesh in door_pose local coordinates!
[[nodiscard]] inline MeshData build_exterior_venue_mesh(const ExteriorVenueSpec& ev) {
    MeshData m;
    if (ev.kind == ExteriorVenueKind::ComicCon) {
        // Mega Comic-Con renders via 8 frustum-culled modular chunks in src/app/comic_con/
        return m;
    }
    const float H = ev.ceiling_y;

    if (ev.kind == ExteriorVenueKind::School90s) {
        // =====================================================================
        // 1. 90s SCHOOL MINI-CAMPUS (Hallway + Enterable Classroom + Tuck Shop + Balcony Overlook)
        // =====================================================================
        const Vec4 floor_hall{0.78f, 0.75f, 0.68f, 1.0f};
        const Vec4 floor_cls{0.74f, 0.66f, 0.54f, 1.0f};
        const Vec4 ceil_c{0.94f, 0.93f, 0.89f, 1.0f};
        const Vec4 dado_g{0.52f, 0.70f, 0.56f, 1.0f};
        const Vec4 trim_g{0.34f, 0.50f, 0.38f, 1.0f};
        const Vec4 wall_cr{0.94f, 0.91f, 0.80f, 1.0f};
        const Vec4 wood{0.68f, 0.48f, 0.28f, 1.0f};
        const Vec4 wood_dk{0.46f, 0.30f, 0.16f, 1.0f};
        const Vec4 frame_c{0.36f, 0.32f, 0.28f, 1.0f};
        const Vec4 light_c{1.00f, 0.96f, 0.84f, 1.0f};
        const Vec4 locker_c{0.48f, 0.58f, 0.64f, 1.0f};
        const Vec4 locker_d{0.36f, 0.44f, 0.50f, 1.0f};

        detail_ext::add_doorway_bridge(m, floor_hall, frame_c);

        // Floors & Ceilings across all 3 connected zones
        m.add_quad({-5.80f, 0.0f, 2.80f}, { 6.60f, 0.0f, 2.80f}, { 6.60f, 0.0f, 0.06f}, {-5.80f, 0.0f, 0.06f}, floor_hall, 2.0f);
        m.add_quad({-5.80f, H,    0.06f}, { 6.60f, H,    0.06f}, { 6.60f, H,    2.80f}, {-5.80f, H,    2.80f}, ceil_c, 0.5f);

        m.add_quad({-5.80f, 0.0f, 7.60f}, { 0.80f, 0.0f, 7.60f}, { 0.80f, 0.0f, 2.80f}, {-5.80f, 0.0f, 2.80f}, floor_cls, 1.8f);
        m.add_quad({-5.80f, H,    2.80f}, { 0.80f, H,    2.80f}, { 0.80f, H,    7.60f}, {-5.80f, H,    7.60f}, ceil_c, 0.5f);

        m.add_quad({ 6.60f, 0.0f, 3.40f}, { 9.20f, 0.0f, 3.40f}, { 9.20f, 0.0f, 0.06f}, { 6.60f, 0.0f, 0.06f}, floor_hall, 2.0f);
        m.add_quad({ 6.60f, H,    0.06f}, { 9.20f, H,    0.06f}, { 9.20f, H,    3.40f}, { 6.60f, H,    3.40f}, ceil_c, 0.5f);

        // Overhead school fluorescent fixtures (glowing warm-bright in EveningDusk!)
        const Vec4 tube_col = (ev.school_mood == SchoolTimeMood::EveningDusk)
            ? Vec4{1.00f, 0.99f, 0.92f, 1.0f} : light_c;
        for (float lx : {-4.2f, -1.4f, 1.4f, 4.4f, 7.6f}) {
            m.add_box({lx, H - 0.05f, 1.45f}, {0.72f, 0.04f, 0.14f}, tube_col);
        }
        for (float cz : {4.2f, 6.2f}) {
            m.add_box({-4.0f, H - 0.05f, cz}, {0.95f, 0.04f, 0.14f}, tube_col);
            m.add_box({-1.1f, H - 0.05f, cz}, {0.95f, 0.04f, 0.14f}, tube_col);
        }

        // Golden Sunlit Afternoon angled window light patches across hallway floor & classroom floor!
        if (ev.school_mood == SchoolTimeMood::SunlitAfternoon) {
            const Vec4 sun_patch{1.00f, 0.93f, 0.72f, 1.0f};
            for (float sx : {1.55f, 3.00f, 4.45f, 5.85f}) {
                m.add_quad({sx - 0.56f, 0.004f, 2.66f}, {sx + 0.46f, 0.004f, 2.66f},
                           {sx + 0.22f, 0.004f, 1.25f}, {sx - 0.80f, 0.004f, 1.25f}, sun_patch);
            }
            for (float cx : {-4.70f, -3.10f, -1.45f, 0.05f}) {
                m.add_quad({cx - 0.58f, 0.004f, 7.45f}, {cx + 0.50f, 0.004f, 7.45f},
                           {cx + 0.25f, 0.004f, 5.75f}, {cx - 0.82f, 0.004f, 5.75f}, sun_patch);
            }
        }

        // Restroom-side exterior hallway wall (z = 0.06, facing +Z into hallway, open at x in [-0.55, 0.55])
        detail_ext::add_dado_wall_x(m, -5.80f, -0.55f, 0.06f, H, true, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m,  0.55f,  9.20f, 0.06f, H, true, dado_g, trim_g, wall_cr);
        m.add_quad({-0.55f, 2.20f, 0.06f}, {0.55f, 2.20f, 0.06f}, {0.55f, H, 0.06f}, {-0.55f, H, 0.06f}, wall_cr, 1.2f);
        // Retro Restroom plaque wooden backing (procedural "男洗手间" textured quad sits flush at z = 0.122!)
        m.add_box({0.0f, 2.44f, 0.09f}, {0.44f, 0.125f, 0.025f}, {0.14f, 0.34f, 0.68f, 1.0f});

        // Corner Campus PA Loudspeaker mounted high on left hallway corner!
        m.add_box({-5.58f, 2.56f, 0.28f}, {0.16f, 0.14f, 0.12f}, {0.82f, 0.80f, 0.72f, 1.0f});
        m.add_box({-5.44f, 2.56f, 0.34f}, {0.04f, 0.10f, 0.08f}, {0.26f, 0.28f, 0.30f, 1.0f});

        // Far left wall (x = -5.80, spanning Hallway + Classroom front wall, facing +X)
        detail_ext::add_dado_wall_z(m, -5.80f, 0.06f, 7.60f, H, true, dado_g, trim_g, wall_cr);

        // Partition wall between Hallway & Classroom (z = 2.80, x in [-5.80, 0.80]):
        //   - OPEN doorway at x in [-3.45, -2.05], y in [0, 2.25]
        //   - GENUINELY OPEN INTERIOR WINDOW CUTOUT at x in [-1.65, 0.45], y in [1.26, 2.26]!
        detail_ext::add_dado_wall_x(m, -5.80f, -3.45f, 2.78f, H, false, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m, -2.05f, -1.65f, 2.78f, H, false, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m,  0.45f,  0.80f, 2.78f, H, false, dado_g, trim_g, wall_cr);
        m.add_quad({-2.05f, 2.25f, 2.78f}, {-3.45f, 2.25f, 2.78f}, {-3.45f, H, 2.78f}, {-2.05f, H, 2.78f}, wall_cr);
        // Hallway-facing lower dado below interior window + upper lintel above interior window
        m.add_quad({ 0.45f, 0.00f, 2.78f}, {-1.65f, 0.00f, 2.78f}, {-1.65f, 1.18f, 2.78f}, { 0.45f, 1.18f, 2.78f}, dado_g, 1.6f);
        m.add_quad({ 0.45f, 1.18f, 2.78f}, {-1.65f, 1.18f, 2.78f}, {-1.65f, 1.26f, 2.78f}, { 0.45f, 1.26f, 2.78f}, trim_g);
        m.add_quad({ 0.45f, 2.26f, 2.78f}, {-1.65f, 2.26f, 2.78f}, {-1.65f, H,     2.78f}, { 0.45f, H,     2.78f}, wall_cr, 1.2f);

        detail_ext::add_dado_wall_x(m, -5.80f, -3.45f, 2.82f, H, true, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m, -2.05f, -1.65f, 2.82f, H, true, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m,  0.45f,  0.80f, 2.82f, H, true, dado_g, trim_g, wall_cr);
        m.add_quad({-3.45f, 2.25f, 2.82f}, {-2.05f, 2.25f, 2.82f}, {-2.05f, H, 2.82f}, {-3.45f, H, 2.82f}, wall_cr);
        // Classroom-facing lower dado below interior window + upper lintel above interior window
        m.add_quad({-1.65f, 0.00f, 2.82f}, { 0.45f, 0.00f, 2.82f}, { 0.45f, 1.18f, 2.82f}, {-1.65f, 1.18f, 2.82f}, dado_g, 1.6f);
        m.add_quad({-1.65f, 1.18f, 2.82f}, { 0.45f, 1.18f, 2.82f}, { 0.45f, 1.26f, 2.82f}, {-1.65f, 1.26f, 2.82f}, trim_g);
        m.add_quad({-1.65f, 2.26f, 2.82f}, { 0.45f, 2.26f, 2.82f}, { 0.45f, H,     2.82f}, {-1.65f, H,     2.82f}, wall_cr, 1.2f);

        // Classroom doorway wooden frame + "高三（2）班" lintel backing (procedural text at z = 2.714!)
        m.add_box({-3.46f, 1.12f, 2.80f}, {0.04f, 1.13f, 0.06f}, wood_dk);
        m.add_box({-2.04f, 1.12f, 2.80f}, {0.04f, 1.13f, 0.06f}, wood_dk);
        m.add_box({-2.75f, 2.27f, 2.80f}, {0.74f, 0.05f, 0.06f}, wood_dk);
        m.add_box({-2.75f, 2.52f, 2.75f}, {0.53f, 0.135f, 0.03f}, {0.12f, 0.36f, 0.20f, 1.0f});
        // Genuinely OPEN Wooden-Framed Interior Classroom Window (sightline connects Hallway <-> Classroom!)
        m.add_box({-0.60f, 1.26f, 2.80f}, {1.08f, 0.038f, 0.08f}, wood_dk); // Sill
        m.add_box({-0.60f, 2.26f, 2.80f}, {1.08f, 0.038f, 0.08f}, wood_dk); // Header
        m.add_box({-1.65f, 1.76f, 2.80f}, {0.038f, 0.52f, 0.08f}, wood_dk); // Left jamb
        m.add_box({ 0.45f, 1.76f, 2.80f}, {0.038f, 0.52f, 0.08f}, wood_dk); // Right jamb
        m.add_box({-0.60f, 1.76f, 2.80f}, {0.024f, 0.50f, 0.05f}, wood);    // Thin center mullion
        m.add_box({-0.60f, 1.88f, 2.80f}, {1.04f, 0.020f, 0.04f}, wood);    // Thin transom bar

        // Classroom right wall (x = 0.80, z in [2.80, 7.60], facing -X)
        detail_ext::add_dado_wall_z(m, 0.80f, 2.80f, 7.60f, H, false, dado_g, trim_g, wall_cr);

        // Hallway outer sunlit windows (z = 2.80, x in [0.80, 6.60]) — full 90s transoms, sashes & crossbars!
        m.add_quad({6.60f, 0.00f, 2.80f}, {0.80f, 0.00f, 2.80f}, {0.80f, 0.98f, 2.80f}, {6.60f, 0.98f, 2.80f}, dado_g, 1.6f);
        m.add_quad({6.60f, 0.98f, 2.80f}, {0.80f, 0.98f, 2.80f}, {0.80f, 1.05f, 2.80f}, {6.60f, 1.05f, 2.80f}, trim_g);
        m.add_quad({6.60f, 2.65f, 2.80f}, {0.80f, 2.65f, 2.80f}, {0.80f, H,     2.80f}, {6.60f, H,     2.80f}, wall_cr);
        // Exterior-facing lower spandrel face so hallway wall reads solid from balcony angle!
        m.add_quad({0.80f, 0.00f, 2.88f}, {6.60f, 0.00f, 2.88f}, {6.60f, 1.05f, 2.88f}, {0.80f, 1.05f, 2.88f}, wall_cr);
        m.add_quad({0.80f, 2.65f, 2.88f}, {6.60f, 2.65f, 2.88f}, {6.60f, H,     2.88f}, {0.80f, H,     2.88f}, wall_cr);
        // Terrazzo sill, top lintel frame & horizontal transom / mid-sash rails
        m.add_box({3.70f, 1.06f, 2.83f}, {2.92f, 0.042f, 0.115f}, {0.86f, 0.85f, 0.80f, 1.0f});
        m.add_box({3.70f, 2.64f, 2.82f}, {2.92f, 0.042f, 0.085f}, frame_c); // Header casing
        m.add_box({3.70f, 1.11f, 2.82f}, {2.90f, 0.028f, 0.070f}, frame_c); // Bottom sash rail
        m.add_box({3.70f, 2.18f, 2.82f}, {2.90f, 0.032f, 0.072f}, frame_c); // Upper hopper transom crossbar
        m.add_box({3.70f, 1.66f, 2.82f}, {2.90f, 0.020f, 0.052f}, wood_dk); // Mid horizontal sash rail
        for (int wi = 0; wi <= 4; ++wi) {
            const float wx = 0.82f + static_cast<float>(wi) * 1.44f;
            m.add_box({wx, 1.87f, 2.82f}, {0.045f, 0.80f, 0.075f}, frame_c); // Main structural mullion
            if (wi < 4) {
                const float mid_x = wx + 0.72f;
                m.add_box({mid_x, 1.64f, 2.82f}, {0.024f, 0.54f, 0.056f}, wood_dk); // Center double-sash stile
                m.add_box({mid_x, 2.41f, 2.82f}, {0.020f, 0.22f, 0.048f}, wood_dk); // Transom divider
                // Subtle brushed-steel window latch handle
                m.add_box({mid_x - 0.045f, 1.54f, 2.785f}, {0.014f, 0.045f, 0.014f}, {0.78f, 0.82f, 0.84f, 1.0f});
            }
        }

        // Classroom outer sunlit windows (z = 7.60, x in [-5.80, 0.80]) — matching 90s transoms & sashes!
        m.add_quad({0.80f, 0.00f, 7.60f}, {-5.80f, 0.00f, 7.60f}, {-5.80f, 0.98f, 7.60f}, {0.80f, 0.98f, 7.60f}, dado_g, 1.6f);
        m.add_quad({0.80f, 0.98f, 7.60f}, {-5.80f, 0.98f, 7.60f}, {-5.80f, 1.05f, 7.60f}, {0.80f, 1.05f, 7.60f}, trim_g);
        m.add_quad({0.80f, 2.65f, 7.60f}, {-5.80f, 2.65f, 7.60f}, {-5.80f, H,     7.60f}, {0.80f, H,     7.60f}, wall_cr);
        m.add_box({-2.50f, 1.06f, 7.60f}, {3.32f, 0.042f, 0.110f}, {0.86f, 0.85f, 0.80f, 1.0f});
        m.add_box({-2.50f, 2.64f, 7.60f}, {3.32f, 0.042f, 0.085f}, frame_c);
        m.add_box({-2.50f, 1.11f, 7.60f}, {3.30f, 0.028f, 0.070f}, frame_c);
        m.add_box({-2.50f, 2.18f, 7.60f}, {3.30f, 0.032f, 0.072f}, frame_c);
        m.add_box({-2.50f, 1.66f, 7.60f}, {3.30f, 0.020f, 0.052f}, wood_dk);
        for (int wi = 0; wi <= 4; ++wi) {
            const float wx = -5.75f + static_cast<float>(wi) * 1.63f;
            m.add_box({wx, 1.87f, 7.60f}, {0.045f, 0.80f, 0.075f}, frame_c);
            if (wi < 4) {
                const float mid_x = wx + 0.815f;
                m.add_box({mid_x, 1.64f, 7.60f}, {0.024f, 0.54f, 0.056f}, wood_dk);
                m.add_box({mid_x, 2.41f, 7.60f}, {0.020f, 0.22f, 0.048f}, wood_dk);
            }
        }

        // Open-Front Recessed 90s Hallway Locker Bank (7 lockers, x in [-5.05, -1.55], z in [0.06, 0.54])
        // Hinged swinging locker doors & randomized interior 90s comedy props render separately per locker!
        {
            const Vec4 locker_int{0.18f, 0.22f, 0.26f, 1.0f};
            const Vec4 locker_shelf{0.30f, 0.36f, 0.42f, 1.0f};
            // Shared outer back panel, top cap & plinth base spanning all 7 lockers
            m.add_box({-3.30f, 0.96f, 0.095f}, {1.76f, 0.96f, 0.025f}, locker_int);
            m.add_box({-3.30f, 1.905f, 0.31f}, {1.76f, 0.025f, 0.235f}, locker_d);
            m.add_box({-3.30f, 0.025f, 0.31f}, {1.76f, 0.025f, 0.235f}, locker_d);
            // 8 vertical steel compartment dividers enclosing all 7 recessed bays
            for (int wi = 0; wi <= 7; ++wi) {
                const float wx = -5.05f + static_cast<float>(wi) * 0.50f;
                m.add_box({wx, 0.96f, 0.31f}, {0.016f, 0.95f, 0.232f}, (wi == 0 || wi == 7) ? locker_d : locker_int);
            }
            // Recessed interior shelves (upper book shelf y = 1.36, lower shoe deck y = 0.42) inside each bay
            for (int li = 0; li < 7; ++li) {
                const float lx = ExteriorVenueSpec::school_locker_center_x(static_cast<uint8_t>(li));
                m.add_box({lx, 1.36f, 0.30f}, {0.232f, 0.014f, 0.20f}, locker_shelf);
                m.add_box({lx, 0.42f, 0.30f}, {0.232f, 0.014f, 0.20f}, locker_shelf);
                // Tiny brass coat hook mounted on interior back wall
                m.add_box({lx, 1.24f, 0.135f}, {0.018f, 0.022f, 0.020f}, {0.80f, 0.68f, 0.34f, 1.0f});
            }
        }

        // Drinking Fountain (x = -1.07, z = 0.25)
        m.add_box({-1.07f, 0.48f, 0.24f}, {0.23f, 0.48f, 0.18f}, {0.86f, 0.88f, 0.86f, 1.0f});
        m.add_box({-1.07f, 0.97f, 0.25f}, {0.24f, 0.04f, 0.19f}, {0.72f, 0.78f, 0.82f, 1.0f});
        m.add_cylinder_y({-0.96f, 0.99f, 0.22f}, 0.018f, 0.014f, 0.08f, 8, {0.82f, 0.86f, 0.90f, 1.0f});

        // Hallway Bulletin Board wooden frame (procedural "光荣榜 · 校园公告" atlas quad at z = 0.138!)
        m.add_box({5.55f, 1.62f, 0.10f}, {0.74f, 0.48f, 0.032f}, wood_dk);

        // TUCK SHOP / CANTEEN COUNTER WINDOW (小卖部, x in [1.45, 4.55], z in [0.06, 0.80])
        m.add_box({3.00f, 0.46f, 0.42f}, {1.54f, 0.46f, 0.36f}, {0.88f, 0.78f, 0.56f, 1.0f}); // Counter base
        m.add_box({3.00f, 0.94f, 0.44f}, {1.58f, 0.035f, 0.40f}, wood);                         // Counter ledge
        m.add_box({3.00f, 1.62f, 0.12f}, {1.46f, 0.66f, 0.05f}, {0.56f, 0.44f, 0.30f, 1.0f});
        m.add_box({3.00f, 1.54f, 0.20f}, {1.42f, 0.025f, 0.09f}, wood);
        m.add_box({3.00f, 1.90f, 0.20f}, {1.42f, 0.025f, 0.09f}, wood);
        const Vec4 jar_cols[6] = {
            {0.96f, 0.30f, 0.22f, 1.0f}, {0.98f, 0.78f, 0.16f, 1.0f},
            {0.28f, 0.82f, 0.44f, 1.0f}, {0.98f, 0.54f, 0.18f, 1.0f},
            {0.34f, 0.76f, 0.96f, 1.0f}, {0.92f, 0.36f, 0.66f, 1.0f}
        };
        for (int ji = 0; ji < 6; ++ji) {
            const float jx = 1.82f + static_cast<float>(ji) * 0.46f;
            m.add_box({jx, 1.66f, 0.20f}, {0.08f, 0.10f, 0.06f}, jar_cols[ji]);
            m.add_box({jx + 0.10f, 2.02f, 0.20f}, {0.08f, 0.10f, 0.06f}, jar_cols[(ji + 2) % 6]);
        }
        // Classic Red & Cream Striped Tuck Shop Awning + Signboard backing (procedural "校园小卖部" quad at z=0.200!)
        for (int si = 0; si < 10; ++si) {
            const float sx = 1.60f + static_cast<float>(si) * 0.31f;
            const Vec4 ac = (si % 2 == 0) ? Vec4{0.88f, 0.22f, 0.18f, 1.0f} : Vec4{0.98f, 0.95f, 0.86f, 1.0f};
            m.add_box({sx, 2.34f, 0.56f}, {0.155f, 0.10f, 0.42f}, ac);
            m.add_box({sx, 2.22f, 0.96f}, {0.155f, 0.09f, 0.03f}, ac);
        }
        m.add_box({3.00f, 2.66f, 0.14f}, {1.38f, 0.18f, 0.05f}, {0.78f, 0.16f, 0.14f, 1.0f});

        // Tuck Shop White Sliding-Lid Ice-Cream Freezer (冷饮冰柜) + Retro Soda Crates!
        m.add_box({4.95f, 0.42f, 0.39f}, {0.32f, 0.42f, 0.28f}, {0.95f, 0.97f, 0.98f, 1.0f});
        m.add_box({4.95f, 0.85f, 0.39f}, {0.33f, 0.025f, 0.29f}, {0.22f, 0.64f, 0.88f, 1.0f});
        m.add_box({4.95f, 0.88f, 0.39f}, {0.26f, 0.015f, 0.22f}, {0.76f, 0.92f, 0.98f, 1.0f});
        m.add_box({4.95f, 0.52f, 0.675f}, {0.28f, 0.11f, 0.008f}, {0.16f, 0.58f, 0.86f, 1.0f});
        // Retro green & orange soda bottle crate tucked beside counter
        m.add_box({1.16f, 0.17f, 0.36f}, {0.22f, 0.17f, 0.18f}, {0.16f, 0.56f, 0.28f, 1.0f});
        for (int bi = 0; bi < 4; ++bi) {
            m.add_cylinder_y({1.02f + static_cast<float>(bi) * 0.09f, 0.24f, 0.36f}, 0.028f, 0.016f, 0.20f, 8,
                             (bi % 2 == 0) ? Vec4{0.98f, 0.58f, 0.12f, 1.0f} : Vec4{0.22f, 0.78f, 0.42f, 1.0f});
        }

        // Per-Round Randomized Hallway Flavor Prop (0=Basketball near Balcony, 1=Mop & Bucket, 2=Extra Soda Crates)
        if (ev.school_hallway_flavor == 0u) {
            m.add_ellipsoid({7.15f, 0.125f, 2.65f}, {0.125f, 0.125f, 0.125f}, 12, 16, {0.92f, 0.42f, 0.12f, 1.0f});
            m.add_cylinder_y({7.15f, 0.120f, 2.65f}, 0.126f, 0.126f, 0.010f, 18, {0.14f, 0.12f, 0.12f, 1.0f}, false);
        } else if (ev.school_hallway_flavor == 1u) {
            m.add_cylinder_y({5.95f, 0.00f, 0.42f}, 0.13f, 0.16f, 0.32f, 12, {0.96f, 0.82f, 0.18f, 1.0f});
            m.add_tapered_limb({5.95f, 0.14f, 0.42f}, {5.78f, 1.38f, 0.26f}, 0.018f, 0.016f, 8, wood, true);
        } else {
            m.add_box({5.65f, 0.17f, 0.36f}, {0.24f, 0.17f, 0.20f}, {0.88f, 0.24f, 0.18f, 1.0f});
            m.add_box({5.65f, 0.50f, 0.36f}, {0.24f, 0.16f, 0.20f}, {0.94f, 0.72f, 0.16f, 1.0f});
        }

        // CLASSROOM INTERIOR: Chalkboard Frame, Motto Backing, Wall Clock Frame, Teacher's Podium + Props!
        m.add_box({-5.74f, 1.64f, 5.20f}, {0.045f, 0.64f, 1.72f}, wood_dk);
        m.add_box({-5.65f, 1.01f, 5.20f}, {0.06f, 0.03f, 1.66f}, wood); // Chalk tray
        m.add_box({-5.73f, 2.50f, 5.20f}, {0.035f, 0.16f, 1.38f}, {0.72f, 0.14f, 0.14f, 1.0f}); // Motto banner backing
        m.add_box({-5.73f, 2.56f, 7.06f}, {0.035f, 0.21f, 0.21f}, wood_dk); // Wall clock frame
        // Teacher's Podium (x in [-5.15, -4.45], z in [4.65, 5.75], top y=1.02) + Chalk Box, Wooden Ruler, Eraser & Exam Stack!
        m.add_box({-4.80f, 0.50f, 5.20f}, {0.34f, 0.50f, 0.54f}, wood_dk);
        m.add_box({-4.80f, 1.01f, 5.20f}, {0.38f, 0.025f, 0.58f}, wood);
        // Chalk box (bright yellow box + white chalk sticks)
        m.add_box({-4.92f, 1.07f, 4.82f}, {0.065f, 0.038f, 0.050f}, {0.96f, 0.80f, 0.20f, 1.0f});
        m.add_box({-4.92f, 1.11f, 4.82f}, {0.045f, 0.012f, 0.032f}, {0.98f, 0.98f, 0.96f, 1.0f});
        // Felt chalkboard eraser & long wooden teacher's ruler
        m.add_box({-4.90f, 1.05f, 5.56f}, {0.040f, 0.022f, 0.085f}, {0.24f, 0.26f, 0.30f, 1.0f});
        m.add_box({-4.64f, 1.045f, 5.44f}, {0.022f, 0.008f, 0.26f}, {0.88f, 0.72f, 0.34f, 1.0f});
        // Red-marked exam paper stack!
        m.add_box({-4.66f, 1.06f, 4.92f}, {0.13f, 0.024f, 0.16f}, {0.97f, 0.96f, 0.92f, 1.0f});
        m.add_box({-4.62f, 1.088f, 4.90f}, {0.05f, 0.004f, 0.02f}, {0.90f, 0.18f, 0.18f, 1.0f});

        // 6 Spacious Student Desk & Chair Clusters (2 columns x 3 rows) with Per-Round Randomized Clutter!
        static constexpr Vec3 kDesks[6] = {
            {-2.85f, 0.0f, 4.02f}, {-0.95f, 0.0f, 4.02f},
            {-2.85f, 0.0f, 5.32f}, {-0.95f, 0.0f, 5.32f},
            {-2.85f, 0.0f, 6.62f}, {-0.95f, 0.0f, 6.62f}
        };
        const Vec4 book_cols[5] = {
            {0.20f, 0.46f, 0.76f, 1.0f}, {0.82f, 0.28f, 0.24f, 1.0f},
            {0.24f, 0.64f, 0.38f, 1.0f}, {0.92f, 0.74f, 0.22f, 1.0f},
            {0.58f, 0.38f, 0.74f, 1.0f}
        };
        for (int di = 0; di < 6; ++di) {
            const Vec3 dp = kDesks[di];
            // Desk top (y = 0.78), book cubby & 4 steel legs
            m.add_box({dp.x - 0.04f, 0.76f, dp.z}, {0.32f, 0.024f, 0.28f}, wood);
            m.add_box({dp.x - 0.04f, 0.66f, dp.z}, {0.28f, 0.068f, 0.24f}, wood_dk);
            for (float sx : {-0.32f, 0.22f}) {
                for (float sz : {-0.23f, 0.23f}) {
                    m.add_box({dp.x + sx, 0.37f, dp.z + sz}, {0.020f, 0.37f, 0.020f}, {0.30f, 0.34f, 0.36f, 1.0f});
                }
            }
            // Student wooden chair facing the front chalkboard (-X)
            m.add_box({dp.x + 0.30f, 0.44f, dp.z}, {0.14f, 0.024f, 0.16f}, wood);
            m.add_box({dp.x + 0.42f, 0.66f, dp.z}, {0.020f, 0.22f, 0.16f}, wood);
            m.add_box({dp.x + 0.30f, 0.22f, dp.z - 0.13f}, {0.12f, 0.22f, 0.018f}, {0.30f, 0.34f, 0.36f, 1.0f});
            m.add_box({dp.x + 0.30f, 0.22f, dp.z + 0.13f}, {0.12f, 0.22f, 0.018f}, {0.30f, 0.34f, 0.36f, 1.0f});

            // Per-round deterministic student desk clutter (keeps pickup center clear on Desk 0 & Desk 3!)
            const uint32_t h = (ev.school_prop_seed ^ (static_cast<uint32_t>(di + 1) * 2654435761u)) >> 4u;
            const bool has_pickup = (di == 0 || di == 3);
            const float z_off = has_pickup ? 0.15f : (((h & 1u) != 0u) ? -0.11f : 0.11f);
            // Stacked textbooks
            const int stack_n = 2 + static_cast<int>(h % 3u);
            for (int bi = 0; bi < stack_n; ++bi) {
                m.add_box({dp.x - 0.18f, 0.80f + static_cast<float>(bi) * 0.026f, dp.z + z_off},
                          {0.105f, 0.012f, 0.085f}, book_cols[(h + static_cast<uint32_t>(bi)) % 5u]);
            }
            // Exam sheet with red score mark
            if (!has_pickup && ((h >> 3u) & 1u) == 0u) {
                m.add_box({dp.x + 0.06f, 0.788f, dp.z - z_off * 0.4f}, {0.11f, 0.004f, 0.14f}, {0.98f, 0.97f, 0.94f, 1.0f});
                m.add_box({dp.x + 0.09f, 0.793f, dp.z - z_off * 0.4f + 0.05f}, {0.03f, 0.003f, 0.014f}, {0.90f, 0.18f, 0.18f, 1.0f});
            }
            // Pencil case OR enamel mug OR paper airplane!
            const uint32_t accent_kind = (h >> 5u) % 3u;
            if (accent_kind == 0u) {
                m.add_box({dp.x + 0.08f, 0.805f, dp.z - 0.16f}, {0.085f, 0.018f, 0.036f}, book_cols[(h + 2u) % 5u]);
            } else if (accent_kind == 1u) {
                m.add_cylinder_y({dp.x - 0.18f, 0.785f, dp.z - 0.16f}, 0.036f, 0.038f, 0.085f, 10, {0.95f, 0.96f, 0.98f, 1.0f});
                m.add_cylinder_y({dp.x - 0.18f, 0.858f, dp.z - 0.16f}, 0.040f, 0.040f, 0.012f, 10, {0.16f, 0.42f, 0.78f, 1.0f});
            } else {
                // Folded white paper airplane resting on corner of desk!
                m.add_box({dp.x + 0.10f, 0.796f, dp.z + 0.16f}, {0.075f, 0.006f, 0.032f}, {0.98f, 0.98f, 0.96f, 1.0f});
                m.add_box({dp.x + 0.08f, 0.804f, dp.z + 0.16f}, {0.055f, 0.012f, 0.008f}, {0.92f, 0.94f, 0.96f, 1.0f});
            }
        }

        // ENCLOSED STAIRWELL & CORRIDOR BALCONY OVERLOOK (Zone 2: x in [6.60, 9.20], z in [0.06, 3.40])
        // Proper enclosed stairwell shaft walls + lower turn landing + full protective steel handrail (ZERO floating steps!)
        detail_ext::add_dado_wall_z(m, 9.20f, 0.06f, 3.40f, H, false, dado_g, trim_g, wall_cr);

        // FINISHED BALCONY CORNER PILLAR, RETURN WALL & OVERHEAD SOFFIT/BEAM (x = 6.60, z in [2.80, 3.44]):
        // Completely closes the hallway-to-balcony step-out corner with zero open gap or raw green edge!
        // 1. Structural corner pillar anchoring hallway window wall (z = 2.80)
        m.add_box({6.60f, 0.59f, 2.80f}, {0.105f, 0.59f, 0.105f}, dado_g);
        m.add_box({6.60f, 1.21f, 2.80f}, {0.112f, 0.032f, 0.112f}, trim_g);
        m.add_box({6.60f, 0.5f * (1.24f + H), 2.80f}, {0.105f, 0.5f * (H - 1.24f), 0.105f}, wall_cr);
        // 2. Solid return wall connecting pillar (z = 2.80) flush to balcony parapet (z = 3.44)
        m.add_box({6.60f, 0.59f, 3.12f}, {0.080f, 0.59f, 0.34f}, dado_g);
        m.add_box({6.60f, 1.21f, 3.12f}, {0.086f, 0.032f, 0.345f}, trim_g);
        m.add_box({6.60f, 0.5f * (1.24f + H), 3.12f}, {0.080f, 0.5f * (H - 1.24f), 0.34f}, wall_cr);
        // 3. Overhead structural drop beam at x = 6.60 & balcony outer soffit lintel at z = 3.36
        m.add_box({6.60f, 2.83f, 1.74f}, {0.10f, 0.17f, 1.68f}, wall_cr);
        m.add_box({7.92f, 2.83f, 3.36f}, {1.34f, 0.17f, 0.10f}, wall_cr);
        // Matching right corner structural pilaster at (9.16, z = 3.36)
        m.add_box({9.14f, 0.59f, 3.36f}, {0.095f, 0.59f, 0.095f}, dado_g);
        m.add_box({9.14f, 1.21f, 3.36f}, {0.102f, 0.032f, 0.102f}, trim_g);
        m.add_box({9.14f, 0.5f * (1.24f + H), 3.36f}, {0.095f, 0.5f * (H - 1.24f), 0.095f}, wall_cr);

        // FINISHED 90s SCHOOL BALCONY PARAPET (matching green dado, dark trim, beveled terrazzo coping & steel balusters!)
        m.add_box({7.90f, 0.41f, 3.36f}, {1.26f, 0.41f, 0.082f}, wall_cr); // Core masonry slab
        m.add_quad({9.14f, 0.00f, 3.276f}, {6.66f, 0.00f, 3.276f}, {6.66f, 0.78f, 3.276f}, {9.14f, 0.78f, 3.276f}, dado_g, 1.6f);
        m.add_quad({9.14f, 0.78f, 3.276f}, {6.66f, 0.78f, 3.276f}, {6.66f, 0.84f, 3.276f}, {9.14f, 0.84f, 3.276f}, trim_g);
        // Beveled terrazzo concrete coping ledge overhanging cleanly
        m.add_box({7.90f, 0.865f, 3.36f}, {1.30f, 0.034f, 0.115f}, {0.82f, 0.80f, 0.74f, 1.0f});
        m.add_box({7.90f, 0.902f, 3.36f}, {1.28f, 0.012f, 0.102f}, {0.88f, 0.86f, 0.80f, 1.0f});
        // Steel Safety Overlook Railing (top handrail, lower rail & vertical balusters!)
        const Vec4 balc_rail{0.26f, 0.42f, 0.38f, 1.0f};
        m.add_box({7.90f, 1.155f, 3.36f}, {1.28f, 0.024f, 0.032f}, balc_rail); // Top handrail
        m.add_box({7.90f, 0.950f, 3.36f}, {1.26f, 0.016f, 0.020f}, balc_rail); // Lower rail bar
        for (int bi = 0; bi <= 12; ++bi) {
            const float bx = 6.76f + static_cast<float>(bi) * (2.28f / 12.0f);
            const bool is_end = (bi == 0 || bi == 12);
            m.add_box({bx, 1.032f, 3.36f},
                      {is_end ? 0.022f : 0.011f, 0.125f, is_end ? 0.022f : 0.011f}, balc_rail);
        }

        // Enclosed Lower Stairwell Walls descending cleanly to y = -1.65m around shaft x in [7.72, 9.20], z in [0.06, 1.98]
        const Vec4 stair_wall{0.78f, 0.80f, 0.72f, 1.0f};
        const Vec4 stair_dado{0.46f, 0.64f, 0.50f, 1.0f};
        // Right outer wall descending below floor
        m.add_quad({9.20f, -1.65f, 0.06f}, {9.20f, -1.65f, 1.98f}, {9.20f, 0.0f, 1.98f}, {9.20f, 0.0f, 0.06f}, stair_dado);
        // Back wall (z = 0.06) descending below floor
        m.add_quad({7.72f, -1.65f, 0.06f}, {9.20f, -1.65f, 0.06f}, {9.20f, 0.0f, 0.06f}, {7.72f, 0.0f, 0.06f}, stair_wall);
        // Front enclosing stairwell shaft wall (z = 1.98) descending below floor
        m.add_quad({9.20f, -1.65f, 1.98f}, {7.72f, -1.65f, 1.98f}, {7.72f, 0.0f, 1.98f}, {9.20f, 0.0f, 1.98f}, stair_wall);
        // Left shaft wall (x = 7.72) descending below floor
        m.add_quad({7.72f, -1.65f, 1.98f}, {7.72f, -1.65f, 0.06f}, {7.72f, 0.0f, 0.06f}, {7.72f, 0.0f, 1.98f}, stair_dado);
        // Solid concrete descending steps with full solid risers down to lower turn landing (y = -1.16m)!
        for (int st = 0; st < 7; ++st) {
            const float tread_y = -0.16f * static_cast<float>(st + 1);
            const float step_z  = 0.20f + static_cast<float>(st) * 0.22f;
            const float h_solid = (tread_y + 1.65f) * 0.5f;
            m.add_box({8.46f, -1.65f + h_solid, step_z}, {0.72f, h_solid, 0.115f}, {0.70f, 0.68f, 0.62f, 1.0f});
            // Non-slip brass nosing edge
            m.add_box({8.46f, tread_y + 0.005f, step_z + 0.10f}, {0.71f, 0.010f, 0.016f}, {0.50f, 0.46f, 0.36f, 1.0f});
        }
        // Solid lower turn landing slab (y = -1.16m) enclosing the bottom completely!
        m.add_box({8.46f, -1.42f, 1.72f}, {0.74f, 0.26f, 0.32f}, {0.66f, 0.64f, 0.58f, 1.0f});
        // Protective Steel Stairwell Handrail & Balusters (left edge x = 7.74, front edge z = 1.96)
        const Vec4 rail_c{0.26f, 0.42f, 0.38f, 1.0f};
        m.add_box({7.74f, 1.04f, 1.01f}, {0.032f, 0.030f, 0.96f}, rail_c); // Left top rail
        m.add_box({7.74f, 0.56f, 1.01f}, {0.022f, 0.020f, 0.96f}, rail_c); // Left mid bar
        m.add_box({8.47f, 1.04f, 1.96f}, {0.75f, 0.030f, 0.032f}, rail_c); // Front top rail
        m.add_box({8.47f, 0.56f, 1.96f}, {0.75f, 0.020f, 0.022f}, rail_c); // Front mid bar
        for (int pi = 0; pi < 5; ++pi) {
            m.add_box({7.74f, 0.52f, 0.14f + static_cast<float>(pi) * 0.455f}, {0.024f, 0.52f, 0.024f}, rail_c);
        }
        for (int pi = 1; pi <= 3; ++pi) {
            m.add_box({7.74f + static_cast<float>(pi) * 0.48f, 0.52f, 1.96f}, {0.024f, 0.52f, 0.024f}, rail_c);
        }

        // Single Unified Mood-Matched 2nd-Floor Campus Schoolyard Vista (cleanly shared by Hallway, Balcony & Classroom windows!)
        detail_ext::add_schoolyard_vista(m, -6.5f, 10.5f, 3.45f, ev.school_mood);
        return m;
    }

    if (ev.kind == ExteriorVenueKind::Nightclub) {
        // =====================================================================
        // 2. CYBER NIGHTCLUB (Neon Foyer + Illuminated Bar Counter + VIP Booths + DJ Wall)
        // =====================================================================
        const Vec4 floor_dk{0.11f, 0.12f, 0.20f, 1.0f};
        const Vec4 wall_nv{0.14f, 0.13f, 0.25f, 1.0f};
        const Vec4 wall_hi{0.19f, 0.16f, 0.32f, 1.0f};
        const Vec4 ceil_dk{0.08f, 0.08f, 0.16f, 1.0f};
        const Vec4 neon_cy{0.16f, 0.96f, 1.00f, 1.0f};
        const Vec4 neon_pk{1.00f, 0.22f, 0.72f, 1.0f};
        const Vec4 neon_gd{1.00f, 0.84f, 0.24f, 1.0f};
        const Vec4 velvet{0.44f, 0.12f, 0.34f, 1.0f};
        const Vec4 chrome{0.72f, 0.80f, 0.88f, 1.0f};

        detail_ext::add_doorway_bridge(m, floor_dk, {0.22f, 0.18f, 0.36f, 1.0f});

        // Glossy club floor & ceiling (x in [-4.60, 5.40], z in [0.06, 7.10])
        m.add_quad({-4.60f, 0.0f, 7.10f}, {5.40f, 0.0f, 7.10f}, {5.40f, 0.0f, 0.06f}, {-4.60f, 0.0f, 0.06f}, floor_dk, 1.6f);
        m.add_quad({-4.60f, H,    0.06f}, {5.40f, H,    0.06f}, {5.40f, H,    7.10f}, {-4.60f, H,    7.10f}, ceil_dk, 0.5f);

        // Glowing neon dancefloor runner strips guiding from doorway into Lounge & Bar!
        m.add_box({-0.80f, 0.006f, 3.55f}, {0.03f, 0.006f, 3.30f}, neon_cy);
        m.add_box({ 0.80f, 0.006f, 3.55f}, {0.03f, 0.006f, 3.30f}, neon_pk);
        m.add_box({ 0.40f, 0.006f, 2.50f}, {4.60f, 0.006f, 0.03f}, neon_cy);

        // Enclosing club walls (with open doorway on z = 0.06)
        m.add_quad({-4.60f, 0.0f, 0.06f}, {-0.55f, 0.0f, 0.06f}, {-0.55f, H, 0.06f}, {-4.60f, H, 0.06f}, wall_nv, 1.4f);
        m.add_quad({ 0.55f, 0.0f, 0.06f}, { 5.40f, 0.0f, 0.06f}, { 5.40f, H, 0.06f}, { 0.55f, H, 0.06f}, wall_nv, 1.4f);
        m.add_quad({-0.55f, 2.20f, 0.06f}, {0.55f, 2.20f, 0.06f}, {0.55f, H, 0.06f}, {-0.55f, H, 0.06f}, wall_nv);
        m.add_quad({-4.60f, 0.0f, 7.10f}, {-4.60f, 0.0f, 0.06f}, {-4.60f, H, 0.06f}, {-4.60f, H, 7.10f}, wall_hi, 1.4f);
        m.add_quad({ 5.40f, 0.0f, 0.06f}, { 5.40f, 0.0f, 7.10f}, { 5.40f, H, 7.10f}, { 5.40f, H, 0.06f}, wall_hi, 1.4f);
        m.add_quad({ 5.40f, 0.0f, 7.10f}, {-4.60f, 0.0f, 7.10f}, {-4.60f, H, 7.10f}, { 5.40f, H, 7.10f}, wall_nv, 1.4f);

        // Bright overhead neon ceiling light bars & foyer archway frame (ensures crisp readability!)
        for (float lz : {1.35f, 3.60f, 5.75f}) {
            m.add_box({ 0.40f, H - 0.06f, lz}, {3.80f, 0.045f, 0.12f}, (lz > 2.5f && lz < 4.5f) ? neon_pk : neon_cy);
        }
        // Horizontal neon wall bands
        m.add_box({-4.56f, 2.25f, 3.55f}, {0.03f, 0.04f, 3.40f}, neon_pk);
        m.add_box({ 5.36f, 2.25f, 3.55f}, {0.03f, 0.04f, 3.40f}, neon_cy);
        m.add_box({ 0.40f, 2.65f, 7.04f}, {4.80f, 0.05f, 0.04f}, neon_pk);

        // ILLUMINATED BAR COUNTER (x in [1.85, 5.15], z in [4.75, 5.75]) + Stools + Back-Wall Liquor Shelf!
        m.add_box({3.50f, 0.51f, 5.25f}, {1.62f, 0.51f, 0.46f}, {0.14f, 0.16f, 0.28f, 1.0f});
        m.add_box({3.50f, 1.04f, 5.22f}, {1.68f, 0.035f, 0.52f}, {0.20f, 0.24f, 0.36f, 1.0f}); // Bar top y=1.075
        m.add_box({3.50f, 0.97f, 4.76f}, {1.64f, 0.028f, 0.03f}, neon_cy);                     // Cyan under-glow strip
        m.add_box({3.50f, 0.10f, 4.76f}, {1.64f, 0.025f, 0.03f}, neon_pk);                     // Footrest neon
        for (int bi = 0; bi < 4; ++bi) {
            const float bx = 2.25f + static_cast<float>(bi) * 0.82f;
            m.add_cylinder_y({bx, 0.0f, 4.35f}, 0.16f, 0.04f, 0.04f, 10, chrome);
            m.add_cylinder_y({bx, 0.04f, 4.35f}, 0.03f, 0.03f, 0.66f, 8, chrome);
            m.add_cylinder_y({bx, 0.70f, 4.35f}, 0.18f, 0.18f, 0.07f, 12, velvet);
        }
        // Glowing Liquor Bottle Display Shelves along back wall behind Bar Counter (z = 6.86)
        m.add_box({3.55f, 1.45f, 6.94f}, {1.50f, 0.95f, 0.14f}, {0.10f, 0.11f, 0.20f, 1.0f});
        for (float sy : {1.15f, 1.62f, 2.08f}) {
            m.add_box({3.55f, sy, 6.86f}, {1.44f, 0.028f, 0.14f}, neon_cy);
            for (int k = 0; k < 8; ++k) {
                const float kx = 2.25f + static_cast<float>(k) * 0.36f;
                const Vec4 bc = (k % 3 == 0) ? neon_gd : ((k % 3 == 1) ? neon_pk : neon_cy);
                m.add_cylinder_y({kx, sy + 0.025f, 6.84f}, 0.064f, 0.044f, 0.32f, 10, bc);
            }
        }
        // Neon "BAR" glow header plaque above shelves
        m.add_box({3.55f, 2.66f, 6.96f}, {0.95f, 0.16f, 0.04f}, neon_pk);
        m.add_box({3.55f, 2.66f, 6.91f}, {0.82f, 0.08f, 0.02f}, {0.98f, 0.96f, 1.00f, 1.0f});

        // VIP VELVET LOUNGE BOOTHS (2 plush bays on left wall: x in [-4.52, -2.15])
        for (float bz : {3.35f, 5.75f}) {
            // Sofa base & tall velvet backrest + gold trim
            m.add_box({-4.08f, 0.26f, bz}, {0.42f, 0.26f, 0.72f}, velvet);
            m.add_box({-4.42f, 0.64f, bz}, {0.10f, 0.38f, 0.72f}, velvet);
            m.add_box({-3.75f, 0.26f, bz - 0.66f}, {0.72f, 0.26f, 0.12f}, velvet);
            m.add_box({-3.75f, 0.26f, bz + 0.66f}, {0.72f, 0.26f, 0.12f}, velvet);
            m.add_box({-4.42f, 1.04f, bz}, {0.11f, 0.03f, 0.74f}, neon_gd);
            // Illuminated Low Glass Cocktail Table (top y = 0.62)
            m.add_box({-2.75f, 0.29f, bz}, {0.36f, 0.29f, 0.34f}, {0.14f, 0.16f, 0.26f, 1.0f});
            m.add_box({-2.75f, 0.60f, bz}, {0.56f, 0.025f, 0.44f}, {0.28f, 0.74f, 0.88f, 0.92f});
            m.add_box({-2.75f, 0.56f, bz}, {0.58f, 0.018f, 0.46f}, neon_pk);
        }

        // DJ BOOTH & SPECTRUM EQUALIZER WALL (x in [-1.15, 1.05], z in [6.32, 7.10])
        m.add_box({-0.05f, 0.58f, 6.68f}, {1.08f, 0.58f, 0.34f}, {0.12f, 0.14f, 0.24f, 1.0f});
        m.add_box({-0.05f, 1.18f, 6.68f}, {1.12f, 0.03f, 0.36f}, neon_cy);
        m.add_cylinder_y({-0.45f, 1.21f, 6.68f}, 0.18f, 0.18f, 0.03f, 14, {0.22f, 0.24f, 0.30f, 1.0f});
        m.add_cylinder_y({ 0.35f, 1.21f, 6.68f}, 0.18f, 0.18f, 0.03f, 14, {0.22f, 0.24f, 0.30f, 1.0f});
        const float eq_h[7] = {0.85f, 1.35f, 1.05f, 1.55f, 1.20f, 0.90f, 1.30f};
        for (int ei = 0; ei < 7; ++ei) {
            const float ex = -0.95f + static_cast<float>(ei) * 0.30f;
            const Vec4 ec = (ei % 2 == 0) ? neon_cy : neon_pk;
            m.add_box({ex, 1.22f + eq_h[ei] * 0.45f, 7.03f}, {0.10f, eq_h[ei] * 0.45f, 0.03f}, ec);
        }

        // Neon Foyer Side Credenza (x in [3.10, 4.10], z in [0.06, 0.68], top y = 0.88)
        m.add_box({3.60f, 0.43f, 0.36f}, {0.48f, 0.43f, 0.28f}, {0.16f, 0.18f, 0.30f, 1.0f});
        m.add_box({3.60f, 0.87f, 0.36f}, {0.52f, 0.025f, 0.30f}, neon_pk);
        return m;
    }

    // =========================================================================
    // 3. INSTITUTIONAL OFFICE (Fluorescent Hallway + Pantry / Water Cooler + Open Cubicle Edge)
    // =========================================================================
    const Vec4 carpet{0.44f, 0.49f, 0.54f, 1.0f};
    const Vec4 pantry_tile{0.78f, 0.80f, 0.78f, 1.0f};
    const Vec4 wall_off{0.89f, 0.90f, 0.86f, 1.0f};
    const Vec4 dado_off{0.74f, 0.78f, 0.76f, 1.0f};
    const Vec4 trim_off{0.52f, 0.58f, 0.56f, 1.0f};
    const Vec4 ceil_off{0.93f, 0.95f, 0.94f, 1.0f};
    const Vec4 birch{0.82f, 0.70f, 0.52f, 1.0f};
    const Vec4 fab{0.42f, 0.52f, 0.60f, 1.0f};
    const Vec4 metal{0.66f, 0.70f, 0.74f, 1.0f};
    const Vec4 light_f{0.96f, 0.99f, 1.00f, 1.0f};

    detail_ext::add_doorway_bridge(m, carpet, {0.32f, 0.36f, 0.38f, 1.0f});

    // Floors (Carpet in Hallway & Cubicles, Crisp Tile in Breakroom Pantry!) & Ceilings
    m.add_quad({-5.00f, 0.0f, 6.20f}, { 1.35f, 0.0f, 6.20f}, { 1.35f, 0.0f, 0.06f}, {-5.00f, 0.0f, 0.06f}, carpet, 1.8f);
    m.add_quad({ 1.35f, 0.0f, 2.75f}, { 5.60f, 0.0f, 2.75f}, { 5.60f, 0.0f, 0.06f}, { 1.35f, 0.0f, 0.06f}, carpet, 1.8f);
    m.add_quad({ 1.35f, 0.0f, 6.20f}, { 5.60f, 0.0f, 6.20f}, { 5.60f, 0.0f, 2.75f}, { 1.35f, 0.0f, 2.75f}, pantry_tile, 2.4f);
    m.add_quad({-5.00f, H,    0.06f}, { 5.60f, H,    0.06f}, { 5.60f, H,    6.20f}, {-5.00f, H,    6.20f}, ceil_off, 0.6f);

    // Recessed corporate fluorescent panels
    for (float fx : {-3.2f, 0.0f, 3.4f}) {
        m.add_box({fx, H - 0.04f, 1.45f}, {0.95f, 0.03f, 0.24f}, light_f);
        m.add_box({fx, H - 0.04f, 4.45f}, {0.95f, 0.03f, 0.24f}, light_f);
    }

    // Exterior office walls
    detail_ext::add_dado_wall_x(m, -5.00f, -0.55f, 0.06f, H, true, dado_off, trim_off, wall_off);
    detail_ext::add_dado_wall_x(m,  0.55f,  5.60f, 0.06f, H, true, dado_off, trim_off, wall_off);
    m.add_quad({-0.55f, 2.20f, 0.06f}, {0.55f, 2.20f, 0.06f}, {0.55f, H, 0.06f}, {-0.55f, H, 0.06f}, wall_off);
    detail_ext::add_dado_wall_z(m, -5.00f, 0.06f, 6.20f, H, true,  dado_off, trim_off, wall_off);
    detail_ext::add_dado_wall_z(m,  5.60f, 0.06f, 6.20f, H, false, dado_off, trim_off, wall_off);
    detail_ext::add_dado_wall_x(m, -5.00f, 5.60f, 6.20f, H, false, dado_off, trim_off, wall_off);

    // Boss's Executive Office Glass Doorway (left hallway end x = -4.96, z = 1.45) + Potted Ficus
    m.add_box({-4.96f, 1.12f, 1.45f}, {0.04f, 1.12f, 0.56f}, {0.36f, 0.24f, 0.16f, 1.0f});
    m.add_box({-4.92f, 1.38f, 1.45f}, {0.02f, 0.62f, 0.36f}, {0.72f, 0.86f, 0.92f, 0.92f});
    m.add_box({-4.91f, 2.38f, 1.45f}, {0.03f, 0.10f, 0.36f}, {0.92f, 0.78f, 0.26f, 1.0f}); // Gold "BOSS" nameplate
    m.add_cylinder_y({-4.62f, 0.0f, 0.42f}, 0.20f, 0.24f, 0.42f, 10, {0.72f, 0.42f, 0.26f, 1.0f});
    m.add_cylinder_y({-4.62f, 0.42f, 0.42f}, 0.05f, 0.04f, 0.55f, 8, {0.42f, 0.28f, 0.16f, 1.0f});
    m.add_box({-4.62f, 1.18f, 0.42f}, {0.26f, 0.30f, 0.26f}, {0.22f, 0.58f, 0.28f, 1.0f});

    // Motivational Corporate Posters on Hallway Wall + Credenza (x in [3.00, 4.00], z in [0.06, 0.62])
    m.add_box({-2.40f, 1.72f, 0.09f}, {0.54f, 0.38f, 0.025f}, {0.16f, 0.26f, 0.42f, 1.0f});
    m.add_box({-2.40f, 1.72f, 0.118f}, {0.44f, 0.28f, 0.01f}, {0.96f, 0.94f, 0.88f, 1.0f});
    m.add_box({-2.40f, 1.74f, 0.130f}, {0.28f, 0.06f, 0.008f}, {0.92f, 0.36f, 0.24f, 1.0f});
    m.add_box({ 3.50f, 0.42f, 0.34f}, {0.48f, 0.42f, 0.26f}, birch);
    m.add_box({ 3.50f, 0.84f, 0.34f}, {0.50f, 0.025f, 0.28f}, {0.94f, 0.94f, 0.92f, 1.0f});

    // BREAKROOM / PANTRY NOOK (right half: x in [1.45, 5.60], z in [2.75, 6.20])
    m.add_box({1.30f, 0.74f, 4.82f}, {0.12f, 0.74f, 1.36f}, fab); // Half-height partition between Pantry & Cubicles
    m.add_box({1.30f, 1.49f, 4.82f}, {0.14f, 0.025f, 1.38f}, metal);
    // Pantry Counter & Coffee Station (x in [2.10, 5.45], z in [5.45, 6.18], top y = 0.94)
    m.add_box({3.78f, 0.46f, 5.82f}, {1.66f, 0.46f, 0.35f}, {0.82f, 0.84f, 0.82f, 1.0f});
    m.add_box({3.78f, 0.93f, 5.80f}, {1.70f, 0.03f, 0.38f}, birch);
    m.add_box({3.78f, 2.08f, 5.96f}, {1.64f, 0.36f, 0.22f}, {0.86f, 0.88f, 0.86f, 1.0f}); // Upper cabinets
    // Drip Coffee Maker & Microwave on counter
    m.add_box({3.45f, 1.14f, 5.92f}, {0.16f, 0.20f, 0.14f}, {0.18f, 0.20f, 0.22f, 1.0f});
    m.add_cylinder_y({3.45f, 0.96f, 5.84f}, 0.08f, 0.07f, 0.14f, 10, {0.26f, 0.15f, 0.08f, 1.0f});
    m.add_box({2.30f, 1.12f, 5.92f}, {0.26f, 0.18f, 0.18f}, {0.90f, 0.92f, 0.94f, 1.0f});
    // Water Cooler with Sky-Blue 5-Gallon Jug (x = 5.20, z = 3.18)
    m.add_box({5.20f, 0.50f, 3.18f}, {0.24f, 0.50f, 0.24f}, {0.94f, 0.96f, 0.97f, 1.0f});
    m.add_cylinder_y({5.20f, 1.00f, 3.18f}, 0.18f, 0.18f, 0.46f, 12, {0.42f, 0.82f, 0.98f, 0.90f});
    // Exterior Breakroom Vending Machine (x = 5.20, z = 4.35)
    m.add_box({5.20f, 0.98f, 4.35f}, {0.34f, 0.98f, 0.52f}, {0.18f, 0.32f, 0.46f, 1.0f});
    m.add_box({4.85f, 1.15f, 4.35f}, {0.02f, 0.52f, 0.36f}, {0.72f, 0.88f, 0.96f, 1.0f});
    // Round Break Table & Chairs (x = 3.10, z = 4.05, top y = 0.78)
    m.add_cylinder_y({3.10f, 0.0f, 4.05f}, 0.28f, 0.06f, 0.04f, 12, metal);
    m.add_cylinder_y({3.10f, 0.04f, 4.05f}, 0.045f, 0.045f, 0.72f, 10, metal);
    m.add_cylinder_y({3.10f, 0.75f, 4.05f}, 0.52f, 0.52f, 0.035f, 16, birch);

    // OPEN-PLAN CUBICLE BAY EDGE (left half: x in [-4.85, -2.55], bays A & B!)
    for (float cz : {3.35f, 5.45f}) {
        // Fabric cubicle partition walls
        m.add_box({-3.70f, 0.66f, cz - 0.48f}, {1.15f, 0.66f, 0.04f}, fab);
        m.add_box({-3.70f, 1.33f, cz - 0.48f}, {1.16f, 0.025f, 0.05f}, metal);
        // Office desk (top y = 0.78) + Glowing LCD Monitor + Keyboard + Rolling Chair
        m.add_box({-3.70f, 0.76f, cz}, {1.05f, 0.028f, 0.42f}, birch);
        m.add_box({-4.68f, 0.38f, cz}, {0.04f, 0.38f, 0.38f}, metal);
        m.add_box({-2.72f, 0.38f, cz}, {0.04f, 0.38f, 0.38f}, metal);
        // Monitor screen facing +Z toward aisle
        m.add_box({-4.10f, 1.06f, cz - 0.20f}, {0.30f, 0.20f, 0.025f}, {0.18f, 0.20f, 0.24f, 1.0f});
        m.add_box({-4.10f, 1.06f, cz - 0.172f}, {0.27f, 0.17f, 0.01f}, {0.72f, 0.90f, 0.98f, 1.0f});
        m.add_box({-4.10f, 0.82f, cz - 0.20f}, {0.06f, 0.06f, 0.06f}, metal);
        m.add_box({-4.10f, 0.795f, cz + 0.08f}, {0.20f, 0.014f, 0.07f}, {0.22f, 0.24f, 0.28f, 1.0f});
    }

    return m;
}

// =============================================================================
// Interactive Stylized Nightclub Bunny Girl Server NPC (PG-13 Absurdist Comedy)
// Local front faces +Z; rotates cleanly toward the player during conversation!
// =============================================================================
[[nodiscard]] inline MeshData build_bunny_girl_npc_mesh(bool holding_tray_drink) {
    MeshData m;
    const Vec4 skin{0.96f, 0.84f, 0.75f, 1.0f};
    const Vec4 blush{0.98f, 0.62f, 0.66f, 1.0f};
    const Vec4 suit_blk{0.11f, 0.10f, 0.16f, 1.0f};
    const Vec4 velvet_trim{0.24f, 0.14f, 0.30f, 1.0f};
    const Vec4 hair{0.16f, 0.11f, 0.22f, 1.0f};
    const Vec4 ear_pink{1.00f, 0.56f, 0.78f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 0.99f, 1.0f};
    const Vec4 bowtie_red{0.96f, 0.20f, 0.36f, 1.0f};
    const Vec4 heels{0.92f, 0.16f, 0.44f, 1.0f};
    const Vec4 tray_silver{0.84f, 0.88f, 0.94f, 1.0f};
    const Vec4 neon_drink{1.00f, 0.42f, 0.78f, 0.96f};
    const Vec4 neon_cyan{0.22f, 0.96f, 1.00f, 1.0f};

    // Heels & sleek legs (tights + stylized silhouette)
    m.add_box({-0.075f, 0.04f,  0.02f}, {0.042f, 0.04f, 0.075f}, heels);
    m.add_box({ 0.075f, 0.04f,  0.02f}, {0.042f, 0.04f, 0.075f}, heels);
    m.add_box({-0.075f, 0.42f,  0.00f}, {0.046f, 0.35f, 0.048f}, {0.22f, 0.18f, 0.28f, 1.0f});
    m.add_box({ 0.075f, 0.42f,  0.00f}, {0.046f, 0.35f, 0.048f}, {0.22f, 0.18f, 0.28f, 1.0f});

    // Stylized low-cut sweetheart corset/vest outfit + hourglass waist + fluffy white bunny tail!
    m.add_box({0.0f, 0.84f, 0.00f}, {0.155f, 0.13f, 0.095f}, suit_blk);         // Hips
    m.add_box({0.0f, 1.01f, 0.00f}, {0.118f, 0.10f, 0.082f}, suit_blk);         // Waist
    m.add_box({0.0f, 1.17f, 0.01f}, {0.152f, 0.11f, 0.098f}, suit_blk);         // Sweetheart corset bodice
    m.add_box({0.0f, 1.24f, 0.102f}, {0.128f, 0.024f, 0.012f}, neon_drink);     // Vibrant pink sweetheart trim
    m.add_box({0.0f, 0.96f, 0.092f}, {0.122f, 0.016f, 0.010f}, velvet_trim);    // Waist cinch highlight
    m.add_box({0.0f, 1.31f, 0.00f}, {0.115f, 0.065f, 0.075f}, skin);            // Upper chest / collarbone
    m.add_box({0.0f, 1.38f, 0.00f}, {0.050f, 0.045f, 0.050f}, skin);            // Neck
    // Crisp white collar & bright red bowtie!
    m.add_box({0.0f, 1.37f, 0.00f}, {0.068f, 0.028f, 0.064f}, white);
    m.add_box({-0.040f, 1.36f, 0.068f}, {0.036f, 0.024f, 0.014f}, bowtie_red);
    m.add_box({ 0.040f, 1.36f, 0.068f}, {0.036f, 0.024f, 0.014f}, bowtie_red);
    m.add_box({ 0.000f, 1.36f, 0.072f}, {0.016f, 0.018f, 0.016f}, bowtie_red);
    // Fluffy white cotton bunny tail on back (-Z)!
    m.add_box({0.0f, 0.85f, -0.125f}, {0.072f, 0.072f, 0.065f}, white);

    // Arms with white wrist cuffs (left arm relaxed on hip, right arm holding illuminated serving tray forward!)
    m.add_box({-0.195f, 1.15f, 0.00f}, {0.038f, 0.16f, 0.040f}, skin);
    m.add_box({-0.195f, 0.99f, 0.02f}, {0.046f, 0.032f, 0.048f}, white); // Left cuff
    m.add_box({ 0.195f, 1.18f, 0.06f}, {0.038f, 0.12f, 0.042f}, skin);
    m.add_box({ 0.215f, 1.12f, 0.18f}, {0.040f, 0.036f, 0.12f}, skin);   // Forearm extending tray
    m.add_box({ 0.215f, 1.12f, 0.24f}, {0.048f, 0.044f, 0.030f}, white); // Right cuff

    // Head, expressive cheerful/witty face on +Z, hair & tall signature Bunny Ears Headband!
    m.add_box({0.0f, 1.53f, 0.00f}, {0.105f, 0.118f, 0.102f}, skin);
    // Expressive eyes (dark iris + bright white highlight glints), arched brows, rosy cheeks & cheerful smile
    m.add_box({-0.040f, 1.545f, 0.105f}, {0.018f, 0.020f, 0.006f}, hair);
    m.add_box({ 0.040f, 1.545f, 0.105f}, {0.018f, 0.020f, 0.006f}, hair);
    m.add_box({-0.034f, 1.553f, 0.110f}, {0.006f, 0.006f, 0.003f}, white);
    m.add_box({ 0.046f, 1.553f, 0.110f}, {0.006f, 0.006f, 0.003f}, white);
    m.add_box({-0.042f, 1.576f, 0.105f}, {0.024f, 0.006f, 0.005f}, hair);
    m.add_box({ 0.042f, 1.576f, 0.105f}, {0.024f, 0.006f, 0.005f}, hair);
    m.add_box({-0.064f, 1.512f, 0.104f}, {0.018f, 0.010f, 0.004f}, blush);
    m.add_box({ 0.064f, 1.512f, 0.104f}, {0.018f, 0.010f, 0.004f}, blush);
    m.add_box({ 0.000f, 1.482f, 0.105f}, {0.028f, 0.008f, 0.005f}, {0.90f, 0.28f, 0.40f, 1.0f});
    // Hair & Ponytail
    m.add_box({ 0.00f, 1.62f, -0.015f}, {0.116f, 0.068f, 0.112f}, hair);
    m.add_box({-0.108f, 1.50f,  0.015f}, {0.022f, 0.12f, 0.075f}, hair);
    m.add_box({ 0.108f, 1.50f,  0.015f}, {0.022f, 0.12f, 0.075f}, hair);
    m.add_box({ 0.00f, 1.46f, -0.115f}, {0.078f, 0.17f, 0.058f}, hair);
    // Tall Bunny-Ear Headband (black outer ears + vibrant pink inner ears!)
    m.add_box({ 0.00f, 1.675f, 0.01f}, {0.118f, 0.018f, 0.024f}, suit_blk);
    m.add_box({-0.062f, 1.84f, 0.01f}, {0.032f, 0.165f, 0.020f}, suit_blk);
    m.add_box({-0.062f, 1.83f, 0.026f}, {0.016f, 0.130f, 0.008f}, ear_pink);
    m.add_box({ 0.062f, 1.84f, 0.01f}, {0.032f, 0.165f, 0.020f}, suit_blk);
    m.add_box({ 0.062f, 1.83f, 0.026f}, {0.016f, 0.130f, 0.008f}, ear_pink);

    // Illuminated Round Silver Serving Tray held forward-right!
    m.add_cylinder_y({0.23f, 1.155f, 0.33f}, 0.19f, 0.20f, 0.022f, 16, tray_silver);
    m.add_cylinder_y({0.23f, 1.150f, 0.33f}, 0.198f, 0.198f, 0.008f, 16, neon_cyan);
    if (holding_tray_drink) {
        // Complimentary Glowing House Special Martini Glass on Tray!
        m.add_cylinder_y({0.23f, 1.178f, 0.33f}, 0.050f, 0.012f, 0.014f, 10, white);
        m.add_cylinder_y({0.23f, 1.192f, 0.33f}, 0.010f, 0.010f, 0.095f, 8, white);
        m.add_cylinder_y({0.23f, 1.287f, 0.33f}, 0.014f, 0.088f, 0.095f, 12, neon_drink);
        m.add_box({0.26f, 1.40f, 0.33f}, {0.008f, 0.055f, 0.008f}, neon_cyan); // Glowing cocktail straw
    }
    return m;
}

// =============================================================================
// Mustachioed Greasy Uncle Bunny Server NPC (15% Nightclub Roll — v0.1.13!)
//   - Broad manly shoulders + proud beer-belly dad-bod squeezed confidently into
//     the glossy black patent-leather strapless bunny bodysuit (CHANNEL B),
//     sheer fishnet stockings (CHANNEL D) & crimson-sole heels!
//   - Mapped with 256x256 procedural Greasy Uncle face texture (CHANNEL A) +
//     sculpted 3D handlebar mustache, slick glossy combed-back oily hair with
//     subtle receding M-hairline, and tall bunny-ear headband!
// =============================================================================
[[nodiscard]] inline MeshData build_greasy_uncle_bunny_mesh(bool holding_tray_drink) {
    MeshData m;
    const Vec4 skin{0.90f, 0.74f, 0.63f, 1.0f};
    const Vec4 suit_blk{0.052f, 0.049f, 0.075f, 1.0f};
    const Vec4 suit_hi{0.12f, 0.12f, 0.17f, 1.0f};
    const Vec4 crimson{0.88f, 0.12f, 0.22f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 1.00f, 1.0f};
    const Vec4 hair_oil{0.075f, 0.068f, 0.085f, 1.0f};
    const Vec4 ear_pink{0.98f, 0.74f, 0.84f, 1.0f};
    const Vec4 tray_metal{0.87f, 0.90f, 0.95f, 1.0f};
    const Vec4 neon_drink{1.00f, 0.42f, 0.78f, 1.0f};
    const Vec4 neon_cyan{0.22f, 0.96f, 1.00f, 1.0f};
    const Vec4 gold_btn{0.98f, 0.82f, 0.24f, 1.0f};

    auto tag_uv = [&](std::size_t start, Vec2 uv) {
        for (std::size_t i = start; i < m.vertices.size(); ++i) m.vertices[i].uv = uv;
    };

    // 1. Sturdy Masculine Legs in Sheer Black Fishnet Stockings (CHANNEL D: uv = {1.0, 0.0})
    {
        const std::size_t s = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            const float fx = sx * 0.105f;
            m.add_tapered_limb({fx, 0.085f, -0.010f}, {fx, 0.34f, -0.016f}, 0.044f, 0.062f, 16, skin, false);
            m.add_tapered_limb({fx, 0.34f,  -0.016f}, {fx, 0.50f,  0.004f}, 0.060f, 0.056f, 16, skin, false);
            m.add_tapered_limb({fx, 0.50f,   0.004f}, {fx, 0.83f, -0.004f}, 0.056f, 0.084f, 16, skin, true);
        }
        tag_uv(s, {1.0f, 0.0f});
    }

    // 2. Glossy Black Red-Sole Stiletto Heels!
    {
        const std::size_t s = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            const float fx = sx * 0.105f;
            m.add_ellipsoid({fx, 0.032f, 0.062f}, {0.042f, 0.026f, 0.082f}, 8, 12, suit_blk, 0.15f, sx * 0.08f, 0.0f);
            m.add_ellipsoid({fx, 0.085f, -0.022f}, {0.040f, 0.036f, 0.038f}, 8, 10, suit_blk);
            m.add_tapered_limb({fx, 0.001f, -0.038f}, {fx, 0.084f, -0.024f}, 0.010f, 0.018f, 8, suit_blk, true);
        }
        tag_uv(s, {0.0f, 0.92f});
        const std::size_t sr = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            m.add_ellipsoid({sx * 0.105f, 0.009f, 0.058f}, {0.036f, 0.008f, 0.070f}, 6, 10, crimson);
        }
        tag_uv(sr, {0.0f, 0.72f});
    }

    // 3. Broad Masculine Torso + Proud Beer-Belly Dad-Bod squeezed into Glossy Black Patent-Leather Bodysuit! (CHANNEL B)
    {
        const std::size_t s = m.vertices.size();
        m.add_elliptic_frustum({0.0f, 0.76f, -0.005f}, {0.135f, 0.095f}, {0.0f, 0.90f, 0.008f}, {0.186f, 0.135f}, 20, suit_blk, true, false);
        // Signature proudly protruding beer belly / dad-bod!
        m.add_ellipsoid({0.0f, 0.995f, 0.046f}, {0.186f, 0.148f, 0.148f}, 12, 18, suit_blk);
        m.add_elliptic_frustum({0.0f, 0.90f, 0.008f}, {0.186f, 0.135f}, {0.0f, 1.15f, 0.010f}, {0.194f, 0.130f}, 20, suit_blk, false, false);
        m.add_elliptic_frustum({0.0f, 1.15f, 0.010f}, {0.194f, 0.130f}, {0.0f, 1.245f, 0.004f}, {0.200f, 0.118f}, 20, suit_blk, false, true);
        tag_uv(s, {3.0f, 0.85f});

        // Crimson sweetheart top trim & high-cut leg trim
        const std::size_t st = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            m.add_tapered_limb({0.0f, 1.225f, 0.128f}, {sx * 0.105f, 1.258f, 0.116f}, 0.013f, 0.013f, 8, crimson, true);
            m.add_tapered_limb({sx * 0.105f, 1.258f, 0.116f}, {sx * 0.198f, 1.225f, 0.032f}, 0.013f, 0.013f, 8, crimson, true);
            m.add_tapered_limb({sx * 0.198f, 1.225f, 0.032f}, {sx * 0.165f, 1.195f, -0.095f}, 0.013f, 0.013f, 8, crimson, true);
            m.add_tapered_limb({sx * 0.165f, 1.195f, -0.095f}, {0.0f, 1.180f, -0.120f}, 0.013f, 0.013f, 8, crimson, true);
            m.add_tapered_limb({sx * 0.055f, 0.770f, 0.092f}, {sx * 0.175f, 0.878f, 0.028f}, 0.012f, 0.012f, 8, crimson, true);
            m.add_tapered_limb({sx * 0.175f, 0.878f, 0.028f}, {sx * 0.112f, 0.795f, -0.102f}, 0.012f, 0.012f, 8, crimson, true);
        }
        tag_uv(st, {0.0f, 0.65f});
    }

    // 4. Broad Bare Upper Chest, Neck, Muscular Arms (CHANNEL D arm_mask = 1.0 -> pure warm skin!)
    {
        const std::size_t s = m.vertices.size();
        m.add_elliptic_frustum({0.0f, 1.235f, 0.002f}, {0.196f, 0.114f}, {0.0f, 1.352f, -0.004f}, {0.222f, 0.106f}, 18, skin, false, true);
        m.add_elliptic_frustum({0.0f, 1.345f, -0.004f}, {0.132f, 0.084f}, {0.0f, 1.462f, 0.002f}, {0.064f, 0.062f}, 14, skin, false, true);
        // Subtle comedic organic V-tufts of chest hair (zero flat brown sticker disc!)
        const Vec4 chest_hair{0.26f, 0.20f, 0.18f, 1.0f};
        m.add_tapered_limb({ 0.000f, 1.268f, 0.112f}, { 0.000f, 1.318f, 0.108f}, 0.008f, 0.004f, 6, chest_hair, true);
        m.add_tapered_limb({-0.010f, 1.278f, 0.111f}, {-0.036f, 1.312f, 0.106f}, 0.007f, 0.003f, 6, chest_hair, true);
        m.add_tapered_limb({ 0.010f, 1.278f, 0.111f}, { 0.036f, 1.312f, 0.106f}, 0.007f, 0.003f, 6, chest_hair, true);
        m.add_tapered_limb({-0.008f, 1.294f, 0.110f}, {-0.052f, 1.326f, 0.102f}, 0.006f, 0.002f, 6, chest_hair, true);
        m.add_tapered_limb({ 0.008f, 1.294f, 0.110f}, { 0.052f, 1.326f, 0.102f}, 0.006f, 0.002f, 6, chest_hair, true);

        // Left arm proudly resting on hip (shoulders tucked cleanly into upper chest)!
        const Vec3 l_sh{-0.214f, 1.320f, 0.000f}, l_el{-0.305f, 1.140f, -0.012f}, l_wr{-0.206f, 0.990f, 0.055f};
        m.add_ellipsoid(l_sh, {0.058f, 0.056f, 0.056f}, 8, 12, skin);
        m.add_tapered_limb(l_sh, l_el, 0.054f, 0.045f, 12, skin, true);
        m.add_ellipsoid(l_el, {0.045f, 0.045f, 0.045f}, 8, 10, skin);
        m.add_tapered_limb(l_el, l_wr, 0.044f, 0.036f, 12, skin, true);
        m.add_ellipsoid({-0.190f, 0.972f, 0.070f}, {0.036f, 0.036f, 0.032f}, 8, 10, skin);

        // Right arm confidently holding the gleaming serving tray!
        const Vec3 r_sh{0.214f, 1.320f, 0.000f}, r_el{0.295f, 1.160f, 0.058f}, r_wr{0.285f, 1.245f, 0.235f};
        m.add_ellipsoid(r_sh, {0.058f, 0.056f, 0.056f}, 8, 12, skin);
        m.add_tapered_limb(r_sh, r_el, 0.054f, 0.045f, 12, skin, true);
        m.add_ellipsoid(r_el, {0.045f, 0.045f, 0.045f}, 8, 10, skin);
        m.add_tapered_limb(r_el, r_wr, 0.044f, 0.036f, 12, skin, true);
        m.add_ellipsoid({0.285f, 1.268f, 0.265f}, {0.044f, 0.022f, 0.044f}, 8, 10, skin);
        tag_uv(s, {1.0f, 1.0f}); // Pure skin (arm_mask = 1.0)
    }

    // 5. Crisp White Tuxedo Collar + Bright Red Bowtie + White Cuffs + Fluffy White Bunny Tail + Tray!
    {
        const std::size_t s = m.vertices.size();
        m.add_tapered_limb({0.0f, 1.392f, 0.002f}, {0.0f, 1.430f, 0.002f}, 0.072f, 0.068f, 16, white, true);
        m.add_ellipsoid({-0.038f, 1.404f, 0.074f}, {0.036f, 0.022f, 0.014f}, 6, 10, crimson, 0.0f, 0.0f,  0.18f);
        m.add_ellipsoid({ 0.038f, 1.404f, 0.074f}, {0.036f, 0.022f, 0.014f}, 6, 10, crimson, 0.0f, 0.0f, -0.18f);
        m.add_ellipsoid({ 0.000f, 1.404f, 0.080f}, {0.016f, 0.018f, 0.015f}, 6, 8, crimson);
        // White buttoned cuffs
        m.add_tapered_limb({-0.238f, 1.032f, 0.036f}, {-0.205f, 0.985f, 0.058f}, 0.046f, 0.049f, 14, white, true);
        m.add_tapered_limb({ 0.292f, 1.225f, 0.185f}, { 0.285f, 1.248f, 0.242f}, 0.046f, 0.049f, 14, white, true);
        m.add_ellipsoid({-0.258f, 1.010f, 0.048f}, {0.009f, 0.009f, 0.009f}, 5, 6, gold_btn);
        m.add_ellipsoid({ 0.332f, 1.236f, 0.214f}, {0.009f, 0.009f, 0.009f}, 5, 6, gold_btn);
        // Fluffy white bunny tail on rear
        m.add_ellipsoid({ 0.000f, 0.895f, -0.168f}, {0.068f, 0.066f, 0.064f}, 8, 12, white);
        m.add_ellipsoid({-0.038f, 0.915f, -0.162f}, {0.038f, 0.036f, 0.036f}, 6, 8, white);
        m.add_ellipsoid({ 0.038f, 0.915f, -0.162f}, {0.038f, 0.036f, 0.036f}, 6, 8, white);
        tag_uv(s, {0.0f, 0.22f});

        // Serving Tray + Drinks
        const std::size_t st = m.vertices.size();
        const Vec3 tray_c{0.288f, 1.286f, 0.275f};
        m.add_cylinder_y(tray_c, 0.180f, 0.192f, 0.020f, 20, tray_metal, true);
        m.add_cylinder_y({tray_c.x, tray_c.y + 0.018f, tray_c.z}, 0.192f, 0.194f, 0.008f, 20, neon_cyan, false);
        if (holding_tray_drink) {
            m.add_cylinder_y({tray_c.x - 0.04f, tray_c.y + 0.020f, tray_c.z}, 0.048f, 0.012f, 0.014f, 10, white);
            m.add_cylinder_y({tray_c.x - 0.04f, tray_c.y + 0.034f, tray_c.z}, 0.010f, 0.010f, 0.095f, 8, white);
            m.add_cylinder_y({tray_c.x - 0.04f, tray_c.y + 0.129f, tray_c.z}, 0.014f, 0.084f, 0.092f, 14, neon_drink);
            m.add_box({tray_c.x - 0.01f, tray_c.y + 0.240f, tray_c.z}, {0.008f, 0.055f, 0.008f}, neon_cyan);
        }
        tag_uv(st, {0.0f, 0.78f});
    }

    // 6. Broad Square-Jawed Uncle Head Mapped to 256x256 Procedural Uncle Face Texture (CHANNEL A: uv.x < -0.5)
    const Vec3 head_c{0.0f, 1.568f, 0.010f};
    {
        static constexpr int kLat = 20;
        static constexpr int kLon = 30;
        static constexpr float kFaceSpanRad = 1.15f;
        const uint32_t base_v = static_cast<uint32_t>(m.vertices.size());

        auto eval_uncle_head = [&](float lat_t, float lon_t) noexcept -> Vec3 {
            const float phi = -0.5f * kPi + lat_t * kPi;
            const float theta = -kPi + lon_t * kTwoPi;
            const float cp = std::cos(phi), sp = std::sin(phi);
            const float st = std::sin(theta), ct = std::cos(theta);
            // Broader masculine square jaw + fuller cheeks + stronger nose bridge!
            float rx = 0.114f;
            float ry = 0.126f;
            float rz = 0.112f;
            const float jaw_w = bunny_sdf::smoothstep_f(-0.10f, -0.75f, sp);
            rx *= (1.0f + 0.06f * jaw_w - 0.14f * bunny_sdf::smoothstep_f(-0.68f, -0.96f, sp));
            const float nose_b = 0.012f * std::exp(-std::pow(theta / 0.18f, 2.0f))
                               * std::exp(-std::pow((sp + 0.18f) / 0.18f, 2.0f))
                               * bunny_sdf::smoothstep_f(0.45f, 0.90f, ct);
            return head_c + Vec3{rx * cp * st, ry * sp, rz * cp * ct + nose_b};
        };

        for (int i = 0; i <= kLat; ++i) {
            const float lat_t = static_cast<float>(i) / static_cast<float>(kLat);
            const float phi = -0.5f * kPi + lat_t * kPi;
            const float sp = std::sin(phi);
            const float face_v = clamp_val(0.50f + (sp + 0.02f) * 0.54f, 0.02f, 0.98f);
            for (int j = 0; j <= kLon; ++j) {
                const float lon_t = static_cast<float>(j) / static_cast<float>(kLon);
                const float theta = -kPi + lon_t * kTwoPi;
                const Vec3 p = eval_uncle_head(lat_t, lon_t);
                const Vec3 nrm = normalize_safe(p - head_c, {0.0f, 1.0f, 0.0f});
                const float face_u = clamp_val(0.50f + theta / (2.0f * kFaceSpanRad), 0.02f, 0.98f);
                m.vertices.push_back({p, nrm, skin, {-1.0f - face_u, face_v}});
            }
        }
        const uint32_t stride = static_cast<uint32_t>(kLon + 1);
        for (int i = 0; i < kLat; ++i) {
            for (int j = 0; j < kLon; ++j) {
                const uint32_t a = base_v + static_cast<uint32_t>(i) * stride + static_cast<uint32_t>(j);
                const uint32_t b = a + 1u;
                const uint32_t c = a + stride;
                const uint32_t d = c + 1u;
                m.indices.push_back(a); m.indices.push_back(c); m.indices.push_back(d);
                m.indices.push_back(a); m.indices.push_back(d); m.indices.push_back(b);
            }
        }
    }

    // 7. Ears, Sculpted 3D Handlebar Mustache, Slick Glossy Oily Combed-Back Hair (Receding M-Hairline!) & Bunny Ears!
    {
        const std::size_t se = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            m.add_ellipsoid({head_c.x + sx * 0.114f, head_c.y - 0.008f, head_c.z - 0.004f},
                            {0.018f, 0.028f, 0.016f}, 6, 8, skin);
        }
        tag_uv(se, {0.0f, 0.18f});

        // Sculpted 3D Handlebar Mustache right over upper lip (unmistakable at front AND 3/4 angles!)
        const std::size_t sm = m.vertices.size();
        for (float sx : {-1.0f, 1.0f}) {
            m.add_tapered_limb(
                {sx * 0.004f, head_c.y - 0.044f, head_c.z + 0.112f},
                {sx * 0.048f, head_c.y - 0.050f, head_c.z + 0.102f}, 0.013f, 0.011f, 8, hair_oil, true);
            m.add_tapered_limb(
                {sx * 0.048f, head_c.y - 0.050f, head_c.z + 0.102f},
                {sx * 0.068f, head_c.y - 0.044f, head_c.z + 0.090f}, 0.010f, 0.005f, 8, hair_oil, true);
        }
        tag_uv(sm, {0.0f, 0.30f});

        // Slick Combed-Back Oily Hair with High Pomade Gloss & Subtle Receding M-Hairline!
        const std::size_t sh = m.vertices.size();
        m.add_ellipsoid({0.0f, head_c.y + 0.068f, head_c.z - 0.036f}, {0.104f, 0.072f, 0.108f}, 10, 14, hair_oil);
        m.add_ellipsoid({0.0f, head_c.y + 0.088f, head_c.z + 0.016f}, {0.058f, 0.034f, 0.062f}, 8, 12, hair_oil, -0.18f, 0.0f, 0.0f); // Center pompadour widow's peak!
        m.add_ellipsoid({0.0f, head_c.y + 0.006f, head_c.z - 0.068f}, {0.116f, 0.088f, 0.072f}, 8, 12, hair_oil);
        // Slicked sideburns & temple sweeps
        for (float sx : {-1.0f, 1.0f}) {
            m.add_ellipsoid({sx * 0.106f, head_c.y + 0.022f, head_c.z - 0.018f}, {0.026f, 0.062f, 0.068f}, 6, 10, hair_oil);
            m.add_box({sx * 0.108f, head_c.y - 0.032f, head_c.z + 0.016f}, {0.012f, 0.028f, 0.018f}, hair_oil); // Sideburns
        }
        tag_uv(sh, {0.0f, 0.88f}); // High pomade oil gloss!

        // Glossy Black Bunny-Ear Headband + Tall Perky Bunny Ears!
        const std::size_t sb = m.vertices.size();
        for (int hi = 0; hi < 10; ++hi) {
            const float a0 = -1.25f + (2.50f * static_cast<float>(hi)) / 10.0f;
            const float a1 = -1.25f + (2.50f * static_cast<float>(hi + 1)) / 10.0f;
            m.add_tapered_limb(
                {std::sin(a0) * 0.124f, head_c.y + 0.032f + std::cos(a0) * 0.108f, head_c.z + 0.008f},
                {std::sin(a1) * 0.124f, head_c.y + 0.032f + std::cos(a1) * 0.108f, head_c.z + 0.008f},
                0.012f, 0.012f, 8, suit_blk, true);
        }
        tag_uv(sb, {0.0f, 0.90f});

        bunny_head::add_bunny_ear_blade(m,
            {-0.062f, head_c.y + 0.118f, head_c.z + 0.006f},
            {-0.080f, head_c.y + 0.232f, head_c.z + 0.002f},
            {-0.100f, head_c.y + 0.348f, head_c.z - 0.006f},
            {-0.112f, head_c.y + 0.448f, head_c.z - 0.010f},
            {0.18f, 0.0f, 0.98f}, 0.038f, 0.018f, suit_blk, ear_pink);
        bunny_head::add_bunny_ear_blade(m,
            { 0.062f, head_c.y + 0.118f, head_c.z + 0.006f},
            { 0.080f, head_c.y + 0.232f, head_c.z + 0.002f},
            { 0.100f, head_c.y + 0.348f, head_c.z - 0.006f},
            { 0.112f, head_c.y + 0.448f, head_c.z - 0.010f},
            {-0.18f, 0.0f, 0.98f}, 0.038f, 0.018f, suit_blk, ear_pink);
    }

    (void)suit_hi;
    return m;
}

// =============================================================================
// 90s School Rotating Overhead Ceiling Fan & Interactive Campus NPC Meshes (v0.1.13!)
// =============================================================================
[[nodiscard]] inline MeshData build_school_ceiling_fan_mesh() {
    MeshData m;
    const Vec4 metal{0.82f, 0.88f, 0.84f, 1.0f};
    const Vec4 hub{0.72f, 0.80f, 0.76f, 1.0f};
    const Vec4 blade{0.92f, 0.95f, 0.92f, 1.0f};
    // Downrod & motor housing (origin at ceiling mount y=0, hangs down to y=-0.38m)
    m.add_cylinder_y({0.0f, -0.34f, 0.0f}, 0.022f, 0.022f, 0.34f, 10, metal);
    m.add_cylinder_y({0.0f, -0.40f, 0.0f}, 0.12f, 0.12f, 0.075f, 14, hub);
    // 3 classic retro wide metal fan blades at 120-deg intervals
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * (kTwoPi / 3.0f);
        const float ca = std::cos(a), sa = std::sin(a);
        const Vec3 p0{ca * 0.11f, -0.365f, sa * 0.11f};
        const Vec3 p1{ca * 0.66f, -0.365f, sa * 0.66f};
        m.add_tapered_limb(p0, p1, 0.048f, 0.072f, 6, blade, true);
    }
    return m;
}

// 90s School Interactive NPC Builder (Tuck Shop Auntie / Grumpy Uncle / Peeking Dean / Napping Classmate)
[[nodiscard]] inline MeshData build_school_npc_mesh(SchoolNpcRole role, SchoolKeeperVariant keeper_variant) {
    MeshData m;
    const Vec4 skin{0.94f, 0.80f, 0.70f, 1.0f};
    const Vec4 dark_hair{0.14f, 0.12f, 0.13f, 1.0f};
    const Vec4 white{0.96f, 0.97f, 0.96f, 1.0f};

    if (role == SchoolNpcRole::TuckShopKeeper) {
        const bool is_uncle = (keeper_variant == SchoolKeeperVariant::GrumpyUncle);
        const Vec4 shirt = is_uncle ? Vec4{0.92f, 0.92f, 0.88f, 1.0f} : Vec4{0.90f, 0.42f, 0.46f, 1.0f};
        const Vec4 apron = is_uncle ? Vec4{0.26f, 0.40f, 0.56f, 1.0f} : Vec4{0.96f, 0.82f, 0.34f, 1.0f};
        const Vec4 pants{0.24f, 0.28f, 0.34f, 1.0f};

        // Legs & torso (stands proudly behind Tuck Shop counter!)
        m.add_box({-0.08f, 0.40f, 0.0f}, {0.062f, 0.40f, 0.068f}, pants);
        m.add_box({ 0.08f, 0.40f, 0.0f}, {0.062f, 0.40f, 0.068f}, pants);
        m.add_box({ 0.00f, 1.04f, 0.0f}, {0.185f, 0.28f, 0.115f}, shirt);
        m.add_box({ 0.00f, 0.96f, 0.118f}, {0.145f, 0.24f, 0.015f}, apron); // Retro apron / vest front
        // Arms (right hand holding up a bright orange soda / popsicle!)
        m.add_box({-0.23f, 1.04f, 0.04f}, {0.045f, 0.18f, 0.048f}, skin);
        m.add_box({ 0.23f, 1.06f, 0.09f}, {0.045f, 0.14f, 0.068f}, skin);
        m.add_box({ 0.23f, 1.16f, 0.18f}, {0.036f, 0.065f, 0.020f}, is_uncle ? Vec4{0.98f, 0.56f, 0.14f, 1.0f} : Vec4{0.34f, 0.86f, 0.96f, 1.0f});
        // Head & expressive face
        m.add_ellipsoid({0.0f, 1.46f, 0.0f}, {0.112f, 0.125f, 0.108f}, 10, 14, skin);
        m.add_box({-0.042f, 1.475f, 0.106f}, {0.016f, 0.014f, 0.008f}, dark_hair);
        m.add_box({ 0.042f, 1.475f, 0.106f}, {0.016f, 0.014f, 0.008f}, dark_hair);
        if (is_uncle) {
            // Glasses, stern brows & short salt-and-pepper hair + mustache!
            m.add_box({-0.042f, 1.475f, 0.112f}, {0.030f, 0.022f, 0.006f}, {0.16f, 0.16f, 0.18f, 1.0f});
            m.add_box({ 0.042f, 1.475f, 0.112f}, {0.030f, 0.022f, 0.006f}, {0.16f, 0.16f, 0.18f, 1.0f});
            m.add_box({ 0.000f, 1.425f, 0.110f}, {0.042f, 0.012f, 0.008f}, dark_hair); // Mustache
            m.add_ellipsoid({0.0f, 1.545f, -0.012f}, {0.116f, 0.068f, 0.110f}, 8, 12, {0.26f, 0.25f, 0.26f, 1.0f});
        } else {
            // Warm Auntie rosy cheeks, cheerful smile & neat hair bun!
            m.add_box({-0.068f, 1.445f, 0.098f}, {0.020f, 0.012f, 0.006f}, {0.96f, 0.62f, 0.64f, 1.0f});
            m.add_box({ 0.068f, 1.445f, 0.098f}, {0.020f, 0.012f, 0.006f}, {0.96f, 0.62f, 0.64f, 1.0f});
            m.add_box({ 0.000f, 1.418f, 0.106f}, {0.028f, 0.009f, 0.006f}, {0.84f, 0.30f, 0.36f, 1.0f});
            m.add_ellipsoid({0.0f, 1.535f, -0.014f}, {0.122f, 0.076f, 0.114f}, 8, 12, dark_hair);
            m.add_ellipsoid({0.0f, 1.560f, -0.126f}, {0.048f, 0.046f, 0.046f}, 8, 10, dark_hair); // Classic auntie hair bun
            m.add_ellipsoid({0.0f, 1.560f, -0.102f}, {0.052f, 0.016f, 0.016f}, 6, 8, {0.90f, 0.22f, 0.24f, 1.0f});
        }
        return m;
    }

    if (role == SchoolNpcRole::PeekingDean) {
        // Iconic Chinese High-School Homeroom Teacher / Dean (教导主任): tucked white dress shirt,
        // dark trousers, rimmed glasses, parted hair & wooden ruler/clipboard!
        const Vec4 slacks{0.18f, 0.20f, 0.26f, 1.0f};
        const Vec4 shoes{0.12f, 0.11f, 0.12f, 1.0f};
        const Vec4 belt{0.26f, 0.18f, 0.12f, 1.0f};
        m.add_box({-0.08f, 0.05f, 0.03f}, {0.052f, 0.05f, 0.11f}, shoes);
        m.add_box({ 0.08f, 0.05f, 0.03f}, {0.052f, 0.05f, 0.11f}, shoes);
        m.add_box({-0.08f, 0.48f, 0.00f}, {0.062f, 0.40f, 0.068f}, slacks);
        m.add_box({ 0.08f, 0.48f, 0.00f}, {0.062f, 0.40f, 0.068f}, slacks);
        m.add_box({ 0.00f, 0.88f, 0.00f}, {0.168f, 0.035f, 0.106f}, belt);
        m.add_box({ 0.00f, 1.15f, 0.00f}, {0.180f, 0.26f, 0.108f}, {0.92f, 0.94f, 0.96f, 1.0f}); // Crisp tucked shirt
        m.add_box({ 0.00f, 1.18f, 0.110f}, {0.022f, 0.16f, 0.010f}, {0.58f, 0.16f, 0.18f, 1.0f}); // Serious tie
        // Hands clasped behind back OR holding clipboard
        m.add_box({-0.22f, 1.12f, -0.02f}, {0.042f, 0.20f, 0.046f}, {0.92f, 0.94f, 0.96f, 1.0f});
        m.add_box({ 0.22f, 1.12f,  0.06f}, {0.042f, 0.18f, 0.048f}, {0.92f, 0.94f, 0.96f, 1.0f});
        m.add_box({ 0.20f, 1.08f,  0.18f}, {0.095f, 0.125f, 0.012f}, {0.52f, 0.34f, 0.18f, 1.0f}); // Discipline clipboard
        m.add_box({ 0.20f, 1.08f,  0.194f}, {0.080f, 0.105f, 0.005f}, white);
        // Stern Dean head with glasses & intense furrowed brows peering right through the open window!
        m.add_ellipsoid({0.0f, 1.56f, 0.01f}, {0.108f, 0.122f, 0.104f}, 10, 14, skin);
        m.add_box({-0.042f, 1.575f, 0.110f}, {0.028f, 0.018f, 0.008f}, {0.14f, 0.16f, 0.20f, 1.0f});
        m.add_box({ 0.042f, 1.575f, 0.110f}, {0.028f, 0.018f, 0.008f}, {0.14f, 0.16f, 0.20f, 1.0f});
        m.add_box({-0.042f, 1.575f, 0.116f}, {0.020f, 0.012f, 0.004f}, {0.74f, 0.88f, 0.96f, 1.0f}); // Glinting glasses!
        m.add_box({ 0.042f, 1.575f, 0.116f}, {0.020f, 0.012f, 0.004f}, {0.74f, 0.88f, 0.96f, 1.0f});
        m.add_box({ 0.000f, 1.575f, 0.114f}, {0.016f, 0.005f, 0.005f}, {0.14f, 0.16f, 0.20f, 1.0f});
        m.add_box({-0.042f, 1.602f, 0.110f}, {0.028f, 0.007f, 0.006f}, dark_hair);
        m.add_box({ 0.042f, 1.602f, 0.110f}, {0.028f, 0.007f, 0.006f}, dark_hair);
        m.add_box({ 0.000f, 1.512f, 0.108f}, {0.028f, 0.006f, 0.005f}, {0.58f, 0.28f, 0.26f, 1.0f});
        m.add_ellipsoid({0.0f, 1.645f, -0.006f}, {0.112f, 0.062f, 0.108f}, 8, 12, dark_hair);
        return m;
    }

    // Napping / Tissue-Borrowing Classmate seated in iconic 90s Blue-and-White Tracksuit Uniform!
    const Vec4 track_blue{0.16f, 0.42f, 0.78f, 1.0f};
    const Vec4 track_navy{0.14f, 0.24f, 0.46f, 1.0f};
    // Seated legs & hips on student chair (chair seat y = 0.46)
    m.add_box({-0.07f, 0.24f, 0.12f}, {0.052f, 0.24f, 0.052f}, track_navy);
    m.add_box({ 0.07f, 0.24f, 0.12f}, {0.052f, 0.24f, 0.052f}, track_navy);
    m.add_box({ 0.00f, 0.50f, 0.02f}, {0.145f, 0.085f, 0.140f}, track_navy);
    // Slightly slumped torso in classic white-and-blue 90s Chinese school tracksuit jacket
    m.add_box({ 0.00f, 0.78f, 0.04f}, {0.155f, 0.22f, 0.100f}, white);
    m.add_box({-0.13f, 0.78f, 0.04f}, {0.042f, 0.20f, 0.104f}, track_blue);
    m.add_box({ 0.13f, 0.78f, 0.04f}, {0.042f, 0.20f, 0.104f}, track_blue);
    m.add_box({ 0.00f, 0.90f, 0.05f}, {0.160f, 0.045f, 0.104f}, track_blue);
    // Arms folded forward resting on desk!
    m.add_box({-0.15f, 0.84f, 0.18f}, {0.042f, 0.042f, 0.14f}, track_blue);
    m.add_box({ 0.15f, 0.84f, 0.18f}, {0.042f, 0.042f, 0.14f}, track_blue);
    // Sleepy student head with tousled hair & half-closed sleepy eyes
    m.add_ellipsoid({0.0f, 1.08f, 0.12f}, {0.098f, 0.108f, 0.098f}, 8, 12, skin);
    m.add_ellipsoid({0.0f, 1.14f, 0.10f}, {0.106f, 0.070f, 0.104f}, 8, 12, dark_hair);
    m.add_box({-0.036f, 1.085f, 0.214f}, {0.018f, 0.006f, 0.006f}, dark_hair);
    m.add_box({ 0.036f, 1.085f, 0.214f}, {0.018f, 0.006f, 0.006f}, dark_hair);
    // Spare pocket tissue pack resting beside classmate's arm!
    m.add_box({0.20f, 0.815f, 0.24f}, {0.052f, 0.022f, 0.038f}, white);
    m.add_box({0.20f, 0.838f, 0.24f}, {0.036f, 0.005f, 0.016f}, {0.26f, 0.72f, 0.96f, 1.0f});
    return m;
}

// =============================================================================
// Sculpted Stylized Silver-Haired Anime Bunny Girl Server (v0.1.12 Part 2!)
//   - 34% AnimeStraightDrop / 34% AnimeHighScoop (physical +2.8 mm shell + 3D crimson piping)
//   - 90% Procedural 256x256 Anime Face Texture / 10% Legacy Classic 3D Face
//   - 50/50 Smooth Bezier Bunny Ears (Upright vs Drooped, ZERO bulky hinge ball)
//   - Curved Flat Bezier Hair Ribbons & 11-Strand Flowing High Ponytail
// =============================================================================
[[nodiscard]] inline MeshData build_anime_bunny_girl_npc_mesh(
    bool holding_tray_drink,
    BunnyEarPose ear_pose,
    BunnyServerVariant variant = BunnyServerVariant::AnimeStraightDrop,
    BunnyFaceStyle face_style = BunnyFaceStyle::ProceduralAnime)
{
    bunny_head::BunnyCharacterRecipe recipe{};
    recipe.body.cut = (variant == BunnyServerVariant::AnimeHighScoop)
        ? bunny_sdf::BunnyOutfitCut::HighScoop
        : bunny_sdf::BunnyOutfitCut::StraightDrop;
    recipe.body.holding_tray_drink = holding_tray_drink;
    recipe.head.face_style = face_style;
    recipe.head.ear_pose = ear_pose;
    return bunny_head::assemble_stylized_bunny_character(recipe);
}

// =============================================================================
// Nostalgic v0.1.10 Pure-Ellipsoid Anime Bunny Girl Easter Egg (2% Rare Roll!)
// Preserved faithfully from v0.1.10 (`0dedcb8`) for retro comedy charm!
// =============================================================================
[[nodiscard]] inline MeshData build_retro_v0110_bunny_girl_npc_mesh(
    bool holding_tray_drink,
    BunnyEarPose ear_pose)
{
    MeshData m;
    const Vec4 skin{0.98f, 0.87f, 0.80f, 1.0f};
    const Vec4 skin_warm{0.95f, 0.80f, 0.74f, 1.0f};
    const Vec4 blush{0.98f, 0.64f, 0.70f, 1.0f};
    const Vec4 suit_blk{0.07f, 0.07f, 0.10f, 1.0f};
    const Vec4 suit_hi{0.13f, 0.13f, 0.18f, 1.0f};
    const Vec4 crimson{0.88f, 0.12f, 0.22f, 1.0f};
    const Vec4 crimson_deep{0.72f, 0.08f, 0.16f, 1.0f};
    const Vec4 white{0.98f, 0.98f, 1.00f, 1.0f};
    const Vec4 silver_hair{0.90f, 0.92f, 0.97f, 1.0f};
    const Vec4 silver_shade{0.80f, 0.83f, 0.91f, 1.0f};
    const Vec4 tights{0.27f, 0.22f, 0.28f, 1.0f};
    const Vec4 garter{0.11f, 0.10f, 0.15f, 1.0f};
    const Vec4 eye_violet{0.32f, 0.38f, 0.90f, 1.0f};
    const Vec4 eye_deep{0.13f, 0.15f, 0.42f, 1.0f};
    const Vec4 lash_blk{0.06f, 0.06f, 0.09f, 1.0f};
    const Vec4 mouth_pink{0.92f, 0.36f, 0.46f, 1.0f};
    const Vec4 tray_metal{0.86f, 0.89f, 0.94f, 1.0f};
    const Vec4 tray_rim{0.72f, 0.76f, 0.84f, 1.0f};
    const Vec4 sky_martini{0.32f, 0.84f, 1.00f, 1.0f};
    const Vec4 lemon_yel{1.00f, 0.88f, 0.20f, 1.0f};

    for (float sx : {-1.0f, 1.0f}) {
        const float fx = sx * 0.076f;
        m.add_ellipsoid({fx, 0.032f, 0.056f}, {0.033f, 0.025f, 0.068f}, 8, 12, suit_blk, 0.18f, sx * 0.06f, 0.0f);
        m.add_ellipsoid({fx, 0.088f, -0.028f}, {0.031f, 0.034f, 0.034f}, 8, 10, suit_blk);
        m.add_tapered_limb({fx, 0.082f, -0.020f}, {fx, 0.024f, 0.050f}, 0.024f, 0.028f, 10, suit_blk, true);
        m.add_tapered_limb({fx, 0.002f, -0.044f}, {fx, 0.088f, -0.030f}, 0.008f, 0.015f, 8, suit_blk, true);
        m.add_ellipsoid({fx, 0.010f, 0.052f}, {0.029f, 0.008f, 0.058f}, 6, 10, crimson);
        m.add_tapered_limb({fx, 0.064f, -0.024f}, {fx, 0.012f, 0.036f}, 0.019f, 0.022f, 8, crimson, true);
        m.add_ellipsoid({fx, 0.072f, 0.010f}, {0.025f, 0.026f, 0.036f}, 6, 10, tights);
    }

    for (float sx : {-1.0f, 1.0f}) {
        const float ax = sx * 0.076f, cx = sx * 0.080f, kx = sx * 0.074f, tx = sx * 0.078f, hx = sx * 0.068f;
        m.add_tapered_limb({ax, 0.085f, -0.015f}, {cx, 0.320f, -0.024f}, 0.030f, 0.048f, 12, tights, false);
        m.add_ellipsoid({cx, 0.315f, -0.026f}, {0.048f, 0.068f, 0.050f}, 8, 10, tights);
        m.add_tapered_limb({cx, 0.320f, -0.024f}, {kx, 0.475f,  0.004f}, 0.047f, 0.041f, 12, tights, false);
        m.add_ellipsoid({kx, 0.478f,  0.004f}, {0.042f, 0.042f, 0.042f}, 8, 10, tights);
        m.add_tapered_limb({kx, 0.478f,  0.004f}, {tx, 0.680f,  0.000f}, 0.041f, 0.064f, 12, tights, false);
        m.add_tapered_limb({tx, 0.680f,  0.000f}, {hx, 0.835f, -0.005f}, 0.064f, 0.074f, 12, tights, true);
    }
    m.add_tapered_limb({-0.078f, 0.668f, 0.000f}, {-0.078f, 0.692f, 0.000f}, 0.067f, 0.068f, 14, garter, false);
    m.add_ellipsoid({-0.078f, 0.680f, 0.067f}, {0.018f, 0.012f, 0.010f}, 6, 8, crimson);

    m.add_elliptic_frustum({0.0f, 0.775f, -0.008f}, {0.098f, 0.074f}, {0.0f, 0.865f, -0.006f}, {0.144f, 0.095f}, 16, suit_blk, true, false);
    m.add_elliptic_frustum({0.0f, 0.865f, -0.006f}, {0.144f, 0.095f}, {0.0f, 0.955f, -0.004f}, {0.118f, 0.080f}, 16, suit_blk, false, false);
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.062f, 0.855f, -0.048f}, {0.078f, 0.088f, 0.076f}, 8, 12, suit_blk, 0.08f, 0.0f, sx * -0.06f);
        m.add_tapered_limb({sx * 0.048f, 0.778f, 0.066f}, {sx * 0.136f, 0.885f, 0.022f}, 0.011f, 0.011f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.136f, 0.885f, 0.022f}, {sx * 0.088f, 0.790f, -0.076f}, 0.011f, 0.011f, 8, crimson, true);
    }

    m.add_elliptic_frustum({0.0f, 0.955f, -0.004f}, {0.118f, 0.080f}, {0.0f, 1.030f, -0.002f}, {0.088f, 0.064f}, 16, suit_blk, false, false);
    m.add_elliptic_frustum({0.0f, 1.030f, -0.002f}, {0.088f, 0.064f}, {0.0f, 1.120f,  0.000f}, {0.104f, 0.074f}, 16, suit_blk, false, false);
    m.add_tapered_limb({-0.046f, 0.945f, 0.068f}, {-0.036f, 1.155f, 0.070f}, 0.005f, 0.005f, 6, suit_hi, true);
    m.add_tapered_limb({ 0.046f, 0.945f, 0.068f}, { 0.036f, 1.155f, 0.070f}, 0.005f, 0.005f, 6, suit_hi, true);
    m.add_elliptic_frustum({0.0f, 1.120f, 0.000f}, {0.104f, 0.074f}, {0.0f, 1.185f, 0.002f}, {0.118f, 0.080f}, 16, suit_blk, false, true);

    m.add_elliptic_frustum({0.0f, 1.180f, 0.000f}, {0.114f, 0.074f}, {0.0f, 1.295f, -0.002f}, {0.124f, 0.070f}, 16, skin, false, false);
    m.add_elliptic_frustum({0.0f, 1.295f, -0.002f}, {0.124f, 0.070f}, {0.0f, 1.365f,  0.000f}, {0.076f, 0.052f}, 16, skin, false, true);
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.044f, 1.272f, -0.048f}, {0.044f, 0.052f, 0.020f}, 6, 10, skin);
    }
    m.add_ellipsoid({0.0f, 1.192f, 0.032f}, {0.116f, 0.066f, 0.058f}, 8, 14, suit_blk);
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.054f, 1.238f, 0.046f}, {0.050f, 0.036f, 0.046f}, 8, 12, skin, 0.10f, sx * 0.14f, 0.0f);
        m.add_ellipsoid({sx * 0.058f, 1.208f, 0.068f}, {0.065f, 0.060f, 0.070f}, 10, 14, suit_blk, 0.14f, sx * 0.18f, 0.0f);
        m.add_tapered_limb({0.0f, 1.204f, 0.114f}, {sx * 0.034f, 1.248f, 0.118f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.034f, 1.248f, 0.118f}, {sx * 0.078f, 1.252f, 0.100f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.078f, 1.252f, 0.100f}, {sx * 0.118f, 1.218f, 0.044f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.118f, 1.218f, 0.044f}, {sx * 0.114f, 1.182f, -0.024f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.114f, 1.182f, -0.024f}, {0.0f, 1.175f, -0.076f}, 0.010f, 0.010f, 8, crimson, true);
    }

    m.add_ellipsoid({ 0.000f, 0.875f, -0.138f}, {0.060f, 0.058f, 0.056f}, 8, 10, white);
    m.add_ellipsoid({-0.036f, 0.892f, -0.132f}, {0.034f, 0.034f, 0.034f}, 6, 8, white);
    m.add_ellipsoid({ 0.036f, 0.892f, -0.132f}, {0.034f, 0.034f, 0.034f}, 6, 8, white);
    m.add_ellipsoid({ 0.000f, 0.916f, -0.136f}, {0.036f, 0.034f, 0.034f}, 6, 8, white);
    m.add_ellipsoid({-0.030f, 0.850f, -0.136f}, {0.034f, 0.032f, 0.034f}, 6, 8, white);
    m.add_ellipsoid({ 0.030f, 0.850f, -0.136f}, {0.034f, 0.032f, 0.034f}, 6, 8, white);

    m.add_tapered_limb({0.0f, 1.350f, 0.000f}, {0.0f, 1.455f, 0.002f}, 0.040f, 0.036f, 12, skin, true);
    m.add_tapered_limb({0.0f, 1.384f, 0.001f}, {0.0f, 1.408f, 0.001f}, 0.044f, 0.043f, 12, suit_blk, true);
    m.add_ellipsoid({-0.028f, 1.394f, 0.046f}, {0.026f, 0.015f, 0.010f}, 6, 8, suit_blk, 0.0f, 0.0f, 0.16f);
    m.add_ellipsoid({ 0.028f, 1.394f, 0.046f}, {0.026f, 0.015f, 0.010f}, 6, 8, suit_blk, 0.0f, 0.0f, -0.16f);
    m.add_ellipsoid({ 0.000f, 1.394f, 0.050f}, {0.011f, 0.012f, 0.011f}, 6, 8, suit_hi);

    const Vec3 l_sh{-0.142f, 1.318f, -0.004f}, l_el{-0.212f, 1.125f, -0.018f}, l_wr{-0.160f, 0.960f,  0.032f};
    m.add_ellipsoid(l_sh, {0.040f, 0.038f, 0.038f}, 8, 10, skin);
    m.add_tapered_limb(l_sh, l_el, 0.033f, 0.028f, 10, skin, true);
    m.add_ellipsoid(l_el, {0.028f, 0.028f, 0.028f}, 6, 8, skin);
    m.add_tapered_limb(l_el, l_wr, 0.027f, 0.022f, 10, skin, true);
    m.add_ellipsoid({-0.146f, 0.935f, 0.046f}, {0.024f, 0.030f, 0.020f}, 6, 8, skin);
    m.add_tapered_limb(lerp_v3(l_sh, l_el, 0.42f), lerp_v3(l_sh, l_el, 0.50f), 0.034f, 0.033f, 10, crimson, false);
    const Vec3 l_cuff0 = lerp_v3(l_el, l_wr, 0.72f), l_cuff1 = lerp_v3(l_el, l_wr, 0.98f);
    m.add_tapered_limb(l_cuff0, l_cuff1, 0.033f, 0.036f, 10, white, true);
    m.add_ellipsoid(lerp_v3(l_cuff0, l_cuff1, 0.5f) + Vec3{-0.035f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 5, 6, suit_blk);

    const Vec3 r_sh{0.142f, 1.318f, -0.004f}, r_el{0.214f, 1.150f,  0.045f}, r_wr{0.244f, 1.248f,  0.205f};
    m.add_ellipsoid(r_sh, {0.040f, 0.038f, 0.038f}, 8, 10, skin);
    m.add_tapered_limb(r_sh, r_el, 0.033f, 0.028f, 10, skin, true);
    m.add_ellipsoid(r_el, {0.028f, 0.028f, 0.028f}, 6, 8, skin);
    m.add_tapered_limb(r_el, r_wr, 0.027f, 0.022f, 10, skin, true);
    m.add_ellipsoid({0.248f, 1.272f, 0.232f}, {0.034f, 0.015f, 0.034f}, 6, 8, skin);
    m.add_tapered_limb(lerp_v3(r_sh, r_el, 0.42f), lerp_v3(r_sh, r_el, 0.50f), 0.034f, 0.033f, 10, crimson, false);
    const Vec3 r_cuff0 = lerp_v3(r_el, r_wr, 0.68f), r_cuff1 = lerp_v3(r_el, r_wr, 0.94f);
    m.add_tapered_limb(r_cuff0, r_cuff1, 0.033f, 0.036f, 10, white, true);
    m.add_ellipsoid(lerp_v3(r_cuff0, r_cuff1, 0.5f) + Vec3{0.035f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 5, 6, suit_blk);

    const Vec3 tray_c{0.252f, 1.284f, 0.240f};
    m.add_cylinder_y(tray_c, 0.172f, 0.184f, 0.018f, 18, tray_metal, true);
    m.add_cylinder_y({tray_c.x, tray_c.y + 0.016f, tray_c.z}, 0.184f, 0.186f, 0.007f, 18, tray_rim, false);
    if (holding_tray_drink) {
        const Vec3 m_pos{tray_c.x - 0.058f, tray_c.y + 0.019f, tray_c.z + 0.022f};
        m.add_cylinder_y(m_pos, 0.044f, 0.010f, 0.010f, 10, white, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.010f, m_pos.z}, 0.008f, 0.008f, 0.088f, 8, white, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.098f, m_pos.z}, 0.012f, 0.072f, 0.076f, 12, sky_martini, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.168f, m_pos.z}, 0.070f, 0.074f, 0.006f, 12, white, false);
        m.add_tapered_limb({m_pos.x - 0.018f, m_pos.y + 0.145f, m_pos.z}, {m_pos.x + 0.042f, m_pos.y + 0.210f, m_pos.z}, 0.003f, 0.003f, 6, white, true);
        m.add_ellipsoid({m_pos.x + 0.012f, m_pos.y + 0.178f, m_pos.z}, {0.011f, 0.011f, 0.011f}, 5, 6, {0.42f, 0.80f, 0.28f, 1.0f});

        const Vec3 c_pos{tray_c.x + 0.056f, tray_c.y + 0.019f, tray_c.z - 0.022f};
        m.add_cylinder_y(c_pos, 0.036f, 0.044f, 0.162f, 12, crimson, true);
        m.add_cylinder_y({c_pos.x, c_pos.y + 0.156f, c_pos.z}, 0.044f, 0.046f, 0.016f, 12, white, false);
        m.add_ellipsoid({c_pos.x - 0.012f, c_pos.y + 0.162f, c_pos.z + 0.008f}, {0.014f, 0.012f, 0.014f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
        m.add_ellipsoid({c_pos.x + 0.014f, c_pos.y + 0.164f, c_pos.z - 0.008f}, {0.013f, 0.011f, 0.013f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
        m.add_tapered_limb({c_pos.x - 0.008f, c_pos.y + 0.150f, c_pos.z}, {c_pos.x - 0.034f, c_pos.y + 0.232f, c_pos.z + 0.010f}, 0.004f, 0.004f, 6, white, true);
        m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.014f}, {0.028f, 0.028f, 0.008f}, 6, 10, lemon_yel, 0.0f, 0.35f, -0.35f);
        m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.017f}, {0.020f, 0.020f, 0.006f}, 5, 8, white, 0.0f, 0.35f, -0.35f);
    }

    m.add_ellipsoid({0.0f, 1.544f, 0.004f}, {0.100f, 0.116f, 0.098f}, 10, 14, skin);
    for (float sx : {-1.0f, 1.0f}) {
        const float ex = sx * 0.040f;
        m.add_ellipsoid({ex, 1.538f, 0.092f}, {0.023f, 0.021f, 0.010f}, 5, 8, white, 0.0f, sx * 0.26f, 0.0f);
        m.add_ellipsoid({ex, 1.537f, 0.098f}, {0.017f, 0.019f, 0.008f}, 5, 8, eye_violet, 0.0f, sx * 0.26f, 0.0f);
        m.add_ellipsoid({ex, 1.543f, 0.101f}, {0.013f, 0.010f, 0.006f}, 4, 6, eye_deep, 0.0f, sx * 0.26f, 0.0f);
        m.add_ellipsoid({ex, 1.536f, 0.102f}, {0.007f, 0.009f, 0.005f}, 4, 6, lash_blk, 0.0f, sx * 0.26f, 0.0f);
        m.add_ellipsoid({ex + 0.006f, 1.546f, 0.106f}, {0.0052f, 0.0052f, 0.003f}, 3, 5, white);
        m.add_ellipsoid({ex - 0.005f, 1.529f, 0.105f}, {0.0028f, 0.0028f, 0.002f}, 3, 5, white);
        m.add_tapered_limb({ex - sx * 0.022f, 1.556f, 0.093f}, {ex + sx * 0.025f, 1.554f, 0.085f}, 0.0045f, 0.0055f, 5, lash_blk, true);
        m.add_tapered_limb({ex - sx * 0.018f, 1.576f, 0.091f}, {ex + sx * 0.020f, 1.572f, 0.085f}, 0.0032f, 0.0028f, 5, silver_shade, true);
        m.add_ellipsoid({sx * 0.060f, 1.508f, 0.082f}, {0.017f, 0.009f, 0.006f}, 4, 6, blush, 0.0f, sx * 0.45f, 0.0f);
    }
    m.add_ellipsoid({0.0f, 1.514f, 0.100f}, {0.0042f, 0.0048f, 0.005f}, 3, 5, skin_warm);
    m.add_ellipsoid({0.0f, 1.484f, 0.090f}, {0.015f, 0.0062f, 0.005f}, 4, 6, mouth_pink);

    m.add_ellipsoid({0.0f, 1.575f, -0.014f}, {0.114f, 0.110f, 0.112f}, 10, 12, silver_hair);
    m.add_ellipsoid({0.0f, 1.535f, -0.042f}, {0.106f, 0.092f, 0.088f}, 8, 10, silver_shade);
    m.add_tapered_limb({ 0.000f, 1.655f, 0.056f}, { 0.006f, 1.552f, 0.101f}, 0.026f, 0.006f, 6, silver_hair, true);
    m.add_tapered_limb({-0.036f, 1.650f, 0.054f}, {-0.024f, 1.558f, 0.099f}, 0.024f, 0.006f, 6, silver_hair, true);
    m.add_tapered_limb({ 0.036f, 1.650f, 0.054f}, { 0.028f, 1.558f, 0.099f}, 0.024f, 0.006f, 6, silver_hair, true);
    m.add_tapered_limb({-0.068f, 1.635f, 0.042f}, {-0.072f, 1.542f, 0.082f}, 0.024f, 0.007f, 6, silver_hair, true);
    m.add_tapered_limb({ 0.068f, 1.635f, 0.042f}, { 0.072f, 1.542f, 0.082f}, 0.024f, 0.007f, 6, silver_hair, true);
    for (float sx : {-1.0f, 1.0f}) {
        m.add_tapered_limb({sx * 0.098f, 1.600f, 0.026f}, {sx * 0.106f, 1.468f, 0.054f}, 0.024f, 0.017f, 6, silver_hair, true);
        m.add_tapered_limb({sx * 0.106f, 1.468f, 0.054f}, {sx * 0.088f, 1.352f, 0.060f}, 0.017f, 0.005f, 6, silver_shade, true);
    }

    m.add_ellipsoid({0.0f, 1.628f, -0.106f}, {0.042f, 0.036f, 0.030f}, 6, 8, crimson);
    m.add_ellipsoid({-0.032f, 1.618f, -0.128f}, {0.022f, 0.012f, 0.010f}, 4, 6, crimson_deep, 0.0f, 0.0f, 0.45f);
    m.add_ellipsoid({ 0.032f, 1.618f, -0.128f}, {0.022f, 0.012f, 0.010f}, 4, 6, crimson_deep, 0.0f, 0.0f, -0.45f);
    const Vec3 pt[7] = {
        { 0.000f, 1.632f, -0.115f}, {-0.022f, 1.608f, -0.188f}, {-0.056f, 1.495f, -0.232f},
        {-0.076f, 1.335f, -0.238f}, {-0.080f, 1.155f, -0.222f}, {-0.066f, 0.975f, -0.200f},
        {-0.044f, 0.815f, -0.184f}
    };
    const float pr[7] = {0.028f, 0.052f, 0.060f, 0.056f, 0.048f, 0.034f, 0.008f};
    for (int i = 0; i < 6; ++i) {
        const Vec4 hcol = (i >= 4) ? silver_shade : silver_hair;
        m.add_tapered_limb(pt[i], pt[i + 1], pr[i], pr[i + 1], 12, hcol, true);
        if (i >= 1 && i <= 4) m.add_ellipsoid(pt[i], {pr[i] * 1.03f, pr[i] * 0.94f, pr[i] * 0.88f}, 6, 10, hcol);
    }
    m.add_tapered_limb({ 0.006f, 1.596f, -0.184f}, { 0.012f, 1.240f, -0.228f}, 0.028f, 0.012f, 8, silver_hair, true);
    m.add_tapered_limb({ 0.012f, 1.240f, -0.228f}, { 0.002f, 0.960f, -0.206f}, 0.012f, 0.004f, 8, silver_shade, true);
    m.add_tapered_limb({-0.048f, 1.555f, -0.204f}, {-0.114f, 1.180f, -0.214f}, 0.026f, 0.011f, 8, silver_hair, true);
    m.add_tapered_limb({-0.114f, 1.180f, -0.214f}, {-0.096f, 0.920f, -0.192f}, 0.011f, 0.004f, 8, silver_shade, true);

    for (int hi = 0; hi < 8; ++hi) {
        const float a0 = -1.25f + (2.50f * static_cast<float>(hi)) / 8.0f;
        const float a1 = -1.25f + (2.50f * static_cast<float>(hi + 1)) / 8.0f;
        m.add_tapered_limb({std::sin(a0) * 0.114f, 1.576f + std::cos(a0) * 0.104f, 0.012f},
                           {std::sin(a1) * 0.114f, 1.576f + std::cos(a1) * 0.104f, 0.012f}, 0.012f, 0.012f, 6, suit_blk, true);
    }
    m.add_ellipsoid({-0.076f, 1.825f, 0.002f}, {0.034f, 0.168f, 0.018f}, 8, 10, suit_blk, -0.05f, 0.06f, 0.16f);
    m.add_ellipsoid({-0.076f, 1.820f, 0.016f}, {0.019f, 0.132f, 0.008f}, 6, 8, white,    -0.05f, 0.06f, 0.16f);
    if (ear_pose == BunnyEarPose::Upright) {
        m.add_ellipsoid({0.076f, 1.825f, 0.002f}, {0.034f, 0.168f, 0.018f}, 8, 10, suit_blk, -0.05f, -0.06f, -0.16f);
        m.add_ellipsoid({0.076f, 1.820f, 0.016f}, {0.019f, 0.132f, 0.008f}, 6, 8, white,    -0.05f, -0.06f, -0.16f);
    } else {
        m.add_ellipsoid({0.066f, 1.745f, 0.006f}, {0.032f, 0.088f, 0.018f}, 6, 8, suit_blk, 0.06f, -0.06f, -0.20f);
        m.add_ellipsoid({0.067f, 1.742f, 0.019f}, {0.018f, 0.068f, 0.008f}, 5, 8, white,    0.06f, -0.06f, -0.20f);
        m.add_ellipsoid({0.084f, 1.820f, 0.016f}, {0.030f, 0.022f, 0.020f}, 5, 8, suit_blk);
        m.add_ellipsoid({0.134f, 1.758f, 0.084f}, {0.032f, 0.106f, 0.017f}, 8, 10, suit_blk, 1.72f, 0.42f, -0.56f);
        m.add_ellipsoid({0.131f, 1.746f, 0.084f}, {0.018f, 0.078f, 0.008f}, 6, 8, white,    1.72f, 0.42f, -0.56f);
    }
    return m;
}

// =============================================================================
// Distinct 3D Silhouettes for All Wild Drinks & Hold-It Extension Pickups
// =============================================================================
[[nodiscard]] inline MeshData build_exterior_pickup_mesh(
    ExteriorPickupMeshKind kind,
    Vec4 primary,
    Vec4 accent)
{
    MeshData m;
    switch (kind) {
        case ExteriorPickupMeshKind::GlassBottle:
            // Classic glass soda / beer bottle + frothy cap
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.058f, 0.056f, 0.16f, 12, primary);
            m.add_cylinder_y({0.0f, 0.16f, 0.0f}, 0.056f, 0.024f, 0.07f, 12, primary);
            m.add_cylinder_y({0.0f, 0.23f, 0.0f}, 0.024f, 0.026f, 0.05f, 10, primary);
            m.add_cylinder_y({0.0f, 0.28f, 0.0f}, 0.029f, 0.029f, 0.018f, 10, accent);
            m.add_cylinder_y({0.0f, 0.055f, 0.0f}, 0.060f, 0.060f, 0.062f, 12, accent);
            break;

        case ExteriorPickupMeshKind::PlumBag:
            // Nostalgic 90s Iced Plum Juice plastic pouch + bright white straw!
            m.add_box({0.0f, 0.105f, 0.0f}, {0.078f, 0.102f, 0.036f}, primary);
            m.add_box({0.0f, 0.212f, 0.0f}, {0.082f, 0.012f, 0.014f}, accent);
            m.add_cylinder_y({0.026f, 0.18f, 0.0f}, 0.008f, 0.008f, 0.12f, 8, accent);
            break;

        case ExteriorPickupMeshKind::Thermos:
            // Classic insulated steel thermos (Classroom Mystery / Boss's Goji-Berry Thermos!)
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.056f, 0.056f, 0.22f, 12, primary);
            m.add_cylinder_y({0.0f, 0.22f, 0.0f}, 0.058f, 0.052f, 0.055f, 12, accent);
            m.add_cylinder_y({0.0f, 0.10f, 0.0f}, 0.059f, 0.059f, 0.032f, 12, accent);
            break;

        case ExteriorPickupMeshKind::CocktailGlass:
            // Illuminated Neon Martini Cocktail Glass!
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.062f, 0.016f, 0.016f, 12, accent);
            m.add_cylinder_y({0.0f, 0.016f, 0.0f}, 0.012f, 0.012f, 0.11f, 8, accent);
            m.add_cylinder_y({0.0f, 0.126f, 0.0f}, 0.016f, 0.105f, 0.11f, 12, primary);
            m.add_box({0.045f, 0.255f, 0.0f}, {0.010f, 0.065f, 0.010f}, accent);
            break;

        case ExteriorPickupMeshKind::SodaCan:
            // Tall aluminum energy / sparkling water can
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.048f, 0.048f, 0.185f, 12, primary);
            m.add_cylinder_y({0.0f, 0.185f, 0.0f}, 0.048f, 0.042f, 0.016f, 12, accent);
            m.add_cylinder_y({0.0f, 0.075f, 0.0f}, 0.050f, 0.050f, 0.045f, 12, accent);
            break;

        case ExteriorPickupMeshKind::CoffeeCup:
            // Takeout iced coffee / milk tea cup with dome lid & straw
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.046f, 0.062f, 0.17f, 12, primary);
            m.add_cylinder_y({0.0f, 0.055f, 0.0f}, 0.054f, 0.058f, 0.055f, 12, accent);
            m.add_cylinder_y({0.0f, 0.17f, 0.0f}, 0.066f, 0.060f, 0.024f, 12, accent);
            m.add_cylinder_y({0.0f, 0.19f, 0.0f}, 0.009f, 0.009f, 0.085f, 8, accent);
            break;

        case ExteriorPickupMeshKind::IcePack:
            // Frosty Cold Ice Pack / Folded Cold Wet Towel
            m.add_box({0.0f, 0.042f, 0.0f}, {0.115f, 0.042f, 0.082f}, primary);
            m.add_box({0.0f, 0.088f, 0.0f}, {0.065f, 0.010f, 0.018f}, accent);
            m.add_box({0.0f, 0.088f, 0.0f}, {0.018f, 0.010f, 0.065f}, accent);
            break;

        case ExteriorPickupMeshKind::MintTin:
            // Pocket Mint Tin with bright mint-leaf cross badge
            m.add_box({0.0f, 0.028f, 0.0f}, {0.088f, 0.026f, 0.062f}, primary);
            m.add_box({0.0f, 0.056f, 0.0f}, {0.072f, 0.008f, 0.046f}, accent);
            break;

        case ExteriorPickupMeshKind::PaperBook:
            // Illustrated Desk Comic Book / Math Quiz Sheet / Neon Club Flyer
            m.add_box({0.0f, 0.024f, 0.0f}, {0.135f, 0.020f, 0.105f}, primary);
            m.add_box({0.0f, 0.046f, 0.0f}, {0.092f, 0.006f, 0.068f}, accent);
            break;

        case ExteriorPickupMeshKind::BeltRoll:
            // Rolled Tight Belt with golden clasp!
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.092f, 0.092f, 0.068f, 14, primary);
            m.add_box({0.0f, 0.036f, 0.094f}, {0.036f, 0.038f, 0.014f}, accent);
            break;

        case ExteriorPickupMeshKind::WallPoster:
        default: {
            // Vertical Framed/Taped 90s School Health Poster ("深呼吸海报") facing +X off the balcony corner return wall!
            const Vec4 tape{0.92f, 0.88f, 0.72f, 1.0f};
            const Vec4 frame_dk{0.16f, 0.38f, 0.28f, 1.0f};
            // Cream paper poster sheet (0.30 m wide along Z, 0.40 m tall along Y)
            m.add_box({0.008f, 0.20f, 0.00f}, {0.008f, 0.20f, 0.150f}, accent);
            // Green health poster interior graphic field
            m.add_box({0.015f, 0.20f, 0.00f}, {0.004f, 0.168f, 0.124f}, primary);
            // Crisp white header bar & deep-breath wave / lung emblem bars
            m.add_box({0.019f, 0.315f, 0.00f}, {0.003f, 0.026f, 0.102f}, accent);
            m.add_box({0.019f, 0.220f, 0.00f}, {0.003f, 0.048f, 0.048f}, accent);
            m.add_box({0.022f, 0.220f, 0.00f}, {0.002f, 0.032f, 0.012f}, frame_dk);
            m.add_box({0.022f, 0.220f, 0.00f}, {0.002f, 0.012f, 0.032f}, frame_dk);
            m.add_box({0.019f, 0.115f, 0.00f}, {0.003f, 0.014f, 0.088f}, accent);
            m.add_box({0.019f, 0.080f, 0.00f}, {0.003f, 0.012f, 0.068f}, accent);
            // Four masking-tape strips pinning the corners onto the balcony return wall
            for (float ty : {0.015f, 0.385f}) {
                for (float tz : {-0.138f, 0.138f}) {
                    m.add_box({0.016f, ty, tz}, {0.004f, 0.016f, 0.022f}, tape);
                }
            }
            break;
        }
    }
    return m;
}

// =============================================================================
// Translucent Glass Panes + Subtle Diagonal Specular Sheen for 90s School Windows
// Drawn with `alpha_blend = true` so the schoolyard vista reads clearly through glass!
// =============================================================================
[[nodiscard]] inline MeshData build_school_glass_mesh(SchoolTimeMood mood) {
    MeshData m;
    Vec4 glass_c{0.76f, 0.90f, 0.98f, 0.16f};
    Vec4 glint_c{0.96f, 0.99f, 1.00f, 0.26f};
    if (mood == SchoolTimeMood::RainyRecess) {
        glass_c = {0.66f, 0.78f, 0.88f, 0.22f};
        glint_c = {0.88f, 0.94f, 0.98f, 0.24f};
    } else if (mood == SchoolTimeMood::EveningDusk) {
        glass_c = {0.98f, 0.80f, 0.62f, 0.15f};
        glint_c = {1.00f, 0.92f, 0.76f, 0.24f};
    }

    auto add_pane_z = [&](float x0, float x1, float y0, float y1, float z) {
        m.add_quad({x1, y0, z}, {x0, y0, z}, {x0, y1, z}, {x1, y1, z}, glass_c);
        // Subtle crisp diagonal glass sheen streak near upper corner
        const float w = x1 - x0;
        const float h = y1 - y0;
        const float gx0 = x0 + w * 0.14f;
        const float gx1 = x0 + w * 0.24f;
        const float gy0 = y0 + h * 0.42f;
        const float gy1 = y0 + h * 0.90f;
        m.add_quad({gx1, gy0, z - 0.004f}, {gx0, gy0, z - 0.004f},
                   {gx0 + w * 0.20f, gy1, z - 0.004f}, {gx1 + w * 0.20f, gy1, z - 0.004f}, glint_c);
    };

    // 1. Hallway outer corridor windows (4 double-sash bays along z = 2.82)
    for (int wi = 0; wi < 4; ++wi) {
        const float wx0 = 0.865f + static_cast<float>(wi) * 1.44f;
        const float wx1 = wx0 + 1.35f;
        add_pane_z(wx0, wx1, 1.13f, 2.60f, 2.82f);
    }
    // 2. Classroom outer windows (4 bays along z = 7.60)
    for (int wi = 0; wi < 4; ++wi) {
        const float wx0 = -5.70f + static_cast<float>(wi) * 1.63f;
        const float wx1 = wx0 + 1.54f;
        add_pane_z(wx0, wx1, 1.13f, 2.60f, 7.60f);
    }
    // 3. Interior classroom-to-hallway window (subtle clear sheen at z = 2.80)
    add_pane_z(-1.61f, 0.41f, 1.30f, 2.22f, 2.80f);
    return m;
}

// =============================================================================
// 90s School Hinged Interactive Hallway Locker Door (Origin at Left Hinge X = 0!)
// Swings cleanly 0 deg <-> 95 deg outward without clipping adjacent lockers!
// =============================================================================
[[nodiscard]] inline MeshData build_school_locker_door_mesh(bool alt_tone) {
    MeshData m;
    const Vec4 panel = alt_tone ? Vec4{0.38f, 0.46f, 0.52f, 1.0f} : Vec4{0.48f, 0.58f, 0.64f, 1.0f};
    const Vec4 rim{panel.x * 0.84f, panel.y * 0.86f, panel.z * 0.88f, 1.0f};
    const Vec4 vent{0.16f, 0.20f, 0.24f, 1.0f};
    const Vec4 handle{0.86f, 0.89f, 0.92f, 1.0f};
    const Vec4 plate{0.88f, 0.84f, 0.72f, 1.0f};

    // Main steel locker door leaf (x in [0.00, 0.456], y in [0.04, 1.88])
    m.add_box({0.228f, 0.96f, 0.00f}, {0.228f, 0.92f, 0.014f}, panel);
    // Subtle recessed vertical edge trim
    m.add_box({0.012f, 0.96f, 0.014f}, {0.012f, 0.91f, 0.004f}, rim);
    m.add_box({0.444f, 0.96f, 0.014f}, {0.012f, 0.91f, 0.004f}, rim);
    // Classic 3 upper & 3 lower ventilation louver slots
    for (int vi = 0; vi < 3; ++vi) {
        m.add_box({0.228f, 1.66f - static_cast<float>(vi) * 0.038f, 0.016f}, {0.125f, 0.010f, 0.004f}, vent);
        m.add_box({0.228f, 0.28f - static_cast<float>(vi) * 0.036f, 0.016f}, {0.125f, 0.009f, 0.004f}, vent);
    }
    // Small brass/cream locker number nameplate above louvers
    m.add_box({0.228f, 1.77f, 0.016f}, {0.054f, 0.026f, 0.004f}, plate);
    // Chrome handle latch & padlock hasp on right edge
    m.add_box({0.388f, 1.12f, 0.020f}, {0.022f, 0.068f, 0.008f}, vent);
    m.add_box({0.388f, 1.12f, 0.032f}, {0.012f, 0.056f, 0.010f}, handle);
    return m;
}

// =============================================================================
// 90s School Locker Interior Comedy & Pickup 3D Props (Origin at Locker Center X, Y=0, Z=0.30!)
// =============================================================================
[[nodiscard]] inline MeshData build_school_locker_prop_mesh(SchoolLockerContent content) {
    MeshData m;
    switch (content) {
        case SchoolLockerContent::SpareTissue: {
            // Crisp white pocket tissue pack + protruding sheet on upper shelf (y = 1.38)
            m.add_box({0.0f, 1.405f, 0.02f}, {0.095f, 0.030f, 0.065f}, {0.96f, 0.97f, 0.98f, 1.0f});
            m.add_box({0.0f, 1.436f, 0.02f}, {0.088f, 0.006f, 0.058f}, {0.26f, 0.72f, 0.90f, 1.0f});
            m.add_box({0.0f, 1.465f, 0.02f}, {0.042f, 0.028f, 0.006f}, {0.99f, 0.99f, 0.97f, 1.0f});
            break;
        }
        case SchoolLockerContent::HoldItItem: {
            // Frosty cyan cold-pack & peppermint tin tucked on upper shelf (y = 1.38)
            m.add_box({-0.03f, 1.412f, 0.02f}, {0.085f, 0.036f, 0.064f}, {0.26f, 0.84f, 0.98f, 1.0f});
            m.add_box({-0.03f, 1.450f, 0.02f}, {0.048f, 0.008f, 0.014f}, {0.96f, 0.99f, 1.00f, 1.0f});
            m.add_box({-0.03f, 1.450f, 0.02f}, {0.014f, 0.008f, 0.048f}, {0.96f, 0.99f, 1.00f, 1.0f});
            m.add_cylinder_y({0.095f, 1.374f, 0.04f}, 0.032f, 0.032f, 0.115f, 10, {0.20f, 0.86f, 0.56f, 1.0f});
            break;
        }
        case SchoolLockerContent::ZeroPointExam: {
            // 0-Point Red-Marked Math Exam Sheet propped upright on upper shelf!
            const Vec4 paper{0.97f, 0.96f, 0.91f, 1.0f};
            const Vec4 red{0.92f, 0.14f, 0.16f, 1.0f};
            const Vec4 ink{0.24f, 0.28f, 0.34f, 1.0f};
            m.add_box({0.0f, 1.54f, -0.02f}, {0.130f, 0.165f, 0.008f}, paper);
            // Big bright red "0" score circle in top-right corner!
            m.add_box({ 0.046f, 1.648f, -0.009f}, {0.036f, 0.008f, 0.004f}, red);
            m.add_box({ 0.046f, 1.572f, -0.009f}, {0.036f, 0.008f, 0.004f}, red);
            m.add_box({ 0.014f, 1.610f, -0.009f}, {0.008f, 0.040f, 0.004f}, red);
            m.add_box({ 0.078f, 1.610f, -0.009f}, {0.008f, 0.040f, 0.004f}, red);
            // Red double underline + red X marks + blue question lines
            m.add_box({ 0.046f, 1.552f, -0.009f}, {0.044f, 0.005f, 0.004f}, red);
            m.add_box({-0.042f, 1.620f, -0.009f}, {0.048f, 0.006f, 0.003f}, ink);
            m.add_box({-0.010f, 1.500f, -0.009f}, {0.086f, 0.006f, 0.003f}, ink);
            m.add_box({-0.010f, 1.455f, -0.009f}, {0.080f, 0.006f, 0.003f}, ink);
            m.add_box({ 0.035f, 1.475f, -0.008f}, {0.042f, 0.007f, 0.004f}, red);
            break;
        }
        case SchoolLockerContent::ConfiscatedManga: {
            // Colorful Manga Tankobon Volume + Pink Sealed Love Letter tucked behind!
            m.add_box({-0.035f, 1.412f, 0.02f}, {0.095f, 0.038f, 0.076f}, {0.98f, 0.56f, 0.14f, 1.0f});
            m.add_box({-0.035f, 1.451f, 0.02f}, {0.078f, 0.006f, 0.058f}, {0.99f, 0.92f, 0.24f, 1.0f});
            m.add_box({-0.035f, 1.456f, 0.02f}, {0.056f, 0.005f, 0.018f}, {0.88f, 0.16f, 0.22f, 1.0f});
            // Pink folded love letter with crimson heart sticker!
            m.add_box({ 0.075f, 1.455f, -0.02f}, {0.072f, 0.050f, 0.008f}, {0.99f, 0.78f, 0.86f, 1.0f});
            m.add_box({ 0.075f, 1.455f, -0.011f}, {0.016f, 0.016f, 0.004f}, {0.94f, 0.16f, 0.30f, 1.0f});
            break;
        }
        case SchoolLockerContent::SmellyGymShoe: {
            // Forgotten single white-and-blue 90s canvas gym sneaker on lower deck (y = 0.44) + comedic green stink puffs!
            const Vec4 sole{0.92f, 0.91f, 0.86f, 1.0f};
            const Vec4 canvas{0.95f, 0.96f, 0.98f, 1.0f};
            const Vec4 stripe{0.16f, 0.38f, 0.78f, 1.0f};
            const Vec4 stink{0.58f, 0.86f, 0.28f, 1.0f};
            m.add_box({0.0f, 0.452f, 0.02f}, {0.062f, 0.018f, 0.125f}, sole);
            m.add_box({0.0f, 0.495f, 0.01f}, {0.056f, 0.034f, 0.108f}, canvas);
            m.add_box({0.0f, 0.535f, -0.045f}, {0.050f, 0.036f, 0.052f}, canvas);
            m.add_box({0.0f, 0.500f, 0.01f}, {0.059f, 0.010f, 0.082f}, stripe);
            // 3 little cartoon green stink clouds drifting upward inside the locker!
            m.add_ellipsoid({-0.03f, 0.65f, 0.02f}, {0.026f, 0.034f, 0.024f}, 5, 8, stink);
            m.add_ellipsoid({ 0.04f, 0.74f, 0.04f}, {0.022f, 0.030f, 0.022f}, 5, 8, stink);
            m.add_ellipsoid({ 0.00f, 0.84f, 0.01f}, {0.018f, 0.026f, 0.018f}, 5, 8, stink);
            break;
        }
        case SchoolLockerContent::Empty:
        case SchoolLockerContent::Jammed:
        default:
            break;
    }
    return m;
}

} // namespace gp::app
