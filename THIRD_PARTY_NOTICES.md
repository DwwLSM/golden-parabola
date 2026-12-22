# Third-Party Notices

All third-party dependencies and fonts used by **Golden Parabola (`DwwLSM/golden-parabola`)** are pinned to explicit release tags or immutable commit SHAs and use permissive licenses compatible with future commercial distribution by the copyright holder. No CC-BY-NC or non-commercial-only third-party assets or libraries are included.

| Library / Asset | Version / Commit | License | Upstream |
| --- | --- | --- | --- |
| SDL3 | `release-3.4.22` | zlib License | https://github.com/libsdl-org/SDL |
| miniaudio | `0.11.26` | MIT-0 / Public Domain | https://github.com/mackron/miniaudio |
| nlohmann/json | `v3.12.0` | MIT License | https://github.com/nlohmann/json |
| stb (`stb_image_write.h`, `stb_truetype.h`) | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT / Public Domain | https://github.com/nothings/stb |
| doctest | `v2.5.3` | MIT License | https://github.com/doctest/doctest |
| Dear ImGui *(dev builds only; stripped from Release & Web)* | `v1.93.1` | MIT License | https://github.com/ocornut/imgui |
| LXGW WenKai Lite (`assets/fonts/gp_ui_subset.ttf`, subsetted via `tools/subset_fonts.py`) | `v1.530` | SIL Open Font License 1.1 (OFL-1.1) | https://github.com/lxgw/LxgwWenKai-Lite |

## Procedural Assets

- **3D Geometry**: Procedurally generated in C++ (`src/app/mesh_builder.hpp`), original work by the Copyright Holder.
- **Audio Synthesis**: Procedurally synthesized in real time via `miniaudio` (`src/audio/audio_engine.hpp`), original work by the Copyright Holder.
- **Exhibition Card Rasterizer**: Pure CPU RGBA8 rasterizer (`src/core/exhibition_card.hpp`), original work by the Copyright Holder.
