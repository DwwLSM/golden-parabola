# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.14.3` dev 预览：`/dev/character/` 实时角色工坊与参数调试台）

> [!IMPORTANT]
> **动态工作假设、严苛熔断治理与 `dev`-Only 发布红线**
> 本文件面向 `PROPOSAL v0.1.14.3` 的动态工程计划（基于 `dev@0e71876`，完整保留全部 `v0.1.14.2` 原神级 NPR 渲染与玩法基线）。
> - **熔断红线（Raised Bar）**：严禁使用外部 JS/Three.js 近似渲染替代真实 C++23 SDF + WebGL2 引擎；严禁省略或降级左侧可扩展角色名册、无 Pointer Lock 的轨道/平移/缩放相机、全部 4 种调试视图（含 `Normals RGB` 与 WebGL2 兼容 `GL_LINES` 线框叠层）、实时 SDF 几何重建滑块、实时 60 FPS 着色器/描边 uniform 滑块、以及 `Copy C++ Params` / `Export & Import JSON` / `Reset Defaults`。
> - **分支发布红线（STRICT `dev` ONLY）**：版本号升至 `0.1.14.3`，所有提交、CI 与 Pages 部署仅限 `dev` 分支与 `/dev/` + `/dev/character/` 预览路径；**严禁合入 `main`、严禁推送 `main`、严禁创建或推送任何 Release Tag**，待用户人工验收 `/dev/character/` 后再决定。

---

## 1. `v0.1.14.3` 核心工程架构（100% 共享 Wasm 引擎 1:1 像素一致）

### 1.1 运行时参数结构体（严格精确匹配 `v0.1.14.2` / `0e71876` 基线默认值）
- **`CharacterGeomParams`（`src/app/bunny_sdf_body.hpp`）**：完整提取水滴上斜坡、胸瓣椭球、躯干融合权重与 `gate_center_att_by_y`、局部胸口细分 `subdiv_r1_ymax`/`subdiv_r2_ymax`、以及上胸法线平滑（含 `normal_smooth_include_upper_center`）共 32 个运行时参数，默认构造与 `0e71876` 逐比特一致。
- **`CharacterShaderParams`（`src/rhi/rhi.hpp`, `src/rhi/shaders.hpp`, `src/rhi/rhi_gl.hpp`）**：完整提取肤色二阶赛璐璐阈值、乳沟 AO 区间与强度、`upper_chest_normal_blend`（默认 `0.00`）、描边宽度 `outline_width_mm`（默认 `1.6`）与 `outline_mask_front_chest`（默认 `false`），并新增 `uDebugView`（`0 = Final NPR`, `1 = Vertex Normals RGB`, `2 = Neutral Gray Clay`, `3 = Wireframe / Edge Overlay`）与跨端 `GL_LINES` 去重线框渲染管线 `prog_wireframe_`（同步 GPU 呼吸微动 + `GL_POLYGON_OFFSET_FILL` 零闪烁）。

### 1.2 独立角色工坊模块（`src/app/character_studio.hpp` + `src/app/main.cpp`）
- **单 Wasm 二进制双入口**：`main.cpp` 在启动前检测 `window.GP_CHARACTER_STUDIO === true`（或 `/character` 路径 / `--character-studio` CLI），进入轻量快速工坊模式（跳过男厕/校园静态资产构建，设置 `SDL_EMSCRIPTEN_KEYBOARD_ELEMENT=#canvas` 释放表单键鼠输入，零 Pointer Lock 劫持）。
- **可扩展数据驱动名册**：`kStudioCharacterRoster` 统一注册现有 5 个兔女郎变体（`StraightDrop` / `Scooped` / `ClassicDeadpan` / `RetroEllipsoid` / `GreasyUncle`）及类别分组，后续 Comic-Con Coser 角色直接追加表项即可自动呈现。
- **GPU 缓冲复用防泄漏**：几何重建通过 `replace_static_mesh` 原地替换角色与线框 VAO/VBO/EBO，实测记录精确 `rebuild_ms` 与顶点数/三角面数/边数。

### 1.3 三栏工坊前端与双路径部署（`web/character.html` + `pages.yml` + `ci.yml`）
- **三栏深色工坊 UI**：左栏可扩展名册 + 兔耳/脸型/托盘开关，中栏像素级自适应 WebGL2 视口 + 5 组机位预设 + 4 种调试模式 + 呼吸/底座开关 + 实时网格统计条，右栏 4 组可折叠参数面板（着色器 60 FPS 即时更新、SDF 150 ms 防抖重建）+ `Copy C++ Params` / `Export JSON` / `Import JSON` / `Reset Defaults`。
- **Pages 非破坏式发布**：`dev` 推送同步发布 `/dev/` 与 `/dev/character/` 并严守稳定根路径 `/`；未来 `main` 推送继续保留 `/dev/` 与 `/dev/character/` 且不在稳定根路径 `/` 暴露 `/character/`。

---

## 2. 迭代阶段清单

- [x] **Stage 1 — 抽离 `CharacterGeomParams` 与 `CharacterShaderParams`（精确 `0e71876` 基线）**
- [x] **Stage 2 — 实现 `src/app/character_studio.hpp` 与 WebGL2 兼容 `GL_LINES` 线框通道**
- [x] **Stage 3 — 在 `main.cpp` / `CMakeLists.txt` 接入共享 Wasm 工坊模式与全部 `_gp_studio_*` C ABI**
- [x] **Stage 4 — 构建三栏 `web/character.html` 交互式角色工坊与参数导出面板**
- [x] **Stage 5 — 更新 `pages.yml` / `ci.yml`，增补 C++23 单元测试与 Playwright `tools/character_studio_test.mjs`**
- [x] **Stage 6 — 本地 C++23 `-Werror` 全套测试与 JS 语法检查全绿（40/40 用例、2,563,873 断言全过）**
- [x] **Stage 7 — 仅推送 `dev`，完成四端 CI + `/dev/` + `/dev/character/` 部署与高清渲染帧复核（修复右侧面板 flex 收缩裁切并优化全身取景边距）**
