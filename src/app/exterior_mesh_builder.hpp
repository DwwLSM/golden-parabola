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

#include "app/mesh_builder.hpp"
#include "core/exterior_venue.hpp"

namespace gp::app {

namespace detail_ext {

inline void add_schoolyard_vista(MeshData& m, float x0, float x1, float z_base) {
    const float xm = 0.5f * (x0 + x1);
    const float hw = 0.5f * (x1 - x0) + 4.0f;
    const float z_far = z_base + 11.5f;
    const Vec4 sky_lo{0.58f, 0.84f, 0.99f, 1.0f};
    const Vec4 sky_hi{0.34f, 0.68f, 0.96f, 1.0f};
    const Vec4 grass{0.34f, 0.72f, 0.32f, 1.0f};
    const Vec4 track{0.82f, 0.36f, 0.24f, 1.0f};
    const Vec4 court{0.30f, 0.56f, 0.44f, 1.0f};
    const Vec4 cloud{0.98f, 0.99f, 1.00f, 1.0f};
    const Vec4 brick{0.84f, 0.48f, 0.34f, 1.0f};
    const Vec4 trunk{0.46f, 0.30f, 0.16f, 1.0f};
    const Vec4 leaf_a{0.22f, 0.64f, 0.28f, 1.0f};
    const Vec4 leaf_b{0.34f, 0.78f, 0.36f, 1.0f};

    // Sunlit 3-sided + overhead sky dome backdrop (inward normals facing the corridor/balcony viewer!)
    // Prevents any dark background void from ever peeking past window mullions or balcony edges!
    const float sx0 = xm - hw - 3.5f;
    const float sx1 = xm + hw + 3.5f;
    const float sz0 = z_base - 0.6f;
    // Far sky backdrop facing -Z toward viewer
    m.add_quad({sx1, -1.6f, z_far}, {sx0, -1.6f, z_far},
               {sx0,  3.2f, z_far}, {sx1,  3.2f, z_far}, sky_lo);
    m.add_quad({sx1,  3.2f, z_far}, {sx0,  3.2f, z_far},
               {sx0,  7.5f, z_far}, {sx1,  7.5f, z_far}, sky_hi);
    // Left & right enclosing sky walls (facing inward) + bright overhead sky ceiling
    m.add_quad({sx0, -1.6f, z_far}, {sx0, -1.6f, sz0}, {sx0, 7.5f, sz0}, {sx0, 7.5f, z_far}, sky_lo);
    m.add_quad({sx1, -1.6f, sz0},   {sx1, -1.6f, z_far}, {sx1, 7.5f, z_far}, {sx1, 7.5f, sz0}, sky_lo);
    m.add_quad({sx0,  7.5f, sz0},   {sx1,  7.5f, sz0}, {sx1, 7.5f, z_far}, {sx0, 7.5f, z_far}, sky_hi);
    // Sunlit schoolyard grass ground facing +Y
    m.add_quad({sx0, -1.6f, z_far}, {sx1, -1.6f, z_far},
               {sx1, -1.6f, sz0},   {sx0, -1.6f, sz0}, grass);

    // Red running track strip & basketball court + hoop visible from hallway windows & balcony!
    m.add_box({xm + 0.5f, -1.56f, z_base + 5.2f}, {hw * 0.72f, 0.03f, 1.35f}, track);
    m.add_box({xm + 2.2f, -1.54f, z_base + 3.0f}, {2.20f, 0.03f, 1.45f}, court);
    m.add_cylinder_y({xm + 4.10f, -1.54f, z_base + 3.0f}, 0.06f, 0.05f, 3.05f, 8, {0.82f, 0.84f, 0.86f, 1.0f});
    m.add_box({xm + 3.85f, 1.32f, z_base + 3.0f}, {0.06f, 0.42f, 0.62f}, {0.98f, 0.98f, 0.96f, 1.0f});
    m.add_box({xm + 3.68f, 1.12f, z_base + 3.0f}, {0.14f, 0.03f, 0.14f}, {0.95f, 0.36f, 0.12f, 1.0f});

    // Warm sun & fluffy clouds
    m.add_box({xm + 4.2f, 4.6f, z_far - 0.3f}, {0.65f, 0.65f, 0.06f}, {1.0f, 0.94f, 0.46f, 1.0f});
    m.add_box({xm - 2.6f, 4.3f, z_far - 0.5f}, {1.35f, 0.34f, 0.20f}, cloud);
    m.add_box({xm - 2.1f, 4.6f, z_far - 0.4f}, {0.80f, 0.30f, 0.20f}, cloud);
    m.add_box({xm + 1.4f, 4.4f, z_far - 0.6f}, {1.20f, 0.30f, 0.20f}, cloud);

    // Distant brick teaching building across the schoolyard
    m.add_box({xm - 1.5f, 0.85f, z_far - 1.4f}, {5.4f, 2.45f, 0.9f}, brick);
    m.add_box({xm - 1.5f, 3.38f, z_far - 1.4f}, {5.5f, 0.12f, 1.0f}, {0.88f, 0.86f, 0.80f, 1.0f});
    for (int w = -4; w <= 4; ++w) {
        m.add_box({xm - 1.5f + static_cast<float>(w) * 1.10f, 1.95f, z_far - 2.32f},
                  {0.34f, 0.42f, 0.04f}, {0.76f, 0.90f, 0.98f, 1.0f});
    }

    // Courtyard trees lining the outer corridor & classroom windows
    for (int i = 0; i < 6; ++i) {
        const float tx = x0 + 0.8f + static_cast<float>(i) * ((x1 - x0) / 5.2f);
        const float tz = z_base + 2.4f + static_cast<float>(i % 2) * 1.4f;
        m.add_cylinder_y({tx, -1.6f, tz}, 0.14f, 0.11f, 2.95f, 8, trunk);
        m.add_box({tx, 1.75f, tz}, {0.72f, 0.62f, 0.68f}, leaf_a);
        m.add_box({tx + 0.18f, 2.28f, tz - 0.10f}, {0.48f, 0.42f, 0.48f}, leaf_b);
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

        // Overhead warm school fluorescent fixtures
        for (float lx : {-4.2f, -1.4f, 1.4f, 4.4f, 7.6f}) {
            m.add_box({lx, H - 0.05f, 1.45f}, {0.72f, 0.04f, 0.14f}, light_c);
        }
        for (float cz : {4.2f, 6.2f}) {
            m.add_box({-4.0f, H - 0.05f, cz}, {0.95f, 0.04f, 0.14f}, light_c);
            m.add_box({-1.1f, H - 0.05f, cz}, {0.95f, 0.04f, 0.14f}, light_c);
        }

        // Restroom-side exterior hallway wall (z = 0.06, facing +Z into hallway, open at x in [-0.55, 0.55])
        detail_ext::add_dado_wall_x(m, -5.80f, -0.55f, 0.06f, H, true, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m,  0.55f,  9.20f, 0.06f, H, true, dado_g, trim_g, wall_cr);
        m.add_quad({-0.55f, 2.20f, 0.06f}, {0.55f, 2.20f, 0.06f}, {0.55f, H, 0.06f}, {-0.55f, H, 0.06f}, wall_cr, 1.2f);
        // Retro blue "MEN'S RESTROOM" sign plaque above exterior door
        m.add_box({0.0f, 2.44f, 0.09f}, {0.42f, 0.11f, 0.025f}, {0.14f, 0.36f, 0.72f, 1.0f});
        m.add_box({0.0f, 2.44f, 0.118f}, {0.30f, 0.04f, 0.008f}, {0.96f, 0.98f, 0.98f, 1.0f});

        // Far left wall (x = -5.80, spanning Hallway + Classroom front wall, facing +X)
        detail_ext::add_dado_wall_z(m, -5.80f, 0.06f, 7.60f, H, true, dado_g, trim_g, wall_cr);

        // Partition wall between Hallway & Classroom (z = 2.80, x in [-5.80, 0.80], OPEN doorway at x in [-3.45, -2.05]!)
        detail_ext::add_dado_wall_x(m, -5.80f, -3.45f, 2.78f, H, false, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m, -2.05f,  0.80f, 2.78f, H, false, dado_g, trim_g, wall_cr);
        m.add_quad({-2.05f, 2.25f, 2.78f}, {-3.45f, 2.25f, 2.78f}, {-3.45f, H, 2.78f}, {-2.05f, H, 2.78f}, wall_cr);

        detail_ext::add_dado_wall_x(m, -5.80f, -3.45f, 2.82f, H, true, dado_g, trim_g, wall_cr);
        detail_ext::add_dado_wall_x(m, -2.05f,  0.80f, 2.82f, H, true, dado_g, trim_g, wall_cr);
        m.add_quad({-3.45f, 2.25f, 2.82f}, {-2.05f, 2.25f, 2.82f}, {-2.05f, H, 2.82f}, {-3.45f, H, 2.82f}, wall_cr);

        // Classroom doorway wooden frame + "CLASS 3-2" hanging lintel sign + propped-open classroom door!
        m.add_box({-3.46f, 1.12f, 2.80f}, {0.04f, 1.13f, 0.06f}, wood_dk);
        m.add_box({-2.04f, 1.12f, 2.80f}, {0.04f, 1.13f, 0.06f}, wood_dk);
        m.add_box({-2.75f, 2.27f, 2.80f}, {0.74f, 0.05f, 0.06f}, wood_dk);
        m.add_box({-2.75f, 2.52f, 2.75f}, {0.52f, 0.13f, 0.03f}, {0.14f, 0.44f, 0.24f, 1.0f});
        m.add_box({-2.75f, 2.52f, 2.71f}, {0.42f, 0.05f, 0.01f}, {0.98f, 0.86f, 0.26f, 1.0f});
        // Interior classroom window strip along partition (x in [-1.65, 0.45], y in [1.28, 2.28])
        m.add_box({-0.60f, 1.78f, 2.80f}, {1.05f, 0.50f, 0.05f}, {0.78f, 0.90f, 0.94f, 0.92f});
        m.add_box({-0.60f, 1.28f, 2.80f}, {1.08f, 0.04f, 0.07f}, wood_dk);
        m.add_box({-0.60f, 2.28f, 2.80f}, {1.08f, 0.04f, 0.07f}, wood_dk);

        // Classroom right wall (x = 0.80, z in [2.80, 7.60], facing -X)
        detail_ext::add_dado_wall_z(m, 0.80f, 2.80f, 7.60f, H, false, dado_g, trim_g, wall_cr);

        // Hallway outer sunlit windows (z = 2.80, x in [0.80, 6.60])
        m.add_quad({6.60f, 0.0f, 2.80f}, {0.80f, 0.0f, 2.80f}, {0.80f, 1.05f, 2.80f}, {6.60f, 1.05f, 2.80f}, dado_g, 1.6f);
        m.add_quad({6.60f, 2.65f, 2.80f}, {0.80f, 2.65f, 2.80f}, {0.80f, H, 2.80f}, {6.60f, H, 2.80f}, wall_cr);
        m.add_box({3.70f, 1.06f, 2.80f}, {2.92f, 0.04f, 0.09f}, wall_cr);
        for (int wi = 0; wi <= 4; ++wi) {
            const float wx = 0.82f + static_cast<float>(wi) * 1.44f;
            m.add_box({wx, 1.85f, 2.80f}, {0.045f, 0.80f, 0.07f}, frame_c);
        }

        // Classroom outer sunlit windows (z = 7.60, x in [-5.80, 0.80])
        m.add_quad({0.80f, 0.0f, 7.60f}, {-5.80f, 0.0f, 7.60f}, {-5.80f, 1.05f, 7.60f}, {0.80f, 1.05f, 7.60f}, dado_g, 1.6f);
        m.add_quad({0.80f, 2.65f, 7.60f}, {-5.80f, 2.65f, 7.60f}, {-5.80f, H, 7.60f}, {0.80f, H, 7.60f}, wall_cr);
        m.add_box({-2.50f, 1.06f, 7.60f}, {3.32f, 0.04f, 0.09f}, wall_cr);
        for (int wi = 0; wi <= 4; ++wi) {
            const float wx = -5.75f + static_cast<float>(wi) * 1.63f;
            m.add_box({wx, 1.85f, 7.60f}, {0.045f, 0.80f, 0.07f}, frame_c);
        }

        // Hallway Lockers (x in [-5.05, -1.55], z in [0.06, 0.56])
        for (int li = 0; li < 7; ++li) {
            const float lx = -4.80f + static_cast<float>(li) * 0.50f;
            m.add_box({lx, 0.96f, 0.30f}, {0.235f, 0.96f, 0.24f}, (li % 2 == 0) ? locker_c : locker_d);
            m.add_box({lx, 1.62f, 0.545f}, {0.13f, 0.06f, 0.008f}, {0.20f, 0.24f, 0.28f, 1.0f});
            m.add_box({lx + 0.14f, 1.12f, 0.548f}, {0.015f, 0.07f, 0.014f}, {0.84f, 0.88f, 0.90f, 1.0f});
        }

        // Drinking Fountain (x = -1.07, z = 0.25)
        m.add_box({-1.07f, 0.48f, 0.24f}, {0.23f, 0.48f, 0.18f}, {0.86f, 0.88f, 0.86f, 1.0f});
        m.add_box({-1.07f, 0.97f, 0.25f}, {0.24f, 0.04f, 0.19f}, {0.72f, 0.78f, 0.82f, 1.0f});
        m.add_cylinder_y({-0.96f, 0.99f, 0.22f}, 0.018f, 0.014f, 0.08f, 8, {0.82f, 0.86f, 0.90f, 1.0f});

        // Hallway Bulletin Boards (at x=-3.3 above lockers & x=5.55 on wall)
        m.add_box({5.55f, 1.62f, 0.09f}, {0.72f, 0.48f, 0.03f}, wood_dk);
        m.add_box({5.55f, 1.62f, 0.115f}, {0.66f, 0.42f, 0.015f}, {0.16f, 0.36f, 0.24f, 1.0f});
        m.add_box({5.22f, 1.72f, 0.135f}, {0.15f, 0.18f, 0.006f}, {0.98f, 0.94f, 0.72f, 1.0f});
        m.add_box({5.62f, 1.56f, 0.135f}, {0.18f, 0.14f, 0.006f}, {0.98f, 0.86f, 0.84f, 1.0f});
        m.add_box({5.95f, 1.70f, 0.135f}, {0.14f, 0.16f, 0.006f}, {0.82f, 0.94f, 0.98f, 1.0f});

        // TUCK SHOP / CANTEEN COUNTER WINDOW (小卖部, x in [1.45, 4.55], z in [0.06, 0.80])
        m.add_box({3.00f, 0.46f, 0.42f}, {1.54f, 0.46f, 0.36f}, {0.88f, 0.78f, 0.56f, 1.0f}); // Counter base
        m.add_box({3.00f, 0.94f, 0.44f}, {1.58f, 0.035f, 0.40f}, wood);                         // Counter ledge (top y=0.975)
        // Recessed warm-lit Tuck Shop interior display back + shelves with colorful retro snack jars
        m.add_box({3.00f, 1.62f, 0.14f}, {1.46f, 0.66f, 0.06f}, {0.56f, 0.44f, 0.30f, 1.0f});
        m.add_box({3.00f, 1.48f, 0.24f}, {1.42f, 0.025f, 0.12f}, wood);
        m.add_box({3.00f, 1.84f, 0.24f}, {1.42f, 0.025f, 0.12f}, wood);
        const Vec4 jar_cols[6] = {
            {0.96f, 0.30f, 0.22f, 1.0f}, {0.98f, 0.78f, 0.16f, 1.0f},
            {0.28f, 0.82f, 0.44f, 1.0f}, {0.98f, 0.54f, 0.18f, 1.0f},
            {0.34f, 0.76f, 0.96f, 1.0f}, {0.92f, 0.36f, 0.66f, 1.0f}
        };
        for (int ji = 0; ji < 6; ++ji) {
            const float jx = 1.82f + static_cast<float>(ji) * 0.46f;
            m.add_box({jx, 1.62f, 0.24f}, {0.09f, 0.11f, 0.08f}, jar_cols[ji]);
            m.add_box({jx + 0.12f, 1.98f, 0.24f}, {0.08f, 0.11f, 0.07f}, jar_cols[(ji + 2) % 6]);
        }
        // Classic Red & Cream Striped Tuck Shop Awning + Shop Signboard!
        for (int si = 0; si < 10; ++si) {
            const float sx = 1.60f + static_cast<float>(si) * 0.31f;
            const Vec4 ac = (si % 2 == 0) ? Vec4{0.88f, 0.22f, 0.18f, 1.0f} : Vec4{0.98f, 0.95f, 0.86f, 1.0f};
            m.add_box({sx, 2.34f, 0.56f}, {0.155f, 0.10f, 0.42f}, ac);
            m.add_box({sx, 2.22f, 0.96f}, {0.155f, 0.09f, 0.03f}, ac);
        }
        m.add_box({3.00f, 2.66f, 0.14f}, {1.35f, 0.17f, 0.05f}, {0.86f, 0.18f, 0.16f, 1.0f});
        m.add_box({3.00f, 2.66f, 0.195f}, {1.12f, 0.07f, 0.01f}, {1.00f, 0.88f, 0.28f, 1.0f});

        // CLASSROOM INTERIOR: Green Chalkboard, Motto Banner, Teacher's Podium & 4 Student Desks + Chairs!
        m.add_box({-5.74f, 1.64f, 5.20f}, {0.04f, 0.64f, 1.72f}, wood_dk);
        m.add_box({-5.71f, 1.64f, 5.20f}, {0.02f, 0.58f, 1.66f}, {0.13f, 0.34f, 0.22f, 1.0f});
        m.add_box({-5.66f, 1.01f, 5.20f}, {0.06f, 0.03f, 1.66f}, wood); // Chalk tray
        m.add_box({-5.73f, 2.50f, 5.20f}, {0.03f, 0.14f, 1.35f}, {0.84f, 0.16f, 0.16f, 1.0f}); // Red motto banner
        m.add_box({-5.69f, 2.50f, 5.20f}, {0.01f, 0.05f, 1.15f}, {0.98f, 0.86f, 0.28f, 1.0f});
        // Teacher's Podium (x in [-5.15, -4.45], z in [4.65, 5.75], top y=1.02)
        m.add_box({-4.80f, 0.50f, 5.20f}, {0.34f, 0.50f, 0.54f}, wood_dk);
        m.add_box({-4.80f, 1.01f, 5.20f}, {0.38f, 0.025f, 0.58f}, wood);

        // 4 Spacious Student Desk & Chair Clusters matching collision boxes 1:1
        const Vec3 desks[4] = {
            {-2.75f, 0.0f, 4.18f}, {-2.75f, 0.0f, 5.98f},
            {-0.80f, 0.0f, 4.18f}, {-0.80f, 0.0f, 5.98f}
        };
        for (int di = 0; di < 4; ++di) {
            const Vec3 dp = desks[di];
            // Desk top (y = 0.78), book cubby & 4 steel legs
            m.add_box({dp.x - 0.06f, 0.76f, dp.z}, {0.34f, 0.024f, 0.32f}, wood);
            m.add_box({dp.x - 0.06f, 0.66f, dp.z}, {0.30f, 0.07f, 0.28f}, wood_dk);
            for (float sx : {-0.34f, 0.22f}) {
                for (float sz : {-0.26f, 0.26f}) {
                    m.add_box({dp.x + sx, 0.37f, dp.z + sz}, {0.022f, 0.37f, 0.022f}, {0.30f, 0.34f, 0.36f, 1.0f});
                }
            }
            // Student wooden chair facing the front chalkboard (-X)
            m.add_box({dp.x + 0.32f, 0.44f, dp.z}, {0.16f, 0.024f, 0.18f}, wood);
            m.add_box({dp.x + 0.46f, 0.66f, dp.z}, {0.022f, 0.22f, 0.18f}, wood);
            m.add_box({dp.x + 0.32f, 0.22f, dp.z - 0.14f}, {0.14f, 0.22f, 0.02f}, {0.30f, 0.34f, 0.36f, 1.0f});
            m.add_box({dp.x + 0.32f, 0.22f, dp.z + 0.14f}, {0.14f, 0.22f, 0.02f}, {0.30f, 0.34f, 0.36f, 1.0f});
        }

        // STAIRWELL & CORRIDOR BALCONY OVERLOOK (Zone 2: x in [6.60, 9.20], z in [0.06, 3.40])
        detail_ext::add_dado_wall_z(m, 9.20f, 0.06f, 3.40f, H, false, dado_g, trim_g, wall_cr);
        // Balcony concrete parapet (z = 3.38) + steel top overlook railing
        m.add_box({7.90f, 0.54f, 3.36f}, {1.30f, 0.54f, 0.08f}, {0.82f, 0.80f, 0.72f, 1.0f});
        m.add_box({7.90f, 1.12f, 3.36f}, {1.30f, 0.03f, 0.04f}, {0.36f, 0.42f, 0.44f, 1.0f});
        // Descending stairwell visual steps + protective safety rail
        for (int st = 0; st < 5; ++st) {
            const float sy = -0.14f * static_cast<float>(st + 1);
            const float sz = 0.22f + static_cast<float>(st) * 0.26f;
            m.add_box({8.48f, sy, sz}, {0.68f, 0.07f, 0.13f}, {0.66f, 0.64f, 0.58f, 1.0f});
        }
        m.add_box({7.76f, 0.54f, 0.82f}, {0.035f, 0.54f, 0.74f}, {0.34f, 0.44f, 0.42f, 1.0f});
        m.add_box({8.48f, 0.54f, 1.54f}, {0.72f, 0.54f, 0.035f}, {0.34f, 0.44f, 0.42f, 1.0f});

        // Sunlit Schoolyard Vista outside BOTH the Hallway & Balcony Overlook AND Classroom Windows!
        detail_ext::add_schoolyard_vista(m, 0.5f, 9.5f, 3.45f);
        detail_ext::add_schoolyard_vista(m, -6.2f, 1.2f, 7.65f);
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
// Sculpted Stylized Silver-Haired Anime Bunny Girl Server (50% Variant + 50/50 Ear Pose!)
// Uses smooth ellipsoids, tapered limbs & elliptic lofts (zero flat rectangular slabs).
// Local front faces +Z, feet planted at y=0, iconic strapless black & crimson bunny suit.
// =============================================================================
[[nodiscard]] inline MeshData build_anime_bunny_girl_npc_mesh(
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

    // -------------------------------------------------------------------------
    // 1. Stiletto High-Heel Pumps with Crimson-Red Soles (y = 0.00 .. 0.12)
    // -------------------------------------------------------------------------
    for (float sx : {-1.0f, 1.0f}) {
        const float fx = sx * 0.076f;
        // Glossy black forefoot vamp & pointed toe
        m.add_ellipsoid({fx, 0.032f, 0.056f}, {0.033f, 0.025f, 0.068f}, 8, 12, suit_blk, 0.18f, sx * 0.06f, 0.0f);
        // Glossy heel cup & arch bridge
        m.add_ellipsoid({fx, 0.088f, -0.028f}, {0.031f, 0.034f, 0.034f}, 8, 10, suit_blk);
        m.add_tapered_limb({fx, 0.082f, -0.020f}, {fx, 0.024f, 0.050f}, 0.024f, 0.028f, 10, suit_blk, true);
        // Slender stiletto heel spike down to floor y = 0.0
        m.add_tapered_limb({fx, 0.002f, -0.044f}, {fx, 0.088f, -0.030f}, 0.008f, 0.015f, 8, suit_blk, true);
        // Signature crimson-red outsole along sole & inner arch!
        m.add_ellipsoid({fx, 0.010f, 0.052f}, {0.029f, 0.008f, 0.058f}, 6, 10, crimson);
        m.add_tapered_limb({fx, 0.064f, -0.024f}, {fx, 0.012f, 0.036f}, 0.019f, 0.022f, 8, crimson, true);
        // Bare heel/instep skin peeking cleanly out of pump opening
        m.add_ellipsoid({fx, 0.072f, 0.010f}, {0.025f, 0.026f, 0.036f}, 6, 10, tights);
    }

    // -------------------------------------------------------------------------
    // 2. Long Tapered Sheer/Fishnet Legs + Thigh Garter Band (y = 0.08 .. 0.84)
    // -------------------------------------------------------------------------
    for (float sx : {-1.0f, 1.0f}) {
        const float ax = sx * 0.076f;
        const float cx = sx * 0.080f;
        const float kx = sx * 0.074f;
        const float tx = sx * 0.078f;
        const float hx = sx * 0.068f;
        // Ankle -> Sculpted Calf -> Knee -> Shapely Thigh -> Upper Hip socket
        m.add_tapered_limb({ax, 0.085f, -0.015f}, {cx, 0.320f, -0.024f}, 0.030f, 0.048f, 14, tights, false);
        m.add_ellipsoid({cx, 0.315f, -0.026f}, {0.048f, 0.068f, 0.050f}, 8, 12, tights);
        m.add_tapered_limb({cx, 0.320f, -0.024f}, {kx, 0.475f,  0.004f}, 0.047f, 0.041f, 14, tights, false);
        m.add_ellipsoid({kx, 0.478f,  0.004f}, {0.042f, 0.042f, 0.042f}, 8, 12, tights);
        m.add_tapered_limb({kx, 0.478f,  0.004f}, {tx, 0.680f,  0.000f}, 0.041f, 0.064f, 14, tights, false);
        m.add_tapered_limb({tx, 0.680f,  0.000f}, {hx, 0.835f, -0.005f}, 0.064f, 0.074f, 14, tights, true);
    }
    // Glossy dark thigh garter band + tiny crimson bow accent on left leg (-X)!
    m.add_tapered_limb({-0.078f, 0.668f, 0.000f}, {-0.078f, 0.692f, 0.000f}, 0.067f, 0.068f, 16, garter, false);
    m.add_ellipsoid({-0.078f, 0.680f, 0.067f}, {0.018f, 0.012f, 0.010f}, 6, 8, crimson);

    // -------------------------------------------------------------------------
    // 3. Sculpted Feminine Hourglass Torso, Strapless Bodysuit & Open Bare Back
    // -------------------------------------------------------------------------
    // High-cut pelvic & hip bodice (glossy jet-black)
    m.add_elliptic_frustum({0.0f, 0.775f, -0.008f}, {0.098f, 0.074f}, {0.0f, 0.865f, -0.006f}, {0.144f, 0.095f}, 18, suit_blk, true, false);
    m.add_elliptic_frustum({0.0f, 0.865f, -0.006f}, {0.144f, 0.095f}, {0.0f, 0.955f, -0.004f}, {0.118f, 0.080f}, 18, suit_blk, false, false);
    // Smooth sculpted rounded hips & glutes (back silhouette curves cleanly into the waist!)
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.062f, 0.855f, -0.048f}, {0.078f, 0.088f, 0.076f}, 10, 14, suit_blk, 0.08f, 0.0f, sx * -0.06f);
        // Crimson high-cut leg-opening trim arcs hugging each hip-to-thigh curve!
        m.add_tapered_limb({sx * 0.048f, 0.778f, 0.066f}, {sx * 0.136f, 0.885f, 0.022f}, 0.011f, 0.011f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.136f, 0.885f, 0.022f}, {sx * 0.088f, 0.790f, -0.076f}, 0.011f, 0.011f, 8, crimson, true);
    }

