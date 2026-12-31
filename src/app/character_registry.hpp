#pragma once
// =============================================================================
// src/app/character_registry.hpp — Zero-Cost Character Extension Interface &
//   Central Data-Driven Registry (v0.1.14.5)
// =============================================================================
// CONTRIBUTOR / AI 3-STEP RECIPE TO ADD A NEW CHARACTER (e.g., Comic-Con Coser)
// -----------------------------------------------------------------------------
//   Step 1: Write a plain C++ mesh builder matching `BuildCharacterMeshFn`:
//               MeshData build_my_coser(const CharacterBuildContext& ctx);
//           It may synthesize a procedural SDF/parametric mesh OR load a
//           `.glb` asset via `cgltf.h` into the EXACT same flat POD `MeshData`
//           (`std::vector<rhi::Vertex3D>` + `std::vector<uint32_t>`).
//           Follow the vertex UV material channel convention below so the
//           existing 60 FPS single-draw-call NPR shader renders it with ZERO
//           virtual dispatch and ZERO format branching.
//
//   Step 2: Append ONE aggregate `CharacterSpec` entry to `kCharacterRegistry`
//           below (setting `id`, `display_name`, `category`, `theme_tag`,
//           `source_kind`, optional `asset_path`, `render_path`, capability
//           flags, default params, and `build_mesh` function pointer).
//
//   Step 3: Rebuild & verify (`gp_tests` + `/dev/character/`):
//           `/dev/character/` queries `gp_studio_list_characters_json()` at
//           startup and dynamically groups the left roster by `category` —
//           ZERO edits to `web/character.html` or `character_studio.hpp` needed!
//
// VERTEX UV MATERIAL CHANNEL CONVENTION (`prog_bunny_` / `StylizedAnimeNPR`)
// -----------------------------------------------------------------------------
//   - uv.x < -0.5f        : Textured 256x256 Anime Face (`u = -(uv.x+1), v = uv.y`)
//   - uv.x in (0.5, 1.5]  : Skin & Sheer Stocking Body (`uv.y = arm_mask`)
//   - uv.x in (1.5, 2.5]  : Silky Hair Ribbons (`uv.y = strand t in [0, 1]`)
//   - uv.x in (2.5, 3.5]  : Physical Patent-Leather Bodysuit Shell (`uv.y = front_w`)
//   - uv.x in (3.5, 4.5]  : Satin / Brocade / Lace Cloth (`uv.y = sheen`, 0 matte -> 1 bright satin)
//   - uv.x >  4.5f        : Sheer Tulle / Organza Veil (alpha blended, `uv.y = sheen`)
//   - uv.x in [-0.5, 0.5] : Accessories, Piping, Hands, Shoes, Props (`uv.y = gloss`)
//   For `StandardScene` characters (non-NPR toon shading), standard vertex color
//   and normal attributes are used directly by `draw_scene_mesh`.
// =============================================================================

#include "app/bunny_head_hair.hpp"
#include "app/bunny_sdf_body.hpp"
#include "app/exterior_mesh_builder.hpp"
#include "app/skin_compression.hpp"
#include "rhi/rhi.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace gp::app {

enum class CharacterMeshSource : uint8_t {
    Procedural = 0, // Built from C++23 SDF / parametric / low-poly builders
    GlbAsset   = 1, // Ready for future cgltf.h `.glb` asset loading into flat MeshData
};

[[nodiscard]] constexpr std::string_view character_mesh_source_name(CharacterMeshSource src) noexcept {
    switch (src) {
        case CharacterMeshSource::GlbAsset:   return "glb_asset";
        case CharacterMeshSource::Procedural:
        default:                              return "procedural";
    }
}

// Flat POD render routing tag (ZERO virtual dispatch / ZERO format branching in 60 FPS loop!)
enum class CharacterRenderPath : uint8_t {
    StandardScene    = 0, // draw_scene_mesh (classic toon / low-poly)
    StylizedAnimeNPR = 1, // draw_bunny_mesh with anime face texture + 2D SDF face shadow + outline
    StylizedUncleNPR = 2, // draw_bunny_mesh with uncle face texture (no anime outline)
};

// Data-driven per-character custom parameter descriptor (POD, zero heap alloc!)
enum class CharacterParamKind : uint8_t {
    Float = 0,
    Bool  = 1,
    Int   = 2,
};

[[nodiscard]] constexpr std::string_view character_param_kind_name(CharacterParamKind kind) noexcept {
    switch (kind) {
        case CharacterParamKind::Bool:  return "bool";
        case CharacterParamKind::Int:   return "int";
        case CharacterParamKind::Float:
        default:                        return "float";
    }
}

struct CharacterParamDef {
    std::string_view key;
    std::string_view label;
    std::string_view group;
    float min_val{0.0f};
    float max_val{1.0f};
    float step{0.01f};
    float default_val{0.0f};
    std::string_view unit{};
    CharacterParamKind kind{CharacterParamKind::Float};
};

struct CharacterCustomParamValue {
    std::string_view key;
    float value{0.0f};
};

// Context passed once at load / slider-rebuild time (NEVER per frame)
struct CharacterBuildContext {
    const bunny_sdf::CharacterGeomParams* geom{nullptr};
    BunnyEarPose ear_pose{BunnyEarPose::Upright};
    BunnyFaceStyle face_style{BunnyFaceStyle::ProceduralAnime};
    int8_t face_variant_override{-1}; // -1 = character default, 0 = ClassicAnime, 1 = NextGenAnime
    bool holding_drink{true};
    // Optional caller-cached SDF base body (nullptr => standalone one-shot bake)
    const MeshData* cached_sdf_base{nullptr};
    bunny_sdf::BakeStats* out_bake_stats{nullptr};
    // Active per-character custom parameter overrides (zero heap allocation)
    std::span<const CharacterCustomParamValue> custom_params{};
    // Active selective skin compression parameters & per-character band specs
    skin_comp::SkinCompressionParams compression{};
    std::span<const skin_comp::CompressionBandDef> compression_bands{};

    [[nodiscard]] float custom_param(std::string_view key, float fallback) const noexcept {
        for (const auto& kv : custom_params) {
            if (kv.key == key && std::isfinite(kv.value)) return kv.value;
        }
        return fallback;
    }

    [[nodiscard]] bool custom_bool(std::string_view key, bool fallback) const noexcept {
        for (const auto& kv : custom_params) {
            if (kv.key == key && std::isfinite(kv.value)) return kv.value >= 0.5f;
        }
        return fallback;
    }
};

using BuildCharacterMeshFn = MeshData (*)(const CharacterBuildContext&);

struct CharacterSpec {
    std::string_view id;
    std::string_view display_name;
    std::string_view category;
    std::string_view theme_tag;
    std::string_view subtitle;
    CharacterMeshSource source_kind{CharacterMeshSource::Procedural};
    std::string_view asset_path{};
    int variant_index{0};
    bool supports_geom_sliders{false};
    bool supports_npr_shader{false};
    bool supports_ear_face{false};
    CharacterRenderPath render_path{CharacterRenderPath::StandardScene};
    bunny_sdf::CharacterGeomParams default_geom{};
    rhi::CharacterShaderParams default_shader{};
    BuildCharacterMeshFn build_mesh{nullptr};
    uint8_t face_variant{0}; // 0 = porcelain-blue, 1 = warm-amber, 2 = warm-brown, 3 = Lilith crimson-gold
    std::span<const CharacterParamDef> custom_params{};
    uint8_t default_face_gen{0}; // 0 = ClassicAnime (bit-exact baseline), 1 = NextGenAnime
    std::span<const skin_comp::CompressionBandDef> compression_bands{};
};

} // namespace gp::app

