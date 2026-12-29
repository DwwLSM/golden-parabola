# `plan.md` — Golden Parabola (`dev`) Engineering Plan: Selective Skin Compression Pipeline, Cloth/Metal/Skin/Stocking Shader Upgrade, Genshin-Grade Face & Hair, and In-Game Dev Console

> [!IMPORTANT]
> **Governance, Sync & Branch Discipline**
> - Priority hierarchy: **Proposal (player intent & visual craft) -> Actual Codebase Reality (verified facts) -> `plan.md` (working plan)**.
> - **STRICT `dev`-ONLY**: Synced cleanly on `dev@a5cc935` (`origin/dev` up to date). All commits push **ONLY to `dev`** and **STOP** — never merge to `main`, push to `main`, or create/tag a GitHub Release.
> - **Local-First Character Studio**: Keep `/character/` served locally via `tools/serve_local.py` (`http://localhost:8080/character/`) and omitted from public GitHub Pages.
> - **Core Technical Invariants**:
>   - `src/core/` stays 100% headless & deterministic (zero SDL/GL/audio deps, `-fno-exceptions`, `JSON_NOEXCEPTION=1`, zero hot-path heap allocs).
>   - WebAssembly stays single-threaded (no `SharedArrayBuffer`/pthreads), heap-allocated `AppState`, 1 MiB stack headroom.
>   - All shaders strictly reside in the **OpenGL 3.3 / 4.1 Core, WebGL 2, and GLES 3.0 common subset**.
>   - Zero-regression defaults: `AnimeFaceVariant::ClassicAnime` remains intact for Studio A/B toggling, AnimeBunnyGirl compression defaults OFF for zero baseline regression, and gameplay keys remain untouched when Dev Console is closed.

---

## Codebase Fact Audit (Verified on `dev@a5cc935`)

| Area | Verified Codebase Reality | Exact File & Lines |
| :--- | :--- | :--- |
| **Character Registry & Custom Params** | `CharacterSpec` in `kCharacterRegistry` holds POD metadata + `custom_params` span (`CharacterParamDef`). `CharacterBuildContext` passes `geom`, `cached_sdf_base`, and `custom_params`. Adding an opt-in `compression_bands` span + `SkinCompressionConfig` fits this exact zero-cost POD pattern. | `src/app/character_registry.hpp:100-155, 305-490` |
| **Cloth (`CHANNEL F1`) Bottlenecks** | `kBunnyFragBody` clamps cloth shadow at shallow `mix(0.78, 1.00, ...)` and hardcodes cool blue-white specular `mix(vec3(0.52, 0.62, 1.00), vec3(0.90, 0.94, 1.00), sheen)` for every fabric color. Gold borders/chains/clasps share `CHANNEL E` or `CHANNEL F1`, reading matte yellow. Lilith's sculpted 3D stockings currently use `kChSatin` (`3.92f`) instead of Fresnel sheer nylon. | `src/rhi/shaders.hpp:686-699, 735-845`; `src/app/characters/succubus_anomaly.hpp:360-550` |
| **Existing Face SDF & Head Mesh** | `kBunnyFragBody` line `620` ALREADY implements a Genshin-style 2D Face SDF shadow map (`uFaceSdfTex`, `128x128`). However, `append_sculpted_anime_head_nextgen()` paints eyes onto a single closed convex/shallow-dimpled shell (`-3.8 mm`) with thin 3D lash strips, and `CHANNEL C` hair uses a soft Gaussian halo (`exp(-pow((t-0.30)/0.16, 2))`) without graphic Angel Ring shards or hair-over-eyebrow translucency. | `src/rhi/shaders.hpp:615-735`; `src/app/bunny_head_hair.hpp:110-290, 960-1120` |
| **GameSession Debug Hooks & UI** | `GameSession` already exposes `set_debug_anomaly_level`, `discover_urban_clue_by_index`, `trigger_dawn_ascension`, `toggle_vehicle`, `select_theme`, and `start_new_run`. No unified command parser or in-game Dev Console overlay exists yet on Desktop (`ui_overlay.hpp`) or Web (`web/index.html`). | `src/core/game_session.hpp`, `src/app/ui_overlay.hpp`, `src/app/main.cpp:2780-3140`, `web/index.html` |

