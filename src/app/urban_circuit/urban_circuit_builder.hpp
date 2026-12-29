#pragma once
// =============================================================================
// src/app/urban_circuit/urban_circuit_builder.hpp — 5th Venue "Urban Circuit"
//   3D City Builder, Sleek Anime Sports Coupe, Procedural Neon Signage Atlas
//   (Normal + Uncanny Micro-Flicker Half) & Dawn Exit 8 Coastal Overpass
// =============================================================================

#include "app/mega_venues/mega_venue_types.hpp"
#include "core/urban_circuit.hpp"

namespace gp::app::urban_circuit {

using MegaVenueBundle = gp::app::mega_venues::MegaVenueBundle;
using ProceduralRgbaTexture = gp::app::mega_venues::ProceduralRgbaTexture;

struct ArcadeRaceCarMeshes {
    MeshData chassis_body{};   // Sleek anime coupe body, sloped cabin glass, spoiler, mirrors, exhausts
    MeshData headlights{};     // Bright LED headlight cluster
    MeshData brake_lights{};   // Wide crimson LED tailbar (brightens under braking)
    MeshData wheel{};          // 5-spoke alloy wheel centered at local origin (radius 0.34m)
};

// Synthesizes a 512x512 RGBA8 neon urban signage atlas in RAM:
//   Top half (v in [0.5..1.0]): normal city signs (24H MART, RAMEN, ARCADE, EXIT 8, ...)
//   Bottom half (v in [0.0..0.5]): uncanny flicker alternates (04:44 OPEN, LOOP AGAIN, SCORE+1, ...)
[[nodiscard]] ProceduralRgbaTexture generate_urban_signage_atlas();

// Builds the full 120m x 116m Urban Circuit city bundle (Opaque, Translucent, Signage, InteriorMapping)
// strictly in FloorPlanSpec::door_pose local space so all 9 restroom topologies mount seamlessly!
[[nodiscard]] MegaVenueBundle build_urban_circuit_bundle(const ExteriorVenueSpec& ev, uint64_t seed);

// Builds the drivable sleek anime sports coupe (body + headlights + taillights + 5-spoke wheel)
[[nodiscard]] ArcadeRaceCarMeshes build_arcade_race_car_meshes();

// Builds the golden sunrise coastal overpass vista for the Dawn Exit 8 Ascension finale
[[nodiscard]] MeshData build_dawn_overpass_mesh();

} // namespace gp::app::urban_circuit
