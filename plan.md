# `plan.md` — Golden Parabola (`dev`) Deep Engineering Plan: Kurenai Polish, Next-Gen Anime Face & Succubus Heroine, 5th Venue "Urban Circuit" Racing, Progressive 3D-to-2D Uncanny Escalation & Dawn Exit 8 Ascension

> [!IMPORTANT]
> **Governance, Sync & Branch Discipline**
> - Priority hierarchy: **Proposal (player intent & visual craft) → Actual Codebase Reality (verified facts) → `plan.md` (working plan)**.
> - **STRICT `dev`-ONLY**: Synced cleanly on `dev@ee25835` (`origin/dev` verified up to date). All commits push **ONLY to `dev`** and **STOP** — never merge to `main`, push to `main`, or create/tag any GitHub Release.
> - **Local-First Character Studio**: Keep `/character/` served locally via `tools/serve_local.py` (`http://localhost:8080/character/`) and omitted from public GitHub Pages.
> - **Core Technical Invariants**:
>   - `src/core/` stays 100% headless & deterministic (two-tier determinism, zero hot-path heap allocs, `-fno-exceptions`, `JSON_NOEXCEPTION=1`, zero SDL/GL/audio deps).
>   - WebAssembly stays single-threaded (no `SharedArrayBuffer` / pthreads), heap-allocated `AppState`, 1 MiB stack headroom.
>   - Every shader & RHI feature stays strictly within the **OpenGL 3.3 / 4.1 Core, WebGL 2, and GLES 3.0 common subset**.
>   - Zero-regression defaults: all existing characters (`AnimeBunnyGirl`, `Mimi`, `Linglong`, `Suyue`) keep their verified baseline look untouched, and fresh runs (`anomaly_level == 0.0`) remain 100% pure lighthearted comedy with zero uncanny filters or post-processing cost.

---

## Codebase Fact Audit (Verified on `dev@ee25835`)

| Area | Verified Codebase Reality | Exact File & Lines |
| :--- | :--- | :--- |
| **Kurenai Back-Skirt Fold Bug** | `build_rect_skirt_panel()` switches abruptly at `|x_off| == r_wrap_ref * 0.90f`: inside uses `asin(x_off / r_wrap_ref)` (`1.120 rad` at `0.90`, `x = 0.90*r`); outside uses `a = x_off / r_wrap_ref = 0.90 rad` (`sin(0.90)*r ≈ 0.783*r`). That `-0.22 rad` / `-13%` backward X jump folds outer back-skirt columns over themselves, flipping normals and exposing dark inner-lining triangles. | `src/app/characters/kurenai_kunoichi.hpp:781-824` |
| **Kurenai Defaults & Hardcoded Trim** | Current defaults are `front_bodice_width = 1.00f`, `collar_depth = 0.105f`, `front_skirt_width = 0.145f`, `back_skirt_width = 0.155f`, and a single coupled `kimono_hem_length = 0.275f`. White `Eri` lapel width (`lerp_f(0.17f, 0.23f, v)`) and bodice/back/shoulder white-gold trim knots (`0.06/0.10/0.90/0.94`, `v > 0.84/0.88`, `0.20/0.25/0.88/0.92`) are hardcoded. | `src/app/characters/kurenai_kunoichi.hpp:43-55, 444-559, 1403-1414`, `src/app/character_registry.hpp:193-206` |
| **Face Pipeline & `face_variant`** | `append_sculpted_anime_head()` uses a sharp lower chin taper (`rx *= 1 - 0.39 * lower_t`) and raw tangent normals without ellipsoid guide blending. `CharacterSpec::face_variant` currently only selects 3 face textures (`0` blue, `1` warm-amber, `2` warm-brown); `BunnyFaceStyle` toggles `ProceduralAnime` vs `LegacyClassic`. | `src/app/bunny_head_hair.hpp:97-285, 720-875`, `src/app/character_registry.hpp:137`, `src/app/character_studio.hpp:339-348`, `src/app/main.cpp:3421-3442` |
| **Pose Rig Segmentation** | `HumanoidSkinCache` classifies vertices by rest position + UV channel into 19 bones. Adding Succubus curved horns, back-mounted foldable bat wings, and lower-back tail requires clean bone-assignment rules (horns → `Head`, wings → `Chest` excluding arm capture, tail → `Pelvis` excluding leg/arm capture) so Studio posing has zero drift or stretching. | `src/app/character_pose_rig.hpp:180-340` |
| **Venues, Interior Mapping & Themes** | 4 themes exist in `assets/data/themes.json` & `config_loader.hpp` (`institutional_office_v1`, `retro_school_90s_v1`, `cyber_nightclub_v1`, `comic_con_v1`). `ExteriorVenueKind` has 4 entries. `GlRenderBackend` already has `prog_interior_map_` (`draw_interior_mapping_mesh`), `prog_tex3d_`, `prog_bunny_`, and chunked 6-plane frustum culling in `main.cpp`. | `assets/data/themes.json`, `src/core/config_loader.hpp`, `src/core/exterior_venue.hpp:40-46`, `src/rhi/shaders.hpp:1110-1285`, `src/app/main.cpp:1374-1468` |
| **RHI & Post-Processing** | `GlRenderBackend` resolves 31 GL 3.3 Core entry points via `SDL_GL_GetProcAddress` on Win/Linux and uses native `<GLES3/gl3.h>` / `<OpenGL/gl3.h>` on Web/macOS. No FBO procs are loaded yet; adding 10 core GL 3.3 / ES 3.0 FBO procs enables a clean **conditional** offscreen post-process pass (engaged ONLY when `anomaly_level >= 0.45`, zero cost at `0.0`, automatic graceful fallback if unavailable). | `src/rhi/rhi_gl.hpp:41-125`, `src/rhi/rhi.hpp:73-93` |
| **Codex, Save & Audio** | `SaveData` (`save_version = 1`) stores `discovered_anomaly_ids` cleanly with `JSON_NOEXCEPTION=1`. `DesktopUiOverlay::draw_hygiene_board_panel` and `web/index.html` (`#codex-grid`) render only the 15 restroom anomalies. `ProceduralAudioEngine` uses lock-free atomics + 8-slot one-shot pool + 12-voice 88-key piano synth — trivial to extend with engine/drift/radio static + ocean wind/sunrise piano. | `src/core/save_system.hpp:45-202`, `src/app/ui_overlay.hpp:914-965`, `web/index.html:506-520, 1168-1195`, `src/audio/audio_engine.hpp:118-350` |