---

## Phased Implementation Plan

### Phase 1 — Selective Per-Garment `SkinCompressionPass` & Character Studio Controls `[DONE]`

**Files**: `src/app/skin_compression.hpp` *(NEW)*, `src/app/character_registry.hpp`, `src/app/characters/succubus_anomaly.hpp`, `src/app/characters/kurenai_kunoichi.hpp`, `src/app/bunny_head_hair.hpp`, `src/app/character_studio.hpp`, `src/app/main.cpp`, `web/character.html`

1. **Data-Driven Opt-In `SkinCompressionPass` (`src/app/skin_compression.hpp`)**:
   - Define POD `CompressionBandDef` (key, label, region `TorsoY`/`BothLegsY`/`BothArms`/`BodysuitTopCut`/`BodysuitLegCut`, `center_y`, `half_band_w`, `bulge_span`, `depth_m`, `bulge_above`, `bulge_below`, `ao_strength`, angular mask `theta_center`/`theta_half_span`, `default_enabled`, `default_strength`).
   - Define `SkinCompressionBandOverride` and `SkinCompressionParams` (`enabled`, `global_strength`, per-band overrides span).
   - **Volume-Preserving Squish Profile**:
     - Operates strictly on skin vertices (`uv.x in (0.5, 1.5]`), leaving loose cloth/veils/hair untouched.
     - Inward groove (`2.5–5.5 mm` at 1.0x) right under tight band/cuff, flanked by smooth $C^1$-continuous outward bulges (`35–45%` of groove depth) immediately above/below band edges, safely clamped to `[-0.014 m, +0.010 m]` at extreme `[0.0 .. 2.5]` strengths so geometry never inverts or produces `NaN`/`Inf`.
     - Recomputes smooth area-weighted vertex normals on displaced skin triangles so cel highlights catch the plush bulge & crease cleanly.
     - Applies subtle `6–10%` warm-rose/plum crease AO tint along the deepest groove line.
   - Also provide `apply_garment_contact_ao(...)` helper so Phase 2 cloth-to-skin contact AO cleanly grounds garment borders (necklines, obi/corset rims, cuffs, straps) on skin vertices.
2. **Per-Character Band Registrations (`kCharacterRegistry`)**:
   - **Lilith (`succubus_anomaly`)**: 5 bands (`stocking_cuff`, `garter_straps`, `corset_top`, `corset_waist`, `side_back_straps`) — default enabled (`1.0x`), while her high-slit skirt & sheer tulle veil remain uncompressed; stocking cuff hugs the compressed thigh radius cleanly while thigh flesh bulges softly above the cuff.
   - **Kurenai (`kurenai_kunoichi`)**: 2 bands (`obi_waist`, `armbands`) — default enabled (`1.0x`), loose front/back rectangular skirt panels stay completely uncompressed.
   - **AnimeBunnyGirl (`anime_straight_drop`, `anime_high_scoop`)**: 2 optional bands (`bodysuit_top`, `bodysuit_legs`) — `default_enabled = false` for zero baseline regression, instantly toggleable in Studio.
3. **Character Studio UI & C ABI (`character_studio.hpp`, `main.cpp`, `web/character.html`)**:
   - Export `gp_studio_set_compression_params(json)` & `gp_studio_reset_compression()`, include `compression_schema` and `compression` in `stats_json()` / `roster_json()`.
   - Add collapsible **"Skin Compression / Fit"** panel in `web/character.html` with master enable toggle, `global_strength` slider `[0.0 .. 2.5]`, dynamic per-band enable checkbox + strength slider `[0.0 .. 2.5]`, `default -> current` diff pills, click-to-reset, Copy C++ / Export JSON / Import JSON, and `window.gpStudio.setCompression(...)`.

---

### Phase 2 — Cloth (`CHANNEL F1`), Dedicated Metal/Gold (`CHANNEL M`), Skin SSS/Blush, Contact AO & Sheer Stocking Fresnel (`CHANNEL S`) `[DONE]`

**Files**: `src/rhi/shaders.hpp`, `src/app/characters/succubus_anomaly.hpp`, `src/app/characters/kurenai_kunoichi.hpp`, `src/app/characters/linglong_azure.hpp`, `src/app/characters/suyue_sapphire.hpp`

