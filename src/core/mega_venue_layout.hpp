#pragma once
// =============================================================================
// src/core/mega_venue_layout.hpp — Procedural Mega-Scale Venue Layout Specs
//   (v0.1.15.1: 2 Distinct Mega Archetypes x 3 Themes, Seed-Driven & Walkable)
// =============================================================================
// 1. State Invariants:
//    - Pure headless POD layout specification in FloorPlanSpec::door_pose local
//      coordinates (door threshold z = 0, interior z < 0, exterior z >= 0.06).
//    - Single source of truth consumed identically by headless 3D walkability/
//      stair collision, raycast occlusion, pickup/NPC placement, 3D modular mesh
//      builders (mega_school.cpp, mega_nightclub.cpp, mega_office.cpp), and tests.
//    - Every theme owns its own theme-authentic spatial builder (NO forced
//      generic multi-story template):
//        * School90s: Open-air campus + outdoor sports field + multi-floor wings
//        * Nightclub: Low verticality (1-2 levels) + huge horizontal neon sprawl
//        * Office:    Vertical 3F glass tower + accessible 11.4m Rooftop Deck
// 2. Ownership & Boundaries:
//    - Header-only pure C++23 inside src/core/. Zero SDL/GL/audio dependencies.
// =============================================================================

#include "exterior_venue.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace gp {

