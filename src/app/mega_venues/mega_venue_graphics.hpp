#pragma once
// =============================================================================
// src/app/mega_venues/mega_venue_graphics.hpp — In-RAM 1024x1024 Procedural
//   3D Signage Atlases for Mega School, Mega Nightclub & Mega Office (v0.1.15.1)
// =============================================================================

#include "app/mega_venues/mega_venue_types.hpp"

#include <string>

namespace gp::app::mega_venues {

[[nodiscard]] ProceduralRgbaTexture generate_mega_venue_signage_atlas(
    ExteriorVenueKind kind,
    uint8_t accent_palette,
    const std::string& font_path);

} // namespace gp::app::mega_venues
