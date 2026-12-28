// =============================================================================
// src/app/comic_con/comic_con_zones.cpp — Mega Comic-Con 5 Handcrafted Zones:
//   Zone 1 Grand Concourse, Zone 2W Commercial Booths (A1-A4), Zone 2E Artist
//   Alley (24 Doujin Tables B1-B6), Zone 3 Grand Center Stage & Photo Plaza,
//   Zone 4 Food Court / Vending Alley / Tired-Attendee Rest Wall, Translucent
//   Accents & Textured Signage Panels (v0.1.15.0)
// =============================================================================

#include "app/comic_con/comic_con_types.hpp"

#include <cmath>

namespace gp::app::comic_con {

namespace {

// Helper: emit one textured vertical/angled signage panel mapped to a sub-rectangle of our 1024x1024 atlas
// (u0, u1 in [0,1]; y_top_px < y_bot_px in top-down canvas pixels -> flipped cleanly to GL bottom-up V!)
inline void add_sign_quad(
    MeshData& m, Vec3 bl, Vec3 br, Vec3 tr, Vec3 tl,
    float x0_px, float y0_px, float x1_px, float y1_px,
    Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f})
{
    const float u0 = x0_px / 1024.0f;
    const float u1 = x1_px / 1024.0f;
    const float v_top = 1.0f - (y0_px / 1024.0f);
    const float v_bot = 1.0f - (y1_px / 1024.0f);
    const Vec3 n = normalize_safe(cross(br - bl, tl - bl), {0.0f, 0.0f, -1.0f});
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({bl, n, tint, {u0, v_bot}});
    m.vertices.push_back({br, n, tint, {u1, v_bot}});
    m.vertices.push_back({tr, n, tint, {u1, v_top}});
    m.vertices.push_back({tl, n, tint, {u0, v_top}});
    m.indices.push_back(base + 0u); m.indices.push_back(base + 1u); m.indices.push_back(base + 2u);
    m.indices.push_back(base + 0u); m.indices.push_back(base + 2u); m.indices.push_back(base + 3u);
}

inline void add_sign_box_front(
    MeshData& m, Vec3 center, float half_w, float half_h, float yaw,
    float x0_px, float y0_px, float x1_px, float y1_px)
{
    const Pose2D p{center, yaw};
    // Local front faces -Z: viewer looking along +Z has +X on screen-left and -X on screen-right!
    const Vec3 bl = p.to_world({ half_w, -half_h, 0.0f});
    const Vec3 br = p.to_world({-half_w, -half_h, 0.0f});
    const Vec3 tr = p.to_world({-half_w,  half_h, 0.0f});
    const Vec3 tl = p.to_world({ half_w,  half_h, 0.0f});
    add_sign_quad(m, bl, br, tr, tl, x0_px, y0_px, x1_px, y1_px);
}

inline void add_simple_seated_npc(
    MeshData& m, Vec3 pos, float yaw, Vec4 top_c, Vec4 bot_c, Vec4 hair_c, bool slumped = false)
{
    const Pose2D p{pos, yaw};
    const Vec4 skin{0.94f, 0.80f, 0.70f, 1.0f};
    const float torso_y = slumped ? 0.56f : 0.76f;
    const float head_y  = slumped ? 0.92f : 1.15f;
    // Seated thighs & shins
    m.add_box_pose(p, {-0.10f, 0.42f, 0.14f}, {0.075f, 0.075f, 0.22f}, bot_c);
    m.add_box_pose(p, { 0.10f, 0.42f, 0.14f}, {0.075f, 0.075f, 0.22f}, bot_c);
    m.add_box_pose(p, {-0.10f, 0.20f, 0.30f}, {0.068f, 0.20f, 0.072f}, bot_c);
    m.add_box_pose(p, { 0.10f, 0.20f, 0.30f}, {0.068f, 0.20f, 0.072f}, bot_c);
    // Torso & head
    m.add_box_pose(p, {0.0f, torso_y, 0.0f}, {0.19f, 0.24f, 0.12f}, top_c);
    m.add_box_pose(p, {0.0f, head_y, slumped ? 0.06f : 0.0f}, {0.12f, 0.13f, 0.12f}, skin);
    m.add_box_pose(p, {0.0f, head_y + 0.075f, slumped ? 0.05f : -0.01f}, {0.132f, 0.08f, 0.132f}, hair_c);
    m.add_box_pose(p, {-0.22f, torso_y - 0.02f, 0.10f}, {0.052f, 0.17f, 0.055f}, top_c);
    m.add_box_pose(p, { 0.22f, torso_y - 0.02f, 0.10f}, {0.052f, 0.17f, 0.055f}, top_c);
}

inline void add_photographer_npc(MeshData& m, Vec3 pos, float yaw, Vec4 jacket_c) {
    const Pose2D p{pos, yaw};
    const Vec4 skin{0.93f, 0.79f, 0.69f, 1.0f};
    const Vec4 dark{0.16f, 0.18f, 0.22f, 1.0f};
    m.add_box_pose(p, {-0.11f, 0.38f, 0.0f}, {0.08f, 0.38f, 0.09f}, dark);
    m.add_box_pose(p, { 0.11f, 0.38f, 0.0f}, {0.08f, 0.38f, 0.09f}, dark);
    m.add_box_pose(p, {0.0f, 0.96f, 0.02f}, {0.20f, 0.26f, 0.13f}, jacket_c);
    m.add_box_pose(p, {0.0f, 1.36f, 0.05f}, {0.12f, 0.13f, 0.12f}, skin);
    m.add_box_pose(p, {0.0f, 1.44f, 0.03f}, {0.13f, 0.075f, 0.13f}, {0.12f, 0.11f, 0.12f, 1.0f});
    // Raised arms holding a giant white telephoto DSLR lens!
    m.add_box_pose(p, {-0.18f, 1.16f, 0.18f}, {0.055f, 0.055f, 0.18f}, jacket_c);
    m.add_box_pose(p, { 0.18f, 1.16f, 0.18f}, {0.055f, 0.055f, 0.18f}, jacket_c);
    m.add_box_pose(p, {0.0f, 1.24f, 0.28f}, {0.10f, 0.08f, 0.07f}, dark);
    m.add_box_pose(p, {0.0f, 1.24f, 0.44f}, {0.055f, 0.055f, 0.15f}, {0.92f, 0.93f, 0.95f, 1.0f}); // White L-series lens!
    m.add_box_pose(p, {0.0f, 1.24f, 0.54f}, {0.058f, 0.058f, 0.025f}, {0.86f, 0.18f, 0.18f, 1.0f}); // Red lens ring!
}

// -----------------------------------------------------------------------------
// ZONE 1: Grand Concourse, Monumental Welcome Arch, Ticket Gates, Weapon Check,
//         Cosplay Luggage Lockers & Swag-Bag Tables
// -----------------------------------------------------------------------------
void build_zone1_concourse(MeshData& m, MeshData& sign_m) {
    const Vec4 truss_c{0.26f, 0.30f, 0.38f, 1.0f};
    const Vec4 steel_lt{0.72f, 0.77f, 0.84f, 1.0f};
    const Vec4 accent_c{0.18f, 0.82f, 0.98f, 1.0f};
    const Vec4 accent_m{0.98f, 0.30f, 0.68f, 1.0f};
    const Vec4 accent_g{0.98f, 0.80f, 0.18f, 1.0f};

    // 1. Monumental 12m Wide x 7.8m Tall Steel Box-Truss Welcome Arch (z = 14.5m)
    for (float sx : {-6.0f, 6.0f}) {
        m.add_box({sx, 0.35f, 14.5f}, {0.80f, 0.35f, 0.80f}, {0.18f, 0.22f, 0.30f, 1.0f});
        for (float ox : {-0.45f, 0.45f}) {
            for (float oz : {-0.45f, 0.45f}) {
                m.add_box({sx + ox, 4.10f, 14.5f + oz}, {0.07f, 3.65f, 0.07f}, truss_c);
            }
        }
        // Horizontal truss rungs & LED accent strips on piers
        for (float ry = 1.4f; ry <= 7.2f; ry += 1.15f) {
            m.add_box({sx, ry, 14.5f}, {0.50f, 0.06f, 0.50f}, steel_lt);
        }
        m.add_box({sx, 4.0f, 14.02f}, {0.12f, 3.1f, 0.05f}, (sx < 0.0f) ? accent_c : accent_m);
    }
    // Arch overhead header truss box + glowing banner backing
    m.add_box({0.0f, 7.35f, 14.5f}, {6.85f, 0.42f, 0.60f}, truss_c);
    m.add_box({0.0f, 6.25f, 14.5f}, {5.40f, 1.05f, 0.18f}, {0.14f, 0.18f, 0.32f, 1.0f});
    m.add_box({0.0f, 7.75f, 14.5f}, {6.85f, 0.08f, 0.62f}, accent_g);
    // Textured Welcome Banner proudly in front of BOTH sides of the 0.18m-halfZ Arch backing!
    add_sign_box_front(sign_m, {0.0f, 6.25f, 14.28f}, 5.25f, 0.98f, 0.0f, 0.0f, 348.0f, 512.0f, 532.0f);
    add_sign_box_front(sign_m, {0.0f, 6.25f, 14.72f}, 5.25f, 0.98f, kPi,  0.0f, 348.0f, 512.0f, 532.0f);

    // Festive colorful pennant bunting strung outward from the Welcome Arch!
    const Vec4 bunt[4] = {accent_c, accent_m, accent_g, {0.36f, 0.94f, 0.58f, 1.0f}};
    for (int i = 0; i < 12; ++i) {
        const float px = -18.0f + static_cast<float>(i) * 1.0f;
        const float py = 6.9f - 0.55f * std::sin((static_cast<float>(i) / 11.0f) * kPi);
        m.add_box({px, py, 14.5f}, {0.26f, 0.34f, 0.03f}, bunt[i % 4]);
        m.add_box({-px, py, 14.5f}, {0.26f, 0.34f, 0.03f}, bunt[(i + 2) % 4]);
    }

    // 2. Twin Illuminated Venue Map & Directory Kiosks (x = +-9.4, z = 12.6)
    for (float kx : {-9.40f, 9.40f}) {
        m.add_box({kx, 0.15f, 12.60f}, {0.78f, 0.15f, 0.42f}, truss_c);
        m.add_box({kx, 1.48f, 12.60f}, {0.82f, 1.18f, 0.16f}, {0.14f, 0.18f, 0.26f, 1.0f});
        m.add_box({kx, 2.70f, 12.60f}, {0.86f, 0.08f, 0.20f}, accent_c);
        add_sign_box_front(sign_m, {kx, 1.62f, 12.50f}, 0.74f, 0.62f, 0.0f, 0.0f, 532.0f, 512.0f, 696.0f);
        add_sign_box_front(sign_m, {kx, 1.62f, 12.70f}, 0.74f, 0.62f, kPi,  0.0f, 532.0f, 512.0f, 696.0f);
    }

    // 3. West Ticket Turnstile Gates & Zig-Zag Entry Queue (x in [-34.5, -18.5], z in [11.4, 16.4])
    for (int g = 0; g < 6; ++g) {
        const float gx = -33.2f + static_cast<float>(g) * 2.65f;
        m.add_box({gx, 0.54f, 13.8f}, {0.18f, 0.54f, 0.85f}, steel_lt);
        m.add_box({gx, 1.10f, 13.8f}, {0.20f, 0.05f, 0.88f}, {0.16f, 0.20f, 0.26f, 1.0f});
        // Glowing green ticket-scanner lens & red barrier flap
        m.add_box({gx, 1.13f, 13.15f}, {0.10f, 0.02f, 0.14f}, {0.18f, 0.96f, 0.46f, 1.0f});
        m.add_box({gx + 0.55f, 0.72f, 13.8f}, {0.42f, 0.18f, 0.04f}, {0.96f, 0.24f, 0.34f, 1.0f});
    }
    // Zig-zag retractable stanchion belts in front of ticket gates
    for (float sx = -33.8f; sx <= -19.0f; sx += 2.9f) {
        m.add_cylinder_y({sx, 0.0f, 11.6f}, 0.12f, 0.12f, 0.04f, 6, truss_c);
        m.add_cylinder_y({sx, 0.04f, 11.6f}, 0.03f, 0.03f, 0.90f, 6, steel_lt);
        m.add_cylinder_y({sx, 0.0f, 16.2f}, 0.12f, 0.12f, 0.04f, 6, truss_c);
        m.add_cylinder_y({sx, 0.04f, 16.2f}, 0.03f, 0.03f, 0.90f, 6, steel_lt);
    }
    m.add_box({-26.5f, 0.86f, 11.6f}, {7.4f, 0.035f, 0.015f}, accent_c);
    m.add_box({-26.5f, 0.86f, 16.2f}, {7.4f, 0.035f, 0.015f}, accent_m);

    // 4. Bag-Check & "Prop Weapon Inspection" Desk (x in [-15.5, -9.6], z in [17.8, 20.1])
    m.add_box({-12.55f, 0.50f, 18.95f}, {2.85f, 0.50f, 1.02f}, {0.22f, 0.26f, 0.34f, 1.0f});
    m.add_box({-12.55f, 1.02f, 18.95f}, {2.95f, 0.05f, 1.10f}, {0.88f, 0.86f, 0.80f, 1.0f});
    // Yellow 2.0m measuring strip + giant foam anime broadsword + magical wand + rubber stamp pad!
    m.add_box({-12.55f, 1.055f, 18.55f}, {1.80f, 0.008f, 0.10f}, accent_g);
    m.add_box({-13.40f, 1.09f, 19.10f}, {0.92f, 0.03f, 0.12f}, {0.74f, 0.80f, 0.88f, 1.0f}); // Giant foam blade
    m.add_box({-14.35f, 1.09f, 19.10f}, {0.06f, 0.04f, 0.24f}, accent_g); // Crossguard
    m.add_box({-11.20f, 1.09f, 19.15f}, {0.52f, 0.025f, 0.03f}, accent_m); // Magical staff
    m.add_box({-10.65f, 1.12f, 19.15f}, {0.11f, 0.11f, 0.04f}, accent_g); // Star head
    m.add_box({-10.40f, 1.10f, 18.55f}, {0.22f, 0.07f, 0.16f}, {0.18f, 0.62f, 0.34f, 1.0f}); // "PASSED" Tray
    // Overhead Prop Weapon Inspection Banner Frame
    m.add_box({-15.2f, 1.85f, 19.8f}, {0.07f, 1.85f, 0.07f}, truss_c);
    m.add_box({ -9.9f, 1.85f, 19.8f}, {0.07f, 1.85f, 0.07f}, truss_c);
    m.add_box({-12.55f, 3.15f, 19.8f}, {2.80f, 0.56f, 0.10f}, {0.18f, 0.18f, 0.22f, 1.0f});
    add_sign_box_front(sign_m, {-12.55f, 3.15f, 19.73f}, 2.70f, 0.50f, 0.0f, 512.0f, 532.0f, 1024.0f, 696.0f);
    // Security staffer seated behind inspection desk
    add_simple_seated_npc(m, {-13.5f, 0.0f, 20.1f}, kPi, {0.18f, 0.26f, 0.44f, 1.0f}, {0.14f, 0.16f, 0.22f, 1.0f}, {0.16f, 0.14f, 0.14f, 1.0f});

    // 5. East Cosplay Luggage Locker Bank (x in [15.0, 30.0], z in [8.6, 10.6])
    const Vec4 lk_cols[4] = {
        {0.26f, 0.64f, 0.90f, 1.0f},
        {0.94f, 0.48f, 0.62f, 1.0f},
        {0.34f, 0.78f, 0.56f, 1.0f},
        {0.96f, 0.78f, 0.28f, 1.0f}
    };
    m.add_box({22.5f, 1.10f, 9.30f}, {7.45f, 1.10f, 0.62f}, {0.26f, 0.30f, 0.36f, 1.0f});
    for (int i = 0; i < 18; ++i) {
        const float lx = 15.55f + static_cast<float>(i) * 0.81f;
        m.add_box({lx, 0.58f, 9.96f}, {0.36f, 0.48f, 0.04f}, lk_cols[i % 4]);
        m.add_box({lx, 1.64f, 9.96f}, {0.36f, 0.48f, 0.04f}, lk_cols[(i + 2) % 4]);
        m.add_box({lx + 0.24f, 0.58f, 10.01f}, {0.03f, 0.10f, 0.03f}, steel_lt);
        m.add_box({lx + 0.24f, 1.64f, 10.01f}, {0.03f, 0.10f, 0.03f}, steel_lt);
    }
    // Parked rolling suitcases & cosplay wig cases in front of lockers
    m.add_box({17.2f, 0.38f, 10.35f}, {0.26f, 0.36f, 0.18f}, {0.92f, 0.28f, 0.36f, 1.0f});
    m.add_box({21.4f, 0.40f, 10.35f}, {0.28f, 0.38f, 0.20f}, {0.22f, 0.72f, 0.94f, 1.0f});
    m.add_box({26.8f, 0.36f, 10.35f}, {0.24f, 0.34f, 0.18f}, {0.96f, 0.80f, 0.22f, 1.0f});

    // 6. East Freebie / Swag-Bag Distribution Tables (x in [16.5, 28.5], z in [16.8, 19.2])
    m.add_box({22.5f, 0.45f, 18.0f}, {5.90f, 0.45f, 1.05f}, {0.22f, 0.46f, 0.78f, 1.0f}); // Blue draped tablecloth
    m.add_box({22.5f, 0.92f, 18.0f}, {5.98f, 0.04f, 1.12f}, {0.95f, 0.96f, 0.98f, 1.0f});
    // Stacks of colorful swag tote bags, flyers & lanyard boxes on the table!
    for (int i = 0; i < 8; ++i) {
        const float tx = 17.5f + static_cast<float>(i) * 1.42f;
        m.add_box({tx, 1.06f, 17.85f}, {0.32f, 0.12f, 0.24f}, lk_cols[i % 4]);
        m.add_box({tx + 0.18f, 1.00f, 18.30f}, {0.24f, 0.06f, 0.18f}, {0.98f, 0.96f, 0.90f, 1.0f});
    }
}

// -----------------------------------------------------------------------------
// ZONE 2W: West Commercial Exhibition Hall (A1 Mecha Pavilion, A2 Gacha Corner,
//          A3 Indie Game Demo Island, A4 Maid-Cafe & Energy Sponsor Stall)
// -----------------------------------------------------------------------------
void build_zone2_commercial(MeshData& m, MeshData& tr, MeshData& sign_m) {
    const Vec4 truss_bk{0.14f, 0.16f, 0.22f, 1.0f};
    const Vec4 chrome{0.78f, 0.82f, 0.88f, 1.0f};
    const Vec4 cyan{0.18f, 0.88f, 0.98f, 1.0f};
    const Vec4 pink{1.00f, 0.40f, 0.72f, 1.0f};
    const Vec4 gold{0.98f, 0.82f, 0.22f, 1.0f};
    const Vec4 lime{0.42f, 0.96f, 0.34f, 1.0f};
    const Vec4 glass{0.76f, 0.94f, 1.00f, 0.24f};

    // --- A1: Mecha & Figure Display Pavilion (x in [-35.2, -24.8], z in [25.4, 34.6]) ---
    m.add_box({-30.0f, 0.12f, 30.0f}, {5.15f, 0.12f, 4.55f}, {0.16f, 0.20f, 0.28f, 1.0f}); // Glossy booth platform
    m.add_box({-30.0f, 0.25f, 30.0f}, {5.20f, 0.03f, 4.60f}, cyan);
    // Tall black steel truss pavilion frame (4.8m high) + illuminated backwall
    for (float px : {-34.8f, -25.2f}) {
        for (float pz : {25.8f, 34.2f}) {
            m.add_box({px, 2.50f, pz}, {0.22f, 2.38f, 0.22f}, truss_bk);
        }
    }
    m.add_box({-30.0f, 4.65f, 25.8f}, {5.0f, 0.24f, 0.24f}, truss_bk);
    m.add_box({-30.0f, 4.65f, 34.2f}, {5.0f, 0.24f, 0.24f}, truss_bk);
    m.add_box({-34.8f, 4.65f, 30.0f}, {0.24f, 0.24f, 4.4f}, truss_bk);
    m.add_box({-25.2f, 4.65f, 30.0f}, {0.24f, 0.24f, 4.4f}, truss_bk);
    // Giant Mecha Backwall + Poster
    m.add_box({-34.4f, 2.45f, 30.0f}, {0.16f, 2.15f, 4.10f}, {0.12f, 0.18f, 0.30f, 1.0f});
    add_sign_box_front(sign_m, {-34.20f, 2.90f, 30.0f}, 3.60f, 1.35f, -kHalfPi, 0.0f, 860.0f, 340.0f, 1024.0f);
    // 4 Illuminated Display Pedestals with Stylized Mecha / Figure Statues inside Glass Vitrines!
    const Vec4 fig_cols[4] = {
        {0.92f, 0.22f, 0.28f, 1.0f}, // Crimson Mecha
        {0.96f, 0.96f, 0.98f, 1.0f}, // White/Blue Gundam-style Mecha
        {0.98f, 0.78f, 0.22f, 1.0f}, // Golden Knight Figure
        {0.28f, 0.86f, 0.98f, 1.0f}  // Cyan Cyber Valkyrie
    };
    const float vpos[4][2] = {{-31.6f, 27.6f}, {-27.6f, 27.6f}, {-31.6f, 32.4f}, {-27.6f, 32.4f}};
    for (int vi = 0; vi < 4; ++vi) {
        const float vx = vpos[vi][0], vz = vpos[vi][1];
        m.add_box({vx, 0.62f, vz}, {0.72f, 0.50f, 0.72f}, {0.20f, 0.24f, 0.32f, 1.0f});
        m.add_box({vx, 1.14f, vz}, {0.68f, 0.04f, 0.68f}, cyan); // Illuminated pedestal deck!
        // Sculpted low-poly Mecha / Chibi Figurine silhouette standing on pedestal
        m.add_box({vx - 0.16f, 1.48f, vz}, {0.10f, 0.32f, 0.12f}, fig_cols[vi]);
        m.add_box({vx + 0.16f, 1.48f, vz}, {0.10f, 0.32f, 0.12f}, fig_cols[vi]);
        m.add_box({vx, 1.98f, vz}, {0.26f, 0.28f, 0.18f}, fig_cols[vi]);
        m.add_box({vx - 0.34f, 2.08f, vz}, {0.14f, 0.16f, 0.16f}, gold); // Mecha shoulder pauldron L
        m.add_box({vx + 0.34f, 2.08f, vz}, {0.14f, 0.16f, 0.16f}, gold); // Mecha shoulder pauldron R
        m.add_box({vx, 2.40f, vz}, {0.15f, 0.15f, 0.15f}, fig_cols[vi]);
        m.add_box({vx, 2.52f, vz + 0.12f}, {0.22f, 0.04f, 0.04f}, gold); // V-Fin antenna!
        m.add_box({vx, 2.15f, vz - 0.24f}, {0.58f, 0.22f, 0.04f}, cyan); // Mecha booster wings!
        // Translucent glass vitrine cube around each figure (Chunk 6!)
        tr.add_box({vx, 1.96f, vz}, {0.70f, 0.80f, 0.70f}, glass);
        m.add_box({vx, 2.78f, vz}, {0.72f, 0.05f, 0.72f}, truss_bk);
    }
    // 2 Oversized Character Cardboard Standees flanking pavilion front
    for (float sz : {26.6f, 33.4f}) {
        m.add_box({-25.6f, 1.25f, sz}, {0.06f, 1.12f, 0.58f}, (sz < 30.0f) ? pink : cyan);
        m.add_box({-25.85f, 0.60f, sz}, {0.25f, 0.58f, 0.06f}, {0.78f, 0.74f, 0.66f, 1.0f}); // Easel back
    }

    // --- A2: Gacha / Capsule-Machine Corner (x in [-20.4, -9.6], z in [25.4, 34.6]) ---
    m.add_box({-15.0f, 0.08f, 30.0f}, {5.35f, 0.08f, 4.55f}, {0.94f, 0.92f, 0.86f, 1.0f});
    const Vec4 gacha_c[6] = {
        {0.96f, 0.28f, 0.34f, 1.0f}, {0.98f, 0.78f, 0.18f, 1.0f},
        {0.22f, 0.82f, 0.98f, 1.0f}, {0.98f, 0.42f, 0.76f, 1.0f},
        {0.42f, 0.88f, 0.44f, 1.0f}, {0.64f, 0.42f, 0.96f, 1.0f}
    };
    // 12 Dual-Tier Gacha Capsule Machines (2 back-to-back rows of 6!)
    for (int row = 0; row < 2; ++row) {
        const float gz = (row == 0) ? 27.6f : 32.4f;
        for (int i = 0; i < 6; ++i) {
            const float gx = -19.2f + static_cast<float>(i) * 1.45f;
            const Vec4 gc = gacha_c[(i + row * 2) % 6];
            // Lower base & coin mech
            m.add_box({gx, 0.52f, gz}, {0.56f, 0.44f, 0.56f}, gc);
            m.add_box({gx, 1.04f, gz}, {0.52f, 0.10f, 0.52f}, {0.96f, 0.97f, 0.98f, 1.0f});
            // Visible multicolored capsule balls heaped inside the gacha window!
            for (int b = 0; b < 5; ++b) {
                const float bx = gx + ((b % 3) - 1) * 0.16f;
                const float by = 1.24f + (b / 3) * 0.18f;
                const float bz = gz + ((b % 2) ? 0.10f : -0.10f);
                m.add_ellipsoid({bx, by, bz}, {0.10f, 0.10f, 0.10f}, 4, 6, gacha_c[(i + b) % 6]);
            }
            // Translucent acrylic capsule hopper box + bright cap
            tr.add_box({gx, 1.48f, gz}, {0.48f, 0.36f, 0.48f}, glass);
            m.add_box({gx, 1.88f, gz}, {0.54f, 0.08f, 0.54f}, gc);
            // Chrome turn-crank handle
            m.add_box({gx, 0.72f, gz + (row == 0 ? -0.60f : 0.60f)}, {0.12f, 0.12f, 0.06f}, chrome);
        }
    }
    // Gacha Coin-Changer & Prize Counter on east end (holding expo_gacha_elixir!)
    m.add_box({-10.3f, 0.52f, 30.0f}, {0.72f, 0.48f, 2.40f}, {0.98f, 0.82f, 0.22f, 1.0f});
    m.add_box({-10.3f, 1.02f, 30.0f}, {0.78f, 0.04f, 2.48f}, {0.98f, 0.98f, 0.98f, 1.0f});
    // Festive balloon cluster floating over Gacha corner
    for (int bi = 0; bi < 5; ++bi) {
        const float ang = static_cast<float>(bi) * (kTwoPi / 5.0f);
        m.add_ellipsoid({-15.0f + std::cos(ang) * 0.65f, 3.65f + (bi % 2) * 0.32f, 30.0f + std::sin(ang) * 0.65f},
                        {0.34f, 0.42f, 0.34f}, 5, 8, gacha_c[bi]);
    }

    // --- A3: Indie Game Demo Island (x in [-35.2, -24.8], z in [40.4, 50.6]) ---
    m.add_box({-30.0f, 0.10f, 45.5f}, {5.15f, 0.10f, 5.05f}, {0.14f, 0.12f, 0.24f, 1.0f});
    m.add_box({-30.0f, 0.22f, 45.5f}, {5.20f, 0.03f, 5.10f}, lime);
    // Central glowing server monolith + 8 angled demo kiosk desks + glowing pixel-art monitors + stools!
    m.add_box({-30.0f, 1.75f, 45.5f}, {1.20f, 1.65f, 1.20f}, {0.18f, 0.16f, 0.30f, 1.0f});
    add_sign_box_front(sign_m, {-28.76f, 2.35f, 45.5f}, 1.10f, 0.56f, -kHalfPi, 340.0f, 860.0f, 682.0f, 1024.0f);
    add_sign_box_front(sign_m, {-30.00f, 2.35f, 44.26f}, 1.10f, 0.56f, 0.0f,     340.0f, 860.0f, 682.0f, 1024.0f);
    for (int side = 0; side < 2; ++side) {
        const float dx = (side == 0) ? -32.6f : -27.4f;
        for (int k = 0; k < 4; ++k) {
            const float dz = 42.0f + static_cast<float>(k) * 2.30f;
            m.add_box({dx, 0.46f, dz}, {0.72f, 0.44f, 0.86f}, {0.22f, 0.24f, 0.34f, 1.0f});
            m.add_box({dx, 0.92f, dz}, {0.76f, 0.04f, 0.90f}, {0.14f, 0.16f, 0.22f, 1.0f});
            // Glowing monitor screen + neon pixel accent!
            const float mx = dx + (side == 0 ? 0.22f : -0.22f);
            m.add_box({mx, 1.32f, dz}, {0.06f, 0.30f, 0.54f}, {0.12f, 0.14f, 0.18f, 1.0f});
            m.add_box({mx + (side == 0 ? -0.04f : 0.04f), 1.32f, dz}, {0.02f, 0.25f, 0.48f},
                      (k % 2 == 0) ? cyan : lime);
            // Arcade stool
            const float sx = dx + (side == 0 ? -1.15f : 1.15f);
            m.add_cylinder_y({sx, 0.10f, dz}, 0.18f, 0.18f, 0.42f, 8, {0.28f, 0.30f, 0.38f, 1.0f});
            m.add_cylinder_y({sx, 0.52f, dz}, 0.24f, 0.24f, 0.07f, 8, (k % 2 == 0) ? pink : gold);
        }
    }
    // Floating illuminated neon overhead halo ring above Indie Playground
    for (int r = 0; r < 4; ++r) {
        const float ang = static_cast<float>(r) * kHalfPi;
        m.add_box({-30.0f + std::cos(ang) * 3.8f, 3.85f, 45.5f + std::sin(ang) * 3.8f},
                  {(r % 2 == 0) ? 0.18f : 3.9f, 0.20f, (r % 2 == 0) ? 3.9f : 0.18f}, lime);
    }

    // --- A4: Maid-Cafe & Energy Sponsor Pop-Up Stall (x in [-19.6, -9.0], z in [40.4, 49.6]) ---
    m.add_box({-14.3f, 0.08f, 45.0f}, {5.25f, 0.08f, 4.55f}, {1.00f, 0.92f, 0.95f, 1.0f});
    // Pink & cream striped pop-up awning canopy (4 corner posts + striped roof)
    for (float px : {-19.2f, -9.4f}) {
        for (float pz : {40.8f, 49.2f}) {
            m.add_cylinder_y({px, 0.16f, pz}, 0.11f, 0.11f, 3.15f, 8, {0.98f, 0.96f, 0.97f, 1.0f});
        }
    }
    for (int st = 0; st < 10; ++st) {
        const float sz = 40.9f + static_cast<float>(st) * 0.90f;
        m.add_box({-14.3f, 3.40f, sz}, {5.25f, 0.16f, 0.44f},
                  (st % 2 == 0) ? pink : Vec4{1.00f, 0.97f, 0.95f, 1.0f});
    }
    // Serving counter along east side (where Big Bro Sakura & expo_moe_energy sit!)
    m.add_box({-10.1f, 0.54f, 45.0f}, {0.95f, 0.48f, 4.10f}, {1.00f, 0.72f, 0.84f, 1.0f});
    m.add_box({-10.1f, 1.04f, 45.0f}, {1.05f, 0.04f, 4.20f}, {1.00f, 0.99f, 0.98f, 1.0f});
    // Stacks of pink & cyan sponsor energy-drink cans & cute dessert display dome
    for (int ci = 0; ci < 6; ++ci) {
        m.add_cylinder_y({-9.8f, 1.08f, 46.0f + static_cast<float>(ci) * 0.36f}, 0.08f, 0.08f, 0.24f, 8,
                         (ci % 2 == 0) ? pink : cyan);
    }
    m.add_cylinder_y({-10.0f, 1.08f, 41.8f}, 0.34f, 0.34f, 0.06f, 10, gold);
    tr.add_ellipsoid({-10.0f, 1.24f, 41.8f}, {0.32f, 0.24f, 0.32f}, 6, 10, glass);
    // Backwall & textured Maid-Cafe Menu Board!
    m.add_box({-19.0f, 1.75f, 45.0f}, {0.16f, 1.60f, 4.10f}, {1.00f, 0.84f, 0.90f, 1.0f});
    add_sign_box_front(sign_m, {-18.78f, 2.25f, 45.0f}, 2.40f, 1.05f, -kHalfPi, 512.0f, 696.0f, 768.0f, 860.0f);
    // Overhead A4 front sign mounted cleanly in front of the awning fascia (zero roof clipping!)
    m.add_box({-9.02f, 3.68f, 45.0f}, {0.08f, 0.64f, 2.22f}, {0.98f, 0.92f, 0.96f, 1.0f});
    add_sign_box_front(sign_m, {-8.90f, 3.68f, 45.0f}, 2.12f, 0.58f, -kHalfPi, 512.0f, 696.0f, 768.0f, 860.0f);
}

// -----------------------------------------------------------------------------
// ZONE 2E: East Artist Alley / Doujin Rows (B1-B6 = 24 Handcrafted Booths!)
// -----------------------------------------------------------------------------
void build_zone2_artist_alley(MeshData& m, MeshData& sign_m) {
    const Vec4 cloth_pal[8] = {
        {0.18f, 0.28f, 0.52f, 1.0f}, {0.78f, 0.24f, 0.42f, 1.0f},
        {0.22f, 0.58f, 0.52f, 1.0f}, {0.82f, 0.56f, 0.18f, 1.0f},
        {0.44f, 0.24f, 0.62f, 1.0f}, {0.72f, 0.22f, 0.24f, 1.0f},
        {0.24f, 0.44f, 0.68f, 1.0f}, {0.88f, 0.82f, 0.72f, 1.0f}
    };
    const Vec4 book_pal[6] = {
        {0.98f, 0.44f, 0.62f, 1.0f}, {0.32f, 0.78f, 0.98f, 1.0f},
        {0.98f, 0.84f, 0.24f, 1.0f}, {0.48f, 0.90f, 0.56f, 1.0f},
        {0.78f, 0.48f, 0.98f, 1.0f}, {0.98f, 0.96f, 0.92f, 1.0f}
    };
    const Vec4 crate_c{0.72f, 0.56f, 0.36f, 1.0f};
    const Vec4 metal_c{0.76f, 0.80f, 0.84f, 1.0f};
    const Vec4 chair_c{0.24f, 0.26f, 0.32f, 1.0f};

    const float block_xs[2] = {14.20f, 30.00f};
    const float block_zs[3] = {27.80f, 37.80f, 47.80f};
    int booth_id = 0;

    for (int bz_i = 0; bz_i < 3; ++bz_i) {
        for (int bx_i = 0; bx_i < 2; ++bx_i) {
            const float cx = block_xs[bx_i];
            const float cz = block_zs[bz_i];

            // Central spine partition divider between back-to-back doujin tables + hanging circle banner posts
            m.add_box({cx, 1.25f, cz}, {5.25f, 1.25f, 0.08f}, {0.90f, 0.90f, 0.92f, 1.0f});
            for (float px : {cx - 5.2f, cx, cx + 5.2f}) {
                m.add_box({px, 1.50f, cz}, {0.07f, 1.50f, 0.12f}, metal_c);
            }

            // 4 individual handcrafted booths per block (2 on south face, 2 on north face)
            for (int side = -1; side <= 1; side += 2) {
                const float tz = cz + static_cast<float>(side) * 1.75f;
                for (int sub = -1; sub <= 1; sub += 2) {
                    const float tx = cx + static_cast<float>(sub) * 2.55f;
                    const Vec4 cloth = cloth_pal[booth_id % 8];
                    const Vec4 bcolA = book_pal[booth_id % 6];
                    const Vec4 bcolB = book_pal[(booth_id + 2) % 6];
                    const Vec4 bcolC = book_pal[(booth_id + 4) % 6];

                    // Draped folding booth table
                    m.add_box({tx, 0.40f, tz}, {2.25f, 0.40f, 0.48f}, cloth);
                    m.add_box({tx, 0.81f, tz}, {2.30f, 0.025f, 0.52f}, {0.96f, 0.95f, 0.93f, 1.0f});

                    // Cardboard stock crates tucked behind/underneath table
                    m.add_box({tx - 0.65f, 0.22f, tz - static_cast<float>(side) * 0.45f}, {0.34f, 0.22f, 0.26f}, crate_c);
                    m.add_box({tx + 0.55f, 0.22f, tz - static_cast<float>(side) * 0.45f}, {0.28f, 0.22f, 0.24f}, crate_c);

                    // Stacked Doujin Artbooks (同人本) + angled display stands
                    m.add_box({tx - 1.45f, 0.90f, tz}, {0.22f, 0.08f, 0.28f}, bcolA);
                    m.add_box({tx - 0.88f, 0.92f, tz}, {0.22f, 0.10f, 0.28f}, bcolB);
                    m.add_box({tx - 0.30f, 0.89f, tz}, {0.22f, 0.06f, 0.28f}, bcolC);
                    // Mini triangular price card
                    m.add_box({tx - 1.45f, 1.04f, tz + static_cast<float>(side) * 0.22f}, {0.14f, 0.08f, 0.03f}, {1.0f, 0.98f, 0.86f, 1.0f});

                    // Upright Wire-Grid Pegboard with colorful Acrylic Keychains & Round Badges (吧唧)!
                    const float pgz = tz - static_cast<float>(side) * 0.22f;
                    m.add_box({tx + 0.85f, 1.32f, pgz}, {0.72f, 0.50f, 0.03f}, metal_c);
                    for (int kr = 0; kr < 2; ++kr) {
                        for (int kc = 0; kc < 4; ++kc) {
                            const float kx = tx + 0.36f + static_cast<float>(kc) * 0.32f;
                            const float ky = 1.12f + static_cast<float>(kr) * 0.34f;
                            m.add_box({kx, ky, pgz + static_cast<float>(side) * 0.03f},
                                      {0.09f, 0.11f, 0.02f}, book_pal[(booth_id + kr * 3 + kc) % 6]);
                        }
                    }

                    // Roll-up vertical Circle Banner Standee (易拉宝) beside alternating booths
                    if (booth_id % 3 == 0) {
                        const float rx = tx + static_cast<float>(sub) * 2.02f;
                        m.add_box({rx, 1.25f, cz + static_cast<float>(side) * 0.30f}, {0.42f, 1.18f, 0.04f}, bcolA);
                        m.add_box({rx, 2.38f, cz + static_cast<float>(side) * 0.30f}, {0.46f, 0.06f, 0.06f}, metal_c);
                    }

                    // Partition Backwall Doujin Art Posters, Circle Header Strip & Mini Tote Bags (zero bare white gaps!)
                    const float pface_z = cz + static_cast<float>(side) * 0.105f;
                    m.add_box({tx, 2.26f, pface_z}, {1.85f, 0.14f, 0.025f}, cloth); // Colored circle header strip
                    m.add_box({tx - 1.15f, 1.62f, pface_z}, {0.46f, 0.38f, 0.020f}, bcolB); // Framed doujin poster L
                    m.add_box({tx - 1.15f, 1.62f, pface_z + static_cast<float>(side) * 0.015f}, {0.36f, 0.28f, 0.012f}, bcolC);
                    m.add_box({tx + 0.05f, 1.68f, pface_z}, {0.34f, 0.42f, 0.020f}, bcolA); // Framed anime print M
                    m.add_box({tx + 1.15f, 1.65f, pface_z}, {0.42f, 0.34f, 0.020f}, bcolC); // Circle price sheet R

                    // Folding artist chair behind table (+ seated doujin artist NPC on 1/2 of booths!)
                    const float chz = cz + static_cast<float>(side) * 0.85f;
                    m.add_box({tx, 0.42f, chz}, {0.22f, 0.04f, 0.22f}, chair_c);
                    m.add_box({tx, 0.68f, chz - static_cast<float>(side) * 0.20f}, {0.22f, 0.24f, 0.04f}, chair_c);
                    if (booth_id % 2 == 1) {
                        add_simple_seated_npc(m, {tx, 0.0f, chz}, (side > 0) ? 0.0f : kPi,
                                              bcolB, chair_c, {0.22f, 0.16f, 0.18f, 1.0f}, false);
                    }

                    ++booth_id;
                }
            }
        }
    }

    // Feature Stamp-Rally Poster Wall on the west end of B3 facing central promenade!
    add_sign_box_front(sign_m, {8.75f, 1.65f, 37.80f}, 1.55f, 0.82f, kHalfPi, 682.0f, 860.0f, 1024.0f, 1024.0f);
}

// -----------------------------------------------------------------------------
// ZONE 3: Grand Center Stage, Overhead Steel Lighting Truss, Line-Array Speakers,
//         Crowd Barriers & Photography Plaza (Tripods, Softboxes, Reflectors)
// -----------------------------------------------------------------------------
void build_zone3_stage_and_photo(MeshData& m, MeshData& tr, MeshData& sign_m) {
    const Vec4 stage_dk{0.12f, 0.14f, 0.22f, 1.0f};
    const Vec4 truss_c{0.28f, 0.32f, 0.40f, 1.0f};
    const Vec4 spk_c{0.16f, 0.17f, 0.20f, 1.0f};
    const Vec4 chrome{0.78f, 0.82f, 0.88f, 1.0f};
    const Vec4 cyan{0.20f, 0.90f, 1.00f, 1.0f};
    const Vec4 pink{1.00f, 0.30f, 0.72f, 1.0f};
    const Vec4 gold{1.00f, 0.84f, 0.22f, 1.0f};

    // 1. Elevated 30m x 11.5m Main Stage Deck (y = 1.45m) + Glowing Lip Strip + Side Stairs
    m.add_box({0.0f, 0.72f, 74.7f}, {15.0f, 0.72f, 5.75f}, stage_dk);
    m.add_box({0.0f, 1.46f, 68.92f}, {15.05f, 0.08f, 0.08f}, cyan);
    m.add_box({0.0f, 0.06f, 68.92f}, {15.05f, 0.06f, 0.08f}, pink);
    // Side stage staircases (5 risers each)
    for (float sgn : {-1.0f, 1.0f}) {
        for (int step = 0; step < 5; ++step) {
            const float sy = 0.145f + static_cast<float>(step) * 0.29f;
            const float sx = sgn * (15.35f + static_cast<float>(4 - step) * 0.32f);
            m.add_box({sx, sy * 0.5f, 73.5f}, {0.18f, sy * 0.5f, 1.45f}, {0.22f, 0.25f, 0.32f, 1.0f});
        }
    }

    // 2. Giant Framed LED Backdrop Screen (18m wide x 6.8m tall, y = 2.0..8.8m, z = 79.2m)
    m.add_box({0.0f, 5.40f, 79.55f}, {9.45f, 3.65f, 0.32f}, {0.10f, 0.12f, 0.18f, 1.0f});
    m.add_box({0.0f, 9.10f, 79.55f}, {9.55f, 0.10f, 0.36f}, cyan);
    m.add_box({0.0f, 1.72f, 79.55f}, {9.55f, 0.10f, 0.36f}, pink);
    // Textured Giant LED Screen (Panel 0: 0..1024, 0..348!)
    add_sign_box_front(sign_m, {0.0f, 5.40f, 79.20f}, 9.10f, 3.40f, 0.0f, 0.0f, 0.0f, 1024.0f, 348.0f);

    // 3. Overhead Steel Box-Truss Stage Lighting Rig (y = 9.6m) + 10 Stage Spotlights & Beams!
    for (float tx : {-14.2f, 14.2f}) {
        for (float tz : {69.5f, 79.2f}) {
            m.add_box({tx, 5.65f, tz}, {0.32f, 4.20f, 0.32f}, truss_c);
        }
    }
    m.add_box({0.0f, 9.65f, 69.5f}, {14.6f, 0.32f, 0.32f}, truss_c);
    m.add_box({0.0f, 9.65f, 79.2f}, {14.6f, 0.32f, 0.32f}, truss_c);
    m.add_box({-14.2f, 9.65f, 74.35f}, {0.32f, 0.32f, 5.0f}, truss_c);
    m.add_box({ 14.2f, 9.65f, 74.35f}, {0.32f, 0.32f, 5.0f}, truss_c);

    const Vec4 spot_cols[3] = {cyan, pink, gold};
    for (int si = 0; si < 9; ++si) {
        const float sx = -12.0f + static_cast<float>(si) * 3.0f;
        const Vec4 sc = spot_cols[si % 3];
        m.add_box({sx, 9.18f, 69.5f}, {0.24f, 0.24f, 0.26f}, spk_c);
        m.add_box({sx, 8.92f, 69.4f}, {0.20f, 0.05f, 0.20f}, sc);
        // Translucent volumetric stage spotlight cone angling down onto stage deck! (Chunk 6)
        const Vec4 beam{sc.x, sc.y, sc.z, 0.13f};
        const float aim_x = sx * 0.65f;
        tr.add_quad({sx - 0.18f, 8.90f, 69.5f}, {sx + 0.18f, 8.90f, 69.5f},
                    {aim_x + 1.55f, 1.50f, 74.0f}, {aim_x - 1.55f, 1.50f, 74.0f}, beam);
    }

    // 4. Twin 8.5m Tall Line-Array Speaker Towers + 6 Front Wedge Stage Monitors
    for (float sgn : {-1.0f, 1.0f}) {
        const float sx = sgn * 16.9f;
        m.add_box({sx, 1.40f, 71.0f}, {1.15f, 1.40f, 1.25f}, spk_c); // Subwoofers base
        m.add_box({sx, 4.90f, 71.0f}, {0.18f, 3.60f, 0.18f}, truss_c); // Rigging mast
        for (int k = 0; k < 6; ++k) {
            const float ky = 4.20f + static_cast<float>(k) * 0.68f;
            m.add_box({sx, ky, 70.65f}, {0.95f, 0.26f, 0.56f}, spk_c);
            m.add_box({sx, ky, 70.06f}, {0.86f, 0.20f, 0.04f}, {0.28f, 0.30f, 0.36f, 1.0f});
        }
    }
    for (int wm = -2; wm <= 2; ++wm) {
        m.add_box({static_cast<float>(wm) * 4.2f, 1.66f, 69.55f}, {0.42f, 0.18f, 0.28f}, spk_c);
    }

    // 5. Front Crowd Barriers (z = 66.15m, split cleanly with a center gap for stage idol view!)
    for (float sgn : {-1.0f, 1.0f}) {
        for (int bi = 0; bi < 6; ++bi) {
            const float bx = sgn * (3.2f + static_cast<float>(bi) * 1.95f);
            m.add_box({bx, 0.58f, 66.15f}, {0.92f, 0.58f, 0.06f}, chrome);
            m.add_box({bx, 0.04f, 66.15f}, {0.92f, 0.04f, 0.34f}, truss_c);
        }
    }

    // 6. Coser Photography Plaza: Circular Floor Photo Ring, Softbox Umbrellas, Reflectors & Photographers!
    m.add_cylinder_y({0.0f, 0.008f, 60.8f}, 7.60f, 7.60f, 0.008f, 32, {0.22f, 0.26f, 0.42f, 1.0f}, true);
    m.add_cylinder_y({0.0f, 0.014f, 60.8f}, 7.20f, 7.20f, 0.006f, 32, {0.16f, 0.18f, 0.30f, 1.0f}, true);
    m.add_cylinder_y({0.0f, 0.018f, 60.8f}, 4.80f, 4.80f, 0.005f, 28, {0.24f, 0.30f, 0.48f, 1.0f}, true);
    // Twin Pro Photographer Tripod + Softbox Lighting Umbrellas + Gold/Silver Reflectors
    for (float sgn : {-1.0f, 1.0f}) {
        const float px = sgn * 9.00f;
        const float pz = 59.20f;
        m.add_cylinder_y({px, 0.0f, pz}, 0.03f, 0.025f, 2.05f, 6, spk_c);
        for (int leg = 0; leg < 3; ++leg) {
            const float a = static_cast<float>(leg) * (kTwoPi / 3.0f);
            m.add_tapered_limb({px, 0.72f, pz}, {px + std::cos(a) * 0.42f, 0.0f, pz + std::sin(a) * 0.42f},
                               0.022f, 0.018f, 4, spk_c, false);
        }
        // Glowing white softbox diffuser head aimed toward the Coser photo spots!
        const Pose2D sb{{px, 2.05f, pz}, (sgn < 0.0f) ? 0.85f : -0.85f};
        m.add_box_pose(sb, {0.0f, 0.0f, -0.14f}, {0.42f, 0.42f, 0.16f}, spk_c);
        m.add_box_pose(sb, {0.0f, 0.0f,  0.04f}, {0.40f, 0.40f, 0.03f}, {1.0f, 0.99f, 0.96f, 1.0f});
        // Gold/silver circular folding reflector on stand
        m.add_cylinder_y({px - sgn * 0.85f, 0.0f, pz + 0.55f}, 0.02f, 0.02f, 1.10f, 6, chrome);
        m.add_box({px - sgn * 0.85f, 1.25f, pz + 0.55f}, {0.04f, 0.44f, 0.44f}, (sgn < 0.0f) ? gold : chrome);
    }
    // 3 Low-Poly Photographers with big white L-series telephoto lenses framing the Cosers!
    add_photographer_npc(m, {-7.8f, 0.0f, 56.8f},  0.35f, {0.22f, 0.24f, 0.30f, 1.0f});
    add_photographer_npc(m, { 7.8f, 0.0f, 56.8f}, -0.35f, {0.34f, 0.30f, 0.26f, 1.0f});
    add_photographer_npc(m, {-2.2f, 0.0f, 55.6f},  0.05f, {0.18f, 0.32f, 0.42f, 1.0f});
}

// -----------------------------------------------------------------------------
// ZONE 4: West Food Court (Bubble Tea, Takoyaki, Ramen) + East Vending Alley
//         & Tired-Attendee Rest Wall with Oversized Merch Bag Piles!
// -----------------------------------------------------------------------------
void build_zone4_food_and_rest(MeshData& m, MeshData& sign_m) {
    const Vec4 wood_c{0.68f, 0.50f, 0.32f, 1.0f};
    const Vec4 metal_c{0.72f, 0.76f, 0.82f, 1.0f};
    const Vec4 white_c{0.97f, 0.96f, 0.94f, 1.0f};
    const Vec4 stall_accent[3] = {
        {0.30f, 0.82f, 0.72f, 1.0f}, // Bubble Tea Mint
        {0.92f, 0.26f, 0.22f, 1.0f}, // Takoyaki Crimson
        {0.94f, 0.64f, 0.16f, 1.0f}  // Ramen Amber
    };
    const float stall_zs[3] = {60.4f, 67.4f, 74.4f};

    // 1. West Food Court: 3 Distinct Themed Snack/Drink Stalls
    for (int i = 0; i < 3; ++i) {
        const float sz = stall_zs[i];
        const Vec4 ac = stall_accent[i];
        // Back counter wall with warm illuminated menu lightboxes + front serving counter + food props!
        m.add_box({-41.2f, 1.55f, sz}, {0.42f, 1.55f, 2.75f}, {0.28f, 0.24f, 0.22f, 1.0f});
        m.add_box({-40.72f, 2.15f, sz}, {0.06f, 0.44f, 2.15f}, {1.00f, 0.94f, 0.78f, 1.0f}); // Warm illuminated menu lightbox!
        m.add_box({-40.64f, 2.15f, sz - 0.75f}, {0.03f, 0.26f, 0.42f}, ac);
        m.add_box({-40.64f, 2.15f, sz + 0.00f}, {0.03f, 0.26f, 0.42f}, {0.98f, 0.78f, 0.22f, 1.0f});
        m.add_box({-40.64f, 2.15f, sz + 0.75f}, {0.03f, 0.26f, 0.42f}, {0.26f, 0.76f, 0.94f, 1.0f});
        // Counter shelf & colorful bottles / bowls / cups ready to serve!
        m.add_box({-37.9f, 0.50f, sz}, {0.65f, 0.50f, 2.75f}, ac);
        m.add_box({-37.8f, 1.02f, sz}, {0.72f, 0.04f, 2.82f}, white_c);
        for (int p = -2; p <= 2; ++p) {
            if (p == 0) continue; // Keep center clear for collectible pickup!
            const float pz = sz + static_cast<float>(p) * 0.85f;
            m.add_cylinder_y({-37.7f, 1.06f, pz}, 0.08f, 0.10f, 0.16f, 8, (p % 2 == 0) ? white_c : ac);
        }
        // Friendly stall vendor standing behind counter
        add_simple_seated_npc(m, {-39.5f, 0.22f, sz + 0.65f}, -kHalfPi, white_c, {0.20f, 0.22f, 0.28f, 1.0f}, {0.16f, 0.14f, 0.14f, 1.0f}, false);
        // Corner posts & striped awning
        for (float dz : {-2.6f, 2.6f}) {
            m.add_box({-37.5f, 1.60f, sz + dz}, {0.09f, 1.60f, 0.09f}, wood_c);
        }
        for (int st = 0; st < 7; ++st) {
            const float az = (sz - 2.4f) + static_cast<float>(st) * 0.80f;
            m.add_box({-39.2f, 3.15f, az}, {2.25f, 0.16f, 0.39f}, (st % 2 == 0) ? ac : white_c);
        }
        // Signature sculptural roof topper / stall micro-props!
        if (i == 0) {
            // Giant decorative Bubble Tea cup topper!
            m.add_cylinder_y({-38.4f, 3.30f, sz}, 0.34f, 0.44f, 0.92f, 10, {0.90f, 0.74f, 0.52f, 1.0f});
            m.add_cylinder_y({-38.4f, 4.18f, sz}, 0.46f, 0.46f, 0.08f, 10, ac);
            m.add_cylinder_y({-38.3f, 4.22f, sz}, 0.06f, 0.06f, 0.45f, 6, {0.98f, 0.34f, 0.62f, 1.0f});
        } else if (i == 1) {
            // Takoyaki warm noren curtains & glowing red lanterns!
            for (int n = -2; n <= 2; ++n) {
                m.add_box({-37.55f, 2.65f, sz + static_cast<float>(n) * 0.92f}, {0.04f, 0.34f, 0.40f}, ac);
            }
            m.add_box({-39.4f, 1.06f, sz}, {0.55f, 0.08f, 1.40f}, {0.18f, 0.18f, 0.20f, 1.0f}); // Griddle
        } else {
            // Ramen Express glowing paper lanterns!
            for (int l = -2; l <= 2; ++l) {
                m.add_ellipsoid({-37.45f, 2.70f, sz + static_cast<float>(l) * 0.95f},
                                {0.20f, 0.28f, 0.20f}, 5, 8, {0.98f, 0.28f, 0.16f, 1.0f});
            }
        }
    }
    // Food Court Header Sign above middle Takoyaki/Ramen wing!
    add_sign_box_front(sign_m, {-37.25f, 3.85f, 67.4f}, 2.40f, 0.72f, -kHalfPi, 768.0f, 696.0f, 1024.0f, 860.0f);

    // 3 Food Court Dining Tables with Umbrellas, Stools & Sorting Trash Bins!
    for (int t = 0; t < 3; ++t) {
        const float tz = 60.5f + static_cast<float>(t) * 7.0f;
        m.add_cylinder_y({-30.4f, 0.0f, tz}, 0.12f, 0.12f, 0.78f, 8, metal_c);
        m.add_cylinder_y({-30.4f, 0.78f, tz}, 0.92f, 0.92f, 0.06f, 14, white_c);
        // Umbrella pole & conical canopy
        m.add_cylinder_y({-30.4f, 0.84f, tz}, 0.04f, 0.04f, 1.85f, 6, metal_c);
        m.add_cylinder_y({-30.4f, 2.55f, tz}, 1.55f, 0.08f, 0.42f, 10, stall_accent[t]);
        // 4 Stools around each table (+ snack trays & seated diners enjoying convention food!)
        for (int s = 0; s < 4; ++s) {
            const float a = static_cast<float>(s) * kHalfPi + 0.45f;
            const float sx = -30.4f + std::cos(a) * 1.25f;
            const float sz = tz + std::sin(a) * 1.25f;
            m.add_cylinder_y({sx, 0.0f, sz}, 0.14f, 0.14f, 0.44f, 6, {0.28f, 0.30f, 0.36f, 1.0f});
            m.add_cylinder_y({sx, 0.44f, sz}, 0.22f, 0.22f, 0.06f, 8, wood_c);
        }
        // Tabletop drink cups & food tray
        m.add_box({-30.55f, 0.86f, tz - 0.18f}, {0.26f, 0.025f, 0.18f}, {0.88f, 0.26f, 0.24f, 1.0f});
        m.add_cylinder_y({-30.20f, 0.84f, tz + 0.22f}, 0.055f, 0.065f, 0.16f, 8, stall_accent[t]);
        if (t == 0 || t == 2) {
            add_simple_seated_npc(m, {-29.35f, 0.06f, tz + 0.55f}, kHalfPi + 0.45f,
                                  stall_accent[(t + 1) % 3], {0.22f, 0.24f, 0.32f, 1.0f}, {0.18f, 0.14f, 0.14f, 1.0f}, false);
        }
        // Dual recycling/trash bin near table
        m.add_box({-34.4f, 0.42f, tz}, {0.32f, 0.42f, 0.56f}, {0.26f, 0.54f, 0.38f, 1.0f});
        m.add_box({-34.4f, 0.86f, tz}, {0.34f, 0.06f, 0.58f}, {0.18f, 0.22f, 0.26f, 1.0f});
    }

    // 2. East Vending Alley: 6 Brightly Glowing Convention Vending Machines (x in [39.4, 41.8], z in [57.6, 70.2])
    const Vec4 vm_cols[6] = {
        {0.18f, 0.72f, 0.96f, 1.0f}, {0.92f, 0.22f, 0.26f, 1.0f},
        {0.96f, 0.78f, 0.18f, 1.0f}, {0.26f, 0.78f, 0.44f, 1.0f},
        {0.96f, 0.42f, 0.74f, 1.0f}, {0.36f, 0.42f, 0.94f, 1.0f}
    };
    for (int vi = 0; vi < 6; ++vi) {
        const float vz = 58.7f + static_cast<float>(vi) * 2.05f;
        m.add_box({40.6f, 1.08f, vz}, {0.65f, 1.08f, 0.90f}, vm_cols[vi]);
        // Bright glowing drink showcase window facing -X toward aisle!
        m.add_box({39.92f, 1.44f, vz}, {0.04f, 0.56f, 0.76f}, {0.96f, 0.99f, 1.00f, 1.0f});
        // 3 mini shelves of colorful cans inside display
        for (int r = 0; r < 3; ++r) {
            m.add_box({39.88f, 1.12f + static_cast<float>(r) * 0.28f, vz},
                      {0.02f, 0.08f, 0.68f}, vm_cols[(vi + r + 1) % 6]);
        }
        // Pickup chute & coin panel
        m.add_box({39.92f, 0.42f, vz}, {0.05f, 0.18f, 0.68f}, {0.14f, 0.16f, 0.20f, 1.0f});
    }
    // Glowing overhead header canopy bar above Vending Alley + recycling bin + expo potted planters!
    m.add_box({40.4f, 2.38f, 63.8f}, {0.76f, 0.18f, 6.25f}, {0.18f, 0.22f, 0.32f, 1.0f});
    m.add_box({39.62f, 2.38f, 63.8f}, {0.04f, 0.10f, 6.10f}, {0.22f, 0.88f, 0.98f, 1.0f});
    m.add_box({40.2f, 0.46f, 71.2f}, {0.42f, 0.46f, 0.56f}, {0.24f, 0.62f, 0.42f, 1.0f}); // Bottle recycling bin
    m.add_box({40.2f, 0.94f, 71.2f}, {0.44f, 0.06f, 0.58f}, {0.96f, 0.82f, 0.22f, 1.0f});
    // Decorative Expo Potted Planters flanking the Rest Wall & Vending Alley (zero obstacle conflict)
    for (float pz : {56.2f, 73.2f}) {
        m.add_box({40.5f, 0.35f, pz}, {0.46f, 0.35f, 0.46f}, {0.62f, 0.64f, 0.68f, 1.0f});
        m.add_cylinder_y({40.5f, 0.70f, pz}, 0.07f, 0.05f, 0.65f, 6, {0.44f, 0.30f, 0.18f, 1.0f});
        m.add_ellipsoid({40.5f, 1.50f, pz}, {0.48f, 0.46f, 0.48f}, 6, 8, {0.24f, 0.66f, 0.34f, 1.0f});
    }
    // Rolled colorful anime posters & extra merch haul bags stacked by the rest wall!
    for (int rp = 0; rp < 5; ++rp) {
        m.add_cylinder_y({27.2f + static_cast<float>(rp) * 0.16f, 0.0f, 79.4f}, 0.048f, 0.048f, 0.78f, 8, vm_cols[rp % 6]);
    }

    // 3. East Tired-Attendee Rest Wall: Long Benches, Oversized Merch Bag Piles & Exhausted Attendees!
    for (float bx : {29.5f, 35.8f}) {
        m.add_box({bx, 0.48f, 80.5f}, {2.65f, 0.08f, 0.62f}, wood_c);
        m.add_box({bx, 0.94f, 81.05f}, {2.65f, 0.34f, 0.08f}, wood_c);
        for (float lx : {-2.2f, 0.0f, 2.2f}) {
            m.add_box({bx + lx, 0.24f, 80.5f}, {0.10f, 0.24f, 0.54f}, {0.22f, 0.24f, 0.30f, 1.0f});
        }
    }
    // Piles of oversized colorful anime merch haul bags ("痛袋山") & giant poster tubes!
    const float bags[8][4] = {
        {27.4f, 0.34f, 79.8f, 0.0f}, {28.1f, 0.38f, 79.7f, 1.0f},
        {32.6f, 0.36f, 79.9f, 2.0f}, {33.4f, 0.42f, 79.7f, 3.0f},
        {38.4f, 0.34f, 79.8f, 4.0f}, {39.0f, 0.40f, 79.6f, 5.0f},
        {32.9f, 0.80f, 80.0f, 1.0f}, {38.6f, 0.78f, 79.9f, 0.0f}
    };
    for (int bi = 0; bi < 8; ++bi) {
        m.add_box({bags[bi][0], bags[bi][1], bags[bi][2]},
                  {0.34f, 0.34f, 0.24f}, vm_cols[static_cast<int>(bags[bi][3]) % 6]);
    }
    // 4 Expressive Tired Attendees slumped on the rest benches catching their breath!
    add_simple_seated_npc(m, {28.8f, 0.06f, 80.35f}, kPi, {0.28f, 0.56f, 0.88f, 1.0f}, {0.22f, 0.24f, 0.30f, 1.0f}, {0.16f, 0.14f, 0.16f, 1.0f}, true);
    add_simple_seated_npc(m, {30.6f, 0.06f, 80.35f}, kPi, {0.96f, 0.52f, 0.68f, 1.0f}, {0.24f, 0.24f, 0.34f, 1.0f}, {0.42f, 0.24f, 0.18f, 1.0f}, true);
    add_simple_seated_npc(m, {34.9f, 0.06f, 80.35f}, kPi, {0.34f, 0.74f, 0.48f, 1.0f}, {0.18f, 0.20f, 0.24f, 1.0f}, {0.14f, 0.14f, 0.18f, 1.0f}, true);
    add_simple_seated_npc(m, {36.8f, 0.06f, 80.35f}, kPi, {0.96f, 0.78f, 0.26f, 1.0f}, {0.26f, 0.28f, 0.36f, 1.0f}, {0.22f, 0.16f, 0.14f, 1.0f}, true);
}

// -----------------------------------------------------------------------------
// OVERHEAD HANGING AISLE BANNERS (A1-A4 Commercial, B1-B6 Artist Alley) &
// RESTROOM CORRIDOR SIGNAGE
// -----------------------------------------------------------------------------
void build_hanging_banners_and_corridor_signs(MeshData& m_arch, MeshData& sign_m) {
    const Vec4 wire_c{0.62f, 0.66f, 0.72f, 1.0f};
    const Vec4 frame_c{0.16f, 0.20f, 0.28f, 1.0f};

    // Restroom Corridor "Please Do Not Occupy Stalls for 40 Minutes" Overhead Sign (z = 0.24m facing +Z into corridor!)
    add_sign_box_front(sign_m, {0.0f, 3.40f, 0.25f}, 2.55f, 0.50f, kPi, 512.0f, 348.0f, 1024.0f, 532.0f);

    // Suspended Overhead Aisle Banners along West Commercial (x = -22.5) & East Artist Alley (x = +22.5)!
    // NOTE: Backing frame half-Z is 0.08m -> place textured quads proudly outside at bz +- 0.098m!
    for (float bz : {26.0f, 40.0f, 52.0f}) {
        // West A1-A4 Banner
        m_arch.add_box({-22.5f, 8.60f, bz}, {2.45f, 1.15f, 0.08f}, frame_c);
        m_arch.add_box({-24.4f, 11.1f, bz}, {0.03f, 1.45f, 0.03f}, wire_c);
        m_arch.add_box({-20.6f, 11.1f, bz}, {0.03f, 1.45f, 0.03f}, wire_c);
        add_sign_box_front(sign_m, {-22.5f, 8.60f, bz - 0.098f}, 2.35f, 1.05f, 0.0f, 0.0f, 696.0f, 256.0f, 860.0f);
        add_sign_box_front(sign_m, {-22.5f, 8.60f, bz + 0.098f}, 2.35f, 1.05f, kPi,  0.0f, 696.0f, 256.0f, 860.0f);

        // East B1-B6 Banner
        m_arch.add_box({ 22.5f, 8.60f, bz}, {2.45f, 1.15f, 0.08f}, frame_c);
        m_arch.add_box({ 20.6f, 11.1f, bz}, {0.03f, 1.45f, 0.03f}, wire_c);
        m_arch.add_box({ 24.4f, 11.1f, bz}, {0.03f, 1.45f, 0.03f}, wire_c);
        add_sign_box_front(sign_m, { 22.5f, 8.60f, bz - 0.098f}, 2.35f, 1.05f, 0.0f, 256.0f, 696.0f, 512.0f, 860.0f);
        add_sign_box_front(sign_m, { 22.5f, 8.60f, bz + 0.098f}, 2.35f, 1.05f, kPi,  256.0f, 696.0f, 512.0f, 860.0f);
    }
}

} // namespace

