// =============================================================================
// src/app/comic_con/comic_con_hall.cpp — Mega Comic-Con Exhibition Hall Shell,
//   Steel Warren Roof Trusses, Catwalks, Columns, Multi-Zone Floor & Restroom
//   Corridor Queue (v0.1.15.0)
// =============================================================================

#include "app/comic_con/comic_con_types.hpp"

#include <cmath>

namespace gp::app::comic_con {

namespace {

inline void add_low_poly_attendee(
    MeshData& m, Vec3 pos, float yaw, Vec4 shirt, Vec4 pants, Vec4 hair,
    bool holding_sword, bool holding_bags, bool checking_watch)
{
    const Pose2D p{pos, yaw};
    const Vec4 skin{0.94f, 0.80f, 0.70f, 1.0f};
    const Vec4 shoe{0.18f, 0.19f, 0.24f, 1.0f};

    // Shoes & legs
    m.add_box_pose(p, {-0.10f, 0.05f, 0.02f}, {0.06f, 0.05f, 0.12f}, shoe);
    m.add_box_pose(p, { 0.10f, 0.05f, 0.02f}, {0.06f, 0.05f, 0.12f}, shoe);
    m.add_box_pose(p, {-0.10f, 0.44f, 0.00f}, {0.075f, 0.36f, 0.085f}, pants);
    m.add_box_pose(p, { 0.10f, 0.44f, 0.00f}, {0.075f, 0.36f, 0.085f}, pants);

    // Torso & backpack
    m.add_box_pose(p, {0.0f, 1.04f, 0.00f}, {0.20f, 0.27f, 0.12f}, shirt);
    m.add_box_pose(p, {0.0f, 1.05f, -0.17f}, {0.16f, 0.21f, 0.08f}, {0.22f, 0.25f, 0.32f, 1.0f});

    // Head & hair cap
    m.add_box_pose(p, {0.0f, 1.46f, 0.00f}, {0.125f, 0.135f, 0.125f}, skin);
    m.add_box_pose(p, {0.0f, 1.54f, -0.01f}, {0.138f, 0.085f, 0.138f}, hair);
    m.add_box_pose(p, {0.0f, 1.45f, -0.12f}, {0.130f, 0.105f, 0.035f}, hair);

    // Arms & humorous convention props!
    if (checking_watch) {
        m.add_box_pose(p, {-0.24f, 1.06f, 0.14f}, {0.055f, 0.055f, 0.18f}, shirt);
        m.add_box_pose(p, { 0.25f, 0.96f, 0.00f}, {0.055f, 0.22f, 0.055f}, shirt);
    } else {
        m.add_box_pose(p, {-0.25f, 0.98f, 0.02f}, {0.055f, 0.22f, 0.060f}, shirt);
        m.add_box_pose(p, { 0.25f, 0.98f, 0.02f}, {0.055f, 0.22f, 0.060f}, shirt);
    }

    if (holding_sword) {
        // Oversized cardboard/foam anime buster-sword leaning against shoulder!
        m.add_box_pose(p, {0.34f, 0.88f, 0.10f}, {0.03f, 0.18f, 0.03f}, {0.20f, 0.18f, 0.22f, 1.0f});
        m.add_box_pose(p, {0.34f, 1.08f, 0.10f}, {0.14f, 0.03f, 0.04f}, {0.92f, 0.76f, 0.22f, 1.0f});
        m.add_box_pose(p, {0.34f, 1.62f, 0.10f}, {0.09f, 0.52f, 0.025f}, {0.72f, 0.78f, 0.86f, 1.0f});
        m.add_box_pose(p, {0.34f, 1.62f, 0.13f}, {0.03f, 0.44f, 0.008f}, {0.24f, 0.88f, 0.98f, 1.0f});
    }
    if (holding_bags) {
        // Two oversized colorful anime merch haul bags!
        m.add_box_pose(p, {-0.38f, 0.48f, 0.06f}, {0.10f, 0.28f, 0.22f}, {0.98f, 0.36f, 0.62f, 1.0f});
        m.add_box_pose(p, { 0.38f, 0.46f, 0.04f}, {0.10f, 0.26f, 0.20f}, {0.24f, 0.76f, 0.98f, 1.0f});
    }
}

inline void add_steel_column(MeshData& m, float cx, float cz, float h) {
    const Vec4 steel_dk{0.24f, 0.28f, 0.36f, 1.0f};
    const Vec4 steel_md{0.34f, 0.40f, 0.48f, 1.0f};
    const Vec4 plinth{0.58f, 0.61f, 0.66f, 1.0f};
    const Vec4 hazard_y{0.96f, 0.78f, 0.14f, 1.0f};
    const Vec4 hazard_b{0.14f, 0.16f, 0.20f, 1.0f};
    const Vec4 accent_c{0.22f, 0.78f, 0.96f, 1.0f};

    // Concrete protective base plinth + safety collar
    m.add_box({cx, 0.45f, cz}, {0.50f, 0.45f, 0.50f}, plinth);
    m.add_box({cx, 0.94f, cz}, {0.52f, 0.06f, 0.52f}, hazard_y);
    m.add_box({cx, 1.04f, cz}, {0.52f, 0.05f, 0.52f}, hazard_b);

    // True I-Beam profile (web + two flanges) rising to roof truss
    const float col_h = h - 1.05f;
    const float col_cy = 1.05f + col_h * 0.5f;
    m.add_box({cx, col_cy, cz}, {0.12f, col_h * 0.5f, 0.42f}, steel_dk);
    m.add_box({cx - 0.28f, col_cy, cz}, {0.07f, col_h * 0.5f, 0.44f}, steel_md);
    m.add_box({cx + 0.28f, col_cy, cz}, {0.07f, col_h * 0.5f, 0.44f}, steel_md);

    // Glowing zone indicator band & capital bracket
    m.add_box({cx, 3.60f, cz}, {0.42f, 0.14f, 0.48f}, accent_c);
    m.add_box({cx, h - 2.15f, cz}, {0.62f, 0.18f, 0.62f}, steel_md);
}

inline void add_warren_truss_span(MeshData& m, float x0, float x1, float z, float y_bot, float y_top) {
    const Vec4 truss_c{0.30f, 0.35f, 0.44f, 1.0f};
    const Vec4 truss_hi{0.42f, 0.48f, 0.58f, 1.0f};
    const float xm = 0.5f * (x0 + x1);
    const float hw = 0.5f * (x1 - x0);

    // Top & bottom chords
    m.add_box({xm, y_top, z}, {hw, 0.16f, 0.22f}, truss_hi);
    m.add_box({xm, y_bot, z}, {hw, 0.16f, 0.22f}, truss_c);

    // Diagonal Warren web struts every 4.2m
    const int bays = 20;
    const float dx = (x1 - x0) / static_cast<float>(bays);
    for (int i = 0; i < bays; ++i) {
        const float xa = x0 + static_cast<float>(i) * dx;
        const float xb = xa + dx;
        const Vec3 pa = (i % 2 == 0) ? Vec3{xa, y_bot, z} : Vec3{xa, y_top, z};
        const Vec3 pb = (i % 2 == 0) ? Vec3{xb, y_top, z} : Vec3{xb, y_bot, z};
        m.add_tapered_limb(pa, pb, 0.085f, 0.085f, 4, truss_c, false);
        // Vertical post every 2 bays
        if (i % 2 == 0 && i > 0) {
            m.add_box({xa, 0.5f * (y_bot + y_top), z}, {0.07f, 0.5f * (y_top - y_bot), 0.10f}, truss_hi);
        }
    }
}

inline void add_floor_arrow(MeshData& m, float x, float z, float yaw, Vec4 col, float scale = 1.0f) {
    const Pose2D p{{x, 0.006f, z}, yaw};
    m.add_box_pose(p, {0.0f, 0.0f, -0.35f * scale}, {0.14f * scale, 0.003f, 0.42f * scale}, col);
    // Chevron tip pointing +Z in local pose
    m.add_quad_pose(p,
                    {-0.36f * scale, 0.004f,  0.04f * scale},
                    { 0.36f * scale, 0.004f,  0.04f * scale},
                    { 0.00f * scale, 0.004f,  0.56f * scale},
                    { 0.00f * scale, 0.004f,  0.56f * scale}, col);
}

} // namespace

void build_comic_con_hall_chunk(ZoneChunkData& out_hall, ZoneChunkData& out_translucent) {
    MeshData& m = out_hall.mesh;
    MeshData& tr = out_translucent.mesh;
    m.clear();

    // Palettes: bright modern Tokyo Big Sight / BW / CP exhibition architecture
    const Vec4 floor_conc{0.66f, 0.69f, 0.74f, 1.0f};
    const Vec4 floor_corr{0.76f, 0.80f, 0.85f, 1.0f};
    const Vec4 carpet_red{0.68f, 0.16f, 0.24f, 1.0f};
    const Vec4 carpet_gold{0.94f, 0.78f, 0.26f, 1.0f};
    const Vec4 zone_comm{0.24f, 0.42f, 0.64f, 1.0f};
    const Vec4 zone_doujin{0.78f, 0.56f, 0.46f, 1.0f};
    const Vec4 zone_stage{0.16f, 0.18f, 0.28f, 1.0f};
    const Vec4 zone_food{0.76f, 0.68f, 0.54f, 1.0f};
    const Vec4 wall_light{0.84f, 0.87f, 0.92f, 1.0f};
    const Vec4 wall_rib{0.74f, 0.78f, 0.85f, 1.0f};
    const Vec4 wall_dado{0.24f, 0.36f, 0.54f, 1.0f};
    const Vec4 wall_stripe{0.20f, 0.80f, 0.96f, 1.0f};
    const Vec4 ceil_dark{0.22f, 0.26f, 0.34f, 1.0f};
    const Vec4 ceil_corr{0.88f, 0.90f, 0.94f, 1.0f};
    const Vec4 sky_glow{0.86f, 0.95f, 1.00f, 1.0f};
    const Vec4 led_bright{0.98f, 0.99f, 1.00f, 1.0f};
    const Vec4 exit_green{0.14f, 0.94f, 0.46f, 1.0f};
    const Vec4 tape_cyan{0.16f, 0.84f, 0.98f, 1.0f};
    const Vec4 tape_pink{0.98f, 0.34f, 0.66f, 1.0f};
    const Vec4 tape_gold{0.98f, 0.82f, 0.22f, 1.0f};
    const Vec4 jamb_c{0.26f, 0.30f, 0.38f, 1.0f};

    // -------------------------------------------------------------------------
    // 0. Seamless 6 cm Doorway Threshold Bridge (z = 0.00..0.06)
    // -------------------------------------------------------------------------
    m.add_quad({-0.56f, 0.002f, 0.06f}, {0.56f, 0.002f, 0.06f},
               { 0.56f, 0.002f, 0.00f}, {-0.56f, 0.002f, 0.00f}, floor_corr);
    m.add_quad({-0.56f, 0.00f, 0.00f}, {-0.56f, 0.00f, 0.06f},
               {-0.56f, 2.26f, 0.06f}, {-0.56f, 2.26f, 0.00f}, jamb_c);
    m.add_quad({ 0.56f, 0.00f, 0.06f}, { 0.56f, 0.00f, 0.00f},
               { 0.56f, 2.26f, 0.00f}, { 0.56f, 2.26f, 0.06f}, jamb_c);
    m.add_quad({-0.56f, 2.26f, 0.06f}, { 0.56f, 2.26f, 0.06f},
               { 0.56f, 2.26f, 0.00f}, {-0.56f, 2.26f, 0.00f}, jamb_c);

    // -------------------------------------------------------------------------
    // 1. ZONE 5: Convention Restroom Wing Corridor (x in [-10, 10], z in [0.06, 8.5], H = 4.2m)
    // -------------------------------------------------------------------------
    const float h_corr = 4.2f;
    m.add_quad({-10.0f, 0.0f, 8.55f}, { 10.0f, 0.0f, 8.55f},
               { 10.0f, 0.0f, 0.06f}, {-10.0f, 0.0f, 0.06f}, floor_corr, 0.75f);
    m.add_quad({-10.0f, h_corr, 0.06f}, { 10.0f, h_corr, 0.06f},
               { 10.0f, h_corr, 8.55f}, {-10.0f, h_corr, 8.55f}, ceil_corr);

    // Restroom-side wall (split cleanly around the 1.12m doorway!)
    m.add_quad({-10.0f, 0.0f, 0.06f}, {-0.56f, 0.0f, 0.06f}, {-0.56f, h_corr, 0.06f}, {-10.0f, h_corr, 0.06f}, wall_light, 0.4f);
    m.add_quad({  0.56f, 0.0f, 0.06f}, {10.0f, 0.0f, 0.06f}, { 10.0f, h_corr, 0.06f}, {  0.56f, h_corr, 0.06f}, wall_light, 0.4f);
    m.add_quad({ -0.56f, 2.26f, 0.06f}, { 0.56f, 2.26f, 0.06f}, { 0.56f, h_corr, 0.06f}, { -0.56f, h_corr, 0.06f}, wall_light);
    // Corridor side walls
    m.add_quad({-10.0f, 0.0f, 8.55f}, {-10.0f, 0.0f, 0.06f}, {-10.0f, h_corr, 0.06f}, {-10.0f, h_corr, 8.55f}, wall_light, 0.4f);
    m.add_quad({ 10.0f, 0.0f, 0.06f}, { 10.0f, 0.0f, 8.55f}, { 10.0f, h_corr, 8.55f}, { 10.0f, h_corr, 0.06f}, wall_light, 0.4f);
    // Corridor dado bands & glowing cyan wayfinding stripe
    m.add_box({-5.30f, 0.60f, 0.10f}, {4.68f, 0.60f, 0.04f}, wall_dado);
    m.add_box({ 5.30f, 0.60f, 0.10f}, {4.68f, 0.60f, 0.04f}, wall_dado);
    m.add_box({-5.30f, 1.24f, 0.11f}, {4.68f, 0.05f, 0.03f}, wall_stripe);
    m.add_box({ 5.30f, 1.24f, 0.11f}, {4.68f, 0.05f, 0.03f}, wall_stripe);
    m.add_box({-9.95f, 0.60f, 4.30f}, {0.05f, 0.60f, 4.22f}, wall_dado);
    m.add_box({ 9.95f, 0.60f, 4.30f}, {0.05f, 0.60f, 4.22f}, wall_dado);

    // Suspended LED light bars in corridor ceiling + green EXIT sign over restroom door
    for (float lx : {-6.0f, 0.0f, 6.0f}) {
        m.add_box({lx, h_corr - 0.06f, 4.2f}, {0.32f, 0.05f, 3.2f}, led_bright);
    }
    m.add_box({0.0f, 2.58f, 0.14f}, {0.62f, 0.16f, 0.06f}, exit_green);

    // Backing board for the "40-Min Coser Changing Warning" overhead sign (textured quad sits on front!)
    m.add_box({0.0f, 3.40f, 0.16f}, {2.65f, 0.56f, 0.07f}, {0.14f, 0.17f, 0.24f, 1.0f});

    // Monumental Portal Frame transitioning Restroom Corridor -> 14.5m Mega Hall at z = 8.50m
    m.add_box({-8.75f, 2.10f, 8.50f}, {1.25f, 2.10f, 0.24f}, wall_dado);
    m.add_box({ 8.75f, 2.10f, 8.50f}, {1.25f, 2.10f, 0.24f}, wall_dado);
    m.add_box({ 0.00f, 4.38f, 8.50f}, {10.1f, 0.26f, 0.34f}, wall_stripe);

    // Directional floor-tape arrows guiding out of restroom into the Mega Hall
    m.add_box({-1.50f, 0.005f, 4.30f}, {0.06f, 0.003f, 4.10f}, tape_cyan);
    m.add_box({ 1.50f, 0.005f, 4.30f}, {0.06f, 0.003f, 4.10f}, tape_cyan);
    add_floor_arrow(m, 0.0f, 3.2f, 0.0f, tape_cyan, 0.95f);
    add_floor_arrow(m, 0.0f, 6.4f, 0.0f, tape_gold, 1.05f);

    // East Restroom Corridor: Comedic Stanchion Waiting Queue + 3 Impatient Convention Attendees!
    const Vec4 pole_c{0.76f, 0.80f, 0.86f, 1.0f};
    const Vec4 belt_c{0.88f, 0.20f, 0.28f, 1.0f};
    for (float sx : {2.9f, 4.7f, 6.5f, 8.2f}) {
        for (float sz : {2.0f, 5.0f}) {
            m.add_cylinder_y({sx, 0.0f, sz}, 0.14f, 0.14f, 0.04f, 8, {0.22f, 0.24f, 0.28f, 1.0f});
            m.add_cylinder_y({sx, 0.04f, sz}, 0.03f, 0.03f, 0.94f, 6, pole_c);
        }
    }
    m.add_box({5.55f, 0.86f, 2.00f}, {2.65f, 0.035f, 0.015f}, belt_c);
    m.add_box({5.55f, 0.86f, 5.00f}, {2.65f, 0.035f, 0.015f}, belt_c);
    m.add_box({8.20f, 0.86f, 3.50f}, {0.015f, 0.035f, 1.50f}, belt_c);
    // 3 Expressive queuing attendees (cardboard buster sword, oversized merch bags, watch-checker!)
    add_low_poly_attendee(m, {3.65f, 0.0f, 3.45f}, -kHalfPi, {0.24f, 0.56f, 0.88f, 1.0f}, {0.22f, 0.24f, 0.30f, 1.0f}, {0.14f, 0.12f, 0.14f, 1.0f}, true, false, false);
    add_low_poly_attendee(m, {5.35f, 0.0f, 3.50f}, -kHalfPi, {0.92f, 0.40f, 0.52f, 1.0f}, {0.26f, 0.32f, 0.44f, 1.0f}, {0.34f, 0.22f, 0.14f, 1.0f}, false, true, false);
    add_low_poly_attendee(m, {7.05f, 0.0f, 3.40f}, -kHalfPi, {0.32f, 0.72f, 0.48f, 1.0f}, {0.20f, 0.22f, 0.26f, 1.0f}, {0.18f, 0.16f, 0.22f, 1.0f}, false, false, true);

    // West Restroom Corridor: Cosplay Prop & Luggage Drop Rack (stacked suitcases & poster tubes!)
    m.add_box({-7.40f, 0.06f, 3.00f}, {1.65f, 0.06f, 1.65f}, {0.36f, 0.40f, 0.46f, 1.0f});
    m.add_box({-7.40f, 1.02f, 3.00f}, {1.65f, 0.04f, 1.65f}, {0.42f, 0.46f, 0.52f, 1.0f});
    for (float rx : {-8.95f, -5.85f}) {
        for (float rz : {1.45f, 4.55f}) {
            m.add_box({rx, 0.96f, rz}, {0.06f, 0.96f, 0.06f}, pole_c);
        }
    }
    // Parked rolling suitcases & giant poster tubes on the rack
    m.add_box({-8.10f, 0.44f, 2.20f}, {0.28f, 0.32f, 0.42f}, {0.86f, 0.26f, 0.34f, 1.0f});
    m.add_box({-6.80f, 0.42f, 2.35f}, {0.26f, 0.30f, 0.38f}, {0.24f, 0.64f, 0.88f, 1.0f});
    m.add_box({-7.85f, 0.46f, 3.65f}, {0.32f, 0.34f, 0.44f}, {0.96f, 0.78f, 0.22f, 1.0f});
    m.add_box({-6.65f, 1.30f, 2.80f}, {0.30f, 0.24f, 0.30f}, {0.94f, 0.56f, 0.76f, 1.0f}); // Wig box
    m.add_cylinder_y({-7.90f, 1.06f, 3.55f}, 0.07f, 0.07f, 0.85f, 8, {0.95f, 0.95f, 0.92f, 1.0f});
    m.add_cylinder_y({-7.70f, 1.06f, 3.65f}, 0.07f, 0.07f, 0.78f, 8, {0.34f, 0.84f, 0.94f, 1.0f});

    // -------------------------------------------------------------------------
    // 2. MEGA EXHIBITION HALL ARCHITECTURE (84m wide x 73.5m deep x 14.5m tall!)
    // -------------------------------------------------------------------------
    const float x0 = -42.0f, x1 = 42.0f;
    const float z0 = 8.50f,  z1 = 82.00f;
    const float H  = 14.50f;

    // Main expo polished concrete slab
    m.add_quad({x0, 0.0f, z1}, {x1, 0.0f, z1}, {x1, 0.0f, z0}, {x0, 0.0f, z0}, floor_conc, 0.22f);

    // Distinct colored floor carpets & inlays for strong spatial wayfinding & visual rhythm
    // Central 8.2m Grand Promenade Red Carpet Runner with gold borders
    m.add_box({0.0f, 0.004f, 32.8f}, {4.10f, 0.004f, 24.1f}, carpet_red);
    m.add_box({-4.22f, 0.005f, 32.8f}, {0.14f, 0.004f, 24.1f}, carpet_gold);
    m.add_box({ 4.22f, 0.005f, 32.8f}, {0.14f, 0.004f, 24.1f}, carpet_gold);
    // West Commercial Zone floor inlay
    m.add_box({-23.0f, 0.003f, 38.0f}, {16.2f, 0.003f, 15.8f}, zone_comm);
    // East Artist Alley floor inlay
    m.add_box({ 23.0f, 0.003f, 38.0f}, {16.2f, 0.003f, 15.8f}, zone_doujin);
    // Center Stage & Photography Plaza glossy dark indigo apron
    m.add_box({0.0f, 0.004f, 68.5f}, {22.5f, 0.004f, 12.2f}, zone_stage);
    // West Food Court warm floor deck
    m.add_box({-33.5f, 0.003f, 68.0f}, {8.0f, 0.003f, 12.0f}, zone_food);

    // Floor-tape lane guides & directional wayfinding arrows across the main boulevards
    for (float az : {18.0f, 28.0f, 38.0f, 48.0f}) {
        add_floor_arrow(m, 0.0f, az, 0.0f, tape_gold, 1.35f);
    }
    add_floor_arrow(m, -8.0f, 22.8f, -kHalfPi, tape_cyan, 1.15f);
    add_floor_arrow(m,  8.0f, 22.8f,  kHalfPi, tape_pink, 1.15f);
    add_floor_arrow(m, -23.0f, 54.0f, 0.0f, tape_gold, 1.15f);
    add_floor_arrow(m,  23.0f, 54.0f, 0.0f, tape_cyan, 1.15f);
    // Cross-avenue safety stripes at z = 22.0m & z = 54.0m
    m.add_box({-23.0f, 0.006f, 22.0f}, {17.0f, 0.003f, 0.09f}, tape_cyan);
    m.add_box({ 23.0f, 0.006f, 22.0f}, {17.0f, 0.003f, 0.09f}, tape_pink);
    m.add_box({-23.0f, 0.006f, 54.0f}, {17.0f, 0.003f, 0.09f}, tape_gold);
    m.add_box({ 23.0f, 0.006f, 54.0f}, {17.0f, 0.003f, 0.09f}, tape_cyan);

    // Perimeter Walls (South split around the 15m Restroom Wing Portal, North, West, East)
    // South wall (z = 8.50)
    m.add_quad({x0, 0.0f, z0}, {-7.5f, 0.0f, z0}, {-7.5f, H, z0}, {x0, H, z0}, wall_light, 0.25f);
    m.add_quad({ 7.5f, 0.0f, z0}, {x1, 0.0f, z0}, {x1, H, z0}, { 7.5f, H, z0}, wall_light, 0.25f);
    m.add_quad({-7.5f, 4.5f, z0}, {7.5f, 4.5f, z0}, {7.5f, H, z0}, {-7.5f, H, z0}, wall_light, 0.25f);
    // North wall (z = 82.00)
    m.add_quad({x1, 0.0f, z1}, {x0, 0.0f, z1}, {x0, H, z1}, {x1, H, z1}, wall_light, 0.25f);
    // West & East walls
    m.add_quad({x0, 0.0f, z1}, {x0, 0.0f, z0}, {x0, H, z0}, {x0, H, z1}, wall_light, 0.25f);
    m.add_quad({x1, 0.0f, z0}, {x1, 0.0f, z1}, {x1, H, z1}, {x1, H, z0}, wall_light, 0.25f);

    // Architectural perimeter wainscoting, ribbed acoustic pilasters & upper clerestory daylight windows!
    for (float wz = 12.0f; wz <= 78.0f; wz += 6.0f) {
        m.add_box({x0 + 0.18f, H * 0.5f, wz}, {0.18f, H * 0.5f, 0.34f}, wall_rib);
        m.add_box({x1 - 0.18f, H * 0.5f, wz}, {0.18f, H * 0.5f, 0.34f}, wall_rib);
    }
    for (float wx = -36.0f; wx <= 36.0f; wx += 8.0f) {
        m.add_box({wx, H * 0.5f, z1 - 0.18f}, {0.34f, H * 0.5f, 0.18f}, wall_rib);
    }
    // Glowing upper clerestory window bands along West, East & South walls (y = 9.8..12.2m)
    m.add_box({x0 + 0.10f, 11.0f, 45.2f}, {0.06f, 1.10f, 34.0f}, sky_glow);
    m.add_box({x1 - 0.10f, 11.0f, 45.2f}, {0.06f, 1.10f, 34.0f}, sky_glow);
    m.add_box({-24.8f, 11.0f, z0 + 0.10f}, {15.5f, 1.10f, 0.06f}, sky_glow);
    m.add_box({ 24.8f, 11.0f, z0 + 0.10f}, {15.5f, 1.10f, 0.06f}, sky_glow);
    // Lower perimeter dado + glowing wayfinding stripe
    m.add_box({x0 + 0.08f, 1.10f, 45.2f}, {0.08f, 1.10f, 36.6f}, wall_dado);
    m.add_box({x1 - 0.08f, 1.10f, 45.2f}, {0.08f, 1.10f, 36.6f}, wall_dado);
    m.add_box({0.0f, 1.10f, z1 - 0.08f}, {41.9f, 1.10f, 0.08f}, wall_dado);

    // Emergency Fire-Exit Double Doors + Glowing Green EXIT Signs on West & East Walls
    for (float ez : {32.0f, 52.0f}) {
        m.add_box({x0 + 0.14f, 1.35f, ez}, {0.08f, 1.35f, 1.15f}, {0.26f, 0.34f, 0.30f, 1.0f});
        m.add_box({x0 + 0.22f, 2.95f, ez}, {0.08f, 0.22f, 0.65f}, exit_green);
        m.add_box({x1 - 0.14f, 1.35f, ez}, {0.08f, 1.35f, 1.15f}, {0.26f, 0.34f, 0.30f, 1.0f});
        m.add_box({x1 - 0.22f, 2.95f, ez}, {0.08f, 0.22f, 0.65f}, exit_green);
    }

    // Ceiling Deck + Bright Overhead Skylight Strips + Soaring Steel Warren Trusses + Catwalks!
    m.add_quad({x0, H, z0}, {x1, H, z0}, {x1, H, z1}, {x0, H, z1}, ceil_dark);
    for (float sx : {-22.0f, 0.0f, 22.0f}) {
        m.add_box({sx, H - 0.08f, 45.2f}, {3.2f, 0.08f, 32.0f}, sky_glow);
    }

    // 6 Giant 84m-Wide Steel Warren Roof Trusses (y = 12.2..14.3m)
    for (float tz : {14.0f, 26.0f, 38.0f, 50.0f, 62.0f, 74.0f}) {
        add_warren_truss_span(m, x0 + 0.4f, x1 - 0.4f, tz, 12.25f, 14.25f);
    }

    // Longitudinal Roof Purlins, Maintenance Catwalks (y = 11.4m) & High-Bay LED Light Rows!
    for (float px : {-28.0f, -14.0f, 14.0f, 28.0f}) {
        m.add_box({px, 12.10f, 45.2f}, {0.24f, 0.18f, 36.4f}, {0.30f, 0.35f, 0.44f, 1.0f});
    }
    // Two suspended maintenance catwalks with guardrails flanking the central promenade
    for (float cwx : {-9.5f, 9.5f}) {
        m.add_box({cwx, 11.40f, 45.2f}, {0.72f, 0.08f, 34.0f}, {0.28f, 0.32f, 0.38f, 1.0f});
        m.add_box({cwx - 0.68f, 12.02f, 45.2f}, {0.04f, 0.04f, 34.0f}, {0.86f, 0.72f, 0.22f, 1.0f});
        m.add_box({cwx + 0.68f, 12.02f, 45.2f}, {0.04f, 0.04f, 34.0f}, {0.86f, 0.72f, 0.22f, 1.0f});
    }
    // Rows of glowing high-bay industrial expo LED lamps hanging beneath the roof trusses
    for (float lz : {16.0f, 28.0f, 40.0f, 52.0f, 64.0f}) {
        for (float lx : {-32.0f, -18.0f, -6.0f, 6.0f, 18.0f, 32.0f}) {
            m.add_box({lx, 11.95f, lz}, {0.58f, 0.10f, 0.58f}, {0.22f, 0.26f, 0.32f, 1.0f});
            m.add_box({lx, 11.83f, lz}, {0.50f, 0.04f, 0.50f}, led_bright);
        }
    }

    // 14m-Grid Towering Steel I-Beam Columns (matching ExteriorVenueSpec obstacles 1:1!)
    for (float cz : {22.0f, 38.0f, 54.0f, 68.0f}) {
        for (float cx : {-28.0f, -14.0f, 14.0f, 28.0f}) {
            if (cz > 65.0f && std::fabs(cx) < 16.0f) continue;
            add_steel_column(m, cx, cz, H);
        }
    }

    // Subtle translucent daylight skylight shafts cascading down along the grand central promenade!
    const Vec4 shaft_col{0.84f, 0.94f, 1.00f, 0.075f};
    for (float sz : {20.0f, 34.0f, 48.0f}) {
        tr.add_quad({-2.2f, 14.2f, sz}, { 2.2f, 14.2f, sz},
                    { 4.4f,  0.4f, sz + 3.2f}, {-4.4f, 0.4f, sz + 3.2f}, shaft_col);
    }

    out_hall.local_aabb = Aabb3::from_mesh(m);
    out_hall.glossiness = 0.26f;
    out_hall.transparent = false;
    out_hall.textured = false;
}

} // namespace gp::app::comic_con
