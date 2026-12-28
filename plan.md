# `plan.md` — Golden Parabola (`dev`) Engineering Plan: Mega-Venue Bugfix & Density + Spacebar Cleanup + Spine Sway & Skeletal Pose System + Kurenai Craft Polish

> [!IMPORTANT]
> **Governance & Branch Discipline**
> - Priority hierarchy: **Proposal (player intent & visual craft) → Actual Codebase Reality (verified facts) → `plan.md` (working plan)**.
> - **STRICT `dev`-ONLY**: Synced on `dev@c88a380`. All commits push **ONLY to `dev`** — never merge to `main`, push to `main`, or create/tag any GitHub Release.
> - **Local-First Character Studio**: Keep `/character/` served locally via `tools/serve_local.py` (`http://localhost:8080/character/`) and omitted from public GitHub Pages.
> - **Zero-Regression Defaults**: Every existing character (`AnimeBunnyGirl`, `Mimi`, `Linglong`, `Suyue`) and classic venue keeps its verified baseline look at default parameters.

---

## Codebase Fact Audit (Verified Before Coding)

| Area | Verified Root Cause in Current `dev@c88a380` | Exact File & Lines |
| :--- | :--- | :--- |
| **Stair Tread Z-Fighting** | `add_staircase_mesh()` places riser top at `sy_mid + sy_hh == sy_top` AND tread top at `(sy_top - 0.025f) + 0.025f == sy_top` (exact coplanar overlap on every step!), plus adjacent steps overlap by `+0.01..0.02 m` along run and neon nosing sits inside the tread front edge. | `src/app/mega_venues/mega_venue_types.hpp:78-115` |
| **Office `[RF]` & MegaB Buried Stairwells** | `add_rooftop_deck_furniture()` emits a single solid slab covering the entire rooftop (`[-22,22]×[2,36]` in MegaA; `[-26,26]×[6,41.6]` in MegaB), burying Flight 3 (`[2.4,5.8]×[15.4,23.0]`) and North Glass Stair (`[-2.2,2.2]×[32.0,39.6]`). MegaA 2F/3F West/East slabs also overlap South/North slabs by `0.2 m` (`z = 15.2..15.4`, `23.0..23.2`). MegaB 2F/3F West/East wing slabs (`[-26,-6.4]`, `[6.4,26]`) completely bury all four atrium stairs (`1F→2F`, `2F→3F`). | `src/app/mega_venues/mega_office.cpp:176-178, 309-313, 332, 360-361, 389` |
| **Nightclub `[2F]` Buried Stairwells** | MegaA 2F Mezzanine slabs (`[-19.4,-13.2]×[10.0,44.4]` and `[13.2,19.4]×[10.0,44.4]`) are solid continuous boxes burying both neon staircases (`[-19.0,-15.6]×[34.2,41.4]` and `[15.6,19.0]×[34.2,41.4]`). | `src/app/mega_venues/mega_nightclub.cpp:234-235` |
| **School MegaB `2F` Stair Headroom** | In Twin-Wing Campus (`MegaB`), the `3F` top landing (`z ∈ [31.2, 34.4]`, `y = 7.46..7.60`) extends `2.2 m` North directly over the `2F→3F` staircase (`z ∈ [32.2, 39.4]`), crushing headroom while the HUD reads `[2F]`. The `2F` North landing (`z ∈ [39.2, 42.4]`) overlaps the `1F→2F` stair top (`z = 39.4`) by `0.2 m` and lacks perimeter guardrails. The red-tiled academic roof (`roof_tile`, `z ∈ [3.2, 32.8]`) overhangs the stair arrival (`z = 32.2`), and the basketball court (`court_cz = 49.8`) overlaps the running track (`track_cz = 54.0`). | `src/core/mega_venue_layout.hpp:233-234`, `src/app/mega_venues/mega_school.cpp:438, 482-492` |
| **Sparse Mega Interiors** | Nightclub `2F` mezzanine has only 4 bare cylinders and 4 pink strips; Office `RF` has only 2 benches, 2 telescopes, and a helipad; Office/School corridors & rooms have minimal prop density. | `mega_nightclub.cpp:242-258`, `mega_office.cpp:175-218`, `mega_school.cpp:158-281` |
| **Spacebar Restroom Rush** | `GameSession` triggers restroom rush on `in.rush_pressed \|\| pulse` in Lobby and accelerates Approach on `pulse \|\| in.rush_pressed`. Stale Space rush strings exist in `hud.rush` & `hud.lobby_controls` across 3 locales. | `src/core/game_session.hpp:2799, 2873`, `assets/i18n/{en-US,zh-CN,zh-TW}.json` |
| **Hardcoded Spine Sway** | `spine_x(y)` & `spine_z(y)` are hardcoded in both `bunny_sdf_body.hpp` and `shaders.hpp` (`CHANNEL B` & `CHANNEL D`). | `src/app/bunny_sdf_body.hpp:264-278`, `src/rhi/shaders.hpp:674-676, 717-726` |
| **Kurenai 5 Defects + Coupled Widths** | (1) Front/back/shoulder patches (`2a`/`2b`/`2c`) have mismatched crest endpoints; (2) `append_kunoichi_undershorts` filters raw SDF triangles by centroid (`yc <= 0.942`), producing a black sawtooth ring poking through the back skirt & tearing the side slit; (3) per-vertex color switches (`if (u_ord > 0.90f)`) on coarse grids cause linear GPU color bleed; (4) white `Eri` lapels extend down past obi top with proud offset, creating a dangling tongue & crossover gap; (5) `kote` guard interpolates linearly `keys[3]→keys[5]`, skipping forearm bend `keys[4]` so skin pokes through; (6) skirt uses coupled angular `side_slit_width` + A-line flare (trapezoid fan), bodice widths are hardcoded, and custom/proportion clamps are narrow (`fan_scale <= 1.5`). | `src/app/characters/kurenai_kunoichi.hpp:251-425, 612-675, 890-928, 955` |