    // Narrow cinched hourglass waist (y = 0.955 .. 1.115) in glossy jet-black bodysuit
    m.add_elliptic_frustum({0.0f, 0.955f, -0.004f}, {0.118f, 0.080f}, {0.0f, 1.030f, -0.002f}, {0.088f, 0.064f}, 18, suit_blk, false, false);
    m.add_elliptic_frustum({0.0f, 1.030f, -0.002f}, {0.088f, 0.064f}, {0.0f, 1.120f,  0.000f}, {0.104f, 0.074f}, 18, suit_blk, false, false);
    // Subtle glossy corset seam highlight along front waist
    m.add_tapered_limb({-0.046f, 0.945f, 0.068f}, {-0.036f, 1.155f, 0.070f}, 0.005f, 0.005f, 6, suit_hi, true);
    m.add_tapered_limb({ 0.046f, 0.945f, 0.068f}, { 0.036f, 1.155f, 0.070f}, 0.005f, 0.005f, 6, suit_hi, true);

    // Lower ribcage up to mid-back open cutout (y = 1.120 .. 1.185) in glossy jet-black
    m.add_elliptic_frustum({0.0f, 1.120f, 0.000f}, {0.104f, 0.074f}, {0.0f, 1.185f, 0.002f}, {0.118f, 0.080f}, 18, suit_blk, false, true);