---

## Phased Implementation Plan

### Phase 1 — Kurenai Skirt-Fold Fix, New Defaults & White Trim / Hem Controls `[DONE]`

**Files**: `src/app/characters/kurenai_kunoichi.hpp`, `src/app/character_registry.hpp`, `web/character.html` (auto-reads custom schema; verify zero hardcoded Kurenai overrides)

1. **Eliminate Back-Skirt Discontinuous Self-Folding (`build_rect_skirt_panel`)**:
   - Replace the two-branch `if (|x_off| <= r_wrap_ref * 0.90f) ... else ...` split with a **single $C^\infty$ smooth, strictly monotonic lateral-wrap parameterization** valid across `[0.04 .. 0.45 m]`:
     - Compute one consistent reference wrap radius per panel `r_panel` from the torso hip/glute envelope (`r_panel = max(0.125f * hip_scale, sample_torso_r(center_th, y_hip, gp) + 0.024f)`).
     - Map signed physical lateral offset `x_off = u_signed * target_hw` smoothly into wrap angle `a`:
       - `const float a_cap = 1.46f;` (~83.6°, strictly `< π/2` so `sin(a)` is strictly increasing and `cos(a) > 0.11 > 0` everywhere!)
       - `const float a = a_cap * std::tanh(x_off / (r_panel * a_cap));`
       - Smooth outward radial/wing allowance when `|x_off|` exceeds the natural half-circumference (`const float excess = std::fmax(0.0f, std::fabs(x_off) - r_panel * 1.05f);`), gently expanding `r_base += excess * 0.52f` so pushing width to `0.45 m` visibly widens into a dramatic wrap skirt without collapsing or crossing 90°.
     - Derive `th = is_back ? (kPi - a) : a`, sample SDF-cleared radius `r = enforce_sdf_clear_r(th, y, r_req, 0.0145f, gp)`, enforce gravity hang monotonically down each column (`r >= r_prev + max(0, sk_flare) * 0.008f`), and add subtle silk drape ripple along radial normal.
     - **Mathematical Guarantee**: Because `da/du` has strictly constant sign and `r(u, v) > 0`, adjacent columns NEVER jump backward, NEVER self-intersect, and `cross(du, dv)` NEVER inverts normals at any width `[0.04..0.45 m]` or flare `[-0.08..0.45 m]`.
2. **Update Kurenai Default Parameters Consistently**:
   - Update `KurenaiCustomParams`, `build_kurenai_kunoichi` `ctx.custom_param(...)` fallbacks, and `kKurenaiCustomParams`:
     - `front_bodice_width`: `1.00f` → **`0.73f`**
     - `collar_depth`: `0.105f` → **`0.300f`**
     - `front_skirt_width`: `0.145f` → **`0.090f`**
     - `back_skirt_width`: `0.155f` → **`0.100f`**
   - Audit `y_v_apex` (`1.318 - 0.300 = 1.018 m`) and `y_lapel_bot` (`obi_yc + 0.008 = 1.024 m`) so the deep V-plunge tucks cleanly into the upper obi with zero gap or overlap artifacts.
