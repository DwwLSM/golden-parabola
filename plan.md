# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.14.5` dev 预览：修复 `sd_round_cone` 断崖、固化 `lobe_rx = 0.083f` 基线与零成本中央角色注册表）

> [!IMPORTANT]
> **动态工作假设、严苛熔断治理与 `dev`-Only 发布红线**
> 本文件面向 `PROPOSAL v0.1.14.5` 的动态工程计划（基于 `dev@09ddfa7`）。
> - **熔断红线（Raised Bar）**：严禁省略、降级或桩实现以下任意要求：完整合入 `sd_round_cone` 带符号 Inigo Quilez 公式与 `a2 <= 0` 退化保护；`lobe_rx` 默认值精确更新为 `0.083f`（其余 `v0.1.14.4` 参数零变动）；新增 `src/app/character_registry.hpp` 零成本中央角色注册表并通过 `gp_studio_list_characters_json` 动态驱动 `/dev/character/` 左侧角色列表。
> - **分支发布红线（STRICT `dev` ONLY）**：版本号升至 `0.1.14.5`，所有提交、CI 与 Pages 部署仅限 `dev` 分支与 `/dev/` + `/dev/character/` 预览路径；**严禁合入 `main`、严禁推送 `main`、严禁创建或推送任何 Release Tag**。

---

## 1. `v0.1.14.5` 核心改动

### 1.1 修复 `sd_round_cone` 在 `r1 < r2` 时的 $C^0$/$C^1$ 断崖
- **`src/app/bunny_sdf_body.hpp`**：在 `sd_round_cone` 中加入 `a2 <= 0.0f` 包裹球退化分支，并将端点球帽判断替换为精确带符号形式（`s_rr`, `s_z`, `s_y` 与 `s_z * a2 * z2 > k` / `s_y * a2 * y2 < k`），彻底根治双胸斜坡（`0.032 < 0.071`）在 `y ≈ 1.237 m` 横穿皮肤与连体衣的笔直虚线以及上胸斜方肌（`0.030 < 0.035`）在 `y ≈ 1.333 m` 处的法线跳变。

### 1.2 精准固化 `lobe_rx = 0.083f`
- 同步更新 `CharacterGeomParams::lobe_rx`（`src/app/bunny_sdf_body.hpp`）、`GEOM_DEFAULTS.lobe_rx`（`web/character.html`）以及单元/E2E 断言至精确 `0.083f`，其余全部 `v0.1.14.4` 几何与着色基线保持原值不变。

### 1.3 零成本角色扩展接口与中央注册表（`src/app/character_registry.hpp`）
- **零热路径抽象开销**：所有角色（含未来 `cgltf.h` `.glb` 漫展角色）在构建/切换阶段生成完全一致的扁平 POD `MeshData`（遵守顶部文档注明的 5 段 UV 材质通道规范）并一次上传至 GPU VBO/IBO；60 FPS 渲染循环零虚函数派发、零格式分支。
- **数据驱动 `CharacterSpec` 与 `CharacterRegistry`**：集中注册全部 5 个既有角色，暴露 `id` / `display_name` / `category` / `theme_tag` / `source_kind`（`Procedural | GlbAsset`）/ `asset_path` / `supports_geom_sliders` / `default_geom` / `default_shader` / `BuildCharacterMeshFn`。
- **动态 Studio 名单同步**：新增 Wasm 导出 `_gp_studio_list_characters_json`（保留 `_gp_studio_get_roster_json` 兼容别名），`web/character.html` 启动时完全从 C++ 注册表动态构建左侧角色栏，零硬编码角色 ID。

---

## 2. 迭代阶段清单

- [x] **Stage 1 — 修复 `sd_round_cone` 带符号球帽判定与 `a2 <= 0` 保护，并更新 `lobe_rx = 0.083f`**
- [x] **Stage 2 — 新增 `src/app/character_registry.hpp`，重构 `character_studio.hpp` 并导出 `gp_studio_list_characters_json`**
- [x] **Stage 3 — 更新 `web/character.html` 动态左栏加载与 `0.1.14.5` 基线，同步 `CMakeLists.txt`**
- [x] **Stage 4 — 补齐 `sd_round_cone` 连续性 / 前胸法线连续性 / `CharacterRegistry` 单元测试与 Playwright E2E 断言**
- [ ] **Stage 5 — 本地 C++23 `-Werror` 全套测试 + 仅推送 `dev` + 四端 CI / `/dev/` + `/dev/character/` 部署与高清帧视觉复核**