    // OPEN BARE UPPER BACK & COLLARBONE / DÉCOLLETAGE (y = 1.180 .. 1.375) in warm porcelain skin!
    m.add_elliptic_frustum({0.0f, 1.180f, 0.000f}, {0.114f, 0.074f}, {0.0f, 1.295f, -0.002f}, {0.124f, 0.070f}, 20, skin, false, false);
    m.add_elliptic_frustum({0.0f, 1.295f, -0.002f}, {0.124f, 0.070f}, {0.0f, 1.365f,  0.000f}, {0.076f, 0.052f}, 18, skin, false, true);
    // Subtle sleek shoulder-blade transition (smooth bare upper back, zero protruding bumps!)
    for (float sx : {-1.0f, 1.0f}) {
        m.add_ellipsoid({sx * 0.044f, 1.272f, -0.048f}, {0.044f, 0.052f, 0.020f}, 8, 12, skin);
    }

    // Front strapless bodice panel (covers front chest cleanly while leaving upper back bare!)
    m.add_ellipsoid({0.0f, 1.192f, 0.032f}, {0.116f, 0.066f, 0.058f}, 10, 16, suit_blk);
    // Clearly defined, well-proportioned sculpted bust forms integrated cleanly into strapless bodice!
    for (float sx : {-1.0f, 1.0f}) {
        // Gentle décolletage transition tucked smoothly above the sweetheart neckline
        m.add_ellipsoid({sx * 0.054f, 1.238f, 0.046f}, {0.050f, 0.036f, 0.046f}, 10, 14, skin, 0.10f, sx * 0.14f, 0.0f);
        // Sculpted glossy jet-black bodice cups with soft satin sheen rim
        m.add_ellipsoid({sx * 0.058f, 1.208f, 0.068f}, {0.065f, 0.060f, 0.070f}, 14, 18, suit_blk, 0.14f, sx * 0.18f, 0.0f);
        // Smooth 3-segment crimson-red sweetheart neckline trim hugging the upper curve of each cup!
        m.add_tapered_limb({0.0f, 1.204f, 0.114f}, {sx * 0.034f, 1.248f, 0.118f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.034f, 1.248f, 0.118f}, {sx * 0.078f, 1.252f, 0.100f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.078f, 1.252f, 0.100f}, {sx * 0.118f, 1.218f, 0.044f}, 0.010f, 0.010f, 8, crimson, true);
        // Side-to-back crimson trim wrapping cleanly down to the open bare mid-back edge (y = 1.178)!
        m.add_tapered_limb({sx * 0.118f, 1.218f, 0.044f}, {sx * 0.114f, 1.182f, -0.024f}, 0.010f, 0.010f, 8, crimson, true);
        m.add_tapered_limb({sx * 0.114f, 1.182f, -0.024f}, {0.0f, 1.175f, -0.076f}, 0.010f, 0.010f, 8, crimson, true);
    }