---

## Phased Implementation Plan

### Phase 1 — Mega-Venue Structural Bugfixes & Spacebar Rush Removal [DONE]
1. **Zero Z-Fighting Staircase Builder (`src/app/mega_venues/mega_venue_types.hpp`)**:
   - Refactor `add_staircase_mesh()` so each step's riser terminates cleanly at `sy_top - 0.040f` (inset `0.015 m` horizontally from tread edges), each solid tread occupies `[sy_top - 0.040f, sy_top]` with exact non-overlapping run boundaries (`sz0..sz1` / `sx0..sx1`), and optional `neon_nosing` mounts cleanly proud of the front riser face (`>= 0.014 m` clear separation, never coplanar with tread top).
2. **Exact Non-Overlapping Slab-With-Openings & Stairwell Guardrail Helpers (`src/app/mega_venues/mega_venue_types.hpp`)**:
   - Add `SlabOpening { float x0, x1, z0, z1; uint8_t open_side; }` (`0=-Z, 1=+Z, 2=-X, 3=+X` indicating the stair arrival side left open).
   - Add `add_slab_with_openings(...)` to recursively partition any slab rectangle around 1..N openings into strictly disjoint sub-rectangles (zero coplanar overlap anywhere).
   - Add `add_stairwell_opening_guardrails(...)` to frame the 3 non-entry edges of each opening with matching glass/metal balustrades.
3. **Cut Real Openings Across Office & Nightclub (`mega_office.cpp`, `mega_nightclub.cpp`)**:
   - **Office MegaA**: Cut exact non-overlapping central core openings on `2F`/`3F` (`[-6.0, 6.0]×[15.4, 23.0]`, fixing existing `0.2 m` overlap) and cut Flight 3 opening (`[2.35, 5.85]×[15.35, 23.05]`, North open) in the `RF` Rooftop slab with 3-side glass guardrails.
   - **Office MegaB**: Cut exact stairwell openings in `2F` & `3F` West/East wing slabs around all 4 atrium staircases (`1F→2F`, `2F→3F`) and cut the North Glass Stair opening (`[-2.25, 2.25]×[31.95, 39.65]`, North open) in the `RF` Rooftop slab with 3-side glass guardrails.
   - **Nightclub MegaA (`Atrium Megaclub [2F]`)**: Cut exact stairwell openings (`[-19.05, -15.55]×[34.15, 41.45]` & `[15.55, 19.05]×[34.15, 41.45]`, North open) in West & East `2F` Mezzanine slabs and frame the 3 non-entry sides with neon-trimmed glass guardrails.
   - **Nightclub MegaB**: Add clean edge guardrails along the `2F` Elevated Deck non-entry boundary (`z = 35.2` outside `[-22.2, -18.8]`).