1. **Upgrade `CHANNEL F1` Cloth (`uv.x in (3.5, 4.5]`)**:
   - Replace shallow `0.78` shadow clamp with deep, hue-shifted cel shadows (reds -> wine/plum, obsidian -> indigo-violet, white -> cool lavender-gray, blues -> deep cobalt-violet).
   - Replace hardcoded cool blue-white glare with albedo-tinted anisotropic-inspired soft fabric sheen modulated by key light.
   - Add distance-anti-aliased (`fwidth`) procedural micro-weave / brocade detail in fragment shader (zero external textures).
   - Bake crisp cloth-to-skin contact AO right under garment borders via `apply_garment_contact_ao`.
2. **Dedicated Metal / Gold Channel (`CHANNEL M`, `uv.x in (5.5, 6.5]`)**:
   - Crisp two-band metallic cel contrast (burnished bronze-umber shadow -> rich gold midtone -> sharp specular glint streak + golden Fresnel rim).
   - Retag gold trims, spine chains, horn cuffs, buckles, clasps, obi gold borders, fan ribs, and kanzashi across Lilith, Kurenai, Linglong, and Suyue to `{6.0f, 0.88f}`.
   - Update `kBunnyOutlineVertBody` & `kBunnyOutlineFragBody` with fine warm-bronze outline for `CHANNEL M`.
3. **Upgrade `CHANNEL D` Skin Shading (Living Porcelain / Warm SSS)**:
   - Preserve exact `v0.1.13` luminous porcelain brightness weights (`0.74 / 0.56`, shoulder `0.95`, cap `1.04`).
   - Add warm peach/coral SSS terminator glow band right along the cel shadow edge (`N·L` transition).
   - Add restrained anatomical blush gradients (collarbone/shoulder warmth, knees, elbows, fingertips) + soft warm silhouette rim light.
4. **Sheer Stocking Fresnel (`CHANNEL S`, `uv.x in (6.5, 7.5]`)**:
   - View-angle Fresnel nylon show-through: facing camera blends smoothly toward warm underlying skin tone, grazing silhouette edges thicken to deep opaque nylon with silky highlight.
   - Tag Lilith's sculpted 3D thigh-high stockings with `{7.0f, 0.72f}` so they pair seamlessly with her 3D top cuffs and `stocking_cuff` skin squish.

---

### Phase 3 — Genshin-Grade Face & Hair Upgrade `[DONE]`

**Files**: `src/app/bunny_head_hair.hpp`, `src/rhi/shaders.hpp`, `src/app/characters/succubus_anomaly.hpp`, `src/app/characters/kurenai_kunoichi.hpp`

1. **Keep Existing 2D SDF Face Shadow (`uFaceSdfTex`, `shaders.hpp:620`) & `ClassicAnime` Intact**:
   - Refine scalloped forehead bangs shadow to follow grouped multi-strand bangs cleanly.
   - Preserve `AnimeFaceVariant::ClassicAnime` bit-exact for Studio's `Default / Classic / Next-Gen` A/B toggle.
2. **True Recessed 3D Eye Sockets + Separate Parallax Inner Eye/Iris Layer (`NextGenAnime`)**:
   - Carve genuine curved concave eye socket openings in `append_sculpted_anime_head_nextgen()` with smooth sculpted upper eyelid fold overhang (`+3.2 mm`) and beveled socket wall.
   - Emit a separate recessed curved inner eyeball/iris layer nestled `~3.8 mm` behind the eyelid rim (sampling `uFaceTex` seamlessly) so rotating to 3/4 and profile views exhibits authentic recessed depth and parallax.
   - Upgrade 3D upper eyelashes to thicker, sculpted sweeping curved lash blades with upturned feline outer wing and crisp outer lash accents hovering cleanly proud of the socket rim.
   - Refine Genshin-inspired proportions: slightly lowered eyes (`v ~ 0.454`), clearer larger jewel iris aperture, crisp 4-point starlight & crescent catchlights, soft rounded jawline, and delicate petite upturned side-profile nose.