    // Fluffy Round White Bunny Tail centered at lower back (-Z)!
    m.add_ellipsoid({ 0.000f, 0.875f, -0.138f}, {0.060f, 0.058f, 0.056f}, 10, 12, white);
    m.add_ellipsoid({-0.036f, 0.892f, -0.132f}, {0.034f, 0.034f, 0.034f}, 8, 10, white);
    m.add_ellipsoid({ 0.036f, 0.892f, -0.132f}, {0.034f, 0.034f, 0.034f}, 8, 10, white);
    m.add_ellipsoid({ 0.000f, 0.916f, -0.136f}, {0.036f, 0.034f, 0.034f}, 8, 10, white);
    m.add_ellipsoid({-0.030f, 0.850f, -0.136f}, {0.034f, 0.032f, 0.034f}, 8, 10, white);
    m.add_ellipsoid({ 0.030f, 0.850f, -0.136f}, {0.034f, 0.032f, 0.034f}, 8, 10, white);

    // Slender Neck, Black Collar Choker & Small Black Bowtie (y = 1.355 .. 1.460)
    m.add_tapered_limb({0.0f, 1.350f, 0.000f}, {0.0f, 1.455f, 0.002f}, 0.040f, 0.036f, 12, skin, true);
    m.add_tapered_limb({0.0f, 1.384f, 0.001f}, {0.0f, 1.408f, 0.001f}, 0.044f, 0.043f, 14, suit_blk, true);
    m.add_ellipsoid({-0.028f, 1.394f, 0.046f}, {0.026f, 0.015f, 0.010f}, 6, 8, suit_blk, 0.0f, 0.0f, 0.16f);
    m.add_ellipsoid({ 0.028f, 1.394f, 0.046f}, {0.026f, 0.015f, 0.010f}, 6, 8, suit_blk, 0.0f, 0.0f, -0.16f);
    m.add_ellipsoid({ 0.000f, 1.394f, 0.050f}, {0.011f, 0.012f, 0.011f}, 6, 8, suit_hi);