4. **Fix School `2F` Stair Headroom & Landings (`src/core/mega_venue_layout.hpp`, `src/app/mega_venues/mega_school.cpp`)**:
   - Relocate `School MegaB` `3F` stair top landings from `z ∈ [31.2, 34.4]` to `z ∈ [29.0, 32.2]` (flush with `2F→3F` stair top at `z = 32.2`, zero overhang over the staircase!) and update the `3F` portal accordingly.
   - Align `2F` North stair landings flush at `z ∈ [39.4, 42.6]` (zero `0.2 m` overlap with `1F→2F` stairs) and add waist-high safety parapets around the open landing perimeter.
   - Raise red-tiled roof slabs cleanly (`y_roof = kF3 + kH + 0.45f = 11.50f`) and trim their north overhang cleanly back (`z <= 31.8` in MegaB; `z <= 29.8` in MegaA) so **every** stair step and landing has `>= 3.4 m` (`>> 2.8 m`) clear headroom.
   - Separate `MegaB` basketball court (`court_cz = 43.2f`) and running track (`track_cz = 56.5f`) cleanly on the north playground.
5. **Remove Spacebar "Rush to Restroom" Binding (`src/core/game_session.hpp`, `assets/i18n/{en-US,zh-CN,zh-TW}.json`)**:
   - In `step_lobby()` (`game_session.hpp:2799`): change `if (in.rush_pressed || pulse)` → `if (in.rush_pressed)`.
   - In `step_approach()` (`game_session.hpp:2873`): change `if (pulse || in.rush_pressed)` → `if (in.rush_pressed)` (also syncing `snap_.approach_rushing = true;`).
   - Keep all other `pulse_pressed` interactions intact (Final Drop, cough, QTE, NPC/Coser dialogue, faucet/stealth-wash, door push, next-round/retry).
   - Remove stale `Space` rush hints from `hud.rush` (`[R]` rush) and `hud.lobby_controls` in `en-US.json`, `zh-CN.json`, `zh-TW.json`; verified `tools/subset_fonts.py --verify-font` (`1917` glyphs, `0` missing).

---

### Phase 2 — Mega-Venue Seed-Randomized Rich Interior & Rooftop Density [DONE]
All dressing uses deterministic `Pcg32` seeded from `ev.mega_seed` while strictly respecting walkable paths and stairwells:
1. **Mega Nightclub (`src/app/mega_venues/mega_nightclub.cpp`)**:
   - **`2F` Mezzanine & Overlook Deck**: Replace the 4 bare cylinders with lush seed-varied zones along both West & East `2F` wings (L-shaped/curved velvet VIP lounge booths, glowing cocktail tables with bottles, glasses & ice buckets, brass velvet-rope stanchions, retro arcade cabinets with lit screens/marquees, compact neon side-bars with stools & backlit bottle shelves, glowing wall posters/light frames, speaker stacks, and overhead steel lighting trusses with angled colored spotlight cones).
   - **Sky-Bar & `1F` Foyer/Alley**: Upgrade the `2F` South Sky-Bar with barstools, tiered glowing bottle racks, overhead hanging glass rack & neon frame; enrich `1F` dancefloor edges and `MegaB` neon back-alley with seed-varied tables, vending/poster clusters, and neon accents.