3. **Expose White Collar / Trim Width & Independent Front/Back Skirt Lengths**:
   - Add **`lapel_width`** (`"Collar Lapel Width"`, group `"Kimono Top & Cut"`, range `[0.00, 3.00]`, step `0.05`, default `1.00`, unit `"x"`): scales `lapel_w = lerp_f(0.17f, 0.23f, v) * lapel_width` (cleanly skips emitting lapels if `< 0.04f`, clamps angular span safely at `3.00f`).
   - Add **`bodice_trim_width`** (`"Bodice Trim Width"`, group `"Kimono Top & Cut"`, range `[0.00, 3.00]`, step `0.05`, default `1.00`, unit `"x"`): scales the white & gold border fractions on front bodice side edge, back bodice side & upper collar, and shoulder strap inner/outer edges—clamping inner/outer border sums cleanly below `0.46` and passing the **exact dynamic knot thresholds** into `build_knot_grid(...)` so every edge remains razor-crisp with zero color bleed!
   - Split skirt lengths into **`front_hem_length`** (`"Front Skirt Length"`, `[0.05, 1.20]`, default `0.275f`, `"m"`) and **`back_hem_length`** (`"Back Skirt Length"`, `[0.05, 1.20]`, default `0.275f`, `"m"`), with `build_kurenai_kunoichi` gracefully falling back to legacy `"kimono_hem_length"` if an older JSON preset only supplies that key.

---

### Phase 2 — Next-Gen Anime Face (`face_variant`) & Succubus Urban Anomaly Heroine `[IN PROGRESS]`

**Files**: `src/app/bunny_head_hair.hpp`, `src/app/characters/succubus_anomaly.hpp` *(NEW)*, `src/app/character_registry.hpp`, `src/app/character_pose_rig.hpp`, `src/app/character_studio.hpp`, `src/app/main.cpp`, `web/character.html`, `CMakeLists.txt`