    // -------------------------------------------------------------------------
    // 4. Slender Bare Shoulders, Arms, Crimson Arm Bands & White Buttoned Cuffs
    // -------------------------------------------------------------------------
    // Left arm (-X): poised stylishly with hand resting near hip!
    const Vec3 l_sh{-0.142f, 1.318f, -0.004f};
    const Vec3 l_el{-0.212f, 1.125f, -0.018f};
    const Vec3 l_wr{-0.160f, 0.960f,  0.032f};
    m.add_ellipsoid(l_sh, {0.040f, 0.038f, 0.038f}, 8, 10, skin);
    m.add_tapered_limb(l_sh, l_el, 0.033f, 0.028f, 12, skin, true);
    m.add_ellipsoid(l_el, {0.028f, 0.028f, 0.028f}, 6, 8, skin);
    m.add_tapered_limb(l_el, l_wr, 0.027f, 0.022f, 12, skin, true);
    m.add_ellipsoid({-0.146f, 0.935f, 0.046f}, {0.024f, 0.030f, 0.020f}, 6, 8, skin);
    // Thin crimson upper-arm band on left bicep
    m.add_tapered_limb(lerp_v3(l_sh, l_el, 0.42f), lerp_v3(l_sh, l_el, 0.50f), 0.034f, 0.033f, 12, crimson, false);
    // Crisp white buttoned left wrist cuff
    const Vec3 l_cuff0 = lerp_v3(l_el, l_wr, 0.72f);
    const Vec3 l_cuff1 = lerp_v3(l_el, l_wr, 0.98f);
    m.add_tapered_limb(l_cuff0, l_cuff1, 0.033f, 0.036f, 12, white, true);
    m.add_ellipsoid(lerp_v3(l_cuff0, l_cuff1, 0.5f) + Vec3{-0.035f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 5, 6, suit_blk);

    // Right arm (+X): raised gracefully holding up the round silver serving tray!
    const Vec3 r_sh{0.142f, 1.318f, -0.004f};
    const Vec3 r_el{0.214f, 1.150f,  0.045f};
    const Vec3 r_wr{0.244f, 1.248f,  0.205f};
    m.add_ellipsoid(r_sh, {0.040f, 0.038f, 0.038f}, 8, 10, skin);
    m.add_tapered_limb(r_sh, r_el, 0.033f, 0.028f, 12, skin, true);
    m.add_ellipsoid(r_el, {0.028f, 0.028f, 0.028f}, 6, 8, skin);
    m.add_tapered_limb(r_el, r_wr, 0.027f, 0.022f, 12, skin, true);
    m.add_ellipsoid({0.248f, 1.272f, 0.232f}, {0.034f, 0.015f, 0.034f}, 6, 8, skin);
    // Thin crimson upper-arm band on right bicep
    m.add_tapered_limb(lerp_v3(r_sh, r_el, 0.42f), lerp_v3(r_sh, r_el, 0.50f), 0.034f, 0.033f, 12, crimson, false);
    // Crisp white buttoned right wrist cuff
    const Vec3 r_cuff0 = lerp_v3(r_el, r_wr, 0.68f);
    const Vec3 r_cuff1 = lerp_v3(r_el, r_wr, 0.94f);
    m.add_tapered_limb(r_cuff0, r_cuff1, 0.033f, 0.036f, 12, white, true);
    m.add_ellipsoid(lerp_v3(r_cuff0, r_cuff1, 0.5f) + Vec3{0.035f, 0.0f, 0.008f}, {0.006f, 0.006f, 0.006f}, 5, 6, suit_blk);

    // -------------------------------------------------------------------------
    // 5. Metallic Serving Tray + Sky-Blue Martini & Tall Crimson Iced Cocktail w/ Lemon Slice
    // -------------------------------------------------------------------------
    const Vec3 tray_c{0.252f, 1.284f, 0.240f};
    m.add_cylinder_y(tray_c, 0.172f, 0.184f, 0.018f, 20, tray_metal, true);
    m.add_cylinder_y({tray_c.x, tray_c.y + 0.016f, tray_c.z}, 0.184f, 0.186f, 0.007f, 20, tray_rim, false);
    if (holding_tray_drink) {
        // Drink A: Sky-Blue Martini Glass (left side of tray)
        const Vec3 m_pos{tray_c.x - 0.058f, tray_c.y + 0.019f, tray_c.z + 0.022f};
        m.add_cylinder_y(m_pos, 0.044f, 0.010f, 0.010f, 12, white, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.010f, m_pos.z}, 0.008f, 0.008f, 0.088f, 8, white, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.098f, m_pos.z}, 0.012f, 0.072f, 0.076f, 14, sky_martini, true);
        m.add_cylinder_y({m_pos.x, m_pos.y + 0.168f, m_pos.z}, 0.070f, 0.074f, 0.006f, 14, white, false);
        // Cocktail pick + tiny olive
        m.add_tapered_limb({m_pos.x - 0.018f, m_pos.y + 0.145f, m_pos.z}, {m_pos.x + 0.042f, m_pos.y + 0.210f, m_pos.z}, 0.003f, 0.003f, 6, white, true);
        m.add_ellipsoid({m_pos.x + 0.012f, m_pos.y + 0.178f, m_pos.z}, {0.011f, 0.011f, 0.011f}, 6, 8, {0.42f, 0.80f, 0.28f, 1.0f});