void build_comic_con_zone_chunks(ComicConVenueMeshes& out) {
    auto& c_hall  = out.chunks[static_cast<std::size_t>(ChunkId::HallArchitecture)];
    auto& c_conc  = out.chunks[static_cast<std::size_t>(ChunkId::GrandConcourse)];
    auto& c_comm  = out.chunks[static_cast<std::size_t>(ChunkId::CommercialWest)];
    auto& c_art   = out.chunks[static_cast<std::size_t>(ChunkId::ArtistAlleyEast)];
    auto& c_stage = out.chunks[static_cast<std::size_t>(ChunkId::StageAndPhoto)];
    auto& c_food  = out.chunks[static_cast<std::size_t>(ChunkId::FoodAndRest)];
    auto& c_trans = out.chunks[static_cast<std::size_t>(ChunkId::TranslucentAccents)];
    auto& c_sign  = out.chunks[static_cast<std::size_t>(ChunkId::SignagePanels)];

    c_conc.mesh.clear();
    c_comm.mesh.clear();
    c_art.mesh.clear();
    c_stage.mesh.clear();
    c_food.mesh.clear();
    c_sign.mesh.clear();

    build_zone1_concourse(c_conc.mesh, c_sign.mesh);
    build_zone2_commercial(c_comm.mesh, c_trans.mesh, c_sign.mesh);
    build_zone2_artist_alley(c_art.mesh, c_sign.mesh);
    build_zone3_stage_and_photo(c_stage.mesh, c_trans.mesh, c_sign.mesh);
    build_zone4_food_and_rest(c_food.mesh, c_sign.mesh);
    build_hanging_banners_and_corridor_signs(c_hall.mesh, c_sign.mesh);

    c_hall.local_aabb  = Aabb3::from_mesh(c_hall.mesh);
    c_conc.local_aabb  = Aabb3::from_mesh(c_conc.mesh);
    c_comm.local_aabb  = Aabb3::from_mesh(c_comm.mesh);
    c_art.local_aabb   = Aabb3::from_mesh(c_art.mesh);
    c_stage.local_aabb = Aabb3::from_mesh(c_stage.mesh);
    c_food.local_aabb  = Aabb3::from_mesh(c_food.mesh);
    c_trans.local_aabb = Aabb3::from_mesh(c_trans.mesh);
    c_sign.local_aabb  = Aabb3::from_mesh(c_sign.mesh);

    c_conc.glossiness  = 0.34f;
    c_comm.glossiness  = 0.48f;
    c_art.glossiness   = 0.22f;
    c_stage.glossiness = 0.56f;
    c_food.glossiness  = 0.30f;
    c_trans.glossiness = 0.85f;
    c_trans.transparent = true;
    c_sign.glossiness  = 0.18f;
    c_sign.textured    = true;
}

ComicConVenueMeshes build_all_comic_con_meshes() {
    ComicConVenueMeshes out{};
    auto& c_hall  = out.chunks[static_cast<std::size_t>(ChunkId::HallArchitecture)];
    auto& c_trans = out.chunks[static_cast<std::size_t>(ChunkId::TranslucentAccents)];
    c_trans.mesh.clear();
    build_comic_con_hall_chunk(c_hall, c_trans);
    build_comic_con_zone_chunks(out);
    return out;
}

} // namespace gp::app::comic_con