namespace detail_mega_layout {

// Helper to add a procedural enterable room + connecting portal bridge cleanly
inline void add_enterable_room(
    ExteriorVenueSpec& v,
    float x0, float x1, float z0, float z1,
    float floor_y, float ceil_y,
    uint8_t door_side, // 0=-Z, 1=+Z, 2=-X, 3=+X
    uint8_t floor_idx, uint8_t wing_idx,
    MegaFacilityKind facility) noexcept
{
    v.add_zone(x0, x1, z0, z1, floor_y, ceil_y);
    const float xm = 0.5f * (x0 + x1);
    const float zm = 0.5f * (z0 + z1);
    float dx = xm, dz = zm;
    if (door_side == 0u) {
        dz = z0;
        v.add_portal(xm - 0.95f, xm + 0.95f, z0 - 0.65f, z0 + 0.65f, floor_y, ceil_y);
    } else if (door_side == 1u) {
        dz = z1;
        v.add_portal(xm - 0.95f, xm + 0.95f, z1 - 0.65f, z1 + 0.65f, floor_y, ceil_y);
    } else if (door_side == 2u) {
        dx = x0;
        v.add_portal(x0 - 0.65f, x0 + 0.65f, zm - 0.95f, zm + 0.95f, floor_y, ceil_y);
    } else {
        dx = x1;
        v.add_portal(x1 - 0.65f, x1 + 0.65f, zm - 0.95f, zm + 0.95f, floor_y, ceil_y);
    }
    MegaRoomRecord rec{};
    rec.min_x = x0; rec.max_x = x1;
    rec.min_z = z0; rec.max_z = z1;
    rec.floor_y = floor_y; rec.ceiling_y = ceil_y;
    rec.door_x = dx; rec.door_z = dz;
    rec.door_side = door_side;
    rec.floor_index = floor_idx;
    rec.wing_index = wing_idx;
    rec.facility = facility;
    v.add_room(rec);
}

// =============================================================================
// 1. MEGA 90s SCHOOL CAMPUS (Open-Air Courtyard/Sports Field + Multi-Floor Wings)
//    MegaA: U-Shape Courtyard Campus (3F U-wrap teaching block + central quad)
//    MegaB: Twin-Wing Skybridge Campus (East/West wings + 2F glass Skybridge)
// =============================================================================
inline void populate_mega_school_layout(ExteriorVenueSpec& v, ExteriorEdition ed, uint64_t seed) noexcept {
    Pcg32 rng(splitmix64(seed ^ 0x5C4001AE6A0001ULL), 0x905C400BULL);
    v.edition = ed;
    v.mega_seed = seed;
    v.mega_accent_palette = static_cast<uint8_t>(rng.next_bounded(3u));
    v.mega_floor_count = 3u; // 1F (0.0), 2F (3.8), 3F (7.6)
    v.mega_rooms_per_wing = static_cast<uint8_t>(3u + rng.next_bounded(3u)); // 3, 4, or 5!
    v.ceiling_y = 14.0f;

    static constexpr std::array<MegaFacilityKind, 8> kSchoolPool = {
        MegaFacilityKind::Classroom,
        MegaFacilityKind::ScienceLab,
        MegaFacilityKind::ComputerRoom,
        MegaFacilityKind::Library,
        MegaFacilityKind::MusicArtRoom,
        MegaFacilityKind::TeachersOffice,
        MegaFacilityKind::Infirmary,
        MegaFacilityKind::Classroom
    };
    auto pick_school_facility = [&](uint8_t fl, uint8_t idx) noexcept -> MegaFacilityKind {
        if (fl == 0u && idx == 0u) return MegaFacilityKind::Classroom; // Guarantee classic classroom on 1F
        return kSchoolPool[rng.next_bounded(static_cast<uint32_t>(kSchoolPool.size()))];
    };

    constexpr float kF1 = 0.0f;
    constexpr float kF2 = 3.80f;
    constexpr float kF3 = 7.60f;
    constexpr float kH  = 3.45f;

    if (ed == ExteriorEdition::MegaA) {
        // ---------------------------------------------------------------------
        // School MegaA: U-SHAPE COURTYARD CAMPUS (72m x 68m)
        //   South Teaching Corridor + West & East 3F Wings wrapping a huge
        //   open-air Central Courtyard, Flag Podium, Basketball Court, Track & Tuck Shop!
        // ---------------------------------------------------------------------
        // 1F Ground Corridors + Huge Open-Air Courtyard & Sports Playground
        v.add_zone(-28.0f,  28.0f,  0.06f,  4.40f, kF1, kF1 + kH); // South 1F Corridor (Restroom exit)
        v.add_zone(-28.0f, -23.6f,  4.40f, 30.40f, kF1, kF1 + kH); // West 1F Veranda Corridor + Stair approach
        v.add_zone( 23.6f,  28.0f,  4.40f, 30.40f, kF1, kF1 + kH); // East 1F Veranda Corridor + Stair approach
        v.add_zone(-23.6f,  23.6f,  4.40f, 62.00f, kF1, 32.0f);    // Open-Air Courtyard, Basketball Court & Running Track!

        // Wide open-air courtyard transition portals (zero wall-margin snag!)
        v.add_portal( -5.0f,   5.0f,  3.80f,  5.10f, kF1, kF1 + kH); // South Arch -> Courtyard
        v.add_portal(-24.3f, -22.9f,  8.00f, 26.00f, kF1, kF1 + kH); // West Veranda <-> Courtyard
        v.add_portal( 22.9f,  24.3f,  8.00f, 26.00f, kF1, kF1 + kH); // East Veranda <-> Courtyard
        v.add_portal(-27.6f, -24.0f,  3.80f,  5.00f, kF1, kF1 + kH); // South <-> West 1F corner
        v.add_portal( 24.0f,  27.6f,  3.80f,  5.00f, kF1, kF1 + kH); // South <-> East 1F corner

        // 2F Open-Air U-Shape Balcony Corridors + Stair Landings & Courtyard Bypass
        v.add_zone(-28.0f,  28.0f,  0.06f,  4.40f, kF2, kF2 + kH); // 2F South Balcony Corridor
        v.add_zone(-28.0f, -23.6f,  4.40f, 28.00f, kF2, kF2 + kH); // 2F West Veranda
        v.add_zone( 23.6f,  28.0f,  4.40f, 28.00f, kF2, kF2 + kH); // 2F East Veranda
        v.add_zone(-31.8f, -20.2f, 37.40f, 40.60f, kF2, kF2 + kH); // 2F West North Stair Landing
        v.add_zone(-23.6f, -20.2f, 27.60f, 37.60f, kF2, kF2 + kH); // 2F West Courtyard Bypass Walkway
        v.add_zone( 20.2f,  31.8f, 37.40f, 40.60f, kF2, kF2 + kH); // 2F East North Stair Landing
        v.add_zone( 20.2f,  23.6f, 27.60f, 37.60f, kF2, kF2 + kH); // 2F East Courtyard Bypass Walkway
        v.add_portal(-27.6f, -24.0f,  3.80f,  5.00f, kF2, kF2 + kH);
        v.add_portal( 24.0f,  27.6f,  3.80f,  5.00f, kF2, kF2 + kH);
        v.add_portal(-24.2f, -20.6f, 27.20f, 28.60f, kF2, kF2 + kH);
        v.add_portal( 20.6f,  24.2f, 27.20f, 28.60f, kF2, kF2 + kH);
        v.add_portal(-24.2f, -20.6f, 37.00f, 38.20f, kF2, kF2 + kH);
        v.add_portal( 20.6f,  24.2f, 37.00f, 38.20f, kF2, kF2 + kH);

        // 3F Open-Air U-Shape Balcony Corridors + Stair Landings
        v.add_zone(-28.0f,  28.0f,  0.06f,  4.40f, kF3, kF3 + kH); // 3F South Panorama Corridor
        v.add_zone(-28.0f, -23.6f,  4.40f, 30.60f, kF3, kF3 + kH); // 3F West Corridor
        v.add_zone( 23.6f,  28.0f,  4.40f, 30.60f, kF3, kF3 + kH); // 3F East Corridor
        v.add_zone(-31.8f, -27.8f, 27.60f, 30.60f, kF3, kF3 + kH); // 3F West Stair Top Landing
        v.add_zone( 27.8f,  31.8f, 27.60f, 30.60f, kF3, kF3 + kH); // 3F East Stair Top Landing
        v.add_portal(-27.6f, -24.0f,  3.80f,  5.00f, kF3, kF3 + kH);
        v.add_portal( 24.0f,  27.6f,  3.80f,  5.00f, kF3, kF3 + kH);
        v.add_portal(-28.5f, -27.2f, 28.00f, 30.20f, kF3, kF3 + kH);
        v.add_portal( 27.2f,  28.5f, 28.00f, 30.20f, kF3, kF3 + kH);

        // Dual Walkable Stair Towers (West & East): 1F -> 2F (+Z) & 2F -> 3F (-Z)
        v.add_stair(-27.6f, -24.0f, 30.20f, 37.60f, kF1, kF2, true);
        v.add_stair( 24.0f,  27.6f, 30.20f, 37.60f, kF1, kF2, true);
        v.add_stair(-31.4f, -28.0f, 30.40f, 37.60f, kF3, kF2, true); // y=7.6 at z=30.4, y=3.8 at z=37.6
        v.add_stair( 28.0f,  31.4f, 30.40f, 37.60f, kF3, kF2, true);

        // Seed-Driven Procedural Enterable Rooms along West & East Wings on 1F & 2F (3..5 per wing!)
        const uint8_t n_rooms = v.mega_rooms_per_wing;
        const float z_start = 4.40f;
        const float z_end = 27.60f;
        const float r_len = (z_end - z_start) / static_cast<float>(n_rooms);
        for (uint8_t fl = 0u; fl < 2u; ++fl) {
            const float fy = (fl == 0u) ? kF1 : kF2;
            for (uint8_t i = 0u; i < n_rooms; ++i) {
                const float rz0 = z_start + static_cast<float>(i) * r_len;
                const float rz1 = rz0 + r_len;
                // West Wing Room (door on +X facing West Corridor)
                add_enterable_room(v, -34.0f, -28.0f, rz0, rz1, fy, fy + kH, 3u, fl, 0u,
                                   pick_school_facility(fl, i));
                // East Wing Room (door on -X facing East Corridor)
                add_enterable_room(v,  28.0f,  34.0f, rz0, rz1, fy, fy + kH, 2u, fl, 1u,
                                   pick_school_facility(fl, static_cast<uint8_t>(i + n_rooms)));
            }
        }

        // Major Obstacles (strictly respecting doorway arrival & walkable aisles!)
        v.add_obstacle(-5.05f, -1.55f, 0.06f, 0.56f, 1.95f, kF1); // 7 Openable Classic Hallway Lockers preserved!
        v.add_obstacle(-2.40f,  2.40f, 11.40f, 14.60f, 1.35f, kF1); // Flag-Raising Podium
        v.add_obstacle(-21.2f, -15.6f, 11.00f, 15.20f, 2.80f, kF1); // Outdoor Tuck Shop Pavilion (校园小卖部)
        v.add_obstacle(-13.2f, -11.6f, 28.10f, 29.90f, 3.60f, kF1); // West Basketball Hoop Stanchion
        v.add_obstacle( 11.6f,  13.2f, 28.10f, 29.90f, 3.60f, kF1); // East Basketball Hoop Stanchion
        v.add_obstacle(-16.0f,  16.0f, 59.00f, 61.60f, 2.20f, kF1); // North Sports Field Bleachers
        v.add_obstacle( 15.5f,  21.5f, 10.50f, 15.00f, 2.40f, kF1); // Campus Bicycle Shed
        // Under-stair protective low-headroom boxes on 1F
        v.add_obstacle(-27.8f, -23.8f, 35.80f, 40.60f, 2.20f, kF1);
        v.add_obstacle( 23.8f,  27.8f, 35.80f, 40.60f, 2.20f, kF1);

        // NPC placements matching School MegaA
        v.school_has_keeper = true;
        v.school_keeper_local_pos = {-18.4f, kF1, 13.8f};
        v.school_keeper_default_yaw = 0.0f;
        v.school_dean_local_pos = {-12.0f, kF1, 2.40f};
        v.school_dean_default_yaw = kHalfPi;
        v.school_dean_at_window = false;
        if (v.room_count > 0u) {
            const auto& r0 = v.rooms[0];
            v.school_classmate_local_pos = {0.5f * (r0.min_x + r0.max_x), r0.floor_y, 0.5f * (r0.min_z + r0.max_z)};
            v.school_classmate_default_yaw = kHalfPi;
        }

        // Wall occlusion boxes for South Restroom-side wall
        v.add_wall_box({-28.0f, 0.0f, 0.02f}, {-0.55f, 11.2f, 0.08f});
        v.add_wall_box({  0.55f, 0.0f, 0.02f}, { 28.0f, 11.2f, 0.08f});
    } else {
        // ---------------------------------------------------------------------
        // School MegaB: TWIN-WING SKYBRIDGE CAMPUS (74m x 68m)
        //   Grand Central Breezeway Plaza flanked by independent West & East
        //   3-story academic buildings joined overhead at 2F by a panoramic Glass Skybridge!
        // ---------------------------------------------------------------------
        // 1F Central Plaza + West/East Academic Verandas + North Sports Playground
        v.add_zone(-13.6f,  13.6f,  0.06f, 34.00f, kF1, 32.0f);    // Open-Air Central Breezeway Plaza (Restroom exit)
        v.add_zone(-17.8f, -13.6f,  4.00f, 34.00f, kF1, kF1 + kH); // 1F West Wing Veranda
        v.add_zone( 13.6f,  17.8f,  4.00f, 34.00f, kF1, kF1 + kH); // 1F East Wing Veranda
        v.add_zone(-30.0f,  30.0f, 34.00f, 64.00f, kF1, 32.0f);    // North Sports Playground, Basketball Court & Track!
        v.add_portal(-14.2f, -13.0f,  6.00f, 32.00f, kF1, kF1 + kH);
        v.add_portal( 13.0f,  14.2f,  6.00f, 32.00f, kF1, kF1 + kH);
        v.add_portal(-12.8f,  12.8f, 33.20f, 34.80f, kF1, 32.0f);

        // 2F West & East Corridors + Hero Walkable Glass Skybridge (x in [-13.6, 13.6], z in [15.0, 21.0])!
        v.add_zone(-17.8f, -13.6f,  4.00f, 32.00f, kF2, kF2 + kH); // 2F West Veranda
        v.add_zone( 13.6f,  17.8f,  4.00f, 32.00f, kF2, kF2 + kH); // 2F East Veranda
        v.add_zone(-13.6f,  13.6f, 15.00f, 21.00f, kF2, kF2 + kH); // 2F HERO PANORAMIC GLASS SKYBRIDGE!
        v.add_zone(-21.8f, -10.2f, 39.40f, 42.60f, kF2, kF2 + kH); // 2F West North Stair Landing (flush at z=39.4)
        v.add_zone(-13.6f, -10.2f, 31.60f, 39.40f, kF2, kF2 + kH); // 2F West Bypass
        v.add_zone( 10.2f,  21.8f, 39.40f, 42.60f, kF2, kF2 + kH); // 2F East North Stair Landing (flush at z=39.4)
        v.add_zone( 10.2f,  13.6f, 31.60f, 39.40f, kF2, kF2 + kH); // 2F East Bypass
        v.add_portal(-14.2f, -13.0f, 15.60f, 20.40f, kF2, kF2 + kH); // West -> Skybridge
        v.add_portal( 13.0f,  14.2f, 15.60f, 20.40f, kF2, kF2 + kH); // Skybridge -> East
        v.add_portal(-14.2f, -10.6f, 31.20f, 32.60f, kF2, kF2 + kH);
        v.add_portal( 10.6f,  14.2f, 31.20f, 32.60f, kF2, kF2 + kH);
        v.add_portal(-14.2f, -10.6f, 38.80f, 40.00f, kF2, kF2 + kH);
        v.add_portal( 10.6f,  14.2f, 38.80f, 40.00f, kF2, kF2 + kH);

        // 3F West & East Panorama Corridors (3F stair landing sits cleanly South of z=32.2 — ZERO stair overhang!)
        v.add_zone(-17.8f, -13.6f,  4.00f, 32.40f, kF3, kF3 + kH);
        v.add_zone( 13.6f,  17.8f,  4.00f, 32.40f, kF3, kF3 + kH);
        v.add_zone(-21.8f, -17.6f, 29.00f, 32.20f, kF3, kF3 + kH);
        v.add_zone( 17.6f,  21.8f, 29.00f, 32.20f, kF3, kF3 + kH);
        v.add_portal(-18.4f, -17.0f, 29.40f, 32.00f, kF3, kF3 + kH);
        v.add_portal( 17.0f,  18.4f, 29.40f, 32.00f, kF3, kF3 + kH);

        // Dual Walkable Staircases (1F -> 2F -> 3F) at north ends of West & East Wings
        v.add_stair(-17.6f, -14.0f, 32.00f, 39.40f, kF1, kF2, true);
        v.add_stair( 14.0f,  17.6f, 32.00f, 39.40f, kF1, kF2, true);
        v.add_stair(-21.4f, -18.0f, 32.20f, 39.40f, kF3, kF2, true);
        v.add_stair( 18.0f,  21.4f, 32.20f, 39.40f, kF3, kF2, true);

        // Seed-Driven Procedural Enterable Rooms along West & East Academic Wings (3..5 per wing on 1F & 2F!)
        const uint8_t n_rooms = v.mega_rooms_per_wing;
        const float z_start = 4.40f;
        const float z_end = 31.40f;
        const float r_len = (z_end - z_start) / static_cast<float>(n_rooms);
        for (uint8_t fl = 0u; fl < 2u; ++fl) {
            const float fy = (fl == 0u) ? kF1 : kF2;
            for (uint8_t i = 0u; i < n_rooms; ++i) {
                const float rz0 = z_start + static_cast<float>(i) * r_len;
                const float rz1 = rz0 + r_len;
                add_enterable_room(v, -24.2f, -17.8f, rz0, rz1, fy, fy + kH, 3u, fl, 0u,
                                   pick_school_facility(fl, i));
                add_enterable_room(v,  17.8f,  24.2f, rz0, rz1, fy, fy + kH, 2u, fl, 1u,
                                   pick_school_facility(fl, static_cast<uint8_t>(i + n_rooms)));
            }
        }

        // Major Obstacles
        v.add_obstacle(-5.05f, -1.55f, 0.06f, 0.56f, 1.95f, kF1); // Classic 7 openable hallway lockers on entry wall!
        v.add_obstacle(-2.40f,  2.40f, 24.50f, 27.50f, 1.35f, kF1); // Central Plaza Flag Podium
        v.add_obstacle(-27.8f, -22.0f, 44.00f, 48.20f, 2.80f, kF1); // Covered Tuck Shop Arcade
        v.add_obstacle(-13.2f, -11.6f, 49.00f, 50.80f, 3.60f, kF1); // West Hoop
        v.add_obstacle( 11.6f,  13.2f, 49.00f, 50.80f, 3.60f, kF1); // East Hoop
        v.add_obstacle(-18.0f,  18.0f, 61.00f, 63.60f, 2.20f, kF1); // North Bleachers

        v.school_has_keeper = true;
        v.school_keeper_local_pos = {-24.8f, kF1, 46.8f};
        v.school_keeper_default_yaw = 0.0f;
        v.school_dean_local_pos = {0.0f, kF2, 18.0f}; // Peeking down from the Glass Skybridge!
        v.school_dean_default_yaw = kPi;
        v.school_dean_at_window = false;
        if (v.room_count > 0u) {
            const auto& r0 = v.rooms[0];
            v.school_classmate_local_pos = {0.5f * (r0.min_x + r0.max_x), r0.floor_y, 0.5f * (r0.min_z + r0.max_z)};
            v.school_classmate_default_yaw = kHalfPi;
        }

        v.add_wall_box({-13.6f, 0.0f, 0.02f}, {-0.55f, 3.8f, 0.08f});
        v.add_wall_box({  0.55f, 0.0f, 0.02f}, { 13.6f, 3.8f, 0.08f});
    }

    // 8 Theme-Authentic Mega School Pickups spread across Tuck Shop, 1F/2F Rooms, Skybridge/Balcony & Playground!
    const Vec3 tuck_base = (ed == ExteriorEdition::MegaA) ? Vec3{-18.4f, 0.96f, 15.10f} : Vec3{-24.8f, 0.96f, 48.10f};
    const Vec3 hi_spot_1 = (ed == ExteriorEdition::MegaA) ? Vec3{  0.0f, kF2 + 0.85f, 3.80f} : Vec3{  0.0f, kF2 + 0.85f, 18.0f};
    const Vec3 hi_spot_2 = (ed == ExteriorEdition::MegaA) ? Vec3{  0.0f, kF3 + 0.85f, 3.80f} : Vec3{-15.6f, kF3 + 0.85f, 18.0f};
    const Vec3 room0_c   = (v.room_count > 0u)
        ? Vec3{0.5f * (v.rooms[0].min_x + v.rooms[0].max_x), v.rooms[0].floor_y + 0.80f, 0.5f * (v.rooms[0].min_z + v.rooms[0].max_z)}
        : Vec3{-30.0f, 0.80f, 8.0f};
    const Vec3 room1_c   = (v.room_count > 1u)
        ? Vec3{0.5f * (v.rooms[1].min_x + v.rooms[1].max_x), v.rooms[1].floor_y + 0.80f, 0.5f * (v.rooms[1].min_z + v.rooms[1].max_z)}
        : Vec3{ 30.0f, 0.80f, 8.0f};
    const Vec3 room2_c   = (v.room_count > 2u)
        ? Vec3{0.5f * (v.rooms[2].min_x + v.rooms[2].max_x), v.rooms[2].floor_y + 0.80f, 0.5f * (v.rooms[2].min_z + v.rooms[2].max_z)}
        : Vec3{-30.0f, 0.80f, 16.0f};

    {
        ExteriorPickupSpec p{};
        p.id = "school_orange_soda"; p.name_key = "pickup.school_orange_soda.name"; p.banter_key = "banter.pickup.school_orange_soda";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
        p.local_pos = {tuck_base.x - 1.2f, tuck_base.y, tuck_base.z};
        p.primary_color = {0.98f, 0.56f, 0.10f, 1.0f}; p.accent_color = {0.99f, 0.94f, 0.72f, 1.0f};
        p.add_duration_scale = 0.42f; p.add_score_mult = 0.20f; p.hold_it_bump = 0.12f;
        p.has_tint_override = true; p.stream_tint = {1.0f, 0.68f, 0.14f, 0.94f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "school_plum_juice"; p.name_key = "pickup.school_plum_juice.name"; p.banter_key = "banter.pickup.school_plum_juice";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::PlumBag;
        p.local_pos = {tuck_base.x, tuck_base.y, tuck_base.z};
        p.primary_color = {0.66f, 0.22f, 0.16f, 1.0f}; p.accent_color = {0.96f, 0.96f, 0.98f, 1.0f};
        p.add_duration_scale = 0.34f; p.add_score_mult = 0.18f; p.hold_it_bump = 0.09f;
        p.has_tint_override = true; p.stream_tint = {0.88f, 0.44f, 0.22f, 0.94f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "school_milk_tea"; p.name_key = "pickup.school_milk_tea.name"; p.banter_key = "banter.pickup.school_milk_tea";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
        p.local_pos = {tuck_base.x + 1.2f, tuck_base.y, tuck_base.z};
        p.primary_color = {0.86f, 0.70f, 0.48f, 1.0f}; p.accent_color = {0.98f, 0.34f, 0.28f, 1.0f};
        p.add_duration_scale = 0.38f; p.add_score_mult = 0.24f; p.hold_it_bump = 0.10f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "school_mystery_thermos"; p.name_key = "pickup.school_mystery_thermos.name"; p.banter_key = "banter.pickup.school_mystery_thermos";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::Thermos;
        p.local_pos = hi_spot_2; // 3F Panorama Balcony treasure!
        p.primary_color = {0.22f, 0.44f, 0.38f, 1.0f}; p.accent_color = {0.92f, 0.84f, 0.38f, 1.0f};
        p.add_duration_scale = 0.48f; p.add_score_mult = 0.36f; p.hold_it_bump = 0.10f; p.is_gamble = true;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_ice_pack"; p.name_key = "pickup.ext_ice_pack.name"; p.banter_key = "banter.pickup.ext_ice_pack";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::IcePack;
        p.local_pos = {tuck_base.x + 2.2f, tuck_base.y, tuck_base.z};
        p.primary_color = {0.36f, 0.84f, 0.98f, 1.0f}; p.accent_color = {0.95f, 0.99f, 1.00f, 1.0f};
        p.relief_drop = 0.28f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_comic_book"; p.name_key = "pickup.ext_comic_book.name"; p.banter_key = "banter.pickup.ext_comic_book";
        p.category = ExteriorPickupCategory::HoldItPause; p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
        p.local_pos = room0_c;
        p.primary_color = {0.98f, 0.38f, 0.26f, 1.0f}; p.accent_color = {0.99f, 0.92f, 0.32f, 1.0f};
        p.pause_seconds = 7.0f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_math_quiz"; p.name_key = "pickup.ext_math_quiz.name"; p.banter_key = "banter.pickup.ext_math_quiz";
        p.category = ExteriorPickupCategory::HoldItPause; p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
        p.local_pos = room1_c;
        p.primary_color = {0.96f, 0.96f, 0.94f, 1.0f}; p.accent_color = {0.88f, 0.20f, 0.22f, 1.0f};
        p.pause_seconds = 6.5f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_breath_poster"; p.name_key = "pickup.ext_breath_poster.name"; p.banter_key = "banter.pickup.ext_breath_poster";
        p.category = ExteriorPickupCategory::HoldItEndurance; p.mesh_kind = ExteriorPickupMeshKind::MintTin;
        p.local_pos = hi_spot_1; // 2F Skybridge / Courtyard Balcony!
        p.primary_color = {0.20f, 0.78f, 0.52f, 1.0f}; p.accent_color = {0.97f, 0.96f, 0.90f, 1.0f};
        p.rate_multiplier = 0.70f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_campus_towel"; p.name_key = "pickup.ext_wet_towel.name"; p.banter_key = "banter.pickup.ext_wet_towel";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::IcePack;
        p.local_pos = room2_c;
        p.primary_color = {0.86f, 0.95f, 0.98f, 1.0f}; p.accent_color = {0.32f, 0.76f, 0.92f, 1.0f};
        p.relief_drop = 0.25f;
        v.add_pickup(p);
    }
}

// =============================================================================
// 2. MEGA CYBER NIGHTCLUB COMPLEX (Low Verticality 1-2 Levels, Huge Horizontal Sprawl)
//    MegaA: Atrium Megaclub (9.5m Dancefloor Arena + Wrap-Around 2F VIP Mezzanine)
//    MegaB: Neon Back-Alley & Multi-Wing Complex (Open Neon Alley + Rave/Arcade/VIP Wings)
// =============================================================================
inline void populate_mega_nightclub_layout(ExteriorVenueSpec& v, ExteriorEdition ed, uint64_t seed) noexcept {
    Pcg32 rng(splitmix64(seed ^ 0xC7BE7C10B0002ULL), 0x4E04C10BULL);
    v.edition = ed;
    v.mega_seed = seed;
    v.mega_accent_palette = static_cast<uint8_t>(rng.next_bounded(3u)); // 0=Cyan/Pink, 1=Violet/Gold, 2=Lime/Crimson
    v.mega_floor_count = 2u; // Strictly low verticality: 1F + 2F VIP Mezzanine / Deck!
    v.mega_rooms_per_wing = static_cast<uint8_t>(3u + rng.next_bounded(3u)); // 3, 4, or 5 booths/lounges!
    v.ceiling_y = 9.5f;

    static constexpr std::array<MegaFacilityKind, 6> kClubPool = {
        MegaFacilityKind::CocktailBar,
        MegaFacilityKind::RetroArcade,
        MegaFacilityKind::ChampagneVip,
        MegaFacilityKind::DjGearRoom,
        MegaFacilityKind::ChilloutSofa,
        MegaFacilityKind::NeonPhotoBooth
    };

    if (ed == ExteriorEdition::MegaA) {
        // ---------------------------------------------------------------------
        // Nightclub MegaA: ATRIUM MEGACLUB (58m x 54m, 1F Arena + 2F Wrap-Around VIP Mezzanine)
        // ---------------------------------------------------------------------
        constexpr float kF1 = 0.0f;
        constexpr float kF2 = 3.80f;

        // 1F Entry Foyer + Main Dancefloor Arena + West Cocktail/Arcade Wing + North Stair Aprons
        v.add_zone(-10.0f,  10.0f,  0.06f,  8.00f, kF1, 3.60f); // Coat-Check & Neon Entry Foyer
        v.add_zone(-15.4f,  15.4f,  8.00f, 43.00f, kF1, 9.50f); // Towering 9.5m Main Dancefloor Arena
        v.add_zone(-27.0f, -15.4f, 10.00f, 38.00f, kF1, 3.60f); // West Long Cocktail Bar & Retro Arcade Hall
        v.add_zone(-19.2f, -15.2f, 32.00f, 35.00f, kF1, 9.50f); // West Stair Foot Entry
        v.add_zone( 15.2f,  19.2f, 32.00f, 35.00f, kF1, 9.50f); // East Stair Foot Entry
        v.add_portal( -5.0f,   5.0f,  7.40f,  8.60f, kF1, 3.60f); // Foyer -> Dancefloor
        v.add_portal(-16.0f, -14.8f, 12.00f, 35.00f, kF1, 3.60f); // Dancefloor <-> West Bar Wing
        v.add_portal( 14.8f,  16.0f, 32.40f, 34.60f, kF1, 3.60f); // Dancefloor -> East Stair Foot

        // East Wing: 3..5 Procedural Private VIP / Karaoke / Chillout / Photo Booths!
        const uint8_t n_booths = v.mega_rooms_per_wing;
        const float bz0 = 10.00f, bz1 = 32.00f;
        const float blen = (bz1 - bz0) / static_cast<float>(n_booths);
        for (uint8_t i = 0u; i < n_booths; ++i) {
            const float rz0 = bz0 + static_cast<float>(i) * blen;
            const float rz1 = rz0 + blen;
            const MegaFacilityKind fac = kClubPool[(i + rng.next_bounded(6u)) % 6u];
            add_enterable_room(v, 15.4f, 26.8f, rz0, rz1, kF1, 3.60f, 2u, 0u, 1u, fac);
        }

        // Dual Sweeping Neon Staircases (1F z=34.2 -> 2F z=41.4) climbing to 2F VIP Mezzanine!
        v.add_stair(-19.0f, -15.6f, 34.20f, 41.40f, kF1, kF2, true);
        v.add_stair( 15.6f,  19.0f, 34.20f, 41.40f, kF1, kF2, true);

        // 2F Wrap-Around VIP Mezzanine Balconies + South Sky-Bar Bridge overlooking Dancefloor!
        v.add_zone(-19.4f, -13.2f, 10.00f, 44.40f, kF2, 9.50f); // 2F West VIP Mezzanine & Landing
        v.add_zone( 13.2f,  19.4f, 10.00f, 44.40f, kF2, 9.50f); // 2F East VIP Mezzanine & Landing
        v.add_zone(-13.2f,  13.2f,  9.60f, 14.40f, kF2, 9.50f); // 2F South Sky-Bar Overlook Bridge!
        v.add_portal(-13.8f, -12.6f, 10.20f, 13.80f, kF2, 9.50f);
        v.add_portal( 12.6f,  13.8f, 10.20f, 13.80f, kF2, 9.50f);

        // Obstacles (1F DJ Stage, Bar Counter, Coat Check, Arcade Cabinets, Subwoofer Towers + 2F Sky-Bar)
        v.add_obstacle( -9.2f,  -4.8f,  1.20f,  4.40f, 1.15f, kF1); // Entry Coat-Check Counter
        v.add_obstacle( -8.6f,   8.6f, 38.20f, 42.80f, 2.40f, kF1); // Main DJ Stage & Subwoofer Deck
        v.add_obstacle(-25.8f, -21.8f, 13.00f, 28.00f, 1.15f, kF1); // West Long Illuminated Cocktail Bar
        v.add_obstacle(-26.4f, -23.4f, 30.20f, 36.80f, 1.90f, kF1); // Retro Arcade Cabinet Row
        v.add_obstacle( -3.6f,   3.6f, 10.10f, 11.40f, kF2 + 1.15f, kF2); // 2F Sky-Bar Counter

        // Iconic Bunny Server NPC standing proudly in the Entry Foyer framing the glowing arena!
        v.has_bunny_girl = true;
        v.bunny_girl_local_pos = {1.10f, kF1, 3.65f};
        v.bunny_girl_default_yaw = kPi;
        v.add_obstacle(0.84f, 1.36f, 3.39f, 3.91f, 1.75f, kF1);

        v.add_wall_box({-10.0f, 0.0f, 0.02f}, {-0.55f, 3.6f, 0.08f});
        v.add_wall_box({  0.55f, 0.0f, 0.02f}, { 10.0f, 3.6f, 0.08f});
    } else {
        // ---------------------------------------------------------------------
        // Nightclub MegaB: NEON BACK-ALLEY & MULTI-WING COMPLEX (62m x 56m)
        //   Rain-slicked Neon Back-Alley Courtyard (Interior-Mapped skyline towers!)
        //   connecting West Arcade/Bar Wing, East VIP Booth Wing & North Rave Arena + Elevated Deck!
        // ---------------------------------------------------------------------
        constexpr float kF1 = 0.0f;
        constexpr float kDeck = 3.40f;

        v.add_zone( -8.0f,   8.0f,  0.06f,  7.00f, kF1, 3.50f); // Neon Foyer
        v.add_zone( -9.0f,   9.0f,  7.00f, 26.50f, kF1, 30.0f); // Open-Sky Neon Back-Alley Courtyard!
        v.add_zone(-28.0f,  -9.0f,  8.00f, 28.00f, kF1, 3.80f); // West Retro Arcade & Cocktail Bar Wing
        v.add_zone(  9.0f,  14.2f,  8.00f, 28.00f, kF1, 3.60f); // East VIP Corridor Spine
        v.add_zone(-24.0f,  24.0f, 26.50f, 52.00f, kF1, 8.60f); // North Underground Rave Hall & Main DJ Arena
        v.add_portal( -4.2f,   4.2f,  6.40f,  7.60f, kF1, 3.50f);
        v.add_portal( -9.6f,  -8.4f, 11.00f, 24.00f, kF1, 3.80f); // Alley <-> West Arcade/Bar
        v.add_portal(  8.4f,   9.6f, 11.00f, 24.00f, kF1, 3.60f); // Alley <-> East VIP Corridor
        v.add_portal( -7.5f,   7.5f, 25.80f, 27.20f, kF1, 5.20f); // Alley -> North Rave Hall

        // East Wing: 3..5 Procedural Private Karaoke / Champagne VIP / Photo Booths!
        const uint8_t n_booths = v.mega_rooms_per_wing;
        const float bz0 = 8.40f, bz1 = 27.60f;
        const float blen = (bz1 - bz0) / static_cast<float>(n_booths);
        for (uint8_t i = 0u; i < n_booths; ++i) {
            const float rz0 = bz0 + static_cast<float>(i) * blen;
            const float rz1 = rz0 + blen;
            const MegaFacilityKind fac = kClubPool[(i + 2u + rng.next_bounded(6u)) % 6u];
            add_enterable_room(v, 14.2f, 27.6f, rz0, rz1, kF1, 3.60f, 2u, 0u, 1u, fac);
        }

        // Walkable Stair to Elevated VIP DJ Overlook Deck (West side of Rave Hall)
        v.add_stair(-22.2f, -18.8f, 28.20f, 35.20f, kF1, kDeck, true);
        v.add_zone(-23.6f, -13.0f, 35.20f, 48.00f, kDeck, 8.60f); // Elevated VIP Overlook Deck!

        // Obstacles
        v.add_obstacle(-26.8f, -23.0f, 10.50f, 24.50f, 1.15f, kF1); // West Bar Counter
        v.add_obstacle(-17.8f, -14.2f, 12.00f, 22.00f, 1.85f, kF1); // Arcade Island
        v.add_obstacle( -8.8f,   8.8f, 47.40f, 51.80f, 2.40f, kF1); // North Rave DJ Stage
        v.add_obstacle( -8.6f,  -6.8f, 14.00f, 18.00f, 2.15f, kF1); // Neon Alley Vending Machines

        v.has_bunny_girl = true;
        v.bunny_girl_local_pos = {1.10f, kF1, 3.65f};
        v.bunny_girl_default_yaw = kPi;
        v.add_obstacle(0.84f, 1.36f, 3.39f, 3.91f, 1.75f, kF1);

        v.add_wall_box({-8.0f, 0.0f, 0.02f}, {-0.55f, 3.5f, 0.08f});
        v.add_wall_box({ 0.55f, 0.0f, 0.02f}, { 8.0f, 3.5f, 0.08f});
    }

    // 8 Nightclub Pickups across Bars, VIP Booths & 2F Mezzanine / Elevated Deck!
    const Vec3 bar_p1 = (ed == ExteriorEdition::MegaA) ? Vec3{-21.4f, 1.12f, 17.0f} : Vec3{-22.6f, 1.12f, 15.0f};
    const Vec3 bar_p2 = (ed == ExteriorEdition::MegaA) ? Vec3{-21.4f, 1.12f, 23.0f} : Vec3{-22.6f, 1.12f, 21.0f};
    const Vec3 up_p1  = (ed == ExteriorEdition::MegaA) ? Vec3{  0.0f, 3.80f + 1.12f, 11.4f} : Vec3{-16.5f, 3.40f + 0.85f, 41.0f};
    const Vec3 up_p2  = (ed == ExteriorEdition::MegaA) ? Vec3{ 16.0f, 3.80f + 0.85f, 24.0f} : Vec3{-19.5f, 3.40f + 0.85f, 45.0f};
    const Vec3 vip0   = (v.room_count > 0u)
        ? Vec3{0.5f * (v.rooms[0].min_x + v.rooms[0].max_x), 0.72f, 0.5f * (v.rooms[0].min_z + v.rooms[0].max_z)}
        : Vec3{20.0f, 0.72f, 14.0f};
    const Vec3 vip1   = (v.room_count > 1u)
        ? Vec3{0.5f * (v.rooms[1].min_x + v.rooms[1].max_x), 0.72f, 0.5f * (v.rooms[1].min_z + v.rooms[1].max_z)}
        : Vec3{20.0f, 0.72f, 20.0f};

    {
        ExteriorPickupSpec p{};
        p.id = "club_craft_beer"; p.name_key = "pickup.club_craft_beer.name"; p.banter_key = "banter.pickup.club_craft_beer";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::GlassBottle;
        p.local_pos = bar_p1;
        p.primary_color = {0.96f, 0.72f, 0.14f, 1.0f}; p.accent_color = {0.99f, 0.98f, 0.92f, 1.0f};
        p.add_duration_scale = 0.50f; p.add_score_mult = 0.20f; p.hold_it_bump = 0.18f;
        p.has_tint_override = true; p.stream_tint = {0.98f, 0.78f, 0.18f, 0.95f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "club_neon_cocktail"; p.name_key = "pickup.club_neon_cocktail.name"; p.banter_key = "banter.pickup.club_neon_cocktail";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::CocktailGlass;
        p.local_pos = up_p1; // VIP Sky-Bar Signature Cocktail!
        p.primary_color = {0.16f, 0.96f, 0.98f, 1.0f}; p.accent_color = {1.00f, 0.24f, 0.74f, 1.0f};
        p.add_duration_scale = 0.24f; p.add_score_mult = 0.34f; p.rhythm_combo_mult = 1.35f; p.hold_it_bump = 0.12f;
        p.has_tint_override = true; p.stream_tint = {0.28f, 0.96f, 0.98f, 0.94f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "club_booth_energy"; p.name_key = "pickup.club_booth_energy.name"; p.banter_key = "banter.pickup.club_booth_energy";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
        p.local_pos = vip0;
        p.primary_color = {0.66f, 0.98f, 0.18f, 1.0f}; p.accent_color = {0.14f, 0.16f, 0.22f, 1.0f};
        p.add_duration_scale = 0.30f; p.add_score_mult = 0.36f; p.add_recoil_scatter = 0.011f; p.hold_it_bump = 0.10f; p.is_gamble = true;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "club_midnight_elixir"; p.name_key = "pickup.club_neon_cocktail.name"; p.banter_key = "banter.pickup.club_neon_cocktail";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::CocktailGlass;
        p.local_pos = bar_p2;
        p.primary_color = {0.98f, 0.24f, 0.78f, 1.0f}; p.accent_color = {0.26f, 0.96f, 1.00f, 1.0f};
        p.add_duration_scale = 0.36f; p.add_score_mult = 0.30f; p.hold_it_bump = 0.10f;
        p.has_tint_override = true; p.stream_tint = {0.98f, 0.36f, 0.84f, 0.94f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_mint_tin"; p.name_key = "pickup.ext_mint_tin.name"; p.banter_key = "banter.pickup.ext_mint_tin";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::MintTin;
        p.local_pos = {-4.0f, 0.95f, 3.0f};
        p.primary_color = {0.24f, 0.92f, 0.72f, 1.0f}; p.accent_color = {0.96f, 0.98f, 0.99f, 1.0f};
        p.relief_drop = 0.26f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_club_flyer"; p.name_key = "pickup.ext_club_flyer.name"; p.banter_key = "banter.pickup.ext_club_flyer";
        p.category = ExteriorPickupCategory::HoldItPause; p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
        p.local_pos = vip1;
        p.primary_color = {0.98f, 0.24f, 0.72f, 1.0f}; p.accent_color = {0.22f, 0.94f, 0.98f, 1.0f};
        p.pause_seconds = 7.0f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_tight_belt"; p.name_key = "pickup.ext_tight_belt.name"; p.banter_key = "banter.pickup.ext_tight_belt";
        p.category = ExteriorPickupCategory::HoldItEndurance; p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
        p.local_pos = up_p2;
        p.primary_color = {0.42f, 0.26f, 0.16f, 1.0f}; p.accent_color = {0.96f, 0.82f, 0.26f, 1.0f};
        p.rate_multiplier = 0.65f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_club_ice"; p.name_key = "pickup.ext_ice_pack.name"; p.banter_key = "banter.pickup.ext_ice_pack";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::IcePack;
        p.local_pos = {0.0f, 0.92f, 20.0f};
        p.primary_color = {0.32f, 0.88f, 1.00f, 1.0f}; p.accent_color = {0.96f, 0.99f, 1.00f, 1.0f};
        p.relief_drop = 0.26f;
        v.add_pickup(p);
    }
}

// =============================================================================
// 3. MEGA INSTITUTIONAL OFFICE BUILDING (Tall Multi-Floor + Rooftop + 360 Skyline)
//    MegaA: Central-Core Office Tower (1F Lobby + Outdoor Plaza + 2F/3F Panoramic + 11.4m Rooftop)
//    MegaB: Bureaucratic Atrium Wing Complex (11.4m Atrium + 3F Dual Wings + Panoramic Rooftop)
// =============================================================================
inline void populate_mega_office_layout(ExteriorVenueSpec& v, ExteriorEdition ed, uint64_t seed) noexcept {
    Pcg32 rng(splitmix64(seed ^ 0x0FF1CE70AE6A0003ULL), 0x0FF1CE11ULL);
    v.edition = ed;
    v.mega_seed = seed;
    v.mega_accent_palette = static_cast<uint8_t>(rng.next_bounded(3u)); // 0=Twilight City Lights, 1=Golden Hour, 2=Crisp Daylight
    v.mega_floor_count = 4u; // 1F (0.0), 2F (3.8), 3F (7.6), Rooftop Observation Deck (11.4)
    v.mega_rooms_per_wing = static_cast<uint8_t>(3u + rng.next_bounded(3u)); // 3, 4, or 5 departments/rooms per wing!
    v.ceiling_y = 16.0f;

    static constexpr std::array<MegaFacilityKind, 7> kOfficePool = {
        MegaFacilityKind::OpenCubicles,
        MegaFacilityKind::GlassConference,
        MegaFacilityKind::DirectorOffice,
        MegaFacilityKind::ServerRoom,
        MegaFacilityKind::ArchiveRoom,
        MegaFacilityKind::OfficePantry,
        MegaFacilityKind::PrintCopyRoom
    };
    auto pick_office_facility = [&](uint8_t fl, uint8_t idx, uint8_t total) noexcept -> MegaFacilityKind {
        if (idx + 1u == total && fl >= 1u) return MegaFacilityKind::DirectorOffice; // Panoramic Corner Director's Office!
        if (fl == 1u && idx == 0u) return MegaFacilityKind::OpenCubicles;
        if (fl == 2u && idx == 0u) return MegaFacilityKind::ServerRoom;
        return kOfficePool[rng.next_bounded(static_cast<uint32_t>(kOfficePool.size()))];
    };

    constexpr float kF1 = 0.0f;
    constexpr float kF2 = 3.80f;
    constexpr float kF3 = 7.60f;
    constexpr float kRoof = 11.40f;
    constexpr float kH = 3.45f;

    if (ed == ExteriorEdition::MegaA) {
        // ---------------------------------------------------------------------
        // Office MegaA: CENTRAL-CORE SKYSCRAPER TOWER (48m x 46m + 11.4m Rooftop Deck!)
        //   Grand 1F Lobby + Outdoor City Entry Plaza + 2F/3F Panoramic Glass Curtain
        //   Corridors wrapping Central Stair/Elevator Core + 360-deg Rooftop Terrace!
        // ---------------------------------------------------------------------
        // 1F Grand Lobby + Wrap-Around Corridors + Outdoor City Entry Plaza!
        v.add_zone(-22.0f,  22.0f,  0.06f, 15.60f, kF1, kF1 + kH); // 1F Grand South Lobby & Reception
        v.add_zone(-22.0f,  -6.4f, 15.60f, 26.80f, kF1, kF1 + kH); // 1F West Gallery around Core
        v.add_zone(  6.4f,  22.0f, 15.60f, 26.80f, kF1, kF1 + kH); // 1F East Gallery around Core
        v.add_zone(-22.0f,  22.0f, 26.80f, 36.00f, kF1, kF1 + kH); // 1F North Glass Curtain Lobby
        v.add_zone(-22.0f,  22.0f, 36.00f, 46.00f, kF1, 45.0f);    // Outdoor City Entry Plaza (Open Sky + Skyline!)
        v.add_portal(-21.2f, -7.0f, 14.80f, 16.40f, kF1, kF1 + kH);
        v.add_portal(  7.0f, 21.2f, 14.80f, 16.40f, kF1, kF1 + kH);
        v.add_portal(-21.2f, -7.0f, 26.00f, 27.60f, kF1, kF1 + kH);
        v.add_portal(  7.0f, 21.2f, 26.00f, 27.60f, kF1, kF1 + kH);
        v.add_portal( -5.0f,  5.0f, 35.20f, 36.80f, kF1, kF1 + kH); // Wide Glass Doors -> Outdoor Plaza

        // 2F Panoramic Wrap-Around Office Floor (y = 3.80)
        v.add_zone(-22.0f,  22.0f,  2.00f, 15.20f, kF2, kF2 + kH); // 2F South Panoramic Corridor
        v.add_zone(-22.0f,  -6.4f, 15.20f, 23.00f, kF2, kF2 + kH); // 2F West Panoramic Corridor
        v.add_zone(  6.4f,  22.0f, 15.20f, 23.00f, kF2, kF2 + kH); // 2F East Panoramic Corridor
        v.add_zone(-22.0f,  22.0f, 23.00f, 36.00f, kF2, kF2 + kH); // 2F North Panoramic Lounge + Core Landing!
        v.add_portal(-21.2f, -7.0f, 14.40f, 16.00f, kF2, kF2 + kH);
        v.add_portal(  7.0f, 21.2f, 14.40f, 16.00f, kF2, kF2 + kH);
        v.add_portal(-21.2f, -7.0f, 22.20f, 23.80f, kF2, kF2 + kH);
        v.add_portal(  7.0f, 21.2f, 22.20f, 23.80f, kF2, kF2 + kH);

        // 3F Executive Panoramic Floor (y = 7.60)
        v.add_zone(-22.0f,  22.0f,  2.00f, 15.60f, kF3, kF3 + kH); // 3F South Core Landing & Executive Hall
        v.add_zone(-22.0f,  -6.4f, 15.60f, 26.80f, kF3, kF3 + kH); // 3F West Panoramic Glass Corridor
        v.add_zone(  6.4f,  22.0f, 15.60f, 26.80f, kF3, kF3 + kH); // 3F East Panoramic Glass Corridor
        v.add_zone(-22.0f,  22.0f, 26.80f, 36.00f, kF3, kF3 + kH); // 3F North Panorama Gallery
        v.add_portal(-21.2f, -7.0f, 14.80f, 16.40f, kF3, kF3 + kH);
        v.add_portal(  7.0f, 21.2f, 14.80f, 16.40f, kF3, kF3 + kH);
        v.add_portal(-21.2f, -7.0f, 26.00f, 27.60f, kF3, kF3 + kH);
        v.add_portal(  7.0f, 21.2f, 26.00f, 27.60f, kF3, kF3 + kH);

        // Rooftop 360-deg Panoramic Observation Deck & Helipad Terrace (y = 11.40, Open Sky!)
        v.add_zone(-22.0f,  22.0f,  2.00f, 36.00f, kRoof, 48.0f);

        // Central Core Switchback Stairwell (3 Disjoint X-Lanes: ZERO overlap, 100% smooth climb 0 -> 11.4m!)
        v.add_stair(-5.8f, -2.4f, 15.40f, 23.00f, kF1, kF2, true);   // Flight 1: 1F South -> +Z -> 2F North
        v.add_stair(-1.7f,  1.7f, 15.40f, 23.00f, kF3, kF2, true);   // Flight 2: 2F North -> -Z -> 3F South
        v.add_stair( 2.4f,  5.8f, 15.40f, 23.00f, kF3, kRoof, true); // Flight 3: 3F South -> +Z -> Rooftop!

        // Procedural Departments/Rooms (3..5 per wing on 2F & 3F) — carved cleanly inside outer glass bays!
        const uint8_t n_rooms = v.mega_rooms_per_wing;
        const float rz_start = 4.00f, rz_end = 34.00f;
        const float rlen = (rz_end - rz_start) / static_cast<float>(n_rooms);
        for (uint8_t fl = 1u; fl <= 2u; ++fl) {
            const float fy = (fl == 1u) ? kF2 : kF3;
            for (uint8_t i = 0u; i < n_rooms; ++i) {
                const float z0 = rz_start + static_cast<float>(i) * rlen;
                const float z1 = z0 + rlen;
                // Record glass-walled rooms inside West & East panoramic bays (walkable zones already cover full floor!)
                MegaRoomRecord rw{-21.6f, -12.4f, z0, z1, fy, fy + kH, -12.4f, 0.5f * (z0 + z1), 3u, fl, 0u,
                                  pick_office_facility(fl, i, n_rooms)};
                v.add_room(rw);
                MegaRoomRecord re{ 12.4f,  21.6f, z0, z1, fy, fy + kH,  12.4f, 0.5f * (z0 + z1), 2u, fl, 1u,
                                  pick_office_facility(fl, i, n_rooms)};
                v.add_room(re);
            }
        }

        // Major Obstacles (respecting doorway, stair landings & panoramic corridors!)
        v.add_obstacle( -6.8f,  -2.2f,  6.80f,  8.60f, 1.15f, kF1); // 1F Security Turnstile Left Bank
        v.add_obstacle(  2.2f,   6.8f,  6.80f,  8.60f, 1.15f, kF1); // 1F Security Turnstile Right Bank (center 4.4m open!)
        v.add_obstacle(-16.5f, -11.5f, 10.20f, 12.40f, 1.15f, kF1); // 1F Grand Reception Desk
        v.add_obstacle( 12.0f,  17.5f, 10.00f, 12.80f, 1.15f, kF1); // 1F Lobby Coffee Kiosk
        v.add_obstacle( -6.2f,   6.2f, 23.20f, 26.60f, 3.45f, kF1); // 1F Elevator Core Shaft (behind stair)
        v.add_obstacle( -6.0f,   2.0f, 15.20f, 22.80f, kRoof + 3.2f, kRoof); // Rooftop Mechanical Penthouse (leaves Flight 3 exit at x in [2.4,5.8] wide open!)
        v.add_obstacle(-18.5f, -14.0f, 28.00f, 32.00f, kRoof + 1.8f, kRoof); // Rooftop HVAC Chiller Unit

        v.add_wall_box({-22.0f, 0.0f, 0.02f}, {-0.55f, 3.8f, 0.08f});
        v.add_wall_box({  0.55f, 0.0f, 0.02f}, { 22.0f, 3.8f, 0.08f});
    } else {
        // ---------------------------------------------------------------------
        // Office MegaB: BUREAUCRATIC ATRIUM WING COMPLEX (54m x 46m)
        //   Soaring 11.4m Skylight Administrative Atrium + West & East 3F Departmental
        //   Wings + Panoramic North Glass Stair -> 11.4m Rooftop Sky-Bridge Terrace!
        // ---------------------------------------------------------------------
        // 1F Grand Atrium + West & East 1F Corridors
        v.add_zone(-10.0f,  10.0f,  0.06f, 36.00f, kF1, 11.40f); // Grand 11.4m Central Atrium Hall!
        v.add_zone(-26.0f, -10.0f,  6.00f, 34.00f, kF1, kF1 + kH); // 1F West Departmental Wing
        v.add_zone( 10.0f,  26.0f,  6.00f, 34.00f, kF1, kF1 + kH); // 1F East Departmental Wing
        v.add_portal(-10.6f,  -9.4f,  7.00f, 11.50f, kF1, kF1 + kH);
        v.add_portal(  9.4f,  10.6f,  7.00f, 11.50f, kF1, kF1 + kH);
        v.add_portal(-10.6f,  -9.4f, 20.50f, 32.00f, kF1, kF1 + kH);
        v.add_portal(  9.4f,  10.6f, 20.50f, 32.00f, kF1, kF1 + kH);

        // 2F West & East Departmental Wings + Atrium Overlook Galleries + South Bridge
        v.add_zone(-26.0f,  -6.4f,  6.00f, 34.00f, kF2, kF2 + kH); // 2F West Wing & Atrium Gallery
        v.add_zone(  6.4f,  26.0f,  6.00f, 34.00f, kF2, kF2 + kH); // 2F East Wing & Atrium Gallery
        v.add_zone( -6.4f,   6.4f,  6.00f, 10.20f, kF2, kF2 + kH); // 2F South Atrium Bridge
        v.add_portal( -7.0f,  -5.8f,  6.40f,  9.80f, kF2, kF2 + kH);
        v.add_portal(  5.8f,   7.0f,  6.40f,  9.80f, kF2, kF2 + kH);

        // 3F West & East Departmental Wings + North Panorama Atrium Bridge
        v.add_zone(-26.0f,  -6.4f,  6.00f, 34.00f, kF3, kF3 + kH); // 3F West Wing & Gallery
        v.add_zone(  6.4f,  26.0f,  6.00f, 34.00f, kF3, kF3 + kH); // 3F East Wing & Gallery
        v.add_zone( -6.4f,   6.4f, 28.00f, 34.00f, kF3, kF3 + kH); // 3F North Atrium Bridge (feeds Rooftop stair!)
        v.add_portal( -7.0f,  -5.8f, 28.40f, 33.40f, kF3, kF3 + kH);
        v.add_portal(  5.8f,   7.0f, 28.40f, 33.40f, kF3, kF3 + kH);

        // Rooftop Panoramic Sky-Bridge Observation Terrace (y = 11.40, Open Sky!)
        v.add_zone(-26.0f,  26.0f,  6.00f, 41.60f, kRoof, 48.0f);

        // Dual Grand Atrium Staircases (1F->2F, 2F->3F) + North Panoramic Glass Stair (3F->Rooftop)
        v.add_stair(-9.8f, -6.6f, 12.00f, 19.60f, kF1, kF2, true);
        v.add_stair( 6.6f,  9.8f, 12.00f, 19.60f, kF1, kF2, true);
        v.add_stair(-9.8f, -6.6f, 22.40f, 30.00f, kF2, kF3, true);
        v.add_stair( 6.6f,  9.8f, 22.40f, 30.00f, kF2, kF3, true);
        v.add_stair(-2.2f,  2.2f, 32.00f, 39.60f, kF3, kRoof, true); // Dramatic North Glass Stair to Rooftop!

        // Procedural Departmental Rooms along West & East Panoramic Curtain Walls (3..5 per wing on 1F & 2F!)
        const uint8_t n_rooms = v.mega_rooms_per_wing;
        const float rz_start = 7.00f, rz_end = 33.00f;
        const float rlen = (rz_end - rz_start) / static_cast<float>(n_rooms);
        for (uint8_t fl = 1u; fl <= 2u; ++fl) {
            const float fy = (fl == 1u) ? kF2 : kF3;
            for (uint8_t i = 0u; i < n_rooms; ++i) {
                const float z0 = rz_start + static_cast<float>(i) * rlen;
                const float z1 = z0 + rlen;
                MegaRoomRecord rw{-25.6f, -15.4f, z0, z1, fy, fy + kH, -15.4f, 0.5f * (z0 + z1), 3u, fl, 0u,
                                  pick_office_facility(fl, i, n_rooms)};
                v.add_room(rw);
                MegaRoomRecord re{ 15.4f,  25.6f, z0, z1, fy, fy + kH,  15.4f, 0.5f * (z0 + z1), 2u, fl, 1u,
                                  pick_office_facility(fl, i, n_rooms)};
                v.add_room(re);
            }
        }

        // Major Obstacles
        v.add_obstacle(-4.2f,  4.2f, 24.50f, 27.50f, 1.25f, kF1); // Grand Administrative Service Desk
        v.add_obstacle(-5.5f, -3.5f,  6.80f,  8.80f, 2.20f, kF1); // Atrium Marble Planter West
        v.add_obstacle( 3.5f,  5.5f,  6.80f,  8.80f, 2.20f, kF1); // Atrium Marble Planter East
        v.add_obstacle(-8.5f,  8.5f, 13.00f, 26.00f, kRoof + 1.15f, kRoof); // Central Atrium Glass Skylight Dome!

        v.add_wall_box({-10.0f, 0.0f, 0.02f}, {-0.55f, 3.8f, 0.08f});
        v.add_wall_box({  0.55f, 0.0f, 0.02f}, { 10.0f, 3.8f, 0.08f});
    }

    // 9 Office Pickups across 1F Lobby, 2F/3F Panoramic Wings & 11.4m Rooftop Observation Deck!
    const Vec3 p_lobby = (ed == ExteriorEdition::MegaA) ? Vec3{14.5f, 1.15f, 11.4f} : Vec3{0.0f, 1.25f, 25.8f};
    const Vec3 p_f2_w  = (ed == ExteriorEdition::MegaA) ? Vec3{-16.5f, kF2 + 0.85f, 12.0f} : Vec3{-19.5f, kF2 + 0.85f, 14.0f};
    const Vec3 p_f2_e  = (ed == ExteriorEdition::MegaA) ? Vec3{ 16.5f, kF2 + 0.85f, 28.0f} : Vec3{ 19.5f, kF2 + 0.85f, 24.0f};
    const Vec3 p_f3_w  = (ed == ExteriorEdition::MegaA) ? Vec3{-16.5f, kF3 + 0.85f, 28.0f} : Vec3{-19.5f, kF3 + 0.85f, 26.0f};
    const Vec3 p_f3_e  = (ed == ExteriorEdition::MegaA) ? Vec3{ 16.5f, kF3 + 0.85f, 12.0f} : Vec3{ 19.5f, kF3 + 0.85f, 14.0f};
    const Vec3 p_roof1 = (ed == ExteriorEdition::MegaA) ? Vec3{  0.0f, kRoof + 0.85f, 32.5f} : Vec3{ 14.0f, kRoof + 0.85f, 34.0f};
    const Vec3 p_roof2 = (ed == ExteriorEdition::MegaA) ? Vec3{ 14.0f, kRoof + 0.85f, 20.0f} : Vec3{-14.0f, kRoof + 0.85f, 34.0f};

    {
        ExteriorPickupSpec p{};
        p.id = "office_iced_americano"; p.name_key = "pickup.office_iced_americano.name"; p.banter_key = "banter.pickup.office_iced_americano";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
        p.local_pos = p_lobby;
        p.primary_color = {0.26f, 0.16f, 0.10f, 1.0f}; p.accent_color = {0.92f, 0.96f, 0.98f, 1.0f};
        p.add_duration_scale = 0.28f; p.add_score_mult = 0.36f; p.add_recoil_scatter = 0.012f; p.hold_it_bump = 0.12f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "office_instant_coffee"; p.name_key = "pickup.office_instant_coffee.name"; p.banter_key = "banter.pickup.office_instant_coffee";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::CoffeeCup;
        p.local_pos = p_f2_w;
        p.primary_color = {0.88f, 0.86f, 0.80f, 1.0f}; p.accent_color = {0.42f, 0.24f, 0.12f, 1.0f};
        p.add_duration_scale = 0.22f; p.add_score_mult = 0.28f; p.add_recoil_scatter = 0.008f; p.hold_it_bump = 0.09f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "office_sparkling_can"; p.name_key = "pickup.office_sparkling_can.name"; p.banter_key = "banter.pickup.office_sparkling_can";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::SodaCan;
        p.local_pos = p_f3_e;
        p.primary_color = {0.34f, 0.78f, 0.96f, 1.0f}; p.accent_color = {0.98f, 0.98f, 0.96f, 1.0f};
        p.add_duration_scale = 0.40f; p.add_score_mult = 0.22f; p.hold_it_bump = 0.10f;
        p.has_tint_override = true; p.stream_tint = {0.96f, 0.96f, 0.62f, 0.92f};
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "office_boss_thermos"; p.name_key = "pickup.office_boss_thermos.name"; p.banter_key = "banter.pickup.office_boss_thermos";
        p.category = ExteriorPickupCategory::WildDrink; p.mesh_kind = ExteriorPickupMeshKind::Thermos;
        p.local_pos = p_roof1; // Rooftop Sky-Terrace Grand Prize!
        p.primary_color = {0.72f, 0.18f, 0.16f, 1.0f}; p.accent_color = {0.92f, 0.82f, 0.36f, 1.0f};
        p.add_duration_scale = 0.50f; p.add_score_mult = 0.44f; p.hold_it_bump = 0.10f; p.is_gamble = true;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_wet_towel"; p.name_key = "pickup.ext_wet_towel.name"; p.banter_key = "banter.pickup.ext_wet_towel";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::IcePack;
        p.local_pos = p_f2_e;
        p.primary_color = {0.86f, 0.95f, 0.98f, 1.0f}; p.accent_color = {0.32f, 0.76f, 0.92f, 1.0f};
        p.relief_drop = 0.26f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_mint_tin"; p.name_key = "pickup.ext_mint_tin.name"; p.banter_key = "banter.pickup.ext_mint_tin";
        p.category = ExteriorPickupCategory::HoldItRelief; p.mesh_kind = ExteriorPickupMeshKind::MintTin;
        p.local_pos = p_f3_w;
        p.primary_color = {0.24f, 0.92f, 0.72f, 1.0f}; p.accent_color = {0.96f, 0.98f, 0.99f, 1.0f};
        p.relief_drop = 0.24f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_tight_belt"; p.name_key = "pickup.ext_tight_belt.name"; p.banter_key = "banter.pickup.ext_tight_belt";
        p.category = ExteriorPickupCategory::HoldItEndurance; p.mesh_kind = ExteriorPickupMeshKind::BeltRoll;
        p.local_pos = p_roof2;
        p.primary_color = {0.42f, 0.26f, 0.16f, 1.0f}; p.accent_color = {0.96f, 0.82f, 0.26f, 1.0f};
        p.rate_multiplier = 0.65f;
        v.add_pickup(p);
    }
    {
        ExteriorPickupSpec p{};
        p.id = "ext_office_report"; p.name_key = "pickup.ext_expo_map_pamphlet.name"; p.banter_key = "banter.pickup.ext_expo_map_pamphlet";
        p.category = ExteriorPickupCategory::HoldItPause; p.mesh_kind = ExteriorPickupMeshKind::PaperBook;
        p.local_pos = {-4.0f, 0.90f, 4.0f};
        p.primary_color = {0.22f, 0.56f, 0.88f, 1.0f}; p.accent_color = {0.96f, 0.98f, 0.99f, 1.0f};
        p.pause_seconds = 7.0f;
        v.add_pickup(p);
    }
}

} // namespace detail_mega_layout

} // namespace gp