        // Drink B: Tall Crimson Iced Cocktail garnished with a Lemon Slice (right side of tray)
        const Vec3 c_pos{tray_c.x + 0.056f, tray_c.y + 0.019f, tray_c.z - 0.022f};
        m.add_cylinder_y(c_pos, 0.036f, 0.044f, 0.162f, 14, crimson, true);
        m.add_cylinder_y({c_pos.x, c_pos.y + 0.156f, c_pos.z}, 0.044f, 0.046f, 0.016f, 14, white, false);
        // Frosty ice cubes floating at the top + slender cocktail straw
        m.add_ellipsoid({c_pos.x - 0.012f, c_pos.y + 0.162f, c_pos.z + 0.008f}, {0.014f, 0.012f, 0.014f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
        m.add_ellipsoid({c_pos.x + 0.014f, c_pos.y + 0.164f, c_pos.z - 0.008f}, {0.013f, 0.011f, 0.013f}, 5, 6, {0.92f, 0.97f, 1.00f, 1.0f});
        m.add_tapered_limb({c_pos.x - 0.008f, c_pos.y + 0.150f, c_pos.z}, {c_pos.x - 0.034f, c_pos.y + 0.232f, c_pos.z + 0.010f}, 0.004f, 0.004f, 6, white, true);
        // Bright sunny-yellow lemon wheel garnish perched on glass rim!
        m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.014f}, {0.028f, 0.028f, 0.008f}, 8, 12, lemon_yel, 0.0f, 0.35f, -0.35f);
        m.add_ellipsoid({c_pos.x + 0.042f, c_pos.y + 0.166f, c_pos.z + 0.017f}, {0.020f, 0.020f, 0.006f}, 6, 10, white, 0.0f, 0.35f, -0.35f);
    }

    // -------------------------------------------------------------------------
    // 6. Anime Head, Expressive Blue-Violet Eyes, Silver-White Hair & High Ponytail
    // -------------------------------------------------------------------------
    // Smooth unified anime head (clean oval silhouette with zero intersecting chin ridge!)
    m.add_ellipsoid({0.0f, 1.544f, 0.004f}, {0.100f, 0.116f, 0.098f}, 14, 18, skin);

    // Expressive Anime Eyes (blue-violet irises, dark lashes, crisp dual white specular glints)
    for (float sx : {-1.0f, 1.0f}) {
        const float ex = sx * 0.040f;
        // White sclera backing
        m.add_ellipsoid({ex, 1.538f, 0.092f}, {0.023f, 0.021f, 0.010f}, 6, 10, white, 0.0f, sx * 0.26f, 0.0f);
        // Blue-violet iris
        m.add_ellipsoid({ex, 1.537f, 0.098f}, {0.017f, 0.019f, 0.008f}, 6, 10, eye_violet, 0.0f, sx * 0.26f, 0.0f);
        // Deep indigo upper iris & pupil
        m.add_ellipsoid({ex, 1.543f, 0.101f}, {0.013f, 0.010f, 0.006f}, 5, 8, eye_deep, 0.0f, sx * 0.26f, 0.0f);
        m.add_ellipsoid({ex, 1.536f, 0.102f}, {0.007f, 0.009f, 0.005f}, 5, 8, lash_blk, 0.0f, sx * 0.26f, 0.0f);
        // Dual crisp bright-white anime specular highlights!
        m.add_ellipsoid({ex + 0.006f, 1.546f, 0.106f}, {0.0052f, 0.0052f, 0.003f}, 5, 6, white);
        m.add_ellipsoid({ex - 0.005f, 1.529f, 0.105f}, {0.0028f, 0.0028f, 0.002f}, 4, 6, white);
        // Curved dark upper eyelash & delicate silver-gray brow
        m.add_tapered_limb({ex - sx * 0.022f, 1.556f, 0.093f}, {ex + sx * 0.025f, 1.554f, 0.085f}, 0.0045f, 0.0055f, 6, lash_blk, true);
        m.add_tapered_limb({ex - sx * 0.018f, 1.576f, 0.091f}, {ex + sx * 0.020f, 1.572f, 0.085f}, 0.0032f, 0.0028f, 6, silver_shade, true);
        // Soft warm anime cheek blush
        m.add_ellipsoid({sx * 0.060f, 1.508f, 0.082f}, {0.017f, 0.009f, 0.006f}, 5, 8, blush, 0.0f, sx * 0.45f, 0.0f);
    }
    // Cute small nose dot & gentle smile flush with face contour
    m.add_ellipsoid({0.0f, 1.514f, 0.100f}, {0.0042f, 0.0048f, 0.005f}, 4, 6, skin_warm);
    m.add_ellipsoid({0.0f, 1.484f, 0.090f}, {0.015f, 0.0062f, 0.005f}, 5, 8, mouth_pink);

    // Silver-White Hair Crown, Layered Front Bangs & Cheek-Framing Side Locks
    m.add_ellipsoid({0.0f, 1.575f, -0.014f}, {0.114f, 0.110f, 0.112f}, 12, 16, silver_hair);
    m.add_ellipsoid({0.0f, 1.535f, -0.042f}, {0.106f, 0.092f, 0.088f}, 10, 14, silver_shade);
    // Layered front bangs (5 tapered silver locks parted cleanly above the eyes!)
    m.add_tapered_limb({ 0.000f, 1.655f, 0.056f}, { 0.006f, 1.552f, 0.101f}, 0.026f, 0.006f, 8, silver_hair, true);
    m.add_tapered_limb({-0.036f, 1.650f, 0.054f}, {-0.024f, 1.558f, 0.099f}, 0.024f, 0.006f, 8, silver_hair, true);
    m.add_tapered_limb({ 0.036f, 1.650f, 0.054f}, { 0.028f, 1.558f, 0.099f}, 0.024f, 0.006f, 8, silver_hair, true);
    m.add_tapered_limb({-0.068f, 1.635f, 0.042f}, {-0.072f, 1.542f, 0.082f}, 0.024f, 0.007f, 8, silver_hair, true);
    m.add_tapered_limb({ 0.068f, 1.635f, 0.042f}, { 0.072f, 1.542f, 0.082f}, 0.024f, 0.007f, 8, silver_hair, true);
    // Curved cheek-framing silver side locks sweeping down past the chin!
    for (float sx : {-1.0f, 1.0f}) {
        m.add_tapered_limb({sx * 0.098f, 1.600f, 0.026f}, {sx * 0.106f, 1.468f, 0.054f}, 0.024f, 0.017f, 8, silver_hair, true);
        m.add_tapered_limb({sx * 0.106f, 1.468f, 0.054f}, {sx * 0.088f, 1.352f, 0.060f}, 0.017f, 0.005f, 8, silver_shade, true);
    }

    // Crimson-Red Hair Tie at High Crown-Back + Long Multi-Segment Sweeping Silver High Ponytail!
    const Vec3 tie_pos{0.0f, 1.628f, -0.106f};
    m.add_ellipsoid(tie_pos, {0.042f, 0.036f, 0.030f}, 8, 12, crimson);
    m.add_ellipsoid({-0.032f, 1.618f, -0.128f}, {0.022f, 0.012f, 0.010f}, 6, 8, crimson_deep, 0.0f, 0.0f, 0.45f);
    m.add_ellipsoid({ 0.032f, 1.618f, -0.128f}, {0.022f, 0.012f, 0.010f}, 6, 8, crimson_deep, 0.0f, 0.0f, -0.45f);
    // Silky sweeping high ponytail cascading gracefully past the waist while keeping bare back & tail visible!
    const Vec3 pt[7] = {
        { 0.000f, 1.632f, -0.115f},
        {-0.022f, 1.608f, -0.188f},
        {-0.056f, 1.495f, -0.232f},
        {-0.076f, 1.335f, -0.238f},
        {-0.080f, 1.155f, -0.222f},
        {-0.066f, 0.975f, -0.200f},
        {-0.044f, 0.815f, -0.184f}
    };
    const float pr[7] = {0.028f, 0.052f, 0.060f, 0.056f, 0.048f, 0.034f, 0.008f};
    for (int i = 0; i < 6; ++i) {
        const Vec4 hcol = (i >= 4) ? silver_shade : silver_hair;
        m.add_tapered_limb(pt[i], pt[i + 1], pr[i], pr[i + 1], 16, hcol, true);
        if (i >= 1 && i <= 4) {
            m.add_ellipsoid(pt[i], {pr[i] * 1.03f, pr[i] * 0.94f, pr[i] * 0.88f}, 10, 14, hcol);
        }
    }
    // Delicate secondary flowing ponytail accent strands for lush anime hair volume
    m.add_tapered_limb({ 0.006f, 1.596f, -0.184f}, { 0.012f, 1.240f, -0.228f}, 0.028f, 0.012f, 10, silver_hair, true);
    m.add_tapered_limb({ 0.012f, 1.240f, -0.228f}, { 0.002f, 0.960f, -0.206f}, 0.012f, 0.004f, 10, silver_shade, true);
    m.add_tapered_limb({-0.048f, 1.555f, -0.204f}, {-0.114f, 1.180f, -0.214f}, 0.026f, 0.011f, 10, silver_hair, true);
    m.add_tapered_limb({-0.114f, 1.180f, -0.214f}, {-0.096f, 0.920f, -0.192f}, 0.011f, 0.004f, 10, silver_shade, true);

    // -------------------------------------------------------------------------
    // 7. Bunny-Ear Headband + 50/50 Random Second-Ear Pose (Upright vs Drooped!)
    // -------------------------------------------------------------------------
    // Sleek glossy jet-black headband arching cleanly across crown
    for (int hi = 0; hi < 8; ++hi) {
        const float a0 = -1.25f + (2.50f * static_cast<float>(hi)) / 8.0f;
        const float a1 = -1.25f + (2.50f * static_cast<float>(hi + 1)) / 8.0f;
        const Vec3 hb0{std::sin(a0) * 0.114f, 1.576f + std::cos(a0) * 0.104f, 0.012f};
        const Vec3 hb1{std::sin(a1) * 0.114f, 1.576f + std::cos(a1) * 0.104f, 0.012f};
        m.add_tapered_limb(hb0, hb1, 0.012f, 0.012f, 8, suit_blk, true);
    }

    // Ear 1 (-X): ALWAYS stands tall and angled slightly outward!
    m.add_ellipsoid({-0.076f, 1.825f, 0.002f}, {0.034f, 0.168f, 0.018f}, 10, 14, suit_blk, -0.05f, 0.06f, 0.16f);
    m.add_ellipsoid({-0.076f, 1.820f, 0.016f}, {0.019f, 0.132f, 0.008f}, 8, 12, white,    -0.05f, 0.06f, 0.16f);

    // Ear 2 (+X): 50/50 per round seed — Upright (matching tall ear) OR Drooped (playfully bent forward & slightly outward!)
    if (ear_pose == BunnyEarPose::Upright) {
        m.add_ellipsoid({0.076f, 1.825f, 0.002f}, {0.034f, 0.168f, 0.018f}, 10, 14, suit_blk, -0.05f, -0.06f, -0.16f);
        m.add_ellipsoid({0.076f, 1.820f, 0.016f}, {0.019f, 0.132f, 0.008f}, 8, 12, white,    -0.05f, -0.06f, -0.16f);
    } else {
        // Lower half rises cleanly to mid-ear hinge
        m.add_ellipsoid({0.066f, 1.745f, 0.006f}, {0.032f, 0.088f, 0.018f}, 8, 12, suit_blk, 0.06f, -0.06f, -0.20f);
        m.add_ellipsoid({0.067f, 1.742f, 0.019f}, {0.018f, 0.068f, 0.008f}, 6, 10, white,    0.06f, -0.06f, -0.20f);
        // Smooth mid-ear bend hinge joint
        m.add_ellipsoid({0.084f, 1.820f, 0.016f}, {0.030f, 0.022f, 0.020f}, 6, 10, suit_blk);
        // Upper half playfully droops forward & outward so the bent silhouette reads unmistakably from Front AND Back!
        m.add_ellipsoid({0.134f, 1.758f, 0.084f}, {0.032f, 0.106f, 0.017f}, 10, 14, suit_blk, 1.72f, 0.42f, -0.56f);
        m.add_ellipsoid({0.131f, 1.746f, 0.084f}, {0.018f, 0.078f, 0.008f}, 8, 10, white,    1.72f, 0.42f, -0.56f);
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
        default:
            // Rolled Tight Belt / Deep-Breath Poster Scroll with golden clasp!
            m.add_cylinder_y({0.0f, 0.00f, 0.0f}, 0.092f, 0.092f, 0.068f, 14, primary);
            m.add_box({0.0f, 0.036f, 0.094f}, {0.036f, 0.038f, 0.014f}, accent);
            break;
    }
    return m;
}

} // namespace gp::app