2. **Mega Office (`src/app/mega_venues/mega_office.cpp`)**:
   - **Furnished Rooftop Terrace (`RF`, MegaA & MegaB)**: Add twin detailed industrial HVAC chiller units with metallic ductwork & fan grilles, mechanical penthouse door/louvers, elevated rooftop water tower on steel legs, wooden perimeter planter boxes with stylized trees/shrubs, patio café table sets with angled sun umbrellas & chairs, rooftop vending/hydration station, warm bollard path lights, and seed-varied lounge/garden arrangements.
   - **Dense Office Floors (`1F..3F`)**: Upgrade `add_office_department_props()` with seed-randomized desk/chair clusters, keyboard/mug/paper props, office chairs, tall potted plants, water coolers, conference projection screens/whiteboards, and hallway filing/bench/plant accents.
3. **Mega School (`src/app/mega_venues/mega_school.cpp`)**:
   - Enrich corridors & `2F`/`3F` balconies with bulletin/honor boards, potted hallway plants, trash cans, drinking fountains, and extra locker runs; enrich classrooms with denser desk/chair rows, book stacks, and seed-varied props; enrich courtyard & sports field with team benches, scoreboard board, parked bicycles under the shed, and tuck-shop patio tables/umbrellas.

---

### Phase 3 — Synchronized `spine_sway` + Lightweight Humanoid Pose Rig & Studio Controls [DONE]
1. **Parameterized Spine Curvature (`bunny_sdf_body.hpp`, `rhi.hpp`, `rhi_gl.hpp`, `shaders.hpp`)**:
   - Add `float spine_sway_x{1.0f};` and `float spine_sway_z{1.0f};` to `BodyProportionParams` (wide range `[-2.5f, 3.5f]`; `AnimeBunnyGirl` keeps `1.0f` default for zero visual regression; `Kurenai` defaults to `spine_sway_x = 0.0f`, `spine_sway_z = 0.0f` clean symmetric rest stance).
   - Add `spine_x(y, sway_x)` / `spine_z(y, sway_z)` overloads (retaining 1-arg `spine_x(y)` / `spine_z(y)` at `1.0f` for backward compatibility) and thread active sway through SDF evaluation, body/limb/head/outfit builders (`bunny_sdf_body.hpp`, `bunny_head_hair.hpp`, `kurenai_kunoichi.hpp`, `comic_con_cosers.hpp`).
   - Add `spine_sway_x` / `spine_sway_z` to `rhi::SceneUniforms` → `uSpineSwayX`, `uSpineSwayZ` uniforms in `kBunnyFragBody` (`CHANNEL B` & `CHANNEL D`) so bodysuit princess seams and fishnet stockings stay 1:1 synchronized at every sway value.
2. **Lightweight POD Humanoid Pose Rig & Skinning Layer (`src/app/character_pose_rig.hpp` NEW)**:
   - Define POD `CharacterPoseParams` (pelvis vertical offset + pitch/yaw/roll; spine, chest, neck, head pitch/yaw/roll; L/R shoulder, upper arm, elbow bend/twist, wrist, hip, knee bend, ankle rotations) with `is_identity()` fast-path and named preset table (`Straight Rest / A-Pose`, `Classic Contrapposto`, `Idle Breath`, `Wave`, `Hip-Hand`).
   - Build a clean anatomical `HumanoidSkinCache` computed once per mesh build (assigning smooth normalized 4-bone weights from rest-pose vertex position + UV channel hints so body, bodice, skirt, obi, bow, arms, `kote`, fan, sandals, and hair deform cohesively together with zero drift or tearing).
   - Provide fast CPU Linear-Blend Skinning (`apply_humanoid_pose()` + safe normal re-normalization + foot grounding option) running in `< 0.5 ms` per tweak/frame — **no SDF rebake needed** on pose edits or live Idle Animation!