1. **Next-Gen Anime Face Architecture (`AnimeFaceVariant` in `bunny_head_hair.hpp`)**:
   - Add `enum class AnimeFaceVariant : uint8_t { ClassicAnime = 0, NextGenAnime = 1 };` to `BunnyHeadRecipe` (default `ClassicAnime` so every existing character is 100% bit-exact unchanged!).
   - **`append_sculpted_anime_head_nextgen()`**:
     - **Balanced Jawline & Cheeks**: Softer rounded-V anime contour (`rx *= 1 - 0.27 * lower_t` with smooth quadratic chin fillet instead of sharp triangular point), gentle cheek fullness (`|theta| ∈ [0.42, 0.94]`, `sp ∈ [-0.36, -0.02]`), and continuous jaw-to-ear curve across front, 3/4, and profile silhouettes.
     - **Sculpted Nose & Lip Relief**: Crisp petite anime nose bridge + subtly upturned tip highlight plane + clean cupid's-bow upper/lower lip sculpting so close-ups read genuinely three-dimensional.
     - **Smooth Ellipsoid Face Normal Blending**: Blend analytic mesh normals across the facial hemisphere toward a smooth forward ellipsoid guide `n_guide = normalize((p - head_c) / {0.098, 0.112, 0.104})` (`blend ≈ 0.72` on cheeks/forehead/chin, softened slightly on nose tip & lip crest) so cel-shaded side light sweeps cleanly with zero harsh triangular cheek/nose shadows.
     - **Matching 3D Curved Lashes**: Aligned directly to the Next-Gen upturned almond upper-lid contour (`arch_top_ng`).
   - **`generate_nextgen_anime_face_texture(const BunnyHeadRecipe&)` (512×512, 2×2 SSAA, zero external files)**:
     - Slightly upturned alluring almond upper lid + crisp sweeping dark winged liner + delicate double-eyelid fold.
     - Multi-tone jewel-gradient irises (deep top canopy → rich mid-hue → bright lower crescent luminescence → dark limbal ring → refined dark pupil with subtle inner highlight ring).
     - Crisp asymmetric primary catchlight + lower rim sparkle + delicate **4-point starlight accent**!
     - Subtle warm **`aegyo-sal` (lower-eyelid cushion)** highlight & shadow line beneath the eyes.
     - Soft sculpted lip gradient (gentle cupid's-bow tint, soft lower-lip gloss highlight, natural smile corners) + delicate nose bridge/tip micro-highlight.
   - **Character Studio A/B Comparison (`character_studio.hpp`, `main.cpp`, `web/character.html`)**:
     - Add `face_variant_override` (`-1 = Character Default`, `0 = Classic Anime`, `1 = Next-Gen Anime`) alongside `tex_nextgen_face` (porcelain-blue), `tex_nextgen_alt_face` (warm-amber), `tex_nextgen_face2` (warm-brown), and `tex_succubus_face` (crimson-violet/gold).
     - Add clean `Face Gen: [Default] [Classic] [Next-Gen]` segmented toggle in Character Studio (`web/character.html`) and `gp_studio_set_face_variant(int)` / `window.gpStudio.setOptions({ face_variant })` so users can A/B compare Classic vs. Next-Gen close-up on ANY stylized character in one click!

2. **New Character: Succubus Urban Anomaly Heroine — "Lilith" (`src/app/characters/succubus_anomaly.hpp` NEW)**:
   - Registered in `kCharacterRegistry` as `id = "succubus_anomaly"`, `display_name = "Lilith — Urban Anomaly Succubus"`, `category = "UrbanAnomaly"`, `theme_tag = "urban_circuit"`, `render_path = StylizedAnimeNPR`, `supports_geom_sliders = true`, `supports_npr_shader = true`, `default_face_gen = NextGenAnime`, `face_variant = 3` (hypnotic moonlit-pale skin contrast, upturned crimson-to-gold eyes with crisp 4-point starlight catchlights, faintly uncanny knowing smile), clean symmetric rest pose (`spine_sway_x = 0.0f`, `spine_sway_z = 0.0f` by default, tunable via `BodyProportionParams`).
   - **Purely Supernatural / Otherworldly Sculptural Design (Rich Cutouts, Dedicated Arms & Clean `CHANNEL F2` Draw Order)**:
     - Strip legacy SDF tray arms (matching Kurenai/Linglong) and build **dedicated curved-spline arms + articulated 5-finger hands**, fitted with upper-arm crossed bands and curved-spline fingerless sleeves featuring diamond forearm cutouts and V-pointed hand cuffs.
     - **Deep Diamond Open-Back & Front Keyhole Cutout Bodice (`CHANNEL F1` obsidian/dark-wine satin + crisp gold trim)**: Front halter choker with a diamond chest keyhole cutout, symmetrical side-waist cutouts bridged by slender crossed straps, and a deep diamond open-back framing the bare upper back around the bat-wing roots (ZERO cloth clipping!), accented by a delicate hanging gold spine chain + crimson gem drop down the upper back and crisscrossed dark-wine/gold straps across the lower-back cutout.
     - **Next-Gen Anime Head + Wing-Cleared Flowing Hair (`hair_length`)**: Asymmetric side-swept bangs, cheek-framing locks, and flowing obsidian-to-wine back hair parted cleanly around the wing roots so zero strands clip into the wings.
     - **Curved Demon Horns (`horn_scale`)**: Smooth tapered cubic-Bezier obsidian-to-crimson ridged horns curving back-and-up from temples with gold base cuffs.
     - **Articulated Foldable Bat Wings (`wing_scale`, `wing_spread`)**: Emerging directly from the bare upper back inside the diamond cutout; curved skeletal wing arm + 3 finger struts + taut translucent burgundy-obsidian membranes (`CHANNEL F2`) that fold/unfurl cleanly via `wing_spread`.
     - **Slender Heart-Tipped Tail (`tail_length`)**: Smooth S-curved Bezier tail curving gracefully out past the hip with a sculpted 3D crimson-gold heart spade tip.
     - **High-Slit Satin Underskirt, Sculpted Stockings & Open-Front High-Low Trailing Sheer Tulle Veil (`dress_length`, `dress_width`, `tulle_alpha`, `cloth_thickness`)**: Fitted high-slit obsidian/wine satin underskirt (`CHANNEL F1`) with crisp gold trim, slender garter straps, smooth sculpted 3D thigh-high stocking top cuffs (zero jagged vertex-paint edges), grounded gothic-heeled boots, and an **open-front high-low trailing `CHANNEL F2` sheer tulle veil** parting cleanly around the S-curved heart-tipped tail (emitted LAST following `linglong_azure.hpp`'s proven `CHANNEL F2` order + optional subtle dark-crimson sheer mist wisps near the hem!).
   - **Pose Rig Integration (`src/app/character_pose_rig.hpp`)**:
     - Exclude rear back-wings (`z < -0.06 && y > y_spine`) from `is_r_wrist_prop` & bind cleanly to `Chest`; bind lower-back tail (`z < -0.10 && y <= y_spine`) to `Pelvis`; bind horns (`y > 1.44`) to `Head` — zero stretching under all 5 pose presets!

---

### Phase 3 — 5th Venue "Urban Circuit" Outdoor City & Drivable Arcade Race Car `[PENDING]`

**Files**: `assets/data/themes.json`, `src/core/config_loader.hpp`, `src/core/exterior_venue.hpp`, `src/core/urban_circuit.hpp` *(NEW)*, `src/core/input_semantics.hpp`, `src/core/game_session.hpp`, `src/app/urban_circuit/urban_circuit_builder.hpp` *(NEW)*, `src/app/urban_circuit/urban_circuit_builder.cpp` *(NEW)*, `src/audio/audio_engine.hpp`, `src/app/main.cpp`, `CMakeLists.txt`

1. **5th Theme & Transform-Anchored Outdoor City Masterplan (`urban_circuit_v1`)**:
   - Add `urban_circuit_v1` to `assets/data/themes.json` and `make_default_config()` (modern urban slate/teal/amber restroom palette; weighted alongside Office, School, Nightclub, and Comic-Con).
   - Add `ExteriorVenueKind::UrbanCircuit` and build its deterministic layout in `src/core/urban_circuit.hpp` strictly in `FloorPlanSpec::door_pose` outward local frame (`z >= 0.06`), so it mounts seamlessly onto **all 9 restroom floor plans**:
     - **Street-Corner Restroom Entry Plaza (`x ∈ [-10, 10]`, `z ∈ [0.06, 8.5]`)**: Walkable plaza directly outside the restroom door with glowing `"PUBLIC RESTROOM"` sign, streetlamps, vending machine, and the **drivable sports coupe** parked curbside (`x = 3.8, z = 6.2`, heading `+X`).
     - **Closed-Loop Dual-Lane City Circuit (`120 m × 116 m`)**:
       - South Avenue (`z ∈ [8.5, 22.5]`), East Boulevard (`x ∈ [32, 46]`), North Crosstown (`z ∈ [78.5, 92.5]`), West Promenade (`x ∈ [-46, -32]`), complete with lane stripes, crosswalks, sidewalks, guardrails, streetlights, and 4 yellow/black speed bumps.
       - **Pedestrian Alley Shortcuts** bisecting the central block (open on foot, vehicle-blocked by bollards) + **Elevated Pedestrian Overpass** spanning South Avenue (`y = 4.4 m`, climbable stairs on both sidewalks).
       - **Blocked Fog-Shrouded "Exit 8" Overpass Ramp** extending north from North Crosstown (`x ∈ [-8, +8]`, `z ∈ [92.5, 114.0]`, rising smoothly `y = 0 → 4.2 m` via walkable/drivable `StairRamp`), crowned by a highway `"EXIT 8"` gantry.
     - **Street-Level Landmarks & Pickups**:
       - **24H Convenience Store** (West side), **Neon Ramen Shop** (East side), **Retro Arcade** (Northeast), **Bus Stop + Blank-Wall Escalator** (Northwest), **Vending Machines**, and a **Corner Pit-Stop Restroom Kiosk** near the Northeast corner (approaching/interacting lets you sprint straight inside to relieve tension!).
     - **Interior Mapping Skyscraper Skyline**:
       - Dense multi-height urban towers framing all 4 avenue horizons + inner block mid-rises rendered in a single batched `InteriorMappingSkyline` chunk via `draw_interior_mapping_mesh` + dedicated 512×512 procedural urban neon signage texture atlas (normal copy on top half, uncanny alternate copy on bottom half for Stage 1 flicker!).

2. **Drivable Arcade Race Car (`ArcadeRaceCar` in `src/core/urban_circuit.hpp`)**:
   - **Semantic Input Extensions (`input_semantics.hpp`, `main.cpp`)**:
     - Add `bool vehicle_toggle_pressed{false};` (`F` key on desktop, plus `E` when targeting car door or already driving, plus Touch button when in Urban Circuit!).
     - Keep `R` mapped to car unstuck/upright reset when `in_vehicle == true` (never rushes to restroom while driving!).
   - **120 Hz Deterministic Arcade Physics**:
     - State: `local_pos (x, y, z)`, `yaw`, `speed`, `steer_angle`, `lateral_vel`, `body_roll`, `body_pitch`, `wheel_spin`, `drift_intensity`, `braking`, `speed_bump_impulse`, `headlights_on`.
     - `WASD` throttle/brake/steer (`v ∈ [-9, +28] m/s`), `Shift` handbrake drift (increased yaw rate, controlled lateral slide, drift skid particles), clean glancing collision against city blocks & perimeter guardrails, smooth ramp elevation following onto Exit 8 ramp, `R` instant snap back to nearest avenue lane facing forward.
     - **Core Gameplay Integration**: Hard braking, driving over speed bumps, and high-speed drifting inject lively camera shake and mild bladder Hold-It pressure (`+0.015` per speed bump, `+0.008/s` sustained drift); braking/drifting up to the corner restroom and tapping `E`/`F` places the player cleanly beside the driver door ready to sprint straight inside!
   - **3D Vehicle & Street-Density Floor (`urban_circuit_builder.cpp`, `main.cpp`)**:
     - Sleek anime sports coupe silhouette (sloped windshield/cabin glass, recessed wheel wells, sculpted hood/bumpers, side mirrors, rear spoiler, distinct headlights & brake taillights, 4 rotating/front-steering wheels, plus dark tire-skid/smoke particles via `FluidParticleSystem`).
     - Continuous street dressing along all 120 m × 116 m sidewalks: parked static cars, rhythmic streetlamp rows, utility poles, trees/planters, bollards, trash bins, crosswalks, and glowing signs so zero avenue segments feel barren.
   - **Chase Camera & `miniaudio` Vehicle Audio (`main.cpp`, `audio_engine.hpp`)**:
     - Smooth 3rd-person spring chase camera behind the car (`dist ~ 5.6 m`, `height ~ 2.25 m`, subtle speed FOV boost `66° → 75°`, optional mouse look-around that smoothly re-centers while moving).
     - Lock-free engine purr (dual filtered saw/tri synth scaled by `car_rpm`), band-pass tire drift screech, speed-bump thump, and door thud one-shots.

---

### Phase 4 — Progressive 3D-to-2D Uncanny Escalation (`anomaly_level`), 7 Hidden Clues, Codex Tab & Dawn Exit 8 Ascension `[PENDING]`

**Files**: `src/core/save_system.hpp`, `src/core/urban_circuit.hpp`, `src/core/game_session.hpp`, `src/rhi/rhi.hpp`, `src/rhi/rhi_gl.hpp`, `src/rhi/shaders.hpp`, `src/app/urban_circuit/urban_circuit_builder.cpp`, `src/app/ui_overlay.hpp`, `src/audio/audio_engine.hpp`, `src/app/main.cpp`, `web/index.html`

1. **Progressive `anomaly_level` (`0.0 -> 1.0`) & Persistent Save Fields**:
   - Extend `SaveData` cleanly (`save_version = 1`, backward-compatible optional JSON keys):
     - `discovered_urban_clue_ids` (7 semantic IDs: `sin_gluttony`, `sin_greed`, `sin_pride`, `sin_wrath`, `sin_sloth`, `sin_envy`, `sin_lust`)
     - `urban_sin_actions` (`uint32_t`)
     - `dawn_ascension_completed` (`bool`)
   - Deterministic `compute_anomaly_level(save, round)`:
     - Fresh start (`0` clues, `0` sin actions, `0` completed rounds) → **`0.0f` exact** (zero uncanny effects anywhere!).
     - Scales smoothly with clues (`+0.115f` each), cumulative runs (starting softly from round 2+), and sin actions → naturally crosses Stage 1 (`0.25–0.45`), Stage 2 (`0.50–0.75`), and Stage 3 (`0.80–1.00`, 7/7 clues unlocks Exit 8!).
   - Clean test/debug override (`set_anomaly_level_override`, `discover_urban_clue`, `trigger_dawn_ascension`) exposed in `GameSession` + Web C ABI (`_gp_web_set_anomaly_level`, `_gp_web_discover_urban_clue`, `_gp_web_trigger_dawn_ascension`) for deterministic unit & Playwright visual testing.

2. **Stage-by-Stage Audio-Visual Uncanny Escalation (GL 3.3 / WebGL2 / GLES 3.0 Safe)**:
   - **Stage 1 (`0.25–0.45`)**:
     - **Interior Mapping Anomaly Windows (`kInteriorMapFragBody`)**: Add `uAnomalyLevel` and `uCamFwd` uniforms. When `uAnomalyLevel > 0.20`, ~1.5–3% of skyscraper windows deterministically display:
       1. *Upside-down room* (flipped vertical room coordinates, ceiling light glowing on the floor);
       2. *Frozen `04:44` glowing red digital clock* (procedural 7-segment digits on the back room wall);
       3. *Motionless tall dark silhouette* staring straight out behind the glass;
       4. *Look-back blackout wave*: specific corridor rows snap abruptly off as the view azimuth sweeps past!
     - **Neon Sign Flicker (`kTex3DFragBody`)**: Add `uAnomalyLevel` + `uTime`; brief ~0.10s periodic micro-flickers shift flagged neon sign quads from the normal top atlas strip to the uncanny alternate bottom atlas strip (e.g., `"24H OPEN"` → `"04:44 STAY"`, `"RAMEN"` → `"NO EXIT"`).
     - **Car Radio Static Bursts (`audio_engine.hpp` + `game_session.hpp`)**: Periodic ~0.55s procedural static hiss + eerie detuned radio chime paired with a brief localized radio subtitle line.
   - **Stage 2 (`0.50–0.75`) — 3D-to-2D Semi-Uncanny Pipeline**:
     - **Crisp 2–3-Band NPR Cel & Cyan-Violet Shadow Shift (`kSceneFragBody`, `kInteriorMapFragBody`)**: Smoothly tighten cel bands, shift shadows toward cool cyan-violet (`vec3(0.42, 0.56, 0.84)`), and blend subtle screen-space `fwidth(N)`/`fwidth(vWorldPos)` architectural ink edge lines directly in fragment shaders!
     - **Conditional Offscreen FBO Post-Process Pass (`rhi_gl.hpp`, `shaders.hpp`)**:
       - Load core GL 3.3 / ES 3.0 FBO entry points (`glGenFramebuffers`, `glBindFramebuffer`, `glFramebufferTexture2D`, `glGenRenderbuffers`, `glBindRenderbuffer`, `glRenderbufferStorage`, `glFramebufferRenderbuffer`, `glCheckFramebufferStatus`, `glDeleteFramebuffers`, `glDeleteRenderbuffers`).
       - Add `begin_scene_post_target(w, h)` / `present_scene_post_pass(w, h, anomaly_level, zone_prox, time_sec, dawn_mix)`:
         - **Bypassed completely (`fbo = 0`, zero overhead)** whenever `anomaly_level < 0.45` and `zone_prox <= 0.01`!
         - Recreates RGBA8 color texture & DEPTH24 renderbuffer cleanly whenever viewport `(w, h)` changes; validates `GL_FRAMEBUFFER_COMPLETE`; restores framebuffer `0` + `glViewport(0, 0, w, h)` strictly BEFORE 2D HUD rendering so text/UI stays razor-sharp! Automatic graceful fallback if FBO is incomplete.
     - **Succubus Urban Anomaly Cameos**: At `anomaly_level >= 0.45`, render `succubus_anomaly` (from `CharacterRegistry`, `draw_bunny_mesh` with her `NextGenAnime` face & `CHANNEL F1`/`F2` sheer tulle!) perched cleanly on the Pedestrian Overpass / 24H Convenience Store corner / Exit 8 barrier, interactable with `E`/click for teasing Seven Deadly Sins banter + subtle clue hint!
   - **Stage 3 (`0.80–1.00`)**:
     - Heavy dreamlike cyan-violet mist envelope around the blocked Exit 8 overpass ramp; attempting to cross before 7/7 clues smoothly turns the player/car back with a deadpan *"Looping back... Exit 8 still sealed (X/7 clues)"* cue.

3. **7 Hidden Seven Deadly Sins Clues + Codex "Urban Anomalies" Tab**:
   - Build 7 bespoke visual micro-scenes + raycast/proximity inspection triggers across the Urban Circuit (all inspectable on foot; glinted/glimpsed from the road while driving):
     1. **Gluttony (`sin_gluttony`)**: Dead-end alley vending machine endlessly spilling a pile of empty/crushed soda cans + sticky note.
     2. **Greed (`sin_greed`)**: Glowing heap of Dignity Coins behind a fenced highway pillar + chalk inscription.
     3. **Pride (`sin_pride`)**: Gilded `"VIP 0 dB Silent Stall"` kiosk containing only a gleaming full-length mirror facing the player.
     4. **Wrath (`sin_wrath`)**: Permanently red traffic light at the East intersection covered in scratch marks.
     5. **Sloth (`sin_sloth`)**: Escalator ascending straight into a solid concrete wall next to the West bus stop (*"Next bus: maybe later."*).
     6. **Envy (`sin_envy`)**: Glowing Retro Arcade cabinet leaderboard dynamically reading `max(best_score_desktop, best_score_touch) + 1`.
     7. **Lust / Vanity (`sin_lust`)**: Fluttering Comic-Con flyer pinned on the Pedestrian Overpass corner (*"Nobody was actually staring at you."*).
   - Add restroom stall graffiti prompts & car radio lore snippets tied to `anomaly_level`.
   - **Codex "Urban Anomalies" (`都市异闻`) Tab**:
     - Add tab toggle (`Restroom Anomalies 15` | `Urban Anomalies 7`) to BOTH `DesktopUiOverlay::draw_hygiene_board_panel` (`ui_overlay.hpp`) and `web/index.html` (`#modal-board`), rendering each discovered sin clue as a styled collectible card, showing `X/7` Exit 8 unlock progress, and highlighting when Exit 8 is open!

4. **Dawn Ascension Finale ("Exit 8 — The True Golden Parabola")**:
   - Add `GameBeat::DawnAscension` to `GameBeat`.
   - At `7/7` clues (or via test hook), Exit 8's mist barrier dissolves into warm sunrise light; driving or walking past `z >= 103 m` on the Exit 8 ramp transitions seamlessly into `GameBeat::DawnAscension`!
   - **Dawn Coastal Overpass Scene (`build_dawn_overpass_mesh`)**:
     - Warm golden sunrise sky & horizon gradient, shimmering golden ocean expanse below the concrete highway railing, sunlit guardrail + distant lighthouse silhouette, warm golden directional key light (`dawn_mix = 1.0`, zero uncanny post-FX, zero `dB` meter, zero embarrassment).
     - **Succubus Farewell**: `Lilith` stands peacefully beside the coastal guardrail bathed in morning gold, delivering a warm, gentle farewell line.
     - **Serene Audio**: `ProceduralAudioEngine` crossfades cleanly into stereo coastal ocean waves + gentle slow sunrise piano arpeggio.
     - **Final Unhurried Golden Parabola**: Pressing `[Space]` / click traces an unhurried, glowing luminous golden parabola arching across the sunrise ocean with golden shimmer particles, unlocks the Dawn Ascension epilogue card + achievement, saves progress, and lets the player return cleanly to the world via `[Space]` / button.

---

### Phase 5 — Localization, Font Subset, Builds, Unit Tests & Mandatory Visual Verification `[PENDING]`

1. **Localization & Font Subset Rebuild**:
   - Add all new localized strings (Urban Circuit theme/landmarks, car HUD/controls, 7 Seven Deadly Sins clue titles/descriptions/inscriptions, stall graffiti, car radio snippets, Succubus teasing & farewell dialogues, Codex Urban Anomalies tab, Dawn Ascension epilogue) to `assets/i18n/en-US.json`, `assets/i18n/zh-CN.json`, and `assets/i18n/zh-TW.json`.
   - Rebuild `assets/fonts/gp_ui_subset.ttf` via `python tools/subset_fonts.py --i18n-dir assets/i18n --data-dir assets/data --out assets/fonts/gp_ui_subset.ttf` and verify `0` missing glyphs!
2. **Headless Unit Tests (`tests/test_core.cpp`, MSYS2 `g++ -std=c++23 -Werror`)**:
   - **Kurenai**: Assert exact updated defaults (`0.73 / 0.300 / 0.090 / 0.100`), verify monotonic back-skirt X/angle progression with zero inverted normals across `[0.04 .. 0.45 m]`, and verify `lapel_width`, `bodice_trim_width`, `front_hem_length`, `back_hem_length` extremes produce zero `NaN`/`Inf`/degenerate triangles.
   - **Next-Gen Face & Succubus**: Assert `AnimeFaceVariant::NextGenAnime` builds finite unit-normal geometry & 512×512 texture; assert `succubus_anomaly` builds cleanly across default & extreme custom params (`horn_scale`, `wing_scale`, `wing_spread`, `tail_length`, `dress_length`, `dress_width`, `tulle_alpha`) AND under all 5 `CharacterPosePreset` poses with zero `NaN`/degenerate triangles.
   - **Urban Circuit & Anomaly/Ascension**: Assert car enter/exit/accelerate/steer/drift/speed-bump/unstuck-reset physics are deterministic & bounded; assert fresh save gives exact `anomaly_level == 0.0f`; assert clue discovery increments `anomaly_level`, persists cleanly through `serialize_save_json` / `deserialize_save_json`, unlocks Exit 8 at `7/7`, and transitions cleanly into `GameBeat::DawnAscension`.
3. **CI, Smoke Tests & Mandatory Visual Inspection**:
   - Update `tools/character_studio_test.mjs` & `tools/web_smoke_test.mjs` to capture every required screenshot:
     1. Kurenai front & back confirming new defaults (`0.73 / 0.300 / 0.090 / 0.100`), zero back-skirt self-folding, and adjustable white lapel/trim widths.
     2. Character Studio A/B close-up of Classic vs. `NextGenAnime` `face_variant`, plus full-body front & back shots of the Succubus Urban Anomaly heroine (`CHANNEL F1` satin + `CHANNEL F2` sheer tulle + horns/wings/tail).
     3. Urban Circuit at `anomaly_level = 0.0` (bright normal city + drivable race car on road) vs. `anomaly_level >= 0.65` (3D-to-2D cool cyan-violet cel shading + ink edges + chromatic aberration/halftone vignette + Interior Mapping anomaly windows + hidden clue spot + Succubus cameo).
     4. Dawn Exit 8 Ascension finale vista (golden coastal overpass + Succubus farewell + luminous golden parabola across sunrise).
   - Commit & push **ONLY to `dev`**, monitor 4-platform CI + Pages deploy to 100% green, download & visually inspect every screenshot via `read_file`, fix any visual blemish before concluding, and stage the fresh `dev` Wasm into `build-web/` for the local no-cache Character Studio preview server.

---

## Key Risks & Engineering Mitigations

| Risk | Mitigation |
| :--- | :--- |
| **WebGL 2 / macOS FBO incompatibilities** | Conditional FBO post-pass activates strictly at `anomaly_level >= 0.45`, uses only standard `GL_RGBA8` + `GL_DEPTH_COMPONENT24`, validates `GL_FRAMEBUFFER_COMPLETE`, and auto-falls back to direct framebuffer `0` + 2D HUD halftone vignette if incomplete. |
| **Wasm bundle size / startup time** | Keep all new textures procedural in RAM (zero external PNGs/GLBs); build Urban Circuit & Dawn Overpass lazily on theme entry via chunk cache just like Comic-Con & Mega Venues; single-thread Wasm stays lean and 60 FPS. |
| **Save migration regression** | All new `SaveData` fields (`discovered_urban_clue_ids`, `urban_sin_actions`, `dawn_ascension_completed`) are optional with zero-initialized defaults inside `save_version = 1`, ensuring existing saves load cleanly and fresh saves always start at `anomaly_level == 0.0f`. |
| **Car collision snagging across 9 restroom topologies** | Entire Urban Circuit + car physics live in `FloorPlanSpec::door_pose` local coordinates (`z >= 0.06`), cleanly decoupled from global restroom rotation; `R` instant unstuck always snaps to the nearest clear avenue lane centerline. |
| **Font subset missing CJK glyphs** | Always run `tools/subset_fonts.py` immediately after Phase 5 i18n edits and verify `0` missing glyphs before committing. |
