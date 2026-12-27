# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.14.4` dev 预览：烘焙用户调优角色基线、根治躯干样条台阶与乳沟缝线伪影、升级 `/dev/character/` Diff 指示与 `window.gpStudio` 控制台 API）

> [!IMPORTANT]
> **动态工作假设、严苛熔断治理与 `dev`-Only 发布红线**
> 本文件面向 `PROPOSAL v0.1.14.4` 的动态工程计划（基于 `dev@21c1555`）。
> - **熔断红线（Raised Bar）**：严禁近似或偏离用户指定的全部 33 项 `CharacterGeomParams` 与 13 项 `CharacterShaderParams` 精确默认值；必须从数学根源消除 `eval_profile` 分段零斜率台阶与硬 `std::fmin` 180° 法线翻转 + 沟底 Fresnel 亮边；必须提供逐参数行内 `default → current` 差异重置胶囊与完整的 `window.gpStudio` DevTools F12 API。
> - **分支发布红线（STRICT `dev` ONLY）**：版本号升至 `0.1.14.4`，所有提交、CI 与 Pages 部署仅限 `dev` 分支与 `/dev/` + `/dev/character/` 预览路径；**严禁合入 `main`、严禁推送 `main`、严禁创建或推送任何 Release Tag**。

---

## 1. `v0.1.14.4` 核心改动与数学治本

### 1.1 精确固化 `v0.1.14.4` 角色默认基线（游戏内 + `/dev/character/` 1:1 同步）
- **`src/app/bunny_sdf_body.hpp`（`CharacterGeomParams`）**：精确更新全部 33 个默认字段（新增 `cleavage_u_smin = 0.0050f`，启用 `gate_center_att_by_y = true`、`normal_smooth_include_upper_center = true`，上胸细分范围扩展至 `1.390 / 1.310`、法线平滑 `3` 轮 `0.65f`）。
- **`src/rhi/rhi.hpp`（`CharacterShaderParams`）**：精确更新全部 13 个默认字段（`skin_cel_lo/hi = 0.38 / 0.56`、`cleavage_y_hi0/hi1 = 1.258 / 1.298`、`cleavage_x_outer = 0.015`、`cleavage_ao_strength = 0.42`、`upper_chest_normal_blend = 0.32`、`outline_mask_front_chest = true`）。
- **`src/app/character_studio.hpp` & `web/character.html`**：完整打通 `cleavage_u_smin` 的 JSON 双向序列化与滑块，并将 `GEOM_DEFAULTS` / `SHADER_DEFAULTS` 精确同步至 `v0.1.14.4`。

### 1.2 根治两大几何/着色伪影
1. **消除 360° 水平台阶/凹环（`eval_profile` 升维至 PCHIP 单调三次 Hermite 样条）**：
   - 替换原分段 `smoothstep`（`3t² - 2t³` 在每个高度节点强行产生 `dr/dy = 0`），改用非均匀节点 **Fritsch-Carlson / PCHIP 加权调和平均切线三次 Hermite 插值**，在全部单调节点保持 $C^1$ 连续且非零径向斜率，在胸、腰、臀、侧身及漆皮连体衣上彻底消除水平台阶，同时保证零过冲。
2. **消除乳沟“白色缝线”微三角伪影（平滑 U 沟 + 沟底单调 AO + 遮蔽 Fresnel 衰减）**：
   - `sd_teardrop_bust` 改用 `smin_poly(d_left, d_right, gp.cleavage_u_smin)`（默认 `5 mm` 紧致 U 沟），消除 `x = 0` 处不可导 180° 法线翻转。
   - `shaders.hpp` `CHANNEL D` 中让 `cleavage_ao` 在 `lx = 0` 沟底单调取最大深度（防止平滑 U 沟底法线朝前而比两侧更亮），并在 `valley_mask` 遮蔽沟内衰减掠射 `fresnel` 与背光 `ndl2_s`；`kBunnyOutlineVertBody` 开启 `uOutlineMaskFrontChest` 时同步遮蔽窄乳沟内侧反面描边穿插。

### 1.3 `/dev/character/` 开发者体验与 `window.gpStudio` F12 控制台 API
- **行内 `default → current` 差异指示与单击重置**：任意数值、开关或光照预设偏离默认值时，行内自动呈现可点击 `default → current ↺` 胶囊，单击即可将单个参数立即还原为 `v0.1.14.4` 默认值。
- **`window.gpStudio` DevTools F12 API**：提供 `help()`, `getStats()`, `getParams()`, `getDefaults()`, `getDiff()`, `set(keyOrObj, val)`, `setGeom()`, `setShader()`, `reset(key?)`, `selectCharacter()`, `getRoster()`, `setOptions()`, `setCameraPreset()`, `orbit()`, `pan()`, `zoom()`, `setDebugView()`, `exportCpp()`, `copyCpp()`, `exportJson()`, `importJson()`（并保留 `window.__gpStudio` 兼容别名）。

---

## 2. 迭代阶段清单

- [x] **Stage 1 — 升级 `eval_profile` 为 PCHIP 单调三次样条、接入 `cleavage_u_smin` 并更新 `CharacterGeomParams` 基线**
- [x] **Stage 2 — 优化 `shaders.hpp` 乳沟沟底 AO / 掠射 Fresnel 衰减 / 窄沟描边防护并更新 `CharacterShaderParams` 基线**
- [x] **Stage 3 — 升级 `web/character.html` 行内 `default → current` 单项重置胶囊与 `window.gpStudio` F12 控制台 API**
- [x] **Stage 4 — 更新 `CMakeLists.txt` (`0.1.14.4`)、`tests/test_core.cpp` 数学与基线单测、`tools/character_studio_test.mjs` E2E 测试及 `plan.md`**
- [ ] **Stage 5 — 本地 C++23 `-Werror` 全套测试 + 仅推送 `dev` + 四端 CI / `/dev/` + `/dev/character/` 部署与高清帧视觉复核**
