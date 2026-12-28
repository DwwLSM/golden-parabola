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

// Context passed once at load / slider-rebuild time (NEVER per frame)
struct CharacterBuildContext {
    const bunny_sdf::CharacterGeomParams* geom{nullptr};
    BunnyEarPose ear_pose{BunnyEarPose::Upright};
    BunnyFaceStyle face_style{BunnyFaceStyle::ProceduralAnime};
    bool holding_drink{true};
    // Optional caller-cached SDF base body (nullptr => standalone one-shot bake)
    const MeshData* cached_sdf_base{nullptr};
    bunny_sdf::BakeStats* out_bake_stats{nullptr};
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
    uint8_t face_variant{0}; // 0 = shared porcelain-blue anime face, 1 = alternate warm-amber face, 2 = own warm-brown face
};

} // namespace gp::app

// Character builder headers are included AFTER CharacterBuildContext is defined above
#include "app/characters/linglong_azure.hpp"
#include "app/characters/suyue_sapphire.hpp"
#include "app/characters/comic_con_cosers.hpp"

namespace gp::app {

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
    recipe.head.ear_pose = ctx.ear_pose;

    if (ctx.cached_sdf_base) {
        return bunny_head::assemble_stylized_bunny_from_base(*ctx.cached_sdf_base, recipe, gp);
    }
    const MeshData base = bunny_sdf::bake_body_surface_nets(ctx.out_bake_stats, gp);
    return bunny_head::assemble_stylized_bunny_from_base(base, recipe, gp);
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
inline constexpr std::array<CharacterSpec, 12> kCharacterRegistry = {{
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
        &detail::build_char_anime_straight_drop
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
        &detail::build_char_anime_high_scoop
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
        1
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
        2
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
        "Center Stage · Stylized Anime NPR + Ruffled Idol Dress & Cat Ears",
        CharacterMeshSource::Procedural,
        "",
        11,
        false,
        true,
        false,
        CharacterRenderPath::StylizedAnimeNPR,
        bunny_sdf::CharacterGeomParams{},
        rhi::CharacterShaderParams{},
        &comic_con_cosers::build_coser_neko_idol,
        0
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
        return spec.build_mesh(ctx);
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
                {"supports_ear_face", spec.supports_ear_face}
            });
        }
        return arr.dump();
    }
};

} // namespace gp::app