// Character builder headers are included AFTER CharacterBuildContext is defined above
#include "app/characters/linglong_azure.hpp"
#include "app/characters/suyue_sapphire.hpp"
#include "app/characters/comic_con_cosers.hpp"
#include "app/characters/kurenai_kunoichi.hpp"
#include "app/characters/succubus_anomaly.hpp"
#include "app/characters/nocturne_cord.hpp"
#include "app/characters/shiden_empress.hpp"
#include "app/characters/sin_gluttony_guru.hpp"
#include "app/characters/sin_greed_aurea.hpp"
#include "app/characters/sin_pride_narcissa.hpp"
#include "app/characters/sin_wrath_ignis.hpp"
#include "app/characters/sin_sloth_mian.hpp"
#include "app/characters/sin_envy_cangtong.hpp"

namespace gp::app {

// =============================================================================
// Data-Driven Per-Character Custom Parameter Schemas (Generous Wide Ranges!)
// =============================================================================
inline constexpr std::array<CharacterParamDef, 4> kAnimeBunnyCustomParams = {{
    {"suit_shell_offset", "Bodysuit Thickness",  "Bodysuit & Stockings", 0.0010f, 0.0250f, 0.0002f, 0.0034f, "m", CharacterParamKind::Float},
    {"piping_radius",     "Crimson Trim Piping", "Bodysuit & Stockings", 0.0010f, 0.0250f, 0.0002f, 0.0042f, "m", CharacterParamKind::Float},
    {"stocking_enabled",  "Fishnet Stockings",   "Bodysuit & Stockings", 0.0f,    1.0f,    1.0f,    1.0f,    "",  CharacterParamKind::Bool},
    {"stocking_density",  "Stocking Density",    "Bodysuit & Stockings", 0.0f,    2.0f,    0.05f,   1.0f,    "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 3> kLinglongCustomParams = {{
    {"tulle_opacity", "Tulle Opacity", "Azure Tulle Gown", 0.05f, 1.00f, 0.02f, 0.82f, "",  CharacterParamKind::Float},
    {"skirt_flare",   "Skirt Flare",   "Azure Tulle Gown", 0.40f, 3.00f, 0.02f, 1.00f, "x", CharacterParamKind::Float},
    {"sleeve_volume", "Sleeve Volume", "Azure Tulle Gown", 0.40f, 3.00f, 0.02f, 1.00f, "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 2> kSuyueCustomParams = {{
    {"tulle_opacity", "Tulle Opacity", "Sapphire Gown", 0.05f, 1.00f, 0.02f, 0.80f, "",  CharacterParamKind::Float},
    {"sleeve_volume", "Sleeve Volume", "Sapphire Gown", 0.40f, 3.00f, 0.02f, 1.00f, "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 8> kMimiCustomParams = {{
    {"tube_bot_y",      "Tube-Top Bottom Y", "Strapless Tube-Top",  0.960f,  1.220f,  0.002f,  1.110f,  "m", CharacterParamKind::Float},
    {"tube_seam_y",     "White/Pink Seam Y", "Strapless Tube-Top",  1.020f,  1.280f,  0.002f,  1.150f,  "m", CharacterParamKind::Float},
    {"tube_top_y",      "Tube-Top Top Y",    "Strapless Tube-Top",  1.100f,  1.360f,  0.002f,  1.210f,  "m", CharacterParamKind::Float},
    {"cloth_thickness", "Cloth Thickness",   "Strapless Tube-Top",  0.0010f, 0.0250f, 0.0002f, 0.0038f, "m", CharacterParamKind::Float},
    {"skirt_length",    "Skirt Length",      "Pleated Skirt & Bow", 0.060f,  0.900f,  0.005f,  0.236f,  "m", CharacterParamKind::Float},
    {"skirt_flare",     "Skirt Flare",       "Pleated Skirt & Bow", 0.020f,  0.650f,  0.005f,  0.152f,  "m", CharacterParamKind::Float},
    {"bow_scale",       "Waist Bow Scale",   "Pleated Skirt & Bow", 0.00f,   4.50f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"cat_ear_scale",   "Cat Ear Size",      "Accessories",         0.00f,   5.00f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 18> kKurenaiCustomParams = {{
    {"front_bodice_width", "Front Bodice Width", "Kimono Top & Cut",  0.35f,   1.65f,   0.02f,   0.73f,   "x", CharacterParamKind::Float},
    {"back_bodice_width",  "Back Bodice Width",  "Kimono Top & Cut",  0.35f,   1.65f,   0.02f,   1.00f,   "x", CharacterParamKind::Float},
    {"collar_depth",       "Collar V-Depth",     "Kimono Top & Cut",  0.010f,  0.350f,  0.004f,  0.300f,  "m", CharacterParamKind::Float},
    {"lapel_width",        "White Lapel Width",  "Kimono Top & Cut",  0.00f,   3.00f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"bodice_trim_width",  "Bodice Trim Width",  "Kimono Top & Cut",  0.00f,   3.00f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"cloth_thickness",    "Cloth Thickness",    "Kimono Top & Cut",  0.0010f, 0.0300f, 0.0002f, 0.0040f, "m", CharacterParamKind::Float},
    {"front_skirt_width",  "Front Skirt Width",  "Skirt & Obi",       0.040f,  0.450f,  0.005f,  0.090f,  "m", CharacterParamKind::Float},
    {"back_skirt_width",   "Back Skirt Width",   "Skirt & Obi",       0.040f,  0.450f,  0.005f,  0.100f,  "m", CharacterParamKind::Float},
    {"front_hem_length",   "Front Skirt Length", "Skirt & Obi",       0.050f,  1.200f,  0.010f,  0.275f,  "m", CharacterParamKind::Float},
    {"back_hem_length",    "Back Skirt Length",  "Skirt & Obi",       0.050f,  1.200f,  0.010f,  0.275f,  "m", CharacterParamKind::Float},
    {"skirt_flare",        "Skirt Flare",        "Skirt & Obi",      -0.080f,  0.450f,  0.005f,  0.000f,  "m", CharacterParamKind::Float},
    {"obi_height",         "Obi Sash Height",    "Skirt & Obi",       0.030f,  0.380f,  0.004f,  0.112f,  "m", CharacterParamKind::Float},
    {"back_bow_scale",     "Back Bow Scale",     "Skirt & Obi",       0.00f,   4.50f,   0.05f,   1.05f,   "x", CharacterParamKind::Float},
    {"shorts_top_y",       "Shorts Top Y",       "Undershorts",       0.810f,  0.945f,  0.002f,  0.862f,  "m", CharacterParamKind::Float},
    {"shorts_front_arch",  "Shorts Front Arch",  "Undershorts",      -0.030f,  0.040f,  0.002f,  0.026f,  "m", CharacterParamKind::Float},
    {"shorts_back_cut",    "Shorts Back Cut",    "Undershorts",      -0.045f,  0.050f,  0.002f,  0.023f,  "m", CharacterParamKind::Float},
    {"ponytail_length",    "Ponytail Length",    "Hair & Fan Prop",   0.20f,   3.50f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"fan_scale",          "Folding Fan Scale",  "Hair & Fan Prop",   0.00f,   15.00f,  0.10f,   1.00f,   "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 11> kSuccubusCustomParams = {{
    {"horn_scale",      "Curved Horn Scale", "Supernatural Anatomy", 0.00f,   4.00f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"wing_scale",      "Bat Wing Scale",    "Supernatural Anatomy", 0.00f,   4.00f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"wing_spread",     "Wing Fold / Spread","Supernatural Anatomy", 0.00f,   2.20f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"tail_scale",      "Succubus Tail Scale","Supernatural Anatomy",0.00f,   3.50f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"dress_length",    "Slit Skirt Length", "Cutout Dress & Veil",  0.100f,  1.150f,  0.010f,  0.360f,  "m", CharacterParamKind::Float},
    {"dress_width",     "Veil & Skirt Flare","Cutout Dress & Veil",  0.40f,   2.40f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"tulle_alpha",     "Sheer Tulle Alpha", "Cutout Dress & Veil",  0.00f,   1.00f,   0.02f,   0.62f,   "",  CharacterParamKind::Float},
    {"cloth_thickness", "Cloth Thickness",   "Cutout Dress & Veil",  0.0010f, 0.0250f, 0.0002f, 0.0038f, "m", CharacterParamKind::Float},
    {"hair_length",     "Flowing Hair Length","Hair",                0.30f,   2.60f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"heart_vfx_scale", "Shattered Hearts",  "Ghostly VFX & Hover",  0.00f,   2.20f,   0.05f,   1.00f,   "x", CharacterParamKind::Float},
    {"hover_height",    "Hover Elevation",   "Ghostly VFX & Hover",  0.000f,  0.120f,  0.005f,  0.045f,  "m", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 5> kGluttonyCustomParams = {{
    {"raincoat_alpha",         "Vinyl Raincoat Alpha", "Convenience Ghost Outfit", 0.00f,  1.00f, 0.02f, 0.48f, "",  CharacterParamKind::Float},
    {"syrup_hair_glow",        "Syrup Hair Glow",      "Hair & Fizz VFX",          0.00f,  2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"prop_scale",             "Ramen & Soda Props",   "Signature Props",          0.00f,  1.80f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"pulltab_necklace_scale", "Pull-Tab Choker",      "Signature Props",          0.00f,  1.80f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"skirt_length",           "Pleated Skirt Length", "Convenience Ghost Outfit", 0.160f, 0.550f,0.010f,0.290f,"m", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 5> kGreedCustomParams = {{
    {"mask_scale",       "Cracked Gilded Mask", "Aristocrat Accessories", 0.00f, 1.60f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"coin_halo_scale",  "Golden Coin Halo",    "Ghostly VFX",            0.00f, 2.20f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"shard_hem_spread", "Shattering Hem",      "Cheongsam & Shards",     0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"sleeve_alpha",     "Smoke Sleeve Alpha",  "Cheongsam & Shards",     0.00f, 1.00f, 0.02f, 0.58f, "",  CharacterParamKind::Float},
    {"nail_guard_scale", "Golden Nail Guards",  "Aristocrat Accessories", 0.00f, 1.80f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 5> kPrideCustomParams = {{
    {"mirror_scale", "Shattered Baroque Mirror", "Ghostly VFX & Hover", 0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"crack_glow",   "Cyan Porcelain Cracks",    "Ghostly VFX & Hover", 0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"cloak_flare",  "Peacock Cloak Flare",      "Royal Gown & Cloak",  0.50f,  1.80f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"collar_scale", "High Upturned Collar",     "Royal Gown & Cloak",  0.00f,  1.60f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"hover_height", "Hover Elevation",          "Ghostly VFX & Hover", 0.000f, 0.120f, 0.005f, 0.045f, "m", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 5> kWrathCustomParams = {{
    {"flame_intensity",   "Flame Arcs & Embers",   "Biker Flame VFX",  0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"shard_orbit_scale", "Tail-Light Shards",     "Biker Flame VFX",  0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"eyepatch_glow",     "STOP Eyepatch Glow",    "Head & Hair",      0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"ponytail_length",   "Flaming Ponytail",      "Head & Hair",      0.50f, 1.80f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"jacket_drape",      "Half-Off Biker Jacket", "Biker Gear",       0.00f, 1.50f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 14> kSlothCustomParams = {{
    {"collar_width",      "Collar Width",       "White Sleep Dress",       0.00f,  1.00f,  0.02f,  0.55f,  "",  CharacterParamKind::Float},
    {"collar_depth",      "Collar Scoop Depth", "White Sleep Dress",       0.00f,  1.00f,  0.02f,  0.64f,  "",  CharacterParamKind::Float},
    {"shoulder_slip",     "Off-Shoulder Slip",  "White Sleep Dress",      -1.00f,  1.00f,  0.02f,  0.00f,  "",  CharacterParamKind::Float},
    {"dress_looseness",   "Dress Looseness",    "White Sleep Dress",       0.00f,  1.00f,  0.02f,  0.60f,  "",  CharacterParamKind::Float},
    {"dress_length",      "Dress Length",       "White Sleep Dress",       0.42f,  1.15f,  0.01f,  0.78f,  "m", CharacterParamKind::Float},
    {"sleep_dress_alpha", "Sleep Dress Alpha",  "White Sleep Dress",       0.00f,  1.00f,  0.02f,  0.86f,  "",  CharacterParamKind::Float},
    {"gravity_drape",     "Gravity Drape",      "White Sleep Dress",       0.00f,  1.50f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"cardigan_visible",  "Wear Knit Cardigan", "Oversized Knit Cardigan", 0.0f,   1.0f,   1.0f,   1.0f,   "",  CharacterParamKind::Bool},
    {"cardigan_alpha",    "Cardigan Opacity",   "Oversized Knit Cardigan", 0.00f,  1.00f,  0.02f,  1.00f,  "",  CharacterParamKind::Float},
    {"cardigan_openness", "Cardigan Openness",  "Oversized Knit Cardigan", 0.00f,  1.00f,  0.02f,  0.55f,  "",  CharacterParamKind::Float},
    {"cardigan_length",   "Cardigan Length",    "Oversized Knit Cardigan", 0.50f,  1.80f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"clock_halo_scale",  "04:44 Clock Halo",   "Ghostly VFX & Hover",     0.00f,  2.20f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"feather_density",   "Pillow Feathers",    "Ghostly VFX & Hover",     0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"hover_height",      "Hover Elevation",    "Ghostly VFX & Hover",     0.000f, 0.140f, 0.005f, 0.055f, "m", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 5> kEnvyCustomParams = {{
    {"marionette_scale",     "Jade Marionette Rig", "Marionette VFX",     0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"skirt_flare",          "Lolita Skirt Flare",  "Gothic Lolita Dress",0.60f, 1.80f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"stocking_alpha",       "Stocking Opacity",    "Gothic Lolita Dress",0.00f, 1.00f, 0.02f, 0.72f, "",  CharacterParamKind::Float},
    {"bjd_joint_visibility", "BJD Doll Joint Seams","Doll Anatomy",       0.00f, 1.50f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
    {"emerald_glow",         "Emerald Glow & Mist", "Marionette VFX",     0.00f, 2.00f, 0.05f, 1.00f, "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 12> kNocturneCordCustomParams = {{
    {"cord_thickness",    "Black Cord Thickness", "Cord Harness",         0.40f,   2.60f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"bandeau_top_y",     "Bandeau Top Y",        "Minimal Coverage",     1.060f,  1.340f, 0.002f, 1.210f, "m", CharacterParamKind::Float},
    {"bandeau_bot_y",     "Bandeau Bottom Y",     "Minimal Coverage",     0.980f,  1.260f, 0.002f, 1.150f, "m", CharacterParamKind::Float},
    {"shorts_top_y",      "Shorts Top Y",         "Minimal Coverage",     0.810f,  0.920f, 0.002f, 0.862f, "m", CharacterParamKind::Float},
    {"shorts_front_cut",  "Shorts Front Cut",     "Minimal Coverage",    -0.035f,  0.045f, 0.002f, 0.006f, "m", CharacterParamKind::Float},
    {"shorts_front_arch", "Shorts Front Arch",    "Minimal Coverage",    -0.030f,  0.040f, 0.002f, 0.026f, "m", CharacterParamKind::Float},
    {"shorts_back_cut",   "Shorts Back Cut",      "Minimal Coverage",    -0.045f,  0.050f, 0.002f, 0.023f, "m", CharacterParamKind::Float},
    {"horn_scale",        "Obsidian Horn Scale",  "Supernatural Anatomy", 0.00f,   4.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"wing_scale",        "Bat Wing Scale",       "Supernatural Anatomy", 0.00f,   4.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"wing_spread",       "Wing Fold / Spread",   "Supernatural Anatomy", 0.00f,   2.20f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"tail_length",       "Heart Tail Length",    "Supernatural Anatomy", 0.00f,   3.50f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"hair_length",       "Flowing Hair Length",  "Hair",                 0.30f,   2.60f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
}};

inline constexpr std::array<CharacterParamDef, 18> kShidenCustomParams = {{
    {"tulle_alpha",         "Sheer Shoulder Yoke",    "Kimono & Armor",    0.00f,  1.00f,  0.02f,  0.58f,  "",  CharacterParamKind::Float},
    {"keyhole_openness",    "Chest Keyhole Reveal",   "Kimono & Armor",    0.00f,  1.60f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"collar_height",       "Mandarin Collar Height", "Kimono & Armor",    0.00f,  1.50f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"sleeve_flare",        "Right Sleeve Flare",     "Kimono & Armor",    0.40f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"sleeve_sheer_alpha",  "Left Sheer Sleeve",      "Kimono & Armor",    0.00f,  1.00f,  0.02f,  0.58f,  "",  CharacterParamKind::Float},
    {"pauldron_scale",      "Left Pauldron Scale",    "Kimono & Armor",    0.00f,  2.20f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"skirt_length",        "Kimono Skirt Length",    "Kimono & Armor",    0.140f, 0.850f, 0.010f, 0.330f, "m", CharacterParamKind::Float},
    {"skirt_width",         "Kimono Skirt Flare",     "Kimono & Armor",    0.50f,  2.20f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"braid_length",        "Braided Ponytail",       "Hair & Halo VFX",   0.30f,  2.40f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"braid_thickness",     "Braid Thickness",        "Hair & Halo VFX",   0.50f,  1.80f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"braid_side_sweep",    "Braid Side Sweep",       "Hair & Halo VFX",  -1.00f,  1.00f,  0.05f,  0.00f,  "",  CharacterParamKind::Float},
    {"kanzashi_scale",      "Fan-Crescent Kanzashi",  "Hair & Halo VFX",   0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"halo_scale",          "Violet Electro Halo",    "Hair & Halo VFX",   0.00f,  2.40f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"halo_jaggedness",     "Halo Lightning Crackle", "Hair & Halo VFX",   0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"obi_bow_scale",       "Back Obi Bow & Sashes",  "Accessories & Fit", 0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"obi_medallion_scale", "Front Obi Medallion",    "Accessories & Fit", 0.00f,  2.00f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"tassel_scale",        "Gold & Red Tassels",     "Accessories & Fit", 0.00f,  2.50f,  0.05f,  1.00f,  "x", CharacterParamKind::Float},
    {"stocking_alpha",      "Sheer Stocking Opacity", "Accessories & Fit", 0.00f,  1.00f,  0.02f,  0.78f,  "",  CharacterParamKind::Float},
}};

// =============================================================================
// Selective Opt-In Skin Compression Band Registrations (Per Character!)
//   Every non-cord band explicitly records its resting inner-surface clearance
//   (`default_inner_clearance_m`) matching its actual rendered garment shell!
// =============================================================================
inline constexpr std::array<skin_comp::CompressionBandDef, 2> kAnimeBunnyCompressionBands = {{
    {"bodysuit_top",  "Bodysuit Neckline Rim", skin_comp::BandRegion::BodysuitTopCut,
     1.22f, -1.0f, 0.010f, 0.024f, 0.0030f, 0.44f, 0.28f, 0.080f, 0.0f, kPi + 1.0f, false, false, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0034f},
    {"bodysuit_legs", "Bodysuit High-Cut Legs", skin_comp::BandRegion::BodysuitLegCut,
     0.82f, -1.0f, 0.010f, 0.024f, 0.0030f, 0.36f, 0.42f, 0.085f, 0.0f, kPi + 1.0f, false, false, 1.0f, skin_comp::SquishSide::BelowOnly, 0.0034f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 2> kMimiCompressionBands = {{
    {"tube_top_rim", "Tube-Top Upper Rim", skin_comp::BandRegion::TorsoY,
     1.210f, -1.0f, 0.010f, 0.026f, 0.0038f, 0.46f, 0.30f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0016f},
    {"tube_bot_rim", "Tube-Top Lower Rim", skin_comp::BandRegion::TorsoY,
     1.110f, -1.0f, 0.010f, 0.024f, 0.0034f, 0.30f, 0.44f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::BelowOnly, 0.0016f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 2> kKurenaiCompressionBands = {{
    {"obi_waist", "Obi Sash Waist Rim", skin_comp::BandRegion::TorsoY,
     1.016f, -1.0f, 0.044f, 0.032f, 0.0044f, 0.44f, 0.42f, 0.090f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0050f},
    {"armbands",  "Upper Armbands",     skin_comp::BandRegion::BothArmsY,
     1.258f, -1.0f, 0.014f, 0.022f, 0.0034f, 0.40f, 0.38f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0055f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 5> kSuccubusCompressionBands = {{
    {"stocking_cuff",    "Thigh-High Stocking Cuffs", skin_comp::BandRegion::BothLegsY,
     0.597f, 0.573f, 0.010f, 0.026f, 0.0048f, 0.46f, 0.34f, 0.100f, 0.0f, kPi + 1.0f, false, true,  1.0f, skin_comp::SquishSide::AboveOnly, 0.0012f},
    {"garter_straps",    "Garter Straps (Optional)",  skin_comp::BandRegion::BothLegsY,
     0.735f, 0.720f, 0.007f, 0.016f, 0.0028f, 0.38f, 0.36f, 0.075f, 1.10f, 0.95f,     false, false, 1.0f, skin_comp::SquishSide::Both,      0.0036f},
    {"corset_top",       "Corset Top Rim",            skin_comp::BandRegion::TorsoY,
     1.248f, -1.0f,  0.010f, 0.024f, 0.0034f, 0.44f, 0.28f, 0.080f, 0.0f, 1.35f,      false, true,  1.0f, skin_comp::SquishSide::AboveOnly, 0.0014f},
    {"corset_waist",     "Corset Waist Belt",         skin_comp::BandRegion::TorsoY,
     0.968f, -1.0f,  0.018f, 0.030f, 0.0048f, 0.42f, 0.44f, 0.095f, 0.0f, kPi + 1.0f, false, true,  1.0f, skin_comp::SquishSide::Both,      0.0014f},
    {"side_back_straps", "Side-Waist & Back Straps",  skin_comp::BandRegion::TorsoY,
     1.046f, -1.0f,  0.013f, 0.024f, 0.0035f, 0.38f, 0.38f, 0.085f, 1.95f, 1.25f,     true,  true,  1.0f, skin_comp::SquishSide::Both,      0.0036f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 10> kNocturneCordCompressionBands = {{
    {"neck_cord",          "Neck Choker Cord",        skin_comp::BandRegion::TorsoY,
     1.386f, -1.0f,  0.009f,  0.020f, 0.0036f, 0.38f, 0.38f, 0.110f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"upper_chest_cord",   "Upper Chest Harness Cord", skin_comp::BandRegion::TorsoXCross,
     1.288f,  0.055f, 0.009f, 0.022f, 0.0044f, 0.44f, 0.42f, 0.115f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"bandeau_top",        "Bandeau Top Rim",         skin_comp::BandRegion::TorsoY,
     1.232f, -1.0f,  0.009f,  0.024f, 0.0038f, 0.44f, 0.28f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0018f},
    {"bandeau_bot",        "Bandeau Bottom Rim",      skin_comp::BandRegion::TorsoY,
     1.148f, -1.0f,  0.009f,  0.022f, 0.0034f, 0.28f, 0.42f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::BelowOnly, 0.0018f},
    {"rib_harness_cord",   "Ribcage Diamond Cord",    skin_comp::BandRegion::TorsoXCross,
     1.110f,  0.068f, 0.009f, 0.022f, 0.0048f, 0.46f, 0.44f, 0.120f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"waist_cord",         "Waist Cinch Cord",        skin_comp::BandRegion::TorsoY,
     1.008f, -1.0f,  0.010f,  0.024f, 0.0054f, 0.48f, 0.46f, 0.125f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"hip_cord",           "Hip Strap Cord",          skin_comp::BandRegion::TorsoY,
     0.888f, -1.0f,  0.010f,  0.022f, 0.0052f, 0.46f, 0.44f, 0.120f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"shorts_leg_rim",     "Shorts Inguinal Leg Rim", skin_comp::BandRegion::TorsoY,
     0.800f, -1.0f,  0.007f,  0.015f, 0.0030f, 0.25f, 0.38f, 0.070f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::BelowOnly, 0.0018f},
    {"thigh_garter_cords", "Thigh Garter Cords",      skin_comp::BandRegion::BothLegsDualY,
     0.655f,  0.585f, 0.0075f, 0.016f, 0.0052f, 0.46f, 0.42f, 0.125f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
    {"arm_cords",          "Arm Wrap Cords",          skin_comp::BandRegion::BothArmsDualY,
     1.242f,  1.045f, 0.009f, 0.020f, 0.0038f, 0.42f, 0.40f, 0.110f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both,      0.0000f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 3> kShidenCompressionBands = {{
    {"obi_waist_rim", "Obi Waist Rim",           skin_comp::BandRegion::TorsoY,
     0.990f, -1.0f, 0.052f, 0.032f, 0.0044f, 0.44f, 0.40f, 0.095f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0055f},
    {"collar_rim",    "High Collar Rim",         skin_comp::BandRegion::TorsoY,
     1.388f, -1.0f, 0.014f, 0.020f, 0.0036f, 0.34f, 0.36f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0026f},
    {"sleeve_cuff",   "Fitted Sleeve Wrist Cuff", skin_comp::BandRegion::BothArmsY,
     0.968f, -1.0f, 0.014f, 0.022f, 0.0032f, 0.40f, 0.32f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0012f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 1> kGluttonyCompressionBands = {{
    {"sock_cuffs", "Knee-High Sock Cuffs", skin_comp::BandRegion::BothLegsY,
     0.465f, 0.375f, 0.010f, 0.022f, 0.0036f, 0.42f, 0.30f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0020f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 2> kGreedCompressionBands = {{
    {"collar_rim", "Cheongsam Collar Rim", skin_comp::BandRegion::TorsoY,
     1.380f, -1.0f, 0.012f, 0.020f, 0.0032f, 0.34f, 0.34f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0045f},
    {"waist_fit",  "Cheongsam Waist Fit",  skin_comp::BandRegion::TorsoY,
     1.020f, -1.0f, 0.024f, 0.028f, 0.0038f, 0.40f, 0.40f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0042f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 1> kPrideCompressionBands = {{
    {"gown_bodice_rim", "Gown Bodice Rim", skin_comp::BandRegion::TorsoY,
     1.245f, -1.0f, 0.012f, 0.024f, 0.0032f, 0.42f, 0.28f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0045f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 2> kWrathCompressionBands = {{
    {"tank_rim",   "Tank Top Lower Rim", skin_comp::BandRegion::TorsoY,
     1.068f, -1.0f, 0.010f, 0.022f, 0.0032f, 0.32f, 0.38f, 0.080f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::BelowOnly, 0.0042f},
    {"belt_waist", "Biker Pants Waist",  skin_comp::BandRegion::TorsoY,
     0.960f, -1.0f, 0.014f, 0.026f, 0.0038f, 0.42f, 0.36f, 0.085f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0045f},
}};

inline constexpr std::array<skin_comp::CompressionBandDef, 2> kEnvyCompressionBands = {{
    {"stocking_cuff", "Thigh-High Stocking Cuffs", skin_comp::BandRegion::BothLegsY,
     0.620f, 0.620f, 0.010f, 0.024f, 0.0042f, 0.44f, 0.32f, 0.090f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::AboveOnly, 0.0020f},
    {"corset_waist",  "Lolita Corset Waist",       skin_comp::BandRegion::TorsoY,
     0.965f, -1.0f,  0.020f, 0.028f, 0.0042f, 0.42f, 0.42f, 0.090f, 0.0f, kPi + 1.0f, false, true, 1.0f, skin_comp::SquishSide::Both, 0.0042f},
}};

// Unified face recipe lookup for all extra Seven Deadly Sins ghost face variants (5..10)!
[[nodiscard]] inline bunny_head::BunnyHeadRecipe sin_ghost_face_recipe(
    std::size_t sin_slot,
    bunny_head::AnimeFaceVariant variant = bunny_head::AnimeFaceVariant::NextGenAnime) noexcept
{
    switch (sin_slot) {
        case 0u: return sin_gluttony::face_recipe(variant); // face_variant == 5 (Gluttony / Guru)
        case 1u: return sin_greed::face_recipe(variant);    // face_variant == 6 (Greed / Aurea)
        case 2u: return sin_pride::face_recipe(variant);    // face_variant == 7 (Pride / Narcissa)
        case 3u: return sin_wrath::face_recipe(variant);    // face_variant == 8 (Wrath / Ignis)
        case 4u: return sin_sloth::face_recipe(variant);    // face_variant == 9 (Sloth / Mian)
        case 5u: return sin_envy::face_recipe(variant);     // face_variant == 10 (Envy / Cangtong)
        default: return succubus::face_recipe(variant);     // face_variant == 3 (Lust / Lilith)
    }
}

[[nodiscard]] constexpr bunny_sdf::CharacterGeomParams make_kurenai_default_geom() noexcept {
    bunny_sdf::CharacterGeomParams g{};
    g.body.spine_sway_x = 0.0f;
    g.body.spine_sway_z = 0.0f;
    return g;
}

[[nodiscard]] constexpr bunny_sdf::CharacterGeomParams make_succubus_default_geom() noexcept {
    bunny_sdf::CharacterGeomParams g{};
    g.body.spine_sway_x = 0.0f;
    g.body.spine_sway_z = 0.0f;
    return g;
}

[[nodiscard]] constexpr rhi::CharacterShaderParams make_sloth_default_shader() noexcept {
    rhi::CharacterShaderParams s{};
    s.cleavage_y_hi0 = 1.284f;
    s.cleavage_y_hi1 = 1.334f;
    s.cleavage_line_y_hi = 1.334f;
    return s;
}

[[nodiscard]] constexpr bunny_sdf::CharacterGeomParams make_vespera_default_geom() noexcept {
    bunny_sdf::CharacterGeomParams g = make_succubus_default_geom();
    g.lobe_rx = 0.085f;
    g.lobe_ry = 0.083f;
    g.lobe_rz = 0.102f;
    return g;
}

[[nodiscard]] constexpr rhi::CharacterShaderParams make_vespera_default_shader() noexcept {
    rhi::CharacterShaderParams s{};
    s.cleavage_line_opacity = 0.39f;
    return s;
}

// =============================================================================
// Built-in Character Mesh Builders (All emit identical flat POD `MeshData`)
// =============================================================================
namespace detail {

[[nodiscard]] inline MeshData build_anime_bunny_with_cut(
    const CharacterBuildContext& ctx,
    bunny_sdf::BunnyOutfitCut cut)
{
    const bunny_sdf::CharacterGeomParams gp = ctx.geom ? *ctx.geom : bunny_sdf::CharacterGeomParams{};
    bunny_head::BunnyCharacterRecipe recipe{};
    recipe.body.cut = cut;
    recipe.body.holding_tray_drink = ctx.holding_drink;
    recipe.head.face_style = ctx.face_style;
    recipe.head.face_variant = (ctx.face_variant_override == 1)
        ? bunny_head::AnimeFaceVariant::NextGenAnime
        : bunny_head::AnimeFaceVariant::ClassicAnime;
    recipe.head.ear_pose = ctx.ear_pose;

    bunny_sdf::BunnyOutfitCustomParams custom{};
    custom.suit_shell_offset = ctx.custom_param("suit_shell_offset", 0.0034f);
    custom.piping_radius     = ctx.custom_param("piping_radius",     0.0042f);
    custom.stocking_enabled  = ctx.custom_bool("stocking_enabled",   true);
    custom.stocking_density  = ctx.custom_param("stocking_density",  1.00f);

    const std::span<const skin_comp::CompressionBandDef> bands =
        ctx.compression_bands.empty() ? std::span<const skin_comp::CompressionBandDef>(kAnimeBunnyCompressionBands) : ctx.compression_bands;

    if (ctx.cached_sdf_base) {
        return bunny_head::assemble_stylized_bunny_from_base(*ctx.cached_sdf_base, recipe, gp, custom, bands, ctx.compression);
    }
    const MeshData base = bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    return bunny_head::assemble_stylized_bunny_from_base(base, recipe, gp, custom, bands, ctx.compression);
}

[[nodiscard]] inline MeshData build_char_anime_straight_drop(const CharacterBuildContext& ctx) {
    return build_anime_bunny_with_cut(ctx, bunny_sdf::BunnyOutfitCut::StraightDrop);
}

[[nodiscard]] inline MeshData build_char_anime_high_scoop(const CharacterBuildContext& ctx) {
    return build_anime_bunny_with_cut(ctx, bunny_sdf::BunnyOutfitCut::HighScoop);
}

[[nodiscard]] inline MeshData build_char_classic_deadpan(const CharacterBuildContext& ctx) {
    return build_bunny_girl_npc_mesh(ctx.holding_drink);
}

[[nodiscard]] inline MeshData build_char_retro_ellipsoid(const CharacterBuildContext& ctx) {
    return build_retro_v0110_bunny_girl_npc_mesh(ctx.holding_drink, ctx.ear_pose);
}

[[nodiscard]] inline MeshData build_char_greasy_uncle(const CharacterBuildContext& ctx) {
    return build_greasy_uncle_bunny_mesh(ctx.holding_drink);
}

} // namespace detail

// =============================================================================
// Central Data-Driven Character Registry Table
// (Append upcoming Comic-Con Cosers, School NPCs, or GlbAsset characters here!)
// =============================================================================
inline constexpr std::array<CharacterSpec, 22> kCharacterRegistry = {{
    {
        "anime_straight_drop",
        "Anime Bunny — StraightDrop",
        "Nightclub",
        "nightclub",
        "34% · Lower Twin-Triangle Cut · SDF + NPR",
        CharacterMeshSource::Procedural,
        "",
        1,
        true,
        true,
        true,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &detail::build_char_anime_straight_drop,
        0,
        kAnimeBunnyCustomParams,
        0,
        kAnimeBunnyCompressionBands
    },
    {
        "anime_high_scoop",
        "Anime Bunny — Scooped",
        "Nightclub",
        "nightclub",
        "34% · Taller Scooped Cut · SDF + NPR",
        CharacterMeshSource::Procedural,
        "",
        2,
        true,
        true,
        true,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &detail::build_char_anime_high_scoop,
        0,
        kAnimeBunnyCustomParams,
        0,
        kAnimeBunnyCompressionBands
    },
    {
        "classic_deadpan",
        "Classic Deadpan Bunny",
        "Nightclub",
        "nightclub",
        "15% · Original Deadpan Male Gag",
        CharacterMeshSource::Procedural,
        "",
        0,
        false,
        false,
        false,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &detail::build_char_classic_deadpan
    },
    {
        "retro_ellipsoid",
        "Retro v0.1.10 Ellipsoid",
        "Nightclub",
        "nightclub",
        "2% · Nostalgic Pure-Ellipsoid Easter Egg",
        CharacterMeshSource::Procedural,
        "",
        3,
        false,
        false,
        true,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &detail::build_char_retro_ellipsoid
    },
    {
        "greasy_uncle",
        "Mustachioed Uncle Bunny",
        "Nightclub",
        "nightclub",
        "15% · Dad-Bod + Handlebar Mustache",
        CharacterMeshSource::Procedural,
        "",
        4,
        false,
        true,
        false,
        CharacterRenderPath::StylizedUncleNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &detail::build_char_greasy_uncle
    },
    {
        "linglong_azure",
        "Linglong — Azure Tassel",
        "Showcase",
        "showcase",
        "Sheer Cobalt Tulle Gown · Navy Lace & Gold Filigree · Chin-Length Bob & Tassels",
        CharacterMeshSource::Procedural,
        "",
        5,
        false,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &linglong::build_linglong_azure,
        1,
        kLinglongCustomParams
    },
    {
        "suyue_sapphire",
        "Suyue — Sapphire Filigree",
        "Showcase",
        "showcase",
        "Cobalt Satin Halter & Sheer Tulle Gown · Navy Brocade & Gold Filigree · Chin-Length Bob",
        CharacterMeshSource::Procedural,
        "",
        6,
        false,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &suyue::build_suyue_sapphire,
        2,
        kSuyueCustomParams
    },
    {
        "coser_maid_crossdresser",
        "Big Bro Sakura — Maid Crossdresser",
        "ComicCon",
        "comic_con",
        "Maid-Cafe Pop-Up · Broad-Shouldered Frilly Maid + Pink Twin-Tails",
        CharacterMeshSource::Procedural,
        "",
        7,
        false,
        false,
        false,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_maid_crossdresser,
        0
    },
    {
        "coser_magical_uncle",
        "Uncle Starlight — Magical Girl",
        "ComicCon",
        "comic_con",
        "Photo Plaza · Mustachioed Dad-Bod + Pastel Frilly Dress & Star Wand",
        CharacterMeshSource::Procedural,
        "",
        8,
        false,
        false,
        false,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_magical_uncle,
        0
    },
    {
        "coser_cyber_swordsman",
        "Zero-Blade — Cyber-Mecha Ronin",
        "ComicCon",
        "comic_con",
        "Commercial A1 · Glowing Cyan Visor, Pauldron & Inspected Foam Katana",
        CharacterMeshSource::Procedural,
        "",
        9,
        false,
        false,
        false,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_cyber_swordsman,
        0
    },
    {
        "coser_sailor_bro",
        "Senpai Kev — Seifuku Crossdresser",
        "ComicCon",
        "comic_con",
        "Restroom Queue · 1.88m Gym-Bro in JK Sailor Uniform w/ Merch Bag",
        CharacterMeshSource::Procedural,
        "",
        10,
        false,
        false,
        false,
        CharacterRenderPath::StandardScene,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_sailor_bro,
        0
    },
    {
        "coser_neko_idol",
        "Mimi — Starlight Neko Idol",
        "ComicCon",
        "comic_con",
        "Center Stage · Stylized Anime NPR + 3D Strapless Tube-Top, Pleated Skirt & Cat Ears",
        CharacterMeshSource::Procedural,
        "",
        11,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_neko_idol,
        0,
        kMimiCustomParams,
        0,
        kMimiCompressionBands
    },
    {
        "kurenai_kunoichi",
        "Kurenai — Crimson Kunoichi",
        "ComicCon",
        "comic_con",
        "Showcase Coser · 3D Short-Kimono, Obi Back Bow, High Ponytail & Folding Fan",
        CharacterMeshSource::Procedural,
        "",
        12,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_kurenai_default_geom(),
        rhi::CharacterShaderParams{},
        &kurenai::build_kurenai_kunoichi,
        1,
        kKurenaiCustomParams,
        0,
        kKurenaiCompressionBands
    },
    {
        "succubus_anomaly",
        "Lilith — Urban Anomaly Succubus",
        "UrbanAnomaly",
        "urban_circuit",
        "Seven Deadly Sins Guide · Next-Gen Face · Open-Back Cutouts, Bat Wings, Horns & Sheer Veil",
        CharacterMeshSource::Procedural,
        "",
        13,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &succubus::build_succubus_anomaly,
        3,
        kSuccubusCustomParams,
        1,
        kSuccubusCompressionBands
    },
    {
        "nocturne_cord",
        "Vespera — Black-Cord Succubus",
        "Showcase",
        "showcase",
        "Skin Compression Stress-Test · 7 Cord Bands · Gold/Silver O-Rings · Horns, Wings & Tail",
        CharacterMeshSource::Procedural,
        "",
        14,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_vespera_default_geom(),
        make_vespera_default_shader(),
        &nocturne_cord::build_nocturne_cord,
        3,
        kNocturneCordCustomParams,
        1,
        kNocturneCordCompressionBands
    },
    {
        "shiden_empress",
        "Shiden — Violet Electro Empress",
        "Showcase",
        "showcase",
        "Next-Gen Face & Beauty Mark · Sheer Yoke & Sleeve · Asymmetric Pauldron, Blossom Hairpiece & Halo",
        CharacterMeshSource::Procedural,
        "",
        15,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &shiden_empress::build_shiden_empress,
        4,
        kShidenCustomParams,
        1,
        kShidenCompressionBands
    },
    {
        "sin_gluttony_guru",
        "Guru — Gluttony (Sugar-Frost)",
        "UrbanAnomaly",
        "urban_circuit",
        "24H Convenience Ghost · Melting Syrup Twin-Tails · Clear Neon Raincoat · Ramen & Soda",
        CharacterMeshSource::Procedural,
        "",
        16,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &sin_gluttony::build_sin_gluttony_guru,
        5,
        kGluttonyCustomParams,
        1,
        kGluttonyCompressionBands
    },
    {
        "sin_greed_aurea",
        "Aurea — Greed (Mammon)",
        "UrbanAnomaly",
        "urban_circuit",
        "Arcade Coin-Plaza Ghost · Cracked Gilded Half-Mask · Gold Cheongsam · Shattering Shard Hem",
        CharacterMeshSource::Procedural,
        "",
        17,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &sin_greed::build_sin_greed_aurea,
        6,
        kGreedCustomParams,
        1,
        kGreedCompressionBands
    },
    {
        "sin_pride_narcissa",
        "Narcissa — Pride (Mirror Maiden)",
        "UrbanAnomaly",
        "urban_circuit",
        "Cafe Mirror Ghost · Hovering White Gown · Peacock Cloak · Cyan Cracks & Shattered Baroque Mirror",
        CharacterMeshSource::Procedural,
        "",
        18,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &sin_pride::build_sin_pride_narcissa,
        7,
        kPrideCustomParams,
        1,
        kPrideCompressionBands
    },
    {
        "sin_wrath_ignis",
        "Ignis — Wrath (Crimson Brake)",
        "UrbanAnomaly",
        "urban_circuit",
        "Drift-Garage Biker Ghost · Flaming Ponytail · STOP Eyepatch · Floating Burning Sleeve & Shards",
        CharacterMeshSource::Procedural,
        "",
        19,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &sin_wrath::build_sin_wrath_ignis,
        8,
        kWrathCustomParams,
        1,
        kWrathCompressionBands
    },
    {
        "sin_sloth_mian",
        "Mian — Sloth (Slumber 04:44)",
        "UrbanAnomaly",
        "urban_circuit",
        "Dead-End Escalator Ghost · Barefoot Hovering · Draped White Sleep Dress + Toggleable Knit Cardigan",
        CharacterMeshSource::Procedural,
        "",
        20,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        make_sloth_default_shader(),
        &sin_sloth::build_sin_sloth_mian,
        9,
        kSlothCustomParams,
        1,
        {}
    },
    {
        "sin_envy_cangtong",
        "Cangtong — Envy (Jade Doll)",
        "UrbanAnomaly",
        "urban_circuit",
        "Collectibles BJD Ghost · Emerald Gothic Lolita · Doll Joint Seams & Jade Marionette Crossbars",
        CharacterMeshSource::Procedural,
        "",
        21,
        true,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        make_succubus_default_geom(),
        rhi::CharacterShaderParams{},
        &sin_envy::build_sin_envy_cangtong,
        10,
        kEnvyCustomParams,
        1,
        kEnvyCompressionBands
    }
}};

// =============================================================================
// Zero-Overhead Central CharacterRegistry Query & Builder Facade
// =============================================================================
struct CharacterRegistry {
    [[nodiscard]] static constexpr std::span<const CharacterSpec> all() noexcept {
        return kCharacterRegistry;
    }

    [[nodiscard]] static constexpr std::size_t count() noexcept {
        return kCharacterRegistry.size();
    }

    [[nodiscard]] static constexpr const CharacterSpec* find(std::string_view id_or_alias) noexcept {
        for (const auto& spec : kCharacterRegistry) {
            if (id_or_alias == spec.id) return &spec;
        }
        // Shorthand / legacy aliases
        if (id_or_alias == "StraightDrop" || id_or_alias == "0") return &kCharacterRegistry[0];
        if (id_or_alias == "Scooped" || id_or_alias == "HighScoop" || id_or_alias == "1") return &kCharacterRegistry[1];
        if (id_or_alias == "ClassicDeadpan" || id_or_alias == "2") return &kCharacterRegistry[2];
        if (id_or_alias == "RetroEllipsoid" || id_or_alias == "RetroV0110" || id_or_alias == "3") return &kCharacterRegistry[3];
        if (id_or_alias == "GreasyUncle" || id_or_alias == "4") return &kCharacterRegistry[4];
        if (id_or_alias == "Linglong" || id_or_alias == "AzureTassel" || id_or_alias == "5") return &kCharacterRegistry[5];
        if (id_or_alias == "Suyue" || id_or_alias == "SapphireFiligree" || id_or_alias == "6") return &kCharacterRegistry[6];
        if (id_or_alias == "Mimi" || id_or_alias == "NekoIdol" || id_or_alias == "11") return &kCharacterRegistry[11];
        if (id_or_alias == "Kurenai" || id_or_alias == "CrimsonKunoichi" || id_or_alias == "12") return &kCharacterRegistry[12];
        if (id_or_alias == "Lilith" || id_or_alias == "Succubus" || id_or_alias == "13") return &kCharacterRegistry[13];
        if (id_or_alias == "Vespera" || id_or_alias == "NocturneCord" || id_or_alias == "14") return &kCharacterRegistry[14];
        if (id_or_alias == "Shiden" || id_or_alias == "ShidenEmpress" || id_or_alias == "15") return &kCharacterRegistry[15];
        if (id_or_alias == "Guru" || id_or_alias == "Gluttony" || id_or_alias == "16") return &kCharacterRegistry[16];
        if (id_or_alias == "Aurea" || id_or_alias == "Mammon" || id_or_alias == "Greed" || id_or_alias == "17") return &kCharacterRegistry[17];
        if (id_or_alias == "Narcissa" || id_or_alias == "Pride" || id_or_alias == "18") return &kCharacterRegistry[18];
        if (id_or_alias == "Ignis" || id_or_alias == "Wrath" || id_or_alias == "19") return &kCharacterRegistry[19];
        if (id_or_alias == "Mian" || id_or_alias == "Sloth" || id_or_alias == "20") return &kCharacterRegistry[20];
        if (id_or_alias == "Cangtong" || id_or_alias == "Envy" || id_or_alias == "21") return &kCharacterRegistry[21];
        return nullptr;
    }

    [[nodiscard]] static constexpr const CharacterSpec& find_or_default(std::string_view id_or_alias) noexcept {
        if (const auto* found = find(id_or_alias)) return *found;
        return kCharacterRegistry[0];
    }

    [[nodiscard]] static MeshData build_mesh(
        const CharacterSpec& spec,
        const CharacterBuildContext& ctx = {})
    {
        if (!spec.build_mesh) return MeshData{};
        CharacterBuildContext resolved = ctx;
        if (resolved.compression_bands.empty()) {
            resolved.compression_bands = spec.compression_bands;
        }
        return spec.build_mesh(resolved);
    }

    [[nodiscard]] static nlohmann::json compression_schema_json(const CharacterSpec& spec) {
        nlohmann::json bands = nlohmann::json::array();
        for (const auto& b : spec.compression_bands) {
            bands.push_back({
                {"key", b.key},
                {"label", b.label},
                {"default_enabled", b.default_enabled},
                {"default_tightness", b.default_tightness},
                {"default_side", skin_comp::squish_side_name(b.default_side)},
                {"half_band_w_mm", b.half_band_w * 1000.0f},
                {"bulge_span_mm", b.bulge_span * 1000.0f},
                {"depth_mm", b.depth_m * 1000.0f}
            });
        }
        return bands;
    }

    [[nodiscard]] static nlohmann::json custom_schema_json(const CharacterSpec& spec) {
        nlohmann::json params = nlohmann::json::array();
        for (const auto& def : spec.custom_params) {
            params.push_back({
                {"key", def.key},
                {"label", def.label},
                {"group", def.group},
                {"min_val", def.min_val},
                {"max_val", def.max_val},
                {"step", def.step},
                {"default_val", def.default_val},
                {"unit", def.unit},
                {"kind", character_param_kind_name(def.kind)}
            });
        }
        return params;
    }

    [[nodiscard]] static std::string to_roster_json() {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& spec : kCharacterRegistry) {
            arr.push_back({
                {"id", spec.id},
                {"display_name", spec.display_name},
                {"category", spec.category},
                {"theme_tag", spec.theme_tag},
                {"subtitle", spec.subtitle},
                {"source_kind", character_mesh_source_name(spec.source_kind)},
                {"asset_path", spec.asset_path},
                {"variant_index", spec.variant_index},
                {"supports_geom_sliders", spec.supports_geom_sliders},
                {"supports_sdf_geom", spec.supports_geom_sliders},
                {"supports_npr_shader", spec.supports_npr_shader},
                {"supports_ear_face", spec.supports_ear_face},
                {"custom_params", custom_schema_json(spec)},
                {"compression_bands", compression_schema_json(spec)}
            });
        }
        return arr.dump();
    }
};

} // namespace gp::app