3. **Hair-over-Eyebrow Translucency + Segmented "Angel Ring" Hair Highlights**:
   - Add eyebrow-zone bang translucency (`uv.x = 2.35f` emitted after head mesh) so eyebrows and upper lash tips softly show through overlapping front bangs without harsh opaque blocking.
   - Upgrade `CHANNEL C` (`uv.x in (1.5, 2.5]`) with view-responsive, cel-stepped graphic **segmented Angel Ring** hair highlight bands wrapping horizontally across the hair mass.

---

### Phase 4 — In-Game Dev Console / Command Panel (Desktop & Web Parity) `[DONE]`

**Files**: `src/core/dev_console.hpp` *(NEW)*, `src/core/game_session.hpp`, `src/app/ui_overlay.hpp`, `src/app/main.cpp`, `web/index.html`

1. **Headless Core Command Parser (`src/core/dev_console.hpp`)**:
   - Pure C++23 (`-fno-exceptions`), directly testable in `gp_tests`.
   - Commands: `help`, `anomaly <0..1|auto>`, `venue <id>`, `clues <all|reset|next|add 0..6>`, `dawn`, `car`, `character`, `status`, `clear` — safe bounds clamping and friendly error handling on invalid inputs.
   - Add clean `clear_debug_anomaly_level()` & `reset_urban_clues()` / `discover_next_urban_clue()` helpers on `GameSession`.
2. **Web Dev Console (`web/index.html` + `main.cpp` C ABI)**:
   - Toggle via `` ` `` / `~` or `F10` (plus unobtrusive `DEV` button on localhost / `/dev/`).
   - Releases pointer lock & suppresses gameplay keys while open.
   - GUI controls: live `anomaly_level` slider (`0.00..1.00`) + quick buttons (`0.0 / 0.35 / 0.65 / 1.0 / Auto`), all 5 Venue buttons + `Toggle Car`, clue/finale helpers (`Discover Next`, `Unlock All 7`, `Reset Clues`, `Launch Dawn Exit 8`), `Open Character Studio` button (opens `/character/` on localhost; displays clear status note on public GitHub Pages explaining local `tools/serve_local.py`), and command input + scrollable output log.
3. **Desktop Dev Console (`src/app/ui_overlay.hpp` + `src/app/main.cpp`)**:
   - Toggle via `` ` `` (`SDLK_GRAVE`) or `F10` (`SDLK_F10`), enables `SDL_StartTextInput`, releases pointer lock, pauses gameplay controls, renders matching quick GUI controls + typed command bar + output log in-viewport via `FontAtlasRenderer`.

---

### Phase 5 — Localization, Font Subset, Tests, CI & Mandatory Visual Inspection `[IN_PROGRESS]`

1. Add all new strings (Dev Console labels/commands/notes, Studio compression labels) to `assets/i18n/{en-US,zh-CN,zh-TW}.json` and rebuild `assets/fonts/gp_ui_subset.ttf` via `tools/subset_fonts.py` (`0` missing glyphs).
2. Add comprehensive unit tests in `tests/test_core.cpp` for `SkinCompressionPass`, upgraded `NextGenAnime` recessed eye socket + inner iris + 3D lashes, and `execute_dev_command`.
3. Extend `tools/character_studio_test.mjs` & `tools/web_smoke_test.mjs` to capture and verify all 4 mandatory screenshot groups:
   - Before vs. After `NextGenAnime` face close-ups (front + 3/4 + profile showing recessed eye depth, 3D lashes, hair-over-eyebrow bangs, and Angel Ring hair highlight).
   - Skin Compression comparison on Lilith's thigh-high cuff & corset (`OFF` vs `ON` vs high strength, loose skirt unchanged).
   - Upgraded Cloth (`CHANNEL F1`), Metal/Gold (`CHANNEL M`), Skin SSS, and Sheer Stocking Fresnel renders on Kurenai & Lilith (front & back).
   - In-Game Dev Console open inside Urban Circuit driving `anomaly_level` (`0.0` vs `0.70`) and showing the `Character Studio` shortcut.
4. Run local `-O2 -Werror` `gp_tests.exe`, push **ONLY to `dev`**, monitor 4-platform CI + Pages deploy to 100% GREEN, download & visually inspect ALL screenshots via `read_file`, restage local `build-web/`, and report cleanly.
