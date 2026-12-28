#pragma once
// =============================================================================
// src/app/mega_venues/interior_mapping.hpp — Procedural 512x512 Room Atlas &
//   Zero-Poly Panoramic City Skyline Builder (v0.1.15.1)
// =============================================================================

#include "app/mega_venues/mega_venue_types.hpp"
#include "core/prng.hpp"

namespace gp::app::mega_venues {

// Synthesizes a 512x512 RGBA8 2x2 procedural interior room wall atlas in RAM:
//   Q0 (bottom-left):  Open-plan office cubicles, glowing dual monitors, bookshelves
//   Q1 (bottom-right): Glass conference room, whiteboard charts, warm pendant lights
//   Q2 (top-left):     Warm executive lounge / bookshelf / framed abstract art & lamp
//   Q3 (top-right):    Late-night cyber server racks / neon convenience storefront
[[nodiscard]] ProceduralRgbaTexture generate_interior_mapping_atlas();

// Append a single Interior-Mapped architectural tower (4 window-grid facades + solid roof)
void add_interior_mapped_tower(
    MeshData& m,
    float cx, float cz, float y_base,
    float width_x, float depth_z, float height_y,
    float win_w, float floor_h,
    Vec3 facade_rgb, float building_seed,
    bool add_crown = true);

// Build a breathtaking 360-degree multi-layered urban skyscraper skyline around Mega Office
void append_office_panoramic_skyline(MeshData& m, uint64_t seed, uint8_t palette_mood);

// Build distant Interior-Mapped academic dorms & city blocks around Mega 90s School campus
void append_school_distant_buildings(MeshData& m, uint64_t seed);

// Build looming cyberpunk Interior-Mapped tower facades around Mega Nightclub neon alley/horizon
void append_nightclub_neon_skyline(MeshData& m, uint64_t seed, ExteriorEdition ed);

} // namespace gp::app::mega_venues