3. **Character Studio Controller & UI (`character_studio.hpp`, `main.cpp`, `CMakeLists.txt`, `web/character.html`)**:
   - Cache `rest_mesh_` + `skin_cache_` inside `CharacterStudioController`; pose tweaks and optional live `Idle Animation Preview` deform `rest_mesh_` → `posed_mesh_` and update GPU buffers via `replace_static_mesh`.
   - Export `_gp_studio_set_pose_params`, `_gp_studio_apply_pose_preset`, `_gp_studio_reset_pose` to WebAssembly; expose `pose` state in `stats_json()`.
   - Add collapsible **"Pose & Action"** panel in `web/character.html` with one-click Pose Presets, Idle Animation toggle, grouped joint sliders with `default → current` click-to-reset diff pills, Copy C++ struct, JSON preset export/import (`gp_character_studio_v3`), and `window.gpStudio` pose methods.
   - Increase Studio camera max zoom distance (`5.5 m → 15.0 m`) so extreme props (e.g. 3 m giant fan or tall scales) can be inspected comfortably.

---

### Phase 4 — Kurenai (`kurenai_kunoichi.hpp`) Mesh/Trim Polish, Independent Rectangular Skirt/Bodice Widths & Generous Ranges [DONE]
1. **Fix All 5 Verified Defects in `src/app/characters/kurenai_kunoichi.hpp`**:
   - **Connected Shoulder Straps**: Derive the top rings of front bodice panels (`2a`) and back panel (`2b`) and the front/back boundary curves of shoulder straps (`2c`) from one shared crest anchor helper (exact matching inner/outer X, Y, Z across any `front_bodice_width` / `back_bodice_width`), closing the bare-skin gap completely front and back.
   - **Smooth Parametric Undershorts**: Replace raw centroid-filtered SDF triangles in `append_kunoichi_undershorts` with a smooth parametric SDF-sampled garment shell with a clean horizontal waist rim tucked strictly inside the obi/skirt clearance (`y_top = anc.y_bot - 0.012f`, tight `0.0018 m` body offset vs skirt's `>= 0.014 m` clearance), eliminating the black sawtooth triangle ring and right-hip side-slit tearing completely.
   - **Hard-Edged Zero-Bleed Trim Borders**: Add crisp duplicated-boundary strip emission (`append_crisp_cloth_patch`) so Crimson → Gold → White transitions along bodice side cutouts, white `Eri` lapels, back panel, shoulder straps, skirt panels, back bow, and folding fan have razor-sharp hard edges with zero GPU vertex-color bleed halo.
   - **Cleanly Tucked Front White `Eri` Lapel**: End both lapels cleanly inside the upper obi (`y_bot = obi_yc + 0.006f`) with smoothly tapered offset into the obi interior and flush left-over-right V-crossover overlap (zero dangling white tongue, zero red triangle gap).
   - **Curved-Spline Forearm Guard (`Kote`) & Natural Left Hand**: Loft each `kote` directly along the curved Catmull-Rom forearm spline segments (sampling the exact `centers[r]` & `rads[r] + 0.0055f` clear of `keys[4]`) so zero skin pokes through; give the left hand natural gentle finger splay and ergonomic knuckle curl.
2. **Independent Rectangular Front/Back Skirt Panels & Adjustable Bodice Widths**:
   - Replace coupled `side_slit_width` with:
     - `front_skirt_width` (physical half-width in meters, default `0.145f`)
     - `back_skirt_width` (physical half-width in meters, default `0.155f`)
     - `skirt_flare` (default `0.00f` — straight rectangular vertical drape maintaining only minimum SDF hip/glute clearance)
     - `front_bodice_width` (default `1.00f` — independent front top fabric width multiplier)
     - `back_bodice_width` (default `1.00f` — independent back top fabric width multiplier)
   - Map `u ∈ [0, 1]` at each skirt ring `y` to physical horizontal half-width `hw(y) = target_hw + skirt_flare * v_down` converted cleanly to angle `asin(clamp(hw(y) / r_ring, ...))` so the side edges hang near-vertically as crisp rectangular kimono drapes rather than wide trapezoid fans.
3. **Generously Widened Parameter Bounds Across Custom, Body & Pose Sliders**:
   - Widen `kKurenaiCustomParams` (including `fan_scale ∈ [0.0, 15.0]` supporting a ~3 m comedic fan, `kimono_hem_length ∈ [0.05, 1.20]`, `cloth_thickness ∈ [0.001, 0.030]`, `collar_depth ∈ [0.01, 0.35]`, `front_skirt_width`/`back_skirt_width ∈ [0.04, 0.45]`, `skirt_flare ∈ [-0.08, 0.45]`, `front_bodice_width`/`back_bodice_width ∈ [0.35, 1.65]`, `obi_height ∈ [0.03, 0.38]`, `back_bow_scale ∈ [0.0, 4.5]`, `ponytail_length ∈ [0.20, 3.5]`), plus all other `CharacterParamDef` entries (`AnimeBunny`, `Linglong`, `Suyue`, `Mimi`), `BodyProportionParams` (`height_scale ∈ [0.35, 3.0]`, `spine_sway_x`/`z ∈ [-2.5, 3.5]`, limb/head/waist/hip scales `∈ [0.35, 2.8]`), and `CharacterPoseParams` (`[-180, 180]` deg) in `character_registry.hpp`, `character_studio.hpp`, builder headers, and `web/character.html`.
   - Preserve exact tasteful defaults on load and keep safety guards against `NaN`/`Inf`, divide-by-zero, or inverted degenerate triangles.

---

### Phase 5 — Full Build, Unit Tests & Mandatory Visual Verification [DONE]
1. **Headless Unit Tests (`tests/test_core.cpp`, MSYS2 `g++ -std=c++23 -Werror`) [DONE — 47/47 cases, 19,899,152 assertions PASS]**:
   - Spacebar (`pulse_pressed`) does NOT rush/teleport in `Lobby` or `Approach`, while `rush_pressed` (`R`) and all other contextual `pulse_pressed` actions still pass.
   - `spine_sway_x = 0.0f` yields `spine_x(y, 0.0f) == 0.0f`; `1.0f` matches legacy baseline; `CharacterPoseParams` joint rotations produce finite coordinates & unit normals.
   - Kurenai builds cleanly with defaults AND extreme values (`fan_scale = 14.0f` yielding ~3 m fan span, independent `front_skirt_width` / `back_skirt_width`, `front_bodice_width` / `back_bodice_width`) with zero `NaN`/`Inf` or zero-length normals.
   - Mega-Venue stair treads have zero coplanar riser/tread overlap and School `2F` stair headroom is `>= 2.8 m`.
2. **Font Charset & 4-Platform CI + Pages Verification [DONE]**:
   - Verified `tools/subset_fonts.py --verify-font assets/fonts/gp_ui_subset.ttf` (`1917` glyphs, `0` missing).
   - Pushed to `dev` only; verified `CI — 4-Platform Build & Headless Tests` (4/4 green) and `Deploy WebAssembly to GitHub Pages` (2/2 green).
3. **Mandatory Visual Re-Check (`tools/web_smoke_test.mjs` & `tools/character_studio_test.mjs`) [DONE]**:
   - Inspected all 7 required visual verification suites from CI `visual-craft-frames`:
     1. Office `2F` stairs (`40_mega_office_2f_stairs.png`) — zero Z-fighting.
     2. Office `RF` open stairwell & furnished rooftop (`41_mega_office_rf_open_stairwell_and_deck.png`, `37_v01151_mega_office_a_rooftop_skyline.png`).
     3. Twin-Wing School `2F` stair landing clearance (`42_mega_school_b_2f_stair_headroom.png`) — open sky above `2F→3F` stairs & `3F` landing.
     4. Nightclub `2F` open stairwell (`43_mega_club_2f_open_stairwell.png`).
     5. Nightclub `2F` furnished interior density (`44_mega_club_2f_furnished_density.png`).
     6. Character Studio posing (`pose_01_straight_rest.png`, `pose_02_contrapposto.png`, `pose_03_wave.png`) — clean strict arm/hip/bust/piping skinning.
     7. Kurenai front, back, side-slit close-ups + extreme showcase shot (`kurenai_01..06`, including giant ~3 m `fan_scale = 13.5`).
   - Re-staged updated `dev` Wasm + `web/character.html` into `build-web/` so the running `http://localhost:8080/character/` server serves the latest build immediately.
